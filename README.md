<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="website/brand/hokka-mark-gece.svg">
    <img src="website/brand/hokka-mark.svg" width="76" alt="Hokka logo">
  </picture>
  <h1>Hokka</h1>
  <p><strong>The browser that knows how to let go.</strong></p>
  <p>An independent browser engine, built around memory, simplicity and portability.</p>
  <p>
    <a href="https://ddawnlll.github.io/hokka-browser/">Website</a> ·
    <a href="https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.3">Download</a> ·
    <a href="docs/monograph.md">Architecture</a> ·
    <a href="https://github.com/ddawnlll/hokka-browser/issues">Roadmap</a>
  </p>
  <p><sub>v0.7.3 · Developer Preview · Goose v2026.5</sub></p>
</div>

<p align="center">
  <img src="docs/screenshots/macos-window-dark.png" alt="Native Hokka macOS window displaying the Wu wei web-font demo in dark mode" width="100%">
  <br>
  <sub>Native macOS capture from the v0.5.0-era gallery. Historical UI, not a v0.6.3 build.</sub>
</p>

## A different kind of browser

Hokka is not a Chromium fork, a WebKit wrapper or a new skin for an existing browser. Its DOM, CSS, layout and scene pipeline are written from scratch in [Goose](toolchain/goose-version.txt), with native host code and selected libraries for solved problems such as text, encoding and JavaScript.

The design follows *wu wei* (無為): do what is necessary, and nothing more.

- **Memory first.** Indexed data structures, explicit resource lifetimes, sleeping tabs and bounded image decoding.
- **Own the engine.** Layout writes directly into a scene representation; semantic data is produced on demand for accessibility and agents.
- **One core, many hosts.** A shared engine, small platform adapters and rendering backends selected according to the target's actual capabilities.
- **Correctness before claims.** Reproducible fixtures, upstream Web Platform Tests and before/after evidence instead of unsupported performance promises.

## In pictures

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/windows-window-light.png" alt="Native Windows Hokka welcome page"><br><sub>Windows · v0.6.1 welcome page</sub></td>
    <td width="50%"><img src="docs/screenshots/macos-memory-light.png" alt="macOS Hokka memory panel and sleeping tab"><br><sub>macOS · historical memory inspector</sub></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/evidence/v0.6.2/after/welcome.png" width="75%" alt="Welcome fixture rendered by the Linux headless Hokka engine"><br><sub>Linux · v0.6.2 headless engine output (not a windowed screenshot)</sub></td>
  </tr>
</table>

These are real captures committed to the repository, not mockups. They are from different revisions and do not establish current cross-platform parity. See the [screenshot archive](docs/screenshots/) and [verification evidence](docs/evidence/) for originals and limitations.

## Try Hokka

**v0.7.3** is a developer preview. Windows x86_64 is build + smoke verified for this release; Linux and macOS are BLOCKED for v0.7.3. See the [release notes](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.3).

| Platform | Download / status |
| --- | --- |
| Windows x86_64 | [v0.7.3 binary and .sha256](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.3) · build + smoke verified (unsigned) |
| Linux x86_64 | BLOCKED for v0.7.3 · last verified [v0.7.0](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.0) |
| macOS Apple Silicon | BLOCKED for v0.7.3 · [v0.6.1 historical preview](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.6.1) |
| Previous releases | [v0.7.0](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.0) · [v0.6.3](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.6.3) · [v0.6.2](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.6.2) · [v0.6.1](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.6.1) |

