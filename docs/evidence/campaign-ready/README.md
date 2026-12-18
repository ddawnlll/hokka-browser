# Campaign Worker 5: document.readyState + FontFaceSet.ready — evidence

Base `3f39755` · Branch `campaign/document-ready` · WPT pinned
`7901dcf6` (`judges/wpt071_manifest.json`, unchanged denominator).

## Root cause (Worker 4 triage, re-verified here)

~190 css files abort with 0 subtests reading `'ready'` on `undefined`:
`document.fonts` did not exist, so `document.fonts.ready.then(...)` threw
before any `test()` registered. `document.readyState` itself already
existed (`loading` → `interactive` → `complete` in `__hokka_fire_load`),
but fired no `readystatechange` events and offered no `onreadystatechange`
handler slot.

Repro (before fix, `3f39755`):

- `build/manifest-ready-1.json` (1 file:
  `css/CSS2/floats/float-in-block-in-inline-position-001.html`) →
  `RUNNER_ERROR`, `Cannot read properties of undefined (reading 'ready')`,
  0/0 subtests (`raw/wpt-ready1-before.json`).
- All 190 files: 0/0 (`raw/wpt-ready-before.json`): 188× `reading 'ready'`
  aborts + 2× pre-existing `ReferenceError: CSS is not defined`
  (`css/css-conditional/container-queries/{counters-flex-circular,font-relative-units}.html`,
  via `cq-testcommon.js` `CSS.supports(...)` in `setup()` — separate gap,
  untouched here).

Surface census of the 190 files: every file uses only
`document.fonts.ready` (188× `.then`, 1× `await`, 1× bare reference);
none uses `add`/`load`/`delete`/`check`/`status`, iteration, or
`new FontFace`, and none reads `readyState`.

## Fix (`host/v8-host/src/dom_api.js` only, + Rust judge)

- `FontFaceSet` class + `document.fonts` singleton (CSS Fonts 4 §4.5):
  `status` (`loading` until `complete`, then `loaded`), `ready` promise
  (resolves with the set itself at load completion; reading it after
  `complete` returns an already-resolved promise, stable identity),
  `size`/`has`/`forEach`/`entries`/`keys`/`values`/`[Symbol.iterator]`
  over an honestly empty set, `onloading`/`onloadingdone`/`onloadingerror`
  slots (null by default). `new FontFaceSet()` throws `TypeError`
  (illegal constructor, as in Chromium).
- Minimal honest mutation surface, no fake loading: `add()`/`delete()`
  validate the argument (`TypeError` on null/undefined) but fabricate no
  face (set stays empty; `delete` returns `false`); `clear()` is a no-op
  returning `this`; `check()` returns `false` (no web font can be
  confirmed available without JS `FontFace` loading);
  `load()` resolves `[]`. There is no `FontFace` global yet — files that
  need real `FontFace` loading, `fonts.load()` results, or
  `document.fonts` iteration contents remain out of scope (see below).
- `readystatechange` lifecycle: dispatched on `document` (trusted,
  non-bubbling) at both `interactive` and `complete` transitions,
  before `DOMContentLoaded`/`load` respectively; `fonts.ready` resolves
  after the `complete` `readystatechange` and before `load`, matching
  Chromium ordering. `__hokka_fire_load` is now idempotent (second call
  is a no-op). `document.onreadystatechange` accessor added (dispatch
  already invokes `on<type>` handlers via `EventTarget`).
- Judge: `test_document_ready_state_and_fonts_ready` in
  `host/v8-host/src/lib.rs` (loading→interactive→complete order,
  singleton/`instanceof`, `ready` resolves loaded with the set itself,
  `await` path, empty-set honesty, constructor/`check()`/`add(null)`
  `TypeError`s). `cargo test --release -- --test-threads=1`: 8/8 pass
  (parallel `cargo test` hits a pre-existing Goose already-started
  process limit; single-threaded is the green mode). `make test`: exit 0.

Probe: `raw/probe-ready.html` + `raw/probe-ready-before.txt` /
`raw/probe-ready-after.txt` (scene text):
before — `readyState_init:loading`, `fonts_type:undefined`,
`FontFaceSet:undefined`; after — `fonts_type:object status:loading`,
`FontFaceSet:function inst:true`, `size:0`, full lifecycle
`RSC:interactive → DCL:interactive → RSC:complete → LOAD:complete →
READY_CB:complete:loaded`, and `item1 is not defined` for nested named
access (see remainder).

