# Hokka Capability Matrix

Honest tracking against `docs/monograph.md` §12 acceptance criteria (`v0.2.0`).

Legend: **Implemented & Tested** | **Partial** | **Unsupported** | **Blocked**

| Milestone | Subsystem / Capability | Status | Verified Evidence / Gap |
|---|---|---|---|
| **H0** | Monograph `[M:...]` citation checker | Implemented & Tested | `scripts/check-citations.py` (303 citations, CI) |
| **H0** | html5lib tokenizer & tree-construction fixtures | Implemented & Tested | `fixtures/html5lib_cases.json` (12 cases, `HTML5-001..012`) |
| **H0** | CSS parsing, cascade & selector test suite | Implemented & Tested | `fixtures/css_cases.json` (9 cases, `CSS-001..009`) |
| **H0** | Chrome computed-style / geometry / semantic oracle | Implemented & Tested | `judges/h0_runner.py` vs Chromium 156 (`CHROME-SEM-WIKI`, `CHROME-GEOM-BOX` 0px delta) |
| **H0** | Wikipedia snapshot + box-model fixture set | Implemented & Tested | `fixtures/wikipedia_wu_wei.html`, `fixtures/layout_box_model.html` |
| **H0** | Machine-readable JSON judge reports with stable IDs | Implemented & Tested | `build/h0-report.json` |
| **H0** | Upstream WPT runner & multi-browser RAM benchmark | Implemented & Tested | `judges/wpt_runner.py` (WPT `7901dcf`, 450 subtests: Hokka 16.4% / 21.6% of Chrome / 21.3% of Firefox) & `judges/bench_browsers.py` (5 websites vs Chrome 156 & Firefox 153) |
| **V0** | Y8 trampoline, JS eval, throw, nested dispatch, `TerminateExecution`, `trim_memory()` | Implemented & Tested | `host/v8-host/` (`v8 =136.0.0`) on Linux + macOS arm64 |
| **V0** | WebAssembly (`WebAssembly.Module`/`Instance`), wrapper identity, microtasks | Implemented & Tested | Verified in `judges/m3_live_dom_judge.py` |
| **V0** | Cross-heap GC cycle tracing, ES modules, multi-isolate arbitrary close | Unsupported | Open for M3 hardening |
| **M1c** | Indexed DOM + 64-bit generational handles + `unlink`/`destroy` + compaction | Implemented & Tested | `core/dom.goose` |
| **M1c** | Real font metrics & glyph shaping (HarfBuzz + FreeType / CoreText) | Implemented & Tested | Leaf `extern fn` in `core/shaper.c` |
| **M1c** | CSS `box-sizing` (`content-box`/`border-box`), `overflow: hidden` clipping | Implemented & Tested | Verified 0px delta against Chromium 156 |
| **M1c** | True horizontal inline formatting & word wrapping | Implemented & Tested | `core/layout.goose` `InlineCursor` |
| **M1c** | Direct Layout → Scene IR + on-demand Semantic IR | Implemented & Tested | `core/layout.goose`, `core/semantic.goose` |
| **M1c** | Image decoding & rendering (`<img>` PNG/JPEG) | Unsupported | `SCENE_IMAGE` reserved; decoder not wired yet |
| **M2** | RFC 3986 URL parser & relative resolution | Implemented & Tested | `core/url.goose` (7 cases in `judges/m2_net_judge.py`) |
| **M2** | HTTP/HTTPS broker (`libcurl` + TLS), redirects, cancellation, security policy | Implemented & Tested | `host/net_broker.c`, `judges/m2_net_judge.py` |
| **M2** | External `<link rel="stylesheet">` loading | Implemented & Tested | CLI + `Hokka.app`, verified in `M2-HTTP-1` |
| **M2** | Link hit-testing, Back/Forward history, native tabs | Implemented & Tested | `hokka_hit_test_href`, `M2-HTTP-3`, `macos/main.m` |
| **M3** | Integrated real V8 staticlib inside main CLI & `Hokka.app` | Implemented & Tested | `libhokka_v8.a` linked into `build/hokka` and `Hokka.app` |
| **M3** | DOM wrapper identity, `getElementById`/`querySelector`/`createElement`, text/attr mutation, detached lifetime | Implemented & Tested | `judges/m3_live_dom_judge.py` (`M3-1`) |
| **M3** | `EventTarget` via Goose Y8, `Promise`/`queueMicrotask`/`setTimeout`, CSSOM, watchdog `TerminateExecution` | Implemented & Tested | `judges/m3_live_dom_judge.py` (`M3-2`, `M3-3`) |
| **M3** | CSS Flexbox row layout (`display: flex; gap`) | Implemented & Tested | `core/layout.goose`, `M3-4` |
| **M3** | Fetch JS API, ES modules, CSS Grid, HTML forms | Unsupported | Open for M3 completion |
| **M4** | Tab lifecycle (`Active`/`KeepAlive`/`Frozen`/`OnDisk`/`Discarded`) + `HOKKA_LEDGER` | Implemented & Tested | `core/lifecycle.goose`, `judges/m4_lifecycle_judge.py` |
| **M4** | On-disk DOM sleep/restore snapshots & live memory-pressure daemon | Unsupported | Open for M4 completion |
| **M5–M7** | Media/MSE, WebRTC, Canvas/WebGL/Page WebGPU, site/GPU isolation, notarization | Unsupported | Future milestones |
