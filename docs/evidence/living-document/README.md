# Living Document — verification record

Identical document: `fixtures/living-document.html` (24,922 bytes,
self-contained, no network). Engines: Hokka v0.7.0 (`c5de69a`),
v0.7.1 (`fa3b92a`), v0.7.2 (`0ee95db`), Chromium 156 headless.

## Screenshots

| Engine | Capture | Result |
|---|---|---|
| Chromium 156 | `raw/living-document-chromium.png` | Clean editorial render, all sections, readout initialized |
| Hokka v0.7.0 | `raw/living-document-hokka-v070.png` | Renders; JS APIs throw (trace records) |
| Hokka v0.7.1 | `raw/living-document-hokka-v071.png` | Renders; JS APIs throw (trace records) |
| Hokka v0.7.2 | `raw/living-document-hokka-v072.png` | Renders cleanly; all probed APIs work |

Hokka captures via `--render-ppm --js` (900×1200, first viewport).
Chromium via `--headless --screenshot`.

## Interaction trace (identical drive page, `--dom --js`)

v0.7.2: `getPropertyValue=red` read-back, `setProperty` visible,
`getPropertyPriority=important`, `cssText` round-trip,
`removeProperty` clears, `createAttribute`+`setAttributeNode` grow DOM,
`DOMParser` HTML→HTML/1 and malformed XML→`parsererror`,
`CSS.supports(display,grid)=true`, bogus=false, `CSS.escape("-")=\-`,
`anchor.search=?q=%C4%B0stanbul` (İstanbul encoded, read back).

v0.7.0/v0.7.1: every v0.7.2 API above throws
(`getPropertyValue is not a function`, `createAttribute is not a function`,
`DOMParser is not defined`, `CSS is not defined`, `anchor.search=undefined`)
— recorded in `raw/interaction-trace.txt`, page still renders statically
with honest trace lines. No polyfills in the page.

Chromium: initial render + `[init]` trace executed (dump-dom/readout
verified); full API surface is platform-standard there.

## Frame time / memory (900px, `--bench` + `--image-mem --js`)

| Engine | Peak KiB | Parse+style+layout µs | Steady RSS KiB | Scene items |
|---|---|---|---|---|
| v0.7.0 | 17,980 | 34,245 | 18,220 | 294 |
| v0.7.1 | 18,876 | 35,264 | 19,328 | 289 |
| v0.7.2 | 18,864 | 31,174 | 19,264 | 289 |

No v0.7.2 regression vs v0.7.1 (peak −12 KiB, parse −4.1 ms).
Idle rendering: headless PPM is a single retained render; idle-frame
cost is not instrumented in this mode (noted, not claimed).

## Defects discovered (filed as issues)

1. `getBoundingClientRect()` returns `0x0` for detached/just-created
   nodes in all Hokka versions (probe + drive trace).
2. `input[type=range]` paints as a text field in the headless PPM
   painter (no track/thumb) — controls remain keyboard-operable.
3. Known scope, honestly absent: `iframe.contentWindow` (#243, blocked
   on #206) and `Element.attachShadow` (#247, deferred). The page
   demonstrates neither as complete.

Engine was not modified to make the demo pass.
