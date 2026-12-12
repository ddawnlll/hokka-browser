# Experiment 008 — Reproduction Guide (`REPRODUCE.md`)

**Pinned Baseline SHA:** `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` (`main`)  
**Experiment Branch:** `research/rendering-008`  
**Host Tested:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), 120 Hz display.

---

## 1. Phase 008.2 — Lean 4 Kernel Verification & Axiom Audit

Requires Lean 4 (`v4.19.0`, pinned in `research/rendering-008/formal/lean-toolchain`). Zero external network downloads required:

```bash
./research/rendering-008/formal/check.sh
```

Expected output: `Build completed successfully.` and `OK: all declarations kernel-verified with zero sorryAx` (29/29 declarations in `research/rendering-008/formal/proof-audit.txt`).

---

## 2. Phase 008.3 — Minimal Damage Representation Benchmark

```bash
cc -O2 -Wall -Wextra research/rendering-008/engine/rep_bench.c -o build/exp008_rep_bench
./build/exp008_rep_bench
```

Outputs `research/rendering-008/benchmarks/results/rep_bench.json`.

---

## 3. Phase 008.4 — Build Hokka Core, `Hokka.app`, and Check Monograph Citations

```bash
# On macOS (rebuilding updated core/image.c into libhokka_core.a without touching Goose/V8):
cc -O2 -Wall -Wextra -x objective-c -c core/image.c -o build/image.o
ar rcs build/libhokka_core.a build/image.o
./macos/build-macos-app.sh
make citations
```

---

## 4. Phase 008.5 — Bit-Exact Differential Testing & Live WPT Reftest Check

### 4a. 14,000-Transition Randomized + Adversarial Suite (ASan + UBSan)
```bash
cc -O2 -Wall -Wextra -fsanitize=address,undefined \
   research/rendering-008/engine/diff_test.c -lm -o build/exp008_diff_test
./build/exp008_diff_test
```
Outputs `research/rendering-008/benchmarks/results/diff_test.json` (expected: `14000 transitions, 0 byte mismatches, 0 soundness violations, 5/5 negative oracle caught`).

### 4b. Live Hokka Core + `host/damage.c` + Upstream WPT CSS Reftests
```bash
cc -O2 -Wall -Wextra -Ibuild -Ihost -Icore \
   research/rendering-008/engine/live_scene_diff.c host/damage.c host/scene_painter.c \
   build/libhokka_core.a \
   -framework CoreText -framework CoreGraphics -framework CoreFoundation \
   -framework ImageIO -framework AppKit -lz -lm -o build/exp008_live_scene_diff
./build/exp008_live_scene_diff
```
Expected: `122 steps across 15 fixtures + DOM mutation + image gen, 0 mismatches`.

---

## 5. Phase 008.6 — Damage Economics & Break-Even Sweep

```bash
SDK_PATH="$(xcrun --show-sdk-path)"
xcrun clang -isysroot "$SDK_PATH" -fobjc-arc -O2 -Wall -Wextra -Ibuild -Ihost -Icore \
   research/rendering-008/engine/econ_bench.m host/damage.c host/scene_painter.c \
   build/libhokka_core.a \
   -framework Cocoa -framework CoreGraphics -framework CoreText \
   -framework CoreFoundation -framework ImageIO -lz -lm -o build/exp008_econ_bench
./build/exp008_econ_bench
```
Outputs `research/rendering-008/benchmarks/results/econ_bench.json`.

---

## 6. Phases 008.7 & 008.8 — Live `Hokka.app` Ablation, Real-Web Suite, 60s Endurance & Native Browsers

```bash
python3 research/rendering-008/fixtures/gen_workloads_008.py
python3 research/rendering-008/benchmarks/run_hokka_008.py --runs 7 --only ablation
python3 research/rendering-008/benchmarks/run_hokka_008.py --runs 7 --only suite
python3 research/rendering-008/benchmarks/run_hokka_008.py --only endurance
python3 research/rendering-008/benchmarks/run_browsers_008.py
```

Raw JSON/CSV outputs are saved in `research/rendering-008/benchmarks/results/`:
- `env_manifest.json`
- `ablation_008.json`
- `real_web_008.json` and `real_web_008.csv`
- `endurance_60s_008.json`
- `browsers_008.json`

---

## 7. Generate All 7 Evidence-Backed SVG Charts

```bash
python3 research/rendering-008/analysis/make_charts_008.py
```

Outputs all 7 charts into `docs/research/rendering-008/charts/`.
