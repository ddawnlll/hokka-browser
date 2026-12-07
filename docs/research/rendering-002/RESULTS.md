# Experiment 002 — Quantitative Results (`rendering-002`)

**Pinned Commit:** `accb4a324da7b9e91dd0f87969f090500bd20cab` (PR #114 `rendering-001` head: `cf5242878647229547a1c51e78e43a64a83401ac`)  
**Machine:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), Battery Power (`lowpowermode = 1`).

---

## 1. Supplied Metal Prototype (`research/rendering-002/prototype/`, 1 Launch x 30 Pairs, `rgba32Float` Shared)
- **640×400 (Negative Control):** `fused` **loses** across all depths (`0.61×`–`0.92×`, e.g. depth=8: `0.6193 ms` multipass vs `0.9772 ms` fused).
- **1280×800:** depth=1 parity (`0.87×`, `0.1674 ms` vs `0.2000 ms`), depth=4–32 `fused` wins **`1.92×`–`2.08×`** (`7.7732 ms` vs `3.7216 ms` at depth=32).
- **2560×1600:** depth=1 parity (`1.03×`, `0.5031 ms` vs `0.5017 ms`), depth=2–32 `fused` wins **`1.63×`–`2.18×`** (`34.8286 ms` vs `16.1181 ms` at depth=32).

---

## 2. Stronger Metal Baselines & Precision/Storage Sensitivity (`N = 7` Independent Launches × `30` Frames)

| Config (`W×H`, Depth, Format, Storage) | Compute Multipass Tight | RenderPass Multipass Opt | Compute Fused (Pixel-Local) | TBDR Tile-Local RenderPass |
|---|---:|---:|---:|---:|
| `1280×800 d=1 rgba32Float private` | **0.1711 ms** (0 MiB) | 0.4026 ms (12.03 MiB) | 0.4638 ms (0 MiB) | 0.4878 ms (0 MiB) |
| `640×400 d=8 rgba32Float private` | **0.4820 ms** (8.12 MiB) | 0.6533 ms (8.12 MiB) | 0.6941 ms (0 MiB) | 0.5349 ms (0 MiB) |
| `1280×800 d=8 rgba8Unorm private` | **0.2918 ms** (8.12 MiB) | 0.4845 ms (8.12 MiB) | 0.9380 ms (0 MiB) | 1.0903 ms (0 MiB) |
| `1280×800 d=8 rgba16Float private` | **0.8745 ms** (15.62 MiB) | 1.0082 ms (15.62 MiB) | 0.9254 ms (0 MiB) | 0.9402 ms (0 MiB) |
| `1280×800 d=8 rgba32Float private` | 1.7915 ms (31.25 MiB) | 2.1035 ms (31.25 MiB) | **0.9272 ms** (0 MiB) | 0.9337 ms (0 MiB) |
| `1280×800 d=32 rgba32Float private` | 8.3598 ms (31.25 MiB) | 8.5844 ms (31.25 MiB) | 3.7304 ms (0 MiB) | **3.6782 ms** (0 MiB) |
| `2560×1600 d=8 rgba16Float private` | **3.6953 ms** (62.50 MiB) | 4.2796 ms (62.50 MiB) | 3.8154 ms (0 MiB) | 3.7210 ms (0 MiB) |
| `2560×1600 d=8 rgba32Float private` | 7.5043 ms (125.00 MiB) | 8.6095 ms (125.00 MiB) | 3.7728 ms (0 MiB) | **3.6983 ms** (0 MiB) |
| `2560×1600 d=32 rgba32Float private` | 33.1529 ms (125.00 MiB) | 33.8602 ms (125.00 MiB) | 15.3657 ms (0 MiB) | **15.1204 ms** (0 MiB) |

**Key Finding:** At `rgba8Unorm` (`1280×800 d=8`), SLC-resident multipass beats fused `float32` ALU by **3.2×** (`0.2918 ms` vs `0.9380 ms`), though fusion eliminates `8.12 MiB` of scratch textures and halves quantization error (`0.00196` vs `0.00440`). At `rgba32Float` (`1280×800` and `2560×1600`), fusion and TBDR tile-local win by **1.93×–2.24×**.

---

## 3. Hokka Spatial Compositing Compiler End-to-End (`N = 7` Launches × `30` Frames, `rgba32Float` Private)

| Workload | Multipass GPU (IQR) | Fused GPU (IQR) | Speedup | Scratch Alloc (MP → Fused) | `phys_footprint` Delta (MP → Fused) |
|---|---:|---:|---:|---:|---:|
| `nested_d4_1280x800` | 0.7921 ms (0.0564) | **0.5215 ms** (0.0968) | **1.52×** | 37.06 → **0.00 MiB** | 153.3 → **140.2 MiB** (-13.1 MiB) |
| `nested_d8_640x400` | **0.5110 ms** (0.1697) | 0.6270 ms (0.2001) | **0.81×** | 18.11 → **0.00 MiB** | 99.5 → 105.3 MiB (+5.8 MiB) |
| `nested_d8_2560x1600` | 6.3896 ms (0.6673) | **2.5890 ms** (0.0843) | **2.47×** | 338.17 → **0.00 MiB** | 595.3 → **281.1 MiB** (-314.2 MiB) |
| `nested_d16_2560x1600` | 11.2373 ms (0.2909) | **4.6340 ms** (0.2089) | **2.42×** | 551.39 → **0.00 MiB** | 808.5 → **281.0 MiB** (-527.5 MiB) |
| `disjoint_flatten_1280x800` | 1.0535 ms (0.1118) | 1.1690 ms (0.2373) | Direct (`execMode=0`) | 0.00 → 0.00 MiB | 140.2 → 140.2 MiB |
| `wide_overlap_100_1280x800` | 2.8792 ms (0.0125) | 2.8734 ms (0.0014) | **1.00×** (Tie) | 15.00 → **0.00 MiB** | 131.2 → 140.2 MiB |

**Independent SoA Ablation (`scc_compile_scene` AoS vs `scc_compile_soa` SoA):**  
AoS compilation median = **`5.4–7.1 µs`**; SoA compilation median = **`3.2–4.6 µs`** (~`1.7×`–`2.0×` faster CPU pass, ~`3 µs`/frame saved, independent of fusion).

---

## 4. Controlled 4-Browser Comparison (`N = 7` Rotated Launches, `HOKKA_JS=1`)

> **Isolation Disclosure:** `Hokka.app` runs single-process without per-site or GPU process isolation (#19). Safari, Chrome, and Firefox run full multi-process sandboxes.

| Workload | `Hokka.app` (`procs`) | `Safari 26.1` (`procs`) | `Chrome` (`procs`) | `Firefox` (`procs`) |
|---|---:|---:|---:|---:|
| `c1_nested_opacity.html` | **102.77 MiB** (IQR=0.11, 1) | 185.15 MiB (IQR=57.21, 9) | 257.24 MiB (IQR=82.93, 10) | 1,084.55 MiB (IQR=171.91, 10) |
| `c2_scroll_opacity.html` | **102.86 MiB** (IQR=6.47, 1) | 244.01 MiB (IQR=23.28, 9) | 276.15 MiB (IQR=41.12, 10) | 954.73 MiB (IQR=39.50, 10) |

Charts: `charts/precision_sensitivity_1280x800.svg`, `charts/scc_gpu_time.svg`, `charts/scc_phys_footprint.svg`, `charts/browser_footprint.svg`.
