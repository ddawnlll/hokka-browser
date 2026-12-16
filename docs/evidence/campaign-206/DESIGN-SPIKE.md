# #206 — multi-document spike: BLOCKED verdict + coupling map

> Campaign Worker 3, branch `campaign/docid-spike-206`, base `ddfc270`
> ("integrated #255+#252"). Pinned WPT `7901dcf6…`, denominator
> `judges/wpt071_manifest.json` sha256
> `9a4b20d872046fa58730b10ae1d9b8a396811d7054d1ada8e3e224b6b332f2c7`
> (unchanged — verified before and after; this spike changes no code).

## Verdict: BLOCKED — deliverable (a)+(b)+(c), no engine hack

The preferred outcome (working same-origin `<iframe>` slice on a second
`doc_id` record with its own cloned Engine) **cannot land without touching
the locked two-engine selection model**, for a reason stronger than the
#243 design anticipated:

1. **Goose cannot express a `doc_id` record array at all.** `Engine` is a
   `root struct` (`core/types.goose:543`). AGENTS.md line 81 itself notes
   "A root struct cannot be an array element". Empirically (pinned Goose,
   `goose-rootstruct-probe.txt`):
   - fixed array syntax `[Engine; 4]` → `type expected, found '['`;
   - dynamic array `Engine[>..]` → `root struct Engine can only be owned
     by a local or global variable; nested root owners are not supported`;
   - the *only* expressible form is N named globals (`eng_sub0`, `eng_sub1`, …)
     with a hand-written dispatch chain — i.e. exactly the eng_page/eng_chrome
     pattern repeated. That is the locked model, not a step past it.
2. **Handle tags have exactly 1 bit for documents.** `doc_tag` is 0 or
   `DOC_CHROME_TAG` (top bit, `core/types.goose:636,645`; `core/dom.goose:20,38,56`).
   A third document needs a wider tag field (generation currently 31 bits);
   widening is a persisted handle-layout change that must be approved once,
   deliberately (as DESIGN.md §5 already said).
3. **Every export is binary if/else dispatch.** Adding `doc_id >= 2` means
   rewriting ~100 exports (see §1 census), not patching a selector.

Reusing `eng_chrome` for iframes would corrupt the privileged chrome
document; parking child nodes in `eng_page` would let one document name
another's nodes — the exact #206 violation DESIGN.md §3.1 forbids. Both
are refused. **STOP here, per instructions: blocked design, no half-measure.**

## (c) Failing-first probe (evidence, committed)

- `probe-iframe.html` + `iframe_probe_judge.py` — exit 1 (expected):
  ```
  PROBE {"src":"/child.html?x=%A4%40","contentWindow":"undefined",
         "contentDocument":"undefined","locationSearch":"no-location",
         "loadFiredSyncWindow":"false"}
  ```
  Static markup agrees: `<iframe src>` → `cw=undefined cd=undefined src=undefined`
  (`probe-before.json`). Root cause in JS: `HTMLIFrameElement` is an empty
  stub, `host/v8-host/src/dom_api.js:1853`; no navigation, no `load`.
- Targeted WPT slice (65 files: all 19 `encode-href` + all 46 `encode-form`,
  denominator untouched): **0 passed / 216479 FAIL / 550053 NOTRUN**,
  `missing-api:substr` ×216479 (`wpt-targeted-before.json`). Note: this base
  *predates* the #243 anchor fix as well — `a.search === undefined`,
  verified live (`ANCHOR search=undefined … getAttribute=null`,
  `HTMLAnchorElement` still an empty stub at `dom_api.js:1550`). So the
  href half is also red on `ddfc270`; the form half additionally needs
  real subdocuments (`encode-form-common.js`: `form.target` →
  `iframe.onload` → `iframe.contentWindow.location.search`).
- `make test`: **exit 0** before (and after — no code changed).

## (a) Coupling map — every site blocking a third document

Full machine list: `coupling-census.txt` (415 sites in core/host/linux/macos/cli).
Counts by token (core+host): `doc_cur` 125, `eng_chrome` 124, `eng_page` 122,
binary `if doc_cur == DOC_CHROME` dispatch 116, non-comment `hokka_doc_select`
call sites 21 (+comments/tests → 43 mentions overall).

