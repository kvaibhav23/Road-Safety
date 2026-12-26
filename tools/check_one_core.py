"""Acceptance check 1: the alert rule lives only in firmware/core (and in reference/, the older Python study).

Looks through every source file outside those folders for the names and numbers of the alert rule,
and for any place that chooses a warning clip. Showing a number is allowed; deciding with it is not."""
import pathlib, re, subprocess, sys
import yaml

root = pathlib.Path(__file__).resolve().parent.parent
rule = set(yaml.safe_load((root / "data/constants.yaml").read_text())["alert"])
skip = ("firmware/core/", "reference/", "data/", "docs/", "evidence/", "build/", "drawings/", "cad/", "third_party/", "studio/dist/", "studio/public/", "studio/src/generated/", "studio/src/wasm/")
files = subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=root, capture_output=True, text=True, check=True).stdout.split("\n")
files = [f for f in files if re.search(r"\.(cpp|h|ts|tsx|js|mjs|py)$", f) and not any(s in f for s in skip) and not f.endswith("_gen.h") and f != "tools/check_one_core.py" and (root / f).exists()]
name = re.compile(r"\b(" + "|".join(sorted(rule)) + r")\b")
decide = re.compile(r"(<=|>=|(?<![=<>-])[<>](?![=<>/])).*|\bif\b|\?")
clip = re.compile(r"\b(playClip|play)\s*\(\s*(Clip::|sanket::Clip::)(STOPPED_AHEAD|SLOW_AHEAD|BRAKE_NOW)")
bad, shown = [], []
for f in files:
    for i, line in enumerate((root / f).read_text(errors="replace").split("\n"), 1):
        code = re.sub(r"//.*$", "", line)
        if clip.search(code): bad.append((f, i, line.strip()))
        for m in name.finditer(code):
            near = code[max(0, m.start() - 40):m.end() + 25]
            test = "/tests.cpp" in f or f.startswith("studio/test/") or f.startswith("tools/gen_")
            uses = re.search(r"(<|>|<=|>=|==)\s*(C\.|k::)?(alert\.|alert::)?" + m[1] + r"\b|\b" + m[1] + r"\b\s*(<|>|<=|>=|==)(?!/)", near)
            (bad if uses and not test else shown).append((f, i, line.strip()))
print(f"Searched {len(files)} files outside firmware/core and reference for {len(rule)} rule values and for code that picks a warning.")
for f, i, line in dict.fromkeys(shown): print(f"  only shown or tested: {f}:{i}: {line[:110]}")
for f, i, line in dict.fromkeys(bad): print(f"  RULE OUTSIDE THE CORE: {f}:{i}: {line[:140]}")
core = sum(len(name.findall(p.read_text())) for p in (root / "firmware/core").glob("*.cpp"))
print(f"  used in firmware/core: {core} times")
print("RESULT", "FAIL" if bad or not core else "ALL OK, one set of alert code")
sys.exit(1 if bad or not core else 0)
