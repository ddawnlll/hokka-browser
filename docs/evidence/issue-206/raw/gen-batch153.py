#!/usr/bin/env python3
"""Batch153 RED judge generation (derived from batch152 judge).

Batch 153 = numeric op 275: UNFAILED img_id+both-dims-gated NATURAL
bytes (failed==0 && img_id!=0 && nat_w!=0 && nat_h!=0 && dec_w!=0
&& dec_h!=0, charge nat_w*nat_h*4) -- the both-dims twin of
batch152 op274, complement twin of op228 against parent op230.
Partition op275+op228==op230 on EVERY stamp (both-dims parent;
img_id-0/nat-zero/dec-zero stamps fall both sums alike, NO denial).

Derived from batch152 judge (unfailedidnatnatb, op274):
  - protagonist macro DOC_IMAGE_UNFAILED_IDNATNAT_BYTES (274) ->
    new DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES (275); protagonist
    check blocks relabelled op275; values stay 800/0 except the
    dec-zero stamps on the FAILED record where op275 stands at
    800 still (idx0 alone) -- same figures, gate differs: see
    REPL notes (op228/op230 fall to 0/800 there, op242/op244
    stand at 100/900).
  - titles unfailedidnatnatb -> unfailedidbothnatb (same length 17;
    fresh cores probe153: page 1382, chrome 1284, fused 2666).
  - save-progress: add op275 locals beside op274 locals.
Stage-label pairs derived from batch152 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidnatnatb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidnatnatb_route_doc_test.c", "unfailedidbothnatb_route_doc_test.c")
s = s.replace("unfailedidnatnatb", "unfailedidbothnatb")
s = s.replace("page274.png", "page275.png").replace("page2-274.png", "page2-275.png").replace("chrome274.png", "chrome275.png")

# --- protagonist define: add op275 after the op274 define ---
s = s.replace(
"""// Batch-152 unfailed-image img_id+natural-gated natural bytes (failed == 0
// with an img_id at natural dims, charging natural bytes).
#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u""",
"""// Batch-152 unfailed-image img_id+natural-gated natural bytes (failed == 0
// with an img_id at natural dims, charging natural bytes) (pinned
// predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u

// Batch-153 unfailed-image img_id+both-dims-gated natural bytes (failed == 0
// with an img_id at natural AND decoded dims, charging natural bytes).
#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u") == 1

# --- fresh cores: same-length titles (17), srcs 274->275 same length;
# probe153 measured page 1382 / chrome 1284 / fused 2666 ---
s = s.replace("page 1381 / chrome 1283 (probe-batch152).",
              "page 1382 / chrome 1284 (probe-batch153).")
s = s.replace("#define PAGE_CORE_FRESH    1381ULL", "#define PAGE_CORE_FRESH    1382ULL")
s = s.replace("#define CHROME_CORE_FRESH  1283ULL", "#define CHROME_CORE_FRESH  1284ULL")
assert s.count("#define PAGE_CORE_FRESH    1382ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1284ULL") == 1
# other 1381/1283/2664 mentions in code comments (not defines): replace
# only the fused/core figure mentions outside header (header rewritten below).
s = s.replace("page 1381, chrome 1283, fused 2664/1283", "page 1382, chrome 1284, fused 2666/1284")
s = s.replace("page core 1381, chrome core 1283, page fused", "page core 1382, chrome core 1284, page fused")
s = s.replace("op 19 under page selection 2664 = 1381+1283, chrome 1283", "op 19 under page selection 2666 = 1382+1284, chrome 1284")
s = s.replace("cores with no other term (page 2664 = 1381+1283, chrome", "cores with no other term (page 2666 = 1382+1284, chrome")

# --- protagonist token rewrite: relabel op 274 blocks, swap macro ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 274 page 800",
    "op 274 page 0",
    "op 274 chrome 0",
    "op 274 answers 0/0",
    "op 274 identical",
    "op 274 falls to 0",
    "op 274 stays 0",
    "op 274 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 274",
    "nonzero op 274",
    "op 274/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDNATNAT_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDNATNAT_BYTES", "DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDBOTHNAT refs:", s.count("DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES"))
print("IDNATNAT refs:", s.count("DOC_IMAGE_UNFAILED_IDNATNAT_BYTES"))

# --- save-progress vars: add op275 locals beside op274 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_both_nat_bytes" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_nat_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_both_nat_bytes,""")
# the far-args label says op 274 -> op 275 (that check block was the
# protagonist-macro block after swap; label fix via REPL below)

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 274 page 800 (unfailed record WITH an img_id AT NATURAL DIMS weighs its natural bytes here at once - the img_id+nat term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 242 pinned 0 (img_id+natural-gated natural-bytes twin), op 244 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin - value-identical here), op 273 pinned 160 (decoded-charge separation)",
 "op 275 page 800 (unfailed record WITH an img_id AT BOTH DIMS weighs its natural bytes here at once - the img_id+nat+dec terms admit it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 228 pinned 0 (img_id+both-dims natural-bytes twin), op 230 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 262 pinned 800 (both-dims natural-charge twin - value-identical here), op 274 pinned 800 (natural-gated twin - value-identical here), op 273 pinned 160 (decoded-charge separation)"),