| # | Site | Lines | What blocks |
|---|---|---|---|
| 1 | `core/types.goose` | 636, 640–648 | `doc_tag` field; `DOC_PAGE/DOC_CHROME/DOC_COUNT=2`; the only two `Engine` globals; `doc_cur`. No record storage exists. |
| 2 | `core/types.goose` | 543 | `root struct Engine` — cannot be array element (Goose proof above). |
| 3 | `core/hokka.goose` | 12–19, 62–95 | Header contract "engine doc_cur selects"; `main()` seeds only two engines; `hokka_doc_select` refuses `doc >= DOC_COUNT` (84). |
| 4 | `core/hokka.goose` | 100–1740 | ~100 exports, ~116 binary dispatch sites (`if doc_cur == DOC_CHROME { …eng_chrome… } else { …eng_page… }`), 92 `*__doc` bodies already take `eng: Engine&` — bodies are fine, the *dispatch* is the rewrite. |
| 5 | `core/pointer.goose` | 151–477 | 13 more binary dispatch exports (hit-test/selection). |
| 6 | `core/form.goose` | 255–615 | 8 binary dispatch exports (input/focus/submit). |
| 7 | `core/layout.goose` | 1115–1118 | `hokka_image_target_size` dispatch. |
| 8 | `core/lifecycle.goose` | 205–208 | `chrome_doc_bytes` hardcodes `eng_chrome` in page ledger; a third doc needs its own ledger rule. |
| 9 | `core/dom.goose` | 20, 34, 38, 56 | Handle = `(doc_tag\|gen31)<<32 \| slot`; 1-bit tag. Third doc ⇒ layout change + generational isolation re-proof. |
|10 | `host/chrome_doc.c` | 19, 95, 154, 164, 175, 296, 361 (+ restores) | Privileged chrome assumes doc 1 is *the* other document. |
|11 | `host/chrome_shell.c` | 28, 867, 960, 974, 988 | Same assumption in shell paint/input routing. |
|12 | `host/scene_painter.c` | 227 | `hokka_doc_current() == 0` guard (page-only highlight). |
|13 | `linux/hokka_linux.c` | 1060, 1088 | Hardcoded `hokka_doc_select(1)` for chrome. |
|14 | `host/v8-host/src/lib.rs` | 142, 328–337, 379–420, 651–652, 1145–1203, 1236–1237, 1489, 1513–1531, 1640–1648 | Single `REALM`, single `DOC_URL`, single `DOC_EPOCH`, one `ActiveVm` (isolate+context); `install_dom_bindings` installs one global set; `__hk_*` primitives resolve in the selected engine only. A second realm = per-realm URL/epoch/timers/microtasks + origin checks on every cross-realm access (#19). |
|15 | `host/v8-host/src/dom_api.js` | 1550, 1853, 1916, 2350–2367 | `HTMLAnchorElement`/`HTMLIFrameElement` empty stubs; one `_docUrl` captured at load; `__hokka_init_location` builds one `location`. |
|16 | `judges/multidoc/two_docs_test.c` | 37–38, 110–156 | #206 acceptance judge hardcodes the two-doc world (incl. `select(7)` refused); must grow a third-doc section, not be weakened. |
|17 | `judges/devtools_judge.py:339`, `page_click_test.c`, `memory_panel`, `chrome_doc`, `shell_frame` tests | — | Stub/observe `hokka_doc_current()`/select(0,1); must track any widened ids. |

## (b) Minimal refactor sequence (approval-gated, in order)

Sizes are review-surface estimates; risks name the invariant each step must re-prove.

1. **Handle-tag widening design + judge first** (S, doc+test).
   Decide tag bits vs generation bits *once* (e.g. 4-bit doc_id in top of
   gen field, generation shrinks to 28 bits; or 64-bit layout revision).
   Extend `two_docs_test.c` with a third-document isolation check that
   fails today. Risk: persisted handle layout; stale-handle aliasing.
2. **Goose `doc_id` records** (M–L, the bulk).
   Since `root struct` cannot nest, the honest shapes are: (i) N named
   globals selected by match (cap fixed at compile time, e.g. 16 subdocs —
   ugly but Goose-legal), or (ii) upstream Goose support for root-struct
   arrays. (i) keeps `eng: Engine&` bodies untouched; only dispatch
   (~116 sites → one `doc_engine(id) -> Engine&` helper) + lifecycle
   (create/close/free-list, cap, trim) change. Risk: dispatch rewrite
   touching every export; ledger rule per record (`lifecycle.goose:205`).
   Ratchet-safe if done as its own PR with the old two ids bit-identical.
3. **Navigation lifecycle in host trampoline** (M).
   `<iframe src>`/`srcdoc`/form-target: create record, fetch via broker
   under parent origin + fresh epoch, parse into record, fire `load` on
   element then inner window; element removal destroys record. Risk: #19
   epoch binding (stale-epoch IPC must stay rejected); sandbox attrs.
4. **V8 multi-realm** (L, separate PR).
   Per-realm `DOC_URL`/epoch/timers; `contentWindow` returns realm window,
   `contentDocument` only same-origin (else `SecurityError`); cross-realm
   wrapper identity. Risk: largest review surface; couples to #19 tests.
5. **Encoding-form payoff** (S once 2–4 land).
   `contentWindow.location.search` serialises with the *child* document's
   encoding (reuse `hk_js_encode_query`); expected: 46 form files leave
   NOTRUN. The href half (anchor reflection) is independent and should
   land first on its own (it is red on this base — see (c)).

Explicitly not proposed (unchanged from DESIGN.md §5): faking
`contentWindow.location.search` without a real subdocument.

## Approval asks (one decision, recorded before any code)

- (A) record cap (suggest 16 live subdocuments/top document) and
- (B) handle-tag layout from step 1, and
- (C) shape (i) named-globals now vs (ii) wait for Goose root-arrays.

## Verification (this spike)

```
make test                                                  exit 0 (before; no code changed after)
python3 judges/wpt_runner.py --hokka-only \
  --manifest <65-file targeted slice> --suite encoding_targeted
  -> 0 pass / 216479 FAIL(substr) / 550053 NOTRUN   (wpt-targeted-before.json)
python3 docs/evidence/campaign-206/iframe_probe_judge.py -> exit 1 (expected FAIL)
sha256 judges/wpt071_manifest.json unchanged (9a4b20d8…)
```
