#!/usr/bin/env python3
"""Batch151 asset generation (written as a file, then run).

Batch 151 = numeric op 273: UNFAILED img_id+decoded-gated DECODED
bytes (failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0, charge
dec_w*dec_h*4, NO nat-nonzero terms) -- the decoded-bytes twin of
batch-150 op272 (unfailed img_id+decoded natural bytes), complement
twin of failed_id_decoded_decoded_image_bytes op239 against parent
id_decoded_decoded_image_bytes op248. Partition op273+op239==op248
on EVERY stamp (dec-gated parent -> holds everywhere; img_id-0 and
dec-zero stamps fall both sums alike, NO denial).

Generates, from the batch150 assets:
  1) probe-batch151.c / run-probe151.py from probe-batch150.c.
  2) judges/multidoc/unfailediddecdecb_route_doc_test.c from the
     batch150 judge (unfailedidnatdecb, op272): protagonist blocks swap
     macro IDDEC_NAT_BYTES -> DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES (273),
     expected protagonist values become decoded figures
     (0/160/244/0/0/0/0/160...), twin op becomes op239, parent op248,
     natural-charge twin op272 pinned (800/900 figures).
Titles: unfailedidnatdecb -> unfailediddecdecb (same length; fresh
cores page 1381, chrome 1283 expected -- probe verifies).
"""
import pathlib

# ---------- 1) probe ----------
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch150.c").read_text()
s = src
s = s.replace("page-unfailedidnatdecb", "page-unfailediddecdecb")
s = s.replace("chrome-unfailedidnatdecb", "chrome-unfailediddecdecb")
s = s.replace("page272.png", "page273.png").replace("page2-272.png", "page2-273.png").replace("chrome272.png", "chrome273.png")
s = s.replace("probe-batch150.c -- unfailed-img_id+decoded-gated-natural-bytes discriminator (batch 150)",
              "probe-batch151.c -- unfailed-img_id+decoded-gated-decoded-bytes discriminator (batch 151)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 239/248/273 answer?
// Predicted op273 = sum of dec_w*dec_h*4 over records with failed == 0 && img_id != 0
// && dec_w != 0 && dec_h != 0 (NO nat-nonzero terms -- complement twin of
// failed_id_decoded_decoded_image_bytes op 239; decoded-bytes twin of
// batch-150 op 272; partition op273+op239==op248 on EVERY stamp):
// fresh (273 0, 239 0, 248 0); idx0 adopted img7 nat20x10 dec5x8 (273 160, 239 0, 248 160);
// idx1 failed img9 nat5x5 dec3x7 (273 160, 239 84, 248 244);
// img0 failed nat9x1 dec2x3 (273 160, 239 0, 248 160 -- NO denial, partition holds);
// nat0x5 failed img4 (273 160, 239 84, 248 244 -- the failed record still charges its
// decoded bytes under op239/op248; NO nat terms here, idx0 alone stands beside it);
// nat5x0 failed img4 (273 160, 239 84, 248 244);
// dec0x9 failed img4 (273 160, 239 0, 248 160 -- both sums fall,
// partition 160+0==160 holds; the dec-zero stamp charges on BOTH sums);
// dec3x0 failed img4 (273 160, 239 0, 248 160);
// idx0 restamped failed (273 0, 239 160, 248 160 -- idx0 failed at dec5x8 counts 239, idx1 at dec_h 0 falls);
// chrome failed img11 nat4x4 dec2x6 (273 0, 239 48, 248 48);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch149 (titles/srcs renumbered 150/272); op238/247 columns added.",
              "// Same stamps as probe-batch150 (titles/srcs renumbered 151/273); op239/248 columns added.")
s = s.replace("272?=%llu", "273?=%llu")
s = s.replace("hokka_doc_state_op(272,DOC_PAGE,0,0,0)", "hokka_doc_state_op(273,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(272,DOC_CHROME,0,0,0)", "hokka_doc_state_op(273,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(272,9u,0,0,0)", "hokka_doc_state_op(273,9u,0,0,0)")
s = s.replace('printf("unknown op272=%llu\\n",', 'printf("unknown op273=%llu\\n",')
idx = s.index('printf("capstone op272')
tail = s[idx:]
tail = tail.replace('printf("capstone op272 page=%llu chrome=%llu op238 page=%llu chrome=%llu op247 page=%llu chrome=%llu',
                    'printf("capstone op273 page=%llu chrome=%llu op239 page=%llu chrome=%llu op248 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(272,DOC_PAGE,0,0,0)", "hokka_doc_state_op(273,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(272,DOC_CHROME,0,0,0)", "hokka_doc_state_op(273,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(238,DOC_PAGE,0,0,0)", "hokka_doc_state_op(239,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(238,DOC_CHROME,0,0,0)", "hokka_doc_state_op(239,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(247,DOC_PAGE,0,0,0)", "hokka_doc_state_op(248,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(247,DOC_CHROME,0,0,0)", "hokka_doc_state_op(248,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch151.c").write_text(s)
print("probe len", len(s), "273?=", s.count("273?="), "op273args", s.count("(273,"), "stale272?", s.count("272?="), "stale natdecb-titles", s.count("unfailedidnatdecb"))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe150.py").read_text()
r = r.replace("probe-batch150", "probe-batch151").replace("probe150_bin", "probe151_bin")
r = r.replace('"""Compile+run probe-batch151.c against the current (pre-fix) core and\nsave the log. op272 is expected to answer 0 pre-fix (fallthrough);\nop238/op247 pins carry the predicted op272 figures via the partition.\n"""',
              '"""Compile+run probe-batch151.c against the current (pre-fix) core and\nsave the log. op273 is expected to answer 0 pre-fix (fallthrough);\nop239/op248 pins carry the predicted op273 figures via the partition.\n"""')
pathlib.Path("docs/evidence/issue-206/raw/run-probe151.py").write_text(r)
print("run-probe151 ok, 273 refs:", r.count("273"), "stale272:", r.count("272"))
