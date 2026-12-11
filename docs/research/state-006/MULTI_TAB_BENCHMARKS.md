# Experiment 006.5 — Real Multi-Tab Workloads

**BLOCKED as specified.** Hokka in this checkout has one page Engine and
one V8 isolate; N tabs do not hold N documents. `--lifecycle-bench`
n∈{1,5,10,20,50} therefore measures one document plus N simulated
ledger GPU surfaces (flat ~9.9 MiB physical at every N;
`research/state-006/raw/baseline.json`, chart `tabs_memory.svg`).
Reporting these as multi-tab memory would be fabrication; they are
reported here only as proof that the bench is simulated.

What was measured instead (single-document, real):

- Fixtures: welcome, web_bench_docs, wikipedia_portal,
  wikipedia_wu_wei (tracked) + generated heavy DOM ± JS heap.
- Budgets: the 1 GiB ledger contract exists (`budget_bytes`); 512 MiB /
  2 GiB process caps are research targets, not enforced caps — not
  claimed.
- Traces: park/resume ×100 on one document (CORRECTNESS.md). Sequential/
  random switching traces require per-tab documents — BLOCKED on the
  per-tab Engine/isolate architecture (REPRESENTATION_LADDER.md).

Live third-party sites (Wikipedia/GitHub/Discord-like) were not used as
workloads in this session; pinned tracked fixtures were. Unsupported
sites are not distinguished because no live-site run is claimed.
