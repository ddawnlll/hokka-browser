# Why the Grid was displaced on Turkish Wikipedia (#56)

`build/hokka inspect ag https://tr.wikipedia.org/wiki/Anasayfa --public-net --width 1440`
returned HTTP 200 for the document (243 KB) and both CSS responses (246 KB
and 24 KB). This was a live observation, not a pinned test. The Vector 2022
stylesheet used `grid-template: min-content 1fr min-content / 12.25rem minmax(0,1fr)`,
`grid-template-areas: 'siteNotice siteNotice' 'columnStart pageContent' 'footer footer'`
and `grid-area: pageContent`. Downloading those declarations did not place the boxes.

Two independent faults reproduced without the site:

1. `style_eq` ignored Grid placement and tracks. Interning could substitute an
   earlier style with different coordinates. Even `grid-column:2;grid-row:1`
   could land at x=8 instead of x=208.
2. The typed parser knew about areas, but the live cascade and layout did not
   connect a child's name to its parent's rectangle. The live cascade also
   ignored the rows / columns shorthand. Auto-placement followed DOM order.

## Evidence

[Fixture](placement.html), CSS Grid Level 1 [explicit grid](https://www.w3.org/TR/css-grid-1/#explicit-grids)
and [placement](https://www.w3.org/TR/css-grid-1/#placement), 900×300 CSS pixels,
DPR 1, Linux headless, no scripts. The first two rows isolate numeric and
named placement. The third reverses the names, uses a fractional track
and checks that a disconnected area cannot replace a valid template.
The fourth grid checks reversed column lines and a definite row with an
automatic column (CSS Grid §8.3.1 and §8.5).

| Blue rectangle (x, width) | [Before](before.json) | [After](after.json) | Chromium and Firefox |
|---|---|---|---|
| Numeric | 8, 200 | 208, 600 | 208, 600 |
| Named | 8, 200 | 208, 600 | 208, 600 |
| Shorthand | 8, 200 | 308, 584 | 308, 584 |
| Locked row (y, width) | 188, 200 | 228, 100 | 228, 100 |

The green rectangle spanning reversed lines `3 / 1` moves from x=208
with width 600 to x=8 with width 200, matching both references.

Compare [before](before.png), [after](after.png), [Chromium](chromium.png)
and [Firefox](firefox.png). Browser coordinates are measured from the solid
color edges. The RGB mismatch against each browser falls from 179,040 to
zero pixels. This checks the reduced failure, not whole-site visual parity.

## Upstream and limits

Pinned [WPT grid-template-areas-media-query-001](https://github.com/web-platform-tests/wpt/blob/7901dcf61875fb2ace4a3cd4e3729c66fc9df06f/css/css-grid/placement/grid-template-areas-media-query-001.html):
at 600px the first area spans 584px instead of 292px. This is a responsive
geometry probe, not a reftest pass: the upstream reference is for the wide
layout. At 900px Grid widths remain 442/221/221. The reference uses floats
which start at y=0 instead of 51 on the base branch; see [PR #223](https://github.com/ddawnlll/hokka-browser/pull/223).
The standalone [before](before-wpt.json) and [after](after-wpt.json) results
are both 6/8. The other failure is `all-prop-initial-visited.html`.
With the float change from #223 applied locally, the same eight reftests
[score 7/8](integrated-wpt.json); Grid and its float reference differ by
zero pixels. This is a separate result from the standalone patch.

The bounded implementation covers 32 columns, 64 rows, 32 names and 64 items.
It does not establish full support for implicit tracks, escaped names,
negative lines, intrinsic track sizing, subgrid or alignment.

## Issue ownership

The scheduling source is #134, not a new milestone. #101–104 cover syntax,
selectors, cascade and generated styles (v0.7.1); #105 covers block, inline
and intrinsic sizing, #106 Flexbox and tables, and #56 Grid (v0.7.2).
The placement reproduction does not satisfy the #106 dependency or close #56.
Recheck percentage and min/max resolution and containing blocks against
the earlier #23 and #22 fixes with focused WPT failures. Keep #133 geometry
reuse separate from correctness work. No release acceptance is implied.
