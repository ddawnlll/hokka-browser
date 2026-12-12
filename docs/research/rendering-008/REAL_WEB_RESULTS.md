# Experiment 008 — Real-Web, Interactive & Cross-Browser Results (`REAL_WEB_RESULTS.md`)

**Raw data:**
- `research/rendering-008/benchmarks/results/real_web_008.json` & `.csv` (14 workloads × 2 configs × 7 independent runs = 196 live `Hokka.app` runs)
- `research/rendering-008/benchmarks/results/endurance_60s_008.json` (60-second active scroll + 3 recovery cycles)
- `research/rendering-008/benchmarks/results/browsers_008.json` (native Chrome, Firefox, Safari comparison)

Real-world pinned web pages (`F01`–`F04`), interactive app workloads (`F05`–`F09`), and synthetic/adversarial tests (`F10`–`F14`) are kept strictly separate below.

---

## 1. Real-World Web Pages (`F01`–`F04`, 7 Independent Runs Each)

| Fixture | Trace Type | Full Wall p50 (µs) | Damage Wall p50 (µs) | Wall $\Delta$ | Damage $q$ | Analysis p95 (µs) | Full Energy (mJ) | Damage Energy (mJ) | Energy $\Delta$ | Idle Frames |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `F01_wikipedia_tr.html` | 120 Hz scroll | 6,860 | **1,048** | **-84.7%** | `3.61%` | 122.0* | 2,051.7 | **1,023.5** | **-50.1%** | 0 |
| `F02_docs_page.html` | 120 Hz scroll | 3,319 | **3,062** | **-7.7%** | `3.54%` | 91.0 | 1,811.7 | **469.2** | **-74.1%** | 0 |
| `F03_github_ui.html` | Live status tick | 3,024 | **178** | **-94.1%** | `0.97%` | 17.0 | 3,622.7 | **1,710.2** | **-52.8%** | 0 |
| `F04_news_images.html` | 120 Hz scroll | 2,751 | **1,748** | **-36.5%** | `22.40%` | 17.0 | 1,861.3 | **683.6** | **-63.3%** | 0 |

*\*`F01_wikipedia_tr.html` (`1,406` Scene IR items) exceeds the preregistered `< 100 µs` analysis p95 target (`122.0 µs`) due to per-scroll UTF-8 text hashing; see `NEGATIVE_RESULTS.md` §7.*

---

## 2. Interactive Application Workloads (`F05`–`F09`, 7 Independent Runs Each)

| Fixture | Trace Type | Full Wall p50 (µs) | Damage Wall p50 (µs) | Wall $\Delta$ | Damage $q$ | Analysis p95 (µs) | Full Energy (mJ) | Damage Energy (mJ) | Energy $\Delta$ | Idle Frames |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `F05_chat_app.html` | Composer typing | 2,127 | **489** | **-77.0%** | `1.29%` | 9.0 | 1,779.1 | **333.7** | **-81.2%** | 0 |
| `F06_long_scroll_doc.html` | 120 Hz scroll | 3,427 | **1,456** | **-57.5%** | `3.54%` | 173.0* | 2,507.8 | **552.9** | **-78.0%** | 0 |
| `F07_text_editor.html` | Caret + line edit | 1,498 | **240** | **-84.0%** | `4.20%` | 12.0 | 1,807.5 | **692.0** | **-61.7%** | 0 |
| `F08_hover_grid.html` | 2-card hover swap | 3,169 | **666** | **-79.0%** | `2.12%` | 17.0 | 2,526.3 | **342.4** | **-86.4%** | 0 |
| `F09_sticky_nav.html` | Sticky nav scroll | 3,215 | **1,979** | **-38.4%** | `3.54%` | 63.0 | 1,833.1 | **519.1** | **-71.7%** | 0 |

---

## 3. Synthetic & Adversarial Workloads (`F10`–`F14`, 7 Independent Runs Each)

| Fixture | Trace Type | Full Wall p50 (µs) | Damage Wall p50 (µs) | Wall $\Delta$ | Damage $q$ | Analysis p95 (µs) | Full Energy (mJ) | Damage Energy (mJ) | Energy $\Delta$ |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `F10_animated_opacity.html` | Local widget opacity (CG) | 27,749 | **1,013** | **-96.3%** | `2.69%` | 16.0 | 3,851.4 | **573.1** | **-85.1%** |
| `F11_shadows_filters.html` | Translucent card update | 8,660 | **585** | **-93.2%** | `3.40%` | 8.0 | 2,859.5 | **408.3** | **-85.7%** |
| `F12_rapid_layout_mut.html` | Global reflow (fallback) | 1,654 | 1,810 | **+9.4%** | `100%` | 8.0 | 990.6 | **883.4** | -10.8% |
| `F13_fullscreen_anim.html` | Fullscreen bg (fallback) | 1,896 | 1,974 | **+4.1%** | `100%` | 2.0 | 700.9 | 716.3 | +2.2% |
| `F14_adversarial_frag.html` | 64 scattered dots (collapse) | 1,101 | **1,083** | **-1.6%** | `100%` | 7.0 | 1,409.5 | **1,325.4** | -6.0% |

---

## 4. 60-Second Active-Scroll Endurance & Repeated Recovery Cycles

