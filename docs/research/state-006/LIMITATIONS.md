# Experiment 006 — Limitations

- Single-document architecture: one `Engine` + one V8 isolate; per-tab
  PARKED/FROZEN measurement impossible until per-tab documents exist.
- macOS-only measurements on one machine (M3 Pro, 18 GiB). No Linux
  Chrome/Firefox, no Windows, no Safari run in this experiment.
- Physical memory via `phys_footprint` (shared pages included; PSS
  needs root on macOS). Peak via `/usr/bin/time -l` maxrss.
- PARKED `clear()` releases logical length, not Goose stack capacity;
  physical return happens on Discard+trim. RSS flatness over cycles is
  evidence of no leak, not of physical reclamation.
- Energy not measured (no powermetrics run); CPU proxies only.
- Sanitizers (ASan/UBSan) not run over new code paths.
- Policy study is synthetic (seeded generator), not trace-driven.
- Lean results are about the abstract model only.
- Fixtures are tracked/pinned; live-site nondeterminism avoided by not
  claiming live-site results.
- Concurrent owner commit `1abcab8` (Makefile) landed on the research
  branch mid-session; baseline pin remains `d541c3c…` and the PR flags it.
