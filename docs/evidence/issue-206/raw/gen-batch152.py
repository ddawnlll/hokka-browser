#!/usr/bin/env python3
"""Batch152 RED judge + probe generation (written as a file, then run).

Batch 152 = numeric op 274: UNFAILED img_id+natural-gated NATURAL
bytes (failed==0 && img_id!=0 && nat_w!=0 && nat_h!=0, charge
nat_w*nat_h*4, NO dec-nonzero terms) -- the natural-gated twin of
batch-146 op268 (unfailed img_id natural bytes), complement twin of
failed_id_natural_natural_image_bytes op242 against parent
id_natural_image_bytes op244. Partition op274+op242==op244 on EVERY
stamp (nat-gated parent; img_id-0/nat-zero stamps fall both sums
alike, NO denial; dec-zero stamps leave both sums standing in full).

Derived from the batch151 judge (unfailediddecdecb, op273 dec bytes):
  - protagonist macro DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES (273) ->
    new DOC_IMAGE_UNFAILED_IDNATNAT_BYTES (274); protagonist check
    blocks relabelled op274 with natural figures (800 stands while
    160 stood; twin op239 -> op242, parent op248 -> op244,
    decoded-charge twin op273 now pinned).
  - titles unfailediddecdecb -> unfailedidnatnatb (same length 17;
    fresh cores expected 1381/1283 -- probe152 verifies:
    page 208=1381, chrome 208=1283, fused 2664).
  - save-progress: add op274 locals beside op273 locals; far-args
    protagonist block compares against the op274 locals.
Stage-label pairs derived from the batch151 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

# ---------- 1) probe-batch152.c / run-probe152.py ----------
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch151.c").read_text()
s = src
s = s.replace("page-unfailediddecdecb", "page-unfailedidnatnatb")
s = s.replace("chrome-unfailediddecdecb", "chrome-unfailedidnatnatb")
s = s.replace("page273.png", "page274.png").replace("page2-273.png", "page2-274.png").replace("chrome273.png", "chrome274.png")
s = s.replace("probe-batch151.c -- unfailed-img_id+decoded-gated-decoded-bytes discriminator (batch 151)",
              "probe-batch152.c -- unfailed-img_id+natural-gated-natural-bytes discriminator (batch 152)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 242/244/274 answer?
// Predicted op274 = sum of nat_w*nat_h*4 over records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 (NO dec-nonzero terms -- complement twin of
// failed_id_natural_natural_image_bytes op 242; natural-gated twin of
// batch-146 op 268; partition op274+op242==op244 on EVERY stamp):
// fresh (274 0, 242 0, 244 0); idx0 adopted img7 nat20x10 dec5x8 (274 800, 242 0, 244 800);
// idx1 failed img9 nat5x5 dec3x7 (274 800, 242 100, 244 900);
// img0 failed nat9x1 dec2x3 (274 800, 242 0, 244 800 -- NO denial, partition holds);
// nat0x5 failed img4 (274 800, 242 0, 244 800 -- both sums fall,
// partition 800+0==800 holds; the nat-zero stamp charges on BOTH sums);
// nat5x0 failed img4 (274 800, 242 0, 244 800);
// dec0x9 failed img4 (274 800, 242 100, 244 900 -- the failed record still charges its
// natural bytes under op242/op244; NO dec terms here, idx0 alone stands beside it);
// dec3x0 failed img4 (274 800, 242 100, 244 900);
// idx0 restamped failed (274 0, 242 900, 244 900 -- idx0 failed at nat20x10 counts 242, idx1 at nat5x5 counts 242);
// chrome failed img11 nat4x4 dec2x6 (274 0, 242 64, 244 64);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch150 (titles/srcs renumbered 151/273); op239/248 columns added.",
              "// Same stamps as probe-batch151 (titles/srcs renumbered 152/274); op242/244 columns added.")
s = s.replace("273?=%llu", "274?=%llu")
s = s.replace("hokka_doc_state_op(273,DOC_PAGE,0,0,0)", "hokka_doc_state_op(274,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(273,DOC_CHROME,0,0,0)", "hokka_doc_state_op(274,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(273,9u,0,0,0)", "hokka_doc_state_op(274,9u,0,0,0)")
s = s.replace('printf("unknown op273=%llu\\n",', 'printf("unknown op274=%llu\\n",')
idx = s.index('printf("capstone op273')
tail = s[idx:]
tail = tail.replace('printf("capstone op273 page=%llu chrome=%llu op239 page=%llu chrome=%llu op248 page=%llu chrome=%llu',
                    'printf("capstone op274 page=%llu chrome=%llu op242 page=%llu chrome=%llu op244 page=%llu chrome=%llu')
tail = tail.replace("hokka_doc_state_op(273,DOC_PAGE,0,0,0)", "hokka_doc_state_op(274,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(273,DOC_CHROME,0,0,0)", "hokka_doc_state_op(274,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(239,DOC_PAGE,0,0,0)", "hokka_doc_state_op(242,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(239,DOC_CHROME,0,0,0)", "hokka_doc_state_op(242,DOC_CHROME,0,0,0)")
tail = tail.replace("hokka_doc_state_op(248,DOC_PAGE,0,0,0)", "hokka_doc_state_op(244,DOC_PAGE,0,0,0)")
tail = tail.replace("hokka_doc_state_op(248,DOC_CHROME,0,0,0)", "hokka_doc_state_op(244,DOC_CHROME,0,0,0)")
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch152.c").write_text(s)
print("probe len", len(s), "274?=", s.count("274?="), "274refs", s.count("(274,"), "stale273?", s.count("273?="), "stale decdecb titles", s.count("unfailediddecdecb"))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe151.py").read_text()
r = r.replace("probe-batch151", "probe-batch152").replace("probe151_bin", "probe152_bin")
r = r.replace('"""Compile+run probe-batch151.c against the current (pre-fix) core and\nsave the log. op273 is expected to answer 0 pre-fix (fallthrough);\nop239/op248 pins carry the predicted op273 figures via the partition.\n"""',
              '"""Compile+run probe-batch152.c against the current (pre-fix) core and\nsave the log. op274 is expected to answer 0 pre-fix (fallthrough);\nop242/op244 pins carry the predicted op274 figures via the partition.\n"""')
pathlib.Path("docs/evidence/issue-206/raw/run-probe152.py").write_text(r)
print("run-probe152 ok, 274 refs:", r.count("274"), "stale273:", r.count("273"))

# ---------- 2) judge ----------
old = pathlib.Path("judges/multidoc/unfailediddecdecb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailediddecdecb_route_doc_test.c", "unfailedidnatnatb_route_doc_test.c")
s = s.replace("unfailediddecdecb", "unfailedidnatnatb")
s = s.replace("page273.png", "page274.png").replace("page2-273.png", "page2-274.png").replace("chrome273.png", "chrome274.png")

# --- protagonist define: add op274 after the op273 define ---
s = s.replace(
"""// Batch-151 unfailed-image img_id+decoded-gated decoded bytes (failed == 0
// with an img_id at decoded dims, charging decoded bytes).
#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u""",
"""// Batch-151 unfailed-image img_id+decoded-gated decoded bytes (failed == 0
// with an img_id at decoded dims, charging decoded bytes) (pinned
// predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u

// Batch-152 unfailed-image img_id+natural-gated natural bytes (failed == 0
// with an img_id at natural dims, charging natural bytes).
#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u") == 1

# --- fresh cores: same-length titles, probe-batch152 fresh 208 = 1381 / 1283 ---
s = s.replace("page 1381 / chrome 1283 (probe-batch151).",
              "page 1381 / chrome 1283 (probe-batch152).")
assert s.count("#define PAGE_CORE_FRESH    1381ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1283ULL") == 1

# --- protagonist token rewrite: relabel op 273 blocks, swap macro ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 273 page 160",
    "op 273 page 0",
    "op 273 chrome 0",
    "op 273 answers 0/0",
    "op 273 identical",
    "op 273 falls to 0",
    "op 273 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 273",
    "nonzero op 273",
    "op 273/counts/bytes/out_buf",
]
count_blocks = 0
for frag in PROTAG_FRAGMENTS:
    idxs = [i for i, l in enumerate(lines) if frag in l]
    for li in idxs:
        j = li
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        if j < 0:
            print("NOCHECK for", frag); continue
        changed = False
        for k in range(j, li + 1):
            if "DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES", "DOC_IMAGE_UNFAILED_IDNATNAT_BYTES")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDNATNAT refs:", s.count("DOC_IMAGE_UNFAILED_IDNATNAT_BYTES"))
print("IDDEC_DEC refs:", s.count("DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES"))

# --- save-progress vars: add op274 locals beside op273 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_nat_nat_bytes" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_dec_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_nat_bytes,""")

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 273 page 160 (unfailed record WITH an img_id AT DECODED DIMS weighs its decoded bytes here at once - the img_id+dec term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin), op 248 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin - value-identical here), op 272 pinned 800 (natural-charge separation)",
 "op 274 page 800 (unfailed record WITH an img_id AT NATURAL DIMS weighs its natural bytes here at once - the img_id+nat term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 242 pinned 0 (img_id+natural-gated natural-bytes twin), op 244 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin - value-identical here), op 273 pinned 160 (decoded-charge separation)"),
