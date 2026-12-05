# Hokka Browser

> *The browser that knows how to let go.*

Hokka is a low-RAM web browser built from scratch in **Goose (`v2026.5`)** with **V8** for JavaScript/WASM, a contiguous **Indexed DOM**, direct **Layout → Scene IR**, on-demand **Semantic IR**, and **`webgpu.h`** GPU rendering. It is not a Chromium fork or a WebKit wrapper.

The authoritative architecture document is [`docs/monograph.md`](docs/monograph.md) (Monograph `0.5.2`).

## Screenshots (Rendered by Hokka `v0.3.0`'s Own Goose Engine)

Actual output rendered directly from Hokka `v0.3.0`'s Goose `v2026.5` Scene IR (`build/hokka --render-ppm`, HarfBuzz + FreeType — no Chromium or WebKit):

### Live JS + CSS Flexbox + WebAssembly (`fixtures/web_bench_live_app.html --js`)

![Live JS, Flexbox, and WebAssembly rendered by Hokka v0.3.0](docs/screenshots/live-app-hokka.png)

### Bundled Welcome Page (`fixtures/welcome.html`)

![Hokka Welcome Page rendered by Hokka v0.3.0](docs/screenshots/welcome-hokka.png)

### Wikipedia Wu Wei Snapshot (`fixtures/wikipedia_wu_wei.html`)

![Wikipedia Wu Wei snapshot rendered by Hokka v0.3.0](docs/screenshots/wikipedia-wu-wei-hokka.png)

*(Note: CJK glyphs in the infobox show missing-glyph boxes on Linux because DejaVu Sans lacks CJK coverage; font fallback is planned for a subsequent layout pass.)*

## Status: `v0.3.0` — Compatibility First

Hokka `v0.3.0` replaces the v0.2.0 shimmed WPT runner with a **genuine, unmodified upstream `/resources/testharness.js` integration** and implements real web-platform standards on top of Hokka's authoritative Goose Indexed DOM (see [`docs/CAPABILITY_MATRIX.md`](docs/CAPABILITY_MATRIX.md)):

- **Genuine Upstream WPT Conformance (`web-platform-tests/wpt` @ `7901dcf`):** **3,045 / 3,089 (98.6%)** across 5 pinned upstream suites (**98.5% matched-subtest parity** vs Chromium 156 and Firefox 153):
  - **WHATWG URL Standard** (`urltestdata.json`, all 915 valid + failure vectors via `ada-url`): **912 / 915 (99.7%)** (Chromium 89.3%, Firefox 91.9%)
  - **DOM Nodes** (24 upstream `.html` files): **1,869 / 1,897 (98.5%)**
  - **DOM Events** (15 upstream `.html` files): **78 / 79 (98.7%)**
  - **Encoding Standard** (`TextEncoder` / `TextDecoder` / `encodeInto`, 3 `.any.js` files): **117 / 123 (95.1%)**
  - **WebAssembly JS API** (3 `.any.js` files, including `promise_test`): **69 / 75 (92.0%)**
- **Authoritative Goose Indexed DOM (`core/`):** Full node kinds (`Document`, `Element`, `Text`, `Comment`, `DocumentType`, `DocumentFragment`, `ProcessingInstruction`), tree-order case-sensitive `getElementById`, `insertBefore`/`removeChild`/`replaceChild`/`contains`, exact attribute presence/removal, and implicit HTML5 `<html>`/`<head>`/`<body>` construction.
- **Web IDL DOM & Event System (`host/v8-host/`):** Zero shadow DOM — every JS node wrapper holds only its 64-bit Goose generational handle (`__h`), implementing `DOMException`, `EventTarget`, `Node`, `Document`, `DocumentType`, `DocumentFragment`, `CharacterData`, `Text`, `CDATASection`, `Comment`, `ProcessingInstruction`, `Element`, `HTMLElement`, `NodeList`, `HTMLCollection`, `DOMImplementation`, `Event`, `CustomEvent`, `UIEvent`, `MouseEvent`, `AbortController`/`AbortSignal`, `URL`/`URLSearchParams`, and `TextEncoder`/`TextDecoder`.
- **HTML Script & Event Loop:** External `<script src>` fetching in document order, `document.readyState` (`loading` → `interactive` → `complete`), `DOMContentLoaded` and `load` events, delay-ordered `setTimeout`/`clearTimeout`, microtasks, and `promise_test` support.
- **Low-RAM Discipline Preserved:** Average process-tree **PSS 13.44 MiB** (RSS 20.04 MiB) across 5 websites vs Firefox 153 (**299.11 MiB PSS**, 22.3×) and Chromium 156 (**390.79 MiB PSS**, 29.1×).

