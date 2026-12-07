# Hokka Browser

> *The browser that knows how to let go.*

Hokka is a low-RAM web browser built from scratch in **Goose (`v2026.5`)** with a contiguous **Indexed DOM**, direct **Layout → Scene IR**, on-demand **Semantic IR**, **Compiled Composition**, adaptive JS tiering (**V8** default / **QuickJS-ng** / `--no-js` via `hokka_js_abi.h`), single-binary runtime backend negotiation (**`webgpu.h`** → legacy GPU → CPU framebuffer via `hokka_backend.h`), and a self-hosted **Hokka UI** over a thin OS shell. It is not a Chromium fork or a WebKit wrapper.

The authoritative architecture document is [`docs/monograph.md`](docs/monograph.md) (Monograph `0.7.0`).

## Architecture (`v0.7.0`)

![Hokka v0.7.0 — Single-Binary Adaptive Architecture](docs/charts/architecture-0.7.0.jpg)

## Screenshots (Real Native macOS `Hokka.app` `v0.5.0`, 1280×800 @2×)

Every screenshot below is captured directly from the running native macOS `Hokka.app` (`webgpu.h` Metal renderer + CoreText + AppKit — zero WebKit, zero Chromium):

### Native macOS Shell & Spec-Compliant Web Canvas (`v0.5.0`)

| Bundled Welcome Page (`v0.5.0`) | 1992 CERN `TheProject.html` (White Canvas + Times + `<dl>`) |
|---|---|
| ![Hokka v0.5.0 welcome window](docs/screenshots/macos-window-light.png) | ![CERN TheProject.html rendered by Hokka v0.5.0](docs/screenshots/macos-cern-project.png) |

### Floating `⌘L` Command Palette, Memory Panel & Link Context Menu

| `⌘L` Command Palette | Memory Panel | Link Context Menu (`NSMenu`) |
|---|---|---|
| ![Hokka command palette](docs/screenshots/macos-palette-light.png) | ![Hokka memory panel](docs/screenshots/macos-memory-light.png) | ![Hokka link context menu](docs/screenshots/macos-context-light.png) |

### Real `@font-face` Web Fonts, Dark Mode Shell & Wikipedia Wu Wei (CJK Fallback)

| Google Font (`Bricolage Grotesque` `@font-face`) | Dark Mode Shell | Wikipedia: Wu wei (CoreText CJK Fallback) |
|---|---|---|
| ![Google Font Bricolage Grotesque rendered by Hokka](docs/screenshots/macos-webfont.png) | ![Hokka dark mode shell](docs/screenshots/macos-window-dark.png) | ![Wikipedia Wu wei in Hokka v0.5.0](docs/screenshots/wikipedia-wu-wei-hokka.png) |

## Status: `v0.6.0-preview` — From Documents to Applications (Developer Preview)

