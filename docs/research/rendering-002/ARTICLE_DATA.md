# Article Dataset (`rendering-002`)

Strictly separates measurement domains so theoretical allocation math, standalone Metal prototype timings, Hokka SCC ablations, and full-browser footprint numbers are never conflated.

| Domain | Source File | Scope & Caveat |
|---|---|---|
| **1. Theoretical Scratch Math** | `prototype/results/summary.txt` | Logical payload `2 * W * H * 16 B` at `rgba32Float` (`8.19 MB` @ 640×400 to `32.77 MB` @ 2560×1600). Not physical RAM. |
| **2. Metal Prototype (Control)** | `raw/prototype_summary.txt` | 1 launch × 30 pairs, `rgba32Float` shared, synthetic nested chain. |
| **3. Stronger Metal Baselines** | `raw/baseline_runs.json` | 7 launches × 30 frames, rotated, `rgba8Unorm`/`rgba16Float`/`rgba32Float`, `private` vs `shared`, `task_vm_info.phys_footprint`. |
| **4. Hokka SCC Ablation** | `raw/scc_runs.json` | HTML → Goose Scene IR → `scc_compiler.c` → Metal. Fusion ON vs OFF + independent SoA compile-time ablation. |
| **5. Correctness Evidence** | `raw/correctness_report.json` | 8/8 WPT-style reftests + 20/20 differential tests (`diff = 0`). |
| **6. 4-Browser Footprint** | `raw/browser_runs.json` | 7 rotated launches (`HOKKA_JS=1`, single-process `Hokka.app` vs multi-process Safari/Chrome/Firefox) on supported common CSS subset. |
