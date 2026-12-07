# #127 — Decode at the display resolution

**Status:** Linux PASS (240 sized runs + 20 baseline runs). macOS CI runs the
same judge. Windows compiles the WIC scaler path but native memory evidence is
BLOCKED until a Windows runner measures it.

**Candidate:** filled by `judge-report.json`; evidence is generated from the
commit listed there. Frozen #126 comparator: `docs/evidence/issue-126/`.

## Acceptance

| Requirement | Result |
|---|---|
| 4000x3000 JPEG in 400x300 CSS at DPR 2 | decoded **800x600**, retained **1.83 MiB** (1,920,000 bytes) |
| Theoretical RGBA reduction | **45.78 MiB -> 1.83 MiB**, **96.0%** fewer retained bytes |
| No full-size RGBA before resize on the JPEG path | libjpeg DCT scale 1/4 (1000x750) then box resample; transient peak **4.69 MiB** |
| Intrinsic dimensions preserved | `nat_w/nat_h` stay 4000x3000; decoded variant is separate |
| DPR 1 vs 2 | 400x300 (0.46 MiB) vs 800x600 (1.83 MiB) |
| Visual parity | PNG exact; JPEG mean delta 0.71 / p99 12 vs area-scaled reference |
| EXIF orientation | probe 3000x4000, decoded 400x300 after orientation 6 transform |
| Width-only sizing | 400 px width derives 400x300 from source aspect |

## What changed

- `core/image.c` / `core/image.h`: `hokka_image_probe()` reads PNG IHDR or JPEG
  SOF + EXIF orientation without allocating pixels. `hokka_image_decode_rgba_sized()`
  and `hokka_image_decode_bytes_sized()` decode to a display target.
  - JPEG: smallest adequate libjpeg DCT scale (1/4 for thumbnail-sized targets),
    then area-correct box resample and EXIF transform.
  - PNG: libpng has no arbitrary scaled decode, so it decodes once and box
    resamples. That transient is reported separately and is a known exception.
- `core/layout.goose`: `hokka_image_target_size()` returns
  `(physical_width << 32) | physical_height` from the same CSS/HTML sizing rules
  as inline layout, multiplied by DPR. `ImageMeta` now carries
  `dec_w/dec_h` beside intrinsic `nat_w/nat_h`; background source rects map into
  decoded-variant pixels.
- `core/hokka.goose`: `hokka_image_set_meta_decoded()` keeps the old
  `hokka_image_set_meta()` ABI as an intrinsic-size wrapper.
- `macos/main.m`: computes each URL's largest CSS box on the Goose thread and
  passes it with backing scale and zoom to `hokka_image_decode_rgba_sized()`.
  ImageIO uses `CGImageSourceCreateThumbnailAtIndex` with the orientation
  transform, then draws into the exact target bitmap.
- `windows/main.cpp` / `windows/image_win.cpp`: the same target is computed on
  the UI thread and WIC uses `IWICBitmapScaler` before RGBA conversion.
- `cli/hokka_cli.c`: `--dpr` now reaches decode, `--dump-decoded` writes the
  largest decoded variant for visual comparison, and `--no-sized-decode`
  provides a same-binary baseline.

## Measured result (p50 of 20 fresh processes)

| Fixture | Retained | Transient peak | RSS steady | Decode |
|---|---:|---:|---:|---:|
| 4000x3000 PNG, 400x300 CSS, DPR 1 | 0.46 MiB | 46.23 MiB | 18.05 MiB | 118 ms |
| same, DPR 2 | 1.83 MiB | 47.61 MiB | 19.43 MiB | 145 ms |
| 4000x3000 JPEG, 400x300 CSS, DPR 1 | 0.46 MiB | 3.32 MiB | 18.26 MiB | 51 ms |
| same, DPR 2 | 1.83 MiB | 4.69 MiB | 19.65 MiB | 84 ms |
| baseline JPEG DPR 2 (`--no-sized-decode`) | **45.78 MiB** | 45.78 MiB | 63.7 MiB | 133 ms |
| repeated URL, 12 images | 11.46 MiB | 46.23 MiB | 29.13 MiB | — |
| offscreen-heavy, 13 images | 11.72 MiB | 46.23 MiB | 29.36 MiB | — |
| scroll, 10 tiles | 10.00 MiB | 1.00 MiB | 27.60 MiB | — |
| background sprite | 16.00 MiB | 4.00 MiB | 30.88 MiB | — |
| text-only control | 0 | 0 | 17.34 MiB | — |

The JPEG path avoids the 45.78 MiB allocation entirely: 1/4 DCT scaling yields
1000x750 (3.0 MiB), then the 800x600 result is 1.92 MiB. The PNG path still
decodes 4000x3000 once (46.2 MiB transient) because libpng cannot scale during
decode; retained bytes are still 0.46/1.83 MiB.

## Visual evidence

![before](visual/before-scene.png)
![after](visual/after-scene.png)

The rendered 900x700 scene is byte-identical before and after
(`sha256 ababd740...`), which is expected at DPR 1: the page geometry did not
change, only the decoded buffer did.

Decoded 800x600 JPEG against an independent ffmpeg area-scaled reference:

![decoded](visual/after-decoded-800x600.png)
![reference](visual/reference-800x600.png)
![difference](visual/diff-800x600.png)

Frozen references and hashes: `fixtures/image_display/`. Deltas in
`summary.json` and `charts/visual-delta.svg`; PNG is exact (mean 0.14, max 1),
JPEG mean 0.71, p99 12, rare DCT/chroma outliers up to 147 at sharp edges.

## What is deliberately not covered yet

- `shortcut: CSS background images have no DOM box in ImageMeta, so they stay
  intrinsic.` The sprite fixture remains 16 MiB. #128 owns visibility and
  #129 owns duplicate-URL variants; a background-specific target needs their
  stable resource identity.
- `shortcut: auto-sized <img> with no CSS or HTML size decodes intrinsic.` There
  is no layout box before the image exists; a later layout-driven pass can
  close this without guessing.
- `SKIP: macOS/Windows EXIF orientation is delegated to ImageIO/WIC.` Linux
  applies its own transform; macOS uses `kCGImageSourceCreateThumbnailWithTransform`.
  Windows orientation tags are not transformed in this slice; native Windows
  evidence is BLOCKED.
- `SKIP: zoom changes after decode do not trigger re-decode.` macOS uses the
  current zoom at decode time; a transform-aware variant needs #128's lifecycle.
- `SKIP: canvas/readback full-resolution recovery.` No image-consuming canvas
  path exists today.

## Reproduce

```sh
make core cli
python3 judges/image_display_decode_judge.py        # 20 runs, 12 fixtures + baseline
python3 scripts/gen-image-display-charts.py
```

Unsupported native platform is BLOCKED, not PASS. No V8, allocator, security
policy, DPR lowering, image hiding, or test weakening is involved.
