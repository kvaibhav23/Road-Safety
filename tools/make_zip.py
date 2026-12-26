"""Makes build/SANKET-submission.zip: everything git tracks plus the built web app. No node_modules, caches or secrets."""
import pathlib, re, subprocess, sys, zipfile
R = pathlib.Path(__file__).resolve().parent.parent
files = [f for f in subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=R, capture_output=True, text=True, check=True).stdout.split("\0") if f and (R / f).is_file()]
dist = [str(p.relative_to(R)) for p in (R / "studio/dist").rglob("*") if p.is_file()]
if not dist: sys.exit("Run make studio-build first")
bad = [f for f in files if re.search(r"(^|/)(\.env|.*\.pem|.*\.key|id_rsa.*|credentials.*)$", f)]
if bad: sys.exit(f"Looks like a secret, not packed: {bad}")
out = R / "build/SANKET-submission.zip"
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in sorted(set(files + dist)):
        i = zipfile.ZipInfo.from_file(R / f, "sanket/" + pathlib.Path(f).as_posix()); i.compress_type = zipfile.ZIP_DEFLATED; z.writestr(i, (R / f).read_bytes())
print(f"{out.relative_to(R)}: {len(files) + len(dist)} files, {out.stat().st_size / 1e6:.1f} MB")
