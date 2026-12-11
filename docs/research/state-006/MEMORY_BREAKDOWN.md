# Experiment 006 — Memory Breakdown

Provenance: `research/state-006/raw/baseline.json` was regenerated with the
final binary at HEAD `1abcab848d2bf3377ff8d2bba6a57280779b403b` (parent
baseline `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` plus the concurrent
Makefile commit and this PR's PARKED change). Consequently
`frozen_accounted_bytes` below are *post-PARKED* values (semantic released);
the pre-change portal core total with semantic materialized is 542,946 B
(from `--park-cycles` active_bytes). Apple M3 Pro (Mac15,6), 18 GiB RAM,
macOS 26.1 (Darwin 25.1.0, arm64) · medians of 5. Logical = Goose ledger
accounting; physical = macOS `phys_footprint` / peak RSS. The two are
**not** interchangeable.

## Headline findings

1. **The ledger's tab GPU bytes are simulated.** `--lifecycle-bench`
   registers N tabs at 4 MiB each over ONE loaded document
   (`cli/hokka_cli.c`, `hokka_tab_register(4MiB)`). At N=50 the ledger
   claims 210,223,546 B active while physical footprint is flat at
   ~9.9 MiB for every N. Any "memory vs tabs" curve from this bench is a
   ledger artifact, not multi-tab memory. (Chart: `charts/tabs_memory.svg`.)
2. **V8 dominates physical memory when JavaScript runs.** Identical DOM
   (3000 paragraphs), peak physical: with a script allocating a 32 MiB
   ArrayBuffer + 200k objects → 96,829,440 B (92.4 MiB); without the
   script → 17,661,952 B (16.8 MiB). The JS heap accounts for ~82% of the
   JS-case peak. Goose-side derived caches are three orders of magnitude
   smaller (below).
3. **Physical floor after discard+trim ≈ 9.2 MiB** on the portal fixture
   (process + runtime retained; Goose arenas compacted). Cold-process
   footprint before load: 1,696 KiB (median `phys_cold_kib`).

## Per-fixture logical accounting (Goose ledger, `--ledger` mode)

`--ledger` registers one tab with a simulated 8 MiB GPU surface, so
`active_accounted_bytes` includes 8,388,608 B of simulation. Core-only
(frozen) values:

| Fixture | Core logical (frozen) | DOM nodes | Scene | Semantic | Styles | Phys active→discarded (KiB) |
|---|---|---|---|---|---|---|
| welcome.html | 22,096 B | 137 | 59 | 22 | 21 | 4,545 → 4,513 |
| web_bench_docs.html | 185,096 B | 1,341 | 682 | 325 | 13 | 4,705 → 4,497 |
| wikipedia_portal.html | 508,346 B | 2,713 | 1,153 | 760 | 173 | 9,873 → 9,233 |
| wikipedia_wu_wei.html | 22,969 B | 151 | 54 | 35 | 22 | 5,793 → 5,761 |

Portal decomposition (ledger rates in `core/lifecycle.goose`), summing to
the active core total 542,946 B (semantic materialized, pre-freeze):
nodes×56 = 151,928 B; scene×76 = 87,628 B; semantic×32 = 24,320 B;
sem_text = 11,280 B; styles×88 = 15,224 B; remainder = 252,566 B
(slots×12 + attrs×16 + text_buf + css_buf + images metadata).
Parked/frozen total = 542,946 − (24,320 + 11,280) = 508,346 B ✓.
Chart: `charts/portal_categories.svg`.

## apply the §0 formula

With f = fraction of total physical memory in a subsystem and k = its
compression factor, max saving S = f×(1−1/k). For the JS-heavy case
f(V8 heap) ≈ 0.82, so Goose-cache work (f < 0.01) cannot materially
reduce total memory even if eliminated entirely; for JS-free pages the
process floor (~9 MiB) dominates everything. **Representation research
must target the V8 heap or not bother** — which is why §4 (V8
feasibility) is the gate. Answer there: no live-isolate checkpoint API.

## Accounting caveats

- macOS `phys_footprint` counts shared pages (e.g. system libraries) in
  this process; with a single-process browser there is no sibling-process
  double-count inside Hokka, but cross-browser comparisons must not sum
  footprints naively (see CROSS_BROWSER.md).
- `adopted_image_bytes` counts decoded RGBA at natural size per
  `ImageMeta`; host-side caches (glyph atlas, decoded-image store in
  `core/image.c`/host) are not in the Goose ledger (documented SKIP in
  `adopted_image_bytes`).
- Allocator overhead/ fragmentation is inside physical numbers but not
  separable from ledger numbers; we report both and never equate them.
- Shared resources: one Engine, one V8 isolate, one canvas — there is
  exactly one document's worth of state in the process (see
  REPRESENTATION_LADDER.md). Per-tab shared/unique splitting does not
  yet exist to be measured.
