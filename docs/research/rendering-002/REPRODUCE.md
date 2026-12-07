# Reproducibility Guide (`rendering-002`)

All experiments were run on Apple M3 Pro (`Mac15,6`, macOS 26.1, `arm64`) on `research/rendering-002` branched from `accb4a324da7b9e91dd0f87969f090500bd20cab`.

## 1. Supplied Metal Prototype & CPU Oracle
```sh
cd research/rendering-002/prototype
./run.sh
```
Outputs raw JSONs, `.log` metadata, `environment.txt`, and `summary.txt` in `research/rendering-002/prototype/results/`.

## 2. Stronger Metal Baselines & Precision/Memory Sensitivity (7 Launches x 30 Frames)
```sh
cd research/rendering-002/baselines
swiftc -O baseline_bench.swift -o baseline_bench
python3 run_baselines.py
```
Outputs `results/baseline_runs.json` and `results/baseline_summary.txt`.

## 3. Hokka Spatial Compositing Compiler (Build, Correctness, & Benchmark)
```sh
make core && make cli && make macos-app
cc -O2 -Wall -Wextra -fobjc-arc -Ibuild -Ihost \
  research/rendering-002/hokka_scc/scc_runner.m host/scc_compiler.c build/libhokka_core.a \
  -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics \
  -framework CoreFoundation -framework ImageIO -framework AppKit -lz -lm \
  -o research/rendering-002/hokka_scc/scc_runner

python3 research/rendering-002/correctness/run_correctness.py
python3 research/rendering-002/hokka_scc/run_scc_bench.py
```

## 4. Controlled 4-Browser Comparison (7 Rotated Launches)
```sh
python3 research/rendering-002/browser/run_browsers.py
```

## 5. Regenerate SVG Charts
```sh
python3 research/rendering-002/analysis/make_charts.py
```
