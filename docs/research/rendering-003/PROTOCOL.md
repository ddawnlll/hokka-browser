# Experimental Protocol (`rendering-003`)

- **Base Commit:** `accb4a324da7b9e91dd0f87969f090500bd20cab` (`main`), `b463d3a` (`research/rendering-002`, PR #122)
- **Hardware / OS:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), **AC Power (`lowpowermode = 0`)**.
- **Toolchain:** Lean `v4.19.0`, Lake `5.0.0`, Swift `6.2.1`, Clang / Metal (`MTLMathModeSafe`), Goose `v2026.5`.
- **Statistical Protocol:** `N = 7` independent process launches per configuration, rotated method/browser order on every launch, `6` warm-up frames + `30` measured frames per launch; run-level medians, IQR, and p95 reported.
- **Correctness Gate:** Every GPU timing run verifies CPU scalar parity (`<= 1e-4` for `rgba32Float`, `<= 4.5e-3` for `rgba8Unorm`) before accepting timing samples.
