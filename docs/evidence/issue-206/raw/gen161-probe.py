#!/usr/bin/env python3
"""Batch161 probe: derive probe-batch161.c from probe-batch160.c:
- titles totalnatnatb -> totalnatdecb, page282.png->page283.png etc
- op282 column kept as predecessor pin; op283 column added
- show() gains 283?= column; capstone gains op283; unknown op283.
Predicted: fresh 0/0; idx0 160; idx1 failed 244; img0 184; nat0x5 160; nat5x0 160;
dec0x9 160 (zero term -- nat gate holds idx1, dec separation vs op282 at 900);
dec3x0 160; restamp-failed 160; chrome 48; OOR no move;
reset 0/48; reload 0/48. Partition op266+op237==op283 EVERY stamp.
"""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/probe-batch160.c")
s = p.read_text()
s = s.replace("probe-batch160.c", "probe-batch161.c")
s = s.replace("batch 160)", "batch 161)")
s = s.replace("batch160", "batch161")
s = s.replace("totalnatnatb", "totalnatdecb")
s = s.replace("page282.png", "page283.png").replace("page2-282.png", "page2-283.png").replace("chrome282.png", "chrome283.png")
s = s.replace("probe160_bin", "probe161_bin")
# show() format: append 283?= column after 282?=
s = s.replace("282?=%llu\\n\"", "282?=%llu 283?=%llu\\n\"")
s = s.replace("(unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0));")
# unknown + capstone
s = s.replace('printf("unknown op282=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(282,9u,0,0,0));',
              'printf("unknown op283=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(283,9u,0,0,0));')
s = s.replace('printf("capstone op282 page=%llu chrome=%llu',
              'printf("capstone op283 page=%llu chrome=%llu op282 page=%llu chrome=%llu')
old_caps = """    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),"""
new_caps = """    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),"""
assert s.count(old_caps) == 1, s.count(old_caps)
s = s.replace(old_caps, new_caps)
# header comment: prepend batch161 prediction block
s = s.replace("// probe-batch161.c -- total-natural-gated-natural-bytes discriminator (batch 161)",
"""// probe-batch161.c -- total-natural-gated-decoded-bytes discriminator (batch 161)
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 237/250/252/255/266/281/282/283 answer?
// Predicted op283 = decoded bytes of records with nat_w != 0 && nat_h != 0
// (ANY failed, ANY img_id, NO dec-nonzero terms) (ungated twin of
// unfailed_natural_decoded_image_bytes op 266 / failed_natural_decoded_image_bytes op 237;
// dec-charge twin of total_natural_natural op 282; parent op250 ungated, op255 both-gated):
// fresh (283 0, 266 0, 237 0); idx0 adopted img7 nat20x10 dec5x8 (283 160, 266 160, 237 0);
// idx1 failed img9 nat5x5 dec3x7 (283 244, 266 160, 237 84);
// img0 failed nat9x1 dec2x3 (283 184, 266 160, 237 24 -- partition 283==266+237 holds);
// nat0x5 failed img4 dec3x7 (283 160, 266 160, 237 0 -- nat gate drops idx1);
// nat5x0 failed img4 (283 160, 266 160, 237 0);
// dec0x9 failed img4 nat5x5 (283 160, 266 160, 237 0 -- nat gate holds idx1 at zero term, dec separation vs op282 at 900);
// dec3x0 failed img4 (283 160, 266 160, 237 0);
// idx0 restamp failed img7 nat20x10 dec5x8 (283 160, 266 0, 237 160 -- idx1 behind dec_h 0 at zero term here);
// chrome failed img11 nat4x4 dec2x6 (283 48);
// OOR no move; after page reset (0,48); after page reload (0,48) with op256 back to 2/1.
// Same stamps as probe-batch160 (titles/srcs renumbered 161/283); op283 column added, 282 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4""")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch161.c").write_text(s)
print("wrote probe-batch161.c len", len(s), "283?= cols:", s.count("283?="))
