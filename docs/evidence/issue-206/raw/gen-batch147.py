#!/usr/bin/env python3
"""Batch147 RED judge generation: op269 = unfailed IMG_ID-gated DECODED bytes.

Derived from batch146 judge (unfailedidnatb, op268 unfailed img_id-gated
NATURAL bytes). Transformations:
  - protagonist op268 (natural charge 800) -> op269 (decoded charge 160):
    define IDNAT 268 kept as pinned predecessor, new define IDDEC 269;
    protagonist checks now assert op269 == 160 where op268 asserted 800,
    complement/parent pins op225->op224 (failed decoded) and op244->op245
    (with-img_id decoded); values probe-verified in probe-batch147.log.
  - partition op269+op224==op245 on EVERY stamp (the img_id-0 failed record
    weighs 0 under op245 too -- NO denial beside op268+op225==800==op244
    and op249's 836 at img_id 0 / op250's 184).
  - fresh cores with new titles: page 1378 / chrome 1280 (unchanged byte
    counts: titles same length unfailediddecb vs unfailedidnatb --
    probe-batch147.log after-loads 19=2658 208=1378/1280 confirms).
Non-protagonist numeric pins are untouched (they already pin op224/op245).
"""
import pathlib, re

old = pathlib.Path("judges/multidoc/unfailedidnatb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidnatb_route_doc_test.c", "unfailediddecb_route_doc_test.c")
s = s.replace("unfailedidnatb", "unfailediddecb")
s = s.replace("page268.png", "page269.png").replace("page2-268.png", "page2-269.png").replace("chrome268.png", "chrome269.png")

