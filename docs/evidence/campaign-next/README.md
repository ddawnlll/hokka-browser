# Campaign-next: text-field selection API — evidence

Base: `ddfc270` (campaign/next-cluster integrated head) · Branch:
`campaign/next-cluster` · WPT pinned `7901dcf6` (v0.7.1 manifest,
`judges/wpt071_manifest.json`, unchanged).

## Cluster selection (quick repro, all three candidates measured)

Targeted before-runs on unchanged manifest subsets
(`raw/wpt-*-before.json`):

| Candidate | Baseline cluster | Targeted before (HEAD ddfc270) | Verdict |
|---|---|---|---|
| `element.getClientRects` | 309 subtests (115 css + 194 html at 36f67fa) | 10 files, 4/111 pass. Method already exists (#252) returning a plain Array; failures are `rect[0] undefined` for inline `<span>` boxes (no retained box) + geometry, not wrapper shape. DOMRect/DOMRectList alone gains ~0 in-manifest. | Not honestly cheap — needs Goose inline box retention. Deferred with repro. |
| `input.setSelectionRange` (+ `el.setSelectionRange`, `select()`, `setRangeText`) | 435 + 46 subtests (html suite, 36f67fa) | 18 files, 77/601 (12.8%) | **Picked.** Pure JS spec state in `dom_api.js`. |
| `harness-runner_error` css `'ready'` | 1534 files, 190 of them `document.fonts.ready` aborts | 190 files, 0 subtests (all RUNNER_ERROR) | Fixing `document.fonts` un-aborts files but their geometry assertions then run and mostly fail; large FontFaceSet surface. Deferred. |

## Fix

`host/v8-host/src/dom_api.js` only (+ Rust judge in `lib.rs`):

- `selectionStart`/`selectionEnd`/`selectionDirection`,
  `setSelectionRange(start, end, direction?)`, `select()` and
  `setRangeText(replacement, start?, end?, mode?)` on
  `HTMLInputElement` and `HTMLTextAreaElement` per WHATWG HTML
  text-field selection: applicability by input type
  (text/search/tel/url/password only; others return `null` and throw
  `InvalidStateError`; `select()` acts for all types except `hidden`
  and is a no-op otherwise), WebIDL `unsigned long` conversion,
  clamping to value length, end-before-start collapse, direction
  handling (`backward` exact-match only; initial/reset direction
  `forward`, Chromium-verified), value-setter reset rules (same
  sanitized value preserves selection+direction; different value
  collapses to end), form-reset collapse, textarea child-mutation
  resets, and a queued trusted bubbling non-cancelable `select`
  event (task/microtask, coalesced) fired only on change.
- Value sanitization the selection offsets depend on: input
  newline stripping (text-like types), URL whitespace trimming,
  textarea CRLF/CR normalization, and `input.type` reflection
  (invalid values read back as `text`, matching Chromium) with
  type-change re-sanitization/selection adjustment.
- `setRangeText` modes `preserve` (spec endpoint adjustment),
  `select`, `start`, `end`; `IndexSizeError` when end < start,
  `TypeError` for bad arity/enum.

## Results (unchanged `wpt071_manifest.json` denominator)

Targeted selection cluster (18 files, before/after):

- Before: 77/601 (12.8%) — `raw/wpt-sel-before.json`
- After: 626/650 (96.3%) — `raw/wpt-sel-after.json`
  (denominator +49 because `textfieldselection-setSelectionRange.html`
  previously aborted as RUNNER_ERROR with 0 subtests and now reports
  49/49.)

Full `html_testharness` suite (782 files), same manifest:

- Before (`ddfc270` binary): 6402/15077 (42.5%)
- After: 7230/15126 (47.8%) — **+828 passing subtests, 0 losing files**
  (`raw/wpt-html-diff.txt` lists all 26 gaining files; largest:
  `select-event.html` +240, `type-change-state.html` +217,
  `textfieldselection-setRangeText.html` +72,
  `textfieldselection-setSelectionRange.html` +49.)

Remaining targeted failures (24) are outside this cluster:
testdriver click plumbing (`elementsFromPoint unsupported` ×11,
`action_sequence() not implemented` ×1), bare-URL variant parsing in
`selection-not-application.html` (8; Chromium agrees the bare
`type=""` case is applicable — runner serves without `?default`),
`scrollLeft`/`scrollTop` still `undefined` (3, pre-existing CSSOM
scroll gap), and `textarea-selection-while-parsing.xhtml` (1;
needs XML parsing — Hokka's HTML parser treats the inner `<script>`
as textarea text).

Judge: `test_textfield_selection_wpt` in `host/v8-host/src/lib.rs`;
`make test` green (all judges + 7/7 cargo lib tests).
