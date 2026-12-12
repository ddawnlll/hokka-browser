# Experiment 008 — Independent Skeptical Review & Resolution (`INDEPENDENT_REVIEW.md`)

An independent read-only skeptical reviewer audited all Experiment 008 code changes (`host/damage.{h,c}`, `host/scene_painter.{h,c}`, `host/wgpu_present.{h,c}`, `core/image.{h,c}`, `macos/wgpu_renderer.m`, `macos/main.m`), all Lean 4 formal proofs (`research/rendering-008/formal/`), and every quantitative claim across all reports against raw JSON files.

---

## 1. Initial Review Verdict & Findings

**Initial Verdict:** `NEEDS_FIXES` (3 `CRITICAL`, 3 `MAJOR`, 4 `MINOR`).

### Summary of Independent Reviewer Findings & Exact Resolutions

| # | Severity | Finding | Resolution Applied | Verification |
|---|---|---|---|---|
| **1** | **CRITICAL** | DevTools element highlight (`g_hl_*`) in `host/scene_painter.c` was invisible to `host/damage.c`, causing false `is_no_op = 1` when inspecting/highlighting elements. | Exposed `hokka_paint_get_highlight()` in `host/scene_painter.{h,c}` and hashed highlight state in `host/damage.c:hash_overlays()` (`HOKKA_DAMAGE_FALLBACK_SELECTION_OR_HIGHLIGHT`). | Extended `live_scene_diff.c` tests highlight set → move → clear (`0` mismatches, never no-op). |
| **2** | **CRITICAL** | GPU AR-SCC `cg_fallback` path in `macos/wgpu_renderer.m` overwrote `page_tex` without invalidating `damage_tracker`, risking stale/corrupt frames on GPU→CG→GPU transitions. | Added `hokka_damage_tracker_invalidate(&r->damage_tracker)` on `cg_fallback` and cleared `r->cpu_buf_stale = 0` on success; disabled partial damage in legacy `HOKKA_RMODE_CG_ARSCC` mode so two rasterizers never mix. | Rebuilt `Hokka.app` with 0 warnings in touched files and verified smoke checks. |
| **3** | **CRITICAL** | `host/damage.c` text/border padding (`8px X`, `4px Y`, `2 + 0.5*bw`) was tighter than `host/scene_painter.c` (`32px X`, `4 + bw`) and CoreText descenders (`0.40 * font_size`). | Widened `snapshot_scene_item()` padding to `pad_x = 32.0f`, `pad_y = max(8.0f, font_size * 0.40f)` for text and `4.0f + border_width` for rects/images. | Re-ran `live_scene_diff` (`126/126` pass), `econ_bench`, and post-fix live `Hokka.app` verification (`postfix_verify_008.json`). |
| **4** | **MAJOR** | Subpixel scroll drift (`1e-3f` tolerance could accumulate), appended/deleted unbounded `SCENE_GROUP_BEGIN`, and signed `int32_t` cast overflow on extreme/non-finite CSS coordinates. | Anchored exact integer physical scroll coordinates (`cur_px == floorf(cur_px)`), added `DAMAGE_SENTINEL_UNBOUNDED` (`INT32_MIN`) across all loops (0 extra struct bytes), and clamped finite coordinates to `[-1e6, 1e6]` (failing closed on `NaN`/`Inf`). | Verified `0.0005 px` scroll triggers `FRACTIONAL_SCROLL` in `live_scene_diff.c`; `_Static_assert(sizeof(HokkaDamageTracker) <= 65536)` holds (`57,648 B`). |
| **5** | **MAJOR** | Data-to-report reconciliation issues: `ALGEBRA_ABLATION.md` cited `F15` compile/dmg µs in `F10` section; `DAMAGE_ECONOMICS.md` used decimal MB labeled as MiB and omitted `q=0.5%`; `DAMAGE_REPRESENTATION.md` wrote `48/56` bitset runs vs JSON `49/70`; `RESULTS.md`/`BACKEND_INTEGRATION.md` omitted `+12–15 MiB` Metal UMA `peak_fp_mb` when `page_tex` faults; 60s table omitted `p99`/`max_ms` (`32.26 ms` spike). | Corrected every single table, unit (`KiB`/`MiB` binary $\div 1024 / 1048576$), rounding (`-86.4%` on `F08`, `171.3×`, `204.8×`, `3.25×`), UMA footprint disclosure (`+12.1–15.3 MiB`), `p99`/`max_ms` disclosure, and `1.5s` vs `60s` cross-browser separation across all reports and `make_charts_008.py`. | Re-checked all numbers against raw JSON files and regenerated all 7 SVG charts. |
| **6** | **MAJOR** | `STYLE.md` §3 naming violations (`s`, `stex`, `wcb`, `off_att`, `off_rp`, `blit_att`, `blit_rp`, `mcb`, `enc`, `r`, `rw`, `rh`, `bpr`, `uni`, `p`/`s`/`sr`/`ts`/`HL`, `dthresh`/`tv`/`dr`/`dplan`/`wt`) in newly added/edited C functions. | Replaced all banned/ambiguous shorthands with full descriptive identifiers in `host/wgpu_present.{h,c}`, `host/damage.{h,c}`, and `macos/wgpu_renderer.m`. | Zero compiler warnings under `-Wall -Wextra`. |
| **7** | **MINOR** | Windows portability gaps: `hokka_image_generation()` missing in `windows/image_win.cpp` and `clock_gettime` unguarded in `host/damage.c`. | Implemented `hokka_image_generation()` & `hokka_image_table_generation()` in `windows/image_win.cpp` and added `#ifdef _WIN32` `QueryPerformanceCounter` to `host/damage.c`. | Source-verified (native Windows execution remains BLOCKED on this macOS host). |

