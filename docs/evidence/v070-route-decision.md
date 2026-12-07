# v0.7.0 Migration Route Decision (#95)

- **Decision:** **Route A (leaf port into Hokka's single Indexed DOM)** — GO. Route B (pure Anser core adapter) — NO-GO.
- **Measured 20-run parse benchmark (`fixtures/wikipedia_portal.html`, 122 KiB, JS-off):**
  - Hokka current (`core/html.goose`): `2424.2 ms` (102/1761 WPT tree-construction, 0/7042 tokenizer)
  - Anser parser (`html/tokenizer.goose` + `html/tree_builder.goose`): `193.0 ms` (7014/7042 tokenizer, 1633/1761 tree-construction)
- **Rationale:**
  - Route B (`anser::Document`) would either maintain two persistent DOMs (violating the single-Indexed-DOM invariant in `#93`) or require rewriting Hokka's `css.goose`, `layout.goose`, `semantic.goose`, `pointer.goose`, and `host/v8-host` bindings.
  - Route A imports Anser's leaf modules (`dom/utf8.goose`, `dom/limits.goose`, `html/entities.goose`, `html/tokenizer.goose`, `html/tb_state.goose`, `html/tree_builder.goose`, `html/foreign.goose`) and emits directly into Hokka's single `eng.nodes` / `eng.slots` / `eng.attrs` / `eng.text_buf` / `eng.css_buf` / `eng.doc_meta`.
