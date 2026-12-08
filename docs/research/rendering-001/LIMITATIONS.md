# Limitations & Threats to Validity

1. **Power & Thermal Conditions:** All physical measurements were recorded on Battery Power (32% at start) with `lowpowermode = 1` active on macOS 26.1. Absolute latencies (ms) may be faster on AC power / High Power Mode; relative comparisons remain valid because all browsers ran under the same condition in rotated order.
2. **Security & Feature Asymmetry:** `Hokka.app` runs single-process without per-site or GPU process isolation (#19) and defaults to JS OFF (`HOKKA_JS=1` used only on `R06`). Chrome 158, Firefox 161, and Safari 26.1 run full multi-process sandboxes with JS enabled.
3. **Safari Process Attribution:** On macOS, `Safari.app` shares system WebKit daemons (`com.apple.WebKit.*`). We mitigated this by quitting Safari before each trial and taking the PID delta (`post - pre`), but residual system-level daemon sharing cannot be fully ruled out.
4. **R05_text_60s Timeout:** In `hokka_gui_bench.py`, the 60s scroll run hit the 75s subprocess timeout before printing its final `[scroll-bench] SUMMARY` line, though `hokka-render` frame timings (656+ frames) and `footprint -j` samples (baseline/mid-scroll/recovery) were captured.
5. **R16 Microbenchmark Scope:** `R16` tested rounded/bordered rectangles only (not text glyph atlases, clipping, or blending), and ran offscreen (`wgpuDevicePoll(true)`).
6. **Unsupported Workloads:** `R11` (`<svg><path>`), `R14` (`<canvas>` 2D, WebGL, WebGPU, `<video>`), CSS `linear-gradient`, and flexbox containers with >64 items are unsupported or capped in Hokka `accb4a3`.