---

## 2. Independent Lean 4 Kernel Audit Confirmation

The reviewer independently re-ran `lake env lean Audit.lean | diff -u proof-audit.txt -` in `research/rendering-008/formal/`:
- **Exact match, exit code 0.**
- **29 / 29** declarations kernel-verified with **0 `sorry`**, **0 `admit`**, **0 `sorryAx`**, and **0 custom axioms**.
- `[M:Y8]` one-way boundary, `[M:Y5]` single authoritative Scene IR, and `make citations` (`1,013` citations verified) all confirmed clean.

---

## 3. Post-Fix Re-Measurement Confirmation (`postfix_verify_008.json` & Refreshed `econ_bench.json`)

After applying all correctness fixes above (including widened CoreText/border padding, highlight hashing, and exact integer scroll anchoring), affected measurements were repeated:
- **Differential & live verification:** `126 / 126` live steps (`0` mismatches; `mut_q = 0.0080`; highlight set/move/clear + subpixel drift verified).
- **Economics sweep (`econ_bench.json`):** `F_total = 1,261 µs`, `A = 35 µs`, `q = 1%` → `47 µs` (`26.8×`), `q = 5%` → `82 µs` (`15.4×`), `q = 35%` → `497 µs` (`2.54×`), slowdown confirmed at `q = 65%` (`0.985×`) and `q = 80%` (`0.817×`, `+7.1%` energy).
- **Live `Hokka.app` post-fix 3-run verification (`postfix_verify_008.json`):**
  - `F01_wikipedia_tr.html` (CG scroll): `wall_p50 = 1,491 µs` (`-78.3%` vs full `6,860 µs`), `q = 3.72%`, `energy = 1,021.3 mJ` (`-50.2%`).
  - `F05_chat_app.html` (CG typing): `wall_p50 = 539 µs` (`-74.7%` vs full `2,127 µs`), `q = 1.72%`, `energy = 476.0 mJ` (`-73.2%`).
  - `F10_animated_opacity.html` (GPU AR-SCC): `gpu_p50 = 7.93 ms` (`-86.4%` vs full `58.4 ms`), `q = 3.40%`, `energy = 197.0 mJ` (`-40.4%` vs `A`).

---

## 4. Open Follow-Up Items (Non-Blocking for Research PR)
1. Expose monotonic `scene_revision: u64` from Goose `layout_document()` to skip per-scroll UTF-8 text re-hashing on `F01`/`F06` (`122–173 µs` → `< 5 µs`).
2. Profile and resolve the isolated `16.1–32.3 ms` single-frame `max_ms` tail spike observed in 60s active-scroll endurance.
3. Run native Windows (`Direct2D/WIC`) and Linux (`Cairo/X11`) validation on native hardware (currently **BLOCKED** locally).
