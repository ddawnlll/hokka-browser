# Living Document — native window verification

Native binary: `build/hokka-linux` (`make linux-app`, X11+Cairo,
smoke PASS). Display: Xvfb `:99` 1280×800 (no WM; windows unmanaged).
Input: XTest via `xdotool` (real X11 events, no engine hooks).
Screenshots: ffmpeg x11grab. Engine unmodified in this PR.

## Captures

| File | What |
|---|---|
| `raw/native-01-initial.png` | Hokka native window, page top (chrome Memory 37 MB) |
| `raw/native-02-mouse-click.png` | After XTest click (see finding 1) |
| `raw/native-03-scrolled.png` | Scroll attempt (see finding 2) |
| `raw/native-04-keyboard-focus.png` | After Tab×3+Space: controls visible, no focus effect |
| `raw/native-05-typed-size.png` | After typing `22`: field unchanged (finding 3) |
| `raw/native-06-button-click.png` | After click attempt at button row |
| `raw/chromium-native-01-initial.png` | Chromium same page (clean editorial render) |
| `raw/chromium-native-02-keyboard.png` | Chromium Tab navigation |
| `raw/chromium-native-03-mouse.png` | Chromium: Measure 620→670 via keyboard (works) |
| `raw/native-metrics.txt` | RSS/CPU/idle samples |

## Findings (filed, not worked around)

1. **Trusted click stolen by chrome (#255).** XTest click at a page
   button opened the bottom Ctrl+L pill; the page button never fired.
   `linux/hokka_linux.c` checks the chrome command hit before page
   dispatch on ButtonPress, and the ButtonRelease trusted-click path
   is unreachable for that element. Chromium delivered the click.
2. **Scroll:** wheel events at (800,400) did not scroll the page in
   these captures (page stayed at top until keyboard Tab moved view);
   no visible scrollbar. Treat as unverified-negative pending #255.
3. **No focus ring / keyboard editing (#255).** Tab+Space+typing
   produced no focus indicator and did not edit the range field
   (17/160/0/620 unchanged, declaration readout empty), while
   identical XTest input in Chromium moved Measure 620→670.
4. **Range painter (#253 confirmed natively):** sliders paint as
   text fields in both headless PPM and native Cairo painter.
5. **`&mdash;` literal (#256):** page readout built via innerHTML
   rendered the entity literally in Hokka (Chromium renders —).
   Demo page fixed to build the readout with createTextNode.
6. **#252 re-verified:** `getBoundingClientRect` 0×0 on detached/
   just-created nodes in all Hokka versions (headless + native
   layout reads); no dedicated `css/cssom-view` WPT tree exists at
   pin 7901dcf (verified: directory absent) — coverage is via
   dom moveBefore/geometry-adjacent files in the manifest.

## Metrics

Hokka native: RSS 52,492→53,300 KiB over session (chrome pill
51–52 MB), idle %CPU ~0.2–0.5, single retained render (no repaint
storm in 30 s idle). Chromium main RSS ~226 MB (+275 MB later
sample) plus GPU/utility children. Native frame time is not
instrumented in-page by design (no rAF loop); headless bench
(v0.7.2: peak 18,864 KiB, parse 31,174 µs) stands as the frame-cost
proxy and shows no regression vs v0.7.1.
