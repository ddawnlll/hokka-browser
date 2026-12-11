# Experiment 006 — Hypotheses (preregistered before implementation)

Baseline SHA: `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` · Research branch: `research/state-006` · Hardware: Apple M3 Pro (Mac15,6), 18 GiB RAM, macOS 26.1 (Darwin 25.1.0, arm64)

Research question: can Hokka preserve observable execution state of inactive
tabs while substantially reducing physical memory, without page reloads?

| ID | Hypothesis | Verdict (see RESULTS.md) |
|---|---|---|
| H1 | Parked tabs reclaim meaningful memory without losing observable state | **Partially supported** — real but small (derived semantic caches only) |
| H2 | At least one representation below PARKED preserves execution state while materially reducing physical memory | **Rejected under current architecture** — no per-tab isolate exists; live-isolate checkpointing is not exposed by V8/rusty_v8 (see V8_FEASIBILITY.md) |
| H3 | State-preserving representations reduce multi-tab memory vs keeping every tab active | **BLOCKED** — Hokka has no per-tab documents/isolates to measure; lifecycle bench tabs are simulated ledger entries |
| H4 | Restoration is substantially faster than equivalent page reloads | **Supported for PARKED only** (116 µs semantic rebuild vs ~21 ms reload on the portal fixture); hibernation restoration BLOCKED (not implemented) |
| H5 | A small budget-based policy captures most of the offline optimum | **Partially supported (synthetic)** — LRU/density median regret 0, heavy tail; fixed thresholds worse |
| H6 | Transition costs/energy do not eliminate benefits | **Partially supported** — transition CPU measured (~0 cost); energy NOT measured (BLOCKED) |

Preregistered targets (from the experiment brief): ≥30% session-memory
reduction on 10–20 tabs → **not testable** (no multi-document tabs);
PARKED p95 < 100 ms → met (worst cycle 143 µs); hibernation p95 < 250 ms →
BLOCKED; zero state-preservation failures in declared suite → met for the
declared subset, with named unsupported items (see CORRECTNESS.md).
