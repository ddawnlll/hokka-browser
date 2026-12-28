#!/usr/bin/env python3
"""Generate batch-135 judge (op257 unfailed natural bytes) from batch-134 judge.

Strategy (mirrors gen-batch134*.py):
- fixtures: titles page-unfailednb/chrome-unfailednb, srcs *257.png; cores
  pinned from probe-batch135.log (page 1374, chrome 1276, fused 2650).
- protagonist op: 256 (unfailed count) -> 257 (unfailed natural bytes,
  sum over failed==0 records of nat_w*nat_h*4, no img_id/nat/dec terms).
  The batch-134 op256 checks become pinned-predecessor checks; new sibling
  checks for op257 are inserted after each op256 check.
Figure map for op257 by stage, probe-verified (page, chrome):
fresh (0,0); idx0 adopted (800,0); idx1 failed (800,0); img0 (800,0);
nat0x5 (800,0); nat5x0 (800,0); dec0x9 (800,0); dec3x0 (800,0);
idx0-failed (0,0); chrome failed (0,0); after reset (0,0); reload (0,0).
Partition: op257 + op214 == op249 on every stamp.
Pins per stage (probe-batch135): below.
"""
import pathlib, re

src = pathlib.Path("judges/multidoc/unfailedc_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (probe-batch135: page 1374, chrome 1276) ---
s = s.replace("unfailedc_route_doc_test.c", "unfailednb_route_doc_test.c")
s = s.replace("page-unfailedc", "page-unfailednb")
s = s.replace("chrome-unfailedc", "chrome-unfailednb")
s = s.replace("page256.png", "page257.png")
s = s.replace("page2-256.png", "page2-257.png")
s = s.replace("chrome256.png", "chrome257.png")
s = s.replace("probe-batch134.c/.log", "probe-batch135.c/.log")
s = s.replace("probe-batch134", "probe-batch135")
s = s.replace("#define PAGE_CORE_FRESH    1373ULL", "#define PAGE_CORE_FRESH    1374ULL")
s = s.replace("#define CHROME_CORE_FRESH  1275ULL", "#define CHROME_CORE_FRESH  1276ULL")
s = s.replace("(page 2648 = 1373+1275, chrome 1275", "(page 2650 = 1374+1276, chrome 1276")
s = s.replace("2648/1275", "2650/1276")
s = s.replace("2648 = 1373+1275", "2650 = 1374+1276")
s = s.replace("page 1373", "page 1374").replace("chrome 1275", "chrome 1276")
# catch-all remaining 1373/1275/2648 in comments about cores
s = s.replace("1373", "1374").replace("1275", "1276").replace("2648", "2650")
assert "1373" not in s and "1275" not in s and "2648" not in s

# --- macro: mark 256 predecessor, add 257 ---
s = s.replace(
"""// Batch-134 unfailed-image record count (failed == 0).
#define DOC_IMAGE_UNFAILED_COUNT 256u""",
"""// Batch-134 unfailed-image record count (failed == 0).
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_COUNT 256u

// Batch-135 unfailed-image natural bytes (failed == 0).
#define DOC_IMAGE_UNFAILED_NAT_BYTES 257u""")

pathlib.Path("judges/multidoc/unfailednb_route_doc_test.c").write_text(s)
print("base written", len(s))