("op 273 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at decoded dims, weighing its decoded bytes), op 5 pinned 2 (complement separation: op 273 + op 239 == 244 == op 248, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin), op 248 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin), op 272 pinned 800 (natural-charge separation)",
 "op 274 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, weighing its natural bytes), op 5 pinned 2 (complement separation: op 274 + op 242 == 900 == op 244, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 242 pinned 100 (img_id+natural-gated natural-bytes twin), op 244 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin), op 273 pinned 160 (decoded-charge separation)"),
("op 273 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 248 falls to 160 with it; op 273 + op 239 == 160 == op 248 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 decoded bytes under op 248 too falls both sums alike (its 24 decoded bytes weigh under op 236/op 250), beside op 272 + op 238 == 800 == op 247 partitioning at 800 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 248 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin), op 272 pinned 800 (natural-charge twin)",
 "op 274 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 244 falls to 800 with it; op 274 + op 242 == 800 == op 244 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 natural bytes under op 244 too falls both sums alike (its 36 natural bytes weigh under op 241/op 249 while standing 0 here), beside op 273 + op 239 == 160 == op 248 partitioning at 160 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 242 pinned 0 (img_id+natural-gated natural-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin), op 273 pinned 160 (decoded-charge twin)"),
("op 273 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; op 273 + op 239 == 244 == op 248 at 244 - the partition HOLDS in full: the failed record still charges its decoded bytes under op 239/op 248 (NO nat terms here) while op 272 + op 238 == 800 == op 247 partitions at 800 beside it and op 269 + op 224 == 244 == op 245 partitions at 244 - figures coincide on the dec charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin - stands in full, NO nat term here), op 248 pinned 244, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (img_id-gated decoded-charge twin)",
 "op 274 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; op 274 + op 242 == 800 == op 244 at 800 - the partition HOLDS at the nat_w-0 stamp, NO denial: the nat_w-0 failed record charging a zero natural term under op 242 too falls both sums alike (NO nat term in the octant twin op 273, whose 160 stands beside it) while op 273 + op 239 == 160 == op 248 partitions at 160 beside it and op 268 + op 225 == 800 == op 244 partitions at 800 - figures coincide on the nat charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 242 pinned 0 (img_id+natural-gated natural-bytes twin - zero nat term on the failed record), op 244 pinned 800, op 241 pinned 0 (natural-gated twin pinned), op 225 pinned 0 (img_id-gated twin pinned), op 249 pinned 800, op 268 pinned 800 (img_id-gated natural-charge twin)"),
