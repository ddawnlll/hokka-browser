#!/usr/bin/env bash
# ============================================================================
# src/operating_systems/src/operating_systems/linux/build-linux-app.sh — Build native Linux X11 + Cairo Hokka shell
# ============================================================================
#
# WHY
#   Builds build/hokka-linux using Goose v2026.5, prebuilt rusty_v8 v136.0.0,
#   libX11, and libcairo with the full 9-panel DevTools UI [M:Y5] [M:I9].
#
# WHAT
#   1. Verifies Linux host and `pkg-config --exists x11 cairo`.
#   2. Ensures build/libhokka_core.a and build/libhokka_v8.a are built.
#   3. Compiles src/operating_systems/linux/main.c + src/{networking/broker,rasterization/cpu/scene_painter,
#      developer_tools/{core,ui,html_view},browser_interface/{chrome_document,chrome_shell}}.c
#      into build/hokka-linux.
#   4. Runs build/hokka-linux --smoke-check tests/fixtures/welcome.html, with and
#      without --no-js (no JS engine created [M:JS_ABI]).
#
# MONOGRAPH   [M:Y5] [M:I9] [M:0.5.2§10b]
# ============================================================================
set -euo pipefail

if [[ "$(uname -s)" != "Linux" ]]; then
    echo "error: build-linux-app.sh must run on Linux, not $(uname -s)" >&2
    exit 1
fi

if ! pkg-config --exists x11 cairo; then
    echo "error: x11 and cairo development packages are required (e.g. apt install libx11-dev libcairo2-dev)" >&2
    exit 1
fi

if ! pkg-config --exists harfbuzz freetype2; then
    echo "error: harfbuzz and freetype2 development packages are required" >&2
    exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
mkdir -p "$BUILD_DIR"

make -C "$ROOT_DIR" core v8-lib

# Version header from VERSION (#278) for broker.c's product token.
python3 "$ROOT_DIR/tools/gen_version.py" --out "$BUILD_DIR/hokka_version.h"

X11_CAIRO_CFLAGS="$(pkg-config --cflags x11 cairo)"
X11_CAIRO_LIBS="$(pkg-config --libs x11 cairo)"
HB_LIBS="$(pkg-config --libs harfbuzz freetype2)"
PNG_LIBS="$(pkg-config --libs libpng 2>/dev/null || true)"
JPEG_LIBS="$(pkg-config --libs libjpeg 2>/dev/null || true)"

CC="${CC:-cc}"
"$CC" -O2 -Wall -Wextra -std=c11 -D_XOPEN_SOURCE=700 \
    -I"$BUILD_DIR" \
    -I"$ROOT_DIR/src" \
    $X11_CAIRO_CFLAGS \
    "$ROOT_DIR/src/operating_systems/linux/main.c" \
    "$ROOT_DIR/src/networking/broker.c" \
    "$ROOT_DIR/src/rasterization/cpu/scene_painter.c" \
    "$ROOT_DIR/src/developer_tools/core.c" \
    "$ROOT_DIR/src/developer_tools/ui.c" \
    "$ROOT_DIR/src/developer_tools/html_view.c" \
    "$ROOT_DIR/src/browser_interface/chrome_document.c" \
    "$ROOT_DIR/src/browser_interface/chrome_shell.c" \
    "$ROOT_DIR/src/developer_tools/host.c" \
    "$ROOT_DIR/src/browser_interface/page_menu.c" \
    "$ROOT_DIR/src/input/page_pointer.c" \
    "$ROOT_DIR/src/localization/settings.c" \
    "$ROOT_DIR/src/operating_systems/posix/locale_detect.c" \
    "$BUILD_DIR/libhokka_v8.a" \
    "$BUILD_DIR/libhokka_core.a" \
    $X11_CAIRO_LIBS \
    $HB_LIBS \
    $PNG_LIBS \
    $JPEG_LIBS \
    -lcurl \
    -lstdc++ \
    -lpthread \
    -ldl \
    -lm \
    -o "$BUILD_DIR/hokka-linux"

"$BUILD_DIR/hokka-linux" --smoke-check "$ROOT_DIR/tests/fixtures/welcome.html"
"$BUILD_DIR/hokka-linux" --smoke-check "$ROOT_DIR/tests/fixtures/welcome.html" --no-js
ls -lh "$BUILD_DIR/hokka-linux"
