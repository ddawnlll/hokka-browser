# #252 CSSOM geometry + #253 range rendering — evidence

Base: `fa3b92a` · Branch: `campaign/cssom-geometry-252` · Fixture (from
`feat/living-document`, byte-identical): `fixtures/living-document.html`
(25,230 bytes, sha256 `5ab5791d…f34`).

## #252 — before/after probe

Probe: `raw/probe252.html` — createElement → append → immediate
`getBoundingClientRect()` read (no flush), `offsetWidth/Height`,
`clientWidth/Height`, `getClientRects()`. Hokka via
`inspect konsol … --js --width 900`; Chromium 156 headless `--dump-dom`.

| Case | Before (Hokka) | After (Hokka) | Chromium 156 |
|---|---|---|---|
| detached div | `0x0@0,0` | `0x0@0,0` | `0x0@0,0` |
| attached + text, immediate | `0x0@0,0`, ow=0 oh=0 | `900x0@0,49`, ow=900 oh=0 cw=900 ch=0 | `764x22@8,8`, ow=764 oh=22 |
| styled detached (120×40 class) | `0x0@0,0` | `0x0@0,0` | `0x0@0,0` |
| styled attached, immediate | `0x0@0,0` | `120x40@0,68` | `120x40@8,30` |
| empty attached block | `0x0@0,0`, ow=0 | `900x0@0,108`, ow=900 | `764x0@8,70`, ow=764 |
| pre-existing 200×30 div | `200x30@0,19` | `200x30@0,19` | — |
| range input (see #253) | `194x37@0,108` (text field) | `129x16@0,108` | `129x16@10,72` |
| `getClientRects()` attached | `undefined` (no such method) | length 1 (`900x0`) | length 1 (`764x22`) |
| `getClientRects()` detached | `undefined` | length 0 | length 0 |
| `isConnected` | false → true on append | unchanged | — |

Width/origin deltas vs Chromium are Hokka's existing model (no default
8px body margin; text line height 0 for a lone text run), not #252.
Flex probe (`raw/probe-flex.html`): `c1:50x20@0,0 c2:50x20@50,0`,
centered inline-block `60x10@420,39` (900px viewport), dynamically
created span `33x11@0,71` — all immediate reads correct.

Root causes fixed:

1. `core/hokka.goose` op 2 compared `it.dom_slot == d` (slot id vs dense
   index) and only relaid out when `eng.scene.len == 0`. Now: detached →
   `0,0,0,0` without layout; attached + dirty → `css_compute_styles` +
   `layout_document` flush; answer from layout-retained border boxes by
   slot, falling back to the painted-item union.
2. Layout retained no geometry for paintless boxes (empty/transparent
   elements emit no Scene IR). `Engine.box_rects` now records the final
   border box per element (`record_box_rect` at block/HR/out-of-flow
   exits, cleared per pass) and every post-layout shift pass
   (line alignment, text-align, flex/grid align, relative offsets) moves
   retained boxes with their items.
3. `dom_api.js _ensureLayoutFresh` only flushed when the JS dirty flag
   was set; mutations that bypass `_notifyMutation` (e.g. direct
   `__hk_set_attr` value writes) left it clear. Reads now always call the
   idempotent bridge (Goose coalesces when clean).

Judge: `test_cssom_geometry_fresh_layout_252` in
`host/v8-host/src/lib.rs` (cargo test, 6/6 with `--test-threads=1`;
parallel runs share one Goose runtime and are flaky by design).

## #253 — before/after painting + keyboard

Fixture: `fixtures/living-document.html` (controls: size min13/max26/step1
val17, leading 110–210/5/160, tracking −20–60/2/0, measure 420–720/10/620).

- Before (`raw/living-before.png`, `--render-ppm --width 900 --height 1200
  --js`): each range paints as a bordered text field showing its number.
- After (`raw/living-after.png`, crop `raw/living-after-crop.png`):
  slate track + black circular thumb; fractions 17px→0.31, 1.60→0.50,
  0.00px→0.25, 620px→0.67. Scene IR: 4× `range_track` (w=760) + 4×
  `range_thumb` (16×16) — exact values in `raw/living-after-scene.txt`.
- UA style: range inputs lose text-field chrome (no border/bg/padding,
  129×16 default, author `width:100%` still applies).
- Painters: Scene IR kinds 6 (track) / 7 (thumb) mapped in all three —
  `host/scene_painter.c` (native shells), `cli/hokka_cli.c` PPM,
  `host/damage.c` footprints/keys. `--scene` JSON names them
  `range_track`/`range_thumb`.
- Keyboard: `hokka_input_key` codes 37–40 step range values by `step`,
  clamped to [min,max], stored in the shared `value` attribute; printable
  keys are ignored for ranges. Shells map arrows onto the codes (Linux
  XK_*, Windows VK_*, macOS NS*ArrowFunctionKey); consumed before page
  scroll only when a range actually steps (text fields keep old keys).
- Judge: `judges/form_input_judge.c` range section (track/thumb kinds,
  25% thumb centre, ArrowRight 25→30, ArrowLeft →25, ArrowDown →20,
  printable ignored) — `make form-input-test` ALL PASS.
- `input`/`change` events on arrow steps: **not wired** (key path is
  Goose-only; shells would need a JS dispatch). Value + repaint work;
  event dispatch is the remaining gap, noted in the PR body.

## WPT (targeted, denominator unchanged)

`python3 judges/wpt_runner.py --hokka-only --manifest
judges/wpt071_manifest.json` — before (`hokka-wpt071` tree @ fa3b92a)
vs after (this tree). Selected 866,731 / executed 866,726 in both.

| Suite | Before PASS | After PASS | Δ |
|---|---|---|---|
| css testharness | 1,873 | 2,023 | +150 |
| dom testharness | 6,810 | 6,810 | 0 |
| html testharness | 6,112 | 6,398 | +286 |
| url + encoding | 9,626 | 9,626 | 0 |
| **Total** | **25,926** | **26,362** | **+436** |
| reftests | 66/227 | 66/227 | 0 |
| crashtests | 439/636 | 439/636 | 0 |

Range files specifically: `range.html` 4/25 → 4/25, `range-2.html` 1/5 →
1/5, drag/restore 0/2 → 0/2, writing-modes range size files `ERROR 0/5`
both (harness-level, unchanged), range reftest PASS both. The +436 comes
from geometry-dependent files (svg-inline-sizing 30→308/648,
margin-collapse-through 0→37/72, position/flex/grid/calc-size files).
Known loss: `col-offsetwidth-span-starting-inside-spanning-cell` 22→4/22
and `col-offsetwidth-spanning-cell` 6→4/6 — `<col>` has no element box in
Hokka, so the honest retained-box answer (0) replaces the old coincidental
scene-union pass; flagged in the PR body, not hidden.

Full reports: `raw/wpt-before.json`, `raw/wpt-after.json` (3.1 MB each;
per-file diff extract in `raw/wpt-diff.txt`).

## Gates

- `make test` rc=0 (citations 1245 OK, l10n OK, hardcoded-strings OK,
  encoding/entity/memory/pointer/form/image/page-click judges, h0 26/26,
  V0 judges V0-1…).
- `cargo test --release --lib -- --test-threads=1`: 6 passed.
- `make form-input-test`: ALL PASS.
