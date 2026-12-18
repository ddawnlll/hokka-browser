# Changelog

## v0.7.2 — Document & CSSOM Foundation (unreleased, PRs #249/#250)

WPT-driven conformance work on the v0.7.1 pinned baseline (WPT `7901dcf`,
manifest unchanged). Verified on Linux x86_64 only. **Not a public
release**: #19 (site isolation) remains open and blocking.

- **CSSStyleDeclaration (#242).** `el.style` is now backed by the `style`
  attribute with CSSOM parse/serialize, camelCase↔kebab mapping,
  `get/set/removeProperty`, priority, `cssText`, `item`/`length`.
  Measured: css/ testharness 1,873 → 14,815 passes.
- **Document API (#246).** `createAttribute(NS)`, attribute-node setters,
  processing-instruction pseudo-attributes. dom/ +917 passes.
- **DOMParser + DOMException (#245).** HTML/XML `parseFromString` with
  `parsererror` fallback; exception `name`.
- **CSS global (#244).** `CSS.supports`, `CSS.escape`, `CSS.highlights`.
- **HTMLAnchorElement reflection in document encoding (#243, anchor
  half).** Full URL reflection (`a.search` et al.), document-encoding
  query encode, runner no longer overrides `<meta charset>`.
  Measured: encoding/ 4,044 → 197,836 passes. Iframe subdocuments are
  blocked pending the `doc_id` records design (#206) — see
  `docs/evidence/wpt-072-243/DESIGN.md`. #19 audit: no false positives,
  gate preserved.
- Full acceptance: `docs/evidence/wpt-072/README.md` (19 documented
  honest-cost file drops; 552 files gained).

## v0.7.0 — Hokka UI Everywhere (Developer Preview)

Verified on Linux x86_64 only. macOS and Windows ship in the same tree with
their Hokka UI shells, but were not rebuilt or verified on native hardware
for this release.

125 commits since v0.6.3 (`13ada01`): the browser window itself is now drawn
by Hokka's own engine on every platform, the UI speaks three languages,
layout, menus, and web APIs picked up a broad round of corrections, and
rendering gained the Algebra of Damage — incremental repaint that proved
it can skip most pixels entirely (`docs/research/rendering-008/`).

### Hokka UI — the window is a document

- **Privileged chrome document (#197, #148).** The tab strip, command bar,
  settings, and memory panel are a bundled chrome document rendered by the
  Goose engine in its own per-document `Engine`, driven by allowlisted
  commands only. Chrome stays privileged: page content cannot reach it.
- **One shell-input contract (#196).** Press ownership, hover, keyboard,
  text, and IME events follow one shared contract across Linux, macOS, and
  Windows, with a golden input-trace judge pinning the Win32 translator to
  the same trace.
- **The only chrome path (#148, #201, #198).** On Windows the native painter
  was removed; Linux and macOS windows are drawn by the Hokka UI frame too
  (`--hokka-ui`). The memory panel is a chrome surface, screen-reader
  accessible (UIA/AX/AT-SPI), cheap to refresh (~1 ms open/close), and it
  leaves no dead nodes behind.
- **DevTools as markup (#201).** DevTools panels draw as Hokka UI markup on
  every platform, docked inside the same frame, with inline SVG icons and
  stroked paths. Page text is escaped inert inside the chrome document, and
  DevTools reloads add no images.
- **Per-document engines (#206).** Each fixed document (page, chrome) owns a
  whole `Engine`; documents are told apart by `doc_id` with tagged handles,
  so one document can never name another's nodes. A two-documents judge
  ("two documents side by side") and a core-output fingerprint guard this.

### Localization (#238)

- Portable C99 localization core with immutable generated UTF-8 tables; no
  runtime JSON, ICU, or gettext. English, Türkçe, and Deutsch catalogs with
  87 semantic IDs, `{name}` parameters, and CLDR-cardinal plurals.
- Runtime switching from the Settings Language row — persisted, detected
  from the system locale on POSIX and Windows, English fallback — with no
  restart and no page reload. Goose reaches the tables only through the leaf
  bridge in `core/l10n.goose` [M:Y8].
- The shared chrome shell, memory panel, page menu, and bundled chrome
  document are migrated; a hardcoded-strings gate in `make test` keeps new
  UI literals out of migrated files. Unmigrated surfaces are tracked in
  `docs/DEBT.md`.

### Shell & interaction

- **Page context menu (#141).** Right-click a page on all three shells for
  back / forward / reload, save page as, view source, select all, copy a
  selection, copy or search for a selection, open / save / copy for links
  and images, and Inspect — one shared entry list, with core select-all and
  an image hit test.
- **Command bar & clipboard (#199).** On Linux the command pill is clickable,
  `Ctrl+L` focuses it, and the flyout rows run (navigate-or-search, reload,
  home, DevTools, copy page address). Copy serves CLIPBOARD and PRIMARY
  ownership natively with `SelectionClear` tracking, instead of forking
  `xclip` — which previously stole the selection back and took the clipboard
  with it.

### Layout & CSS

- **CSS Grid (#56).** Numeric and named line placement, rectangular
  template-area resolution, row-locked items, reversed lines, template
  reset, and disconnected-area rejection — with coordinates preserved
  through style sharing.
- **Flexbox (#106).** Row flex lengths resolve iteratively after min/max
  violations instead of freezing; vertical auto margins are recomputed after
  max-height clamps stretch.
- **Tables (#106).** Column measuring and placement respect `colspan` /
  `rowspan`; cells beyond the bounded span grid stay visible.
- **Positioned boxes (#105, #22, #23).** Absolute/fixed heights and vertical
  auto margins resolve in border-box space; percentage heights are covered
  by evidence.
- **Floats (#105).** Consecutive floats after inline content and after
  blocks sit at the current flow top on the same line.
- **Cascade (#103).** `all: unset` and `all: inherit` resolve from the
  parent style — including inherited `text-decoration` — and all-shorthand
  reductions plus cascade WPT evidence are captured.
- **Whitespace (#221, #201).** `white-space` inherits; `nowrap` runs are
  shaped intact while whitespace modes stay distinct.

### Web APIs & core

- **MessageChannel (#108, #97).** `MessageChannel`, `MessagePort`, and
  `MessageEvent` with structured cloning (primitives, arrays, plain
  objects, Date, Map, Set, ArrayBuffer and views), synchronous detach of
  transferred buffers, and task delivery after `start()`.
- **Memory (#212).** `PARKED` tabs release derived semantic caches;
  Experiment 006 evidence is recorded.
- **DOM attributes.** The tail attribute range extends without copying, with
  interleaved-relocation tests.
- **Sandbox probe (#220).** Filesystem isolation fails closed when
  unverified and exercises Linux Landlock.
- **Windows build (#176, #107, #130).** Restored after breaks from #188,
  #107, and #130.

### The Algebra of Damage — Experimental Incremental Rendering

Hokka v0.7.0 introduces the Algebra of Damage, an experimental rendering
architecture built around a simple principle: unchanged pixels should not
be rendered again. Rather than recomputing the entire viewport, Hokka
identifies affected regions, preserves valid pixels, and selectively
performs rendering work. Implementation: `host/damage.{h,c}`, driven as
an opt-in (`HOKKA_DAMAGE=1`, macOS shell).

- 29 kernel-verified Lean 4 declarations establishing the mathematical
  foundations of damage tracking (v1 model, 0 `sorry`).
- Backend-independent damage analysis with less than 64 KiB of persistent
  metadata (56.3 KiB v1, 64,040 B v2) and no heap allocations in the tracker.
- Incremental repainting, scroll reuse, partial GPU uploads and
  experimental pixel relocation (pixel moves remain opt-in and off in
  native renderers).
- Up to 96.9% fewer repainted pixels in tested scrolling workloads
  (60 s active scroll, Apple M3 Pro, Exp. 008 v1).
- Up to 80.1% lower energy consumption in tested workloads
  (chat fixture, Exp. 008; 60 s scroll traces: -67.3% to -79.6%).
- Damage analyzer v2 delivers approximately 3 to 9x faster analysis on
  text-heavy scrolling workloads (e.g. 76.0 to 8.8 us on the long-document
  scroll, Linux x86-64 harness; selection drag 100% to 1.4% repainted).
- Zero pixel mismatches across 27,000 randomized frames in the v2
  differential testing harness (Linux; plus 0/14,126 in v1 and 58/58 live
  macOS scene steps after the post-review fixes).

The implementation is included in this release as experimental
technology. Incremental rendering remains opt-in, and cross-platform
validation is ongoing: native Windows and Linux shell validation and
native v2 energy numbers are still BLOCKED, not run for 0.7.0. When it
fires it costs one retained viewport surface (+12.1 to 15.3 MiB resident
on Metal UMA in Exp. 008), and partial redraw loses above ~40% coverage
(global reflow regressed +9.4% in Exp. 008).

See [Experiment 008](docs/research/rendering-008/RESULTS.md) and the v2
results in [DAMAGE_V2.md](docs/research/rendering-008/DAMAGE_V2.md) for
the methodology, formal proofs, measurements and documented limitations;
PRs #215 (v1) and #216 (v2). Write-up:
[The Algebra of Damage](https://ddawnlll.github.io/hokka-browser/blog/the-algebra-of-damage.html)
(also in Türkçe and Deutsch). Raw data and reproduction:
`research/rendering-008/` and `docs/research/rendering-008/REPRODUCE.md`.

### Rendering research

- **Experiment 007 (#213).** Clang/GCC comparison and the Linux cproc ABI
  attempt, with blockers recorded.
- **Backend tiers (#143, PR #207).** Portable-core and dependency contract
  work merged behind `hokka_backend.h`; per-object build rules, parallel
  cargo/core builds, and skipping unchanged generated C keep inner loops fast.

### Removed

- The native chrome painters on Windows (superseded by Hokka UI, #148), and
  the Linux `xclip` clipboard fork (#199).

### Known limitations

- Linux x86_64 is the only platform verified for this release. macOS and
  Windows Hokka UI shells ship in the same tree but were not verified on
  native hardware here (BLOCKED, not PASS).
- #19 (unsafe web execution) remains open: JavaScript is not enabled for
  untrusted pages in daily use.
- Localization adapters for Windows 95, modern Windows, macOS, and BSD are
  written but untested; see `docs/DEBT.md`.
- CSS Grid (#56) remains open for the residual WPT failures recorded in its
  evidence.

### Measured
Linux x86_64, single runs, not a 20-run benchmark; raw output and commands are in
`docs/evidence/v0.7.0/measurements.txt`. Wall time varies run to run.

| Metric | v0.6.3 | v0.7.0 |
|---|---|---|
| CLI binary size | 72,437,640 bytes | 73,658,944 bytes |
| Welcome page (`--semantic`) | 0.168 s, 19.4 MiB | 0.021 s, 18.0 MiB |
| Wikipedia portal (`--semantic`) | 0.458 s, 20.9 MiB | 0.070 s, 18.4 MiB |
| Native app smoke (`--no-js`) | — | PASS, 19,880 KiB RSS |

`make test` exits 0 on the release candidate: citations, l10n and
hardcoded-strings gates, encoding/entity/memory/pointer/form/image tests,
and the J1–V0 judge suites all pass.

## v0.6.3 — Simplification & Stability (Developer Preview)

Verified on Linux x86_64 only. macOS and Windows were not rebuilt or tested
for this release.

### Browser
- HTML: the WHATWG tree-builder port (#99) now feeds layout. Fixed a regression
  where `<select>` lost its control box and drew every option as text, and
  where inline `<bdi>` defaults were lost (#190).
- Encoding: hand-written transcoder replaced with pinned Lexbor Encoding (#176).
- CSS: `@supports` grammar, `:nth-child(An+B of S)`, `currentcolor` at
  used-value time, generated content and pseudo-element backgrounds (#101–#104).
- Layout: CSS Grid, inline-flex, `align-self`, `nowrap` (#56, #105, #106).
- Semantics: ARIA roles and accessible names (#111).
- Images: bounded Linux transients and EXIF orientation in one buffer.

### Removed
- The judge-queue coordinator, release planner, merge guard, issue-dedupe
  planner, manifest validator and Pi adapter (#191). Agent orchestration now
  belongs to OpenCode, issues to GitHub, and source control to git.

### Known limitations
- The Wikipedia portal fixture still differs from v0.6.2 in 3,900 of 630,000
  pixels, from small horizontal text offsets; the counter and language control
  now match. See `docs/evidence/v0.6.3/measurements.txt`.
- #19 (unsafe web execution) remains open: JavaScript is not enabled for
  untrusted pages in daily use.
- Live pinned-site captures on native workers were not built (#59 narrowed).

### Measured
Linux x86_64, single runs, not a 20-run benchmark; raw output and commands are in
`docs/evidence/v0.6.3/measurements.txt`. Wall time varies run to run.

| Metric | v0.6.2 | v0.6.3 |
|---|---|---|
| Binary size | 70,543,832 bytes | 72,437,640 bytes |
| Welcome page render | 0.125 s, 18.5 MiB | 0.168 s, 19.4 MiB |
| Wikipedia portal render | 0.455 s, 20.2 MiB | 0.458 s, 20.9 MiB |
| Scroll peak, 10 offscreen images | 73.9 MiB | 74.5 MiB |
| Hero JPEG scroll | 21.1 MiB | 21.8 MiB |
