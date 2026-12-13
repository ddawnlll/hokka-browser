# Turkish Wikipedia: a table inside the Grid (#56, #106)

Diagnostic only. These screenshots compare **local combinations**, not
the standalone patch. The [isolated evidence](../percent/README.md) uses
the exact #225 base. This snapshot predates the separate #234/#235 updates.

At 1440×900 CSS px, DPR 1, the first two colored article headings give
stable landmarks despite differences in fonts and image loading. Bounds
below use exact RGB `cedff2` and `ffd6c0` in rows 300–459, with x measured
from the viewport's left edge. The heading interiors exclude their borders.

| Capture | Blue x / width | Peach x / width | Top y | RGB differences vs Chromium / Firefox |
|---|---:|---:|---:|---:|
| [Main 6473bc6](base.png) | 88 / 1352 clipped | off screen | 433 | 449841 / 446588 |
| [Layout batch b67298a](batch.png) | 64 / 504 | 1015 / 64 | 387 | 351914 / 353431 |
| [Batch plus bbcc950, ec7fa4f](percent.png) | 64 / 578 | 693 / 467 | 387 | 394772 / 397469 |
| [Chromium](chromium.png) | 54 / 601 | 677 / 489 | 320 | — |
| [Firefox](firefox.png) | 54 / 601 | 677 / 489 | 320 | — |

The outer page uses Grid. The content uses an HTML table with 55% and
45% cells separated by an empty cell. Scene IR changed from 540 / 99px
to 613 / 502px for the two outer cells. The second heading's horizontal
error fell from 338px to 16px. **Full-frame differences increased versus
the preceding batch** as content filled formerly blank space. The remaining
67px vertical offset, missing images, text flow and header still need work.
The renderer reports 700px content height despite descendants below that
point. This is not visual acceptance of the page.

Source: [Anasayfa](https://tr.wikipedia.org/wiki/Anasayfa), same local HTML
with both linked stylesheets inlined, external requests and scripts blocked
by CSP (`default-src 'none'; style-src 'unsafe-inline'; img-src data:`).
Snapshot SHA-256 `b2a6e3c56c442ea373f5f35d5ef20fe7c9bf93fdb443eceb37d0da223894ec5b`.
The live page changes; it is not a reproducible test input. Hokka used
`--render-ppm` and `--scene` with `--width 1440 --height 900`; browsers
used headless file screenshots at the same size.

The [25 pinned reftests](integrated-wpt.json) went from
[12 passes](main-wpt.json) to 16 passes, 8 failures and one unsupported
case across the batch. Adding percentage tracks did not change those
25 results. See the [six targeted table tests](../percent/after-wpt.json)
for the narrower comparison.
