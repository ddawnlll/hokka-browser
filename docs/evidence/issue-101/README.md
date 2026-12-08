# #101 — `currentcolor` resolves at used-value time

Linux x86_64, Goose v2026.5. Base `193651b` (after #173).

## What changed

The live cascade resolves colors to packed ARGB while walking declarations, so
`border-color: currentColor; color: green` resolved against the previous
(default) color. CSS Color 4 §4.4 resolves `currentcolor` at used-value time
against the element's final `color`.

- `Style` now carries `bg_current`, `outline_current` and a `border_current`
  side bitmask.
- `background-color`, `background`, `outline-color` and the border
  color/shortcuts set those flags instead of a color.
- `resolve_currentcolor` runs once before style interning and fills the final
  colors from `color`; specific later declarations clear the relevant flag.
- `color: currentcolor` resolves to the inherited color immediately.

`judges/run_judges.py` J21 covers border/background/outline currentcolor with
the `color` declaration after the currentcolor declaration.

## Evidence

Pinned WPT `7901dcf` `css/css-color/` reftests (270):

| | Pass |
|---|---:|
| Baseline | 115/270 |
| After | **118/270** |

Focused `currentcolor`/`border-color-currentcolor` reftest set: **4/4 PASS**
(`currentcolor-001`, `border-color-currentcolor`, `t44-currentcolor-background-b`,
`t44-currentcolor-border-b`). `currentcolor-003` (first-line fragments, box
decoration, shadows/filters) still fails. `make test` PASS with J21, 819
citations.

Reports: `wpt-baseline.json`, `wpt-after.json`, `currentcolor-focused.json`.

## Remaining gaps

- `color-mix()` (7), `lab/lch` (37), `oklab/oklch` (6), `hwb()` (6) and
  `color(display-p3/a98/prophoto/rec2020/xyz/srgb)` (~70) are not implemented.
- `background-color: inherit` must inherit the `currentcolor` keyword and
  re-resolve against the child color (currentcolor-002/003).
- Visited-link currentcolor, relative color syntax, and gamut mapping.
- The full CSS Syntax/typed-value and shorthand acceptance, allocation/style
  size evidence and the #68 gate remain outstanding.

#101 stays open.
