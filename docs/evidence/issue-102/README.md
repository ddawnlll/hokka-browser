# #102 — Selectors Level 4: `:nth-child(An+B of S)`

Linux x86_64, Goose v2026.5. Base `8be9baa` plus the #103 slice. The selector
parser/matcher already carried the donor Level 4 implementation (`:is`,
`:where`, `:not`, `:has`, attribute/case handling). The missing Level 4
feature was the `of <selector-list>` argument on the child-indexed pseudos.

## Fixes

- `:nth-child()` / `:nth-last-child()` accept `An+B of S`, including
  `of.target` with no whitespace and `of/* comment */target`.
- The `of S` list is parsed as one group; matching counts only siblings that
  match S and requires the subject itself to match S.
- Specificity is the pseudo-class plus the most specific selector in S
  (Selectors 4 §17), matching `nth-child-specificity-*`.
- `:nth-of-type()`/`:nth-last-of-type()` reject `of`, and an empty S makes the
  selector invalid.
- Added `::picker()`/`::picker(select)`/`::picker-icon` and chained
  `::details-content::before` validity (from the #103 selector() work).

`judges/run_judges.py` J20 covers matching, sibling filtering, specificity and
an invalid form.

## WPT evidence

Static subset of pinned WPT `7901dcf` `css/selectors/`: reftests with
`rel=match` and no `<script>` (112 executable, 5 without a local reference).

```
python3 judges/wpt_runner.py --manifest docs/evidence/issue-102/manifest.json \
  --suite css_selectors_static --out docs/evidence/issue-102/wpt-final.json
```

| Step | Pass |
|---|---:|
| Baseline | 51/117 |
| `An+B of S` parser + matcher | 59/117 |
| non-matching subject index guard | 74/117 |
| no-space `of` + specificity | **76/117 (65.0%)** |

The `nth-child-of-*` cluster now passes except the nested/universal cases below.

## Remaining gaps

- `:dir()` — directionality pseudo-class not implemented (7 static tests).
- `:lang()` matches only exact/prefix tags; the `lang-*` range/wildcard cases
  still fail (10).
- `:featureless` custom-element selectors (5) need a featureless-element model.
- Default-namespace handling for `:is`/`:not` (`*-default-ns-*`) and `*|*`
  inside `of` (`nth-child-of-universal-selector`).
- `nth-child-of-not`, `nth-child-of-nth-child` and `nth-of-invalid` nested
  pending-group/malformed edge cases.
- Visited-link matching and style sharing.
- The selector candidate-index/p95/memory evidence, full testharness suite and
  the #68 gate remain outstanding.

#102 stays open.
