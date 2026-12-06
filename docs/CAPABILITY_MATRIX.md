# Hokka Capability Matrix

Honest tracking against `docs/monograph.md` §12 acceptance criteria (`v0.5.0 — Correctness Without Complexity`).

Legend: **Implemented & Tested** | **Partial** | **Unsupported** | **Blocked**

| Milestone | Subsystem / Capability | Status | Verified Evidence / Gap |
|---|---|---|---|
| **H0** | Monograph `[M:...]` citation checker | Implemented & Tested | `scripts/check-citations.py` (409 citations, CI) |
| **H0** | html5lib tokenizer & tree-construction fixtures | Implemented & Tested | `fixtures/html5lib_cases.json` (12 cases, `HTML5-001..012`) |
| **H0** | CSS parsing, cascade & selector test suite | Implemented & Tested | `fixtures/css_cases.json` (9 cases, `CSS-001..009`) |
| **H0** | Chrome computed-style / geometry / semantic oracle | Implemented & Tested | `judges/h0_runner.py` vs Chromium 156 (`CHROME-SEM-WIKI`, `CHROME-GEOM-BOX` 0px delta) |
| **H0** | Genuine upstream WPT harness (`testharness.js` + static PPM reftests) | Implemented & Tested | `judges/wpt_runner.py` + `judges/wpt_manifest.json` (WPT `7901dcf`, 3,089 API subtests: **98.6%** pass; 25 static CSS/HTML rendering reftests via real PPM pixel compare: **7/25 (28.0%)** honest baseline) |
| **H0** | Honest multi-browser & GUI-vs-CLI memory benchmark (RSS, PSS, Physical Footprint) | Implemented & Tested | `judges/bench_browsers.py` separates CLI (`build/hokka`, 3.4 MiB peak) from native GUI (`build/Hokka.app`, 130.4 MiB steady RSS / 89.2 MiB `vmmap` physical footprint); sidebar & Memory panel show real Mach `TASK_VM_INFO` separately from engine ledger |
| **V0** | Y8 trampoline, JS eval, throw, nested dispatch, `TerminateExecution`, `trim_memory()` | Implemented & Tested | `host/v8-host/` (`v8 =136.0.0`) on Linux + macOS arm64 |
| **V0** | WebAssembly JS API (`Module`, `Instance`, `compile` `promise_test`, `validate`) | Implemented & Tested | WPT `wasm/jsapi/` **69/75 (92.0%)** + `judges/m3_live_dom_judge.py` |
| **V0** | Cross-heap GC cycle tracing, ES modules, multi-isolate arbitrary close | Unsupported | Open for M3 hardening |
| **M1c** | Indexed DOM + 64-bit generational handles + `unlink`/`destroy` + compaction | Implemented & Tested | `core/dom.goose` (Document, Element, Text, Comment, Doctype, Fragment, PI) |
| **M1c** | Real font metrics, CSS `font-family` list & `@font-face` (TTF/OTF/WOFF/WOFF2) | Implemented & Tested | Full `font-family` list carried into Scene IR; `@font-face` fetched via `net_broker.c` and registered with `CTFontManagerRegisterGraphicsFont`; shared `CTFontRef` in `core/shaper.c` & `macos/wgpu_renderer.m` with CoreText per-glyph fallback (Linux uses HarfBuzz + FreeType) |
| **M1c** | CSS `box-sizing` (`content-box`/`border-box`), `overflow: hidden` clipping | Implemented & Tested | Verified 0px delta against Chromium 156 |
| **M1c** | True horizontal inline formatting & word wrapping | Implemented & Tested | `core/layout.goose` `InlineCursor` |
| **M1c** | Direct Layout → Scene IR + on-demand Semantic IR | Implemented & Tested | `core/layout.goose`, `core/semantic.goose` |
| **M1c** | Web canvas background propagation (`<html>`/`<body>` + `color-scheme`) & WHATWG UA defaults | Implemented & Tested | `core/{css,layout,hokka}.goose`, `J7`, `J8` (white default canvas independent of macOS dark mode; 8px body margin; `#0000EE` underlined links; `Times` serif default; `<dl>/<dt>/<dd>`) |
| **M1c** | Normal-flow layout (margin collapsing, baselines, `inline-block`, whitespace, `contain: paint`) | Implemented & Tested | `core/layout.goose`, `J10` |
| **M1c** | Image decoding & rendering (`<img>` PNG/JPEG/GIF/WebP via ImageIO / libpng+libjpeg) | Implemented & Tested | `core/image.c` (64 MiB budget, 8192px cap, `hokka_image_clear_all` on nav), `SCENE_IMAGE` in CLI PPM + `wgpu_renderer.m`, `alt` fallback, `J11` |
| **M2** | WHATWG URL Standard (`URL`, `URLSearchParams`, `hokka_whatwg_url_resolve`) | Implemented & Tested | `ada-url` leaf library (`host/v8-host/src/url_api.rs`): WPT `urltestdata.json` **912/915 (99.7%)** (all valid + failure vectors; Chrome 89.3%, Firefox 91.9%) |
| **M2** | HTTP/HTTPS broker (`libcurl` + TLS), redirects, cancellation, security policy | Implemented & Tested | `host/net_broker.c`, `judges/m2_net_judge.py` |
| **M2** | External `<link rel="stylesheet">` and `<script src>` loading | Implemented & Tested | Document-order fetch via `net_broker.c`, verified by upstream WPT `testharness.js` |
| **M2** | Link hit-testing, Back/Forward history, native macOS shell | Implemented & Tested | `hokka_hit_test_href`, `M2-HTTP-3`, `macos/main.m` (`NSGlassEffectView` on macOS 26 / `NSVisualEffectView` on 13–15, floating `⌘L` palette, Memory panel, native `NSMenu` + `NSSharingServicePicker`, `NSHapticFeedbackManager`, VoiceOver labels, App Translocation fix) |
| **M3** | Integrated real V8 staticlib inside main CLI & `Hokka.app` | Implemented & Tested | `libhokka_v8.a` linked into `build/hokka` and `Hokka.app` |
| **M3** | Web IDL DOM object model (`EventTarget`, `Node`, `Document`, `Element`, `HTMLElement`, `CharacterData`, `Text`, `Comment`, `CDATASection`, `DocumentFragment`, `DocumentType`, `NodeList`, `HTMLCollection`, `DOMException`, `DOMImplementation`) | Implemented & Tested | Backed by Goose generational handles (zero shadow DOM); WPT `dom/nodes/` **1,869/1,897 (98.5%)** |
| **M3** | Complete DOM Event system (`Event`, `CustomEvent`, `UIEvent`, `MouseEvent`, capture/target/bubble, `stopPropagation`, `stopImmediatePropagation`, `preventDefault`, `once`/`passive`/`AbortSignal`) | Implemented & Tested | WPT `dom/events/` **78/79 (98.7%)** |
| **M3** | WHATWG Encoding (`TextEncoder`, `TextDecoder`, `encodeInto`) | Implemented & Tested | WPT `encoding/` **117/123 (95.1%)** |
| **M3** | HTML Event Loop (`readyState`, `DOMContentLoaded`, `load`, delay-ordered `setTimeout`/`clearTimeout`, microtasks, `promise_test`) | Implemented & Tested | Verified via upstream `testharness.js` + `wasm/jsapi/constructor/compile.any.html` |
| **M3** | CSS Flexbox (`flex-basis`/`flex-grow`/`flex-shrink`/`justify-content`/`align-items`) & multi-row `<table>` column alignment | Implemented & Tested | `core/{css,layout}.goose`, `J12`, `M3-4`; CSS Grid is **not** silently mapped to Flexbox |
| **M3** | `MutationObserver`, Shadow DOM, `<iframe>` sub-documents, JS `fetch()`, ES modules, CSS Grid, floats, HTML forms | Unsupported | Open for future milestones |
| **M4** | Security boundaries (TLS, scheme blocking, remote→`file://` isolation, 200-deep hostile HTML) | Partial (Experimental) | `host/net_broker.c`, `macos/main.m`, `J13`. Single-process engine (no per-site/GPU process sandboxing yet; JS defaults OFF). Not production-ready for untrusted daily browsing. |
| **M4** | Tab lifecycle (`Active`/`KeepAlive`/`Frozen`/`OnDisk`/`Discarded`) + `HOKKA_LEDGER` | Implemented & Tested | `core/lifecycle.goose`, `judges/m4_lifecycle_judge.py`; drives live macOS sidebar AWAKE/ASLEEP/on disk grouping, Memory panel reasons, and "Open in a Sleeping Tab" |
| **M4** | On-disk DOM sleep/restore snapshots & automatic idle memory-pressure daemon | Unsupported | Manual sleep/wake and core `OnDisk` state work; automatic idle-timer serialization to disk remains open for M4 completion |
| **M5–M7** | Media/MSE, WebRTC, Canvas/WebGL/Page WebGPU, site/GPU isolation, notarization | Unsupported | Future milestones |
