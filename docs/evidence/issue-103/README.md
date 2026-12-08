# #103 — conditional rules (`@supports`, `@media`, `@container`)

Linux x86_64, Goose v2026.5. Base `3f07dba` (after #170/#171). This slice is
the live `core/css.goose` parser, which previously kept a crude @supports
shortcut ("apply unless the prelude contains `not`"). It now uses the imported
Conditional Rules evaluator from `core/css_parser.goose`.

## Fixes

| Fix | Where |
|---|---|
| Live `@supports` evaluates the condition instead of the `not` substring check | `core/css.goose::parse_css_range` |
| `not(x)`/`only(x)` are function tokens, not keywords (whitespace required) | `core/css_parser.goose::cond_is_keyword` |
| Mixing `and`/`or` at one nesting level is invalid | `CondFrame.op_mask` |
| Malformed declaration values (`0]`, a second colon, top-level `and`/`or`, stray `!`) cannot satisfy a condition | `supports_value_sane`, `val_has_no_bang` |
| `@supports at-rule(@name)` with CSS hex escapes | `support_at_rule_known` |
| `font-format()` / `font-tech()` single-keyword checks | `support_font_format_known`, `support_font_tech_known` |
| `selector()` rejects selector lists and accepts `::picker()`/`::picker(select)` and chained `::details-content::before` | `core/selector_parser.goose` |
| Unknown functions are general-enclosed and evaluate false (so `not unknown()` is true) | `eval_supports_cond_with_sels` |

`judges/run_judges.py` J19 covers the grammar, `at-rule()`, font functions and
`selector()` list rejection.

## WPT evidence

Pinned WPT `7901dcf`, `css/css-conditional/`: 129 reftests discovered from
`rel=match`, real PPM pixel compare.

```
python3 judges/wpt_runner.py --manifest docs/evidence/issue-103/manifest-css-conditional.json \
  --suite css_conditional --out docs/evidence/issue-103/wpt-final.json
```

| Step | Pass |
|---|---:|
| Baseline before this slice | 52/129 |
| After @supports evaluator + grammar | 61/129 |
| After sane-value checks | 67/129 |
| After `selector()` list/picker fixes | 71/129 |
| After `font-format`/`font-tech` | **73/129** (56.6%) |

Raw reports: `wpt-baseline.json`, `wpt-final.json`.

## Remaining gaps

- 21 INFRA_ERRORs need JS APIs outside this issue (`canvas.getContext`,
  `dialog`, `CSS.registerProperty`, `getSelection`, `document.createTouch`…).
- Container-query layout: `display-in-container`, `query-style-color`,
  `no-layout-containment-*`, `inline-size-bfc-floats`, `multicol-inside-container`
  need real containment/container-unit layout (#105/#133).
- Conditional contents: `@keyframes`, `@counter-style`, `@font-face` inside
  conditionals (animation/counter/font features are not implemented).
- CSS rule ordering after `@supports` (`at-supports-045`, `at-media-003`) and
  namespace-validity tracking (`at-supports-namespace-00x`).
- `at-supports-030/046/048` are malformed-recovery/nesting edge cases.

Cascade layers, `@property` and the media-type tokenizer from #162 remain in
place; the issue stays open for the remaining #103 algorithms and the #68 gate.
