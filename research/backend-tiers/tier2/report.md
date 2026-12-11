# Tier pixel judge — windows — tiers gpu/gl/cpu — PASS

| fixture | verdict | cap≠frame gpu/gl/cpu | gpu≠gl | gpu≠cpu | frame ms p50 gpu/gl/cpu | idle WS KiB gpu/gl/cpu | peak WS KiB gpu/gl/cpu |
|---|---|---|---:|---:|---|---|---|
| welcome.html | PASS | 0/0/0 | 0 | 0 | 6.945/6.979/1.821 | 123936/109312/70028 | 127004/119172/73100 |
| layout_box_model.html | PASS | 0/0/0 | 0 | 0 | 6.940/6.935/0.781 | 122944/108384/69264 | 126012/117816/72336 |
| bdi_inline.html | PASS | 0/0/0 | 0 | 0 | 6.970/6.952/0.469 | 120616/105820/66792 | 123684/114708/69864 |
| text_unicode_edge.html | PASS | 0/0/0 | 0 | 0 | 6.940/6.911/4.573 | 128128/115896/73912 | 131200/123228/76980 |
| text_tr_utf8.html | PASS | 0/0/0 | 0 | 0 | 6.929/6.932/1.461 | 121788/106784/67712 | 124856/115784/70784 |
| select_control.html | PASS | 0/0/0 | 0 | 0 | 6.946/6.933/0.496 | 121564/108912/67892 | 124636/115856/70964 |
| cern_home.html | PASS | 0/0/0 | 0 | 0 | 6.938/6.934/0.682 | 121068/106288/67496 | 124140/115480/70568 |
| google_search_static.html | PASS | 0/0/0 | 0 | 0 | 6.936/6.922/0.530 | 122224/107472/68496 | 125292/117316/71568 |
| wikipedia_wu_wei.html | PASS | 0/0/0 | 0 | 0 | 6.922/6.930/1.843 | 123804/109012/69968 | 126876/119360/73040 |

Unsupported on Tier 3 (reported, never approximated):
- AR-SCC direct GPU path (hokka_wgpu_present_ar_scc): not wired in the Windows shell; both tiers use the CPU raster
