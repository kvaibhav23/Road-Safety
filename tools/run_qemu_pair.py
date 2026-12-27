"""Two emulated ESP32-C3 boxes that hear each other. Each one is the compiled chip program in its own Espressif QEMU.
QEMU has no radio, so this script carries every message one chip sends to the other chip, byte for byte. It decides nothing.
Two cases at the same time, four chips in all:
  warning   a truck stops, a car comes from behind at 100 km/h on the same road
  oncoming  the same, but the car comes the other way
Run: python tools/run_qemu_pair.py     needs tools/setup_qemu.sh and make firmware first. About 55 s of real time.
Writes evidence/chip-emulator-pair.txt"""
import os, re, shutil, subprocess, sys, threading, time
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path[:0] = [os.path.join(R, "reference"), os.path.join(R, "tools")]
import sanket_ref as S
from run_qemu import Q, env, flash_image, nmea
CLIP = {1: "READY", 2: "STOPPED_AHEAD", 3: "SLOW_AHEAD", 4: "BRAKE_NOW", 5: "BEHIND"}
WARN = (2, 3, 4)
FLASH = flash_image()


class Chip:
    def __init__(self, name, no, vclass):
        self.name, self.lines, self.other, self.pos, self.clips, self.sent, self.ready, self.lock = name, [], None, None, [], 0, threading.Event(), threading.Lock()
        img = os.path.join(R, "build", f"qemu-{name}.bin"); shutil.copy(FLASH, img)
        self.p = subprocess.Popen([os.path.join(Q, "qemu/bin/qemu-system-riscv32"), "-nographic", "-M", "esp32c3", "-drive", f"file={img},if=mtd,format=raw", "-serial", "stdio", "-monitor", "none",
                                   "-global", "driver=timer.esp32c3.timg,property=wdt_disable,value=true"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, bufsize=0)
        self.setup = f"BOX {no} {vclass}\n".encode(); threading.Thread(target=self.read, daemon=True).start()

    def write(self, b):
        with self.lock: self.p.stdin.write(b); self.p.stdin.flush()

    def read(self):
        for raw in iter(self.p.stdout.readline, b""):
            s = raw.decode("utf-8", "replace").rstrip(); self.lines.append(s)
            if s == "BOX?": self.write(self.setup)
            elif s == "READY": self.ready.set()
            elif m := re.match(r"TX \d+ ([0-9a-f]{60})$", s): self.sent += 1; self.other.write(f"RX {m[1]}\n".encode())
            elif m := re.match(r"CLIP \d+ (\d+) (\d+)$", s): self.clips.append((int(m[1]), self.pos))


LAT, UTC, V = 25.93, 45000, 100 / 3.6
truck_speeds = [60] * 16 + [45, 30, 15, 8, 2] + [0] * 29                  # km/h, one GPS reading a second
stop_at = sum(v / 3.6 for v in truck_speeds)                              # metres north of LAT
START = 21 * V + 700                                                      # the car is 700 m away when the truck has just stopped


def case(name, sign):
    """sign -1: the car follows from the south. +1: it comes from the north, heading south, in the other lane"""
    t, c = Chip(name + "-truck", 1, 1), Chip(name + "-car", 2, 0); t.other, c.other = c, t
    if not (t.ready.wait(40) and c.ready.wait(40)): return name, t, c, False
    t0, north = time.time(), 0.0
    for i, v in enumerate(truck_speeds):
        north += v / 3.6
        gap = START - V * i; t.pos = c.pos = gap
        t.write(nmea(LAT + north / S.M_PER_DEG, 80.8, v, UTC + i, 0))
        c.write(nmea(LAT + (stop_at + sign * gap) / S.M_PER_DEG, 80.8 + (0.000035 if sign > 0 else 0), 100, UTC + i, 0 if sign < 0 else 180))
        time.sleep(max(0, t0 + i + 1 - time.time()))
    return name, t, c, True


res = {}
def run(*a): r = case(*a); res[r[0]] = r[1:]
th = [threading.Thread(target=run, args=a) for a in (("warning", -1), ("oncoming", 1))]
for x in th: x.start()
for x in th: x.join()
for t, c, _ in res.values(): t.p.kill(); c.p.kill()


def heard(ch): return max([int(m[1]) for s in ch.lines if (m := re.search(r"^ST .*heard=(\d+)", s))] or [0])
(wt, wc, w_ok), (ot, oc, o_ok) = res["warning"], res["oncoming"]
voices = [(CLIP[k], round(g)) for k, g in wc.clips if k in WARN]; first = voices[0] if voices else ("none", -1)
wrong = [CLIP[k] for k, _ in oc.clips if k in WARN]
near = [float(m[1]) for s in oc.lines if (m := re.search(r"^ST .*dist=(-?\d+)", s))]
want = [("all four chips start", w_ok and o_ok),
        (f"warning case: the car's chip heard {heard(wc)} of the {wt.sent} messages the truck's chip sent", heard(wc) >= 5 and wt.sent >= 5),
        (f"warning case: the car's chip says {first[0]} at {first[1]} m (15 s at 100 km/h is 417 m)", first[0] == "STOPPED_AHEAD" and 360 <= first[1] <= 420),
        ("warning case: then BRAKE_NOW closer in", any(n == "BRAKE_NOW" and 130 <= g <= 225 for n, g in voices)),
        ("warning case: the truck's chip hears the car's answer and tells its driver BEHIND", any(k == 5 for k, _ in wt.clips)),
        (f"oncoming case: the car's chip heard {heard(oc)} of {ot.sent} messages and passed the truck", heard(oc) >= 5 and ot.sent >= 5 and (oc.pos or 1) < 0),
        (f"oncoming case: no warning at all ({len(wrong)} wrong)", not wrong and heard(oc) >= 5)]
out = ["Two emulated ESP32-C3 boxes exchanging messages. Made by: chip emulator, Espressif QEMU (not real hardware; a cable in software takes the place of the radio, so nothing is lost)", ""]
out += [f"{'pass' if ok else 'FAIL'}  {t}" for t, ok in want] + ["", f"Voices in the car, warning case: {', '.join(f'{n} at {g} m' for n, g in voices)}"]
head = "\n".join(out)
for n, ch in (("warning: truck", wt), ("warning: car", wc), ("oncoming: truck", ot), ("oncoming: car", oc)): out += ["", f"--- serial output, {n}"] + [s for s in ch.lines if not re.match(r"LAMPS|ESP-ROM|load:|entry|rst:|SPI|mode:", s)]
open(os.path.join(R, "evidence", "chip-emulator-pair.txt"), "w").write("\n".join(out) + "\n")
print(head); sys.exit(not all(ok for _, ok in want))
