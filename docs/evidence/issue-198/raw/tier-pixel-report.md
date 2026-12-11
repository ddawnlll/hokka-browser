# Tier pixel judge — windows — tiers gpu/gl/cpu — PASS

| fixture | verdict | cap≠frame gpu/gl/cpu | gpu≠gl | gpu≠cpu | frame ms p50 gpu/gl/cpu | idle WS KiB gpu/gl/cpu | peak WS KiB gpu/gl/cpu |
|---|---|---|---:|---:|---|---|---|
| welcome.html | PASS | 0/0/0 | 0 | 0 | 6.809/6.916/1.772 | 143120/109964/70836 | 146192/120884/73904 |
| layout_box_model.html | PASS | 0/0/0 | 0 | 0 | 6.932/6.954/0.804 | 136004/109320/70156 | 139072/118580/73228 |
| bdi_inline.html | PASS | 0/0/0 | 0 | 0 | 6.919/6.953/0.484 | 133240/106812/67752 | 136312/115732/70820 |
| text_unicode_edge.html | PASS | 0/0/0 | 0 | 0 | 6.921/6.912/4.998 | 140396/116804/75120 | 143468/124244/78188 |
| text_tr_utf8.html | PASS | 0/0/0 | 0 | 0 | 6.930/6.906/1.495 | 134952/107664/68544 | 138024/117028/71616 |
| select_control.html | PASS | 0/0/0 | 0 | 0 | 6.787/6.894/0.491 | 134480/109940/68856 | 137548/116816/71928 |
| cern_home.html | PASS | 0/0/0 | 0 | 0 | 6.954/6.914/0.729 | 133768/107356/68112 | 136836/116176/71180 |
| google_search_static.html | PASS | 0/0/0 | 0 | 0 | 6.915/6.907/0.538 | 135232/108520/69508 | 138244/117732/72580 |
| wikipedia_wu_wei.html | PASS | 0/0/0 | 0 | 0 | 6.913/6.945/1.813 | 136724/112096/71144 | 139796/120232/74212 |

Unsupported on Tier 3 (reported, never approximated):
- AR-SCC direct GPU path (hokka_wgpu_present_ar_scc): not wired in the Windows shell; both tiers use the CPU raster
