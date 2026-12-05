# Hokka Browser

> *The browser that knows how to let go.*

Hokka is a low-RAM web browser built from scratch in **Goose (`v2026.5`)** with **V8** for JavaScript/WASM, a contiguous **Indexed DOM**, direct **Layout → Scene IR**, on-demand **Semantic IR**, and **`webgpu.h`** GPU rendering. It is not a Chromium fork or a WebKit wrapper.

The authoritative architecture document is [`docs/monograph.md`](docs/monograph.md) (Monograph `0.5.2`).

## Status: `v0.1.0` — Developer Preview

Hokka `v0.1.0` is a **local-document Developer Preview** combining:

- **V0 execution boundary (validated with real V8):** Goose `v2026.5` exports driven by a blind one-way Y8 trampoline (`host/v8-host/` using `v8 =136.0.0`), with JS evaluation, JS → Goose calls, nested resumable event dispatch, exception handling, watchdog `TerminateExecution` teardown, generational handle compaction, and OS page reclamation (`trim_memory()`).
- **M1c static browsing vertical slice (Goose core):** HTML tokenizer & tree builder, contiguous Indexed DOM, CSS parser & specificity cascade with shared styles, block + inline layout writing directly into persistent Scene IR (no duplicate display list), and on-demand Semantic IR JSON.
- **Native macOS application (`Hokka.app`):** Thin AppKit shell + `webgpu.h` (`wgpu-native v29.0.1.1`) draw-on-demand Metal renderer with CoreText typography, Open File (`⌘O`), Reload (`⌘R`), bundled welcome page (`⌘0`), scrolling, and honest error states.
- **Headless CLI (`build/hokka`):** Exercises the exact same Goose core for `--dom`, `--scene`, `--semantic`, `--render-ppm`, and `--bench`.

### What Does Not Work Yet (Explicit Scope)

- **No public internet networking:** `http://` and `https://` are intentionally rejected until the M2/M3 security gates pass. Hokka never silently falls back to WebKit.
- **No untrusted page JavaScript execution:** The V0 V8 execution foundation is validated separately in `host/v8-host/` and is not exposed to arbitrary HTML documents yet.
- **Static CSS subset only:** Block and simple inline layout; no Flexbox, Grid, floats, external stylesheets, images, or forms yet.

## Download (macOS Apple Silicon)

Download the latest **`Hokka-v0.1.0-macos-arm64.zip`** and its SHA-256 checksum from:

- **Release:** https://github.com/ddawnlll/hokka-browser/releases/tag/v0.1.0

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
