#!/usr/bin/env bash
# Acceptance check 2: change one number, rebuild, and see the web app change.
# Works in a separate copy (build/prove), so the project itself is never touched.
set -euo pipefail
cd "$(dirname "$0")/.."; ROOT="$PWD"; NEW="${1:-10}"; T="$ROOT/build/prove"; mkdir -p "$T"
rsync -a --delete --exclude .git --exclude build --exclude .toolchains --exclude .venv --exclude node_modules --exclude dist --exclude .pio --exclude evidence ./ "$T/copy/"
mkdir -p "$T/copy/evidence"; for l in .toolchains .venv studio/node_modules; do ln -sfn "$ROOT/$l" "$T/copy/$l"; done
cd "$T/copy"
perl -pi -e "s/^(\s*first_voice_s:\s*)[\d.]+/\${1}$NEW/" data/constants.yaml
.venv/bin/python tools/gen_constants.py >/dev/null
tools/build_wasm.sh >/dev/null
(cd studio && node copy-assets.mjs && npx vite build >/dev/null 2>&1)
{ echo "Change one number, rebuild, look at the web app. Made by: simulation, real firmware"
  echo "Only difference from the project:"; diff "$ROOT/data/constants.yaml" data/constants.yaml || true
  echo; echo "Before, alert.first_voice_s as in the project:"; (cd "$ROOT/studio" && node test/app.mjs "" firstvoice | grep "first voice")
  echo "After, alert.first_voice_s = $NEW:"; (cd studio && node test/app.mjs "" firstvoice | grep "first voice"); } | tee "$ROOT/evidence/change-one-number.txt"
