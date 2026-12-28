#!/usr/bin/env python3
"""Batch162 probe: derive probe-batch162.c from probe-batch161.c.
- titles totalnatdecb -> totalimgcntb, page283.png->page284.png etc
- op283 column kept as predecessor pin; op284 column added
- show() gains 284?= column; capstone gains op284; unknown op284.
Predicted: fresh 2/1; idx0 2; idx1 failed 2; img0 2; nat0x5 2; nat5x0 2;
dec0x9 2; dec3x0 2; restamp-failed 2; chrome page2/chrome1; OOR no move;
reset 0/1; reload 2/1. Partition op256+op211==op284==op5 EVERY stamp.
"""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/probe-batch161.c")
s = p.read_text()
s = s.replace("probe-batch161.c", "probe-batch162.c")
s = s.replace("batch 161)", "batch 162)")
s = s.replace("batch161", "batch162")
s = s.replace("totalnatdecb", "totalimgcntb")
s = s.replace("page283.png", "page284.png").replace("page2-283.png", "page2-284.png").replace("chrome283.png", "chrome284.png")
s = s.replace("probe161_bin", "probe162_bin")
# show() format: append 284?= column after 283?=
s = s.replace("283?=%llu\\n\"", "283?=%llu 284?=%llu\\n\"")
s = s.replace("(unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(284,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(284,DOC_CHROME,0,0,0));")
# unknown + capstone
s = s.replace('printf("unknown op283=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(283,9u,0,0,0));',
              'printf("unknown op284=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(284,9u,0,0,0));')
s = s.replace('printf("capstone op283 page=%llu chrome=%llu',
              'printf("capstone op284 page=%llu chrome=%llu op283 page=%llu chrome=%llu')
old_caps = """    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),"""
new_caps = """    (unsigned long long)hokka_doc_state_op(284,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(284,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),"""
assert s.count(old_caps) == 1, s.count(old_caps)
s = s.replace(old_caps, new_caps)
# header comment: prepend batch162 prediction block
s = s.replace("// probe-batch162.c -- total-natural-gated-decoded-bytes discriminator (batch 162)",
"""// probe-batch162.c -- total-image-count discriminator (batch 162)
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 211/243/251/252/253/256/283/284 answer?
// Predicted op284 = record count of every image record
// (ANY failed, ANY img_id, NO nat/dec terms -- the ungated count twin of
// unfailed_image_count op 256 / failed_image_count op 211;
// count twin of total_natural_image_bytes op 249; parent op5 is the raw len,
// so partition op256+op211==op284==op5 holds on EVERY stamp):
// fresh (284 2, 256 2, 211 0); idx0 adopted img7 nat20x10 dec5x8 (284 2, 256 2, 211 0);
// idx1 failed img9 nat5x5 dec3x7 (284 2, 256 1, 211 1);
// img0 failed nat9x1 dec2x3 (284 2, 256 1, 211 1 -- partition 284==256+211 holds);
// nat0x5 failed img4 dec3x7 (284 2, 256 1, 211 1 -- no gate drops idx1);
// nat5x0 failed img4 (284 2, 256 1, 211 1);
// dec0x9 failed img4 nat5x5 (284 2, 256 1, 211 1 -- no gate drops idx1);
// dec3x0 failed img4 (284 2, 256 1, 211 1);
// idx0 restamp failed img7 nat20x10 dec5x8 (284 2, 256 0, 211 2 -- idx1 behind dec_h 0 still counted here);
// chrome failed img11 nat4x4 dec2x6 (284 1);
// OOR no move; after page reset (0,1); after page reload (2,1) with op256 back to 2/1.
// Same stamps as probe-batch161 (titles/srcs renumbered 162/284); op284 column added, 283 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4""")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch162.c").write_text(s)
print("wrote probe-batch162.c len", len(s), "284?= cols:", s.count("284?="))
