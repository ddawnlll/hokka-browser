# Issue #126 — Image memory baseline (v0.6.2, lane A1)

**Status:** Linux **PASS** · macOS headless **PASS (CI)** · AppKit scroll/GPU **BLOCKED** · Windows **BLOCKED**

This is the before-state for the v0.6.2 image-memory lane. It measures the
current decoder and records where bytes live; it does not change residency
policy. The candidate adds one ledger, one deterministic corpus, one 20-run
judge, and a headless `--image-mem` mode.

- Base SHA: `72715d57f289497a3b97f6e1864a0df3f6cb3226`
- Candidate SHA: `2e6dec9`
- macOS CI artifact merge SHA: `58801fa` (PR head `2e6dec9`)
- Evidence date: 2026-12-07 (UTC)
- Platform: Linux x86_64, Intel Xeon E5-2680 v2, 11.7 GiB RAM
- Toolchain: Goose `v2026.5`, `cc` 14.2.0, Python 3.13.5
- V8: prebuilt `build/libhokka_v8.a`; no engine, GC, JIT, or allocator changes

## Reproduce

```sh
make cli
python3 scripts/gen-image-corpus.py --force   # regenerates PNGs + manifest
python3 judges/image_memory_judge.py          # 20 runs × 9 fixtures = 180 runs
python3 scripts/gen-image-mem-charts.py
```

The judge verifies `fixtures/image_memory/manifest.json` before every run and
rejects corpus drift, ledger inconsistency, changed PPM output, or a missing
native platform claim. A PPM must be `P6` and contain pixel variance, so an
all-black frame cannot pass as "stable".

## Corpus

Frozen encoded bytes and dimensions. The manifest carries the full SHA-256;
the prefix is shown here for readability.

| Fixture | Dimensions | Encoded | SHA-256 prefix |
|---|---:|---:|---|
| `hero_4000x3000.png` | 4000×3000 | 355,060 B | `c2a269154b99835a` |
| `hero_4000x3000.jpg` | 4000×3000 | 167,805 B | `505cf7457af778a2` |
| `alpha_800x600.png` | 800×600 RGBA | 100,344 B | `1e0a708c2eee4a9e` |
| `sprite_1024x1024.png` | 1024×1024 | 45,511 B | `e8eb48942ae00bd1` |
| `offscreen_1200x900.png` | 1200×900 | 35,521 B | `543bdc88a4ca5ba8` |
| `offscreen_1600x1200.png` | 1600×1200 | 59,088 B | `f8b531ea8fa94cbe` |
| `tile_512x512.png` | 512×512 | 4,774 B | `55a4c129a76f237f` |

Pages: hero PNG/JPEG at 400×300 CSS, alpha, CSS background sprite, repeated
URL, offscreen-heavy, image-scroll, and a text-only control. The generator is
the provenance for every pixel; there is no randomness.

## Results (20 runs per fixture, fresh process each run)

All values are p50. p95 equals p50 for the deterministic residency counters;
timing p95 is in `summary.csv` and `summary.json`. `Transient` is the peak
RGBA buffer inside the decoder before adoption; `Owned peak` is
`resident + transient`.

| Fixture | Images | Adopted | Pending peak | Resident MiB | Transient MiB | RSS steady MiB | Decode ms | Load ms | Recovery MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `hero_png` | 1 | 1 | 1 | 45.78 | 45.78 | 63.46 | 73.9 | 77.7 | 17.70 |
| `hero_png_dpr2` | 1 | 1 | 1 | 45.78 | 45.78 | 63.45 | 75.8 | 79.2 | 17.71 |
| `hero_jpeg` | 1 | 1 | 1 | 45.78 | 45.78 | 63.74 | 128.0 | 132.1 | 17.96 |
| `alpha` | 1 | 1 | 1 | 1.83 | 1.83 | 19.52 | 9.0 | 12.9 | 17.73 |
| `sprite` | 4 | 4 | 4 | 16.00 | 4.00 | 30.93 | 50.6 | 52.3 | 14.93 |
| `repeated` | 12 | 12 | 12 | 56.78 | 45.78 | 74.49 | 110.6 | 116.4 | 17.68 |
| `offscreen_many` | 13 | 12 | 13 | 56.78 | 45.78 | 74.49 | 111.2 | 116.2 | 17.72 |
| `scroll` | 10 | 10 | 10 | 10.00 | 1.00 | 27.65 | 35.8 | 39.8 | 17.63 |
| `text_only` | 0 | 0 | 0 | 0.00 | 0.00 | 17.51 | 0.0 | 23.4 | 17.49 |

`offscreen_many` records `budget_rejections=1`: after 45.78 MiB of hero plus
11 × 1.00 MiB of tiles, the next 7.68 MiB image exceeds the 64 MiB budget and
is refused. Every other fixture has zero rejections and zero decode failures.

## Findings that drive #127–#129

