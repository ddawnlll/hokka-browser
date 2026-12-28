#!/usr/bin/env python3
"""Batch145 probe generation: clone probe144, add ops 241/242/249/267 to show()."""
import pathlib
old = pathlib.Path("docs/evidence/issue-206/raw/probe-batch144.c").read_text()
s = old
s = s.replace("probe-batch144.c", "probe-batch145.c")
s = s.replace("probe-batch144.log", "probe-batch145.log")
s = s.replace("unfailednatdecb", "unfailednatnatb")
s = s.replace("page266.png", "page267.png").replace("page2-266.png", "page2-267.png").replace("chrome266.png", "chrome267.png")
s = s.replace("266?=%llu", "266=%llu 267?=%llu")
# PAGE args: after op266 arg insert 267 arg
s = s.replace(
    "(unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0));",
    "(unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0));")
s = s.replace(
    "(unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0));",
    "(unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0));")
s = s.replace('printf("unknown op266=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(266,9u,0,0,0));',
              'printf("unknown op267=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(267,9u,0,0,0));')
# Add 241/242/249 columns: insert before 266=%llu in both format strings
s = s.replace("266=%llu 267?=%llu", "241=%llu 242=%llu 266=%llu 267?=%llu")
# PAGE: after 266 arg (now first of pair) — need 241,242 before 266. Easier: insert args before 266 arg.
s = s.replace("(unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0));")
s = s.replace("(unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0));",
              "(unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0));")
# capstone: prepend op267/op241/op249
s = s.replace('printf("capstone op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),',
              'printf("capstone op267 page=%llu chrome=%llu op241 page=%llu chrome=%llu op249 page=%llu chrome=%llu op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),')
pathlib.Path("docs/evidence/issue-206/raw/probe-batch145.c").write_text(s)
print("len", len(s), "267?", s.count("267?=%llu"), "241col", s.count("241=%llu"))
hdr = ("// probe-batch145.c -- unfailed-natural-gated-natural-bytes discriminator (batch 145)\n"
"// Predicted op267 = sum nat_w*nat_h*4 over failed==0 && nat_w != 0 && nat_h != 0\n"
"// (NO img_id term, NO dec-nonzero terms -- complement twin of\n"
"// failed_natural_natural_image_bytes op 241; natural-gated charge twin of\n"
"// unfailed_natural_image_count op 260):\n"
"// fresh (0,0, 241 0, 249 0); idx0 adopted img7 nat20x10 dec5x8 (267 800, 241 0, 242 0, 249 800);\n"
"// idx1 failed img9 nat5x5 dec3x7 (267 800, 241 100, 242 100, 249 900, partition 800+100==900);\n"
"// img0 failed nat9x1 dec2x3 (267 800, 241 36, 242 0, 249 836; img sep 241=36 vs 242=0);\n"
"// nat0x5/nat5x0 failed (267 800, 241 0, 249 800 == 267 -- zero-term denial, no partition loss);\n"
"// dec0x9/dec3x0 failed (267 800, 241 100, 249 900);\n"
"// idx0 restamp failed (267 0, 241 900, 242 900, 249 900);\n"
"// chrome failed img11 nat4x4 dec2x6 (267 0, 241 64, 242 64, 249 64);\n"
"// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.\n"
"// Same stamps as probe-batch144 (titles/srcs renumbered 145/267); op266/257/262 columns retained.\n")
s2 = pathlib.Path("docs/evidence/issue-206/raw/probe-batch145.c").read_text()
if not s2.startswith("// probe-batch145"):
    pathlib.Path("docs/evidence/issue-206/raw/probe-batch145.c").write_text(hdr + s2)
    print("hdr prepended")
