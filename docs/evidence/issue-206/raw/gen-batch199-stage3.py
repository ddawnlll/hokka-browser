#!/usr/bin/env python3
"""Batch199 stage3 (v3): retarget op321 in ubgbothc judge.
Probe-batch199.log (0 MISMATCH) op321 (ubg) values:
 fresh 0/0; all owned stamps 0; bg-failed stamps 0; bg-adopted 1;
 chrome bg 1; far page 0/chrome 1; reset 0/1; reload 0/1.
Partitions every stamp: op321+failed_bg_scan==op306; op321+op318==op261;
cross-check op321==unfailed_bg_scan.
Transforms: (1) op261-partition lines -> op321+op318==op261;
(2) op309-partition lines -> op321+failed_bg_scan==op306;
(3) cross-check ==unfailed_owned_scan -> ==unfailed_bg_scan;
(4) per-stamp ==1/==0 values per probe; (5) labels."""
import pathlib

p = pathlib.Path("judges/multidoc/ubgbothc_route_doc_test.c")
s = p.read_text()
T = "DOC_IMAGE_UNFAILED_BG_BOTH_COUNT"
def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:260]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:180]
    s = s.replace(old, new, cnt)
def repall(old, new, expect=None):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    n = s.count(old)
    if expect is not None:
        assert n == expect, f"COUNTALL {n} != {expect}: " + old[:160]
    s = s.replace(old, new)
    return n

RID = f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0)"
RC = f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0)"

# (1) op261 partitions: OP321 + unfailed_bg_scan == OP261 -> OP321 + op318 == op261 (PAGE+CHROME)
for doc in ("DOC_PAGE", "DOC_CHROME"):
    repall(f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) +\n                  unfailed_bg_both_cnt_scan({doc}) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, {doc}, 0, 0, 0)",
           f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) +\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, {doc}, 0, 0, 0) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, {doc}, 0, 0, 0)")
# (2) op309 partitions -> op306 partitions
for doc in ("DOC_PAGE", "DOC_CHROME"):
    repall(f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) +\n                  failed_owned_both_cnt_scan({doc}) ==\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, {doc}, 0, 0, 0)",
           f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) +\n                  failed_bg_both_cnt_scan({doc}) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, {doc}, 0, 0, 0)")
# (3) cross-checks == unfailed_owned_scan -> == unfailed_bg_scan (remaining)
for doc in ("DOC_PAGE", "DOC_CHROME"):
    repall(f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) ==\n                  unfailed_owned_both_cnt_scan({doc})",
           f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) ==\n                  unfailed_bg_both_cnt_scan({doc})")

# Block1 header
rep("    // 1. Fresh loads: op 318 0/0 (no record at both dims), op 253 0/0,",
    "    // 1. Fresh loads: op 321 0/0 (no record at both dims), op 253 0/0,")
# Block1: add op261 partition line after cross-check (unique fresh label follows)
rep(f"""              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_both_cnt_scan(DOC_PAGE),
              "fresh loads: """,
f"""              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_both_cnt_scan(DOC_PAGE),
              "fresh loads: """)
s = s.replace('"op 318 identical from chrome selection (fresh figures)"',
              '"op 321 identical from chrome selection (fresh figures)"')
s = s.replace('"op 318 identical from page selection (selection-independent)"',
              '"op 321 identical from page selection (selection-independent)"')

# (4) Values per stamp: op321 PAGE first-check ==1 -> ==0 for all stamps
# except bg-adopted (line ~450, value 1) — handle by unique stamp context.
def stampval(stamp, oldval, newval, cnt=1):
    repall(f"{stamp};\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&",
           f"{stamp};\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", expect=cnt)

stampval("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8)", 1, 0, cnt=3)  # adopted + 2 restores
stampval("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7)", 1, 0, cnt=3)    # failed + 2 restores
stampval("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3)", 1, 0, cnt=2)    # bg failed + restored-failed
stampval("stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7)", 1, 0, cnt=1)    # idx1 img0 restamp
stampval("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7)", 1, 0, cnt=1)
stampval("stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7)", 1, 0, cnt=1)
# bg adopted keeps ==1 (probe ubg=1) — verify present, no change.

# Chrome block: CHROME ==0 -> ==1, PAGE ==1 -> ==0 (first check of block 7)
rep(f"        check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 1 &&",
    f"        check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&")
# Far-args
rep("        check(page_bg_both == 1 && chrome_bg_both == 0 &&",
    "        check(page_bg_both == 0 && chrome_bg_both == 1 &&")
# Reset: chrome 0 -> 1 (page stays 0)
rep(f"        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
    f"        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&")
# Reload: chrome 0 -> 1
rep(f"        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
    f"        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")

p.write_text(s)
print("stage3v3 values+partitions ok")
