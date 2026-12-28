#!/usr/bin/env python3
"""Batch154 RED judge generation (derived from batch153 judge).

Batch 154 = numeric op 276: UNFAILED img_id+both-dims-gated DECODED
bytes (failed==0 && img_id!=0 && nat_w!=0 && nat_h!=0 && dec_w!=0
&& dec_h!=0, charge dec_w*dec_h*4) -- the decoded-charge twin of
batch153 op275, complement twin of op229 against parent op231.
Partition op276+op229==op231 on EVERY stamp (both-dims parent;
img_id-0/nat-zero/dec-zero stamps fall both sums alike, NO denial).

Derived from batch153 judge (unfailedidbothnatb, op275):
  - protagonist macro DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES (275) ->
    new DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES (276); protagonist
    check blocks relabelled op276; values 160/0 in place of 800/0;
    twin/parent pins 228/230 -> 229/231 (100/900 -> 84/244,
    64/64 -> 48/48); charge twin op275 pinned beside op263.
  - titles unfailedidbothnatb -> unfailedidbothdecb (same length 17;
    fresh cores probe154: page 1382, chrome 1284, fused 2666).
  - save-progress: add op276 locals beside op275 locals.
Stage-label pairs derived from batch153 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib,re

old = pathlib.Path("judges/multidoc/unfailedidbothnatb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidbothnatb_route_doc_test.c", "unfailedidbothdecb_route_doc_test.c")
s = s.replace("unfailedidbothnatb", "unfailedidbothdecb")
s = s.replace("page275.png", "page276.png").replace("page2-275.png", "page2-276.png").replace("chrome275.png", "chrome276.png")

# --- protagonist define: add op276 after the op275 define ---
s = s.replace(
"""// Batch-153 unfailed-image img_id+both-dims-gated natural bytes (failed == 0
// with an img_id at natural AND decoded dims, charging natural bytes).
#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u""",
"""// Batch-153 unfailed-image img_id+both-dims-gated natural bytes (failed == 0
// with an img_id at natural AND decoded dims, charging natural bytes)
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u

// Batch-154 unfailed-image img_id+both-dims-gated decoded bytes (failed == 0
// with an img_id at natural AND decoded dims, charging decoded bytes).
#define DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES 276u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES 276u") == 1

# --- fresh cores: same-length titles (17), srcs 275->276 same length;
# probe154 measured page 1382 / chrome 1284 / fused 2666 (already pinned) ---
assert s.count("#define PAGE_CORE_FRESH    1382ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1284ULL") == 1

# --- protagonist token rewrite: relabel op 275 blocks, swap macro ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 275 page 160",
    "op 275 page 0",
    "op 275 chrome 0",
    "op 275 answers 0/0",
    "op 275 identical",
    "op 275 falls to 0",
    "op 275 stays 0",
    "op 275 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 275",
    "nonzero op 275",
    "op 275/counts/bytes/out_buf",
]
# labels currently say 800; fragment walk uses the current label text
PROTAG_FRAGMENTS = [f.replace("160", "800") for f in PROTAG_FRAGMENTS]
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
            if "DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES", "DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDBOTHDEC refs:", s.count("DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES"))
print("IDBOTHNAT refs:", s.count("DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES"))

# --- values: protagonist == 800 -> == 160 inside protagonist blocks only.
# Protagonist blocks are the check( ... DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES
# occurrences; their == 800 figure sits on the first line of each block.
s = s.replace("DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 0, 0, 0) == 800",
              "DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160")
print("protag160:", s.count("DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))

# --- save-progress vars: add op276 locals beside op275 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_both_dec_bytes" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_nat_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_both_dec_bytes,""")
# after protagonist swap the far-args check uses page_unfailed_id_nat_nat_bytes
# (op274 locals from batch152) -- retarget to the new op276 locals:
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_nat_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_both_dec_bytes,""")
assert "page_unfailed_id_both_dec_bytes &&" in s

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 275 page 800 (unfailed record WITH an img_id AT BOTH DIMS weighs its natural bytes here at once - the img_id+nat+dec terms admit it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 228 pinned 0 (img_id+both-dims natural-bytes twin), op 230 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 262 pinned 800 (both-dims natural-charge twin - value-identical here), op 274 pinned 800 (natural-gated twin - value-identical here), op 273 pinned 160 (decoded-charge separation)",
 "op 276 page 160 (unfailed record WITH an img_id AT BOTH DIMS weighs its decoded bytes here at once - the img_id+nat+dec terms admit it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 229 pinned 0 (img_id+both-dims decoded-bytes twin), op 231 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 263 pinned 160 (both-dims decoded-charge twin - value-identical here), op 275 pinned 800 (natural-charge twin separation), op 273 pinned 160 (decoded-gated decoded-charge twin - value-identical here)"),
("op 275 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at both dims, weighing its natural bytes), op 5 pinned 2 (complement separation: op 275 + op 228 == 900 == op 230, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 228 pinned 100 (img_id+both-dims natural-bytes twin), op 230 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin - value-identical here), op 273 pinned 160 (decoded-charge separation)",
 "op 276 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at both dims, weighing its decoded bytes), op 5 pinned 2 (complement separation: op 276 + op 229 == 244 == op 231, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 229 pinned 84 (img_id+both-dims decoded-bytes twin), op 231 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 263 pinned 160 (both-dims decoded-charge twin), op 275 pinned 800 (natural-charge twin separation), op 273 pinned 160 (decoded-gated decoded-charge twin - value-identical here)"),
("op 275 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 230 falls to 800 with it; op 275 + op 228 == 800 == op 230 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 natural bytes under op 230 too falls both sums alike (its 36 natural bytes weigh under op 241/op 249 while standing 0 here), beside op 274 + op 242 == 800 == op 244 partitioning at 800 and op 269 + op 224 == 160 == op 245 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 228 pinned 0 (img_id+both-dims natural-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 230 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin)",
 "op 276 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 231 falls to 160 with it; op 276 + op 229 == 160 == op 231 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 decoded bytes under op 231 too falls both sums alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 here), beside op 275 + op 228 == 800 == op 230 partitioning at 800 and op 273 + op 239 == 160 == op 248 partitioning at 160), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 229 pinned 0 (img_id+both-dims decoded-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 231 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 263 pinned 160 (both-dims decoded-charge twin), op 275 pinned 800 (natural-charge twin separation)"),
("op 275 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; op 275 + op 228 == 800 == op 230 at 800 - the partition HOLDS at the nat_w-0 stamp, NO denial: the nat_w-0 failed record charging a zero natural term under op 228 too falls both sums alike (NO nat term in the octant twin op 273, whose 160 stands beside it) while op 274 + op 242 == 800 == op 244 partitions at 800 beside it and op 262 + op 233 == 800 == op 254 partitions at 800 - figures coincide on the nat charge, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 228 pinned 0 (img_id+both-dims natural-bytes twin - zero nat term on the failed record), op 230 pinned 800, op 241 pinned 0 (natural-gated twin pinned), op 225 pinned 0 (img_id-gated twin pinned), op 249 pinned 800, op 262 pinned 800 (both-dims natural-charge twin)",
 "op 276 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 160; op 276 + op 229 == 160 == op 231 at 160 - the partition HOLDS at the nat_w-0 stamp, NO denial: the nat_w-0 failed record excluded by the nat term under op 229 too falls both sums alike (its 84 decoded bytes weigh under op 239/op 248 while standing 0 here) while op 275 + op 228 == 800 == op 230 partitions at 800 beside it and op 273 + op 239 == 244 == op 248 partitions at 244 beside the nat separation - figures coincide on the dec charge for idx 0 alone, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 229 pinned 0 (img_id+both-dims decoded-bytes twin falls with the failed record at nat_w 0), op 231 pinned 160, op 241 pinned 0 (natural-gated twin pinned), op 225 pinned 0 (img_id-gated twin pinned), op 249 pinned 800, op 263 pinned 160 (both-dims decoded-charge twin)"),
("op 275 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; op 275 + op 228 == 800 == op 230 at 800, the failed record charging a zero natural term under op 228 beside op 274 + op 242 == 800 == op 244 at 800 and op 262 + op 233 == 800 == op 254), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 228 pinned 0 (img_id+both-dims natural-bytes twin - zero nat term), op 230 pinned 800 (partition 800+0==800), op 241 pinned 0, op 225 pinned 0, op 249 pinned 800, op 262 pinned 800 (both-dims natural-charge twin)",
 "op 276 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 160; op 276 + op 229 == 160 == op 231 at 160, the failed record excluded by the nat_h term under op 229 beside op 275 + op 228 == 800 == op 230 at 800 and op 273 + op 239 == 244 == op 248), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 229 pinned 0 (img_id+both-dims decoded-bytes twin falls at nat_h 0), op 231 pinned 160 (partition 160+0==160), op 241 pinned 0, op 225 pinned 0, op 249 pinned 800, op 263 pinned 160 (both-dims decoded-charge twin)"),
("op 275 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800 in full; the dec-zero charge falls on BOTH sums alike: op 228 falls to 0 and op 230 falls to 800 (op 275 + op 228 == 800 == op 230 at 800, while op 274 + op 242 == 900 == op 244 stands at 900 beside it - the failed record behind dec_w 0 still charges its natural bytes under op 242/op 244, NO dec term there; separated from op 274 here at the dec-zero stamp - the dec separation pinned here), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 228 pinned 0 (img_id+both-dims natural-bytes twin falls with the failed record behind dec_w 0), op 230 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100 (natural-gated twins stand in full - dec separation), op 244 pinned 900, op 249 pinned 900, op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin stands in full)",
 "op 276 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 160 in full; the dec-zero charge falls on BOTH sums alike: op 229 falls to 0 and op 231 falls to 160 (op 276 + op 229 == 160 == op 231 at 160, while op 273 + op 239 == 160 == op 248 stands at 160 beside it with op 239 at 0 and op 245 == 160 beside it - the dec separation pinned here; the failed record behind dec_w 0 still charges its natural bytes under op 228/op 230, op 275 stands at 800 there), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 229 pinned 0 (img_id+both-dims decoded-bytes twin falls with the failed record behind dec_w 0), op 231 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100 (natural-gated twins stand in full - dec separation), op 244 pinned 900, op 249 pinned 900, op 263 pinned 160 (both-dims decoded-charge twin), op 275 pinned 800 (natural-charge twin stands in full)"),
("op 275 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 800; the dec-zero charge falls on BOTH sums alike: op 228 stands at 0 and op 230 at 800, partition 800+0==800==op 230 holds beside op 274 + op 242 == 900 == op 244 at 900 behind the dec-zero charge (the failed record still charges under op 242/op 244 there) and op 262 + op 233 == 800 == op 254 at 800), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 228 pinned 0 (img_id+both-dims natural-bytes twin falls behind dec_h 0), op 230 pinned 800 (partition 800+0==800), op 241/242 pinned 100/100, op 244 pinned 900, op 249 pinned 900, op 262 pinned 800 (both-dims natural-charge twin), op 274 pinned 800 (natural-gated twin stands in full)",
 "op 276 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at both dims weighing 160; the dec-zero charge falls on BOTH sums alike: op 229 stands at 0 and op 231 at 160, partition 160+0==160==op 231 holds beside op 273 + op 239 == 160 == op 248 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 228/op 230 there, op 275 at 800) and op 275 + op 228 == 800 == op 230 at 800), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 229 pinned 0 (img_id+both-dims decoded-bytes twin falls behind dec_h 0), op 231 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 244 pinned 900, op 249 pinned 900, op 263 pinned 160 (both-dims decoded-charge twin), op 275 pinned 800 (natural-charge twin stands in full)"),
("op 275 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 228/230 pinned 800/800 - idx 0 failed at both dims nat 20x10 dec 5x8 weighs under op 228/op 230, idx 1 failed nat 5x5 behind dec_h 0 falls out of both sums behind the dec-zero charge, partition 0+800==800 beside op 274 + op 242 == 0+900==900 == op 244 at 900 (idx 1 still weighs there, NO dec term) and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/274 pinned 0/0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and natural-gated twins - op 274 falls with both records failed, its pair op 242 standing at 900)",
 "op 276 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 229/231 pinned 160/160 - idx 0 failed at both dims nat 20x10 dec 5x8 weighs under op 229/op 231, idx 1 failed nat 5x5 behind dec_h 0 falls out of both sums behind the dec-zero charge, partition 0+160==160 beside op 275 + op 228 == 0+800==800 == op 230 at 800 (idx 1 still falls there) and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/275 pinned 0/0/0/0/0 (both-dims, decoded-gated, natural-charge, decoded-charge and natural twins - op 275 falls with both records failed, its pair op 228 standing at 800)"),
("op 275 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 230 in chrome and 0+800==800 on page beside 0+900==900 on op 244 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 228/230 chrome pinned 64/64, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/244 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 262/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0)",
 "op 276 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 231 in chrome and 0+160==160 on page beside 0+800==800 on op 230 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, img_id-gated and img_id+decoded count twins; op 229/231 chrome pinned 48/48, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 228/230 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 263/265/269/275 chrome pinned 0/0/0/0, op 258 chrome pinned 0)"),
("op 275 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load)",
 "op 276 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load)"),
("op 275 identical from chrome selection (fresh figures)", "op 276 identical from chrome selection (fresh figures)"),
("op 275 identical from page selection (selection-independent)", "op 276 identical from page selection (selection-independent)"),
("op 275 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
 "op 276 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
("op 275 stays 0 while op 256 returns to 2 - the img_id+both separation",
 "op 276 stays 0 while op 256 returns to 2 - the img_id+both separation"),
('"op 275 with unknown doc_id answers 0"', '"op 276 with unknown doc_id answers 0"'),
('"arg1/arg2/arg_bytes ignored for op 275: far-out-of-range args still answer standing figures"',
 '"arg1/arg2/arg_bytes ignored for op 276: far-out-of-range args still answer standing figures"'),
("op 275/counts/bytes/out_buf unmoved (page selection)", "op 276/counts/bytes/out_buf unmoved (page selection)"),
("nonzero op 275 identical from chrome selection (far args ignored)", "nonzero op 276 identical from chrome selection (far args ignored)"),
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
// judges/multidoc/unfailedidbothdecb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+BOTH-DIMS-gated DECODED BYTES resolve in
//            the named document (batch 154)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image
//   img_id+both-dims-gated decoded bytes (the records whose host decode
//   stamp did not fail, which carry an adopted identity, and which
//   stand at natural AND decoded dims, weighed at decoded dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-153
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
//   img_id+decoded-gated decoded-bytes twin (batch 151, op 273), its
//   img_id+natural-gated natural-bytes twin (batch 152, op 274) and
//   its img_id+both-dims-gated natural-bytes twin (batch 153, op 275)
//   — but a host auditing image adoption can weigh the unfailed
//   records at both dims without an identity term (op 263 — the
//   ungated twin: the same stamps weigh 160 there while weighing 160
//   here on the adopted record; separated structurally by the
//   img_id term here against the ungated charge there, and pinned
//   apart jointly by the img_id+both-dims-gated op 229 twin here
//   against the ungated charge there at the img_id-0 stamp), weigh
//   the unfailed records with an img_id at both dims at natural dims
//   (op 275 — the natural-charge twin: the same stamps weigh 800
//   there while weighing 160 here), weigh the unfailed
//   img_id+decoded records at decoded dims (op 273 — the
//   decoded-gated twin: the same stamps weigh 160 there while
//   weighing 160 here on the adopted record; separated jointly by
//   the op 229 twin here at the nat-zero stamps, where op 273 still
//   charges the failed record's decoded bytes under op 239/op 248
//   while op 229/op 231 fall to 0/160), weigh the unfailed
//   img_id+natural records at decoded dims (op 266 — the
//   natural-gated twin has no img_id term, separated structurally),
//   weigh the FAILED records with an img_id at both dims at decoded
//   dims (op 229 — the complement itself: this sum resolves
//   op 276 + op 229 against op 231 on EVERY stamp, pinned
//   160+0==160 with the adopted record, 160+84==244 with one record
//   failed at nat 5x5 dec 3x7 img 9, 160+0==160 at img_id 0 — the
//   partition HOLDS, NO denial: the img_id-0 failed record weighing
//   0 decoded bytes under op 231 too falls both sums alike (its 24
//   decoded bytes weigh under op 236/op 250 while standing 0 here)
//   — beside op 275 + op 228 == 800 == op 230 partitioning at 800 at
//   the same stamps — 160+0==160 at nat_w 0 and nat_h 0 (the
//   nat-zero charge falls on BOTH sums alike: op 229 falls to 0 and
//   op 231 falls to 160, zero-term stamps, NO denial — unlike a
//   dec-gated parent whose failed record would still charge there)
//   — 160+0==160 at dec_w 0 and dec_h 0 (the dec-zero charge falls on
//   BOTH sums alike: op 229 falls to 0 and op 231 falls to 160, while
//   op 273 + op 239 == 160 == op 248 stands at 160 beside it with
//   op 239 at 0 — the dec separation pinned here) — 0+160==160 with
//   idx 0 restamped failed (idx 0 failed at both dims weighs under
//   op 229/op 231, idx 1 failed behind dec_h 0 falls out of both
//   sums behind the dec-zero charge — beside op 275 + op 228 ==
//   0+800==800 == op 230 at 800, idx 1 still falling there), and
//   0+48==48 in chrome), and weigh the adopted img_id+both-dims
//   records at decoded dims (op 231 — the parent: the adopted idx 0
//   weighs the same 160 here at once — pinned overlap; the
//   img_id-0/nat-zero/dec-zero failed records fall out of op 231
//   too, so the partition holds everywhere) yet never how many
//   DECODED bytes stand UNFAILED WITH an img_id AT BOTH DIMS,
//   because op 229 counts the failed complement, op 231 asks for no
//   failed word, op 263 asks for no identity term, op 269 asks for
//   no both-dims terms, op 273 asks for no natural-dims term, and
//   op 275 charges natural dims instead of decoded dims.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 276 -> the UNFAILED image IMG_ID+BOTH-DIMS-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 AND nat_w != 0 AND
//                         nat_h != 0 AND dec_w != 0 AND dec_h != 0
//                         — the decoded-charge twin of batch-153
//                         op 275 (unfailed img_id+both-dims natural
//                         bytes) on the charge, exactly as
//                         `failed_id_nat_dec_decoded_image_bytes`
//                         op 229 weighs on the failed
//                         img_id+both-dims gate and this sum twins
//                         op 229 on the failed word — the twenty-first
//                         complement read in the family, arriving
//                         as the decoded-charge twin of batch 153's
//                         both-dims twin)
//   Numeric op 276 is the next free slot after numeric op 275
//   (unfailed img_id+both-dims natural bytes, batch 153); numeric
//   ops 0-275 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 276 sums unfailed records with an img_id at both
//   dims at decoded dims exactly as the failed word op 117, the
//   img_id word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified, probe-batch154.c/.log
//   op 229/op 231 pins): a fresh record at img_id 0 weighs zero here
//   while op 263 weighs its decoded bytes at once (the img_id
//   separation pinned below), a failed record falls here while
//   op 231 still weighs it (the complement separation pinned below),
//   and an adopted not-failed record at both dims weighs here at
//   once (pinned overlap with op 231's first 160).
//   Decoded-dims terms here: an unfailed record at dec_w 0 falls
//   here (charging nothing) while its natural bytes still weigh
//   under op 275 (the dec separation, pinned below), and at nat_w 0
//   falls here while still weighing under op 273 (the nat
//   separation, pinned below).
//   Lifecycle (probe-verified, probe-batch154 — same stamps as
//   probe-batch153, partition op 276 + op 229 vs op 231 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 276 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 276 answers 0/0; op 19 fuses cores as
//     pinned (page 1382, chrome 1284, fused 2666/1284) [titles
//     page-unfailedidbothdecb / chrome-unfailedidbothdecb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 276 page 160 at once, op 229 pinned 0, op 231
//     pinned 160 (partition 160+0==160), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 263 pinned 160
//     (both-dims twin), op 275 pinned 800 (natural-charge twin),
//     op 273 pinned 160 (decoded-gated twin);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 276 page 160
//     still, op 229 pinned 84, op 231 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 276 160 still
//     (op229 0, op231 160 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 276 nothing (160 still in full —
//     the nat-zero charge falls on BOTH sums alike:
//     op229/op231 fall to 0/160 behind the nat term); dec-zero
//     restamps on the FAILED record move op 276 nothing (160
//     still from idx 0 alone) while the failed record falls out
//     of BOTH sums here (op229 0, op231 160 — partition
//     160+0==160, beside op 275 + op 228 == 800 == op 230 where
//     the failed record still charges its natural bytes in full,
//     NO dec term there on the charge — the dec separation);
//   - idx 0 restamped failed -> op 276 page 0, op 229/231
//     pinned 160/160 (partition 0+160==160; idx 1 behind
//     dec_h 0 falls out of both sums — beside op 275 + op 228 ==
//     0+800==800);
//   - chrome failed nat 4x4 dec 2x6 -> op 276 chrome 0,
//     op 229/231 chrome pinned 48/48;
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
pathlib.Path("judges/multidoc/unfailedidbothdecb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define276", s.count("#define DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES 276u"))
print("define275", s.count("#define DOC_IMAGE_UNFAILED_IDBOTHNAT_BYTES 275u"))
print("stale bothnatb judge name", s.count("unfailedidbothnatb_route"))
print("IDBOTHDEC PAGE==160", s.count("DOC_IMAGE_UNFAILED_IDBOTHDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("PAGE_CORE", "1382ULL" in s, "CHROME_CORE", "1284ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 275 page" in l or "op 275 chrome" in l:
        print("CHECK275-PROTAG", i, l[:170])
