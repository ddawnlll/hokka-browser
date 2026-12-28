#!/usr/bin/env python3
"""Batch160 probe: derive probe-batch160.c from probe-batch159.c:
- titles totaldecdecb -> totalnatnatb, page281.png->page282.png etc
- op281 column -> op282 predicted (nat-gated natural), op282 column added, 281 kept
- show() gains 282?= column; capstone gains op282; unknown op282.
Predicted: fresh 0/0; idx0 800; idx1 failed 900; img0 836; nat0x5 800; nat5x0 800;
dec0x9 900 (nat gate holds idx1 -- dec separation vs op280 at 800);
dec3x0 900; restamp-failed 900; chrome 64; OOR no move;
reset 0/64; reload 0/64. Partition op267+op241==op282 EVERY stamp.
"""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/probe-batch159.c")
s = p.read_text()
s = s.replace("probe-batch159.c", "probe-batch160.c")
s = s.replace("batch 159)", "batch 160)")
s = s.replace("batch159", "batch160")
s = s.replace("totaldecdecb", "totalnatnatb")
s = s.replace("page281.png", "page282.png").replace("page2-281.png", "page2-282.png").replace("chrome281.png", "chrome282.png")
s = s.replace("probe159_bin", "probe160_bin")
# show() format: append 282?= column after 281?=
s = s.replace("281?=%llu\\n\"", "281?=%llu 282?=%llu\\n\"")
# page args: after op281 page arg add op282 arg (first occurrence in page printf arg list)
# The arg lists end with ...hokka_doc_state_op(281,DOC_PAGE,0,0,0)); -- add , op282 line
s = s.replace("(unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0));")
# unknown + capstone
s = s.replace('printf("unknown op281=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(281,9u,0,0,0));',
              'printf("unknown op282=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(282,9u,0,0,0));')
s = s.replace('printf("capstone op281 page=%llu chrome=%llu',
              'printf("capstone op282 page=%llu chrome=%llu op281 page=%llu chrome=%llu')
# capstone args: insert op282 page/chrome before op281 page/chrome args
old_caps = """    (unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0),"""
new_caps = """    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0),"""
assert s.count(old_caps) == 1, s.count(old_caps)
s = s.replace(old_caps, new_caps)
# header comment: prepend batch160 prediction block after line 1 title
s = s.replace("// probe-batch160.c -- total-decoded-gated-decoded-bytes discriminator (batch 160)",
"""// probe-batch160.c -- total-natural-gated-natural-bytes discriminator (batch 160)
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 241/249/252/254/267/280/281/282 answer?
// Predicted op282 = natural bytes of records with nat_w != 0 && nat_h != 0
// (ANY failed, ANY img_id, NO dec-nonzero terms) (ungated twin of
// unfailed_natural_natural_image_bytes op 267 / failed_natural_natural_image_bytes op 241;
// nat-charge twin of total_decoded_natural op 280; parent op249 ungated, op254 both-gated):
// fresh (282 0, 267 0, 241 0); idx0 adopted img7 nat20x10 dec5x8 (282 800, 267 800, 241 0);
// idx1 failed img9 nat5x5 dec3x7 (282 900, 267 800, 241 100);
// img0 failed nat9x1 dec2x3 (282 836, 267 800, 241 36 -- partition 282==267+241 holds);
// nat0x5 failed img4 dec3x7 (282 800, 267 800, 241 0 -- nat gate drops idx1);
// nat5x0 failed img4 (282 800, 267 800, 241 0);
// dec0x9 failed img4 nat5x5 (282 900, 267 800, 241 100 -- nat gate holds idx1, dec separation vs op280 at 800);
// dec3x0 failed img4 (282 900, 267 800, 241 100);
// idx0 restamp failed img7 nat20x10 dec5x8 (282 900, 267 0, 241 900 -- idx1 behind dec_h 0 still counted here);
// chrome failed img11 nat4x4 dec2x6 (282 64);
// OOR no move; after page reset (0,64); after page reload (0,64) with op256 back to 2/1.
// Same stamps as probe-batch159 (titles/srcs renumbered 160/282); op282 column added, 281 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4""")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch160.c").write_text(s)
print("wrote probe-batch160.c len", len(s), "282?= cols:", s.count("282?="))