# --- protagonist define: add op269 after the op268 define ---
s = s.replace(
"""// Batch-146 unfailed-image img_id-gated natural bytes (failed == 0 with an img_id).
#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 268u""",
"""// Batch-146 unfailed-image img_id-gated natural bytes (failed == 0 with an img_id)
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 268u

// Batch-147 unfailed-image img_id-gated decoded bytes (failed == 0 with an img_id).
#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u") == 1

# --- protagonist checks: DOC_IMAGE_UNFAILED_IDNAT_BYTES -> DOC_IMAGE_UNFAILED_IDDEC_BYTES
#     in check() assertions that assert the protagonist figure (== 800 / == 0).
# Strategy: replace the token in the protagonist check blocks only.
# The protagonist blocks are the check(...) calls whose label contains
# "op 268 page" / "op 268 chrome" / "op 268 answers" / "op268" generic labels.
# Simpler robust approach: for every line, if it contains
# DOC_IMAGE_UNFAILED_IDNAT_BYTES and (== 800 or == 0) keep it as the pinned
# predecessor UNLESS the enclosing check label (next string line) mentions
# "op 268 page/answers/falls/stays/identical" as the protagonist.
# To keep this auditable, do targeted block replacements by label string.
lines = s.split("\n")
# Find protagonist check blocks by their label fragments and rewrite the
# DOC_IMAGE_UNFAILED_IDNAT_BYTES token inside the preceding check(...) call.
PROTAG_FRAGMENTS = [
    "op 268 page 800",
    "op 268 page 0",
    "op 268 chrome 0",
    "op 268 answers 0/0",
    "op 268 identical",
    "op 268 falls to 0",
    "op 268 stays 0",
    "op 268 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 268",
    "nonzero op 268",
    "op 268/counts/bytes/out_buf",
]
# We walk backwards from each label line to the nearest "check(" and rewrite
# IDNAT token -> IDDEC token within that call, and 800 -> 160 for == 800.
count_blocks = 0
for frag in PROTAG_FRAGMENTS:
    idxs = [i for i, l in enumerate(lines) if frag in l]
    for li in idxs:
        # search backwards for the check( opening this call
        j = li
        while j >= 0 and "check(" not in lines[j]:
            j -= 1
        if j < 0:
            print("NOCHECK for", frag); continue
        # rewrite lines j..li
        changed = False
        for k in range(j, li + 1):
            if "DOC_IMAGE_UNFAILED_IDNAT_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDNAT_BYTES", "DOC_IMAGE_UNFAILED_IDDEC_BYTES")
                changed = True
            # protagonist figure 800 -> 160 only on lines that also carry the IDDEC token
            if "DOC_IMAGE_UNFAILED_IDDEC_BYTES" in lines[k] and "== 800" in lines[k]:
                lines[k] = lines[k].replace("== 800", "== 160")
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDDEC refs:", s.count("DOC_IMAGE_UNFAILED_IDDEC_BYTES"))
print("IDNAT refs:", s.count("DOC_IMAGE_UNFAILED_IDNAT_BYTES"))

# --- stage-label replacements (mirror gen-batch146 REPL style) ---
REPL = [
 # stage A adopted
 ("op 268 page 800 (unfailed record WITH an img_id weighs its natural bytes here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 225 pinned 0 (img_id-gated natural-bytes twin), op 244 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 257/262/267 pinned 800/800/800 (ungated, both-dims and natural-gated twin overlap), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)",
  "op 269 page 160 (unfailed record WITH an img_id weighs its decoded bytes here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 224 pinned 0 (img_id-gated decoded-bytes twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 258/263/265 pinned 160/160/160 (ungated, both-dims and decoded-gated twin overlap), op 259 pinned 1 (count twin), op 268 pinned 800 (charge separation)"),
 # stage B idx1 failed
 ("op 268 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 268 + op 225 == 900 == op 244, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 225 pinned 100 (img_id-gated natural-bytes twin), op 244 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 257/262/267 pinned 800/800/800 (twin overlap), op 260 pinned 1 (count twin)",
  "op 269 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 269 + op 224 == 244 == op 245, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 224 pinned 84 (img_id-gated decoded-bytes twin), op 245 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 258/263/265 pinned 160/160/160 (twin overlap), op 259 pinned 1 (count twin)"),
 # stage C img0 failed
 ("op 268 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 244 falls to 800 with it; op 268 + op 225 == 800 == op 244 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 225/op 244 - the pinned img_id separation), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 225 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)",
  "op 269 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 245 falls to 160 with it; op 269 + op 224 == 160 == op 245 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 268 + op 225 == 800 == op 244 at 800 / op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 224/op 245 - the pinned img_id separation; the img_id-0 failed record's 24 decoded bytes weigh under op 236/op 250 (24/184) while standing 0 under op 224/op 245/op 269 alike), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 224 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 245 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 268 pinned 800 (charge separation)"),
 # stage D nat0x5
 ("op 268 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 800 natural; op 268 + op 225 == 800 == op 244 at 800 - the partition HOLDS at a zero term, NO denial: the failed record charges 0 under op 225/op 244 alike while op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 0 (img_id-gated twin falls with the nat term), op 244 pinned 800, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 266 pinned 160 (decoded-charge twin)",
  "op 269 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 160 decoded; op 269 + op 224 == 244 == op 245 at 244 - the partition HOLDS and the complement stands in full: the failed record still weighs its 84 decoded bytes under op 224/op 245 (NO nat term here) while op 268 + op 225 == 800 == op 244 partitions at 800 and op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 84 (img_id-gated twin stands in full - NO nat term here), op 245 pinned 244, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 268 pinned 800 (natural-charge twin)"),
 # stage E nat5x0
 ("op 268 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition 800+0==800), op 241/242 pinned 0/0, op 249 pinned 800, op 266 pinned 160",
  "op 269 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 84 (img_id-gated twin stands in full), op 245 pinned 244 (partition 160+84==244), op 241/242 pinned 0/0, op 249 pinned 800, op 268 pinned 800 (natural-charge twin)"),
 # stage F dec0x9 (protagonist STANDS: dec-zero is on the FAILED record)
 ("op 268 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 100 (img_id-gated twin stands in full - NO dec term here, the dec separation inverted), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 266 pinned 160 (decoded-charge twin)",
  "op 269 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 160 decoded in full - the dec-zero charge falls on the complement: op 224 falls to 0 and op 245 falls to 160 (zero-term stamps, NO denial: op 269 + op 224 == 160 == op 245 at 160 while op 268 + op 225 == 900 == op 244 partitions at 900 beside it), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 0 (img_id-gated twin falls with the dec term), op 245 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (natural-charge twin stands in full - NO dec term there)"),
 # stage G dec3x0
 ("op 268 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 100 (img_id-gated twin), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 266 pinned 160 (decoded-charge twin)",
  "op 269 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 0 (img_id-gated twin falls with the dec term), op 245 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (natural-charge twin)"),
 # stage H restamp failed
 ("op 268 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 225/244 pinned 900/900, partition 0+900==900), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 257/262/266/267 pinned 0/0/0/0 (natural-charge, both-dims, decoded-charge and natural-gated twins)",
  "op 269 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 224/245 pinned 160/160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 258/263/265/268 pinned 0/0/0/0 (decoded-charge, both-dims, decoded-gated and natural-charge twins)"),
 # chrome mirror
 ("op 268 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 244 in chrome and 0+900==900 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 225/244 chrome pinned 64/64, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 266/267 chrome pinned 0/0, op 257 chrome pinned 0)",
  "op 269 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 245 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 224/245 chrome pinned 48/48, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/268 chrome pinned 0/0, op 258 chrome pinned 0)"),
 # generics
 ("op 268 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)",
  "op 269 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)"),
 ("op 268 identical from chrome selection (fresh figures)", "op 269 identical from chrome selection (fresh figures)"),
 ("op 268 identical from page selection (selection-independent)", "op 269 identical from page selection (selection-independent)"),
 ("op 268 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
  "op 269 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
 ("op 268 stays 0 while op 256 returns to 2 - the img_id separation); chrome pinned 0",
  "op 269 stays 0 while op 256 returns to 2 - the img_id separation); chrome pinned 0"),
 ("op 268 stays 0 while op 256 returns to 2 - the img_id separation",
  "op 269 stays 0 while op 256 returns to 2 - the img_id separation"),
 ('"op 268 with unknown doc_id answers 0"', '"op 269 with unknown doc_id answers 0"'),
 ('"arg1/arg2/arg_bytes ignored for op 268: far-out-of-range args still answer standing figures"',
  '"arg1/arg2/arg_bytes ignored for op 269: far-out-of-range args still answer standing figures"'),
 ("op 268/counts/bytes/out_buf unmoved (page selection)", "op 269/counts/bytes/out_buf unmoved (page selection)"),
 ("nonzero op 268 identical from chrome selection (far args ignored)", "nonzero op 269 identical from chrome selection (far args ignored)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:110]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailediddecb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID-gated DECODED BYTES resolve in
//            the named document (batch 147)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id-gated
//   decoded bytes (the records whose host decode stamp did not fail
//   and which carry an adopted identity, weighed at decoded dims) has
//   no aggregate read on the batch-16 numeric multiplex. Batches
//   90-146 filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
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
//   (batch 145, op 267) and its img_id-gated natural-bytes twin
//   (batch 146, op 268) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed records
//   at decoded dims without natural terms (op 258), count the
//   unfailed records at decoded dims (op 259), weigh the unfailed
//   records at both dims at decoded dims (op 263), weigh the
//   unfailed records at decoded dims at decoded dims (op 265),
//   weigh the unfailed records at natural dims at decoded dims
//   (op 266 — the natural-gated decoded twin: the same stamps weigh
//   160 there while weighing 160 here — pinned overlap on every
//   stamp where the unfailed record carries an img_id at natural
//   dims; separated structurally by the img_id term here against
//   the natural-dims gate there, and pinned apart on the img_id-0
//   FAILED neighbour and the nat-zero restamps: op 266 + op 237 ==
//   160 against op 250 at 244 (denial — the failed record loses
//   its 84 decoded bytes under both sums) while op 269 + op 224 ==
//   244 == op 245 at the nat 0x5 stamp (the complement stands
//   84 in full, NO nat term here); op 268 + op 225 == 800 + op 244
//   pinned 800 at the img 0 stamp beside it), weigh the unfailed
//   records with an img_id at natural dims (op 268 — the charge
//   twin: the same stamps weigh 800 there while weighing 160 here
//   — the charge separation), weigh the FAILED records with an
//   img_id at decoded dims (op 224 — the complement itself: this
//   sum resolves op 269 + op 224 against op 245 on EVERY stamp,
//   pinned 160+84==244 with one record failed at 5x5 dec 3x7 img 9,
//   160+0==160 at img_id 0 (the partition HOLDS — the img_id-0
//   failed record weighing 0 under op 245 too, NO denial here
//   unlike op 266 + op 237 against op 250 whose img_id-0 failed
//   record weighs 24 decoded bytes under op 237/op 250 while
//   standing 0 under op 224/op 245/op 269 alike; op 268 + op 225 ==
//   800 == op 244 at the same stamp), 160+84==244 at nat_w 0 and
//   nat_h 0 (NO nat terms — the complement stands in full),
//   160+0==160 at dec_w 0 and dec_h 0 (zero-term stamps, NO denial),
//   0+160==160 with idx 0 restamped failed, and 0+48==48 in chrome)
//   and weigh the with-img_id decoded bytes (op 245 — the parent:
//   the adopted idx 0 weighs the same 160 here at once — pinned
//   overlap; the img_id-0 failed record falls out of op 245 too,
//   so the partition holds where op 266's parent op 250 weighs 184)
//   yet never how many DECODED bytes the records stand UNFAILED
//   WITH an img_id weigh under no other term, because op 224
//   counts the failed complement, op 245 asks for no failed word,
//   op 266 asks for natural dims instead of an identity, and
//   op 258 asks for no identity term. The figure rides the
//   batch-16 numeric document-state multiplex as one new op (no
//   new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 269 -> the UNFAILED image IMG_ID-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 — NO nat/dec-nonzero
//                         terms; the img_id-gated-decoded-bytes
//                         twin of `id_decoded_image_bytes`
//                         op 245 on the failed word, exactly as
//                         `failed_id_decoded_image_bytes`
//                         op 224 charges decoded bytes on the
//                         failed img_id gate and this sum
//                         twins op 224 on the failed word —
//                         the fourteenth complement read in the
//                         family, arriving as the decoded-charge
//                         twin of batch 146's img_id-gated
//                         natural-bytes twin)
//   Numeric op 269 is the next free slot after numeric op 268
//   (unfailed img_id-gated natural bytes, batch 146);
//   numeric ops 0-268 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 269 sums unfailed records with an img_id exactly
//   as the failed word op 117 reports per record and the img_id
//   word op 112 reports per record; probe-verified against
//   probe-batch147.log pins op 224/op 245 directly): a fresh
//   record at img_id 0 weighs zero here while op 256 counts it
//   at once (the img_id separation pinned below), a failed record
//   falls here while op 245 still weighs it (the complement
//   separation pinned below), and an adopted not-failed record
//   weighs here at once (pinned overlap with op 245's first 160).
//   No natural/decoded-nonzero terms here: an unfailed record at
//   nat_w 0 still weighs its decoded bytes here in full while
//   falling out of op 266 (separated from op 266 which demands
//   natural dims — pinned overlap at nat-nonzero stamps, nat
//   separation here).
//   Lifecycle (probe-verified, probe-batch147 — same stamps as
//   probe-batch146, partition op 269 + op 224 vs op 245 with NO
//   img_id-0/nat-zero denial): `hokka_image_set_meta_decoded`
//   (routed image op 4) stamps fresh records at load (img_id/
//   nat/dec all 0, failed 0), so op 269 answers 0 on a fresh
//   load (page 0, chrome 0, while op 256 answers the record
//   count 2/1); a stamp/restamp moves it in the stamped
//   document only; `dom_reset` clears `images` outright, so a
//   closed document answers gated 0 and only an explicit reload
//   restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 269 answers 0/0; op 19 fuses cores as
//     pinned (page 1378, chrome 1280, fused 2658/1280) [titles
//     page-unfailediddecb / chrome-unfailediddecb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 269 page 160 at once, op 224 pinned 0, op 245
//     pinned 160 (partition 160+0==160), op 258/263/265 pinned
//     160/160/160 (overlap twins), op 268 pinned 800 (charge
//     separation), op 259 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 269 page 160
//     still, op 224 pinned 84, op 245 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 269 160 still
//     (op224 0, op245 160 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 269 nothing (160 still in full;
//     op224 stands at 84, partition 160+84==244 against op245 at
//     244 — NO nat term); dec-zero restamps move op 269 nothing
//     (160 still; op224 falls to 0, partition 160+0==160 against
//     op245 at 160 — zero-term stamps, NO denial);
//   - idx 0 restamped failed -> op 269 page 0, op 224/245
//     pinned 160/160 (partition 0+160==160);
//   - chrome failed nat 4x4 dec 2x6 -> op 269 chrome 0,
//     op 224/245 chrome pinned 48/48;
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
pathlib.Path("judges/multidoc/unfailediddecb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define269", s.count("#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u"))
print("define268", s.count("#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 267u"), s.count("#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 268u"))
print("stale idnatb judge", s.count("unfailedidnatb"))
print("IDDEC==160 checks", s.count("DOC_IMAGE_UNFAILED_IDDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("IDDEC total refs", s.count("DOC_IMAGE_UNFAILED_IDDEC_BYTES"))
for i, l in enumerate(s.splitlines(), 1):
    if "op 268 page" in l or "op 268 chrome" in l:
        print("STALE268-PROTAG", i, l[:140])
