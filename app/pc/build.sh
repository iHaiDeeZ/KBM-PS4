#!/usr/bin/env bash
# Build the PC preview and render every screen state to app/pc/out/*.png (run in WSL).
#   app/pc/build.sh [state...]
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
APP="$(dirname "$HERE")"
mkdir -p "$HERE/out" "$HERE/fake/data/kbm" "$HERE/app0"
g++ -std=c++17 -O2 -Wall -Wno-unused-function -I"$APP/src" \
    "$APP/src/gfx.cpp" "$APP/src/app.cpp" "$HERE/pc_main.cpp" -o "$HERE/kbm_preview"
# app0: the assets and the converter, as in the pkg
rm -rf "$HERE/app0/assets"
cp -r "$APP/assets" "$HERE/app0/assets"
cp "$APP/../kbm/kbm.bin" "$HERE/app0/kbm.bin"
# the converter's files as they were on the console
[ -f "$HERE/fake/data/kbm/config.ini" ] || cp "$APP/../kbm/config.ini" "$HERE/fake/data/kbm/config.ini" 2>/dev/null || true
[ -f "$HERE/fake/data/kbm/kbm.log" ] || cp "$APP/../kbm/kbm8.log" "$HERE/fake/data/kbm/kbm.log" 2>/dev/null || true
STATES=("$@")
[ ${#STATES[@]} -gt 0 ] || STATES=(home home-stopped home-toast bindings bindings-dpad rebind-listen rebind-got picker mouse tester devices)
"$HERE/kbm_preview" "$HERE/app0/" "$HERE/fake" "$HERE/out" "${STATES[@]}"
