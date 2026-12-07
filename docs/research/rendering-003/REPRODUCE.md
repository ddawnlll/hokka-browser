# Reproducibility Guide (`rendering-003`)

## 1. Lean 4 Formal Verification
```sh
cd research/rendering-003/formal
export PATH="$HOME/.elan/bin:$PATH"
bash check.sh
```
Logs are saved in `research/rendering-003/formal/proof-audit.txt` and `docs/research/rendering-003/raw/proof-audit.txt`.

## 2. Experiment 002 AC-Power Reproduction
```sh
python3 research/rendering-003/repro_exp002/repro_exp002.py
```

## 3. AR-SCC Correctness, Unit Tests, & Track A/B Benchmarks
```sh
make core && make macos-app
cc -O2 -Wall -Wextra -Ibuild -Ihost research/rendering-003/correctness/ar_scc_unit_tests.c host/ar_scc.c build/libhokka_core.a -framework CoreText -framework CoreGraphics -framework CoreFoundation -framework ImageIO -framework AppKit -lz -lm -o /tmp/ar_scc_unit_tests && /tmp/ar_scc_unit_tests
cc -O2 -Wall -Wextra -fobjc-arc -Ibuild -Ihost research/rendering-003/engine/ar_scc_runner.m host/ar_scc.c build/libhokka_core.a -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics -framework CoreFoundation -framework ImageIO -framework AppKit -lz -lm -o research/rendering-003/engine/ar_scc_runner
python3 research/rendering-003/correctness/run_correctness_003.py
python3 research/rendering-003/benchmarks/run_benchmarks_003.py
python3 research/rendering-003/benchmarks/eval_planner.py
```

## 4. Track C 4-Browser Comparison & Charts
```sh
python3 research/rendering-003/browser/run_browsers_003.py
python3 research/rendering-003/analysis/make_charts_003.py
```
