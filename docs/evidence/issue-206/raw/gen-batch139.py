#!/usr/bin/env python3
"""Batch-139 step 1: base judge from unfailednatc (op260) judge.
- fixtures: unfailednatc -> unfailedbothc (probe titles page-unfailedbothc etc.), srcs *261.png
- cores pinned from probe-batch139.log: page 1378, chrome 1280, fused 2658 (probe139 rename changed title length by +2 per doc).
- macro: add DOC_IMAGE_UNFAILED_BOTH_COUNT 261u after 260.
"""
import pathlib, re
src = pathlib.Path("judges/multidoc/unfailednatc_route_doc_test.c").read_text()
s = src
s = s.replace("unfailednatc_route_doc_test.c", "unfailedbothc_route_doc_test.c")
s = s.replace("page-unfailednatc", "page-unfailedbothc")
s = s.replace("chrome-unfailednatc", "chrome-unfailedbothc")
s = s.replace("page260.png", "page261.png").replace("page2-260.png", "page2-261.png").replace("chrome260.png", "chrome261.png")
s = s.replace("probe-batch138.c/.log", "probe-batch139.c/.log").replace("probe-batch138", "probe-batch139")
s = s.replace("PAGE_CORE_FRESH    1376ULL", "PAGE_CORE_FRESH    1378ULL")
s = s.replace("CHROME_CORE_FRESH  1278ULL", "CHROME_CORE_FRESH  1280ULL")
s = s.replace("page core 1376, chrome core 1278, fused\n// op 19 under page selection 2654 = 1376+1278, chrome 1278.",
              "page core 1378, chrome core 1280, fused\n// op 19 under page selection 2658 = 1378+1280, chrome 1280.")
s = s.replace("(page core op 208 == 1376, chrome == 1278, fused\n//     2654/1278)", "(page core op 208 == 1378, chrome == 1280, fused\n//     2658/1280)")
assert "1378ULL" in s and "1280ULL" in s
old = """// Batch-138 unfailed-image natural count (failed == 0 at natural dims).
#define DOC_IMAGE_UNFAILED_NAT_COUNT 260u"""
assert old in s
s = s.replace(old, old + """

// Batch-138 unfailed-image natural count (failed == 0 at natural dims).
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u""")
# mark 260 as pinned predecessor in this judge (mirror 257/258 pattern)
s = s.replace("#define DOC_IMAGE_UNFAILED_NAT_COUNT 260u", "#define DOC_IMAGE_UNFAILED_NAT_COUNT 260u\n// (pinned predecessor in this judge).", 1)
pathlib.Path("judges/multidoc/unfailedbothc_route_doc_test.c").write_text(s)
print("base written", len(s))