1. **Original-size decode is the baseline.** A 4000×3000 source displayed in a
   400×300 CSS box retains **45.78 MiB** of RGBA. The display buffer is
   0.46 MiB at DPR 1 and 1.83 MiB at DPR 2: **100× and 25× waste**, before
   any decoder scratch. `#127` owns this.
2. **DPR is not applied.** `hero_png` and `hero_png_dpr2` have identical
   residency (45.78 MiB both) and identical PPM output
   (`bfa900b4d360e111…`). The ledger makes the missing DPR path visible.
3. **Offscreen images stay resident.** `repeated` and `offscreen_many` retain
   **56.78 MiB** while 10 of their 12 adopted images are below the initial
   viewport. There is no visibility-driven decode or eviction. `#128` owns this.
4. **Repeated URLs are decoded repeatedly.** `repeated.html` fetches and
   decodes 12 occurrences (hero + 11 tiles). `sprite.html` decodes the same
   4 MiB sprite four times, retaining **16.00 MiB**. There is no URL-level
   dedup or share. `#129` owns this.
5. **The 64 MiB budget is a hard cliff, not a residency policy.**
   `offscreen_many` refuses the 13th image after 56.78 MiB is already held;
   the refused bytes are attributed separately from decoder failures.
6. **Release works.** After `hokka_doc_reset` + `hokka_image_clear_all` +
   `hokka_trim`, resident bytes are **0** and RSS returns to **17.7 MiB**,
   essentially the 17.6 MiB text-only baseline. The retained-image problem is
   steady-state residency, not a leak.
7. **Decoder-internal scratch is bounded, not itemised.** The ledger counts
   our RGBA buffers. For `hero_png`, sampled RSS peaks at 65.1 MiB against
   45.8 MiB owned, so libpng/libjpeg scratch + allocator metadata are bounded
   at roughly **5 MiB** above the ledger. Separating that would require
   allocator hooks, which are out of scope for this issue.
8. **JPEG parity is now real on Linux.** The new libjpeg path decodes the
   same 4000×3000 JPEG at 45.78 MiB and 131.5 ms p50. Before this change the
   Linux build could not decode JPEG at all, so the corpus could not run.
9. **Drawn output is deterministic.** PPM SHA-256 is stable across all 20
   runs of each fixture; the judge fails on any change. Intrinsic and display
   geometry are recorded per image, e.g. hero intrinsic 4000×3000 displayed
   400×300.
10. **Pending jobs are attributed exactly.** The `jobs` object records
    `total`, `attempted`, `pending_peak` and `failed` from the load loop, so
    short decodes cannot hide work between 2 ms samples: hero/alpha 1, sprite 4,
    scroll 10, repeated 12, offscreen 13 total with 1 budget failure, text-only
    0. The CLI decodes sequentially; the macOS shell's four-worker pipeline is
    the concurrent case and is measured only by native CI.

## Platform evidence

| Platform | Status | Evidence |
|---|---|---|
| Linux headless CLI | **PASS** | 180 runs, `judge-report.json`, raw `runs.jsonl`/`summary.csv` |
| macOS headless CLI | **PASS** | 180 runs on `macos-15`, artifact in `macos-ci/`; decoded RGBA matches Linux exactly, RSS uses `phys_footprint` |
| macOS AppKit scroll / tab GPU surface | **BLOCKED** | No macOS host in this run; #60 owns the scroll path. Per-image GPU textures do not exist: images composite into the tab surface. |
| Windows | **BLOCKED** | No Windows host; WIC path compiles in CI but has no native memory run |
| Navigation cancellation | **BLOCKED** | macOS app path; the discard hook is wired but not exercised natively |

No result is claimed as PASS from a non-native run. A missing platform is
recorded as BLOCKED, never converted to PASS.

## Artifacts

- `summary.json` — metadata, corpus manifest, aggregates (p50/p95/peak), platform matrix
- `summary.csv` — one row per run
- `runs.jsonl` — one JSON object per run
- `timelines/<fixture>.json` — representative full run with 2 ms samples
- `charts/residency-by-fixture.svg` — retained vs transient vs RSS
- `charts/hero-timeline.svg` — decode timeline, ledger vs RSS
- `charts/hero-decode-vs-display.svg` — original-size vs display-size buffers
- `judge-report.json` — PASS/FAIL and exact candidate SHA

## Deliberate gaps

- `shortcut: libpng/libjpeg internal scratch is outside the image ledger; OS
  RSS peak minus ledger is reported as an upper bound.` Add allocator hooks only
  if a future issue needs exact decoder scratch.
- `SKIP: GPU upload and retired-resource counters are not available in the
  headless CLI.` The macOS renderer path stays with #60.
- `SKIP: no scroll-time GPU sampling in this issue.` The CLI decodes eagerly,
  so scroll cannot add decode work; the AppKit scroll peak is #60's contract.

## Next dependency-ready work

`#127` display-resolution decode → `#128` virtual residency/eviction →
`#129` bounded transients and dedup → `#60` macOS scroll peaks. This baseline
is the frozen comparator for all four.
