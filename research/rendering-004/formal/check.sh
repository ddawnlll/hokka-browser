#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
lake build
lake env lean Audit.lean | tee proof-audit.txt
if grep -q 'sorryAx' proof-audit.txt; then
  echo 'ERROR: unproved declarations in proof audit' >&2
  exit 1
fi