("op 274 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, weighing its natural bytes), op 5 pinned 2 (complement separation: op 274 + op 242 == 900 == op 244, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 242 pinned 100 (img_id+natural-gated natural-bytes twin), op 244 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin), op 273 pinned 160 (decoded-charge separation)",
 "op 275 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at both dims, weighing its natural bytes), op 5 pinned 2 (complement separation: op 275 + op 228 == 900 == op 230, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 228 pinned 100 (img_id+both-dims natural-bytes twin), op 230 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin - value-identical here), op 273 pinned 160 (decoded-charge separation)"),
("op 274 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 244 falls to 800 with it; op 274 + op 242 == 800 == op 244 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 natural bytes under op 244 too falls both sums alike (its 36 natural bytes weigh under op 241/op 249 while standing 0 here), beside op 273 + op 239 == 160 == op 248 partitioning at 160 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 242 pinned 0 (img_id+natural-gated natural-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 268 pinned 800 (img_id-gated natural-charge twin), op 273 pinned 160 (decoded-charge twin)",
 "op 275 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 230 falls to 800 with it; op 275 + op 228 == 800 == op 230 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 natural bytes under op 230 too falls both sums alike (its 36 natural bytes weigh under op 241/op 249 while standing 0 here), beside op 274 + op 242 == 800 == op 244 partitioning at 800 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 228 pinned 0 (img_id+both-dims natural-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 230 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin)"),
("op 274 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; op 274 + op 242 == 800 == op 244 at 800 - the partition HOLDS at the nat_w-0 stamp, NO denial: the nat_w-0 failed record charging a zero natural term under op 242 too falls both sums alike (NO nat term in the octant twin op 273, whose 160 stands beside it) while op 273 + op 239 == 160 == op 248 partitions at 160 beside it and op 268 + op 225 == 800 == op 244 partitions at 800 - figures coincide on the nat charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 242 pinned 0 (img_id+natural-gated natural-bytes twin - zero nat term on the failed record), op 244 pinned 800, op 241 pinned 0 (natural-gated twin pinned), op 225 pinned 0 (img_id-gated twin pinned), op 249 pinned 800, op 268 pinned 800 (img_id-gated natural-charge twin)",
 "op 275 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; op 275 + op 228 == 800 == op 230 at 800 - the partition HOLDS at the nat_w-0 stamp, NO denial: the nat_w-0 failed record charging a zero natural term under op 228 too falls both sums alike (NO nat term in the octant twin op 273, whose 160 stands beside it) while op 274 + op 242 == 800 == op 244 partitions at 800 beside it and op 262 + op 233 == 800 == op 254 partitions at 800 - figures coincide on the nat charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 228 pinned 0 (img_id+both-dims natural-bytes twin - zero nat term on the failed record), op 230 pinned 800, op 241 pinned 0 (natural-gated twin pinned), op 225 pinned 0 (img_id-gated twin pinned), op 249 pinned 800, op 262 pinned 800 (both-dims natural-charge twin)"),
("op 274 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; op 274 + op 242 == 800 == op 244 at 800, the failed record charging a zero natural term under op 242 beside op 273 + op 239 == 160 == op 248 at 160 and op 268 + op 225 == 800 == op 244), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 242 pinned 0 (img_id+natural-gated natural-bytes twin - zero nat term), op 244 pinned 800 (partition 800+0==800), op 241 pinned 0, op 225 pinned 0, op 249 pinned 800, op 268 pinned 800 (img_id-gated natural-charge twin)",
 "op 275 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; op 275 + op 228 == 800 == op 230 at 800, the failed record charging a zero natural term under op 228 beside op 274 + op 242 == 800 == op 244 at 800 and op 262 + op 233 == 800 == op 254), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 228 pinned 0 (img_id+both-dims natural-bytes twin - zero nat term), op 230 pinned 800 (partition 800+0==800), op 241 pinned 0, op 225 pinned 0, op 249 pinned 800, op 262 pinned 800 (both-dims natural-charge twin)"),
