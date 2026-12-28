#!/usr/bin/env python3
"""Batch146 probe generation: clone probe145, add ops 225/244/268 to show().
Predicted op268 = sum nat_w*nat_h*4 over failed==0 && img_id!=0 (NO other
term) -- complement twin of op225 (failed img_id-gated nat bytes):
fresh 0/0; idx0 adopted img7 nat20x10 dec5x8 (268 800, 225 0, 244 800);
idx1 failed img9 nat5x5 dec3x7 (268 800, 225 100, 244 900, part 800+100==900);
img0 failed (268 800, 225 0, 244 800 -- partition holds, NO denial:
img_id-0 failed record weighs 0 under 244 too);
nat0x5/nat5x0 failed img4 (268 800, 225 0, 244 800);
dec0x9/dec3x0 failed img4 (268 800, 225 100, 244 900);
idx0 restamp failed img7 (268 0, 225 800, 244 900);
chrome failed img11 nat4x4 dec2x6 (268 0, 225 64, 244 64).
268? pre-fix expected 0 everywhere (fallthrough)."""
import pathlib
old = pathlib.Path("docs/evidence/issue-206/raw/probe-batch145.c").read_text()
s = old
s = s.replace("probe-batch145.c", "probe-batch146.c").replace("probe-batch145.log", "probe-batch146.log")
s = s.replace("unfailednatnatb", "unfailedidnatb")
s = s.replace("page267.png", "page268.png").replace("page2-267.png", "page2-268.png").replace("chrome267.png", "chrome268.png")
s = s.replace("266=%llu 267?=%llu", "225=%llu 244=%llu 266=%llu 267=%llu 268?=%llu")
for doc in ("DOC_PAGE", "DOC_CHROME"):
    s = s.replace(
        f"(unsigned long long)hokka_doc_state_op(266,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,{doc},0,0,0));",
        f"(unsigned long long)hokka_doc_state_op(225,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(244,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(266,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(268,{doc},0,0,0));")
s = s.replace('hokka_doc_state_op(267,9u,0,0,0)', 'hokka_doc_state_op(268,9u,0,0,0)')
s = s.replace('printf("unknown op267=%llu\\n",', 'printf("unknown op268=%llu\\n",')
s = s.replace('printf("capstone op267 page=%llu chrome=%llu op241',
              'printf("capstone op268 page=%llu chrome=%llu op225 page=%llu chrome=%llu op244 page=%llu chrome=%llu op267 page=%llu chrome=%llu op241')
s = s.replace(
    '    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),',
    '    (unsigned long long)hokka_doc_state_op(268,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(268,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(244,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(244,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),')
hdr = ("// probe-batch146.c -- unfailed-img_id-gated-natural-bytes discriminator (batch 146)\n"
"// Predicted op268 = sum nat_w*nat_h*4 over failed==0 && img_id!=0 (NO other term;\n"
"// complement twin of failed_id_natural_image_bytes op 225; partition\n"
"// op268+op225==op244 on EVERY stamp):\n"
"// fresh (0,0, 225 0, 244 0); idx0 adopted img7 nat20x10 dec5x8 (268 800, 225 0, 244 800);\n"
"// idx1 failed img9 nat5x5 dec3x7 (268 800, 225 100, 244 900);\n"
"// img0 failed nat9x1 dec2x3 (268 800, 225 0, 244 800 -- NO denial);\n"
"// nat0x5/nat5x0 failed img4 (268 800, 225 0, 244 800);\n"
"// dec0x9/dec3x0 failed img4 (268 800, 225 100, 244 900);\n"
"// idx0 restamp failed (268 0, 225 800, 244 900);\n"
"// chrome failed img11 nat4x4 dec2x6 (268 0, 225 64, 244 64);\n"
"// OOR no move; after page reset (0,0); after page reload (0,0) op256 back to 2.\n"
"// Same stamps as probe-batch145 (titles/srcs renumbered 146/268); op225/244 cols added.\n")
if not s.startswith("// probe-batch146"):
    # replace existing leading comment block (up to first #include) with hdr
    idx = s.index("#include <stdint.h>")
    s = hdr + s[idx:]
pathlib.Path("docs/evidence/issue-206/raw/probe-batch146.c").write_text(s)
print("len", len(s), "268?", s.count("268?=%llu"), "225col", s.count("225=%llu"), "244col", s.count("244=%llu"))
print("stale145", s.count("1405") if "1405" in s else s.count("batch145"))