The Linux binary is dynamically linked to system libraries. Older macOS previews are ad-hoc signed and not notarized. See [all releases](https://github.com/ddawnlll/hokka-browser/releases).

> [!WARNING]
> Hokka is experimental. Full site/process isolation ([#19](https://github.com/ddawnlll/hokka-browser/issues/19)) is incomplete. Do not use it as a daily driver for untrusted websites or sensitive accounts. Web compatibility is still in development.

## Architecture

See the [development roadmap](ROADMAP.md) for Foundation and the SDL3 GPU proposal.

```text
HTML bytes -> Encoding -> Tokenizer -> Indexed DOM
                                         |
                                   CSS / Layout
                                         |
                                      Scene IR
                                         |
                                 Rendering backend
                                         |
                                      Surface

Indexed DOM + Layout -> Semantic IR (on demand)
JavaScript (V8) <-> Host ABI <-> Goose core
```

The core uses Goose `v2026.5`, compiled to C. The host owns OS interaction, network access and the JavaScript boundary; V8 is embedded as an execution engine, not as Chromium. Lexbor Encoding handles character transcoding. The renderer design supports modern GPU paths through `webgpu.h` and portable framebuffer paths where implemented.

[Read the research monograph](docs/monograph.md) · [v0.9.1 migration manifest](docs/v091_migration_manifest.md) · [Porting contract](docs/PORTING.md) · [Capability matrix (historical snapshot)](docs/CAPABILITY_MATRIX.md)

### One engine, many platforms

| Build profile | Targets | Intent / status |
| --- | --- | --- |
| Modern | Linux, macOS, modern Windows | Native hosts; GPU and V8 where available. Windows x86_64 build + smoke verified for v0.7.3; Linux (last verified v0.7.0) and macOS BLOCKED for v0.7.3. |
| Portable | NetBSD, OpenBSD | Explicit porting targets; shared core, scalar framebuffer, optional SIMD and JS where supported. Not verified ports. |
| Legacy | Windows 95 | Experimental 32-bit local-document rendering via Win32/GDI. Not verified; modern web access and TLS are not promised. |

Portability is a design requirement, not a support claim. A compiler succeeding is not enough: every port needs a real start, load, render, scroll and quit test on the target OS. See [the porting guide](docs/PORTING.md) and [#149](https://github.com/ddawnlll/hokka-browser/issues/149).

## Build from source

On a modern development host with the required toolchain and native libraries:

```sh
git clone https://github.com/ddawnlll/hokka-browser.git
cd hokka-browser
make
make test
```

The Makefile installs the pinned Goose toolchain and builds the core, V8 host and CLI. The build requires a C toolchain, make, Rust/Cargo, Python 3 and libcurl; Linux also needs pkg-config, HarfBuzz and FreeType (plus image libraries for the relevant formats). Platform-specific tooling and dependencies may vary.

```sh
make run        # Render semantic output for the welcome fixture
make benchmark  # Local engine microbenchmark
make linux-app  # Linux native shell
make macos-app  # macOS native shell
```

Use the platform-appropriate target. See [Makefile](Makefile), [contribution guide](CONTRIBUTING.md) and [porting guide](docs/PORTING.md).

## Research & evidence

We publish measurements with their workload, revision, environment and limitations. Headless engine results are not directly comparable to full, sandboxed browser GUI results.

| Area | Read more |
| --- | --- |
| Memory and rendering verification | [v0.6.2 evidence, including regressions](docs/evidence/v0.6.2/README.md) |
| Rendering experiments | [Research archive](docs/research/) · [Research blog](https://ddawnlll.github.io/hokka-browser/blog/) |
| Historical results | [Previous README and benchmark methodology](https://github.com/ddawnlll/hokka-browser/blob/88e5fabd6db636a03c352cdf9d862d4e799396da/README.md) |
| Release acceptance | [v0.7.3 release notes](https://github.com/ddawnlll/hokka-browser/releases/tag/v0.7.3) |

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md), [STYLE.md](STYLE.md), [docs/design_principles.md](docs/design_principles.md) and [AGENTS.md](AGENTS.md). Keep code readable, changes small and evidence reproducible. Visual changes require comparable screenshots; documentation changes require a reviewable diff.

A repository-wide open-source license has not yet been selected. Third-party components retain their upstream licenses.

---

<p align="center"><sub>Write less. Make it obvious. Leave it true.</sub></p>
