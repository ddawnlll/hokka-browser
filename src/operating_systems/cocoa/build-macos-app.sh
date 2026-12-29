#!/usr/bin/env bash
# ============================================================================
# src/operating_systems/cocoa/build-macos-app.sh — Assemble, ad-hoc sign, validate & zip Hokka.app
# ============================================================================
#
# WHY
#   Builds the native macOS application bundle on a real Apple toolchain
#   (Apple Silicon or Intel macOS) using Goose v2026.5 + wgpu-native v29.0.1.1
#   + AppKit/Metal, validates the bundle, and produces a release ZIP + SHA256.
#
# WHAT
#   1. Downloads pinned wgpu-native v29.0.1.1 for the host macOS arch.
#   2. Compiles src/operating_systems/cocoa/wgpu_renderer.m, src/render/gpu/backend.c and src/operating_systems/cocoa/main.m, linking build/libhokka_core.a
#      and libwgpu_native.a.
#   3. Assembles build/Hokka.app with Info.plist and Resources/welcome.html.
#   4. Ad-hoc signs Hokka.app (non-notarized) and verifies codesign + Mach-O.
#   5. Runs Hokka.app/Contents/MacOS/Hokka --smoke-check on Resources/welcome.html,
#      with and without --no-js (no JS engine created [M:JS_ABI]).
#   6. Packages build/Hokka-v<VERSION>-macos-<arch>.zip + .sha256, with
#      <VERSION> generated from the VERSION file by tools/gen_version.py (#278).
#
# MONOGRAPH   [M:I9] [M:0.5.2§10b] [M:M1c]
# ============================================================================
set -euo pipefail

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "error: build-macos-app.sh must run on macOS (Darwin), not $(uname -s)" >&2
    exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"

# Version inputs from VERSION (#278); fails closed on malformed input or
# a release tag that does not match v+VERSION. Also writes the generated
# hokka_version.h that broker.c includes.
eval "$(python3 "$ROOT_DIR/tools/gen_version.py" --print-vars)"

WGPU_VER="v29.0.1.1"
ARCH="$(uname -m)"

case "$ARCH" in
    arm64)  WGPU_ARCH="aarch64"; PKG_ARCH="arm64" ;;
    x86_64) WGPU_ARCH="x86_64";  PKG_ARCH="x64" ;;
    *)      echo "error: unsupported macOS arch: $ARCH" >&2; exit 1 ;;
esac

WGPU_DIR="$ROOT_DIR/.toolchain/wgpu-${WGPU_VER}-macos-${WGPU_ARCH}"
if [[ ! -f "$WGPU_DIR/lib/libwgpu_native.a" ]]; then
    mkdir -p "$WGPU_DIR"
    ZIP_URL="https://github.com/gfx-rs/wgpu-native/releases/download/${WGPU_VER}/wgpu-macos-${WGPU_ARCH}-release.zip"
    echo "Downloading ${ZIP_URL} ..."
    curl -fsSL "$ZIP_URL" -o "$WGPU_DIR/wgpu.zip"
    unzip -qo "$WGPU_DIR/wgpu.zip" -d "$WGPU_DIR"
    rm -f "$WGPU_DIR/wgpu.zip"
fi

if [[ ! -f "$BUILD_DIR/libhokka_core.a" || ! -f "$BUILD_DIR/libhokka_v8.a" ]]; then
    echo "error: build/libhokka_core.a or build/libhokka_v8.a missing; run 'make core v8-lib' first" >&2
    exit 1
fi

APP_DIR="$BUILD_DIR/Hokka.app"
rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources" "$APP_DIR/Contents/Frameworks"

cp "$WGPU_DIR/lib/libwgpu_native.dylib" "$APP_DIR/Contents/Frameworks/libwgpu_native.dylib"
install_name_tool -id "@rpath/libwgpu_native.dylib" "$APP_DIR/Contents/Frameworks/libwgpu_native.dylib"

