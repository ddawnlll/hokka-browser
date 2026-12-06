# Hokka Browser

> *The browser that knows how to let go.*

Hokka is a low-RAM web browser built from scratch in **Goose (`v2026.5`)** with **V8** for JavaScript/WASM, a contiguous **Indexed DOM**, direct **Layout → Scene IR**, on-demand **Semantic IR**, and **`webgpu.h`** GPU rendering. It is not a Chromium fork or a WebKit wrapper.

The authoritative architecture document is [`docs/monograph.md`](docs/monograph.md) (Monograph `0.5.2`).

## Screenshots (Real Native macOS `Hokka.app` `v0.4.0`, 1280×800 @2×)

Every screenshot below is captured directly from the running native macOS `Hokka.app` (`webgpu.h` Metal renderer + CoreText + AppKit — zero WebKit, zero Chromium):

### Native macOS Shell — Light & Dark (`NSGlassEffectView` on macOS 26)

| Light Mode | Dark Mode |
|---|---|
| ![Hokka v0.4.0 window in light mode](docs/screenshots/macos-window-light.png) | ![Hokka v0.4.0 window in dark mode](docs/screenshots/macos-window-dark.png) |

### Floating `⌘L` Command Palette, Memory Panel & Link Context Menu

| `⌘L` Command Palette | Memory Panel | Link Context Menu (`NSMenu`) |
|---|---|---|
| ![Hokka v0.4.0 command palette](docs/screenshots/macos-palette-light.png) | ![Hokka v0.4.0 memory panel](docs/screenshots/macos-memory-light.png) | ![Hokka v0.4.0 link context menu](docs/screenshots/macos-context-light.png) |

### Real `@font-face` Web Fonts, Bundled Welcome Page & Wikipedia Wu Wei (CJK Fallback)

| Google Font (`Bricolage Grotesque` `@font-face`) | Bundled Welcome Page | Wikipedia: Wu wei (CoreText CJK Fallback) |
|---|---|---|
| ![Google Font Bricolage Grotesque rendered by Hokka v0.4.0](docs/screenshots/macos-webfont.png) | ![Bundled welcome page in Hokka v0.4.0](docs/screenshots/welcome-hokka.png) | ![Wikipedia Wu wei in Hokka v0.4.0](docs/screenshots/wikipedia-wu-wei-hokka.png) |

## Status: `v0.5.0` — Correctness Without Complexity

Hokka `v0.5.0` hardens web rendering correctness, image support, honest memory accounting, native macOS usability, and security boundaries while keeping incremental Goose builds under 2 seconds (without rebuilding V8) (see [`docs/CAPABILITY_MATRIX.md`](docs/CAPABILITY_MATRIX.md)):

