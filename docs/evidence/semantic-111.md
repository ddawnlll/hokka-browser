# #111 — Semantic IR roles, names and refs

Linux x86_64, Goose v2026.5. Base `f44e0fd61947c1a956d3b2ec91176ee635b6642b`.
Donor Anser `85c13db8757725d0ff38fe6c52f4c09fa806e843` (`a11y/`,
`tests/a11y_test.goose`), already imported with its license.

## What changed

`--semantic` now projects Anser's role mapping, accessible-name precedence and
hidden-subtree pruning over Hokka's one Indexed DOM. Interactive nodes keep the
existing document-scoped generational `eN` handles; there is no second
persistent accessibility tree.

## Verification

| Check | Result |
|---|---|
| `tests/semantic_refs_test.c` (native ref lifetime) | PASS |
| `tests/semantic_integration.py` (CLI roles, names, refs) | PASS |
| 12 H0 HTML5lib fixtures | PASS |
| J1/J3 judges and `make citations` | PASS |
| Pinned WPT `accname/basic.html` expectations | CLI matches; WPT 0/2 because its `get_computed_label` WebDriver hook is absent |

## Review blockers fixed

1. **Disabled ancestor fieldset.** Actionability now uses the existing
   `sel_is_disabled_elem`, including the first-`<legend>` exception, instead of
   only the node's own `disabled`/`aria-disabled`. `hokka_dom_set_attr` records
   the interned attribute atom so attributes written through the host API are
   visible to selector and semantic checks. The native test disables and
   re-enables an ancestor fieldset.
2. **Label association cost.** Labels are indexed once into a control→label
   dictionary with linked `next` indices, replacing the previous
   `controls × labels` rescan. `aria-labelledby` and `for` targets resolve
   through a snapshot ID index built in the same pass.

## Cost (20 runs, `--bench`, this host)

| Fixture | Before p95 | After p95 | Serialized bytes |
|---|---:|---:|---:|
| `tests/semantic_integration.html` | 81.6 µs | 186.4 µs | 1157 → 1666 |
| `fixtures/wikipedia_wu_wei.html` | 99.7 µs | 151.4 µs | 4162 → 5091 |

The growth is the added role/name projection; absolute build time stays under
0.2 ms. No memory regression was observed in `mem_after_reset_trim_kib`.
