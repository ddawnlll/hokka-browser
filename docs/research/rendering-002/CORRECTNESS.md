# Correctness & Differential Verification (`rendering-002`)

Every performance sample in Experiment 002 was gated by runtime correctness checks; any failure aborts the run with nonzero exit code.

## 1. Independent CPU Scalar Oracles
- **Python Reference (`research/rendering-002/prototype/oracle.py`):**
  - `test_transparent_identity`: PASS
  - `test_group_not_child_opacity`: PASS (verifies `opacity(over(blue, red), 0.5) != over(opacity(blue, 0.5), opacity(red, 0.5))`)
  - `test_three_paths`: PASS across `(1x1, 9x7, 31x17)` and `depth in (1, 2, 3, 8, 32)` comparing recursive, fused, and materialized evaluators.
- **Swift & C Scalar References (`baseline_bench.swift`, `scc_runner.m`):**
  - Evaluated deterministically at 65–257 sample positions per frame against GPU readback.
  - Observed max channel error (`rgba32Float`): **`0.0` to `1.19e-7`**.
  - Observed max channel error (`rgba16Float`): **`0.000486` to `0.000644`** (within `5e-3` half-float tolerance).
  - Observed max channel error (`rgba8Unorm`): **`0.001960`** (fused/tile-local, `float32` internal accumulation) vs **`0.004062`–`0.004399`** (multipass, 8-bit quantization per pass).

## 2. Pinned WPT-Style CSS Opacity & Clipping Reftests (`8/8 PASS`)
Both `Fusion OFF` (`multipass`) and `Fusion ON` (`fused`) were verified against the C scalar oracle and pixel-by-pixel PPM diff (`diff = 0` out of 255):

| Test | Compiler Path (`Fusion ON`) | Groups | Flattened | Max CPU Err | Fused vs Multipass Diff |
|---|---|---:|---:|---:|---:|
| `wpt_opacity_group_isolation` | Fused (`execMode=1`) | 1 | 0 | 0.0000000 | 0 |
| `wpt_opacity_zero` | Direct (`execMode=0`) | 0 | 0 | 0.0000000 | 0 |
| `wpt_opacity_one` | Direct (`execMode=0`) | 0 | 0 | 0.0000000 | 0 |
| `wpt_opacity_disjoint_flatten` | Direct (`execMode=0`) | 0 | 1 | 0.0000000 | 0 |
| `wpt_opacity_overflow_clip` | Direct (`execMode=0`) | 0 | 1 | 0.0000000 | 0 |
| `wpt_opacity_rounded_rect` | Fused (`execMode=1`) | 1 | 0 | 0.0000000 | 0 |
| `wpt_opacity_nested_d4` | Fused (`execMode=1`) | 1 | 0 | 0.0000000 | 0 |
| `wpt_opacity_text_fallback` | Materialized (`execMode=2`) | 0 | 1 | 0.0000000 | 0 |

## 3. Seeded Randomized Differential Tests (`20/20 PASS`)
20 seeded HTML/CSS trees (`seeds 1000..1019`, `depth in {1, 2, 3, 4, 6, 8, 12, 16}`, random `opacity in {0, 0.35, 0.55, 0.75, 0.85, 1.0}`, `overflow: hidden` clips, `border-radius`, overlapping children) at `1024x768`:
- **20/20 PASS**, `fused_vs_mp_max_u8_diff = 0` across all 20 seeds.

## 4. Hokka Engine Regression Suite
- `make citations`: **645 citations verified** against `docs/monograph.md`.
- `python3 judges/run_judges.py`: **17/17 engine judges PASS** (`J1`–`J17`).
- `make macos-app`: `Hokka.app` builds cleanly and passes `smoke-check` + `integrated V8 DOM smoke-check`.