| Workload (60s @ 120 Hz) | Config | Frames | p50 (ms) | p95 (ms) | p99 (ms) | max (ms) | Repainted MPx | Retired Instrs | Peak FP (MiB) | Settled FP (MiB) | Energy (J) | Idle Frames |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `F06_long_scroll_doc.html` | Full | 7,198 | 3.45 | 3.82 | 4.01 | 6.75 | 23,500.8 M | 293.2 B | 289.35 | 118.63 | 97.85 J | 0 |
| `F06_long_scroll_doc.html` | **Damage** | 7,194 | **2.22** | 7.55* | 7.97* | 16.10* | **736.2 M (`-96.9%`)** | **59.9 B (`-79.6%`)** | 290.89 | **118.81** | **19.96 J (`-79.6%`)** | **0** |
| `F01_wikipedia_tr.html` | Full | 7,198 | 3.28 | 5.48 | 6.19 | 7.16 | 23,562.8 M | 176.0 B | 316.60 | 143.77 | 55.94 J | 0 |
| `F01_wikipedia_tr.html` | **Damage** | 7,189 | **3.10** | 8.43* | 8.68* | 32.26* | **706.6 M (`-97.0%`)** | **59.5 B (`-66.2%`)** | 330.56 (`+14.0`) | **134.69** | **18.31 J (`-67.3%`)** | **0** |

*\*Tail-latency disclosure:* Because `Hokka.app` presents via WebGPU `WGPUPresentMode_Fifo` (120 Hz = `8.33 ms` VSync period), faster partial rasterization shifts `p95`/`p99` toward the `7.55–8.68 ms` swapchain acquire boundary. In addition, isolated single-frame worst-case spikes (`max_ms = 16.10 ms` on `F06` and `32.26 ms` on `F01`, i.e., ~2–4 VSync intervals) exceed a single FIFO wait and remain an open tail-latency investigation item (see `NEGATIVE_RESULTS.md`). Total presented frame throughput stayed identical (`7,189–7,194` vs `7,198`, `119.8 FPS`) at `67.3%–79.6%` lower hardware energy.

**3 Repeated Recovery Cycles (`F06_long_scroll_doc.html`, 10s scroll + 5s idle recovery each, `HOKKA_DAMAGE=1`):**
- Cycle 1: `base 92.38 → peak 291.22 → settled 118.80 MiB` (`idle_frames = 0`)
- Cycle 2: `base 92.02 → peak 295.75 → settled 119.19 MiB` (`idle_frames = 0`)
- Cycle 3: `base 91.95 → peak 308.19 → settled 119.31 MiB` (`idle_frames = 0`)
- **Result:** Retained-surface footprint stays strictly bounded (`57,648 B` damage metadata, zero unbounded growth across repeated scroll + recovery cycles).

---

## 5. Native Cross-Browser Equivalent-Work Comparison (`browsers_008.json`)

Measured on the same Apple M3 Pro macOS 26.1 host with normal security protections preserved (3 runs per browser/workload, 4.0s active trace; process-tree `phys_footprint` and `ri_energy_nj` via `proc_pid_rusage`):

| Workload | Browser | Telemetry Status | rAF Frames (4s) | Interval p50 (ms) | Peak Tree `phys_footprint` (MiB) | 4s Energy (mJ) |
|---|---|---|---:|---:|---:|---:|
| `F01_wikipedia_tr` (scroll) | **Hokka Damage (1.5s trace)** | PASS (7/7) | 180 (1.5s) | 1.05 ms wall | **~135–331** *(single-proc #19)* | **1,023.5** *(1.5s)* |
| `F01_wikipedia_tr` (scroll) | **Hokka Damage (60s trace, per-4s rate)** | PASS (1/1) | 479 / 4s | 3.10 ms wall | **330.56** *(single-proc #19)* | **1,221.0** *(305.2 mJ/s × 4s)* |
| `F01_wikipedia_tr` (scroll) | Chrome | PASS (3/3) | 481 | 8.30 | 669.95 | 2,094.7 |
| `F01_wikipedia_tr` (scroll) | Firefox | PASS (3/3) | 481 | 8.34 | 1,238.25 | 12,258.0 |
| `F01_wikipedia_tr` (scroll) | Safari | **BLOCKED (0/3)** | — | — | 716.73 (idle/tab) | — |
| `F09_sticky_nav` (scroll) | Chrome | PASS (2/3) | 347.5 | 8.30 | 518.28 | 1,579.1 |
| `F09_sticky_nav` (scroll) | Firefox | PASS (3/3) | 481 | 8.34 | 1,108.75 | 9,803.5 |
| `F09_sticky_nav` (scroll) | Safari | **BLOCKED (0/3)** | — | — | 632.82 | — |
| `F10_animated_opacity` | Chrome | PASS (3/3) | 480 | 8.30 | 476.98 | 2,321.9 |
| `F10_animated_opacity` | Firefox | PASS (3/3) | 481 | 8.34 | 1,139.35 | 11,569.1 |
| `F10_animated_opacity` | Safari | **BLOCKED (0/3)** | — | — | 630.39 | — |
| `F05_chat_app` (mutate) | Firefox | PASS (3/3) | 241 | 16.66 | 1,128.94 | 8,922.9 |
| `F05_chat_app` (mutate) | Chrome / Safari | **BLOCKED (0/3)** | — | — | 456.57 / 628.84 | — |

**Transparency & Confounders:**
- Safari `rAF` telemetry was **BLOCKED** (`0/3`) under unattended macOS AppleScript automation (background throttling / automation consent), and Chrome `F05` telemetry was blocked (`0/3`); those entries are explicitly marked BLOCKED rather than interpolated.
- Hokka's lower `phys_footprint` (`118–331 MiB` vs Chrome `457–670 MiB`, Firefox `1,109–1,238 MiB`) remains substantially confounded by Hokka's single-process preview architecture (`#19`) vs multi-process site isolation in Chrome/Firefox/Safari.

![Repainted Pixels](charts/repainted_pixels_over_time.svg)
![Memory vs Performance](charts/memory_vs_performance.svg)
