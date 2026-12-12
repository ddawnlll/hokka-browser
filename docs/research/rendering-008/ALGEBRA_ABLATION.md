# Experiment 008 — 2×2 Ablation: Algebra of Pixels × Algebra of Damage (`ALGEBRA_ABLATION.md`)

**Raw data:** `research/rendering-008/benchmarks/results/ablation_008.json`  
**Protocol:** **7 independent runs** per configuration on live `Hokka.app` (Apple M3 Pro, WebGPU Metal backend + CoreGraphics comparison), strict canonical integer/rounding semantics (zero invalid regrouping enabled).

---

## 1. Controlled 2×2 Matrix on WebGPU Metal (`F10_animated_opacity.html`, $q = 2.48\%$)

Workload: 36 nested isolated-opacity groups (324 Scene IR ops, 0 text/images — 100% natively eligible for WebGPU AR-SCC), with 1 widget animating opacity at 120 Hz (`299 / 300` partial frames).

| Config | Damage | AR-SCC | Frames (2.5s) | CPU Wall p50 (µs) | GPU Exec p50 (ms) | Peak FP (MiB) | Energy / Trace (mJ) | Damage $q$ | Partial / Full |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| **A (`gpu_raw`, Full)** | Off | Off | 78 | 3,123 | 58.41 | 323.0 | 330.3 | — | 0 / — |
| **B (`gpu_arscc`, Full)** | Off | On | 77 | 3,254 | 59.92 | 323.0 | 336.0 | — | 0 / — |
| **C (`gpu_raw`, Damage)** | On | Off | **299** (`3.83×`) | **592** (`-81.0%`) | **7.86** (`-86.5%`) | 336.1 (`+13.1`) | **242.3** (`-26.6%`) | `2.48%` | 299 / 1 |
| **D (`gpu_arscc`, Damage)** | On | On | **299** (`3.88×`) | **761** (`-75.6%`) | **7.76** (`-86.7%`) | 336.6 (`+13.6`) | **221.1** (`-33.1%`) | `2.48%` | 299 / 1 |
| *Ref: `CG_full`* | Off | Off | 77 (`30.8 FPS`) | 27,711 | 5.61 | 278.6 | 6,384.5 | — | 0 / 77 |
| *Ref: `CG_dmg`* | On | Off | **299** (`120 FPS`) | **1,513** (`-94.5%`) | 7.04 | 293.9 (`+15.3`) | **888.9** (`-86.1%`) | `2.48%` | 298 / 1 |

### Factor Decomposition on `F10` (Low-Damage Nested Opacity)
- **Independent contribution of AR-SCC alone (`A → B`):** Minimal (`+2.6%` GPU, `+1.7%` energy) because overlapping children inside nested opacity groups remain non-flattenable (`R4b` refuses illegal flattening!), leaving 222 GPU ops evaluated at every single viewport pixel (`5.18M` fragments).
- **Independent contribution of Damage alone (`A → C`):** Massive — **`-86.5%` GPU execution time (`58.41 ms → 7.86 ms`, `7.43×` faster)**, **`-81.0%` CPU wall time (`3,123 µs → 592 µs`)**, **`3.83×` higher frame rate (`78 → 299` frames in 2.5s)**, and **`-26.6%` hardware energy (`330.3 mJ → 242.3 mJ`)**.
- **Combined (`A → D`):** **`-86.7%` GPU execution time (`7.76 ms`, `7.53×` faster)** and the **lowest total hardware energy of all 6 configs (`221.1 mJ`, `-33.1%` vs `A`, `-34.2%` vs `B`)** while rendering **`3.88×` more frames** (`299` vs `77`)!
- **Compiler & analysis overhead on `F10`:** `compile_wall_p50 = 10–14 µs`, `dmg_us_p50 = 20–25 µs` (`dmg_us_p95 = 28–36 µs`) — negligible compared to `50.6 ms` of eliminated GPU shader work.
- **Retained-surface memory cost (Metal UMA):** Faulting the existing `page_tex` as a `RenderAttachment` in `C/D` (and keeping `pixel_buf`/`page_tex` hot in `CG_dmg`) adds **`+13.1 to +15.3 MiB`** to `peak_fp_mb` (`323.0 → 336.6 MiB` on GPU; `278.6 → 293.9 MiB` on CG) — bounded to one viewport backing surface with zero multi-tile growth.

---

## 2. Full-Damage Worst-Case Check (`F15_arscc_full_anim.html`, $q = 100\%$ Fallback)

All 36 nested opacity groups mutate simultaneously every frame (`q > 0.40` → immediate conservative fallback to full repaint).

| Config | CPU Wall p50 (µs) | GPU Exec p50 (ms) | Energy / Trace (mJ) | Fallback Behavior |
|---|---:|---:|---:|---|
| **A (`gpu_raw`, Full)** | 2,797 | 58.65 | 751.5 | Baseline |
| **B (`gpu_arscc`, Full)** | 2,171 | 58.77 | 715.8 | AR-SCC only |
| **C (`gpu_raw`, Damage)** | 3,070 (`+9.8%` CPU*) | 57.71 (`-1.6%`) | 735.2 (`-2.2%`) | 80/80 full fallback |
| **D (`gpu_arscc`, Damage)** | 3,060 | **56.86** (`-3.0%`) | **643.8** (`-14.3%`) | 81/81 full fallback |
| *Ref: `CG_full`* | 23,224 | 2.04 | 6,963.8 | 99/99 full |
| *Ref: `CG_dmg`* | **23,245** (`+0.09%`) | 2.23 | **6,913.3** (`-0.7%`) | 97/97 full fallback |

*\*Note on interference:* When `HOKKA_DAMAGE=1` falls back to full repaint on GPU AR-SCC, `hokka_wgpu_present_ar_scc_damaged` still renders into retained `page_tex` + blits to swapchain (to maintain `page_tex_valid` for the next partial frame), adding `~270–890 µs` of CPU encode/blit setup compared to direct-to-swapchain `A/B`, while GPU execution time (`56.9 ms` vs `58.6 ms`) and energy (`643.8 mJ` vs `751.5 mJ`) do not regress. On CoreGraphics (`CG_full` vs `CG_dmg`), full-damage regression is **`+0.09%`** (`21 µs` on a `23.2 ms` frame).

---

## 3. Orthogonal Coverage Where AR-SCC Cannot Execute (`F05_chat_app.html`)

Experiment 004 established that realistic text/image web pages have **`0.0%` AR-SCC eligibility** (100% CoreGraphics fallback). Experiment 008 tests whether the Algebra of Damage fills that exact gap:

| Config (`F05_chat_app.html`, Text + Fixed Sidebar) | Wall p50 (µs) | Speedup | Energy / Trace (mJ) | Energy Reduction | Damage $q$ |
|---|---:|---:|---:|---:|---:|
| **`CG_full` (Baseline)** | 2,127 | 1.00× | 2,802.3 | — | 100% |
| **`CG_dmg` (Incremental Damage)** | **526** | **4.04× (`-75.3%`)** | **556.3** | **`-80.1%`** | **`1.08%`** |

**Conclusion for H4:** The Algebra of Pixels and the Algebra of Damage are genuinely complementary. On pure compositing scenes, Damage supplies the dominant `7.5×` GPU reduction while AR-SCC trims shader ops and lowers combined energy further (`-33.1%`). On realistic text/image web pages where AR-SCC has 0% coverage, Damage operates unimpeded and delivers `4.0×` lower latency and `80.1%` lower hardware energy.

![AR-SCC and Damage 2x2 Ablation](charts/arscc_damage_ablation.svg)
