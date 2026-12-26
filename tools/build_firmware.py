"""Compiles the ESP32-C3 programs side by side, checks warnings and size, copies the .bin files.  Run: make firmware"""
import os, re, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
P = os.path.join(R, "firmware/targets/esp32c3"); PIO = os.path.join(R, ".venv/bin/pio" if os.name != "nt" else ".venv/Scripts/pio.exe")
ENVS = ["sanket", "laptop", "testprogram", "emulator"]
for e in ENVS: subprocess.run([PIO, "pkg", "install", "-d", P, "-e", e], capture_output=True)
def one(e): return subprocess.run([PIO, "run", "-j", str(max(2, (os.cpu_count() or 4) // 3)), "-d", P, "-e", e], capture_output=True, text=True)
with ThreadPoolExecutor(4) as ex: res = list(ex.map(one, ENVS))
# warnings count only for files compiled now: compile the core again on its own, with warnings as errors, for the record
g = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(R, ".toolchains/platformio/packages")) for f in fs if re.fullmatch(r"riscv32-esp-elf-g\+\+(\.exe)?", f) and d.endswith("bin")][0]
core = sorted(f for f in os.listdir(os.path.join(R, "firmware/core")) if f.endswith(".cpp"))
def cc(f): return f, subprocess.run([g, "-std=gnu++17", "-march=rv32imc", "-Os", "-Wall", "-Wextra", "-Werror", "-fno-exceptions", "-fno-rtti", "-I" + os.path.join(R, "firmware/core"), "-I" + os.path.join(R, "firmware/hal"), "-c", os.path.join(R, "firmware/core", f), "-o", os.devnull], capture_output=True, text=True)
with ThreadPoolExecutor(6) as ex: cres = list(ex.map(cc, core))
out, bad = ["ESP32-C3 build (Arduino-ESP32 2.0.17, GCC 8.4 RISC-V)", ""], 0
clean = all(r.returncode == 0 for _, r in cres); bad += not clean
out.append(f"{'pass' if clean else 'FAIL'}  core/ compiles for the chip with all warnings treated as errors ({len(core)} files)")
os.makedirs(os.path.join(R, "firmware/bin"), exist_ok=True)
for e, r in zip(ENVS, res):
    m = re.search(r"Flash:.*?used (\d+) bytes from (\d+)", r.stdout); q = re.search(r"RAM:.*?used (\d+) bytes from (\d+)", r.stdout)
    good = r.returncode == 0 and m and int(m.group(1)) <= int(m.group(2)); bad += not good
    out.append(f"{'pass' if good else 'FAIL'}  {e}: " + (f"program {int(m.group(1)) / 1024:.0f} KB of a {int(m.group(2)) / 1024:.0f} KB slot, memory {int(q.group(1)) / 1024:.0f} KB of {int(q.group(2)) / 1024:.0f} KB" if good else "did not compile\n" + "\n".join(l for l in (r.stdout + r.stderr).splitlines() if "error" in l)[:1500]))
    if good: shutil.copy(os.path.join(R, "build/pio", e, "firmware.bin"), os.path.join(R, "firmware/bin", f"sanket-{e}.bin"))
for f in ("bootloader.bin", "partitions.bin"): shutil.copy(os.path.join(R, "build/pio/sanket", f), os.path.join(R, "firmware/bin", f))
end = max(int(l.split(",")[3], 16) + int(l.split(",")[4], 16) for l in open(os.path.join(P, "partitions.csv")) if l.strip() and l[0] != "#")
ok4 = end <= 4 * 1024 * 1024; bad += not ok4
out.append(f"{'pass' if ok4 else 'FAIL'}  flash plan ends at {end / 1048576:.2f} MB of 4 MB: 2 x 1.38 MB programs, 0.63 MB voices, 0.20 MB safe places, 0.10 MB log")
open(os.path.join(R, "evidence/firmware-build.txt"), "w").write("\n".join(out) + "\n"); print("\n".join(out)); sys.exit(bool(bad))
