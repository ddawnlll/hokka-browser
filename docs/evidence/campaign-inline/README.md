# Inline geometry retention — evidence

Base: `324bbe3` (campaign/integrate-1 head) · Branch:
`campaign/inline-rects` · WPT pinned `7901dcf6` (v0.7.1 manifest,
`judges/wpt071_manifest.json`, unchanged — sha in gate).

## Problem

#252 retained border boxes only at block/HR/out-of-flow exits
(`record_box_rect` in `core/layout.goose`). A generic inline element
(`<span>`, `<b>`, …) never records one: traversal just recurses into
`layout_inline_text`, whose items carry the *text node's* slot, so
`getBoundingClientRect()`/`getClientRects()` on any inline element
returned `0x0` / `[]`. Targeted cluster (the 10 files Worker 4 triaged
from `campaign-next/raw/wpt-gcr-before.json`, re-run fresh at 324bbe3):
4/111, failures `Cannot read properties of undefined (reading 'left')`
×48.

## Fix (`core/layout.goose`, `core/types.goose`, `core/hokka.goose`, `host/v8-host/src/dom_api.js`)

- Generic inline traversal opens an `InlineFrame` (stack in
  `Engine.inline_frames`, parallel packed deferred list): pad/border/
  margin insets, start cursor, positioned flag, relative offset, clip.
- At every `flush_inline`, `flush_inline_frame_line` materializes one
  pending fragment per line box from the frame subtree's items
  (grouped by line extent, percentages resolved at finalize). Pending
  fragments store content extents; `layout_document` finalizes them
  after all shift passes (baseline, text-align, flex/grid align) by
  re-reading final item positions and re-applying style insets — so
  shifts carry fragments without per-pass twins. Empty inline boxes
  get a cursor-positioned fragment (Chrome: padding-sized).
- `position:relative` on an inline box shifts its subtree items (and
  already-flushed fragments) at frame close (CSS 2.1 §9.4.3).
- Absolutely positioned descendants of a positioned inline box are
  deferred to frame close and laid out against the inline padding box
  spanning first..last fragments (CSS 2.1 §9.3.1), instead of the
  stale cursor position. Fixed boxes and abs boxes outside positioned
  inlines keep the immediate path.
- `hokka_dom_data_op` op 2 now unions *all* fragments of a slot;
  new op 4 returns every fragment (`x,y,w,h;x,…`) for
  `getClientRects()`, replacing the single-rect alias in `dom_api.js`.
- `getComputedStyle` (op 3) now also emits `border-*-width` and
  `padding-*` longhands from the same style table (the targeted tests
  read `borderLeftWidth` etc.; missing values produced NaN edges).

No scene/paint changes: retained geometry only.

## Results (unchanged `wpt071_manifest.json` denominator)

Targeted gcr cluster (10 files, 111 subtests, before/after):

- Before (324bbe3): 4/111 (3.6%) — `raw/wpt-gcr-before.json`
- After: 16/111 (14.4%) — `raw/wpt-gcr-after.json`
  - `position-absolute-in-inline-dynamic.html` 0/9 → 6/9
  - `position-absolute-in-inline-vertical-lr.html` 0/16 → 3/16
  - `position-absolute-in-inline-vertical-writing-modes.html` 0/24 → 3/24
  - others unchanged (see below). `left undefined` failures: 48 → 0.

Remaining targeted failures are outside retention:

- `CSSPseudoElement-*` (30): `el.pseudo()` / `CSSPseudoElement`
  geometry APIs do not exist — separate surface, not box retention.
- `position-absolute-in-inline-002` (1) + vertical files (37):
  remaining mismatches are Hokka model deltas (no default body
  margin, line-height 20 vs Chrome 27 at `20px/1` Ahem, no
  `writing-mode: vertical-lr` layout — inline axis is horizontal in
  this engine) and split-inline containing-block cases needing a
  block child splitting the inline (002's `#container-span` wraps a
  `<div>`; Hokka breaks the inline flow there).
- `select-*-option-optgroup-client-rects` (20): need
  `appearance: base-select` listbox rendering (options laid out as
  boxes, `elementFromPoint` into the listbox) — not retention.
- `contain-intrinsic-size/auto-010` (2): multicol fragmentation +
  last-remembered sizes — not retention.
- `shadow-dom.html` 4/9 unchanged (pre-existing).

Known retention-scope limits (documented, not hidden): inline
padding/margin does not advance the shared cursor in this engine
(CSS 2.1 §10.3.2 non-replaced inline rules are otherwise unmodeled),
so a padded inline's retained box includes its padding while
following siblings start at the unpadded cursor; percentage
inline padding resolves against the viewport at finalize.

## Probe

`raw/probe-inline.html` before: every inline span `rects=0 bbox=0x0`.
After (`raw/probe-after.txt`): nested/multi-line/empty inline boxes
return per-line fragments (e.g. multi-line span 4 rects, bbox =
union); abs-in-inline lands on the span padding edge
(`raw/probe2-after.txt`: 33,0 / 33,120 in Hokka's model).

## Gates

- `make test` exit 0 (all judges).
- Evidence contract: `docs/evidence/campaign-inline/manifest.json`
  validates with `--no-review` (review pending independent reviewer).
  Note: `make evidence-validate` fails on the pre-existing
  `docs/evidence/examples/*` gate-input drift at base 324bbe3
  (verified by stashing this change) — not introduced here.
