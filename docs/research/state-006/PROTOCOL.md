# Experiment 006 — Protocol

Pinned baseline SHA: `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` (`main` at session start; a concurrent owner
build commit `1abcab8` (Makefile only) landed on the research branch during
the session and is flagged in the PR). Goose `v2026.5`
(`toolchain/goose-version.txt`), V8 `v136.0.0` via rusty_v8 `=136.0.0`
(`host/v8-host/Cargo.toml`, `toolchain/v8-version.txt`).

## What was measured, with what

- Logical ledger: existing CLI `--ledger`, `--bench`, `--lifecycle-bench`
  modes (`cli/hokka_cli.c`), Goose ledger in `core/lifecycle.goose`.
- Physical memory: `phys_footprint` via the CLI's own `current_mem_kib()`
  (macOS; PSS unavailable without root, see MEMORY_BREAKDOWN.md) and
  `/usr/bin/time -l` peak RSS. 5 runs per configuration, medians in
  `research/state-006/raw/baseline.json`. Hardware: Apple M3 Pro (Mac15,6), 18 GiB RAM, macOS 26.1 (Darwin 25.1.0, arm64).
- PARKED cycles: new CLI `--park-cycles <file> <n>` mode (this PR).
- V8 heap: `hokka_v8_heap_stats` / `hokka_v8_low_memory_notification`
  exercised by a new Rust test
  (`host/v8-host/src/lib.rs::test_parked_isolate_low_memory_probe`).
- Policy regret: `research/state-006/policy_sim.py` (synthetic instances,
  seed 20260811, exact Pareto DP optimum). Synthetic ≠ representative.
- Formal model: `research/state-006/formal/` (Lean 4.36.0, dependency-free).

## Reproduction

See REPRODUCE.md. All raw outputs are kept under `research/state-006/raw/`.

## Explicit non-goals / blocked items

Linux Chrome/Firefox comparison, native Windows, energy measurement, and
real multi-document multi-tab workloads are BLOCKED (no such runtime or
architecture in this checkout) — see LIMITATIONS.md. They are reported as
BLOCKED, never as PASS.
