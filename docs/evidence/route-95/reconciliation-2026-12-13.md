# #95 reconciliation — Route A/B measurement record (2026-12-13)

Linux x86_64, Goose v2026.5. Frozen fixture: `fixtures/wikipedia_portal.html`
(122,259 bytes), JS off. Serialized one-host runs, 20 per engine.

Donor: Anser `85c13db8757725d0ff38fe6c52f4c09fa806e843` (pinned,
`third_party/anser/PIN`). Hokka: main `701492f` + PR #222 (`43c39db`).

## Method

- Route A (Hokka): `./build/hokka --bench fixtures/wikipedia_portal.html`,
  20 runs → `load_parse_style_layout_us`, `mem_peak_kib`.
- Route B (Anser core): donor `bench/run_anser.goose` pipeline
  (init → parse → compute_styles → layout_document_with_table →
  paint_layout_tree) over 9 pages/process, 20 processes. A minimal
  batchbench harness built from the donor core only (no kiln/gosling/
  goose-icu/goose-webgl, no GUI) — the donor CLI itself needs those
  sibling packages, which Route B forbids depending on.
- Process maxrss: `wait4` rusage, single run each.

Raw 20-run files: `/tmp/anser-route/route95-{hokka,anser}-20run.jsonl`.
Summary: `route-cpu-rss-20run-2026-12-13.json` (regenerate with
`_summarize_2026-12-13.py` while the raw files exist).

## Result

| Metric (20 runs) | Hokka Route A | Anser core Route B |
|---|---|---|
| Pipeline | 62.9 ms median (p95 65.5) load_parse_style_layout | 4.52 ms/page median (p95 5.25) full_page incl. paint |
| Peak bench memory | 19,210 KiB median (p95 19,418) | — |
| Process maxrss (single run) | 19,360 KiB | 10,012 KiB |

Hokka's figure excludes paint; Anser's includes it, so the gap is a
lower bound. Route B remains faster and smaller, but adopting it still
means either a second persistent DOM or rewriting the style, layout,
semantic, pointer and V8 binding layers that consume `eng`. The go/no-go
stands: **Route A GO, Route B NO-GO** on total migration effort with
equivalent correctness, not on raw pipeline speed.

## Corpus (frozen, pinned)

html5lib-tests tokenizer `c5495c5`
(`/tmp/html5lib-pinned`, `tools/html5lib.py --bin anser-batch`):

```
TOTAL: 7014/7042 (99.60%) | skipped=4   (skips are xmlViolation.test only)
```

Matches the #96 baseline exactly. Tree-construction corpus (WPT
`7901dcf` `.dat` files) is not present in the html5lib-tests checkout
(the runner skips when absent); the #96/#98 recorded counts
(1633/1761 tree) stand from the earlier frozen-corpus run.

## #65/#67 baseline note

#65 (WPT baseline) and #67 (benchmark corpus) are closed; their frozen
baselines are the recorded html5lib/WPT counts above and the
`fixtures/wikipedia_portal.html` bench used here. No new baseline
denominator is introduced by this reconciliation.
