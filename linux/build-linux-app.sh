#!/usr/bin/env bash
# ============================================================================
# linux/build-linux-app.sh — Build native Linux X11 + Cairo Hokka shell
# ============================================================================
#
# WHY
#   Builds build/hokka-linux using Goose v2026.5, prebuilt rusty_v8 v136.0.0,
#   libX11, and libcairo with the full 9-panel DevTools UI [M:Y5] [M:I9].
#
# WHAT
#   1. Verifies Linux host and `pkg-config --exists x11 cairo`.
#   2. Ensures build/libhokka_core.a and build/libhokka_v8.a are built.
#   3. Compiles linux/hokka_linux.c + host/{net_broker,scene_painter,
#      devtools_core,devtools_ui,devtools_html,chrome_doc,chrome_shell}.c
#      into build/hokka-linux.
#   4. Runs build/hokka-linux --smoke-check fixtures/welcome.html, with and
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

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
mkdir -p "$BUILD_DIR"

make -C "$ROOT_DIR" core v8-lib

X11_CAIRO_CFLAGS="$(pkg-config --cflags x11 cairo)"
X11_CAIRO_LIBS="$(pkg-config --libs x11 cairo)"
HB_LIBS="$(pkg-config --libs harfbuzz freetype2)"
PNG_LIBS="$(pkg-config --libs libpng 2>/dev/null || true)"
JPEG_LIBS="$(pkg-config --libs libjpeg 2>/dev/null || true)"

CC="${CC:-cc}"
"$CC" -O2 -Wall -Wextra -std=c11 -D_XOPEN_SOURCE=700 \
    -I"$BUILD_DIR" \
    -I"$ROOT_DIR/core" \
    -I"$ROOT_DIR/host" \
    $X11_CAIRO_CFLAGS \
    "$ROOT_DIR/linux/hokka_linux.c" \
    "$ROOT_DIR/host/net_broker.c" \
    "$ROOT_DIR/host/scene_painter.c" \
    "$ROOT_DIR/host/devtools_core.c" \
    "$ROOT_DIR/host/devtools_ui.c" \
    "$ROOT_DIR/host/devtools_html.c" \
    "$ROOT_DIR/host/chrome_doc.c" \
    "$ROOT_DIR/host/chrome_shell.c" \
    "$ROOT_DIR/host/devtools_host.c" \
    "$ROOT_DIR/host/page_menu.c" \
    "$ROOT_DIR/host/page_pointer.c" \
    "$ROOT_DIR/host/l10n_settings.c" \
    "$ROOT_DIR/host/l10n_detect_posix.c" \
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

"$BUILD_DIR/hokka-linux" --smoke-check "$ROOT_DIR/fixtures/welcome.html"
"$BUILD_DIR/hokka-linux" --smoke-check "$ROOT_DIR/fixtures/welcome.html" --no-js
ls -lh "$BUILD_DIR/hokka-linux"
