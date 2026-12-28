#!/usr/bin/env python3
"""Batch150 asset generation (written as a file, then run).

Batch 150 = numeric op 272: UNFAILED img_id+decoded-gated NATURAL
bytes (failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0, charge
nat_w*nat_h*4, NO nat-nonzero terms) -- the natural-bytes twin of
batch-149 op271 (unfailed img_id+decoded count), complement twin of
failed_id_decoded_natural_image_bytes op238 against parent
id_decoded_natural_image_bytes op247. Partition op272+op238==op247
on EVERY stamp (dec-gated parent -> holds everywhere; img_id-0 and
dec-zero stamps fall both sums alike, NO denial).

Generates, from the batch149 assets:
  1) probe-batch150.c / run-probe150.py from probe-batch149.c.
  2) judges/multidoc/unfailedidnatdecb_route_doc_test.c from the
     batch149 judge (unfailediddec, op271): protagonist blocks swap
     macro IDDECCNT -> IDDEC_NAT_BYTES-equivalent new macro
     DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES (272), expected protagonist
     values become byte figures (0/800/900/0/0/0/0/64...), twin op
     becomes op238, parent op247, charge twins op269(160)/op271(1).
Titles: unfailediddec -> unfailedidnatdecb (+2 chars per title;
fresh cores page 1377->1379, chrome 1279->1281 expected -- probe
verifies before the judge is trusted).
"""
import pathlib

# ---------- 1) probe ----------
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch149.c").read_text()
s = src
s = s.replace("page-unfailediddec", "page-unfailedidnatdecb")
s = s.replace("chrome-unfailediddec", "chrome-unfailedidnatdecb")
s = s.replace("page271.png", "page272.png").replace("page2-271.png", "page2-272.png").replace("chrome271.png", "chrome272.png")
s = s.replace("probe-batch149.c -- unfailed-img_id+decoded-gated-count discriminator (batch 149)",
              "probe-batch150.c -- unfailed-img_id+decoded-gated-natural-bytes discriminator (batch 150)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 238/247/272 answer?
// Predicted op272 = sum of nat_w*nat_h*4 over records with failed == 0 && img_id != 0
// && dec_w != 0 && dec_h != 0 (NO nat-nonzero terms, NO img charge term beyond the
// gate -- complement twin of failed_id_decoded_natural_image_bytes op 238;
// natural-bytes twin of batch-149 op 271; partition op272+op238==op247 on
// EVERY stamp):
// fresh (272 0, 238 0, 247 0); idx0 adopted img7 nat20x10 dec5x8 (272 800, 238 0, 247 800);
// idx1 failed img9 nat5x5 dec3x7 (272 800, 238 100, 247 900);
// img0 failed nat9x1 dec2x3 (272 800, 238 0, 247 800 -- NO denial, partition holds);
// nat0x5 failed img4 (272 800, 238 0, 247 800 -- the failed record charges a zero
// nat term under op238 and falls op247 too; NO nat terms here, idx0 alone stands);
// nat5x0 failed img4 (272 800, 238 0, 247 800);
// dec0x9 failed img4 (272 800, 238 0, 247 800 -- both sums fall,
// partition 800+0==800 holds; the dec-zero stamp charges on BOTH sums);
// dec3x0 failed img4 (272 800, 238 0, 247 800);
// idx0 restamped failed (272 0, 238 800, 247 800 -- idx0 failed at dec5x8 counts 238, idx1 at dec_h 0 falls);
// chrome failed img11 nat4x4 dec2x6 (272 0, 238 64, 247 64);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch148 (titles/srcs renumbered 149/271); op223/246 columns added.",
              "// Same stamps as probe-batch149 (titles/srcs renumbered 150/272); op238/247 columns added.")
s = s.replace("271?=%llu", "272?=%llu")
s = s.replace("hokka_doc_state_op(271,DOC_PAGE,0,0,0)", "hokka_doc_state_op(272,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(271,DOC_CHROME,0,0,0)", "hokka_doc_state_op(272,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(271,9u,0,0,0)", "hokka_doc_state_op(272,9u,0,0,0)")
s = s.replace('printf("unknown op271=%llu\\n",', 'printf("unknown op272=%llu\\n",')
idx = s.index('printf("capstone op271')
tail = s[idx:]
tail = tail.replace('printf("capstone op271 page=%llu chrome=%llu op223 page=%llu chrome=%llu op246 page=%llu chrome=%llu',
                    'printf("capstone op272 page=%llu chrome=%llu op238 page=%llu chrome=%llu op247 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(271,DOC_PAGE,0,0,0)", "hokka_doc_state_op(272,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(271,DOC_CHROME,0,0,0)", "hokka_doc_state_op(272,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(223,DOC_PAGE,0,0,0)", "hokka_doc_state_op(238,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(223,DOC_CHROME,0,0,0)", "hokka_doc_state_op(238,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(246,DOC_PAGE,0,0,0)", "hokka_doc_state_op(247,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(246,DOC_CHROME,0,0,0)", "hokka_doc_state_op(247,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch150.c").write_text(s)
print("probe len", len(s), "272?=", s.count("272?="), "op272args", s.count("(272,"), "stale271?", s.count("271?="), "stale iddec-titles", s.count("unfailediddec\""))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe149.py").read_text()
r = r.replace("probe-batch149", "probe-batch150").replace("probe149_bin", "probe150_bin")
r = r.replace('"""Compile+run probe-batch150.c against the current (pre-fix) core and\nsave the log. op271 is expected to answer 0 pre-fix (fallthrough);\nop223/op246 pins carry the predicted op271 figures via the partition.\n"""',
              '"""Compile+run probe-batch150.c against the current (pre-fix) core and\nsave the log. op272 is expected to answer 0 pre-fix (fallthrough);\nop238/op247 pins carry the predicted op272 figures via the partition.\n"""')
pathlib.Path("docs/evidence/issue-206/raw/run-probe150.py").write_text(r)
print("run-probe150 ok, 272 refs:", r.count("272"), "stale271:", r.count("271"))
