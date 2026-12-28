#!/usr/bin/env python3
"""Batch151 RED judge generation (written as a file, then run).

Batch 151 = numeric op 273: UNFAILED img_id+decoded-gated DECODED
bytes (failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0, charge
dec_w*dec_h*4, NO nat-nonzero terms) -- the decoded-bytes twin of
batch-150 op272 (unfailed img_id+decoded natural bytes), complement
twin of failed_id_decoded_decoded_image_bytes op239 against parent
id_decoded_decoded_image_bytes op248. Partition op273+op239==op248
on EVERY stamp (dec-gated parent; img_id-0/dec-zero stamps fall
both sums alike, NO denial). Probe-verified in probe-batch151.log
(op239/op248 pins: 0/0, 0/160, 84/244, 0/160, 84/244, 84/244,
0/160, 0/160, 160/160, chrome 48/48).

Derived from the batch150 judge (unfailedidnatdecb, op272 nat bytes):
  - protagonist macro IDDEC_NAT_BYTES -> new IDDEC_DEC_BYTES (273);
    protagonist check blocks rewritten with decoded expectations
    (160 stands while 800 stood; 0/0 zero legs pass by construction
    RED). Twin op238 -> op239, parent op247 -> op248, natural-charge
    twin op272 now pinned 800 (no longer protagonist), decoded-charge
    twin op269 pinned 160 (now value-identical twin).
  - titles unfailedidnatdecb -> unfailediddecdecb (same length; fresh
    cores 1381/1283 unchanged, fused 2664 -- probe-batch151:
    page 208=1381, chrome 208=1283, fused 2664).
  - save-progress: add op273 locals beside op272 locals; far-args
    protagonist block compares against the op273 locals.
Stage-label pairs derived from the batch150 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidnatdecb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidnatdecb_route_doc_test.c", "unfailediddecdecb_route_doc_test.c")
s = s.replace("unfailedidnatdecb", "unfailediddecdecb")
s = s.replace("page272.png", "page273.png").replace("page2-272.png", "page2-273.png").replace("chrome272.png", "chrome273.png")

# --- protagonist define: add op273 after the op272 define ---
s = s.replace(
"""// Batch-150 unfailed-image img_id+decoded-gated natural bytes (failed == 0
// with an img_id at decoded dims, charging natural bytes).
#define DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES 272u""",
"""// Batch-150 unfailed-image img_id+decoded-gated natural bytes (failed == 0
// with an img_id at decoded dims, charging natural bytes) (pinned
// predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES 272u

// Batch-151 unfailed-image img_id+decoded-gated decoded bytes (failed == 0
// with an img_id at decoded dims, charging decoded bytes).
#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u") == 1

# --- fresh cores: same-length titles, probe-batch151 fresh 208 = 1381 / 1283 ---
s = s.replace("page 1381 / chrome 1283 (probe-batch150).",
              "page 1381 / chrome 1283 (probe-batch151).")
assert s.count("#define PAGE_CORE_FRESH    1381ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1283ULL") == 1

# --- protagonist token rewrite: relabel op 272 blocks, swap macro + values ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 272 page 800",
    "op 272 page 0",
    "op 272 chrome 0",
    "op 272 answers 0/0",
    "op 272 identical",
    "op 272 falls to 0",
    "op 272 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 272",
    "nonzero op 272",
    "op 272/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES", "DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDDEC_DEC refs:", s.count("DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES"))
print("IDDEC_NAT refs:", s.count("DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES"))

# --- save-progress vars: add op273 locals beside op272 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_dec_dec_bytes" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_count,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_dec_bytes,""")
# the batch150 far-args block actually compared against nat locals; fix if present
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_nat_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_dec_bytes,""")
assert "DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_dec_bytes" in s

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 272 page 800 (unfailed record WITH an img_id AT DECODED DIMS weighs its natural bytes here at once - the img_id+dec term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin), op 247 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 269 pinned 160 (decoded-charge separation)",
 "op 273 page 160 (unfailed record WITH an img_id AT DECODED DIMS weighs its decoded bytes here at once - the img_id+dec term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin), op 248 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin - value-identical here), op 272 pinned 800 (natural-charge separation)"),
("op 272 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at decoded dims, weighing its natural bytes), op 5 pinned 2 (complement separation: op 272 + op 238 == 900 == op 247, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 238 pinned 100 (img_id+decoded-gated natural-bytes twin), op 247 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 269 pinned 160 (decoded-charge separation)",
 "op 273 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at decoded dims, weighing its decoded bytes), op 5 pinned 2 (complement separation: op 273 + op 239 == 244 == op 248, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin), op 248 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin), op 272 pinned 800 (natural-charge separation)"),
("op 272 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 247 falls to 800 with it; op 272 + op 238 == 800 == op 247 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 natural bytes under op 247 too falls both sums alike, beside op 271 + op 223 == 1 == op 246 partitioning at 1 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 247 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 269 pinned 160 (decoded-charge separation)",
 "op 273 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 248 falls to 160 with it; op 273 + op 239 == 160 == op 248 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 decoded bytes under op 248 too falls both sums alike (its 24 decoded bytes weigh under op 236/op 250), beside op 272 + op 238 == 800 == op 247 partitioning at 800 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 248 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 269 pinned 160 (img_id-gated decoded-charge twin), op 272 pinned 800 (natural-charge twin)"),
("op 272 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 800; op 272 + op 238 == 800 == op 247 at 800 - the partition HOLDS: the failed record charges a ZERO natural term under op 238 (nat_w 0) and falls op 247 too while op 271 + op 223 == 2 == op 246 partitions at 2 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - NO nat-nonzero term here, figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin - zero nat term on the failed record), op 247 pinned 800, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)",
 "op 273 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; op 273 + op 239 == 244 == op 248 at 244 - the partition HOLDS in full: the failed record still charges its decoded bytes under op 239/op 248 (NO nat terms here) while op 272 + op 238 == 800 == op 247 partitions at 800 beside it and op 269 + op 224 == 244 == op 245 partitions at 244 - figures coincide on the dec charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin - stands in full, NO nat term here), op 248 pinned 244, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (img_id-gated decoded-charge twin)"),
("op 272 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 800; op 272 + op 238 == 800 == op 247 at 800, the failed record charging a zero natural term under op 238 beside op 271 + op 223 == 2 == op 246 at 2), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin - zero nat term), op 247 pinned 800 (partition 800+0==800), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)",
 "op 273 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; op 273 + op 239 == 244 == op 248 at 244, the failed record standing in full under op 239 (NO nat terms) beside op 272 + op 238 == 800 == op 247 at 800), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 239 pinned 84 (img_id+decoded-gated decoded-bytes twin - stands in full), op 248 pinned 244 (partition 160+84==244), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (img_id-gated decoded-charge twin)"),
("op 272 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 800 in full; the dec-zero charge falls on BOTH sums alike: op 238 falls to 0 and op 247 falls to 800 (zero-term stamps, NO denial: op 272 + op 238 == 800 == op 247 at 800, while op 271 + op 223 == 1 == op 246 stands at 1 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin falls with the failed record), op 247 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)",
 "op 273 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160 in full; the dec-zero charge falls on BOTH sums alike: op 239 falls to 0 and op 248 falls to 160 (zero-term stamps, NO denial: op 273 + op 239 == 160 == op 248 at 160, while op 272 + op 238 == 800 == op 247 stands at 800 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin falls with the failed record), op 248 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (img_id-gated decoded-charge twin)"),
("op 272 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 800; the dec-zero charge falls on BOTH sums alike: op 238 stands at 0 and op 247 at 800, partition 800+0==800 holds beside op 271 + op 223 == 1 == op 246 at 1 and op 270 + op 222 == 2 == op 243 at 2), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 238 pinned 0 (img_id+decoded-gated natural-bytes twin falls with the failed record), op 247 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)",
 "op 273 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims weighing 160; the dec-zero charge falls on BOTH sums alike: op 239 stands at 0 and op 248 at 160, partition 160+0==160 holds beside op 272 + op 238 == 800 == op 247 at 800 and op 270 + op 222 == 2 == op 243 at 2), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 239 pinned 0 (img_id+decoded-gated decoded-bytes twin falls with the failed record), op 248 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (img_id-gated decoded-charge twin)"),
("op 272 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 238/247 pinned 800/800 - idx 0 failed at dec 5x8 weighs under op 238/op 247, idx 1 failed at dec_h 0 falls out of both, partition 0+800==800 beside op 271 + op 223 == 0+1==1 == op 246 at 1 and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge and decoded-charge twins)",
 "op 273 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 239/248 pinned 160/160 - idx 0 failed at dec 5x8 weighs under op 239/op 248, idx 1 failed at dec_h 0 falls out of both, partition 0+160==160 beside op 272 + op 238 == 0+800==800 == op 247 at 800 and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/272 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and natural-bytes twins)"),
("op 272 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 247 in chrome and 0+800==800 on page beside 0+1==1 on op 246 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/272 chrome pinned 0/0/0, op 258 chrome pinned 0)",
 "op 273 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 248 in chrome and 0+160==160 on page beside 0+800==800 on op 247 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/272 chrome pinned 0/0/0, op 258 chrome pinned 0)"),
("op 272 answers 0/0 (fresh records stand at img_id 0 here - the img_id+dec separation at load)",
 "op 273 answers 0/0 (fresh records stand at img_id 0 here - the img_id+dec separation at load)"),
("op 272 identical from chrome selection (fresh figures)", "op 273 identical from chrome selection (fresh figures)"),
("op 272 identical from page selection (selection-independent)", "op 273 identical from page selection (selection-independent)"),
("op 272 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
 "op 273 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
("op 272 stays 0 while op 256 returns to 2 - the img_id+dec separation",
 "op 273 stays 0 while op 256 returns to 2 - the img_id+dec separation"),
('"op 272 with unknown doc_id answers 0"', '"op 273 with unknown doc_id answers 0"'),
('"arg1/arg2/arg_bytes ignored for op 272: far-out-of-range args still answer standing figures"',
 '"arg1/arg2/arg_bytes ignored for op 273: far-out-of-range args still answer standing figures"'),
("op 272/counts/bytes/out_buf unmoved (page selection)", "op 273/counts/bytes/out_buf unmoved (page selection)"),
("nonzero op 272 identical from chrome selection (far args ignored)", "nonzero op 273 identical from chrome selection (far args ignored)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- protagonist decoded values: in protagonist blocks only, ==800 -> ==160
# (blocks identified by the new macro; both DOC_PAGE lines).
lines = s.split("\n")
fixed = 0
for i, l in enumerate(lines):
    if "DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800" in l:
        lines[i] = l.replace("== 800", "== 160")
        fixed += 1
s = "\n".join(lines)
print("page==800 -> ==160 rewrites:", fixed)
assert fixed == 7, fixed
assert "DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800" not in s

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailediddecdecb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+DECODED-gated DECODED BYTES resolve in
//            the named document (batch 151)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id+decoded-gated
//   decoded bytes (the records whose host decode stamp did not fail,
//   which carry an adopted identity, and which stand at decoded dims,
//   weighed at decoded dims) has no aggregate read on the batch-16
//   numeric multiplex. Batches 90-150 filled the gated image-ledger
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
//   (batch 149, op 271) and its img_id+decoded-gated natural-bytes
//   twin (batch 150, op 272) — but a host auditing image adoption
//   can weigh the unfailed records at decoded dims without an
//   identity term (op 258 — the ungated twin: the same stamps
//   weigh 160 there while weighing 160 here on the adopted
//   record; separated structurally by the img_id+dec terms here
//   against the ungated charge there, and pinned apart on the
//   fresh load: op 258 weighs 0/0 at once while this sum stands
//   at 0/0 — zero-term load, separated jointly by the
//   img_id+decoded-gated op 239 twin here against the ungated
//   charge there at the img_id-0 stamp: op 258 stands at 160 in
//   full while op 248 holds at 160 beside op 273), weigh the
//   unfailed records with an img_id without a decoded term
//   (op 269 — the img_id-gated decoded-bytes twin: identical
//   figures on every stamp in this judge where the unfailed
//   record stands at decoded dims; separated jointly by the
//   img_id+decoded-gated op 239 twin here against the
//   img_id-gated charge there at the dec-zero stamps), weigh
//   the unfailed img_id+decoded records at natural dims
//   (op 272 — the natural-charge twin: the same stamps weigh
//   800 there while weighing 160 here), count the unfailed
//   records with an img_id at decoded dims (op 271 — the count
//   twin: the same stamps count 1 there while weighing 160
//   here), weigh the FAILED records with an img_id at decoded
//   dims at decoded dims (op 239 — the complement itself: this
//   sum resolves op 273 + op 239 against op 248 on EVERY stamp,
//   pinned 160+0==160 with the adopted record, 160+84==244 with
//   one record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
//   img_id 0 — the partition HOLDS, NO denial: the img_id-0
//   failed record weighing 0 decoded bytes under op 248 too
//   falls both sums alike (its 24 decoded bytes weigh under
//   op 236/op 250 while standing 0 here) — beside op 272 +
//   op 238 == 800 == op 247 and op 269 + op 224 == 160 ==
//   op 245 partitioning at the same stamps — 160+84==244 at
//   nat_w 0 and nat_h 0 (the failed record still charges its
//   decoded bytes under op 239/op 248 — NO nat-nonzero term
//   here, both records stand) — 160+0==160 at dec_w 0 and
//   dec_h 0 (the dec-zero charge falls on BOTH sums alike:
//   op 239 falls to 0 and op 248 falls to 160, zero-term
//   stamps, NO denial — unlike a nat-gated parent which would
//   stand full at the same stamps) — 0+160==160 with idx 0
//   restamped failed (idx 0 failed at dec 5x8 weighs under
//   op 239/op 248, idx 1 failed at dec_h 0 falls out of both,
//   beside op 272 + op 238 == 0+800==800 == op 247 at 800),
//   and 0+48==48 in chrome), and weigh the with-img_id records
//   at decoded dims at decoded dims (op 248 — the parent: the
//   adopted idx 0 weighs the same 160 here at once — pinned
//   overlap; the img_id-0 failed record falls out of op 248
//   too, so the partition holds) yet never how many DECODED
//   bytes stand UNFAILED WITH an img_id AT DECODED DIMS,
//   because op 239 counts the failed complement, op 248 asks
//   for no failed word, op 258 asks for no identity/decoded
//   terms, op 269 asks for no decoded-dims term, and op 272
//   charges natural dims instead of decoded dims.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 273 -> the UNFAILED image IMG_ID+DECODED-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 AND dec_w != 0 AND
//                         dec_h != 0 — NO nat-nonzero terms; the
//                         decoded-bytes twin of batch-150 op 272
//                         (unfailed img_id+decoded natural bytes)
//                         on the charge, exactly as
//                         `failed_id_decoded_decoded_image_bytes`
//                         op 239 weighs on the failed
//                         img_id+decoded gate and this sum twins
//                         op 239 on the failed word — the
//                         eighteenth complement read in the
//                         family, arriving as the decoded-bytes
//                         twin of batch 150's natural-bytes twin)
//   Numeric op 273 is the next free slot after numeric op 272
//   (unfailed img_id+decoded natural bytes, batch 150); numeric
//   ops 0-272 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 273 sums unfailed records with an img_id at decoded
//   dims at decoded dims exactly as the failed word op 117, the
//   img_id word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified, probe-batch151.c/.log
//   op 239/op 248 pins): a fresh record at img_id 0 weighs zero here
//   while op 258 weighs its decoded bytes at once (the img_id+dec
//   separation pinned below), a failed record falls here while
//   op 248 still weighs it (the complement separation pinned below),
//   and an adopted not-failed record at decoded dims weighs here at
//   once (pinned overlap with op 248's first 160).
//   No natural-nonzero terms here: an unfailed record at nat_w 0
//   still stands in the gate here (charging its decoded bytes in
//   full) while falling out of op 260 (separated from op 260 which
//   demands natural dims — pinned overlap at nat-nonzero stamps),
//   and at dec_w 0 falls here while still weighing under op 269
//   (the dec separation, pinned below).
//   Lifecycle (probe-verified, probe-batch151 — same stamps as
//   probe-batch150, partition op 273 + op 239 vs op 248 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 273 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 273 answers 0/0; op 19 fuses cores as
//     pinned (page 1381, chrome 1283, fused 2664/1283) [titles
//     page-unfailediddecdecb / chrome-unfailediddecdecb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 273 page 160 at once, op 239 pinned 0, op 248
//     pinned 160 (partition 160+0==160), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 269 pinned 160
//     (img_id-gated twin), op 272 pinned 800 (natural-charge
//     separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 273 page 160
//     still, op 239 pinned 84, op 248 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 273 160 still
//     (op239 0, op248 160 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 273 nothing (160 still in full;
//     the failed record still charges its decoded bytes under
//     op239/op248, partition 160+84==244 against op248 at 244 —
//     NO nat term); dec-zero restamps on the FAILED record move
//     op 273 nothing (160 still from idx 0 alone) while the
//     dec-zero charge falls on BOTH sums (op239 0, op248 160 —
//     partition 160+0==160 holds beside op 272 + op 238 ==
//     800 == op 247);
//   - idx 0 restamped failed -> op 273 page 0, op 239/248
//     pinned 160/160 (partition 0+160==160; idx 1 at dec_h 0
//     falls out of both, beside op 272 + op 238 == 0+800==800);
//   - chrome failed nat 4x4 dec 2x6 -> op 273 chrome 0,
//     op 239/248 chrome pinned 48/48;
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
pathlib.Path("judges/multidoc/unfailediddecdecb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define273", s.count("#define DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES 273u"))
print("define272", s.count("#define DOC_IMAGE_UNFAILED_IDDEC_NAT_BYTES 272u"))
print("stale natdecb judge name", s.count("unfailedidnatdecb_route"))
print("IDDEC_DEC PAGE==160", s.count("DOC_IMAGE_UNFAILED_IDDEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("PAGE_CORE", "1381ULL" in s, "CHROME_CORE", "1283ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 272 page" in l or "op 272 chrome" in l:
        print("STALE272-PROTAG", i, l[:150])