("op 273 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; op 273 + op 239 == 244 == op 248 at 244, the failed record standing in full under op 239 (NO nat terms) beside op 272 + op 238 == 800 == op 247 at 800), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin - stands in full), op 248 pinned 244 (partition 160+84==244), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (img_id-gated decoded-charge twin)",
 "op 274 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; op 274 + op 242 == 800 == op 244 at 800, the failed record charging a zero natural term under op 242 beside op 273 + op 239 == 160 == op 248 at 160 and op 268 + op 225 == 800 == op 244), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 242 pinned 0 (img_id+natural-gated natural-bytes twin - zero nat term), op 244 pinned 800 (partition 800+0==800), op 241 pinned 0, op 225 pinned 0, op 249 pinned 800, op 268 pinned 800 (img_id-gated natural-charge twin)"),
("op 273 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160 in full; the dec-zero charge falls on BOTH sums alike: op 239 falls to 0 and op 248 falls to 160 (zero-term stamps, NO denial: op 273 + op 239 == 160 == op 248 at 160, while op 272 + op 238 == 800 == op 247 stands at 800 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin falls with the failed record), op 248 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (img_id-gated decoded-charge twin)",
 "op 274 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800 in full; NO dec-nonzero terms here: the failed record still charges its natural bytes in full under op 242/op 244 (op 274 + op 242 == 900 == op 244 at 900, while op 273 + op 239 == 160 == op 248 stands at 160 beside it behind the dec-zero charge and op 268 + op 225 == 800 == op 244 partitions at 800 - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 242 pinned 100 (img_id+natural-gated natural-bytes twin stands in full, NO dec term here), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (img_id-gated natural-charge twin)"),
