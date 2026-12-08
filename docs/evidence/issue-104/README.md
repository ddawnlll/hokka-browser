# #104 — generated content and pseudo-elements

Linux x86_64, Goose v2026.5. Base `e851f0c` (after #166/#167). Reference
binary for the "before" crops is `b7f0ffa` (no #104 changes).

## What changed

| Fix | Where |
|---|---|
| `::before`/`::after` with different content were interned into one style record because `style_eq` ignored content offsets | `core/css.goose::style_eq` |
| XHTML `<![CDATA[ … ]]>` style wrappers reached the CSS tokenizer | `core/html.goose::collect_html_resources` |
| `content: attr(name[, fallback])` was unsupported | `core/css.goose::apply_attr_content` |
| Generated content did not contribute to intrinsic widths (table cells collapsed to one word per line) | `core/layout.goose::measure_pseudo_intrinsic` |
| `::before` did not anchor the block's pending top margin (`body:before` painted at y=0) | `core/layout.goose` block layout |
| CSS string escapes (`\A`, `\HHHH`) and `none` were bypassed in the live `content` path | `core/css.goose::apply_declaration` |
| Pseudo styles did not inherit `white-space` | `core/css.goose` pseudo style seed |
| Block pseudo backgrounds/borders were not painted (and `body::before` background must not reach the canvas) | `core/layout.goose::emit_pseudo_content` |

`judges/run_judges.py` J18 covers all seven regressions.

## WPT evidence

Pinned WPT `7901dcf`, `css/CSS2/generated-content/`: 221 executable reftests
(5 have no local reference) discovered from `rel=match`, run through the real
PPM pixel comparer. Command:

```
python3 judges/wpt_runner.py --manifest docs/evidence/issue-104/manifest-css-generated.json \
  --suite css_generated --out docs/evidence/issue-104/wpt-css-generated-after-ws.json
```

| Step | Pass |
|---|---:|
| Baseline (`b7f0ffa`) | 19/226 |
| + CDATA + dedup | 23/226 |
| + `attr()` | 79/226 |
| + intrinsic sizing | 90/226 |
| + margin anchoring | 105/226 |
| + escapes/inheritance | **106/226** |

Before/after/reference crops (`crops/`):

- `content-037-*`: an empty 20 px box with the text stacked outside it becomes
  the reference 104 px cell with green `PASS PASS`; exact pixel match.
- `after-content-display-001-*`: only `Filler text` becomes `Filler text
  Filler text` on one line, visually identical to the reference; the runner
  still counts 160 anti-aliasing/kerning pixels because the pseudo run is
  shaped separately from the preceding text.
- `background-color-body-propagation-010-*`: `body::before` now paints its
  own green block background while the canvas stays white; the after crop is
  pixel-identical to the reference.

## Remaining gaps (kept open)

- CSS counters and `counter()`/`counters()` in `content` — 52 failing reftests.
- `open-quote`/`close-quote` and the `quotes` property — 19.
- `content: url(...)` — 6; the live `Style` path has no URL content box.
- Only block pseudo backgrounds/borders are painted; inline pseudo backgrounds
  and the exact geometry of wrapped block pseudo text remain (e.g.
  `content-171` still differs by 3,792 pixels).
- `white-space: pre-line` still collapses like `pre`; regular DOM text with
  `white-space: pre` is normalized before layout.
- Remaining string reftests are dominated by the separate-shaping pixel diff
  and legacy layout cases, not by missing generated text.

## No regression in the pinned reftest suites

`python3 judges/wpt_runner.py --suite reftests --hokka-only` (25 files):
baseline 18/25, after **19/25** (the new pass is
`background-color-body-propagation-010`). The backgrounds INFRA_ERROR and the
cascade/normal-flow/html-rendering failures are unchanged and pre-existing.
Raw reports: `wpt-standard-baseline.json`, `wpt-standard-after.json`.

These are donor gaps too: Anser's `parse_css_content` supports only strings,
`none` and `url()`, with no counter/quote implementation. #104 stays open
until the official suite and the #68 gate pass.
