#!/usr/bin/env bash
# Compiles the firmware core and the virtual world to WebAssembly.  build_wasm.sh [OUTPUT_DIR]
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${1:-studio/src/wasm}"; O="build/w"; mkdir -p "$OUT" "$O"
export EMSDK_PYTHON="$PWD/.venv/bin/python" EM_CONFIG="$PWD/.toolchains/emsdk/.emscripten"
EMCC="$PWD/.toolchains/emsdk/upstream/emscripten/em++"
COMMIT="$(git rev-parse --short HEAD 2>/dev/null || echo none)"
FL=(-std=c++17 -O3 -fno-exceptions -fno-rtti -Wall -Wextra "-DCOMMIT=\"$COMMIT\"" -Ifirmware/core -Ifirmware/hal -Ifirmware/targets/sim -Ifirmware/targets/host)
export EMCC PYTHONWARNINGS=ignore
pids=()
for f in firmware/core/*.cpp firmware/targets/sim/*.cpp firmware/targets/wasm/exports.cpp; do "$EMCC" "${FL[@]}" -c "$f" -o "$O/$(basename "$f" .cpp).o" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
"$EMCC" -O3 "$O"/*.o -o "$OUT/sanket.js" -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=262144 \
  -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,HEAPF64,UTF8ToString
ls -la "$OUT" | awk 'NR>1{print $5,$9}' | grep sanket
