"""Level 2 proof: runs the compiled ESP32-C3 program in Espressif's QEMU chip emulator.
Feeds it GPS text on the serial port (drive, brake, stand still) and checks what the chip does.
Run: python tools/run_qemu.py      needs tools/setup_qemu.sh and make firmware first. Takes about 45 s of real time."""
import glob, os, re, subprocess, sys, threading, time
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
sys.path.insert(0, os.path.join(R, "reference"))
import sanket_ref as S
Q = os.path.join(R, ".toolchains", "qemu")
B = os.path.join(R, "build", "pio", "emulator")


def flash_image():
    """One 4 MB flash picture out of the compiled parts"""
    boot = glob.glob(os.path.join(R, ".toolchains/platformio/packages/framework-arduinoespressif32*/tools/partitions/boot_app0.bin"))[0]
    flash = bytearray(b"\xff" * (4 * 1024 * 1024))
    for off, f in ((0, "bootloader.bin"), (0x8000, "partitions.bin"), (0xE000, boot), (0x10000, "firmware.bin")):
        d = open(os.path.join(B, f), "rb").read()
        flash[off:off + len(d)] = d
    img = os.path.join(R, "build", "qemu-flash.bin")
    open(img, "wb").write(flash)
    return img


env = dict(os.environ, DYLD_FALLBACK_LIBRARY_PATH=os.path.join(Q, "lib"))


def nmea(lat, lon, kmh, utc, course=0):
    def ang(v, w): return f"{int(v):0{w}d}{(v - int(v)) * 60:08.5f}"
    body = f"GPRMC,{utc // 3600:02d}{utc // 60 % 60:02d}{utc % 60:02d}.00,A,{ang(lat, 2)},N,{ang(lon, 3)},E,{kmh / 1.852:.2f},{f'{course:.2f}' if kmh > 1 else ''},150126,,,A"
    c = 0
    for ch in body: c ^= ord(ch)
    return f"${body}*{c:02X}\r\n".encode()


def main():
    img = flash_image()
    p = subprocess.Popen([os.path.join(Q, "qemu/bin/qemu-system-riscv32"), "-nographic", "-M", "esp32c3", "-drive", f"file={img},if=mtd,format=raw",
                          "-serial", "stdio", "-monitor", "none", "-global", "driver=timer.esp32c3.timg,property=wdt_disable,value=true"],
                         stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, bufsize=0)
    lines, ready = [], threading.Event()


    def reader():
        for raw in iter(p.stdout.readline, b""):
            s = raw.decode("utf-8", "replace").rstrip()
            lines.append(s)
            if s == "READY": ready.set()


    threading.Thread(target=reader, daemon=True).start()
    if not ready.wait(25):
        p.kill(); print("\n".join(lines[-30:])); sys.exit("the chip program did not start")

    lat, utc, n0 = 25.93, 45000, time.time()
    speeds = [60] * 8 + [45, 30, 15, 12, 8, 2] + [0] * 24                      # km/h, one GPS reading a second
    for i, v in enumerate(speeds):
        lat += v / 3.6 / S.M_PER_DEG
        p.stdin.write(nmea(lat, 80.8, v, utc + i)); p.stdin.flush()
        time.sleep(max(0, n0 + i + 1 - time.time()))
    p.kill()
    key = b"SANKET-TEST-KEY-NOT-FOR-PRODUCTS"
    tx = [S.decode(bytes.fromhex(m.group(1)), key) for m in (re.match(r"TX \d+ ([0-9a-f]{60})$", s) for s in lines) if m]
    lamps = [s for s in lines if s.startswith("LAMPS")]
    vec = next((s for s in lines if s.startswith("VECTORS")), "")
    want = [("message vectors match on the chip", vec == "VECTORS 3 of 3"),
            ("the chip reads GPS text and sends signed 30-byte messages", len(tx) >= 5 and all(tx)),
            ("messages say heavy vehicle, slow then stopped, right place", bool(tx) and tx[0] is not None and all(m["vclass"] == 1 for m in tx) and tx[0]["state"] == 1 and tx[-1]["state"] == 2 and abs(tx[-1]["lat"] - lat) < 1e-5),
            ("both lamp outputs blink", sum(s.endswith("1 1") for s in lamps) >= 3 and sum(s.endswith("0 0") for s in lamps) >= 3)]
    out = ["Compiled ESP32-C3 program in Espressif QEMU. Made by: chip emulator (not real hardware, no radio)", ""] + [f"{'pass' if ok else 'FAIL'}  {t}" for t, ok in want] + ["", "--- serial output of the chip"] + lines
    open(os.path.join(R, "evidence", "chip-emulator.txt"), "w").write("\n".join(out) + "\n")
    print("\n".join(out[:7] + [s for s in lines if re.match(r"SANKET|PATHCHECK|VECTOR|STATE", s)] + lines[-6:]))
    sys.exit(not all(ok for _, ok in want))


if __name__ == "__main__": main()
