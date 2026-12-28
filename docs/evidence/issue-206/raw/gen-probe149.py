#!/usr/bin/env python3
"""Batch149 asset generation (written as a file, then run).

1) probe-batch149.c from probe-batch148.c: op270 column -> op271,
   titles unfailedidcnt->unfailediddec (shorter by 4? count: 'unfailedidcnt'=13,
   'unfailediddec'=13 -- same length! 'cnt'(3) vs 'dec'(3). srcs page270->page271.)
   Question block rewritten for op271 prediction.
2) run-probe149.py from run-probe148.py (148->149).
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch148.c").read_text()
s = src
s = s.replace("page-unfailedidcnt", "page-unfailediddec")
s = s.replace("chrome-unfailedidcnt", "chrome-unfailediddec")
s = s.replace("page270.png", "page271.png").replace("page2-270.png", "page2-271.png").replace("chrome270.png", "chrome271.png")
s = s.replace("probe-batch148.c -- unfailed-img_id-gated-count discriminator (batch 148)",
              "probe-batch149.c -- unfailed-img_id+decoded-gated-count discriminator (batch 149)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 223/246/271 answer?
// Predicted op271 = count over records with failed == 0 && img_id != 0
// && dec_w != 0 && dec_h != 0 (NO nat-nonzero terms -- complement twin of
// failed_id_decoded_image_count op 223; partition op271+op223==op246 on
// EVERY stamp):
// fresh (271 0, 223 0, 246 0); idx0 adopted img7 nat20x10 dec5x8 (271 1, 223 0, 246 1);
// idx1 failed img9 nat5x5 dec3x7 (271 1, 223 1, 246 2);
// img0 failed nat9x1 dec2x3 (271 1, 223 0, 246 1 -- NO denial, partition holds);
// nat0x5 failed img4 (271 1, 223 1, 246 2); nat5x0 failed img4 (271 1, 223 1, 246 2);
// dec0x9 failed img4 (271 1, 223 0, 246 1 -- both counts fall, partition 1+0==1 holds);
// dec3x0 failed img4 (271 1, 223 0, 246 1);
// idx0 restamped failed (271 0, 223 1, 246 1 -- idx0 failed at dec5x8 counts 223, idx1 at dec_h 0 falls);
// chrome failed img11 nat4x4 dec2x6 (271 0, 223 1, 246 1);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch147 (titles/srcs renumbered 148/270); op222/243 columns added.",
              "// Same stamps as probe-batch148 (titles/srcs renumbered 149/271); op223/246 columns added.")
s = s.replace("270?=%llu", "271?=%llu")
s = s.replace("hokka_doc_state_op(270,DOC_PAGE,0,0,0)", "hokka_doc_state_op(271,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(270,DOC_CHROME,0,0,0)", "hokka_doc_state_op(271,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(270,9u,0,0,0)", "hokka_doc_state_op(271,9u,0,0,0)")
s = s.replace('printf("unknown op270=%llu\\n",', 'printf("unknown op271=%llu\\n",')
idx = s.index('printf("capstone op270')
tail = s[idx:]
tail = tail.replace('printf("capstone op270 page=%llu chrome=%llu op222 page=%llu chrome=%llu op243 page=%llu chrome=%llu',
                    'printf("capstone op271 page=%llu chrome=%llu op223 page=%llu chrome=%llu op246 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(270,DOC_PAGE,0,0,0)", "hokka_doc_state_op(271,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(270,DOC_CHROME,0,0,0)", "hokka_doc_state_op(271,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(222,DOC_PAGE,0,0,0)", "hokka_doc_state_op(223,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(222,DOC_CHROME,0,0,0)", "hokka_doc_state_op(223,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(243,DOC_PAGE,0,0,0)", "hokka_doc_state_op(246,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(243,DOC_CHROME,0,0,0)", "hokka_doc_state_op(246,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch149.c").write_text(s)
print("probe len", len(s), "271?=", s.count("271?="), "op271args", s.count("(271,"), "stale270?", s.count("270?="), "stale idcnt", s.count("unfailedidcnt"))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe148.py").read_text()
r = r.replace("probe-batch148", "probe-batch149").replace("probe148_bin", "probe149_bin")
r = r.replace('"""Compile+run probe-batch149.c against the current (pre-fix) core and\nsave the log. op270 is expected to answer 0 pre-fix (fallthrough);\nop222/op243 pins carry the predicted op270 figures via the partition.\n"""',
              '"""Compile+run probe-batch149.c against the current (pre-fix) core and\nsave the log. op271 is expected to answer 0 pre-fix (fallthrough);\nop223/op246 pins carry the predicted op271 figures via the partition.\n"""')
pathlib.Path("docs/evidence/issue-206/raw/run-probe149.py").write_text(r)
print("run-probe149 ok, 271 refs:", r.count("271"), "stale270:", r.count("270"))