### What Does Not Work Yet (Explicit Scope)

- **DOM / Web Platform:** No `MutationObserver`, Shadow DOM, `<iframe>` sub-documents, JS `fetch()`, ES module loader, or full HTML5 adoption-agency parser yet.
- **Rendering & Layout:** No CSS Grid, floats, `<img>` layout wiring (`core/image.c` decoder staged), HTML form controls, or HarfBuzz GPU glyph atlas yet.
- **Isolation:** Single-process engine (no site/GPU process sandboxing yet; JS toggle in `Hokka.app` defaults to OFF).

## Download (macOS Apple Silicon)

Download **`Hokka-v0.3.0-macos-arm64.zip`** (includes Goose `v2026.5` core + integrated real V8 + `ada-url` WHATWG URL + `webgpu.h` Metal renderer + `libcurl` TLS) and its SHA-256 checksum from:

- **Latest Release (`v0.3.0`):** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.3.0
- **Previous Releases:** [`v0.2.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.2.0) · [`v0.1.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.1.0)

### Signing & Gatekeeper Notice

`Hokka.app` is **ad-hoc signed** (`codesign --sign -`) and **not notarized** with an Apple Developer ID. On macOS, unzip the archive, right-click `Hokka.app` → **Open** (or run `xattr -dr com.apple.quarantine Hokka.app`) before launching.

## Build & Test

Hokka pins **Goose `v2026.5`** in [`toolchain/goose-version.txt`](toolchain/goose-version.txt), verified against [`toolchain/SHA256SUMS`](toolchain/SHA256SUMS) by [`scripts/install-goose.sh`](scripts/install-goose.sh).

```bash
make            # Build Goose core (build/libhokka_core.a), V8 staticlib, and CLI (build/hokka)
make test       # Verify [M:...] citations, engine judges, H0 Chrome oracle, M2/M3/M4, and V0 V8 judge
python3 judges/wpt_runner.py      # Run genuine upstream WPT suite across Hokka, Chromium, Firefox
python3 judges/bench_browsers.py  # Run RSS / PSS / Private memory benchmark across 5 websites
make macos-app  # (macOS only) Build, ad-hoc sign, smoke-test, and zip build/Hokka.app
```

## Benchmarks & Web Platform Tests (`v0.1.0` → `v0.2.0` → `v0.3.0`)

Measured on Linux x86_64 (Intel Xeon E5-2680 v2, Debian 13, GCC 14.2.0, Goose `v2026.5`) against **Chromium `156.0.8078.129`** and **Mozilla Firefox `153.7.0esr`** using [`judges/bench_browsers.py`](judges/bench_browsers.py) and [`judges/wpt_runner.py`](judges/wpt_runner.py).

### 0. Hokka Version Progression (`v0.1.0` → `v0.2.0` → `v0.3.0`)

![Hokka release progression across v0.1.0, v0.2.0, and v0.3.0](docs/charts/version-progress.svg)

| Hokka Version | Upstream WPT Conformance | Avg Memory Footprint | Engine Highlights |
|---|---:|---:|---|
| **`v0.1.0`** | 0.0% (no JS/WPT) | 2.1 MiB RSS (HTML-only) | Goose `v2026.5` static HTML/CSS viewer + `webgpu.h` Metal |
| **`v0.2.0`** | 16.4% (74 / 450 shimmed) | 12.5 MiB avg RSS | Integrated V8, `libcurl` TLS, HarfBuzz/CoreText, Flexbox |
| **`v0.3.0`** | **98.6% (3,045 / 3,089 genuine)** | **13.44 MiB avg PSS** (20.04 RSS) | Genuine `testharness.js`, WHATWG URL (`ada-url`), Web IDL DOM/Events, `TextEncoder`/`TextDecoder` |

### 1. Peak Process-Tree Memory Across 5 Websites (Hokka `v0.2.0` vs `v0.3.0` vs Firefox & Chrome)

![Peak memory comparison: Hokka v0.2.0 vs v0.3.0 vs Firefox 153 vs Chromium 156](docs/charts/ram-comparison.svg)

