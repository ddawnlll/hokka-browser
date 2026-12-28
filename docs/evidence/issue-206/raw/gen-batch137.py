#!/usr/bin/env python3
"""Generate batch-137 judge (op259 unfailed decoded count) from batch-136 judge.

Strategy (mirrors gen-batch136*.py):
- fixtures: titles page-unfaileddecc/chrome-unfaileddecc, srcs *259.png; cores
  pinned from probe-batch137.log (page 1376, chrome 1278, fused 2654).
- protagonist op: 258 (unfailed decoded bytes) -> 259 (unfailed decoded
  count, records with failed==0 && dec_w!=0 && dec_h!=0, no img_id/nat terms).
  The batch-136 op258 checks become pinned-predecessor checks; new sibling
  checks for op259 are inserted after each op258 check (step 2).
Figure map for op259 by stage, probe-verified pins (page, chrome):
fresh (0,0); idx0 adopted (1,0); idx1 failed (1,0); img0 (1,0);
nat0x5 (1,0); nat5x0 (1,0); dec0x9 (1,0); dec3x0 (1,0);
idx0-failed (0,0); chrome failed (0,0); after reset (0,0); reload (0,0).
Partition: op259 + op216 == op251 on every stamp.
"""
import pathlib

src = pathlib.Path("judges/multidoc/unfaileddecb_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (probe-batch137: page 1376, chrome 1278, same as 136) ---
s = s.replace("unfaileddecb_route_doc_test.c", "unfaileddecc_route_doc_test.c")
s = s.replace("page-unfaileddecb", "page-unfaileddecc")
s = s.replace("chrome-unfaileddecb", "chrome-unfaileddecc")
s = s.replace("page258.png", "page259.png")
s = s.replace("page2-258.png", "page2-259.png")
s = s.replace("chrome258.png", "chrome259.png")
s = s.replace("probe-batch136.c/.log", "probe-batch137.c/.log")
s = s.replace("probe-batch136", "probe-batch137")
assert "1376" in s and "1278" in s and "2654" in s

# --- macro: mark 258 predecessor, add 259 ---
old = """// Batch-136 unfailed-image decoded bytes (failed == 0).
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u"""
assert old in s
s = s.replace(old,
"""// Batch-136 unfailed-image decoded bytes (failed == 0).
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u

// Batch-137 unfailed-image decoded count (failed == 0 at decoded dims).
#define DOC_IMAGE_UNFAILED_DEC_COUNT 259u""")

pathlib.Path("judges/multidoc/unfaileddecc_route_doc_test.c").write_text(s)
print("base written", len(s))
