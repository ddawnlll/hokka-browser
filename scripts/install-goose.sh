#!/usr/bin/env bash
# ============================================================================
# scripts/install-goose.sh — Pinned Goose compiler installer & version verifier
# ============================================================================
#
# WHY
#   Hokka pins an exact Goose compiler release (toolchain/goose-version.txt)
#   and verifies every downloaded archive against toolchain/SHA256SUMS.
#   Both local builds and GitHub Actions consume this single entry point.
#
# WHAT
#   1. Reads the pinned version from toolchain/goose-version.txt.
#   2. Detects host OS and CPU architecture (linux-x64, macos-arm64, macos-x64).
#   3. Downloads and verifies the official release tarball if not present.
#   4. Validates `goose --version` matches the exact pinned version; exits
#      nonzero on any mismatch.
#   5. Prints the absolute path to the verified `goose` binary on stdout.
#
# MONOGRAPH   [M:LANG_GATE] [M:0.5.2§11.2]
# ============================================================================
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PIN_FILE="$ROOT_DIR/toolchain/goose-version.txt"
SUM_FILE="$ROOT_DIR/toolchain/SHA256SUMS"

if [[ ! -f "$PIN_FILE" ]]; then
    echo "error: missing compiler pin file: $PIN_FILE" >&2
    exit 1
fi

VERSION="$(tr -d '[:space:]' < "$PIN_FILE")"
if [[ -z "$VERSION" ]]; then
    echo "error: empty compiler pin file: $PIN_FILE" >&2
    exit 1
fi

OS="$(uname -s)"
ARCH="$(uname -m)"
case "$OS:$ARCH" in
    Linux:x86_64)   TARGET="linux-x64" ;;
    Darwin:arm64)   TARGET="macos-arm64" ;;
    Darwin:x86_64)  TARGET="macos-x64" ;;
    *)
        echo "error: unsupported host platform for pinned Goose $VERSION: $OS/$ARCH" >&2
        exit 1
        ;;
esac

ARCHIVE="goose-${VERSION}-${TARGET}.tar.gz"
INSTALL_ROOT="$ROOT_DIR/.toolchain/goose-${VERSION}"
GOOSE_BIN="$INSTALL_ROOT/goose-${VERSION}-${TARGET}/goose"

# Verify a goose binary reports the exact pinned version.
verify_version() {
    local bin="$1"
    local actual
    actual="$("$bin" --version 2>&1 | head -n 1 || true)"
    if [[ "$actual" != "goose ${VERSION}"* ]]; then
        echo "error: Goose compiler version mismatch: expected 'goose ${VERSION} ...', got '${actual}' (${bin})" >&2
        exit 1
    fi
}

if [[ -n "${GOOSE_BIN_OVERRIDE:-}" ]]; then
    if [[ ! -x "$GOOSE_BIN_OVERRIDE" ]]; then
        echo "error: GOOSE_BIN_OVERRIDE is not executable: $GOOSE_BIN_OVERRIDE" >&2
        exit 1
    fi
    verify_version "$GOOSE_BIN_OVERRIDE"
    printf '%s\n' "$GOOSE_BIN_OVERRIDE"
    exit 0
fi

if [[ ! -x "$GOOSE_BIN" ]]; then
    DL_DIR="$ROOT_DIR/.toolchain/downloads"
    mkdir -p "$DL_DIR" "$INSTALL_ROOT"
    URL="https://github.com/aardappel/goose/releases/download/${VERSION}/${ARCHIVE}"
    echo "Downloading ${URL} ..." >&2
    curl -fsSL "$URL" -o "$DL_DIR/$ARCHIVE"

    EXPECTED_HASH="$(awk -v f="$ARCHIVE" '$2 == f { print $1 }' "$SUM_FILE")"
    if [[ -z "$EXPECTED_HASH" ]]; then
        echo "error: no SHA-256 entry for $ARCHIVE in $SUM_FILE" >&2
        exit 1
    fi

    if command -v sha256sum >/dev/null 2>&1; then
        ACTUAL_HASH="$(sha256sum "$DL_DIR/$ARCHIVE" | awk '{ print $1 }')"
    elif command -v shasum >/dev/null 2>&1; then
        ACTUAL_HASH="$(shasum -a 256 "$DL_DIR/$ARCHIVE" | awk '{ print $1 }')"
    else
        echo "error: neither sha256sum nor shasum is available to verify $ARCHIVE" >&2
        exit 1
    fi

    if [[ "$ACTUAL_HASH" != "$EXPECTED_HASH" ]]; then
        echo "error: SHA-256 mismatch for $ARCHIVE" >&2
        echo "  expected: $EXPECTED_HASH" >&2
        echo "  actual:   $ACTUAL_HASH" >&2
        rm -f "$DL_DIR/$ARCHIVE"
        exit 1
    fi

    tar -xzf "$DL_DIR/$ARCHIVE" -C "$INSTALL_ROOT"
fi

if [[ ! -x "$GOOSE_BIN" ]]; then
    echo "error: expected Goose binary not found after extraction: $GOOSE_BIN" >&2
    exit 1
fi

verify_version "$GOOSE_BIN"
printf '%s\n' "$GOOSE_BIN"
