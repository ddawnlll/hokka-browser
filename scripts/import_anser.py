#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 Hokka Contributors
"""Copy pinned Anser donor files and verify SHA-256 provenance (#94)."""

import argparse
import hashlib
import json
import pathlib
import shutil
import sys


def main() -> int:
    ap = argparse.ArgumentParser(description="Import pinned Anser files with SHA-256 verification")
    ap.add_argument("--anser-dir", default="/home/quant/src/anser", help="Path to detached Anser checkout")
    ap.add_argument("--src", required=True, help="Relative path inside Anser")
    ap.add_argument("--dst", required=True, help="Destination path inside Hokka")
    args = ap.parse_args()

    repo = pathlib.Path(__file__).resolve().parent.parent
    smap = json.loads((repo / "docs" / "provenance" / "anser-source-map.json").read_text())
    expected = {e["src"]: e["sha256"] for e in smap["files"]}
    if args.src not in expected:
        print(f"ERROR: {args.src} not in anser-source-map.json", file=sys.stderr)
        return 2

    src_path = pathlib.Path(args.anser_dir) / args.src
    if not src_path.is_file():
        print(f"ERROR: missing donor file {src_path}", file=sys.stderr)
        return 2

    actual = hashlib.sha256(src_path.read_bytes()).hexdigest()
    if actual != expected[args.src]:
        print(f"ERROR: SHA-256 mismatch for {args.src}: {actual} != {expected[args.src]}", file=sys.stderr)
        return 1

    dst_path = repo / args.dst
    dst_path.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src_path, dst_path)
    print(f"Imported {args.src} -> {args.dst} (sha256={actual[:12]}...)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
