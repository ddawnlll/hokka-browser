#!/usr/bin/env python3
"""Batch144 probe generation: clone probe143, add ops 237/240/250/266 to show()."""
import pathlib
old = pathlib.Path("docs/evidence/issue-206/raw/probe-batch143.c").read_text()
s = old
s = s.replace("probe-batch143.c", "probe-batch144.c")
s = s.replace("probe-batch143.log", "probe-batch144.log")
s = s.replace("unfaileddecdedb", "unfailednatdecb")
s = s.replace("page265.png", "page266.png").replace("page2-265.png", "page2-266.png").replace("chrome265.png", "chrome266.png")
# add 237,240,250,266 columns: insert after 236=%llu segment in both format strings
s = s.replace("236=%llu 247=%llu 248=%llu 265?=%llu",
              "236=%llu 237=%llu 240=%llu 247=%llu 248=%llu 250=%llu 265=%llu 266?=%llu")
# PAGE args: after op248 arg insert 250,265 args then 266; and 237,240 after 236 arg
s = s.replace("(unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(240,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(240,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0));")
s = s.replace('printf("unknown op265=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(265,9u,0,0,0));',
              'printf("unknown op266=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(266,9u,0,0,0));')
# capstone: prepend op266/op237/op250
s = s.replace('printf("capstone op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),',
              'printf("capstone op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),')
pathlib.Path("docs/evidence/issue-206/raw/probe-batch144.c").write_text(s)
print("len", len(s), "266?", s.count("266?=%llu"), "237col", s.count("237=%llu"))
hdr = ("// probe-batch144.c -- unfailed-natural-gated-decoded-bytes discriminator (batch 144)\n"
"// Predicted op266 = sum dec_w*dec_h*4 over failed==0 && nat_w != 0 && nat_h != 0\n"
"// (NO img_id term, NO dec-nonzero terms -- complement twin of\n"
"// failed_natural_decoded_image_bytes op 237; natural-gated charge twin of\n"
"// unfailed_natural_image_count op 260):\n"
"// fresh (0,0, 237 0, 250 0); idx0 adopted img7 nat20x10 dec5x8 (266 160, 237 0, 240 0, 250 160);\n"
"// idx1 failed img9 nat5x5 dec3x7 (266 160, 237 84, 240 84, 250 244, partition 160+84==244);\n"
"// img0 failed nat9x1 dec2x3 (266 160, 237 24, 240 0, 250 184; img separation 237 pinned 24 vs 240 0);\n"
"// nat0x5/nat5x0 failed (266 160, 237 0, 250 244 -- partition 160+0=160 DENIED vs 250, the nat-gate pin;\n"
"// contrast op265+op236==244==250 at same stamps);\n"
"// dec0x9/dec3x0 failed (266 160, 237 0 via zero dec charge, 250 160);\n"
"// idx0 restamp failed (266 0, 237 160, 240 160, 250 160);\n"
"// chrome failed img11 nat4x4 dec2x6 (266 0, 237 48, 240 48, 250 48);\n"
"// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.\n"
"// Same stamps as probe-batch143 (titles/srcs renumbered 144/266): op265 column retained as\n"
"// pinned predecessor / overlap twin (identical figures on every stamp here -- the unfailed\n"
"// record stands at both dims until restamped failed; separated jointly by the op237/op250\n"
"// pins at the nat-zero stamps).\n")
s2 = pathlib.Path("docs/evidence/issue-206/raw/probe-batch144.c").read_text()
if not s2.startswith("// probe-batch144"):
    pathlib.Path("docs/evidence/issue-206/raw/probe-batch144.c").write_text(hdr + s2)
    print("hdr prepended")
