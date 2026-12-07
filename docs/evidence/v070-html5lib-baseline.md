# v0.7.0 HTML5lib Baseline (#96)

- **Hokka commit:** `feat/v070-html-foundation` (base `a175ba8`)
- **Anser donor:** `85c13db8757725d0ff38fe6c52f4c09fa806e843`
- **html5lib-tests tokenizer corpus:** `c5495c539ca8a79c3c5107f5f14010bcff9a35d5`
- **WPT tree-construction corpus (`html/syntax/parsing/resources/*.dat`):** `7901dcf`

## Results

| Engine | Tokenizer | Tree Construction |
|---|---|---|
| Hokka (`core/html.goose`) | 0 / 7042 (0.00%, skipped=4, no standalone tokenizer) | 102 / 1761 (5.79%, skipped=212) |
| Anser (`html/tokenizer.goose` + `html/tree_builder.goose`) | 7014 / 7042 (99.60%, skipped=4) | 1633 / 1761 (92.73%, skipped=212) |

Excluded cases: `xmlViolation.test` (4 cases), `scripted_*.dat`, `#document-fragment` tests, and lone-surrogate inputs (212 tree cases).
