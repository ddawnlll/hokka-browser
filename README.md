# Hokka Browser

> *The browser that knows how to let go.*

Hokka is a low-RAM web browser built from scratch in **Goose (`v2026.5`)** with **V8** for JavaScript/WASM, a contiguous **Indexed DOM**, direct **Layout → Scene IR**, on-demand **Semantic IR**, and **`webgpu.h`** GPU rendering. It is not a Chromium fork or a WebKit wrapper.

The authoritative architecture document is [`docs/monograph.md`](docs/monograph.md) (Monograph `0.5.2`).

## Screenshots (Rendered by Hokka's Own Goose Engine)

Actual output rendered directly from Hokka's Goose `v2026.5` Scene IR (`build/hokka --render-ppm`, HarfBuzz + FreeType — no Chromium or WebKit):

### Bundled Welcome Page (`fixtures/welcome.html`)

![Hokka Welcome Page rendered by Hokka's Goose engine](docs/screenshots/welcome-hokka.png)

### Wikipedia Wu Wei Snapshot (`fixtures/wikipedia_wu_wei.html`)

![Wikipedia Wu Wei snapshot rendered by Hokka's Goose engine](docs/screenshots/wikipedia-wu-wei-hokka.png)

*(Note: CJK glyphs in the infobox show missing-glyph boxes on Linux because DejaVu Sans lacks CJK coverage; font fallback is planned for a subsequent M1c/M2 pass.)*

## Status: `v0.2.0` — Live Engine, Navigation & Integrated V8

Hokka `v0.2.0` advances across **H0, M1c, M2, M3, and M4** (see [`docs/CAPABILITY_MATRIX.md`](docs/CAPABILITY_MATRIX.md) for exact verified vs open items):

- **H0 Correctness Infrastructure:** 303 `[M:...]` monograph citations verified, 12 `html5lib` cases, 9 CSS cascade/specificity cases, Wikipedia Wu Wei snapshot, and a real **Chromium 156 oracle** (`CHROME-SEM-WIKI` exact heading/link match; `CHROME-GEOM-BOX` **0 px** box-model width delta).
- **M1c Shaping & Layout:** Real **HarfBuzz + FreeType** (Linux) and **CoreText** (macOS) glyph advance measurement (`core/shaper.c` leaf `extern fn`), CSS `box-sizing: content-box | border-box`, `overflow: hidden` clipping, and true horizontal inline formatting with word wrapping.
- **M2 Navigation & Networking:** RFC 3986 relative URL resolution (`core/url.goose`), `libcurl` + TLS network broker (`host/net_broker.c`) with scheme filtering, redirect/size caps, and `LOCAL_ONLY`/`PUBLIC` policies, external `<link rel="stylesheet">` loading, Scene IR link hit-testing, Back/Forward history, and native tabs.
- **M3 Integrated Real V8 & Flexbox:** Real `v8 =136.0.0` (`libhokka_v8.a`) linked **directly into `build/hokka` CLI (`--js`) and `Hokka.app`** (opt-in JS toggle), with DOM wrapper identity over 64-bit Goose generational handles, `document.getElementById`/`querySelector`/`createElement`, `textContent`/attribute/CSSOM mutation & layout invalidation, detached-node lifetime, Y8 `EventTarget` dispatch, `Promise`/`queueMicrotask`/`setTimeout` ordering, real **WebAssembly**, watchdog `TerminateExecution`, and CSS Flexbox row layout.
- **M4 Tab Lifecycle & Hokka Ledger:** `Active → Frozen → Discarded` state machine (`core/lifecycle.goose`) dropping GPU surface budget on Freeze while preserving Scene IR and releasing core arenas via `trim_memory()` on Discard, with live `HOKKA_LEDGER` JSON and status-bar reporting.

### What Does Not Work Yet (Explicit Scope)

- **Rendering & Layout:** No CSS Grid, floats, `<img>` pipeline wiring (`core/image.c` decoder staged), HTML form controls, or HarfBuzz GPU glyph atlas yet.
- **JS & Platform:** No JS `fetch()` API, ES module loader, cross-heap GC cycle tracing, or site/GPU process isolation yet (JS toggle in `Hokka.app` defaults to OFF).

## Download (macOS Apple Silicon)

Download the latest **`Hokka-v0.2.0-macos-arm64.zip`** (15 MiB, includes Goose `v2026.5` core + integrated real V8 + `webgpu.h` Metal renderer + `libcurl` TLS) and its SHA-256 checksum from:

- **Latest Release (`v0.2.0`):** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.2.0
- **Historical Developer Preview (`v0.1.0`):** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.1.0

### Signing & Gatekeeper Notice

`Hokka.app` is **ad-hoc signed** (`codesign --sign -`) and **not notarized** with an Apple Developer ID. On macOS, unzip the archive, right-click `Hokka.app` → **Open** (or remove the quarantine attribute with `xattr -dr com.apple.quarantine Hokka.app`) before launching.

## Build & Test

Hokka pins **Goose `v2026.5`** in [`toolchain/goose-version.txt`](toolchain/goose-version.txt), verified against [`toolchain/SHA256SUMS`](toolchain/SHA256SUMS) by [`scripts/install-goose.sh`](scripts/install-goose.sh).

### Linux & macOS (Engine + CLI + Judges)

```bash
make            # Build Goose core (build/libhokka_core.a) and CLI (build/hokka)
make test       # Verify [M:...] citations, run engine judges, and run real V8 V0 judge
make run        # Print Semantic IR JSON for fixtures/welcome.html
make benchmark  # Measure parse/style/layout/semantic latency and memory
```

### macOS Native Application (`Hokka.app`)

On Apple Silicon or Intel macOS with Xcode Command Line Tools installed:

```bash
make macos-app  # Builds, ad-hoc signs, smoke-tests, and zips build/Hokka.app
```

## Architecture Overview

```text
HTML / CSS
    │
    ▼
Indexed DOM (Goose v2026.5, contiguous arrays + 64-bit generational handles)
    │
    ▼
Style & Layout (shared style table, block + inline flow)
    ├───────────────────────────────┐
    ▼                               ▼
Scene IR (persistent SoA)       Semantic IR (built on demand)
    │                               │
    ▼                               ▼
webgpu.h / Metal (draw on demand)   JSON / Accessibility / CLI
```

- `core/` — Goose `v2026.5` engine (`types.goose`, `dom.goose`, `dispatch.goose`, `html.goose`, `css.goose`, `layout.goose`, `semantic.goose`, `hokka.goose`)
- `host/v8-host/` — Real V8 (`v8 =136.0.0`) Y8 trampoline & V0 execution-boundary judge
- `cli/` — Headless CLI (`hokka_cli.c`) linked to `build/libhokka_core.a`
- `macos/` — Native AppKit shell (`main.m`) & `webgpu.h` Metal renderer (`wgpu_renderer.m`)
- `judges/` — Automated correctness & resource judges (`run_judges.py`)
- `docs/monograph.md` — Authoritative architecture monograph (`0.5.2`)

## Benchmarks & Web Platform Tests (`v0.2.0`)

Measured on Linux x86_64 (Intel Xeon E5-2680 v2, Debian 13, GCC 14.2.0, Goose `v2026.5`) against **Chromium `156.0.8078.129`** and **Mozilla Firefox `153.7.0esr`** using [`judges/bench_browsers.py`](judges/bench_browsers.py) and [`judges/wpt_runner.py`](judges/wpt_runner.py).

### 1. Peak RAM Usage Across 5 Websites (Process-Tree VmRSS)

![Peak RAM usage comparison: Hokka v0.2.0 vs Firefox 153 vs Chromium 156](docs/charts/ram-comparison.svg)

| Tested Website | Fixture | Hokka v0.2.0 Peak RSS | Firefox 153 Peak RSS | Chromium 156 Peak RSS | Hokka Load | Firefox Load | Chromium Load |
|---|---|---:|---:|---:|---:|---:|---:|
| **Welcome Page** | `fixtures/welcome.html` | **6.95 MiB** | 550.29 MiB | 992.22 MiB | **195 ms** | 4,598 ms | 2,485 ms |
| **Wikipedia: Wu wei** | `fixtures/wikipedia_wu_wei.html` | **4.79 MiB** | 542.04 MiB | 984.96 MiB | **160 ms** | 4,192 ms | 2,011 ms |
| **CSS Box Model** | `fixtures/layout_box_model.html` | **15.12 MiB** | 517.57 MiB | 978.83 MiB | **139 ms** | 3,291 ms | 1,725 ms |
| **Large Docs (40 sections)** | `fixtures/web_bench_docs.html` | **19.89 MiB** | 540.49 MiB | 988.62 MiB | **618 ms** | 4,203 ms | 2,261 ms |
| **Live JS + Flexbox + WASM** | `fixtures/web_bench_live_app.html` | **15.98 MiB** | 508.69 MiB | 984.58 MiB | **161 ms** | 3,869 ms | 1,869 ms |

*Method:* Identical HTML/JS payloads served over local HTTP at `900×700`; total process-tree Peak RSS summed from `/proc/<pid>/status` (`VmRSS`) across the main process and all descendant renderer/GPU/utility processes sampled every 15 ms.
*Honest caveat:* Chromium 156 and Firefox 153 are full multi-process production browsers with sandboxing, GPU/network/utility processes, and full web-platform coverage; Hokka `v0.2.0` is currently a single-process engine implementing a narrow web subset. These numbers show actual current memory footprint on these pages, not feature parity.

### 2. Upstream Web Platform Tests (`web-platform-tests/wpt` @ `7901dcf`)

![Upstream WPT pass rate comparison: Hokka v0.2.0 vs Firefox 153 vs Chromium 156](docs/charts/wpt-comparison.svg)

| Upstream WPT Suite (`7901dcf`) | Subtests | Hokka v0.2.0 | Firefox 153 | Chromium 156 |
|---|---:|---:|---:|---:|
| `url/resources/urltestdata.json` (WHATWG URL vectors) | 150 | **74 (49.3%)** | 146 (97.3%) | 142 (94.7%) |
| `dom/nodes/` (6 upstream testharness files) | 265 | **0 (0.0%)** | 167 (63.0%) | 167 (63.0%) |
| `dom/events/` (3 upstream testharness files) | 34 | **0 (0.0%)** | 34 (100.0%) | 34 (100.0%) |
| **Total (Targeted 450-Subtest Subset)** | **450** | **74 (16.4%)** | **347 (77.1%)** | **343 (76.2%)** |

- **Hokka parity on this 450-subtest upstream WPT subset:** **21.6% of Chromium 156** (`74 / 343`) and **21.3% of Firefox 153** (`74 / 347`).
- **On the full upstream WPT corpus (~2M+ subtests across all web APIs):** Hokka `v0.2.0` is still in the low single digits (<5%), because `dom/nodes/` and `dom/events/` upstream tests require `NodeList`, `DocumentFragment`, `Text` nodes, `DOMException`, `CustomEvent`, and full Web IDL prototypes not yet implemented in `v0.2.0`.

## Measured Resource Usage (`v0.1.0` / `v0.2.0` Core Micro-Benchmarks)

Measured on `fixtures/welcome.html` (3,791 bytes, 124 DOM nodes, 22 shared styles, 55 Scene IR items, 26 Semantic IR nodes):

| Metric | Linux x86_64 (Xeon E5-2680 v2, GCC 14.2) | macOS arm64 (GitHub `macos-15`, Apple Clang) |
|---|---|---|
| Memory metric | RSS (`/proc/self/statm`) | `phys_footprint` (`task_info`) |
| Cold-start memory | 2,000 KiB | 928 KiB |
| Peak memory (fixture load) | 2,140 KiB | 1,345 KiB |
| After reset + `trim_memory()` | 2,132 KiB | 1,313 KiB |
| Parse + CSS + Style + Layout | 354.5 µs | 337.0 µs |
| On-demand Semantic IR build | 35.7 µs | 8.0 µs |
| V0 64 MiB stress + trim (V8 alive) | 21,432 → 86,972 → 21,432 KiB RSS | Passed on CI |
| Binary / Bundle size | `hokka` CLI: 103 KiB (`libhokka_core.a`: 127 KiB) | `Hokka.app` ZIP: 3.7 MiB (`Hokka` bin: 11 MiB) |
| Clean / incremental CLI build | 9.42 s / 0.56 s | CI job total: 43 s |

## License

No repository-wide open-source license has been formally selected by the repository owner yet; licensing remains an explicit owner decision. Third-party dependencies (`Goose`, `V8`/`rusty_v8`, `wgpu-native`) retain their respective upstream licenses.
