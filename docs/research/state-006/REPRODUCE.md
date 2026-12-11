# Experiment 006 — Reproduce

Prereqs: Goose v2026.5 toolchain (`scripts/install-goose.sh` if needed),
Rust/cargo for the V8 host, Lean 4 (`~/.elan/bin/lean`), Python 3 (stdlib
only). Hardware notes in PROTOCOL.md.

```bash
git checkout research/state-006   # or the PR branch; baseline d541c3c…
make cli                          # incremental; needs build/libhokka_v8.a (make v8-lib if absent)

# Baseline (5 runs/config, writes research/state-006/raw/baseline.json)
python3 research/state-006/measure_baseline.py

# PARKED mechanism + 100 cycles (+ m4 regression judge)
./build/hokka --park-cycles fixtures/wikipedia_portal.html 100
./build/hokka --park-cycles fixtures/wikipedia_wu_wei.html 100
python3 judges/m4_lifecycle_judge.py

# V8 probe (heap numbers print as PARKPROBE)
cd host/v8-host && cargo test --lib -- --nocapture --test-threads=1

# Lean kernel audit (no sorryAx)
research/state-006/formal/check.sh

# Policy regret (synthetic; deterministic seed)
python3 research/state-006/policy_sim.py
python3 research/state-006/make_charts.py

# Independent review record
cat docs/research/state-006/INDEPENDENT_REVIEW.md
```

Expected key outputs: park-cycles `ok:1`, portal `reclaimed_bytes:34600`,
mean cycle ≈116 µs; cargo tests 3 passed; Lean audit tail `OK: no sorryAx`.
