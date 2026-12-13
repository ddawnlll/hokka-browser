#!/usr/bin/env bash
# Experiment 006 Lean kernel audit: elaborate the model, print axiom
# dependencies, and fail on any sorryAx (unproved declaration).
set -euo pipefail
cd "$(dirname "$0")"
lean -o StateAlgebra.olean StateAlgebra.lean
LEAN_PATH=. lean Audit.lean | tee proof-audit.txt
if grep -q 'sorryAx' proof-audit.txt; then
  echo 'ERROR: unproved declarations in proof audit' >&2
  exit 1
fi
echo 'OK: no sorryAx in proof audit'
