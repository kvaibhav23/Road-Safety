#!/usr/bin/env bash
# Installs every build tool INSIDE this folder (.venv and .toolchains). Nothing is installed system-wide.
# Usage: tools/setup.sh [python] [emsdk] [pio] [studio] [qemu]     no argument = everything except qemu
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"; T="$ROOT/.toolchains"; mkdir -p "$T"
WHAT="${*:-python emsdk pio studio}"
EMSDK_VERSION=4.0.10
has() { [[ " $WHAT " == *" $1 "* ]]; }

make_venv() {
  if [ ! -x .venv/bin/python ]; then
    if command -v uv >/dev/null; then uv venv -q --python 3.12 .venv
    else python3 -m venv .venv; fi
  fi
}
pipi() { if command -v uv >/dev/null; then uv pip install -q --python .venv/bin/python "$@"; else .venv/bin/python -m pip install -q "$@"; fi; }

make_venv
if has python; then echo "== Python packages (CAD, drawings, charts)"; pipi -r tools/requirements.txt; fi
if has pio; then echo "== PlatformIO"; pipi "platformio>=6.1.16" pip; fi
if has emsdk; then
  echo "== Emscripten $EMSDK_VERSION"
  [ -d "$T/emsdk" ] || git clone -q --depth 1 https://github.com/emscripten-core/emsdk.git "$T/emsdk"
  PY="$ROOT/.venv/bin/python"
  (cd "$T/emsdk" && EMSDK_PYTHON="$PY" "$PY" emsdk.py install "$EMSDK_VERSION" && EMSDK_PYTHON="$PY" "$PY" emsdk.py activate "$EMSDK_VERSION") >"$T/emsdk.log" 2>&1 || { tail -20 "$T/emsdk.log"; exit 1; }
fi
if has studio && [ -f studio/package.json ]; then echo "== Studio packages"; (cd studio && npm install --no-audit --no-fund); fi
echo "Setup finished: $WHAT"