- **Spec-Compliant Web Canvas & UA Defaults (#8, #9):** CSS Backgrounds §2.11.2 `<html>`/`<body>` background propagation to the infinite viewport canvas independent of macOS light/dark shell appearance, `color-scheme` / `<meta name="color-scheme">`, and WHATWG HTML §15 UA defaults (white canvas, `8px` body margin, relative `h1`–`h6`, `Times` serif default, `#0000EE` underlined `<a href>`, `<dl>/<dt>/<dd>`, CSS Color 4 named colors).
- **HTML Tree Construction & Normal-Flow Layout (#10, #11, #16):** Scope-aware implicit closing (`<p>`, `<li>`, `<dt>/<dd>`, `<td>`/`<th>`/`<tr>`), duplicate `<html>`/`<head>`/`<body>` handling (fixing legacy CERN `TheProject.html`), CSS 2.1 §8.3.1 vertical margin collapsing, mixed-font baseline alignment, `display: inline-block` shrink-to-fit, cross-node whitespace collapsing, multi-row `<table>` column alignment, and CSS Flexbox (`flex-basis`/`flex-grow`/`flex-shrink`/`justify-content`/`align-items`) without faking CSS Grid.
- **Bounded Image Pipeline (#13):** Decodes `<img>` resources (PNG/JPEG/GIF/WebP via macOS ImageIO or libpng/libjpeg) under a 64 MiB total decode budget and 8192px cap, with intrinsic sizing, aspect-ratio preservation, `alt` fallback, and full release on navigation.
- **Unified Scroll & Retina Coordinate Model (#14, #18):** Single CSS px / AppKit pt / backing-scale coordinate path (`viewDidChangeBackingProperties`, zero `+88` workaround, `overflow:hidden` clip-aware hit-testing), cached `CGColorSpaceRef`/`CGContextRef` + `@autoreleasepool` (0.22 ms/frame Retina 2x scroll rasterization), and opt-in `HOKKA_PROFILE_RENDER=1`.
- **Honest Memory Accounting (#15):** Separates the Goose engine ledger from real macOS process RSS (`130.4 MiB` steady) and `vmmap` physical footprint (`89.2 MiB`) in both the native UI (`App X MB · Ledger Y MB`) and `judges/bench_browsers.py` (CLI vs GUI reported separately).
- **Native macOS Usability & Security Boundaries (#17, #19):** Collapsible sidebar (`⌘\`), compact Back/Forward/Reload controls, clear HTTPS/HTTP/Local security indicators, Reduce Motion support, strict remote `http(s)`→`file://` subresource/link isolation, and 13 engine judges (`J1`–`J13`).
- **Genuine Upstream WPT Conformance (`web-platform-tests/wpt` @ `7901dcf`, #12):** **3,045 / 3,089 (98.6%)** across 5 API suites, plus **25 pinned upstream static CSS/HTML rendering reftests** executed via real PPM pixel comparison (**7 / 25, 28.0%** honest baseline).
- **Fast Incremental Builds:** No-op `make` **0.01s**; incremental Goose core edit **1.83s** (V8 `libhokka_v8.a` is never rebuilt on Goose changes).

### What Does Not Work Yet (Explicit Scope)

- **DOM / Web Platform:** No `MutationObserver`, Shadow DOM, `<iframe>` sub-documents, JS `fetch()`, ES module loader, or full HTML5 adoption-agency parser yet.
- **Rendering & Layout:** No CSS Grid, floats, sticky/fixed/absolute positioning, HTML form controls, or GPU glyph atlas yet.
- **Lifecycle & Security Posture (Experimental):** Single-process engine with no per-site or GPU process sandboxing yet (JS defaults to OFF in `Hokka.app`). Suitable for local/developer testing and experimental browsing, **not** production daily-driver browsing of untrusted sites. Automatic idle-timer DOM serialization to disk remains open.
- **Platforms & Signing:** Native shell is macOS only; `Hokka.app` is ad-hoc signed, not notarized.

## Download (macOS Apple Silicon)

Download **`Hokka-v0.4.0-macos-arm64.zip`** (Goose `v2026.5` core + integrated real V8 + `ada-url` WHATWG URL + CoreText `@font-face` + `webgpu.h` Metal renderer + `libcurl` TLS):

- **Latest Release (`v0.4.0`):** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.4.0
- **SHA-256 (`Hokka-v0.4.0-macos-arm64.zip`):** `a58fd096c5fdff86dd5d1da35911756106fcd4ec50e7097f62c097bd4eff4f97`
- **Previous Releases:** [`v0.3.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.3.0) · [`v0.2.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.2.0) · [`v0.1.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.1.0)

### Signing & Gatekeeper Notice

`Hokka.app` is **ad-hoc signed** (`codesign --sign -`) and **not notarized** with an Apple Developer ID. On macOS, unzip the archive, right-click `Hokka.app` → **Open** (or run `xattr -dr com.apple.quarantine Hokka.app`) before launching.

## Build & Test

Hokka pins **Goose `v2026.5`** in [`toolchain/goose-version.txt`](toolchain/goose-version.txt), verified against [`toolchain/SHA256SUMS`](toolchain/SHA256SUMS) by [`scripts/install-goose.sh`](scripts/install-goose.sh).

```bash
make            # Build Goose core (build/libhokka_core.a), V8 staticlib, and CLI (build/hokka)
make test       # Verify [M:...] citations, engine judges, H0, M2/M3/M4, and V0 V8 judge
python3 judges/wpt_runner.py      # Run genuine upstream WPT suite across Hokka, Chrome, Firefox
python3 judges/bench_browsers.py  # Run process-tree memory benchmark across 5 websites
make macos-app  # (macOS only) Build, ad-hoc sign, smoke-test, and zip build/Hokka.app
```

## Benchmarks & Web Platform Tests (`v0.4.0`)

**Test environment & methodology (measured 2026-12-05):**
- **Machine:** Apple M3 Pro (18 GiB RAM), **macOS 26.1** (`arm64`)
- **Browsers:** Hokka `v0.4.0` (`build/hokka` + `Hokka.app`), **Google Chrome `158.0.8127.108`**, **Mozilla Firefox `161.0`**
- **RAM measurement:** [`judges/bench_browsers.py`](judges/bench_browsers.py) sums resident physical memory (`ps -axo pid,ppid,rss`) across **every process each browser spawns** (main + renderers, GPU, utility, helpers, and Hokka + V8) sampled every 20 ms while loading 5 identical local HTTP pages at `900×700`.
- **Native GUI steady state:** `Hokka.app` (AppKit + Metal + `wgpu-native` + V8) steady-state RSS after 3 seconds on `welcome.html` is **134.4 MiB** (137,616 KiB).
- **Single-page engine micro-benchmark (`make benchmark` on `fixtures/welcome.html`):** load+parse+style+layout **8.82 ms**, Semantic IR **0.014 ms**, cold RSS **1.56 MiB**, peak RSS **3.91 MiB**, post-trim RSS **3.88 MiB**.

### 1. Peak Process-Tree Memory Across 5 Websites (`v0.4.0` vs Firefox 161 & Chrome 158)

![Peak memory comparison: Hokka v0.4.0 vs Firefox 161 vs Chrome 158](docs/charts/ram-comparison.svg)

| Tested Website | Hokka `v0.4.0` RSS | Firefox 161 RSS | Chrome 158 RSS | Hokka Load | Firefox Load | Chrome Load |
|---|---:|---:|---:|---:|---:|---:|
| **Welcome Page** | **4.0 MiB** | 825.9 MiB | 922.2 MiB | **40 ms** | 1,011 ms | 1,879 ms |
| **Wikipedia: Wu wei** | **1.9 MiB** | 837.1 MiB | 873.0 MiB | **39 ms** | 811 ms | 576 ms |
| **CSS Box Model** | **3.8 MiB** | 726.7 MiB | 832.9 MiB | **40 ms** | 772 ms | 583 ms |
| **Large Docs (40 sections)** | **4.0 MiB** | 819.5 MiB | 936.7 MiB | **94 ms** | 803 ms | 574 ms |
| **Live JS + Flexbox + WASM** | **19.4 MiB** | 730.3 MiB | 861.3 MiB | **76 ms** | 792 ms | 575 ms |
| **5-Site Average** | **6.62 MiB** | **787.92 MiB** (119.0×) | **885.20 MiB** (133.7×) | **58 ms** | 838 ms | 837 ms |

*Honest note on regressions vs `v0.2.0`:* On the **Live JS + Flexbox + WASM** workload, Hokka's RSS rose from 16.0 MiB (`v0.2.0`, Linux) to **19.4 MiB** (`v0.4.0`, macOS arm64) because `v0.3.0`–`v0.4.0` added the full Web IDL DOM/Events/Encoding/URL runtime in V8 and CoreText font resolution. On static HTML/CSS pages, `v0.4.0` on macOS arm64 uses **1.9–4.0 MiB** RSS. Note also that Chrome and Firefox are full multi-process production browsers with sandboxing and broad web APIs, whereas Hokka `v0.4.0` is a single-process browser implementing a growing core web subset, and the full native GUI `Hokka.app` (with AppKit + Metal + `wgpu-native`) sits at **134.4 MiB** steady-state RSS.

### 2. Genuine Upstream Web Platform Tests (`7901dcf`, `v0.4.0` vs Firefox 161 & Chrome 158)

![Upstream WPT pass rate comparison: Hokka v0.4.0 vs Firefox 161 vs Chrome 158](docs/charts/wpt-comparison.svg)

| Upstream WPT Suite (`judges/wpt_manifest.json`) | Subtests | Hokka v0.2.0 | Hokka v0.4.0 | Firefox 161 | Chrome 158 |
|---|---:|---:|---:|---:|---:|
| `url/resources/urltestdata.json` (all valid + failure vectors) | 915 | 49.3% | **912 (99.7%)** | 843 (92.1%) | 817 (89.3%) |
| `dom/nodes/` (24 upstream `.html` files) | 1,897 | 0.0% | **1,869 (98.5%)** | 1,894 (99.8%) | 1,894 (99.8%) |
| `dom/events/` (15 upstream `.html` files) | 79 | 0.0% | **78 (98.7%)** | 79 (100.0%) | 79 (100.0%) |
| `encoding/` (3 upstream `.any.js` files) | 123 | — | **117 (95.1%)** | 81 (65.9%)* | 81 (65.9%)* |
| `wasm/jsapi/` (3 upstream `.any.js` files, incl. `promise_test`) | 75 | 0.0% | **69 (92.0%)** | 75 (100.0%) | 75 (100.0%) |
| **Total (Pinned 5-Suite Manifest)** | **3,089** | **16.4%** | **3,045 (98.6%)** | **2,972 (96.2%)** | **2,946 (95.4%)** |

*\*Note: Chrome and Firefox skip `SharedArrayBuffer` subtests in `encoding/encodeInto.any.js` over plain HTTP without COOP/COEP headers. Matched-subtest parity on Chrome-passing subtests is **98.5%** and on Firefox-passing subtests is **98.5%**. This manifest covers core URL, DOM, Events, Encoding, and WASM JS API standards — not the full 2M+ subtest WPT corpus.*

## License

No repository-wide open-source license has been formally selected by the repository owner yet; licensing remains an explicit owner decision. Third-party dependencies (`Goose`, `V8`/`rusty_v8`, `ada-url`, `wgpu-native`) retain their respective upstream licenses.
