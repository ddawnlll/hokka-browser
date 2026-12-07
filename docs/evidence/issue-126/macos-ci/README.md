# Issue #126 — macOS native CI evidence

This directory is the unmodified artifact from the `macOS arm64` CI job on PR
#135. It is the native macOS run of the same 20-run judge used on Linux.

- CI run: `47751382571`, job `146404761063`
- Merge commit under test: `74209df` (`refs/pull/135/merge`)
- PR head at the time: `f633f54`
- Host: Darwin arm64, `macos-15` runner
- Result: `overall_pass=true`, 180 runs, 9 fixtures, zero errors

## Residency matches Linux

The decoded RGBA bytes are identical across platforms because both use the
same corpus and the same `HokkaImageStats` ledger:

| Fixture | Resident MiB | Transient MiB | RSS steady MiB | Recovery MiB |
|---|---:|---:|---:|---:|
| `hero_png` | 45.78 | 45.78 | 50.92 | 5.11 |
| `hero_png_dpr2` | 45.78 | 45.78 | 50.91 | 5.10 |
| `hero_jpeg` | 45.78 | 45.78 | 50.93 | 5.12 |
| `alpha` | 1.83 | 1.83 | 6.58 | 4.71 |
| `sprite` | 16.00 | 4.00 | 22.11 | 6.03 |
| `repeated` | 56.78 | 45.78 | 61.98 | 6.14 |
| `offscreen_many` | 56.78 | 45.78 | 61.99 | 6.10 |
| `scroll` | 10.00 | 1.00 | 14.66 | 6.64 |
| `text_only` | 0.00 | 0.00 | 4.13 | 4.10 |

RSS is lower on macOS because `current_mem_kib()` uses `phys_footprint` rather
than Linux `smaps_rollup`. The ledger bytes, PPM hashes and pending-job counts
match the Linux evidence exactly.

## Commands run by CI

```sh
make all
make test
make benchmark
make image-mem-judge
make image-mem-charts
```

The job also built, smoke-tested and packaged `Hokka.app` with V8.

## Still blocked on macOS

- AppKit scroll-time sampling and the tab GPU surface: owned by #60.
- Native navigation cancellation of an in-flight image decode: the
  `hokka_image_discard` hook is wired, but this headless run does not exercise
  the AppKit navigation path.

No claim of PASS is made for those two paths.
