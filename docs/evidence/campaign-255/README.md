# Campaign #255/#256 — native input routing (before/after)

Base: `fa3b92a` (PR #248 stack). Binary: `build/hokka-linux` (`make linux-app`).
Display: Xvfb `:99` 1280×800, no WM (window moved to 0,0 for the AFTER drives).
Input: `xdotool` XTest (real X11 events, no engine hooks). Screenshots: ffmpeg x11grab.
Fixture: `fixtures/living-document.html` (copied verbatim from `hokka-w072-int`, sha256 `5ab5791d…`).

## Before

| Capture | What |
|---|---|
| `raw/before/before-01-initial.png` | Page top, bottom pill visible at bottom edge |
| `raw/before/before-02-pill-or-click.png` | Click at (640,745) — no flyout in this frame; chrome-first routing in code stands (NATIVE.md finding 1) |
| `raw/before/before-03-tab-space.png` | After Tab×4+Space at controls: values 17/160/0/620, **no focus ring** |
| `raw/before/before-05-arrows.png` | After typing `22` + Right×3: fields unchanged |

## After

| Capture | What |
|---|---|
| `raw/after/after-03-tab1-focus.png` | Tab×1: Type size gains blue 2px outline |
| `raw/after/after-04-range-arrows.png` | Right×5: Type size 17→**22** (label 22px) via `input` event |
| `raw/after/after-05-measure640.png` | Measure 620→**640**; focus ring follows Tab order |
| `raw/after/after-06-serif-focus.png` | Tab to Serif: blue outline on Serif button |
| `raw/after/after2-02-mouse-serif.png` | Mouse click Serif (428,672): serif manuscript (focus was mouse) |
| `raw/after/after3-02-mouse-sans.png` | Mouse click Sans (502,672): sans manuscript, ring on Sans |
| `raw/after/after3-03-pill-open.png` | Click pill center (779,758): Suggestions flyout **opens** (own geometry) |
| `raw/after/after3-04-below-pill.png` | Click below pill: page dispatch, pill stays closed |
| `raw/after/after4-02-typed-Q.png` | Identifier field: type Z, Backspace, type Q → value ends `?Q` |
| `raw/after/after4-04-typed-bang.png` | Your-sentence field: type `!` appends at caret end |

Chromium same-sequence numbers reused from `docs/evidence/living-document`
(Measure 620→670 via keyboard); Chromium was not re-driven (cheap reuse per brief).
The declaration readout still shows pre-existing `getPropertyPriority` TypeErrors
on this base — unrelated to #255/#256, unchanged by this patch.

## Tests

- `make pointer-selection-test form-input-test page-click-test` — RC 0 (ALL PASS / CLICKED OK / Hokka!).
- `make test` (full) — RC 0, 113 PASS lines, no FAIL.

## Metrics

See `raw/metrics.txt` (RSS 49–62 MB band both sides; no repaint storm in 12–15 s drives).
