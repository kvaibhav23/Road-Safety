"""Runs the host test program in parallel parts and writes one report.  python tools/run_tests.py build/tests OUT.txt"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

exe, out = sys.argv[1:3]
names = [n for n in subprocess.run([exe, "-ltc"], capture_output=True, text=True).stdout.splitlines() if n and not n.startswith(("[", "="))]


def one(name):
    pat = re.sub(r"[,\\]", "*", name)                       # doctest splits filters at commas
    r = subprocess.run([exe, f"-tc={pat}"], capture_output=True, text=True)
    m = re.search(r"assertions:\s*(\d+) \|\s*(\d+) passed", r.stdout)
    n = int(m.group(1)) if m else 0
    return name, r.returncode == 0 and n > 0, n, re.findall(r"MESSAGE: (.*)", r.stdout), r.stdout + r.stderr


with ThreadPoolExecutor(max(1, (os.cpu_count() or 4) - 1)) as ex:
    res = list(ex.map(one, names))
lines = ["Host tests of the firmware core (compiled for the laptop, memory and undefined-behaviour checks on)", ""]
for name, ok, n, msgs, text in res:
    lines.append(f"{'pass' if ok else 'FAIL'}  {name}  ({n} checks)")
    lines += [f"        {m}" for m in msgs]
    if not ok:
        lines += ["        " + x for x in text.splitlines() if "ERROR" in x or "values" in x or "runtime error" in x]
bad = sum(not r[1] for r in res)
lines += ["", f"{len(res) - bad} of {len(res)} tests pass, {sum(r[2] for r in res)} checks"]
os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
with open(out, "w") as f:
    f.write("\n".join(lines) + "\n")
print("\n".join(lines))
sys.exit(bool(bad))
