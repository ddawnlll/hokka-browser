# Row flex distribution (#106)

Linux headless, 800×320, DPR 1, JS off. Chromium 159.0.8154.58 and
Firefox 162.0 agree on every colored edge in both reductions. Pillow RGB
comparison of each entire candidate screenshot against each browser found
zero different pixels. Each row is 24px high. Widths below are CSS pixels.

| [Rows](rows.html) | [Before](before.json) | [After](after.json) and both browsers |
|---|---|---|
| Shrink, maximum | 100/150 | 100/200 |
| Shrink, minimum | 180/150 | 180/120 |
| Grow, maximum | 100/150 | 100/200 |
| Grow, minimum | 180/150 | 180/120 |
| Opposing bounds, net minimum | 160/90/100 | 160/70/70 |
| Wrap, 20px gap | 80 then 300 on next line | 80/200 on one line |
| Grow 1:2, 20px gap | 100/200 | 100/200 |
| Equal shrink | 100/100 | 100/100 |

| [Weights](weights.html) | [Before](before-weights.json) | [After](after-weights.json) and both browsers |
|---|---|---|
| Fractional growth | 150/150 | 100/100 |
| Fractional shrink | 150/150 | 175/175 |
| Padding and margin | 143/136 | 150/130 |
| Inflexible maximum | 80/100 | 80/220 |
| Opposing bounds, net maximum | 40/110/100 | 40/130/130 |

## Pinned reftest: FAIL

[Upstream input](https://github.com/web-platform-tests/wpt/blob/7901dcf61875fb2ace4a3cd4e3729c66fc9df06f/css/css-flexbox/flex-base-size-ignores-max-width.html).
The blue rectangle starts at x=108 and grows from 150px to 200px; green
stays at x=8 with width 100px. Both now match Chromium and Firefox in x
and width. Top edges from screenshots: [before](before-wpt.png) and
[after](after-wpt.png) 101px, [Hokka reference](after-ref.png) 51px,
[Chromium](chromium-wpt.png) 50px, [Firefox](firefox-wpt.png) 54px.
In `layout_block_ex`, a first child advancing the cursor without painting
can anchor the parent background to the child's bottom. The reference
has no such child. This block-layout issue remains open. The official
runner's 800×600 diff increases from 27,500 to 30,000 pixels because the
corrected blue box is wider but still wholly displaced vertically.
The other five Flexbox reftests remain PASS.

## Provenance and cost

Adapted the line sizing loop from [Anser](https://github.com/ddawnlll/anser/blob/85c13db8757725d0ff38fe6c52f4c09fa806e843/layout/flex.goose#L232)
`flex_resolve_line_sizes` and the grow/shrink examples from
`tests/layout_test.goose::test_flexbox_directions_grow_justify_align_gap_wrap`
at the same pin (see `third_party/anser` for Apache-2.0 license and notice).
Hokka retains its fixed row buffers and original base sizes. Compared with
the donor, use hypothetical widths for wrapping and factor selection, scale
shrink by inner bases, and freeze by signed total violation per
[Flexbox §9.7](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths).
Each continuing pass freezes at least one item, at most 64 passes per line.
Two extra f32 arrays plus bool and i8 flags, all 64 slots on the stack.

Serial 20-run `--bench-full` on rows.html: [before](before-bench.txt) /
[after](after-bench.txt) peak sampled RSS 14,820 / 14,768 KiB; layout median
18.2 / 15.35 µs, nearest-rank p95 23.2 / 18.6 µs. Local smoke measurements,
not a performance claim or a release gate. Native shells, GPU/damage,
full #68 acceptance and independent review remain unverified.
