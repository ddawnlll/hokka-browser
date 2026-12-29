#!/usr/bin/env python3
"""Stage 2 of gen-batch214: transpose batch213 judge body to op336.
Target: background img_id+both COUNT (op 336) = count over
dom_dense==NONE && img_id!=0 && nat/dec all nonzero (no failed term).
Per-stamp values from derive-batch214 (probe-batch211 words):
  fresh/owned stamps/bg-degenerate stamps: 0 page, 0 chrome
  bg adopted img77 (page): 1 == op324(1)+op330(0), op306=1
  bg failed img77 (page): 1 == op324(0)+op330(1), op306=1
  bg img0 stamps: 0 (img_id gate; op306=1)
  chrome bg failed img5: 1 == 0+1; chrome bg adopted img5: 1 == 1+0
  reset: page 0 chrome 1; reload: page 0 chrome 1
Companion pins to existing ops are kept verbatim (only TARGET pins,
partition equalities, inside-parent, scan calls, comments/messages,
far-args locals/values and lifecycle target values change)."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothc_route_doc_test.c")
s = P.read_text()

TARGET = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"
NEW = "DOC_IMAGE_BG_ID_BOTH_COUNT"

# ---- 1. Target value pins by enumeration order ----
# (doc, new_value) in file order of `TARGET, DOC_x ... == N` pins.
pins = [
    ("PAGE", 0), ("CHROME", 0),          # sec1 fresh
    ("PAGE", 0), ("CHROME", 0),          # sec2 chrome selection
    ("PAGE", 0), ("CHROME", 0),          # sec2 page selection
    ("PAGE", 0), ("CHROME", 0),          # sec3 owned adopted
    ("PAGE", 0), ("CHROME", 0),          # sec4 owned failed
    ("PAGE", 0), ("CHROME", 0),          # sec5 bg failed img0
    ("PAGE", 0), ("CHROME", 0),          # sec6 bg adopted img77 -> 1 below handled specially
    ("PAGE", 84),                        # placeholder replaced below by index
]
# Simpler: explicit ordered list of new values (47 pins, verified against probe map).
new_values = [
    0, 0,      # 0,1 sec1 fresh page/chrome
    0, 0,      # 2,3 sec2 chrome-sel
    0, 0,      # 4,5 sec2 page-sel
    0, 0,      # 6,7 sec3 owned adopted
    0, 0,      # 8,9 sec4 owned failed
    0, 0,      # 10,11 sec5 bg failed img0
    1, 0,      # 12,13 sec6 bg adopted img77 -> 1; chrome 0
    1,         # 14? -- careful: enumeration index mapping refined below
]
# Full explicit mapping by enumeration index (47 pins):
full = {
    0: 0, 1: 0, 2: 0, 3: 0, 4: 0, 5: 0, 6: 0, 7: 0,
    8: 0, 9: 0,          # sec4 owned failed: page 0, chrome 0
    10: 0, 11: 0,        # sec5 bg failed img0: 0,0
    12: 1, 13: 0,        # sec6 bg adopted img77: page1 chrome0
    14: 0,               # bg adopted img0: page0
    15: 1,               # bg adopted img77 again: page1
    16: 1,               # bg failed img77: page1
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
    40: 1,               # chrome both failed: chrome1 == failed bg img5
    41: 0,               # chrome block page pin: page0 (bg img0)
    42: 1,               # chrome bg adopted img5: chrome1
    43: 0,               # lifecycle sec8 page (after chrome adopted; page bg img0): 0
    44: 1,               # lifecycle sec8 chrome: 1
    45: 0,               # sec9 reset page: 0
    46: 1,               # sec9 reset chrome: 1
}
assert len(full) == 47, len(full)

pat = re.compile(r"DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)")
matches = list(pat.finditer(s))
assert len(matches) == 47, len(matches)
# Replace from last to first to keep offsets valid; values from full map.
for idx in range(46, -1, -1):
    m = matches[idx]
    doc = m.group(1)
    newtxt = f"{NEW}, DOC_{doc}, 0, 0, 0) == {full[idx]}"
    s = s[:m.start()] + newtxt + s[m.end():]

# Reload pin (index 45 area is reset; reload check has two more target pins
# expressed as op335==0 and partition; reload target pin value 0 is in full[45]=0
# for reset-page; reload page pin ==0 handled: the reload check pins target==0 too.
# NOTE: enumeration counted 47 `==` pins; reload pin is among them (index 45).
# Verify no stale 84/244/48 target pins remain.
assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84" not in s
assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48" not in s

# ---- 2. Inside-parent comparisons: target <= FAILED_OWNED_BOTH_DEC (317) -> target <= BG_BOTH_COUNT (306)
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)",
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
s = s.replace(
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)",
    "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=\n"
    "                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0)")

# ---- 3. Partition equalities + scans ----
# Pattern A: TARGET(doc) + failed_bg_id_both_dec_scan(doc) == FAILED_ID_BOTH_DEC(doc)
# -> op336(doc) == UNFAILED_BG_ID_BOTH_COUNT(doc) + FAILED_BG_ID_BOTH_COUNT(doc)
#    && op336(doc) == bg_id_both_count_scan(doc)  [keep as separate && clauses below]
# We rewrite each two-line partition RHS into: op336 == op324 + op330.
# The batch213 patterns (three forms):
#  A1: "hokka...TARGET... +\n failed_bg_id_both_dec_scan(DOC_x) ==\n hokka...FAILED_ID_BOTH_DEC_BYTES..."
#     followed often by "&&\n hokka...TARGET... ==\n failed_owned_id_both_dec_scan(DOC_x)"
# Replace scan names first (global, safe: only in target contexts):
s = s.replace("failed_bg_id_both_dec_scan(DOC_PAGE)",
              "unfailed_bg_id_both_count_scan(DOC_PAGE)")
s = s.replace("failed_bg_id_both_dec_scan(DOC_CHROME)",
              "unfailed_bg_id_both_count_scan(DOC_CHROME)")
s = s.replace("failed_owned_id_both_dec_scan(DOC_PAGE)",
              "bg_id_both_count_scan(DOC_PAGE)")
s = s.replace("failed_owned_id_both_dec_scan(DOC_CHROME)",
              "bg_id_both_count_scan(DOC_CHROME)")

# Now rewrite partition equalities: TARGET + unfailed_scan == FAILED_ID_BOTH_DEC
# -> TARGET == UNFAILED_BG_ID_BOTH_COUNT + FAILED_BG_ID_BOTH_COUNT (as op calls).
for doc in ("DOC_PAGE", "DOC_CHROME"):
    old = (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) +\n"
           f"                  unfailed_bg_id_both_count_scan({doc}) ==\n"
           f"                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, {doc}, 0, 0, 0)")
    new = (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
           f"                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) +\n"
           f"                      hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) &&\n"
           f"              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
           f"                  unfailed_bg_id_both_count_scan({doc}) &&\n"
           f"              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, {doc}, 0, 0, 0) ==\n"
           f"                  failed_bg_id_both_count_scan({doc})")
    cnt = s.count(old)
    print(f"partition pattern {doc}: {cnt}")
    s = s.replace(old, new)

# Remaining scan cross-checks "TARGET == bg_id_both_count_scan" stay valid.
# Remaining TARGET defines/usages in strings handled in section 4.

P.write_text(s)
print("stage2 part A done; remaining TARGET refs:",
      s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"),
      "dec_scan refs:", s.count("dec_scan"))
