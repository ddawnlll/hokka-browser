# v0.7.0 Migration Route Decision (#95)

- **Decision:** **Route A (leaf port into Hokka's single Indexed DOM)** — GO. Route B (pure Anser core adapter) — NO-GO.
- **Measured 20-run parse benchmark (`fixtures/wikipedia_portal.html`, 122 KiB, JS-off):**
  - Hokka current (`core/html.goose`): `2424.2 ms` (102/1761 WPT tree-construction, 0/7042 tokenizer)
  - Anser parser (`html/tokenizer.goose` + `html/tree_builder.goose`): `193.0 ms` (7014/7042 tokenizer, 1633/1761 tree-construction)
- **Rationale:**
  - Route B (`anser::Document`) would either maintain two persistent DOMs (violating the single-Indexed-DOM invariant in `#93`) or require rewriting Hokka's `css.goose`, `layout.goose`, `semantic.goose`, `pointer.goose`, and `host/v8-host` bindings.
  - Route A imports Anser's leaf modules (`dom/utf8.goose`, `dom/limits.goose`, `html/entities.goose`, `html/tokenizer.goose`, `html/tb_state.goose`, `html/tree_builder.goose`, `html/foreign.goose`) and emits directly into Hokka's single `eng.nodes` / `eng.slots` / `eng.attrs` / `eng.text_buf` / `eng.css_buf` / `eng.doc_meta`.

---

## Refresh — 2026-12-08 (post Anser tokenizer/tree-builder port)

Re-measured at `b7f0ffa` on the same 122 KiB frozen fixture
(`fixtures/wikipedia_portal.html`), JS off, 20 runs each, serialized on one
host. Route A is the current Hokka pipeline; Route B is the standalone Anser
core built from the pinned donor (`bench/run_anser.goose`, Goose `v2026.5`).

| Metric (20 runs) | Hokka (Route A) | Anser core (Route B) |
|---|---:|---:|
| Pipeline time | 157.9 ms median (p95 203.9 ms) | 14.0 ms/page median (p95 18.9 ms) |
| HTML parse | included above | 2.9 ms median (p95 3.3 ms) |
| Process user CPU | 0.202 s median | 0.170 s median (9 pages/process) |
| Peak RSS | 18.5 MiB median (max 19.3) | 11.0 MiB median (max 11.5) |

Hokka's figure is `load_parse_style_layout_us` (parse, style and layout, no
paint); Anser's `full_page` includes paint, so the gap is a lower bound.

The original 2,424 ms Hokka parse figure predates the imported tokenizer and
tree builder; the current pipeline parses, styles and lays out this fixture in
about 158 ms. Route B remains faster and smaller, but adopting it still means
either a second persistent DOM or rewriting the style, layout, semantic,
pointer and V8 binding layers that consume `eng`. The go/no-go is unchanged:
**Route A GO, Route B NO-GO** on total migration effort with equivalent
correctness, not on raw pipeline speed.

Raw runs: `docs/evidence/route-95/route-cpu-rss-20run.json` and
`route-rss-per-run.json`.
