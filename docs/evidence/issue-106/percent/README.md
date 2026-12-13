# Percentage table tracks (#106)

This comparison starts at #225 (`659ae22`). `cells.html` has no scripts,
text, borders, cell padding or spacing. At 600×300 and DPR 1, compare the
vertical color boundaries in the [before](before.png), [after](after.png),
[Chromium](chromium.png) and [Firefox](firefox.png) images.

| y in CSS px | Expected boundaries (x) | What it checks |
|---|---|---|
| 0–79 | 220, 400 | 55% and 45%, then the same tracks without widths |
| 80–119 | 100, 400 | 25% plus an automatic track |
| 120–159 | 100, 200, 400 | A 50% child inside a 50% cell |
| 160–199 | 200, 250, 400 | A nested table has its own percentage basis |
| 200–239 | 100, 400 | A definite child is wider than 1% |
| 240–259 | 340, 400 | A definite sibling competes with 100% |
| 260–279 | 200, 400 | A 200px child limits shrinking in a 25% / 75% pair |
| 280–289 | 100 | Empty fixed-width control; Hokka still paints 200 |
| 290–299 | 200 | Fixed-width control with an unbreakable child |

The 400×280 crops cover the percentage rows only. The full screenshots
include both controls. The empty control is an existing non-percentage
failure, not a pass. Widths on spanning cells, the full min-content
algorithm and excess-width distribution remain open under #106.
