# TIER3 pixel judge — windows — PASS

| fixture | verdict | gpu cap≠frame | cpu cap≠frame | gpu≠cpu | frame ms p50 gpu/cpu | idle WS KiB gpu/cpu | peak WS KiB gpu/cpu |
|---|---|---:|---:|---:|---|---|---|
| welcome.html | PASS | 0 | 0 | 0 | 6.936/1.525 | 126496/70120 | 129564/73188 |
| layout_box_model.html | PASS | 0 | 0 | 0 | 6.945/0.813 | 125980/69156 | 129044/72224 |
| bdi_inline.html | PASS | 0 | 0 | 0 | 6.909/0.500 | 123388/67052 | 126452/70116 |
| text_unicode_edge.html | PASS | 0 | 0 | 0 | 6.920/4.389 | 130392/74020 | 133460/77088 |
| text_tr_utf8.html | PASS | 0 | 0 | 0 | 6.921/1.501 | 124820/67740 | 127888/70808 |
| select_control.html | PASS | 0 | 0 | 0 | 6.908/0.525 | 124608/67660 | 127672/70728 |
| cern_home.html | PASS | 0 | 0 | 0 | 6.943/0.801 | 124120/67272 | 127184/70340 |
| google_search_static.html | PASS | 0 | 0 | 0 | 6.942/0.616 | 125176/68484 | 128244/71552 |
| wikipedia_wu_wei.html | PASS | 0 | 0 | 0 | 6.923/1.840 | 126684/70116 | 129748/73184 |

Unsupported on Tier 3 (reported, never approximated):
- AR-SCC direct GPU path (hokka_wgpu_present_ar_scc): not wired in the Windows shell; both tiers use the CPU raster
