# Experiment 002 Reproduction on AC Power (`rendering-003`)

Experiment 002 ran on **Battery Power (`19%`, `lowpowermode = 1`)**. Experiment 003 reproduced Exp 002's key baselines and SCC workloads on **AC Power (`lowpowermode = 0`)** (`N = 7 × 30` rotated runs, `raw/repro_summary.txt`):

| Workload / Mode | Exp 002 (Battery + LPM=1) | Exp 003 Repro (AC + LPM=0) | Observation |
|---|---:|---:|---|
| `1280×800 d=8 rgba8Unorm` (`compute_multipass_tight`) | 0.2918 ms | **0.4151 ms** | Multipass still beats fused by **2.38×** |
| `1280×800 d=8 rgba8Unorm` (`compute_fused`) | 0.9380 ms | **0.9867 ms** | Negative result confirmed on AC power |
| `2560×1600 d=8 rgba32Float` (`compute_multipass_tight`) | 7.5043 ms | **10.9962 ms** | — |
| `2560×1600 d=8 rgba32Float` (`compute_fused`) | 3.7728 ms | **4.8487 ms** | Fused **2.27×** faster |
| `SCC nested_d8_2560x1600` (`multipass` → `fused`) | 6.3896 → 2.5890 ms (2.47×) | 8.6270 → **3.2601 ms** (**2.65×**) | `alloc`: 338.17 → 0 MiB; `fp_delta`: 595.3 → 281.1 MiB |
| `SCC nested_d16_2560x1600` (`multipass` → `fused`) | 11.2373 → 4.6340 ms (2.42×) | 15.7858 → **6.9633 ms** (**2.27×**) | `alloc`: 551.39 → 0 MiB; `fp_delta`: 808.5 → 281.1 MiB |
| `SCC nested_d8_640x400` (`multipass` → `fused`) | 0.5110 → 0.6270 ms (**0.81×**) | 0.3410 → **0.1566 ms** (**2.18×**) | **Env flip:** LPM=1 hurt small-viewport compute dispatch; on AC power fused wins 2.18× |
