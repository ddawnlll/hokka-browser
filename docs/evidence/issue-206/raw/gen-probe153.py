#!/usr/bin/env python3
"""Batch153 probe generation (derived from probe-batch152.c).

Probe switches protagonist 274 -> 275 and twin/parent columns
242/244 -> 228/230; keeps 262 (ungated twin) and other pins.
Titles unfailedidnatnatb -> unfailedidbothnatb (same length 17).
Fresh cores measured by running this probe (expected unchanged
1381/1283 fused 2664, same-length titles/srcs 274->275)."""
import pathlib
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch152.c").read_text()
s = src
s = s.replace("page-unfailedidnatnatb", "page-unfailedidbothnatb")
s = s.replace("chrome-unfailedidnatnatb", "chrome-unfailedidbothnatb")
s = s.replace("page274.png", "page275.png").replace("page2-274.png", "page2-275.png").replace("chrome274.png", "chrome275.png")
# Header first lines
s = s.replace("probe-batch152.c -- unfailed-img_id+natural-gated-natural-bytes discriminator (batch 152)",
              "probe-batch153.c -- unfailed-img_id+both-dims-gated-natural-bytes discriminator (batch 153)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 228/230/262/274/275 answer?
// Predicted op275 = sum of nat_w*nat_h*4 over records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && dec_w != 0 && dec_h != 0 (complement twin of
// failed_id_nat_dec_natural_image_bytes op 228; both-dims twin of
// batch-152 op 274; partition op275+op228==op230 on EVERY stamp):
// fresh (275 0, 228 0, 230 0); idx0 adopted img7 nat20x10 dec5x8 (275 800, 228 0, 230 800);
// idx1 failed img9 nat5x5 dec3x7 (275 800, 228 100, 230 900);
// img0 failed nat9x1 dec2x3 (275 800, 228 0, 230 800 -- partition holds, NO denial: both sums fall alike);
// nat0x5 failed img4 (275 800, 228 0, 230 800 -- nat-zero falls both sums, partition holds);
// nat5x0 failed img4 (275 800, 228 0, 230 800);
// dec0x9 failed img4 (275 800, 228 0, 230 800 -- dec-zero falls BOTH sums, unlike op274 which stands at 800 beside op242 100/op244 900);
// dec3x0 failed img4 (275 800, 228 0, 230 800);
// idx0 restamped failed (275 0, 228 800, 230 800 -- idx0 counts, idx1 behind dec_h 0 falls both sums);
// chrome failed img11 nat4x4 dec2x6 (275 0, 228 64, 230 64);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch151 (titles/srcs renumbered 152/274); op242/244 columns added.",
              "// Same stamps as probe-batch152 (titles/srcs renumbered 153/275); op228/230 columns added.")
# protagonist 274 -> 275 in show() and tail
s = s.replace("274?=%llu", "275?=%llu")
s = s.replace("hokka_doc_state_op(274,DOC_PAGE,0,0,0)", "hokka_doc_state_op(275,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(274,DOC_CHROME,0,0,0)", "hokka_doc_state_op(275,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(274,9u,0,0,0)", "hokka_doc_state_op(275,9u,0,0,0)")
s = s.replace('printf("unknown op274=%llu\\n",', 'printf("unknown op275=%llu\\n",')
# tail capstone: relabel + swap 242->228, 244(second occurrence in capstone is parent 244; but show() already uses 242/244 columns - keep show columns as 242/244 pins AND add 228/230? Simpler: in tail only, map capstone op242->op228, capstone op244->op230)
idx = s.index('printf("capstone op274')
tail = s[idx:]
tail = tail.replace('printf("capstone op274 page=%llu chrome=%llu op242 page=%llu chrome=%llu op244 page=%llu chrome=%llu',
                    'printf("capstone op275 page=%llu chrome=%llu op228 page=%llu chrome=%llu op230 page=%llu chrome=%llu')
# order in tail args after op275 pair: 242 pair, 244 pair, 267 pair, ... Replace first 242 pair and first 244 pair in tail args
tail = tail.replace("hokka_doc_state_op(242,DOC_PAGE,0,0,0)", "hokka_doc_state_op(228,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(242,DOC_CHROME,0,0,0)", "hokka_doc_state_op(228,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(244,DOC_PAGE,0,0,0)", "hokka_doc_state_op(230,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(244,DOC_CHROME,0,0,0)", "hokka_doc_state_op(230,DOC_CHROME,0,0,0)", 1)
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch153.c").write_text(s)
print("probe len", len(s), "275?=", s.count("275?="), "(275,", s.count("(275,"), "stale titles", s.count("unfailedidnatnatb"), "274?=", s.count("274?="))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe152.py").read_text()
r = r.replace("probe-batch152", "probe-batch153").replace("probe152_bin", "probe153_bin")
r = r.replace('"""Compile+run probe-batch153.c against the current (pre-fix) core and\nsave the log. op273 is expected to answer 0 pre-fix (fallthrough);\nop239/op248 pins carry the predicted op273 figures via the partition.\n"""',
              '"""Compile+run probe-batch153.c against the current (pre-fix) core and\nsave the log. op275 is expected to answer 0 pre-fix (fallthrough);\nop228/op230 pins carry the predicted op275 figures via the partition.\n"""')
pathlib.Path("docs/evidence/issue-206/raw/run-probe153.py").write_text(r)
print("run-probe153 ok, 275 refs:", r.count("275"), "stale274:", r.count("probe-batch152"))
