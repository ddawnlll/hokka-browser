# Experiment 006.9 — Cross-Browser Evaluation

**BLOCKED in this session.** No Linux Chrome/Firefox run was performed
(the brief requires Linux; this host is macOS), and no native
Windows run exists. No superiority claim is made.

Prior, non-comparable context (Experiment 004, macOS, different
workloads — do not substitute for an Exp 006 comparison):
`docs/research/rendering-004/RESULTS.md` reports Hokka settled
footprint 92–120 MiB vs Safari 323–409 MiB on scroll workloads,
confounded by Hokka's single-process preview architecture vs Safari's
14 processes, with Hokka slower in scroll FPS on GPU workloads.

Required protocol when unblocked: identical pinned fixtures and JS
workloads; default security on; compare default policy vs
memory-saving policy vs discard/reload vs Hokka PARKED; report total
physical, peak, inactive-tab memory, switch latency p50/p95/p99,
reload frequency, state-preservation assertions, energy, and network
bytes on restore; disclose process-isolation differences; logical
ledger vs physical reported separately (we have seen them diverge by
20× — MEMORY_BREAKDOWN.md).