SDK_PATH="$(xcrun --show-sdk-path)"
xcrun clang -isysroot "$SDK_PATH" -fobjc-arc -O2 -Wall -Wextra \
    -I"$BUILD_DIR" \
    -I"$ROOT_DIR/src" \
    -I"$ROOT_DIR/src/operating_systems/cocoa" \
    -I"$WGPU_DIR/include" \
    "$ROOT_DIR/src/operating_systems/cocoa/wgpu_renderer.m" \
    "$ROOT_DIR/src/render/gpu/wgpu_present.c" \
    "$ROOT_DIR/src/render/gpu/backend.c" \
    "$ROOT_DIR/src/render/rasterization/cpu/scene_painter.c" \
    "$ROOT_DIR/src/developer_tools/core.c" \
    "$ROOT_DIR/src/developer_tools/ui.c" \
    "$ROOT_DIR/src/developer_tools/html_view.c" \
    "$ROOT_DIR/src/browser/ui/ui_document.c" \
    "$ROOT_DIR/src/browser/ui/ui_shell.c" \
    "$ROOT_DIR/src/developer_tools/host.c" \
    "$ROOT_DIR/src/browser/ui/page_menu.c" \
    "$ROOT_DIR/src/render/compositing/ar_scc.c" \
    "$ROOT_DIR/src/render/compositing/damage.c" \
    "$ROOT_DIR/src/browser/input/page_pointer.c" \
    "$ROOT_DIR/src/base/localization/settings.c" \
    "$ROOT_DIR/src/operating_systems/posix/locale_detect.c" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaSidebar.m" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaCommandLine.m" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaMemoryHistory.c" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaMemoryPanel.m" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaDevToolsView.m" \
    "$ROOT_DIR/src/operating_systems/cocoa/HokkaShellLayer.m" \
    "$ROOT_DIR/src/operating_systems/cocoa/main.m" \
    "$ROOT_DIR/src/networking/broker.c" \
    "$BUILD_DIR/libhokka_v8.a" \
    "$BUILD_DIR/libhokka_core.a" \
    -L"$APP_DIR/Contents/Frameworks" \
    -lwgpu_native \
    -Wl,-rpath,@executable_path/../Frameworks \
    -framework Cocoa \
    -framework QuartzCore \
    -framework Metal \
    -framework CoreText \
    -framework CoreGraphics \
    -framework ImageIO \
    -framework Foundation \
    -framework IOKit \
    -framework UniformTypeIdentifiers \
    -lcurl \
    -lz \
    -lc++ \
    -lm \
    -o "$APP_DIR/Contents/MacOS/Hokka"

cp "$ROOT_DIR/src/operating_systems/cocoa/Info.plist" "$APP_DIR/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $HOKKA_VERSION_CORE" "$APP_DIR/Contents/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $HOKKA_VERSION_BUILD" "$APP_DIR/Contents/Info.plist"
cp "$ROOT_DIR/tests/fixtures/welcome.html" "$APP_DIR/Contents/Resources/welcome.html"

# Ad-hoc sign (non-notarized; no Developer ID credentials available in CI).
codesign --force --deep --sign - "$APP_DIR"
codesign --verify --deep --strict "$APP_DIR"

echo "--- Mach-O & Bundle Validation ---"
file "$APP_DIR/Contents/MacOS/Hokka"
otool -L "$APP_DIR/Contents/MacOS/Hokka"
"$APP_DIR/Contents/MacOS/Hokka" --smoke-check "$APP_DIR/Contents/Resources/welcome.html"
"$APP_DIR/Contents/MacOS/Hokka" --smoke-check "$APP_DIR/Contents/Resources/welcome.html" --no-js

ZIP_NAME="Hokka-v${HOKKA_VERSION_FULL}-macos-${PKG_ARCH}.zip"
(cd "$BUILD_DIR" && ditto -c -k --sequesterRsrc --keepParent "Hokka.app" "$ZIP_NAME")
(cd "$BUILD_DIR" && shasum -a 256 "$ZIP_NAME" > "${ZIP_NAME}.sha256")
cat "$BUILD_DIR/${ZIP_NAME}.sha256"
ls -lh "$BUILD_DIR/$ZIP_NAME" "$APP_DIR/Contents/MacOS/Hokka"
