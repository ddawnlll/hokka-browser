#!/usr/bin/env python3
"""Batch148 probe generation: clone probe-batch147 (op269 unfailed
img_id-gated DECODED bytes) to op270 (unfailed img_id-gated COUNT).
Only the queried op + labels change; stamps identical. Pre-fix op270
answers 0 (fallthrough) so op222/op243 pins carry the expected figures:
op270 predicted = count of failed==0 AND img_id!=0
( NO nat/dec-nonzero terms; complement twin of failed_id_image_count
 op 222; partition op270+op222==op243 on EVERY stamp).
Fresh cores depend on titles page-unfailedidcnt / chrome-unfailedidcnt.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch147.c").read_text()
s = src
s = s.replace("page-unfailediddecb", "page-unfailedidcnt")
s = s.replace("chrome-unfailediddecb", "chrome-unfailedidcnt")
s = s.replace("page269.png", "page270.png").replace("page2-269.png", "page2-270.png").replace("chrome269.png", "chrome270.png")
s = s.replace("probe-batch147.c -- unfailed-img_id-gated-decoded-bytes discriminator (batch 147)",
              "probe-batch148.c -- unfailed-img_id-gated-count discriminator (batch 148)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 222/243/270 answer?
// Predicted op270 = count over records with failed == 0 && img_id != 0
// (NO nat/dec-nonzero terms -- complement twin of failed_id_image_count
// op 222; partition op270+op222==op243 on EVERY stamp):
// fresh (270 0, 222 0, 243 0); idx0 adopted img7 nat20x10 dec5x8 (270 1, 222 0, 243 1);
// idx1 failed img9 nat5x5 dec3x7 (270 1, 222 1, 243 2);
// img0 failed nat9x1 dec2x3 (270 1, 222 0, 243 1 -- NO denial);
// nat0x5 failed img4 (270 1, 222 1, 243 2); nat5x0 failed img4 (270 1, 222 1, 243 2);
// dec0x9 failed img4 (270 1, 222 1, 243 2); dec3x0 failed img4 (270 1, 222 1, 243 2);
// idx0 restamped failed (270 0, 222 2, 243 2);
// chrome failed img11 nat4x4 dec2x6 (270 0, 222 1, 243 1);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch146 (titles/srcs renumbered 147/269); op224/245 columns added.",
              "// Same stamps as probe-batch147 (titles/srcs renumbered 148/270); op222/243 columns added.")
s = s.replace("269?=%llu", "270?=%llu")
# show() args: 269 page/chrome -> 270; keep 268 column.
s = s.replace("hokka_doc_state_op(269,DOC_PAGE,0,0,0)", "hokka_doc_state_op(270,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(269,DOC_CHROME,0,0,0)", "hokka_doc_state_op(270,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(269,9u,0,0,0)", "hokka_doc_state_op(270,9u,0,0,0)")
s = s.replace('printf("unknown op269=%llu\\n",', 'printf("unknown op270=%llu\\n",')
# capstone: op269->op270, op224->op222, op245->op243 scoped to capstone printf
idx = s.index('printf("capstone op269')
tail = s[idx:]
tail = tail.replace('printf("capstone op269 page=%llu chrome=%llu op224 page=%llu chrome=%llu op245 page=%llu chrome=%llu',
                    'printf("capstone op270 page=%llu chrome=%llu op222 page=%llu chrome=%llu op243 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(269,DOC_PAGE,0,0,0)", "hokka_doc_state_op(270,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(269,DOC_CHROME,0,0,0)", "hokka_doc_state_op(270,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(224,DOC_PAGE,0,0,0)", "hokka_doc_state_op(222,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(224,DOC_CHROME,0,0,0)", "hokka_doc_state_op(222,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(245,DOC_PAGE,0,0,0)", "hokka_doc_state_op(243,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(245,DOC_CHROME,0,0,0)", "hokka_doc_state_op(243,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch148.c").write_text(s)
print("len", len(s), "270?=", s.count("270?="), "op270args", s.count("(270,"))
print("stale269?", s.count("269?="), "stale iddecb", s.count("unfailediddecb"))
for i, l in enumerate(s.splitlines(), 1):
    if "capstone" in l:
        print(i, l[:220])
