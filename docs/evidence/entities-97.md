# #97 — Entity tables, UTF-8 primitives and the encoding path

Linux x86_64, Goose v2026.5. Base `b793ca1` (after #162/#166).

## Provenance

| Donor file | SHA-256 | Imported as | Adaptation |
|---|---|---|---|
| `html/entities.goose` | `43067da6108a9acc577dcbdce9a59953ab60dd08736501457e8bfab16cdfad8c` | `core/entities.goose` | removed `namespace anser;`, `import dom.utf8` → `import utf8` |
| `dom/utf8.goose` | `fd80468919ca5b5e70160434763b162fed684d0914d7a89a5095c1d50b229780` | `core/utf8.goose` | removed `namespace anser;` |
| `tools/gen_entities.py` | `33205ec4f37799f4ace600344eaf6f9b77fbbf8f1cb352f2a68743f9900dff35` | not copied | tables are imported, never regenerated |
| `tests/entities_test.goose` | `131d200fe96a5d576c332bde3f9b11ec417a160bd3852665b18457516857502b` | `core/entities_test.goose` | `lit` runner replaced by `assert`; same assertions |

Donor revision: Anser `85c13db8757725d0ff38fe6c52f4c09fa806e843` (Apache-2.0,
headers retained). The lookup tables are byte-identical; only the namespace
and import lines differ, which `diff -u` confirms.

## What changed

- `core/entities_test.goose` replays the donor entity, UTF-8 and foreign-table
  assertions against the imported copies. It lives beside the core files
  because Goose only resolves same-directory imports; `make entities-test`
  builds it standalone and it is unreachable from `core/hokka.goose`.
- `core/encoding.goose::decode_utf8_validated` now calls the imported
  `decode_utf8`/`append_utf8` instead of keeping a second UTF-8 state machine.
  Sniffing order (BOM → transport → `<meta>` → UTF-8), the supported legacy
  encodings and the transport API are unchanged. Malformed input now consumes
  WHATWG maximal subparts instead of one replacement per byte.
- `tests/encoding_entities_test.py` proves the wiring end to end: BOM
  precedence, meta-declared windows-1254/iso-8859-9/windows-1251/iso-8859-15/
  windows-1252, malformed UTF-8, Turkish/CJK/Arabic round-trip, numeric C1
  remapping, and attribute entity ambiguity. It also runs the supported subset
  of the pinned html5lib encoding corpus.

## Verification

| Check | Result |
|---|---|
| `make entities-test` | PASS (donor assertions: entities, UTF-8, foreign tables) |
| `tests/encoding_entities_test.py` | PASS, 16 matrix checks |
| `tests/encoding_transport_test.c` | PASS (transport charset, meta conflict, BOM override, UTF-16LE transport) |
| html5lib encoding corpus (`tests1.dat`, `tests2.dat`) | 14 passed, 67 skipped, 0 failed |
| `make test` | PASS (log in the worktree `build/97-make-test.log`) |
| `make citations` | PASS |

Corpus skips are honest, not failures: 67 cases expect an encoding Hokka does
not implement (iso-8859-2, euc-jp, big5, …) or expect the Windows-1252
*fallback* where Hokka deliberately defaults to UTF-8. Both are preserved by
#97's contract, which forbids replacing Hokka's encoding set.

## Size and allocations

- Imported tables: 39,071 bytes — 16,641 name bytes, 2 × 2,231 `u32`
  codepoints, 2,232 `u16` offsets, 59 `u16` bucket bounds.
- Browser text section: 37,916,572 → 37,940,684 bytes (+24,112); binary file
  71,206,840 → 71,233,656 bytes (+26,816, +0.04%) at the same base.
- `decode_char_ref` appends directly into the tokenizer's existing text or
  attribute buffer; it performs no per-entity heap allocation.
- 20 runs of `--bench fixtures/wikipedia_portal.html`: peak allocation
  19,006 KiB median (p95 19,196; max 19,212) and pipeline 170.4 ms median.
  The pre-#97 base measured 19,032 KiB median on the same fixture, so the
  shared decoder adds no measurable memory.

## Limits

- The full donor `tests/entities_test.goose` cannot run unmodified because it
  imports the `anser` package; the assertions were ported one-for-one instead.
- Unsupported html5lib encodings remain unsupported by design (#43/#45).
- Transport-charset precedence is covered by the native
  `tests/encoding_transport_test.c`, because the CLI has no transport charset
  flag. It checks transport-over-meta, BOM-over-transport and a BOM-less
  UTF-16LE transport declaration.

## Re-verification — 2026-12-13 (main `701492f` + PR #222)

Same checks re-run on current main after the Lexbor integration (#176):

| Check | Result |
|---|---|
| `make entities-test` | PASS (donor assertions: entities, UTF-8, foreign tables) |
| `tests/encoding_entities_test.py` | PASS, 29 matrix checks; html5lib encoding corpus 49 passed, 32 skipped (unsupported encoding or UTF-8 default), 0 failed |
| `make encoding-lexbor-test encoding-transport-test` | PASS |
| `python3 judges/run_judges.py` | PASS (ALL ENGINE JUDGES PASSED) |

Note: #176 supersedes the encoding-set preservation above — the corpus
pass count rose 14 → 49 because Lexbor now decodes the legacy encodings
(SJIS, GBK, Big5, EUC-KR, …) that #97 deliberately left unsupported. The
entity tables, UTF-8 primitives and sniffing policy are unchanged; the
transcoder behind them is now the pinned Lexbor module (see #176 record
in `docs/evidence/issue-176/`).
