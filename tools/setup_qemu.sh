#!/usr/bin/env bash
# Optional: Espressif's QEMU for the ESP32-C3, kept inside .toolchains/qemu. Tested on an Apple-silicon Mac.
# On Linux take the matching archive from https://github.com/espressif/qemu/releases and install libpixman, libgcrypt and SDL2.
set -euo pipefail
cd "$(dirname "$0")/.."
Q="$PWD/.toolchains/qemu"; mkdir -p "$Q/lib" "$Q/pkg"
V=esp-develop-9.2.2-20261109
if [ ! -x "$Q/qemu/bin/qemu-system-riscv32" ]; then
  curl -sfL "https://github.com/espressif/qemu/releases/download/$V/qemu-riscv32-softmmu-esp_develop_9.2.2_20261109-aarch64-apple-darwin.tar.xz" -o "$Q/q.tar.xz"
  tar xf "$Q/q.tar.xz" -C "$Q"
fi
fetch() {      # conda-forge builds, unpacked here, nothing installed system-wide
  URL=$("$PWD/.venv/bin/python" - "$1" <<'P'
import json, sys, urllib.request
n = sys.argv[1]
d = json.load(urllib.request.urlopen(f"https://api.anaconda.org/package/conda-forge/{n}/files", timeout=60))
f = [x for x in d if x["attrs"].get("subdir") == "osx-arm64" and x["basename"].endswith(".conda")]
f.sort(key=lambda x: x["upload_time"])
print("https:" + f[-1]["download_url"])
P
)
  D="$Q/pkg/$1"; mkdir -p "$D"
  curl -sfL "$URL" -o "$D/p.conda"
  (cd "$D" && unzip -qo p.conda && for t in pkg-*.tar.zst; do tar xf "$t"; done)
  cp -a "$D"/lib/*.dylib "$Q/lib/"
}
pids=()
for p in pixman libgcrypt-lib libgpg-error libintl libiconv sdl2; do fetch "$p" & pids+=($!); done
for i in "${pids[@]}"; do wait "$i"; done
DYLD_FALLBACK_LIBRARY_PATH="$Q/lib" "$Q/qemu/bin/qemu-system-riscv32" --version | head -1
