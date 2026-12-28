#!/usr/bin/env python3
"""Generate batch-136 judge (op258 unfailed decoded bytes) from batch-135 judge.

Strategy (mirrors gen-batch135*.py):
- fixtures: titles page-unfaileddecb/chrome-unfaileddecb, srcs *258.png; cores
  pinned from probe-batch136.log (page 1376, chrome 1278, fused 2654).
- protagonist op: 257 (unfailed natural bytes) -> 258 (unfailed decoded bytes,
  sum over failed==0 records of dec_w*dec_h*4, no img_id/nat/dec terms).
  The batch-135 op257 checks become pinned-predecessor checks; new sibling
  checks for op258 are inserted after each op257 check.
Figure map for op258 by stage, probe-verified (page, chrome):
fresh (0,0); idx0 adopted (160,0); idx1 failed (160,0); img0 (160,0);
nat0x5 (160,0); nat5x0 (160,0); dec0x9 (160,0); dec3x0 (160,0);
idx0-failed (0,0); chrome failed (0,0); after reset (0,0); reload (0,0).
Partition: op258 + op215 == op250 on every stamp.
Pins per stage (probe-batch136): below.
"""
import pathlib, re

src = pathlib.Path("judges/multidoc/unfailednb_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (probe-batch136: page 1376, chrome 1278) ---
s = s.replace("unfailednb_route_doc_test.c", "unfaileddecb_route_doc_test.c")
s = s.replace("page-unfailednb", "page-unfaileddecb")
s = s.replace("chrome-unfailednb", "chrome-unfaileddecb")
s = s.replace("page257.png", "page258.png")
s = s.replace("page2-257.png", "page2-258.png")
s = s.replace("chrome257.png", "chrome258.png")
s = s.replace("probe-batch135.c/.log", "probe-batch136.c/.log")
s = s.replace("probe-batch135", "probe-batch136")
s = s.replace("#define PAGE_CORE_FRESH    1374ULL", "#define PAGE_CORE_FRESH    1376ULL")
s = s.replace("#define CHROME_CORE_FRESH  1276ULL", "#define CHROME_CORE_FRESH  1278ULL")
s = s.replace("(page 2650 = 1374+1276, chrome 1276", "(page 2654 = 1376+1278, chrome 1278")
s = s.replace("2650/1276", "2654/1278")
s = s.replace("2650 = 1374+1276", "2654 = 1376+1278")
s = s.replace("page 1374", "page 1376").replace("chrome 1276", "chrome 1278")
s = s.replace("1374", "1376").replace("1276", "1278").replace("2650", "2654")
assert "1374" not in s and "1276" not in s and "2650" not in s

# --- macro: mark 257 predecessor, add 258 ---
s = s.replace(
"""// Batch-135 unfailed-image natural bytes (failed == 0).
#define DOC_IMAGE_UNFAILED_NAT_BYTES 257u""",
"""// Batch-135 unfailed-image natural bytes (failed == 0).
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_NAT_BYTES 257u

// Batch-136 unfailed-image decoded bytes (failed == 0).
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u""")

pathlib.Path("judges/multidoc/unfaileddecb_route_doc_test.c").write_text(s)
print("base written", len(s))
