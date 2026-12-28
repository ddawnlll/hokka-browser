#!/usr/bin/env python3
"""Generate batch-138 judge (op260 unfailed natural count) from batch-137 judge.

Strategy (mirrors gen-batch137*.py):
- fixtures: titles page-unfailednatc/chrome-unfailednatc, srcs *260.png; cores
  pinned from probe-batch138.log (page 1376, chrome 1278, fused 2654).
- protagonist op: 259 (unfailed decoded count) -> 260 (unfailed natural
  count, records with failed==0 && nat_w!=0 && nat_h!=0, no img_id/dec terms).
  The batch-137 op259 checks become pinned-predecessor checks; new sibling
  checks for op260 are inserted after each op259 check (step 2).

Figure map for op260 by stage, probe-verified pins (page, chrome):
fresh (0,0); idx0 adopted (1,0); idx1 failed (1,0); img0 (1,0);
nat0x5 (1,0); nat5x0 (1,0); dec0x9 (1,0); dec3x0 (1,0);
idx0-failed (0,0); chrome failed (0,0); after reset (0,0); reload (0,0).
Partition: op260 + op217 == op252 on every stamp.
op260 == op259 on all these stamps (both 1/0 until idx0-failed 0/0) --
the separation from op259 is structural (nat terms vs dec terms), pinned
via op217/op252 pins; the fresh/dims separation from op256 (2/1).
"""
import pathlib

src = pathlib.Path("judges/multidoc/unfaileddecc_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (probe-batch138: page 1376, chrome 1278, same as 137) ---
s = s.replace("unfaileddecc_route_doc_test.c", "unfailednatc_route_doc_test.c")
s = s.replace("page-unfaileddecc", "page-unfailednatc")
s = s.replace("chrome-unfaileddecc", "chrome-unfailednatc")
s = s.replace("page259.png", "page260.png")
s = s.replace("page2-259.png", "page2-260.png")
s = s.replace("chrome259.png", "chrome260.png")
s = s.replace("probe-batch137.c/.log", "probe-batch138.c/.log")
s = s.replace("probe-batch137", "probe-batch138")
assert "1376" in s and "1278" in s and "2654" in s

# --- macro: mark 259 predecessor, add 260 ---
old = """// Batch-137 unfailed-image decoded count (failed == 0 at decoded dims).
#define DOC_IMAGE_UNFAILED_DEC_COUNT 259u"""
assert old in s
s = s.replace(old,
"""// Batch-137 unfailed-image decoded count (failed == 0 at decoded dims).
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_DEC_COUNT 259u

// Batch-138 unfailed-image natural count (failed == 0 at natural dims).
#define DOC_IMAGE_UNFAILED_NAT_COUNT 260u""")

pathlib.Path("judges/multidoc/unfailednatc_route_doc_test.c").write_text(s)
print("base written", len(s))