("op 273 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; the dec-zero charge falls on BOTH sums alike: op 239 stands at 0 and op 248 at 160, partition 160+0==160 holds beside op 272 + op 238 == 800 == op 247 at 800 and op 270 + op 222 == 2 == op 243 at 2), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin falls with the failed record), op 248 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (img_id-gated decoded-charge twin)",
 "op 274 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; NO dec-nonzero terms here: the failed record stands in full under op 242/op 244, partition 800+100==900==op 244 holds beside op 273 + op 239 == 160 == op 248 at 160 behind the dec-zero charge and op 268 + op 225 == 800 == op 244 at 800), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 242 pinned 100 (img_id+natural-gated natural-bytes twin stands in full), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (img_id-gated natural-charge twin)"),
("op 273 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 239/248 pinned 160/160 - idx 0 failed at dec 5x8 weighs under op 239/op 248, idx 1 failed at dec_h 0 falls out of both, partition 0+160==160 beside op 272 + op 238 == 0+800==800 == op 247 at 800 and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/272 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and natural-bytes twins)",
 "op 274 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 242/244 pinned 900/900 - idx 0 failed at nat 20x10 weighs under op 242/op 244, idx 1 failed nat 5x5 stands under both too behind dec_h 0 (NO dec terms here), partition 0+900==900 beside op 273 + op 239 == 0+160==160 == op 248 at 160 and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/273 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and decoded-bytes twins)"),
("op 273 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 248 in chrome and 0+160==160 on page beside 0+800==800 on op 247 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/272 chrome pinned 0/0/0, op 258 chrome pinned 0)",
 "op 274 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 244 in chrome and 0+900==900 on page beside 0+160==160 on op 248 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 242/244 chrome pinned 64/64, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/273 chrome pinned 0/0/0, op 258 chrome pinned 0)"),
("op 273 answers 0/0 (fresh records stand at img_id 0 here - the img_id+dec separation at load)",
 "op 274 answers 0/0 (fresh records stand at img_id 0 here - the img_id+nat separation at load)"),
