# Reconciliation wave B — 2026-12-08

Base: `origin/main` `c8b49d9` (Linux x86_64, 11 GiB RAM).
All commands below ran locally; no GitHub CI was triggered or awaited.
Hosts that need AppKit/Metal or Win32 remain BLOCKED and are not claimed as
passing.

## Fixes in this wave

1. `build: restore -Icore ...` — `make all` failed on Linux because
   `host/scene_painter.c` and `host/devtools_core.c` include `image.h` after
   #129 removed `-Icore`, and the `v8-lib` recipe changed directory before
   asking cargo for its target directory (producing `/release/libhokka_v8.a`).
2. `fix(image): bound Linux transients and orient EXIF images in one buffer`
   — Linux libpng/libjpeg decodes never reserved against the shared image
   budget; EXIF orientation allocated a second full-size buffer; intrinsic
   EXIF >= 5 images were clamped on the wrong axis and came out squashed.
   `make image-transient-test` peak: 80.11 MiB → 45.78 MiB, PASS.
3. `fix(devtools): emit the canonical panel id in inspect JSON` — the JSON
   used the display label (`Sayfa`) while the CLI/judge use the stable id
   (`sayfa`); the strict-C11 fallback also needs POSIX `setenv()` declared.

## Gate results

`make test` (full local target): **PASS**, exit 0.
Includes: citations 814, H0 23/23, engine judges J1–J17, M2/M3/M4,
security sandbox SEC-1..4, pointer-selection 24/24, form-input, image
transient, devtools judge D1–D5.

## HTML5lib corpus (`tools/html5lib.py --bin build/hokka`)

Pinned corpora: html5lib-tests tokenizer `c5495c5`, WPT tree
`html/syntax/parsing/resources/*.dat` `7901dcf`.

| Suite | Result | Skips |
|---|---|---|
| Tokenizer | 7014 / 7042 (99.60%) | 4 (`xmlViolation.test`) |
| Tree construction | 1625 / 1761 (92.28%) | 212 (scripted, `#document-fragment`, lone surrogates) |

The tokenizer meets #98's >= 99% goal. Tree construction is below #99's
>= 98% goal and stays open there. Largest tree gaps: `processing-instructions.dat`
40/124, `webkit02.dat` 33/45, `plain-text-unsafe.dat` 37/42.
Exact failing case IDs and inputs: `docs/evidence/reconcile-2026-12-08/html5lib-failures.log`.

## Unicode conformance (`tools/ucd_conformance.py`)

| Corpus | Result |
|---|---|
| UAX #9 BidiTest (770241) | full/levels/reorder 770241/770241 |
| UAX #9 BidiCharacterTest (91707) | full/para-level 91707/91707 |
| UAX #29 GraphemeBreakTest (853) | 853/853, 0 stuck |
| ArabicShaping (856) | 856/856 (U+0600..06FF 160/160) |

`tools/fuzz_font.py --max-iters 1000`: `iters=1000 crashes=0 timeouts=0`.

## Provenance (donor checkout)

Donor `https://github.com/ddawnlll/anser` at
`85c13db8757725d0ff38fe6c52f4c09fa806e843` was fetched detached and every
entry in `docs/provenance/anser-source-map.json` was hashed:
**97/97 files match, 0 missing, 0 mismatched**. `third_party/anser/LICENSE`
and `NOTICE` match their recorded SHA-256.

## Limitations

- Native macOS/Windows runtime evidence (#20, #39–#42, #60, #118, #143–#155)
  is BLOCKED on this Linux host; no PASS is claimed.
- Tree-construction accuracy (#99) is 92.28%, below its 98% goal.
- Pinned WPT suites were not re-run in this wave.
- `#19` remains an independent release gate.
