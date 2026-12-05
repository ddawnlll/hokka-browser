# Hokka Capability Matrix

Honest tracking against `docs/monograph.md` §12 acceptance criteria. Updated as capabilities are verified.

Legend: **Implemented & Tested** | **Partial** | **Unsupported** | **Blocked**

| Milestone | Subsystem / Capability | Status | Verified Evidence / Gap |
|---|---|---|---|
| **H0** | Monograph `[M:...]` citation checker | Implemented & Tested | `scripts/check-citations.py` (173 citations, CI) |
| **H0** | html5lib tokenizer & tree-construction fixtures | Unsupported | Building next in `judges/h0/` |
| **H0** | CSS parsing & selector test suite | Partial | Basic specificity/cascade in `judges/run_judges.py`; expanding to full suite |
| **H0** | Chrome computed-style / geometry / AX / pixel oracle | Unsupported | Building next against headless Chromium |
| **H0** | Wikipedia snapshot + multi-document fixture set | Unsupported | Building next in `fixtures/` |
| **H0** | Machine-readable JSON judge reports with stable IDs | Unsupported | Building next in `judges/h0_runner.py` |
| **V0** | Y8 one-way trampoline, JS eval, throw, nested dispatch, `TerminateExecution`, `trim_memory()` | Implemented & Tested | `host/v8-host/` with real `v8 =136.0.0` on Linux + macOS arm64 |
| **V0** | Wrapper identity/GC, Promise/microtasks, ES modules, WASM smoke, multi-isolate | Unsupported | Expanding in V0/M3 |
| **M1c** | Indexed DOM + 64-bit generational handles + `unlink`/`destroy` + compaction | Implemented & Tested | `core/dom.goose` |
| **M1c** | HTML tokenizer & tree builder | Partial | Narrow tag/entity subset; expanding formatting/table/script-capture/nesting |
| **M1c** | CSS parser, cascade, inheritance, shared styles | Partial | Missing shorthand edge cases, `box-sizing`, `overflow`, `opacity`, `flex`, external CSS |
| **M1c** | Real font metrics & glyph shaping (HarfBuzz + FreeType / CoreText) | Unsupported | Currently approximate char-width estimate in `core/layout.goose` — replacing next |
| **M1c** | Inline formatting (multi-line inline boxes, mixed spans on same line) | Partial | Currently emits separate line per inline child — fixing next |
| **M1c** | Overflow, clipping, borders, backgrounds, viewport resize | Partial | Backgrounds/borders/resize work; `overflow: hidden` clipping missing |
| **M1c** | Image decoding & rendering (PNG/JPEG) | Unsupported | Implementing next (`SCENE_IMAGE`) |
| **M1c** | Direct Layout → Scene IR (no display list) | Implemented & Tested | `core/layout.goose` → `eng.scene` |
| **M1c** | On-demand Semantic IR (`--semantic` JSON) | Implemented & Tested | `core/semantic.goose`; Chrome AX comparison pending H0 |
| **M1c** | `webgpu.h` (`wgpu-native`) draw-on-demand macOS app | Partial | Compiles, signs, `--smoke-check` passes on `macos-15`; interactive GUI unverified on physical Mac |
| **M2** | URL parser & relative link resolution | Unsupported | Implementing in M2 (`core/url.goose`) |
| **M2** | HTTP/HTTPS broker (`libcurl` / TLS), redirects, cancellation, MIME | Unsupported | Implementing in M2 with local test server + security gate |
| **M2** | External `<link rel="stylesheet">` & `<img src>` resource loading | Unsupported | Implementing in M2 |
| **M2** | Navigation history (back/forward/reload/stop), link hit-testing, tabs | Unsupported | Implementing in M2 |
| **M3** | Integrated V8 runtime inside main browser (not separate binary) | Unsupported | Implementing in M3 |
| **M3** | DOM/Element bindings, wrapper identity, EventTarget, timers, microtasks, Fetch, CSSOM | Unsupported | Implementing in M3 |
| **M3** | Flexbox, Grid, forms & input controls | Unsupported | Implementing in M3 |
| **M4** | Tab lifecycle (`Active`/`KeepAlive`/`Frozen`/`OnDisk`/`Discarded`), memory pressure, Hokka ledger | Unsupported | Implementing in M4 |
| **M5–M7** | Media/MSE, WebRTC, Canvas/WebGL/Page WebGPU, site/GPU isolation, notarization | Unsupported | Future milestones |
