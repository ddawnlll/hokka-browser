# Reproduction Guide (`rendering-004`)

**Pinned baseline SHA:** `35a15245e76b14e6864fb561734b402f339ac1b8` (branch `research/rendering-004`).

## 1. Build `Hokka.app` & Verify Gates
```bash
./macos/build-macos-app.sh
make citations
python3 judges/security_sandbox_judge.py
```

## 2. Generate Workloads (`W01–W13`) & Run Phase 5 Opportunity Census
```bash
python3 research/rendering-004/fixtures/gen_workloads_004.py
cc -O2 -Wall -Wextra -Ibuild -Ihost -Icore \
  research/rendering-004/benchmarks/opportunity_census.c host/ar_scc.c build/libhokka_core.a \
  -framework CoreText -framework CoreGraphics -framework CoreFoundation \
  -framework ImageIO -framework AppKit -lz -lm -o build/opportunity_census_004
./build/opportunity_census_004 research/rendering-004/fixtures/W*.html fixtures/welcome.html \
  > research/rendering-004/benchmarks/results/opportunity_census.json
```

## 3. Run Phase 3 (CPU Overhead A/B/C/D+CG), Phase 4 (Matrix + 60s), and Phase 8 (Pareto)
```bash
python3 research/rendering-004/benchmarks/run_hokka_matrix_004.py overhead
python3 research/rendering-004/benchmarks/run_hokka_matrix_004.py phase3
python3 research/rendering-004/benchmarks/run_hokka_matrix_004.py phase4
python3 research/rendering-004/benchmarks/run_hokka_matrix_004.py phase8
```

## 4. Run Phase 6 Cross-Browser Suite (`N = 7` Rotated Launches)
```bash
python3 research/rendering-004/browser/run_browsers_004.py 7
```

## 5. Run Phase 2 Lean 4 Build & Axiom Audit
```bash
export PATH="$HOME/.elan/bin:$PATH"
cd research/rendering-004/formal
lake exe cache get
./check.sh
```

## 6. Regenerate Summary Statistics & All SVG Charts
```bash
python3 research/rendering-004/analysis/summarize_004.py
python3 research/rendering-004/analysis/make_charts_004.py
```
