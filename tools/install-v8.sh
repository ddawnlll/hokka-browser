#!/usr/bin/env bash
# ============================================================================
# tools/install-v8.sh — Pinned prebuilt rusty_v8 installer & verifier
# ============================================================================
#
# WHY
#   Hokka pins an exact prebuilt V8 archive release (toolchain/v8-version.txt,
#   matching `v8 = "=136.0.0"` in src/services/javascript/v8_host/Cargo.toml) and verifies every
#   downloaded archive against toolchain/SHA256SUMS, avoiding multi-hour
#   V8_FROM_SOURCE builds [M:Y4] [M:M3] [M:0.5.2§3.3].
#
# WHAT
#   1. Rejects V8_FROM_SOURCE=1/true/yes so builds never compile V8 from source.
#   2. Honours HOKKA_V8_PREBUILT_LIB when set (verifies file exists; skips
#      rusty_v8 download so callers can skip Cargo).
#   3. Honours HOKKA_V8_ARCHIVE_OVERRIDE when set (skips download, prints its
#      resolved absolute path on stdout).
#   4. Downloads and SHA-256 verifies the official denoland/rusty_v8 static
#      archive (.a.gz, consumed directly by v8 build.rs via RUSTY_V8_ARCHIVE).
#   5. Prints ONLY the absolute path for RUSTY_V8_ARCHIVE on stdout; all
#      diagnostics go to stderr.
#
# MONOGRAPH   [M:Y4] [M:M3] [M:0.5.2§3.3]
# ============================================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIN_FILE="$ROOT_DIR/toolchain/v8-version.txt"
SUM_FILE="$ROOT_DIR/toolchain/SHA256SUMS"

# Never allow V8_FROM_SOURCE builds when resolving the pinned prebuilt archive.
case "${V8_FROM_SOURCE:-}" in
    1|true|yes|TRUE|YES)
        echo "error: V8_FROM_SOURCE must not be set (Hokka uses pinned prebuilt V8)" >&2
        exit 1
        ;;
esac

# Resolve an existing path to a clean absolute path.
resolve_abs_file() {
    local p="$1"
    local dir base
    dir="$(cd "$(dirname "$p")" && pwd)"
    base="$(basename "$p")"
    printf '%s/%s' "$dir" "$base"
}

# Verify SHA-256 digest of a file against expected hex digest.
verify_sha256() {
    local file="$1"
    local expected="$2"
    local actual
    if command -v sha256sum >/dev/null 2>&1; then
        actual="$(sha256sum "$file" | awk '{ print $1 }')"
    elif command -v shasum >/dev/null 2>&1; then
        actual="$(shasum -a 256 "$file" | awk '{ print $1 }')"
    else
        echo "error: neither sha256sum nor shasum is available to verify $file" >&2
        exit 1
    fi
    if [[ "$actual" != "$expected" ]]; then
        echo "error: SHA-256 mismatch for $(basename "$file")" >&2
        echo "  expected: $expected" >&2
        echo "  actual:   $actual" >&2
        return 1
    fi
    return 0
}

if [[ -n "${HOKKA_V8_PREBUILT_LIB:-}" ]]; then
    if [[ ! -f "$HOKKA_V8_PREBUILT_LIB" ]]; then
        echo "error: HOKKA_V8_PREBUILT_LIB does not point to a file: $HOKKA_V8_PREBUILT_LIB" >&2
        exit 1
    fi
    prebuilt_abs="$(resolve_abs_file "$HOKKA_V8_PREBUILT_LIB")"
    echo "Using prebuilt hokka_v8 library: $prebuilt_abs (skipping rusty_v8 download)" >&2
    exit 0
fi

if [[ -n "${HOKKA_V8_ARCHIVE_OVERRIDE:-}" ]]; then
    if [[ ! -f "$HOKKA_V8_ARCHIVE_OVERRIDE" ]]; then
        echo "error: HOKKA_V8_ARCHIVE_OVERRIDE does not point to a file: $HOKKA_V8_ARCHIVE_OVERRIDE" >&2
        exit 1
    fi
    override_abs="$(resolve_abs_file "$HOKKA_V8_ARCHIVE_OVERRIDE")"
    echo "Using HOKKA_V8_ARCHIVE_OVERRIDE: $override_abs" >&2
    printf '%s\n' "$override_abs"
    exit 0
fi

if [[ ! -f "$PIN_FILE" ]]; then
    echo "error: missing V8 pin file: $PIN_FILE" >&2
    exit 1
fi

VERSION="$(tr -d '[:space:]' < "$PIN_FILE")"
if [[ -z "$VERSION" ]]; then
    echo "error: empty V8 pin file: $PIN_FILE" >&2
    exit 1
fi

OS="$(uname -s)"
ARCH="$(uname -m)"
case "$OS:$ARCH" in
    Linux:x86_64)   TARGET="x86_64-unknown-linux-gnu" ;;
    Darwin:arm64)   TARGET="aarch64-apple-darwin" ;;
    Darwin:x86_64)  TARGET="x86_64-apple-darwin" ;;
    *)
        echo "error: unsupported host platform for pinned V8 $VERSION: $OS/$ARCH" >&2
        exit 1
        ;;
esac

ARCHIVE="librusty_v8_release_${TARGET}.a.gz"
INSTALL_ROOT="$ROOT_DIR/.toolchain/v8-${VERSION}"
ARCHIVE_PATH="$INSTALL_ROOT/$ARCHIVE"
DL_DIR="$ROOT_DIR/.toolchain/downloads"
DL_PATH="$DL_DIR/$ARCHIVE"

EXPECTED_HASH="$(awk -v f="$ARCHIVE" '$2 == f { print $1 }' "$SUM_FILE")"
if [[ -z "$EXPECTED_HASH" ]]; then
    echo "error: no SHA-256 entry for $ARCHIVE in $SUM_FILE" >&2
    exit 1
fi

if [[ -f "$ARCHIVE_PATH" ]]; then
    if ! verify_sha256 "$ARCHIVE_PATH" "$EXPECTED_HASH"; then
        rm -f "$ARCHIVE_PATH"
    fi
fi

if [[ ! -f "$ARCHIVE_PATH" ]]; then
    mkdir -p "$DL_DIR" "$INSTALL_ROOT"
    if [[ -f "$DL_PATH" ]]; then
        if ! verify_sha256 "$DL_PATH" "$EXPECTED_HASH"; then
            rm -f "$DL_PATH"
        fi
    fi
    if [[ ! -f "$DL_PATH" ]]; then
        URL="https://github.com/denoland/rusty_v8/releases/download/${VERSION}/${ARCHIVE}"
        echo "Downloading ${URL} ..." >&2
        curl -fsSL "$URL" -o "$DL_PATH"
        if ! verify_sha256 "$DL_PATH" "$EXPECTED_HASH"; then
            rm -f "$DL_PATH"
            exit 1
        fi
    fi
    cp -f "$DL_PATH" "$ARCHIVE_PATH"
fi

echo "Verified prebuilt V8 archive: $ARCHIVE_PATH" >&2
printf '%s\n' "$ARCHIVE_PATH"
