# Changelog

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
- The Wikipedia portal fixture still differs from v0.6.2 by small horizontal
  text offsets (about 3,900 of 630,000 pixels); the counter and language
  control now match.
- #19 (unsafe web execution) remains open: JavaScript is not enabled for
  untrusted pages in daily use.
- Live pinned-site captures on native workers were not built (#59 narrowed).

### Measured (Linux, single runs, not a 20-run benchmark)
| Metric | v0.6.2 | v0.6.3 |
|---|---|---|
| Binary size | 70.5 MB | 72.4 MB |
| Welcome page render | 0.115 s, 19.1 MiB | 0.137 s, 19.3 MiB |
| Wikipedia portal render | 0.328 s, 20.1 MiB | 0.389 s, 20.7 MiB |
| Scroll peak, 10 offscreen images | 73.8 MiB | 74.4 MiB |
| Hero JPEG scroll | 21.0 MiB | 21.8 MiB |
