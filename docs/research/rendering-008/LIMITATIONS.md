# Experiment 008 — Scope & Limitations (`LIMITATIONS.md`)

1. **Single-Process Architecture Confounder in Cross-Browser Memory (`#19`):**
   Hokka currently runs as a single-process preview without multi-process site isolation, whereas Safari/WebKit, Chrome, and Firefox run full sandboxed multi-process architectures. Lower process-tree `phys_footprint` in Hokka must not be attributed solely to incremental rendering.

2. **Snapshot Capacity Ceiling (`1,800` Scene Items):**
   To strictly enforce the preregistered `≤ 64 KiB` metadata ceiling (`sizeof(HokkaDamageTracker) = 57,648 B`, verified by `_Static_assert`), `host/damage.c` caps per-item snapshots at `HOKKA_DAMAGE_SNAP_CAP = 1,800`. Pages with `> 1,800` Scene IR items safely fail closed to `HOKKA_DAMAGE_FALLBACK_SNAPSHOT_CAP` (full repaint) with zero memory growth.

3. **Platform Coverage (macOS Native Verified; Windows & Linux Blocked Locally):**
   The portable damage engine (`host/damage.c`), clipped scene painter (`host/scene_painter.c`), and WebGPU partial upload / scissored AR-SCC (`host/wgpu_present.c`) are pure platform-independent C. However, native execution and hardware benchmarks in Experiment 008 were measured exclusively on Apple Silicon macOS (`M3 Pro`, Metal via `wgpu-native`). Windows (`Direct2D/WIC`) and Linux (`Cairo/X11`) native shells remain **BLOCKED** for native validation until tested on those OSes.

4. **Scroll Upload Without Second GPU Texture:**
   On CPU/CoreGraphics scroll frames, `hokka_damage_scroll_shift_bgra` reuses `85%–96%` of rasterized pixels in-place on `pixel_buf`, but uploads the shifted buffer to `page_tex` in full because WebGPU prohibits overlapping `CopyTextureToTexture` on the same texture without allocating a second `~20 MiB` full-viewport GPU texture. On GPU AR-SCC, scroll frames similarly render full-viewport into `page_tex`.

5. **Unsupported Non-Local Effects Fail Closed:**
   Arbitrary SVG filter graphs, CSS 3D perspective transforms, and fractional physical-pixel scrolls (`Δs * dpr ∉ Z²`) are not incrementally reused in the runtime slice; they conservatively fall back to full viewport repaint. Local bounded-radius filters and backdrop-filters are formalized in Lean 4 and verified in the portable integer differential suite (`diff_test.c`), while Hokka's current Scene IR (`core/types.goose`) does not yet emit CSS `filter`/`backdrop-filter` primitives.

6. **Formal Verification Scope Boundary:**
   Lean 4 (`research/rendering-008/formal/`) verifies the mathematical damage algebra, integer rectangle/dilation geometry, non-associative rounded `RGBA8` compositing preservation, scroll reuse, and 8 unsafe-rule counterexamples. It does not formally verify the C/Objective-C/WGSL compiler output; implementation fidelity is verified empirically via `14,122` byte-exact differential transitions (including ASan/UBSan and live Hokka Core + WPT reftests).

7. **Energy Measurement Resolution:**
   Hardware energy (`ri_energy_nj`) is measured via macOS `proc_pid_rusage(RUSAGE_INFO_V6)` per-process energy counters on Apple M3 Pro (which capture CPU/SoC process-attributed energy in nanojoules, not wall-socket display backlight power).