## Results (unchanged `wpt071_manifest.json` denominator)

Targeted ready cluster (190 files, `build/manifest-ready.json` subset):

- Before: 0/0 subtests, 190× `RUNNER_ERROR` (`raw/wpt-ready-before.json`).
- After: 3188 subtests registered, **1377 pass** (169 files `OK`, 1 file
  `ERROR` with subtests, 20 files still 0 subtests)
  (`raw/wpt-ready-after.json`, per-file delta `raw/wpt-ready-diff.txt`).
  Suite-total row reports 1371/3182 (suite-level counting differs from
  per-file sums by 6; per-file sums are the file-attributable numbers).
  125 files gain passing subtests (largest: 12× css-text i18n line-break
  files +51 each, `generic-family-keywords-002.html` +22); 45 files
  register subtests but pass 0 (geometry/layout assertions now run —
  expected, cf. Worker 4 note); **0 files lose passes**.

1-file repro after: `float-in-block-in-inline-position-001.html`
registers 6 subtests (0 pass — geometry asserts) vs 0 before
(`raw/wpt-ready1-after.json`).

Full `css_testharness` suite (4615 files, same manifest):

- Baseline (`docs/evidence/wpt-071/raw/wpt071-baseline.json`):
  1873/49024 suite-total (1874/49257 per-file sums), 222 files aborting
  on `'ready'`.
- After: 3451/55445 suite-total (3458/55684 per-file sums) —
  **+1578 suite-total passes (+1584 per-file), 0 files still aborting
  on `'ready'`** (`raw/wpt-css-after.json`, delta `raw/wpt-css-diff.txt`).
  260 files gain passes; 32 files show decreases vs the old baseline
  binary (net −76). Spot-check against a freshly built `3f39755`
  binary (fix stashed) reproduces the identical counts on the largest
  losers (`col-offsetwidth-span-starting-inside-spanning-cell.html`
  4/22, `position-sticky-nested-top.html` 0/5,
  `font-weight-computed.html` 4/59, `svg-intrinsic-size-012.html`
  0/120) — i.e. baseline drift from intervening campaign merges, not
  regressions from this change. Harness counts move
  `OK 2761→2985`, `RUNNER_ERROR 1665→1462`.

## Remainder (documented, not faked)

- 20 files still register 0 subtests:
  - 2× `CSS is not defined` (container-query `setup()` gate above).
  - 2× named-access throws inside the `fonts.ready` callback
    (`container is not defined`, `testInput is not defined`) — and the
    same mechanism explains the 16 silent harness `TIMEOUT`s below:
    Hokka's named-element globals do not cover ids nested under other
    elements (`window.grid` resolves, child `item1` does not; probe
    `raw/probe-ready.html` `NAMED_ITEM1_ERR`). Needs a Goose/DOM
    named-access fix, out of scope here.
  - 16× harness `TIMEOUT` with 0 tests (14 css-grid auto-margins,
    `empty-text-baseline-001.html`, `text-input-block-size.optional.html`):
    the `fonts.ready` callback throws on a nested named global before
    calling `checkLayout(..., true)`/`done()`, so testharness's 10s
    timer fires during the drain. Same named-access root cause.
  - 1× `ERROR` with subtests: duplicate test names
    (`css-writing-modes` auto-margin file) — pre-existing harness verdict.
- Remaining failures within the 170 completed files are geometry/layout
  (`target.style.removeProperty` ×83 missing-API samples,
  `document.documentElement.insertAdjacentHTML` ×15, etc.) and the
  pre-existing CSSOM/layout gaps Worker 4 recorded; fixing `document.fonts`
  un-aborts files but their assertions then run legitimately.
- Real `FontFace`/`FontFaceSet.load()` semantics (fetching/decoding font
  bytes, `loaded`/`unloaded`/`error` states, `loadingdone` events) remain
  unimplemented by design: `@font-face` bytes are registered natively in
  Goose (`core/css.goose`), so readable layout is unaffected; only the JS
  API surface above is honest-empty until a `FontFace` implementation lands.
