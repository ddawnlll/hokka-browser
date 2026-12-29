#!/usr/bin/env python3
"""Stage 2 of gen-batch215: transpose batch214 judge body to op337.
Target: background img_id+both NATURAL BYTES (op 337) = sum
nat_w*nat_h*4 over dom_dense==NONE && img_id!=0 && nat/dec all
nonzero (no failed term).
Per-stamp values from derive-batch215 (probe-batch211 words):
  fresh/owned stamps/bg-degenerate stamps: 0 page, 0 chrome
  bg adopted img77 (page): 36 == op325(36)+op331(0), op307=36
  bg failed img77 (page): 36 == op325(0)+op331(36), op307=36
  bg img0 stamps: 0 (img_id gate; op307=36)
  chrome bg failed img5: 72 == 0+72; chrome bg adopted img5: 72 == 72+0
  reset: page 0 chrome 72; reload: page 0 chrome 72
Companion pins to existing ops are kept verbatim (only TARGET pins,
partition equalities, inside-parent, scan calls, comments/messages,
far-args locals/values and lifecycle target values change)."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothnb_route_doc_test.c")
s = P.read_text()

TARGET = "DOC_IMAGE_BG_ID_BOTH_COUNT"
NEW = "DOC_IMAGE_BG_ID_BOTH_NAT_BYTES"

# ---- 1. Target value pins by enumeration order ----
# (doc, new_value) in file order of `TARGET, DOC_x ... == N` pins.
# The batch214 0/1 map scaled by the bg record's nat area*4:
# page bg 9x1 -> 36, chrome bg 6x3 -> 72.
full = {
    0: 0, 1: 0, 2: 0, 3: 0, 4: 0, 5: 0, 6: 0, 7: 0,
    8: 0, 9: 0,          # sec4 owned failed: page 0, chrome 0
    10: 0, 11: 0,        # sec5 bg failed img0: 0,0
    12: 36, 13: 0,       # sec6 bg adopted img77: page36 chrome0
    14: 0,               # bg adopted img0: page0
    15: 36,              # bg adopted img77 again: page36
    16: 36,              # bg failed img77: page36
    17: 0,               # bg failed img0 re-pin: page0
    18: 0, 19: 0, 20: 0, 21: 0, 22: 0,  # bg decw0/dech0/natw0/nath0/restored-failed(img0): 0
    23: 0, 24: 0, 25: 0, 26: 0, 27: 0,  # owned idx0 dec/nat zeros + restores: 0
    28: 0,               # owned idx0 restored2: 0
    29: 0,               # owned idx1 decw0: 0
    30: 0,               # owned idx1 restored (bg still img0): 0
    31: 0,               # owned idx1 natw0: 0
    32: 0,               # owned idx1 restored2: 0
    33: 0,               # owned idx1 nath0: 0
    34: 0,               # owned idx1 restored3: 0
    35: 0,               # owned idx1 dech0: 0
    36: 0,               # owned idx1 restored4: 0
    37: 0,               # owned idx0 failed img7 (bg img0): 0
    38: 0,               # owned idx0 failed img0: 0
    39: 0,               # owned restored3 (bg img0): 0
    40: 72,              # chrome both failed: chrome72 == failed bg img5
    41: 0,               # chrome block page pin: page0 (bg img0)
    42: 72,              # chrome bg adopted img5: chrome72
    43: 0,               # lifecycle sec8 page (after chrome adopted; page bg img0): 0
    44: 72,              # lifecycle sec8 chrome: 72
    45: 0,               # sec9 reset page: 0
    46: 72,              # sec9 reset chrome: 72
}
assert len(full) == 47, len(full)

pat = re.compile(r"DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)")
matches = list(pat.finditer(s))
assert len(matches) == 47, len(matches)
# Replace from last to first to keep offsets valid; values from full map.
for idx in range(46, -1, -1):
    m = matches[idx]
    doc = m.group(1)
    newtxt = f"{NEW}, DOC_{doc}, 0, 0, 0) == {full[idx]}"
    s = s[:m.start()] + newtxt + s[m.end():]

# Reload pin (index 45 area is reset; reload check has two more target pins
# expressed as op336==0 and partition; reload target pin value 0 is in full[45]=0
# for reset-page; reload page pin ==0 handled: the reload check pins target==0 too.
# NOTE: enumeration counted 47 `==` pins; reload pin is among them (index 45).
# Verify no stale 1-valued target pins remain.
assert "DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1" not in s
assert "DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1" not in s

# ---- 2. Inside-parent comparisons: target <= BG_BOTH_COUNT (306) -> target <= BG_BOTH_NAT_BYTES (307)
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)",
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0)",
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)")

# ---- 3. Partition equalities + scans ----
s = s.replace("unfailed_bg_id_both_count_scan(DOC_PAGE)",
              "unfailed_bg_id_both_nat_scan(DOC_PAGE)")
s = s.replace("unfailed_bg_id_both_count_scan(DOC_CHROME)",
              "unfailed_bg_id_both_nat_scan(DOC_CHROME)")
s = s.replace("failed_bg_id_both_count_scan(DOC_PAGE)",
              "failed_bg_id_both_nat_scan(DOC_PAGE)")
s = s.replace("failed_bg_id_both_count_scan(DOC_CHROME)",
              "failed_bg_id_both_nat_scan(DOC_CHROME)")
s = s.replace("bg_id_both_count_scan(DOC_PAGE)",
              "bg_id_both_nat_scan(DOC_PAGE)")
s = s.replace("bg_id_both_count_scan(DOC_CHROME)",
              "bg_id_both_nat_scan(DOC_CHROME)")

# Now rewrite partition equalities: TARGET == UNFAILED_BG_ID_BOTH_COUNT
# + FAILED_BG_ID_BOTH_COUNT (as op calls)
# -> TARGET == UNFAILED_BG_ID_BOTH_NAT_BYTES + FAILED_BG_ID_BOTH_NAT_BYTES.
for doc in ("DOC_PAGE", "DOC_CHROME"):
    old = (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
           f"                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) +\n"
           f"                      hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) &&\n"
           f"                hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
           f"                  unfailed_bg_id_both_nat_scan({doc}) &&\n"
           f"                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
           f"                  failed_bg_id_both_nat_scan({doc})")
    new = (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
           f"                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) +\n"
           f"                      hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) &&\n"
           f"                hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
           f"                  unfailed_bg_id_both_nat_scan({doc}) &&\n"
           f"                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
           f"                  failed_bg_id_both_nat_scan({doc})")
    cnt = s.count(old)
    print(f"partition pattern {doc}: {cnt}")
    s = s.replace(old, new)

# Remaining scan cross-checks "TARGET == bg_id_both_nat_scan" stay valid.
# Remaining TARGET defines/usages in strings handled in section 4.

P.write_text(s)
print("stage2 part A done; remaining TARGET refs:",
      s.count("DOC_IMAGE_BG_ID_BOTH_COUNT"),
      "count_scan refs:", s.count("count_scan"))
