# Tier pixel judge — windows — tiers gpu/gl/cpu — PASS

| fixture | verdict | cap≠frame gpu/gl/cpu | gpu≠gl | gpu≠cpu | frame ms p50 gpu/gl/cpu | idle WS KiB gpu/gl/cpu | peak WS KiB gpu/gl/cpu |
|---|---|---|---:|---:|---|---|---|
| welcome.html | PASS | 0/0/0 | 0 | 0 | 6.947/6.960/1.695 | 127256/109040/70052 | 130328/120364/73124 |
| layout_box_model.html | PASS | 0/0/0 | 0 | 0 | 6.921/6.958/1.071 | 126220/108048/69560 | 129288/118400/72632 |
| bdi_inline.html | PASS | 0/0/0 | 0 | 0 | 6.986/6.930/0.477 | 123284/106020/66704 | 126352/115608/69772 |
| text_unicode_edge.html | PASS | 0/0/0 | 0 | 0 | 6.915/6.920/4.327 | 130520/113768/75532 | 133464/123116/78604 |
| text_tr_utf8.html | PASS | 0/0/0 | 0 | 0 | 6.933/6.926/1.416 | 124456/106852/67804 | 127524/116432/70872 |
| select_control.html | PASS | 0/0/0 | 0 | 0 | 6.909/6.936/0.571 | 124616/108896/68012 | 127684/116408/71080 |
| cern_home.html | PASS | 0/0/0 | 0 | 0 | 6.920/6.962/0.762 | 124172/106376/67280 | 127240/115744/70352 |
| google_search_static.html | PASS | 0/0/0 | 0 | 0 | 6.955/6.973/0.532 | 125244/107456/68496 | 128312/116592/71568 |
| wikipedia_wu_wei.html | PASS | 0/0/0 | 0 | 0 | 6.976/6.963/1.849 | 127120/111632/69984 | 130192/114704/73056 |

Unsupported on Tier 3 (reported, never approximated):
- AR-SCC direct GPU path (hokka_wgpu_present_ar_scc): not wired in the Windows shell; both tiers use the CPU raster
