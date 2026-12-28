#!/usr/bin/env python3
"""Batch154 probe generation (derived from probe-batch153.c).

Probe switches protagonist 275 -> 276 and twin/parent columns
228/230 -> 229/231; keeps 263 (ungated twin) and other pins.
Titles unfailedidbothnatb -> unfailedidbothdecb (same length 17).
Fresh cores measured by running this probe (expected unchanged
1382/1284 fused 2666, same-length titles/srcs 275->276)."""
import pathlib
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch153.c").read_text()
s = src
s = s.replace("page-unfailedidbothnatb", "page-unfailedidbothdecb")
s = s.replace("chrome-unfailedidbothnatb", "chrome-unfailedidbothdecb")
s = s.replace("page275.png", "page276.png").replace("page2-275.png", "page2-276.png").replace("chrome275.png", "chrome276.png")
s = s.replace("probe-batch153.c -- unfailed-img_id+both-dims-gated-natural-bytes discriminator (batch 153)",
              "probe-batch154.c -- unfailed-img_id+both-dims-gated-decoded-bytes discriminator (batch 154)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 229/231/263/275/276 answer?
// Predicted op276 = sum of dec_w*dec_h*4 over records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && dec_w != 0 && dec_h != 0 (complement twin of
// failed_id_nat_dec_decoded_image_bytes op 229; both-dims twin of
// batch-153 op 275 on the charge; partition op276+op229==op231 on EVERY stamp):
// fresh (276 0, 229 0, 231 0); idx0 adopted img7 nat20x10 dec5x8 (276 160, 229 0, 231 160);
// idx1 failed img9 nat5x5 dec3x7 (276 160, 229 84, 231 244);
// img0 failed nat9x1 dec2x3 (276 160, 229 0, 231 160 -- partition holds, NO denial: both sums fall alike);
// nat0x5 failed img4 (276 160, 229 0, 231 160 -- nat-zero falls both sums, partition holds);
// nat5x0 failed img4 (276 160, 229 0, 231 160);
// dec0x9 failed img4 (276 160, 229 0, 231 160 -- dec-zero falls BOTH sums, unlike op275 which stands at 800 beside op228 0/op230 800);
// dec3x0 failed img4 (276 160, 229 0, 231 160);
// idx0 restamped failed (276 0, 229 160, 231 160 -- idx0 counts, idx1 behind dec_h 0 falls both sums);
// chrome failed img11 nat4x4 dec2x6 (276 0, 229 48, 231 48);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch152 (titles/srcs renumbered 153/275); op228/230 columns added.",
              "// Same stamps as probe-batch153 (titles/srcs renumbered 154/276); op229/231 columns added.")
s = s.replace("275?=%llu", "276?=%llu")
s = s.replace("hokka_doc_state_op(275,DOC_PAGE,0,0,0)", "hokka_doc_state_op(276,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(275,DOC_CHROME,0,0,0)", "hokka_doc_state_op(276,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(275,9u,0,0,0)", "hokka_doc_state_op(276,9u,0,0,0)")
s = s.replace('printf("unknown op275=%llu\\n",', 'printf("unknown op276=%llu\\n",')
idx = s.index('printf("capstone op275')
tail = s[idx:]
tail = tail.replace('printf("capstone op275 page=%llu chrome=%llu op228 page=%llu chrome=%llu op230 page=%llu chrome=%llu',
                    'printf("capstone op276 page=%llu chrome=%llu op229 page=%llu chrome=%llu op231 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(228,DOC_PAGE,0,0,0)", "hokka_doc_state_op(229,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(228,DOC_CHROME,0,0,0)", "hokka_doc_state_op(229,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(230,DOC_PAGE,0,0,0)", "hokka_doc_state_op(231,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(230,DOC_CHROME,0,0,0)", "hokka_doc_state_op(231,DOC_CHROME,0,0,0)", 1)
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch154.c").write_text(s)
print("probe len", len(s), "276?=", s.count("276?="), "(276,", s.count("(276,"), "stale titles", s.count("unfailedidbothnatb"), "275?=", s.count("275?="))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe153.py").read_text()
r = r.replace("probe-batch153.c", "probe-batch154.c").replace("probe153_bin", "probe154_bin")
r = r.replace("probe-batch153.log", "probe-batch154.log")
r = r.replace("op275 is expected to answer 0 pre-fix (fallthrough);\nop228/op230 pins carry the predicted op275 figures",
              "op276 is expected to answer 0 pre-fix (fallthrough);\nop229/op231 pins carry the predicted op276 figures")
pathlib.Path("docs/evidence/issue-206/raw/run-probe154.py").write_text(r)
print("run-probe154 ok, 276 refs:", r.count("276"), "stale153:", r.count("probe-batch153"), "log154:", r.count("probe-batch154.log"))
