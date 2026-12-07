# Track C: Cross-Browser Comparison (`rendering-003`)

**Environment:** Apple M3 Pro (`Mac15,6`), macOS 26.1 (`arm64`), **AC Power (`lowpowermode = 0`)**.  
**Protocol:** `N = 7` rotated independent launches, clean profiles, `HOKKA_AR_SCC=1 HOKKA_JS=1`, full process-tree `footprint -j` (including Safari XPC delta, no double counting).

> **Scope & Isolation Disclosure:** `Hokka.app` runs **single-process without per-site or GPU process isolation (#19)** and still presents via CoreGraphics+`wgpu_present.c` (its `AR-SCC` pass runs on CPU Scene IR, not `ar_scc_exec.metal` GPU shaders). Safari, Chrome, and Firefox run full multi-process sandboxes. **Classification:** *Controlled limited-scope comparison on supported common CSS subset* (not whole-browser parity).

| Workload | `Hokka.app` (`procs`) | `Safari 26.1` (`procs`) | `Chrome` (`procs`) | `Firefox` (`procs`) |
|---|---:|---:|---:|---:|
| `c1_nested_opacity.html` | **102.64 MiB** (IQR=12.63, 1) | 244.88 MiB (IQR=51.47, 9) | 459.79 MiB (IQR=61.32, 10) | 918.65 MiB (IQR=115.72, 9) |
| `c2_scroll_opacity.html` | **103.81 MiB** (IQR=7.90, 1) | 409.32 MiB (IQR=39.54, 9) | 481.54 MiB (IQR=88.27, 10) | 836.70 MiB (IQR=167.38, 5) |

Screenshots: `screenshots/c1_nested_opacity_*.png`, `screenshots/c2_scroll_opacity_*.png`.  
Chart: `charts/browser_footprint_003.svg`.