("op 274 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800 in full; NO dec-nonzero terms here: the failed record still charges its natural bytes in full under op 242/op 244 (op 274 + op 242 == 900 == op 244 at 900, while op 273 + op 239 == 160 == op 248 stands at 160 beside it behind the dec-zero charge and op 268 + op 225 == 800 == op 244 partitions at 800 - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 242 pinned 100 (img_id+natural-gated natural-bytes twin stands in full, NO dec term here), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (img_id-gated natural-charge twin)",
 "op 275 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800 in full; the dec-zero charge falls on BOTH sums alike: op 228 falls to 0 and op 230 falls to 800 (op 275 + op 228 == 800 == op 230 at 800, while op 274 + op 242 == 900 == op 244 stands at 900 beside it - the failed record behind dec_w 0 still charges its natural bytes under op 242/op 244, NO dec term there; separated from op 274 here at the dec-zero stamp - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 228 pinned 0 (img_id+both-dims natural-bytes twin falls with the failed record behind dec_w 0), op 230 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100 (natural-gated twins stand in full - dec separation), op 244 pinned 900, op 249 pinned 900, op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin stands in full)"),
("op 274 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing 800; NO dec-nonzero terms here: the failed record stands in full under op 242/op 244, partition 800+100==900==op 244 holds beside op 273 + op 239 == 160 == op 248 at 160 behind the dec-zero charge and op 268 + op 225 == 800 == op 244 at 800), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 242 pinned 100 (img_id+natural-gated natural-bytes twin stands in full), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (img_id-gated natural-charge twin)",
 "op 275 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; the dec-zero charge falls on BOTH sums alike: op 228 stands at 0 and op 230 at 800, partition 800+0==800==op 230 holds beside op 274 + op 242 == 900 == op 244 at 900 behind the dec-zero charge (the failed record still charges under op 242/op 244 there) and op 262 + op 233 == 800 == op 254 at 800), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 228 pinned 0 (img_id+both-dims natural-bytes twin falls behind dec_h 0), op 230 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100, op 244 pinned 900, op 249 pinned 900, op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin stands in full)"),
("op 274 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 242/244 pinned 900/900 - idx 0 failed at nat 20x10 weighs under op 242/op 244, idx 1 failed nat 5x5 stands under both too behind dec_h 0 (NO dec terms here), partition 0+900==900 beside op 273 + op 239 == 0+160==160 == op 248 at 160 and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/273 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and decoded-bytes twins)",
 "op 275 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 228/230 pinned 800/800 - idx 0 failed at both dims nat 20x10 dec 5x8 weighs under op 228/op 230, idx 1 failed nat 5x5 behind dec_h 0 falls out of both sums behind the dec-zero charge, partition 0+800==800 beside op 274 + op 242 == 0+900==900 == op 244 at 900 (idx 1 still weighs there, NO dec term) and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/274 pinned 0/0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and natural-gated twins - op 274 falls with both records failed, its pair op 242 standing at 900)"),
("op 274 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 244 in chrome and 0+900==900 on page beside 0+160==160 on op 248 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 242/244 chrome pinned 64/64, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/273 chrome pinned 0/0/0, op 258 chrome pinned 0)",
 "op 275 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 230 in chrome and 0+800==800 on page beside 0+900==900 on op 244 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 228/230 chrome pinned 64/64, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/244 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 262/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0)"),
("op 274 answers 0/0 (fresh records stand at img_id 0 here - the img_id+nat separation at load)",
 "op 275 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load)"),
