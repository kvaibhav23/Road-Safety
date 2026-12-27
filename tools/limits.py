"""Measures the known weak spots, so nobody has to guess. Uses separate copies in build/limits; the project itself is not changed.  Run: make limits
  evidence/long-stop.csv     what the 1 % radio limit costs when a vehicle stands for 20 minutes
  evidence/hard-brake.csv    S11 with different gaps, with and without the early message after hard braking
  evidence/side-limit.csv    would a tighter side limit stop the wrong warnings for a vehicle parked 18 m beside the road?"""
import concurrent.futures as F, os, pathlib, re, shutil, subprocess
R = pathlib.Path(__file__).resolve().parent.parent; W = R / "build/limits"; CXX = os.environ.get("CXX", "c++")


def build(name, change=None):
    d = W / name; shutil.rmtree(d, ignore_errors=True); shutil.copytree(R / "firmware", d, ignore=shutil.ignore_patterns("bin", "wokwi", "esp32c3", "third_party"))
    if change:
        f, a, b = change; p = d / f; s = p.read_text(); n = re.sub(a, b, s, count=1); assert n != s, change; p.write_text(n)
    src = [*sorted((d / "core").glob("*.cpp")), *sorted((d / "targets/sim").glob("*.cpp")), d / "targets/host/main.cpp"]
    subprocess.run([CXX, "-std=c++17", "-O2", f"-I{d}/core", f"-I{d}/hal", f"-I{d}/targets/sim", f"-I{d}/targets/host", *map(str, src), "-pthread", "-o", str(d / "sanket")], check=True)
    return d / "sanket"


def run(exe, *a): return subprocess.run([str(exe), *map(str, a)], check=True, capture_output=True, text=True).stdout.strip().split("\n")


limits = [20, 17, 15, 12]
jobs = {"now": None, "no-early-message": ("core/state.cpp", r"brakeTell_ = highway_;", "brakeTell_ = false;"), **{f"side{m}": ("core/constants.h", r"lateral_limit_m = 20\b", f"lateral_limit_m = {m}") for m in limits[1:]}}
with F.ThreadPoolExecutor(3) as ex: exe = dict(zip(jobs, ex.map(lambda k: build(k, jobs[k]), jobs)))
E = R / "evidence"
E.joinpath("long-stop.csv").write_text("\n".join(run(exe["now"], "longstop", 1000)) + "\n")
a, b = run(exe["no-early-message"], "gaps", 200), run(exe["now"], "gaps", 200)
E.joinpath("hard-brake.csv").write_text("\n".join(["early_message," + a[0], *("no," + x for x in a[1:]), *("yes," + x for x in b[1:])]) + "\n")
rows = ["side_limit_m,metres_beside,runs,warned_percent,made_by"]
for m in limits: rows += [f"{m}," + x for x in run(exe["now" if m == 20 else f"side{m}"], "beside", 1000)[1:]]
E.joinpath("side-limit.csv").write_text("\n".join(rows) + "\n")
for f in ("long-stop.csv", "hard-brake.csv", "side-limit.csv"): print(f"\n{f}\n" + "\n".join(x.replace(',"simulation, real firmware"', "") for x in E.joinpath(f).read_text().split("\n")))
