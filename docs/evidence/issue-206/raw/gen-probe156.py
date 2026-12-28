#!/usr/bin/env python3
"""Batch156 probe generation (derived from probe-batch155.c).

Probe switches protagonist 277 -> 278 and adds columns 240/245/266/269/273
to carry the predicted op278 figures; keeps 275/276/277 pinned.
Titles unfailedidbothcntb -> unfailedidnatdecb (same length 17).
Srcs 277 -> 278 (same length). Fresh cores measured by running this
probe (expected unchanged 1382/1284 fused 2666, same-length titles).
Predicted op278 = decoded bytes of records with failed == 0 &&
img_id != 0 && nat_w != 0 && nat_h != 0 && (NO dec term) (complement
twin of failed_id_natural_decoded_image_bytes op 240; decoded-charge
twin of unfailed_id_natural_natural_image_bytes op 274;
partition op278+op240==op245 on EVERY stamp; pre-fix fallthrough 0).
Also prints op278 csv per stage (278-page/278-chrome) for the judge gen.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch155.c").read_text()
s = src
s = s.replace("unfailedidbothcntb", "unfailedidnatdecb")
s = s.replace("page277.png", "page278.png").replace("page2-277.png", "page2-278.png").replace("chrome277.png", "chrome278.png")
s = s.replace("probe-batch155.c -- unfailed-img_id+both-dims-gated-count discriminator (batch 155)",
              "probe-batch156.c -- unfailed-img_id+natural-gated-decoded-bytes discriminator (batch 156)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 240/245/266/269/273/274/275/276/277/278 answer?
// Predicted op278 = decoded bytes of records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && (NO dec term) (complement twin of
// failed_id_natural_decoded_image_bytes op 240; decoded-charge twin of
// unfailed_id_natural_natural_image_bytes op 274; partition op278+op240==op245 on EVERY stamp):
// fresh (278 0, 240 0, 245 0); idx0 adopted img7 nat20x10 dec5x8 (278 160, 240 0, 245 160);
// idx1 failed img9 nat5x5 dec3x7 (278 160, 240 84, 245 244);
// img0 failed nat9x1 dec2x3 (278 160, 240 0, 245 160 -- partition HOLDS 160+0==160: the img_id-0 failed record weighs 0 decoded bytes under op245 too);
// nat0x5 failed img4 (278 160, 240 0, 245 160 -- nat-zero falls both sums alike, partition holds);
// nat5x0 failed img4 (278 160, 240 0, 245 160);
// dec0x9 failed img4 (278 160, 240 0, 245 160 -- dec-zero charges a zero term in both, NO dec term);
// dec3x0 failed img4 (278 160, 240 0, 245 160);\n// idx0 restamped failed (278 0, 240 160, 245 160 -- idx1 behind dec_h 0 charges a zero term, NO dec term);\n// chrome failed img11 nat4x4 dec2x6 (278 0, 240 48, 245 48);\n// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.\n"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch154 (titles/srcs renumbered 155/277); op227/253 columns added.",
              "// Same stamps as probe-batch155 (titles/srcs renumbered 156/278); op240/245/266/269/273 columns added.")
# protagonist column: rename 277? -> 278? and repoint to op278
s = s.replace("277?=%llu", "278?=%llu")
s = s.replace("hokka_doc_state_op(277,DOC_PAGE,0,0,0)", "hokka_doc_state_op(278,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(277,DOC_CHROME,0,0,0)", "hokka_doc_state_op(278,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(277,9u,0,0,0)", "hokka_doc_state_op(278,9u,0,0,0)")
s = s.replace('printf("unknown op277=%llu\\n",', 'printf("unknown op278=%llu\\n",')
# add op245 + op269 columns after 240 in show() format+args (page and chrome)
s = s.replace("240=%llu 247=%llu", "240=%llu 245=%llu 269=%llu 247=%llu")
# wire args: insert after each "(240,COMMON)" arg; do it for both PAGE and CHROME lines
s = s.replace("hokka_doc_state_op(240,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),",
              "hokka_doc_state_op(240,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(245,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(269,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),")
s = s.replace("hokka_doc_state_op(240,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),",
              "hokka_doc_state_op(240,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(245,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(269,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),")
# old block literal newlines: the \\n inside block were literal; fix double-escaped lines
s = s.replace(");\n// idx0 restamped", ");\n// idx0 restamped")
# capstone: repoint to 278 with 240/245 pins
idx = s.index('printf("capstone op277')
tail = s[idx:]
tail = tail.replace('printf("capstone op277 page=%llu chrome=%llu op227 page=%llu chrome=%llu op253 page=%llu chrome=%llu',
                    'printf("capstone op278 page=%llu chrome=%llu op240 page=%llu chrome=%llu op245 page=%llu chrome=%llu', 1)
tail = tail.replace("hokka_doc_state_op(277,DOC_PAGE,0,0,0)", "hokka_doc_state_op(278,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(277,DOC_CHROME,0,0,0)", "hokka_doc_state_op(278,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(227,DOC_PAGE,0,0,0)", "hokka_doc_state_op(240,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(227,DOC_CHROME,0,0,0)", "hokka_doc_state_op(240,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(253,DOC_PAGE,0,0,0)", "hokka_doc_state_op(245,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(253,DOC_CHROME,0,0,0)", "hokka_doc_state_op(245,DOC_CHROME,0,0,0)", 1)
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch156.c").write_text(s)
print("probe len", len(s), "278?=", s.count("278?="), "(278,", s.count("(278,"), "stale titles", s.count("unfailedidbothcntb"), "277?=", s.count("277?="))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe155.py").read_text()
r = r.replace("probe-batch155.c", "probe-batch156.c").replace("probe155_bin", "probe156_bin")
r = r.replace("probe-batch155.log", "probe-batch156.log")
r = r.replace("op277 is expected to answer 0 pre-fix (fallthrough);\nop227/op253 pins carry the predicted op277 figures",
              "op278 is expected to answer 0 pre-fix (fallthrough);\nop240/op245 pins carry the predicted op278 figures")
pathlib.Path("docs/evidence/issue-206/raw/run-probe156.py").write_text(r)
print("run-probe156 ok, 278 refs:", r.count("278"), "stale155:", r.count("probe-batch155"), "log156:", r.count("probe-batch156.log"))
