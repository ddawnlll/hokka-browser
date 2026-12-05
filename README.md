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

## Measured Resource Usage (`v0.1.0`)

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
