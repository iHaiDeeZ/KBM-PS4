#!/usr/bin/env bash
# Build the KBM-PS4 app and package it as KBM-PS4/out/KBM-PS4-vXX.YY.pkg (title KBMP00001), with the
# converter (kbm/kbm.bin), the art (assets/, from tools/make_assets.py) and the fonts. Run in WSL.
#   KBM_APP_VERSION=00.07 app/build.sh [clean]
# Then: ~/ps4-kit/scripts/upload.sh out/KBM-PS4-vXX.YY.pkg <console-ip>
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
source "$HOME/ps4-kit/toolchain/env.sh"
VERSION="${KBM_APP_VERSION:-00.10}"
B="$PSB/build/kbm-app"
[ "${1:-}" = clean ] && rm -rf "$B"
export PATH="$PSB/host-tools/bin:$PATH"
need cmake ninja

ps4_cmake -S "$HERE" -B "$B" -G Ninja -DKBM_APP_VERSION="$VERSION" > "$PSB/logs/kbm-app-configure.log" \
    || { tail -30 "$PSB/logs/kbm-app-configure.log"; exit 1; }
ninja -C "$B" -j"$JOBS" > "$PSB/logs/kbm-app-build.log" 2>&1 \
    || { grep -E "error|undefined" "$PSB/logs/kbm-app-build.log" | head -40; exit 1; }

STAGE="$B/stage"
rm -rf "$STAGE"
mkdir -p "$STAGE/sce_sys"
cp "$B/kbm_app_eboot/eboot.bin" "$STAGE/eboot.bin"
cp "$HERE/sce_sys/icon0.png" "$STAGE/sce_sys/"
cp -r "$HERE/assets" "$STAGE/assets"
cp "$ROOT/kbm/kbm.bin" "$STAGE/kbm.bin"
PKG="$(NO_RIGHT_SPRX=1 bash "$PS4_KIT/scripts/make-pkg.sh" "$STAGE" KBMP00001 "KBM-PS4" "$VERSION" KBMPS4APP0 "$PSB/out" | tail -1)"
mkdir -p "$ROOT/out"
NAME="KBM-PS4-v$VERSION.pkg"
cp "$PKG" "$ROOT/out/$NAME"
mkdir -p "$PSB/oelf"
cp "$B/kbm_app_eboot/kbm_app.oelf" "$PSB/oelf/kbm-app-v$VERSION.oelf" 2>/dev/null || true
ls -la "$ROOT/out/$NAME"
