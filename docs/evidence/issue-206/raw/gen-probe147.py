#!/usr/bin/env python3
"""Batch147 probe generation: clone probe-batch146 (op268 unfailed
img_id-gated NATURAL bytes) to op269 (unfailed img_id-gated DECODED bytes).
Only the queried op + labels change; stamps identical. Pre-fix op269
answers 0 (fallthrough) so op224/op245 pins carry the expected figures:
op269 predicted = sum dec_w*dec_h*4 over failed==0 AND img_id!=0
( NO nat/dec-nonzero terms; complement twin of op224; partition
 op269+op224==op245 on EVERY stamp).
Fresh cores depend on titles page-unfailediddecb / chrome-unfailediddecb.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch146.c").read_text()
s = src
# titles / srcs (probe fixtures, 269 renumber)
s = s.replace("page-unfailedidnatb", "page-unfailediddecb")
s = s.replace("chrome-unfailedidnatb", "chrome-unfailediddecb")
s = s.replace("page268.png", "page269.png").replace("page2-268.png", "page2-269.png").replace("chrome268.png", "chrome269.png")
s = s.replace("probe-batch146.c -- unfailed-img_id-gated-natural-bytes discriminator (batch 146)",
              "probe-batch147.c -- unfailed-img_id-gated-decoded-bytes discriminator (batch 147)")
# header prediction block: replace lines between Question: and Same stamps
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 224/245/269 answer?
// Predicted op269 = sum dec_w*dec_h*4 over records with failed == 0 && img_id != 0
// (NO nat/dec-nonzero terms -- complement twin of failed_id_decoded_image_bytes
// op 224; partition op269+op224==op245 on EVERY stamp):
// fresh (269 0, 224 0, 245 0); idx0 adopted img7 nat20x10 dec5x8 (269 160, 224 0, 245 160);
// idx1 failed img9 nat5x5 dec3x7 (269 160, 224 84, 245 244);
// img0 failed nat9x1 dec2x3 (269 160, 224 0, 245 160 -- NO denial);
// nat0x5 failed img4 (269 160, 224 84, 245 244); nat5x0 failed img4 (269 160, 224 84, 245 244);
// dec0x9 failed img4 (269 160, 224 0, 245 160); dec3x0 failed img4 (269 160, 224 0, 245 160);
// idx0 restamped failed (269 0, 224 160, 245 160);
// chrome failed img11 nat4x4 dec2x6 (269 0, 224 48, 245 48);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch145 (titles/srcs renumbered 146/268); op225/244 columns added.",
              "// Same stamps as probe-batch146 (titles/srcs renumbered 147/269); op224/245 columns added.")
# query op 268 -> 269 (the ? column + capstone + unknown line only; 268 also
# appears as a pinned column - keep 266/267/268 columns, add 269?) -> simpler:
# replace the trailing "268?=" label and its two argument 268s.
s = s.replace("268?=%llu", "269?=%llu")
# arguments: only occurrences of (268,DOC_PAGE / (268,DOC_CHROME in show/capstone/unknown
s = s.replace("hokka_doc_state_op(268,DOC_PAGE,0,0,0)", "hokka_doc_state_op(269,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(268,DOC_CHROME,0,0,0)", "hokka_doc_state_op(269,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(268,9u,0,0,0)", "hokka_doc_state_op(269,9u,0,0,0)")
s = s.replace('printf("unknown op268=%llu\\n",', 'printf("unknown op269=%llu\\n",')
s = s.replace('printf("capstone op268 page=%llu chrome=%llu op225 page=%llu chrome=%llu op244 page=%llu chrome=%llu',
              'printf("capstone op269 page=%llu chrome=%llu op224 page=%llu chrome=%llu op245 page=%llu chrome=%llu')
# capstone arg order: replace op225->op224 and op244->op245 in the capstone format+args block only.
# The capstone printf block is the last printf; do it scoped.
idx = s.index('printf("capstone op269')
tail = s[idx:]
tail = tail.replace("hokka_doc_state_op(225,DOC_PAGE,0,0,0)", "hokka_doc_state_op(224,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(225,DOC_CHROME,0,0,0)", "hokka_doc_state_op(224,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(244,DOC_PAGE,0,0,0)", "hokka_doc_state_op(245,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(244,DOC_CHROME,0,0,0)", "hokka_doc_state_op(245,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch147.c").write_text(s)
print("len", len(s), "269?=", s.count("269?="), "op269args", s.count("(269,"))
print("stale268?", s.count("268?="), "stale idnatb", s.count("unfailedidnatb"))
for i, l in enumerate(s.splitlines(), 1):
    if "capstone" in l:
        print(i, l[:200])
