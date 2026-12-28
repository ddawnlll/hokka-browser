#!/usr/bin/env bash
# v0.7.1 WPT baseline: full five-tree run, hokka-only, machine-readable.
# Run under systemd-run --user --scope (see docs/evidence/wpt-071/README.md).
set -euo pipefail
cd "$(dirname "$0")/.."
OUT="${WPT071_OUT:-build/wpt071-baseline}"
mkdir -p build
python3 tests/web_platform/wpt_runner.py --hokka-only --suite all \
  --manifest tests/web_platform/wpt071_manifest.json --out "$OUT.json" \
  > build/wpt071-baseline.log 2>&1
python3 tests/web_platform/wpt_cluster.py "$OUT.json" --out-dir build/wpt071 >> build/wpt071-baseline.log 2>&1
python3 tests/web_platform/wpt_queue.py build/wpt071/wpt-queue.json --next 10 >> build/wpt071-baseline.log 2>&1
cp -v "$OUT.json" "$OUT.html" build/wpt071-baseline.log build/wpt071/ 2>/dev/null || true
echo DONE