Hokka `v0.6.0-preview` expands Hokka from a document renderer into an interactive web application engine while preserving its single-DOM Goose architecture (84 Goose exports, `libhokka_core.a` 255 KiB, 2.09s incremental rebuilds) and keeping JS disabled by default in `Hokka.app` while full site isolation (#19) remains open (see [`docs/CAPABILITY_MATRIX.md`](docs/CAPABILITY_MATRIX.md)):

- **Hardened V8 Boundary (`V0-1..V0-10`, #1):** `WeakRef` + `FinalizationRegistry` DOM wrapper GC reclaiming detached Goose nodes, monotonic `DOC_EPOCH` navigation invalidation, Promise/microtask checkpoint ordering, cyclic ES Modules, sync+async WebAssembly, 4-isolate arbitrary-order disposal, and verified macOS RSS reclamation (`84.3 MiB → 18.8 MiB`, 100% physical RAM reclaimed via `trim_memory()` with V8 alive).
- **Interactive Web Platform (`M3-1..M3-8`, #1, #5):** Native V8 ES Modules (`<script type="module">`, cyclic graph, MIME check), `fetch()` (`Headers`/`Request`/`Response`/`AbortSignal`/CORS/redirect policy via `net_broker.c`), `MutationObserver`, `Element.classList`, `getBoundingClientRect`/`offset*`/`client*`, `getComputedStyle`, `focus`/`blur`/`activeElement`, `requestAnimationFrame`, and HTML Forms (`<form>`, `<input>`, `<textarea>`, `<select>`, `<option>`, `<button>`, `<label>`, `FormData`, cancelable `submit`/`reset`, and password-value scrubbing). Verified end-to-end with Vanilla TodoMVC.
- **CSS & Rendering Reftests (#2, #3):** Added `position: relative/absolute/fixed`, `display: contents`, `all: initial/unset`, `:nth-child`, `min/max-width/height`, `font` shorthand, Flexbox §4.5 min-content sizing, block-in-inline splitting, and spec `border-color: currentColor`. Upstream WPT rendering reftests jumped from **7 / 25 (28.0%)** to **19 / 25 (76.0%)** (every passing test 0px diff; `css-flexbox` **5/5**, `css-cascade` **2/2**, `css-backgrounds` **9/11**). Upstream WPT API conformance stands at **3,047 / 3,089 (98.6%)**.
- **Tab Lifecycle & OS-Sandbox Probe (#7, #19):** `TAB_ONDISK` now releases arenas and calls `trim_memory()`; `--lifecycle-bench` measures 1/10/50/100 tabs (ledger 400 MiB → 88 B, `phys_footprint` 3.5 MiB constant, restore ~0.8–1.2 ms). Added OS-enforced Seatbelt/prctl `--sandbox-probe` and `judges/security_sandbox_judge.py` (`SEC-1..SEC-4`).
- **Fast Incremental Builds & Green Cross-Platform CI:** Fixed Linux CI `libpng` detection; incremental Goose edit + link takes **2.09s** (V8 `libhokka_v8.a` is never rebuilt on Goose changes).

### What Does Not Work Yet (Explicit Scope)

- **Security Isolation (#19 — Open):** `--sandbox-probe` proves OS-enforced Seatbelt/prctl denial, but full per-site/GPU process isolation with IPC broker is not yet wired into `Hokka.app`. JS therefore remains **OFF by default** for public browsing; `v0.6.0-preview` is a **Developer Preview**, not a production daily-driver browser for untrusted sites.
- **Web Platform & Rendering:** No Shadow DOM, `<iframe>` sub-documents, CSS Grid, floats, `::before`/`::after` pseudo-elements, `<canvas>` 2D, WebRTC, or Media/MSE yet.
- **Platforms & Signing:** Native shell is macOS only; `Hokka.app` is ad-hoc signed, not notarized.

## Download (macOS Apple Silicon)

Download **`Hokka-v0.5.0-macos-arm64.zip`** (Goose `v2026.5` core + integrated real V8 + `ada-url` WHATWG URL + CoreText `@font-face` + ImageIO `<img>` + `webgpu.h` Metal renderer + `libcurl` TLS):

- **Latest Release (`v0.5.0`):** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.5.0
- **SHA-256 (`Hokka-v0.5.0-macos-arm64.zip`):** `f6bdfb0833a3336662d20d6c21923e7ab9a0c7b8bb6e28e475933d81669f92fb`
- **Previous Releases:** [`v0.4.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.4.0) · [`v0.3.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.3.0) · [`v0.2.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.2.0) · [`v0.1.0`](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.1.0)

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

## Benchmarks & Web Platform Tests (`v0.5.0`)

**Test environment & methodology (measured 2026-12-06):**
- **Machine:** Apple M3 Pro (18 GiB RAM), **macOS 26.1** (`arm64`)
- **Browsers:** Hokka `v0.5.0` (`build/hokka` CLI + `Hokka.app` GUI), **Google Chrome `158.0.8127.108`**, **Mozilla Firefox `161.0`**
- **RAM measurement:** [`judges/bench_browsers.py`](judges/bench_browsers.py) sums resident physical memory (`ps -axo pid,ppid,rss`) across **every process each browser spawns** (main + renderers, GPU, utility, helpers, and Hokka + V8) sampled every 20 ms while loading 5 identical local HTTP pages at `900×700`.
- **Native GUI steady state (measured separately from CLI):** `Hokka.app` (AppKit + Metal + `wgpu-native` + V8, JS OFF) steady-state RSS on `welcome.html` is **105.7 MiB**, with macOS `vmmap --summary` Physical footprint **61.1 MiB** (1 process).
- **Single-page engine micro-benchmark (`make benchmark` on `fixtures/welcome.html`):** cold RSS **1.53 MiB**, peak RSS **3.44 MiB**, post-trim RSS **3.41 MiB**.

### 1. Peak Process-Tree Memory Across 5 Websites (`v0.5.0` CLI vs Firefox 161 & Chrome 158)

![Peak memory comparison: Hokka v0.5.0 vs Firefox 161 vs Chrome 158](docs/charts/ram-comparison.svg)

| Tested Website | Hokka `v0.5.0` CLI RSS | Firefox 161 RSS | Chrome 158 RSS | Hokka Load | Firefox Load | Chrome Load |
|---|---:|---:|---:|---:|---:|---:|
| **Welcome Page** | **4.0 MiB** | 732.6 MiB | 830.5 MiB | **43 ms** | 1,073 ms | 1,099 ms |
| **Wikipedia: Wu wei** | **3.2 MiB** | 734.9 MiB | 935.8 MiB | **39 ms** | 721 ms | 494 ms |
| **CSS Box Model** | **2.9 MiB** | 706.7 MiB | 824.0 MiB | **38 ms** | 701 ms | 427 ms |
| **Large Docs (40 sections)** | **4.0 MiB** | 732.3 MiB | 838.3 MiB | **39 ms** | 775 ms | 452 ms |
| **Live JS + Flexbox + WASM** | **19.9 MiB** | 846.2 MiB | 804.0 MiB | **77 ms** | 725 ms | 443 ms |
| **5-Site Average** | **6.80 MiB** | **750.54 MiB** (110.4×) | **846.51 MiB** (124.5×) | **47 ms** | 799 ms | 583 ms |

*Honest note on scope:* CLI (`build/hokka`) measurements are headless single-page runs and are **not** directly comparable to full GUI browsers. The native macOS GUI `Hokka.app` (AppKit + Metal + `wgpu-native` + V8) sits at **105.7 MiB RSS / 61.1 MiB `vmmap` physical footprint** on `welcome.html` (single-process, no per-site/GPU sandboxing yet). Chrome and Firefox are full multi-process production browsers with sandboxing and broad web APIs.

### 2. Genuine Upstream Web Platform Tests (`7901dcf`, `v0.5.0` vs Firefox 161 & Chrome 158)

![Upstream WPT pass rate comparison: Hokka v0.5.0 vs Firefox 161 vs Chrome 158](docs/charts/wpt-comparison.svg)

| Upstream WPT Suite (`judges/wpt_manifest.json`) | Subtests | Hokka v0.2.0 | Hokka v0.5.0 | Firefox 161 | Chrome 158 |
|---|---:|---:|---:|---:|---:|
| `url/resources/urltestdata.json` (all valid + failure vectors) | 915 | 49.3% | **912 (99.7%)** | 843 (92.1%) | 817 (89.3%) |
| `dom/nodes/` (24 upstream `.html` files) | 1,897 | 0.0% | **1,869 (98.5%)** | 1,894 (99.8%) | 1,894 (99.8%) |
| `dom/events/` (15 upstream `.html` files) | 79 | 0.0% | **78 (98.7%)** | 79 (100.0%) | 79 (100.0%) |
| `encoding/` (3 upstream `.any.js` files) | 123 | — | **117 (95.1%)** | 81 (65.9%)* | 81 (65.9%)* |
| `wasm/jsapi/` (3 upstream `.any.js` files, incl. `promise_test`) | 75 | 0.0% | **69 (92.0%)** | 75 (100.0%) | 75 (100.0%) |
| **API Total (Pinned 5-Suite Manifest)** | **3,089** | **16.4%** | **3,045 (98.6%)** | **2,972 (96.2%)** | **2,946 (95.4%)** |
| **Static Rendering Reftests (6 CSS/HTML suites, PPM pixel compare)** | **25** | — | **7 (28.0%)** | — | — |

*\*Note: Chrome and Firefox skip `SharedArrayBuffer` subtests in `encoding/encodeInto.any.js` over plain HTTP without COOP/COEP headers. Matched-subtest parity on Chrome-passing subtests is **98.5%** and on Firefox-passing subtests is **98.5%**. This manifest covers core URL, DOM, Events, Encoding, and WASM JS API standards — not the full 2M+ subtest WPT corpus.*

## License

No repository-wide open-source license has been formally selected by the repository owner yet; licensing remains an explicit owner decision. Third-party dependencies (`Goose`, `V8`/`rusty_v8`, `ada-url`, `wgpu-native`) retain their respective upstream licenses.