("op 273 identical from chrome selection (fresh figures)", "op 274 identical from chrome selection (fresh figures)"),
("op 273 identical from page selection (selection-independent)", "op 274 identical from page selection (selection-independent)"),
("op 273 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
 "op 274 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
("op 273 stays 0 while op 256 returns to 2 - the img_id+dec separation",
 "op 274 stays 0 while op 256 returns to 2 - the img_id+nat separation"),
('"op 273 with unknown doc_id answers 0"', '"op 274 with unknown doc_id answers 0"'),
('"arg1/arg2/arg_bytes ignored for op 273: far-out-of-range args still answer standing figures"',
 '"arg1/arg2/arg_bytes ignored for op 274: far-out-of-range args still answer standing figures"'),
("op 273/counts/bytes/out_buf unmoved (page selection)", "op 274/counts/bytes/out_buf unmoved (page selection)"),
("nonzero op 273 identical from chrome selection (far args ignored)", "nonzero op 274 identical from chrome selection (far args ignored)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- protagonist values: in protagonist blocks only, ==160 -> ==800
# (blocks identified by the new macro; both DOC_PAGE lines).
lines = s.split("\n")
fixed = 0
for i, l in enumerate(lines):
    if "DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160" in l:
        lines[i] = l.replace("== 160", "== 800")
        fixed += 1
s = "\n".join(lines)
print("page==160 -> ==800 rewrites:", fixed)
assert fixed == 7, fixed
assert "DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160" not in s

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidnatnatb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+NATURAL-gated NATURAL BYTES resolve in
//            the named document (batch 152)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id+natural-gated
//   natural bytes (the records whose host decode stamp did not fail,
//   which carry an adopted identity, and which stand at natural dims,
//   weighed at natural dims) has no aggregate read on the batch-16
//   numeric multiplex. Batches 90-151 filled the gated image-ledger
//   matrix: the adopted gate (img_id+nat, ops 194/209/212/213/230/231),
//   the failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
//   the failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248), the ungated totals (ops 249-255), the
//   unfailed record COUNT (batch 134, op 256), its natural-bytes
//   twin (batch 135, op 257), its decoded-bytes twin (batch 136,
//   op 258), its decoded-count twin (batch 137, op 259), its
//   natural-count twin (batch 138, op 260), its both-dims-count
//   twin (batch 139, op 261), its both-dims-natural-bytes twin
//   (batch 140, op 262), its both-dims-decoded-bytes twin
//   (batch 141, op 263), its decoded-gated-natural-bytes twin
//   (batch 142, op 264), its decoded-gated-decoded-bytes twin
//   (batch 143, op 265), its natural-gated-decoded-bytes twin
//   (batch 144, op 266), its natural-gated-natural-bytes twin
//   (batch 145, op 267), its img_id-gated natural-bytes twin
//   (batch 146, op 268), its img_id-gated decoded-bytes twin
//   (batch 147, op 269), its img_id-gated count twin
//   (batch 148, op 270), its img_id+decoded-gated count twin
//   (batch 149, op 271), its img_id+decoded-gated natural-bytes
//   twin (batch 150, op 272) and its img_id+decoded-gated
//   decoded-bytes twin (batch 151, op 273) — but a host auditing
//   image adoption can weigh the unfailed records at natural dims
//   without an identity term (op 257 — the ungated twin: the same
//   stamps weigh 800 there while weighing 800 here on the adopted
//   record; separated structurally by the img_id+nat terms here
//   against the ungated charge there, and pinned apart jointly by
//   the img_id+natural-gated op 242 twin here against the ungated
//   charge there at the img_id-0 / nat-zero stamps), weigh the
//   unfailed records with an img_id without a natural-dims term
//   (op 268 — the img_id-gated natural-bytes twin: identical
//   figures on every stamp in this judge where the unfailed record
//   stands at natural dims; separated jointly by the
//   img_id+natural-gated op 242 twin here against the img_id-gated
//   charge there at the nat-zero stamps), weigh the unfailed
//   img_id+decoded records at natural dims (op 272 — the
//   decoded-gated twin: the same stamps weigh 800 there while
//   weighing 800 here on the adopted record; separated jointly by
//   the op 242 twin here at the dec-zero stamps, where op 272
//   falls with the failed record while this sum stands), weigh
//   the unfailed img_id+decoded records at decoded dims (op 273 —
//   the decoded-charge twin: the same stamps weigh 160 there while
//   weighing 800 here), weigh the FAILED records with an img_id
//   at natural dims at natural dims (op 242 — the complement
//   itself: this sum resolves op 274 + op 242 against op 244 on
//   EVERY stamp, pinned 800+0==800 with the adopted record,
//   800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
//   800+0==800 at img_id 0 — the partition HOLDS, NO denial: the
//   img_id-0 failed record weighing 0 natural bytes under op 244
//   too falls both sums alike (its 36 natural bytes weigh under
//   op 241/op 249 while standing 0 here) — beside op 273 + op 239
//   == 160 == op 248 partitioning at the same stamps — 800+0==800
//   at nat_w 0 and nat_h 0 (the nat-zero charge falls on BOTH sums
//   alike: op 242 falls to 0 and op 244 falls to 800, zero-term
//   stamps, NO denial — unlike a dec-gated parent which would
//   stand full at the same stamps) — 800+100==900 at dec_w 0 and
//   dec_h 0 (the failed record still charges its natural bytes
//   under op 242/op 244 — NO dec-nonzero term here, both records
//   stand) — 0+900==900 with idx 0 restamped failed (both failed
//   records weigh under op 242/op 244 — idx 1 behind dec_h 0
//   stands here because no dec term gates this sum — beside
//   op 273 + op 239 == 0+160==160 == op 248 at 160), and
//   0+64==64 in chrome), and weigh the with-img_id records at
//   natural dims at natural dims (op 244 — the parent: the adopted
//   idx 0 weighs the same 800 here at once — pinned overlap; the
//   img_id-0/nat-zero failed records fall out of op 244 too, so
//   the partition holds) yet never how many NATURAL bytes stand
//   UNFAILED WITH an img_id AT NATURAL DIMS, because op 242
//   counts the failed complement, op 244 asks for no failed word,
//   op 257 asks for no identity/natural terms, op 268 asks for
//   no natural-dims term, and op 273 charges decoded dims
//   instead of natural dims.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 274 -> the UNFAILED image IMG_ID+NATURAL-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (the sum of nat_w*nat_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 AND nat_w != 0 AND
//                         nat_h != 0 — NO dec-nonzero terms; the
//                         natural-gated twin of batch-146 op 268
//                         (unfailed img_id natural bytes) on the
//                         gate, exactly as
//                         `failed_id_natural_natural_image_bytes`
//                         op 242 weighs on the failed
//                         img_id+natural gate and this sum twins
//                         op 242 on the failed word — the
//                         nineteenth complement read in the
//                         family, arriving as the natural-gated
//                         twin of batch 146's img_id-gated twin)
//   Numeric op 274 is the next free slot after numeric op 273
//   (unfailed img_id+decoded decoded bytes, batch 151); numeric
//   ops 0-273 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 274 sums unfailed records with an img_id at natural
//   dims at natural dims exactly as the failed word op 117, the
//   img_id word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified, probe-batch152.c/.log
//   op 242/op 244 pins): a fresh record at img_id 0 weighs zero here
//   while op 257 weighs its natural bytes at once (the img_id+nat
//   separation pinned below), a failed record falls here while
//   op 244 still weighs it (the complement separation pinned below),
//   and an adopted not-failed record at natural dims weighs here at
//   once (pinned overlap with op 244's first 800).
//   No decoded-nonzero terms here: an unfailed record at dec_w 0
//   still stands in the gate here (charging its natural bytes in
//   full) while falling out of op 273 (separated from op 273 which
//   demands decoded dims — pinned overlap at dec-nonzero stamps),
//   and at nat_w 0 falls here while still weighing under op 268
//   (the nat separation, pinned below).
//   Lifecycle (probe-verified, probe-batch152 — same stamps as
//   probe-batch151, partition op 274 + op 242 vs op 244 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 274 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 274 answers 0/0; op 19 fuses cores as
//     pinned (page 1381, chrome 1283, fused 2664/1283) [titles
//     page-unfailedidnatnatb / chrome-unfailedidnatnatb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 274 page 800 at once, op 242 pinned 0, op 244
//     pinned 800 (partition 800+0==800), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 268 pinned 800
//     (img_id-gated twin), op 273 pinned 160 (decoded-charge
//     separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 274 page 800
//     still, op 242 pinned 100, op 244 pinned 900
//     (partition 800+100==900);
//   - img0 restamp on the failed record: op 274 800 still
//     (op242 0, op244 800 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op225 0 / op249 836 / op250 184 pinned
//     apart); nat-zero restamps move op 274 nothing (800 still
//     in full — the nat-zero charge falls on BOTH sums alike:
//     op242/op244 fall to 0/800 behind the zero term); dec-zero
//     restamps on the FAILED record move op 274 nothing (800
//     still from idx 0 alone) while the failed record still
//     charges its natural bytes in full (op242 100, op244 900 —
//     partition 800+100==900 holds beside op 273 + op 239 ==
//     160 == op 248 behind the dec-zero charge);
//   - idx 0 restamped failed -> op 274 page 0, op 242/244
//     pinned 900/900 (partition 0+900==900; idx 1 behind
//     dec_h 0 still weighs here — NO dec term — beside
//     op 273 + op 239 == 0+160==160);
//   - chrome failed nat 4x4 dec 2x6 -> op 274 chrome 0,
//     op 242/244 chrome pinned 64/64;
//   - reset/reload, unknown doc, far args, pure-read controls.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
'''
s = s[:start] + header + s[end:]
pathlib.Path("judges/multidoc/unfailedidnatnatb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define274", s.count("#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u"))
print("define273", s.count("#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u"))
print("stale decdecb judge name", s.count("unfailediddecdecb_route"))
print("IDNATNAT PAGE==800", s.count("DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("PAGE_CORE", "1381ULL" in s, "CHROME_CORE", "1283ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 273 page" in l or "op 273 chrome" in l:
        print("STALE273-PROTAG", i, l[:150])