("op 274 identical from chrome selection (fresh figures)", "op 275 identical from chrome selection (fresh figures)"),
("op 274 identical from page selection (selection-independent)", "op 275 identical from page selection (selection-independent)"),
("op 274 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
 "op 275 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
("op 274 stays 0 while op 256 returns to 2 - the img_id+nat separation",
 "op 275 stays 0 while op 256 returns to 2 - the img_id+both separation"),
('"op 274 with unknown doc_id answers 0"', '"op 275 with unknown doc_id answers 0"'),
('"arg1/arg2/arg_bytes ignored for op 274: far-out-of-range args still answer standing figures"',
 '"arg1/arg2/arg_bytes ignored for op 275: far-out-of-range args still answer standing figures"'),
("op 274/counts/bytes/out_buf unmoved (page selection)", "op 275/counts/bytes/out_buf unmoved (page selection)"),
("nonzero op 274 identical from chrome selection (far args ignored)", "nonzero op 275 identical from chrome selection (far args ignored)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidbothnatb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+BOTH-DIMS-gated NATURAL BYTES resolve in
//            the named document (batch 153)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image
//   img_id+both-dims-gated natural bytes (the records whose host decode
//   stamp did not fail, which carry an adopted identity, and which
//   stand at natural AND decoded dims, weighed at natural dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-152
//   filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id family
//   (ops 243-248), the ungated totals (ops 249-255), the unfailed
//   record COUNT (batch 134, op 256), its natural-bytes twin (batch
//   135, op 257), its decoded-bytes twin (batch 136, op 258), its
//   decoded-count twin (batch 137, op 259), its natural-count twin
//   (batch 138, op 260), its both-dims-count twin (batch 139, op 261),
//   its both-dims-natural-bytes twin (batch 140, op 262), its
//   both-dims-decoded-bytes twin (batch 141, op 263), its
//   decoded-gated-natural-bytes twin (batch 142, op 264), its
//   decoded-gated-decoded-bytes twin (batch 143, op 265), its
//   natural-gated-decoded-bytes twin (batch 144, op 266), its
//   natural-gated-natural-bytes twin (batch 145, op 267), its
//   img_id-gated natural-bytes twin (batch 146, op 268), its
//   img_id-gated decoded-bytes twin (batch 147, op 269), its
//   img_id-gated count twin (batch 148, op 270), its
//   img_id+decoded-gated count twin (batch 149, op 271), its
//   img_id+decoded-gated natural-bytes twin (batch 150, op 272), its
//   img_id+decoded-gated decoded-bytes twin (batch 151, op 273) and
//   its img_id+natural-gated natural-bytes twin (batch 152, op 274)
//   — but a host auditing image adoption can weigh the unfailed
//   records at both dims without an identity term (op 262 — the
//   ungated twin: the same stamps weigh 800 there while weighing 800
//   here on the adopted record; separated structurally by the
//   img_id term here against the ungated charge there, and pinned
//   apart jointly by the img_id+both-dims-gated op 228 twin here
//   against the ungated charge there at the img_id-0 stamp), weigh
//   the unfailed records with an img_id without a natural-dims term
//   (op 268 — identical figures here where the unfailed record stands
//   at both dims; separated jointly by the op 228 twin here at the
//   nat-zero stamps), weigh the unfailed img_id+natural records at
//   natural dims (op 274 — the natural-gated twin: the same stamps
//   weigh 800 there while weighing 800 here on the adopted record;
//   separated jointly by the op 228 twin here at the dec-zero
//   stamps, where op 274 stands at 800 in full while op 228 falls
//   to 0 and op 230 falls to 800), weigh the unfailed
//   img_id+decoded records at natural dims (op 272 — identical
//   figures here where the unfailed record stands at both dims;
//   separated jointly by the op 228 twin here at the nat-zero
//   stamps, where op 272 charges a zero term while this sum stands
//   and op 230 falls to 800), weigh the unfailed img_id+decoded
//   records at decoded dims (op 273 — the same stamps weigh 160
//   there while weighing 800 here), weigh the FAILED records with
//   an img_id at both dims at natural dims (op 228 — the complement
//   itself: this sum resolves op 275 + op 228 against op 230 on
//   EVERY stamp, pinned 800+0==800 with the adopted record,
//   800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
//   800+0==800 at img_id 0 — the partition HOLDS, NO denial: the
//   img_id-0 failed record weighing 0 natural bytes under op 230
//   too falls both sums alike (its 36 natural bytes weigh under
//   op 241/op 249 while standing 0 here) — beside op 274 + op 242
//   == 800 == op 244 partitioning at 800 at the same stamps —
//   800+0==800 at nat_w 0 and nat_h 0 (the nat-zero charge falls on
//   BOTH sums alike: op 228 falls to 0 and op 230 falls to 800,
//   zero-term stamps, NO denial — unlike a dec-gated parent whose
//   failed record would still charge there) — 800+0==800 at
//   dec_w 0 and dec_h 0 (the dec-zero charge falls on BOTH sums
//   alike: op 228 falls to 0 and op 230 falls to 800, while
//   op 274 + op 242 == 900 == op 244 stands at 900 beside it — the
//   failed record behind dec 0 still charges its natural bytes
//   under op 242/op 244, NO dec terms there) — 0+800==800 with
//   idx 0 restamped failed (idx 0 failed at both dims weighs under
//   op 228/op 230, idx 1 failed behind dec_h 0 falls out of both
//   sums behind the dec-zero charge — beside op 274 + op 242 ==
//   0+900==900 == op 244 at 900, idx 1 still weighing there), and
//   0+64==64 in chrome), and weigh the adopted img_id+both-dims
//   records at natural dims (op 230 — the parent: the adopted idx 0
//   weighs the same 800 here at once — pinned overlap; the
//   img_id-0/nat-zero/dec-zero failed records fall out of op 230
//   too, so the partition holds everywhere) yet never how many
//   NATURAL bytes stand UNFAILED WITH an img_id AT BOTH DIMS,
//   because op 228 counts the failed complement, op 230 asks for no
//   failed word, op 262 asks for no identity term, op 268 asks for
//   no both-dims terms, op 274 asks for no decoded-dims term, and
//   op 273 charges decoded dims instead of natural dims.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 275 -> the UNFAILED image IMG_ID+BOTH-DIMS-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (the sum of nat_w*nat_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 AND nat_w != 0 AND
//                         nat_h != 0 AND dec_w != 0 AND dec_h != 0
//                         — the both-dims twin of batch-152
//                         op 274 (unfailed img_id+natural natural
//                         bytes) on the gate, exactly as
//                         `failed_id_nat_dec_natural_image_bytes`
//                         op 228 weighs on the failed
//                         img_id+both-dims gate and this sum twins
//                         op 228 on the failed word — the twentieth
//                         complement read in the family, arriving
//                         as the both-dims twin of batch 152's
//                         natural-gated twin)
//   Numeric op 275 is the next free slot after numeric op 274
//   (unfailed img_id+natural natural bytes, batch 152); numeric
//   ops 0-274 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 275 sums unfailed records with an img_id at both
//   dims at natural dims exactly as the failed word op 117, the
//   img_id word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified, probe-batch153.c/.log
//   op 228/op 230 pins): a fresh record at img_id 0 weighs zero here
//   while op 262 weighs its natural bytes at once (the img_id
//   separation pinned below), a failed record falls here while
//   op 230 still weighs it (the complement separation pinned below),
//   and an adopted not-failed record at both dims weighs here at
//   once (pinned overlap with op 230's first 800).
//   Decoded-dims terms here: an unfailed record at dec_w 0 falls
//   here (charging nothing) while still weighing under op 274 (the
//   dec separation, pinned below), and at nat_w 0 falls here while
//   still weighing under op 268 (the nat separation, pinned below).
//   Lifecycle (probe-verified, probe-batch153 — same stamps as
//   probe-batch152, partition op 275 + op 228 vs op 230 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 275 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 275 answers 0/0; op 19 fuses cores as
//     pinned (page 1382, chrome 1284, fused 2666/1284) [titles
//     page-unfailedidbothnatb / chrome-unfailedidbothnatb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 275 page 800 at once, op 228 pinned 0, op 230
//     pinned 800 (partition 800+0==800), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 262 pinned 800
//     (both-dims twin), op 274 pinned 800 (natural-gated twin),
//     op 273 pinned 160 (decoded-charge separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 275 page 800
//     still, op 228 pinned 100, op 230 pinned 900
//     (partition 800+100==900);
//   - img0 restamp on the failed record: op 275 800 still
//     (op228 0, op230 800 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 275 nothing (800 still in full —
//     the nat-zero charge falls on BOTH sums alike:
//     op228/op230 fall to 0/800 behind the zero term); dec-zero
//     restamps on the FAILED record move op 275 nothing (800
//     still from idx 0 alone) while the failed record falls out
//     of BOTH sums here (op228 0, op230 800 — partition
//     800+0==800, beside op 274 + op 242 == 900 == op 244 where
//     the failed record still charges its natural bytes in full,
//     NO dec term there — the dec separation);
//   - idx 0 restamped failed -> op 275 page 0, op 228/230
//     pinned 800/800 (partition 0+800==800; idx 1 behind
//     dec_h 0 falls out of both sums — beside op 274 + op 242
//     == 0+900==900, idx 1 still weighing there);
//   - chrome failed nat 4x4 dec 2x6 -> op 275 chrome 0,
//     op 228/230 chrome pinned 64/64;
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
pathlib.Path("judges/multidoc/unfailedidbothnatb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define275", s.count("#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u"))
print("define274", s.count("#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u"))
print("stale natnatb judge name", s.count("unfailedidnatnatb_route"))
print("IDBOTHNAT PAGE==800", s.count("DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("PAGE_CORE", "1382ULL" in s, "CHROME_CORE", "1284ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 274 page" in l or "op 274 chrome" in l:
        # allowed only inside op275 labels as "+ twins" references? protagonist labels must be gone
        print("CHECK274-PROTAG", i, l[:170])