| Tested Website | Hokka PSS (RSS / Priv) | Firefox 153 PSS (RSS) | Chromium 156 PSS (RSS) | Hokka Load | Firefox Load | Chromium Load |
|---|---:|---:|---:|---:|---:|---:|
| **Welcome Page** | **11.7 MiB** (18.5 / 10.5) | 305.2 MiB (529.0) | 389.2 MiB (977.1) | **122 ms** | 3,931 ms | 2,335 ms |
| **Wikipedia: Wu wei** | **12.1 MiB** (18.5 / 11.1) | 292.8 MiB (527.5) | 395.3 MiB (989.0) | **139 ms** | 4,961 ms | 1,902 ms |
| **CSS Box Model** | **14.0 MiB** (20.5 / 13.0) | 298.4 MiB (532.5) | 384.0 MiB (975.3) | **90 ms** | 3,627 ms | 1,659 ms |
| **Large Docs (40 sections)** | **14.4 MiB** (21.3 / 12.9) | 301.0 MiB (527.8) | 397.2 MiB (986.9) | **469 ms** | 4,106 ms | 2,001 ms |
| **Live JS + Flexbox + WASM** | **14.9 MiB** (21.4 / 13.9) | 298.1 MiB (532.0) | 388.2 MiB (979.6) | **169 ms** | 4,043 ms | 2,226 ms |
| **5-Site Average** | **13.44 MiB** (20.04 RSS) | **299.11 MiB** (529.75) | **390.79 MiB** (981.58) | **198 ms** | 4,134 ms | 2,025 ms |

*Method:* Identical HTML/JS payloads served over local HTTP at `900×700`; process-tree Peak RSS, PSS, and Private physical memory summed from `/proc/<pid>/smaps_rollup` across main + all descendant processes sampled every 15 ms.
*Honest caveat:* Reporting **PSS** avoids double-counting shared libraries across Chromium/Firefox child processes. Even on PSS, Chromium and Firefox are full multi-process production browsers with sandboxing and broad web APIs, whereas Hokka `v0.3.0` is a single-process browser implementing a growing core web subset.

### 2. Genuine Upstream Web Platform Tests (`v0.2.0` → `v0.3.0` vs Firefox & Chrome)

![Upstream WPT pass rate comparison: Hokka v0.2.0 vs v0.3.0 vs Firefox 153 vs Chromium 156](docs/charts/wpt-comparison.svg)

| Upstream WPT Suite (`judges/wpt_manifest.json`) | Subtests | Hokka v0.2.0 | Hokka v0.3.0 | Firefox 153 | Chromium 156 |
|---|---:|---:|---:|---:|---:|
| `url/resources/urltestdata.json` (all valid + failure vectors) | 915 | 49.3% | **912 (99.7%)** | 841 (91.9%) | 817 (89.3%) |
| `dom/nodes/` (24 upstream `.html` files) | 1,897 | 0.0% | **1,869 (98.5%)** | 1,894 (99.8%) | 1,894 (99.8%) |
| `dom/events/` (15 upstream `.html` files) | 79 | 0.0% | **78 (98.7%)** | 79 (100.0%) | 79 (100.0%) |
| `encoding/` (3 upstream `.any.js` files) | 123 | — | **117 (95.1%)** | 81 (65.9%)* | 81 (65.9%)* |
| `wasm/jsapi/` (3 upstream `.any.js` files, incl. `promise_test`) | 75 | 0.0% | **69 (92.0%)** | 75 (100.0%) | 75 (100.0%) |
| **Total (Pinned 5-Suite Manifest)** | **3,089** | **16.4%** | **3,045 (98.6%)** | **2,970 (96.1%)** | **2,946 (95.4%)** |

*\*Note: Chromium and Firefox skip `SharedArrayBuffer` subtests in `encoding/encodeInto.any.js` over plain HTTP without COOP/COEP headers. Matched-subtest parity on Chrome-passing subtests is **98.5%** and on Firefox-passing subtests is **98.5%**. This manifest covers core URL, DOM, Events, Encoding, and WASM JS API standards — not the full 2M+ subtest WPT corpus (which includes WebGL, Media, WebRTC, CSS Grid, etc., not yet implemented in Hokka).*

## License

No repository-wide open-source license has been formally selected by the repository owner yet; licensing remains an explicit owner decision. Third-party dependencies (`Goose`, `V8`/`rusty_v8`, `ada-url`, `wgpu-native`) retain their respective upstream licenses.
