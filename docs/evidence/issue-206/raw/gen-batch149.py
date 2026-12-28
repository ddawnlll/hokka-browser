#!/usr/bin/env python3
"""Batch149 RED judge generation: op271 = unfailed IMG_ID+DECODED-gated COUNT.

Derived from batch148 judge (unfailedidcnt, op270 unfailed img_id-gated
count). Transformations:
  - protagonist op270 (count, dec-agnostic) -> op271 (count with
    dec_w!=0 && dec_h!=0): define IDCNT 270 kept as pinned predecessor,
    new define IDDECCNT 271; protagonist check blocks rewritten so the
    failed twin is op223 (failed_id_decoded_image_count) and the parent
    is op246 (id_decoded_image_count); expected values probe-verified
    in probe-batch149.log (op223/op246 pins: 0/0, 0/1, 1/2, 0/1, 1/2,
    1/2, 0/1, 0/1, 1/1, chrome 1/1).
  - partition op271+op223==op246 on EVERY stamp (the dec-zero failed
    record falls BOTH counts: zero-term stamp, NO denial).
  - fresh cores unchanged (titles unfailediddec same length as
    unfailedidcnt: page 1377 / chrome 1279, fused 2656).
Non-protagonist numeric pins are untouched (they already pin op223/op246).
Stage-label pairs below were derived from the batch148 labels; any
MISS is fatal so stale protagonist text cannot survive silently.
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidcnt_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidcnt_route_doc_test.c", "unfailediddec_route_doc_test.c")
s = s.replace("unfailedidcnt", "unfailediddec")
s = s.replace("page270.png", "page271.png").replace("page2-270.png", "page2-271.png").replace("chrome270.png", "chrome271.png")

# --- protagonist define: add op271 after the op270 define ---
s = s.replace(
"""// Batch-148 unfailed-image img_id-gated count (failed == 0 with an img_id).
#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u""",
"""// Batch-148 unfailed-image img_id-gated count (failed == 0 with an img_id)
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u

// Batch-149 unfailed-image img_id+decoded-gated count (failed == 0 with an
// img_id at decoded dims).
#define DOC_IMAGE_UNFAILED_IDDECCNT_COUNT 271u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDDECCNT_COUNT 271u") == 1

# --- protagonist token rewrite: relabel op 270 blocks, swap macro. ---
# Values in protagonist blocks stay ==1 / ==0 (count); only the macro swaps.
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 270 page 1",
    "op 270 chrome 0",
    "op 270 answers 0/0",
    "op 270 identical",
    "op 270 falls to 0",
    "op 270 stays 0",
    "op 270 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 270",
    "nonzero op 270",
    "op 270/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDCNT_COUNT" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDCNT_COUNT", "DOC_IMAGE_UNFAILED_IDDECCNT_COUNT")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDDECCNT refs:", s.count("DOC_IMAGE_UNFAILED_IDDECCNT_COUNT"))
print("IDCNT refs:", s.count("DOC_IMAGE_UNFAILED_IDCNT_COUNT"))

# --- save-progress vars: add op271 locals beside op270 locals ---
# (also: the protagonist far-args block must compare against the op271
# locals, not the op270 locals the batch148 block compared against.
# Post-fix both locals are 0 on the final standing figures, so the bug
# would be silent -- fix it here and assert.)
s = s.replace(
"""        const uint64_t page_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_dec_count" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_count,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_dec_count,""")
assert "IDDECCNT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_dec_count" in s

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 270 page 1 (unfailed record WITH an img_id counts here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 222 pinned 0 (img_id-gated count twin), op 243 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261 pinned 1/1/1 (single-dims, natural-count and both-dims twin overlap), op 269 pinned 160 (charge separation)",
 "op 271 page 1 (unfailed record WITH an img_id AT DECODED DIMS counts here at once - the img_id+dec term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 223 pinned 0 (img_id+decoded-gated count twin), op 246 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270 pinned 1/1/1/1 (decoded-count, natural-count, both-dims and img_id-gated twin overlap), op 269 pinned 160 (charge separation)"),
("op 270 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 270 + op 222 == 2 == op 243, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 222 pinned 1 (img_id-gated count twin), op 243 pinned 2 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261 pinned 1/1/1 (twin overlap), op 269 pinned 160 (charge separation)",
 "op 271 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at decoded dims), op 5 pinned 2 (complement separation: op 271 + op 223 == 2 == op 246, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 223 pinned 1 (img_id+decoded-gated count twin), op 246 pinned 2 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270 pinned 1/1/1/1 (twin overlap), op 269 pinned 160 (charge separation)"),
("op 270 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 243 falls to 1 with it; op 270 + op 222 == 1 == op 243 at 1 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 269 + op 224 == 160 == op 245 at 160 whose img_id-0 failed record still partitions in decoded bytes / op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 225/op 244 - the pinned img_id separation), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 222 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 243 pinned 1 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 269 pinned 160 (charge separation)",
 "op 271 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 246 falls to 1 with it; op 271 + op 223 == 1 == op 246 at 1 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record counting 0 under op 246 too falls both counts alike, beside op 269 + op 224 == 160 == op 245 partitioning at 160 and op 270 + op 222 == 1 == op 243 partitioning at 1), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 223 pinned 0 (img_id+decoded-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 246 pinned 1 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270 pinned 1/1 (count twins - twin overlap), op 269 pinned 160 (charge separation)"),
("op 270 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id counting 1; op 270 + op 222 == 2 == op 243 at 2 - the partition HOLDS and the complement stands in full: the failed record still counts here under op 222/op 243 (NO nat term here) while op 269 + op 224 == 160 == op 245 partitions at 160 beside it and op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO nat term here), op 243 pinned 2, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)",
 "op 271 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims counting 1; op 271 + op 223 == 2 == op 246 at 2 - the partition HOLDS and the complement stands in full: the failed record still counts here under op 223/op 246 (NO nat term here) while op 270 + op 222 == 2 == op 243 partitions at 2 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 223 pinned 1 (img_id+decoded-gated twin stands in full - NO nat term here), op 246 pinned 2, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)"),
("op 271 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims counting 1; op 271 + op 223 == 2 == op 246 at 2 - the partition HOLDS and the complement stands in full: the failed record still counts here under op 223/op 246 (NO nat term here) while op 270 + op 222 == 2 == op 243 partitions at 2 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 223 pinned 1 (img_id+decoded-gated twin stands in full - NO nat term here), op 246 pinned 2, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)",
 "op 271 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims counting 1; op 271 + op 223 == 2 == op 246 at 2 - the partition HOLDS and the complement stands in full: the failed record still counts here under op 223/op 246 (NO nat term here) while op 270 + op 222 == 2 == op 243 partitions at 2 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 223 pinned 1 (img_id+decoded-gated twin stands in full - NO nat term here), op 246 pinned 2, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)"),
("op 270 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)",
 "op 271 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 223 pinned 1 (img_id+decoded-gated twin stands in full), op 246 pinned 2 (partition 1+1==2), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)"),
("op 270 page 1 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id counting 1 in full - NO dec term here: the dec-zero charge falls on the decoded-charge twins (op 224 falls to 0, op 269 stands at 160 from idx 0 alone) while the count partition stands in full (op 270 + op 222 == 2 == op 243 at 2, NO denial, while op 269 + op 224 == 160 == op 245 partitions at 160 beside it), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO dec term here), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)",
 "op 271 page 1 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at decoded dims counting 1 in full; the dec-zero charge falls on BOTH counts alike: op 223 falls to 0 and op 246 falls to 1 (zero-term stamps, NO denial: op 271 + op 223 == 1 == op 246 at 1, while op 270 + op 222 == 2 == op 243 stands at 2 beside it and op 269 + op 224 == 160 == op 245 partitions at 160 - the dec separation pinned here, inverted), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 270 pinned 1 (img_id-gated count stands in full - NO dec term there), op 223 pinned 0 (img_id+decoded-gated twin falls with the failed record), op 246 pinned 1 (partition 1+0==1), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)"),
("op 270 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO dec term here), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)",
 "op 271 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at decoded dims; the dec-zero charge falls on BOTH counts alike: op 223 stands at 0 and op 246 at 1, partition 1+0==1 holds beside op 270 + op 222 == 2 == op 243 at 2), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260/270 pinned 1/1/1 (single-dims and img_id-gated twin overlap), op 270 pinned 1 (img_id-gated count stands in full - NO dec term there), op 223 pinned 0 (img_id+decoded-gated twin falls with the failed record), op 246 pinned 1 (partition 1+0==1), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)"),
("op 270 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 222/243 pinned 2/2, partition 0+2==2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 263/265/268/269 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge and decoded-charge twins)",
 "op 271 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 223/246 pinned 1/1 - idx 0 failed at dec 5x8 counts under op 223/op 246, idx 1 failed at dec_h 0 falls out of both, partition 0+1==1 beside op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270 pinned 0/0/0 (decoded-count, natural-count and img_id-gated twins), op 263/265/268/269 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge and decoded-charge twins)"),
("op 270 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 on op 243 in chrome and 0+2==2 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269 chrome pinned 0/0, op 258 chrome pinned 0)",
 "op 271 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 on op 246 in chrome and 0+1==1 on page beside 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270 pinned 0/0/0 - decoded-count, natural-count and img_id-gated twins; op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269/271 chrome pinned 0/0/0, op 258 chrome pinned 0)"),
("op 270 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)",
 "op 271 answers 0/0 (fresh records stand at img_id 0 here - the img_id+dec separation at load)"),
("op 270 identical from chrome selection (fresh figures)", "op 271 identical from chrome selection (fresh figures)"),
("op 270 identical from page selection (selection-independent)", "op 271 identical from page selection (selection-independent)"),
("op 270 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)",
 "op 271 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)"),
("op 270 stays 0 while op 256 returns to 2 - the img_id separation",
 "op 271 stays 0 while op 256 returns to 2 - the img_id+dec separation"),
('"op 270 with unknown doc_id answers 0"', '"op 271 with unknown doc_id answers 0"'),
('"arg1/arg2/arg_bytes ignored for op 270: far-out-of-range args still answer standing figures"',
 '"arg1/arg2/arg_bytes ignored for op 271: far-out-of-range args still answer standing figures"'),
("op 270/counts/bytes/out_buf unmoved (page selection)", "op 271/counts/bytes/out_buf unmoved (page selection)"),
("nonzero op 270 identical from chrome selection (far args ignored)", "nonzero op 271 identical from chrome selection (far args ignored)"),
]
miss = 0
for a, b in REPL:
    if a == b:
        continue  # identity pair (nat_w entry duplicated above); skip
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailediddec_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+DECODED-gated COUNT resolve in
//            the named document (batch 149)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id+decoded-gated
//   count (the records whose host decode stamp did not fail, which
//   carry an adopted identity, and which stand at decoded dims) has
//   no aggregate read on the batch-16 numeric multiplex. Batches
//   90-148 filled the gated image-ledger matrix: the adopted gate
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
//   (batch 145, op 267), its img_id-gated natural-bytes twin
//   (batch 146, op 268), its img_id-gated decoded-bytes twin
//   (batch 147, op 269) and its img_id-gated count twin
//   (batch 148, op 270) — but a host auditing image adoption can
//   count the unfailed records (op 256), count the unfailed records
//   at decoded dims (op 259), count the unfailed records with an
//   img_id (op 270 — the img_id-gated twin: the same stamps count 1
//   here at once while counting 1 there on every stamp in this
//   judge where the unfailed record stands at decoded dims;
//   separated at the dec-zero stamps of the FAILED neighbour: op
//   270 holds at 1 in full while this count's parent op 246 falls
//   to 1 with op 223 at 0), weigh the unfailed records with an
//   img_id at decoded dims (op 269 — the decoded-charge twin: the
//   same stamps weigh 160 there while counting 1 here), count the
//   FAILED records with an img_id at decoded dims (op 223 — the
//   complement itself: this count resolves op 271 + op 223 against
//   op 246 on EVERY stamp, pinned 1+0==1 with the adopted record,
//   1+1==2 with one record failed at 5x5 dec 3x7 img 9, 1+0==1 at
//   img_id 0 — the partition HOLDS, NO denial: the img_id-0 failed
//   record counts 0 under op 246 too (its 1 failed count weighs
//   under op 211 while standing 0 here) — 1+1==2 at nat_w 0 and
//   nat_h 0 (NO nat terms — the complement stands in full),
//   1+0==1 at dec_w 0 and dec_h 0 (the dec-zero charge falls on
//   BOTH counts alike here, unlike op 270 whose parent op 243
//   stands full at 2 — the partition 1+0==1 HOLDS at a zero term,
//   NO denial) — 0+1==1 with idx 0 restamped failed (idx 0 failed
//   at dec 5x8 counts under op 223/op 246 while idx 1 failed at
//   dec_h 0 falls out of both; beside it op 270 + op 222 == 0+2==2
//   == op 243 at 2), and 0+1==1 in chrome) and count the
//   with-img_id records at decoded dims (op 246 — the parent: the
//   adopted idx 0 counts the same 1 here at once — pinned overlap;
//   the img_id-0 failed record falls out of op 246 too, so the
//   partition holds) yet never how many records stand UNFAILED
//   WITH an img_id AT DECODED DIMS, because op 223 counts the
//   failed complement, op 246 asks for no failed word, op 259 asks
//   for no identity term, and op 270 asks for no decoded-dims term.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 271 -> the UNFAILED image IMG_ID+DECODED-gated
//                         COUNT of the document `doc_id`
//                         names (the count of records with
//                         failed == 0 AND img_id != 0 AND
//                         dec_w != 0 AND dec_h != 0 — NO
//                         nat-nonzero terms; the
//                         decoded-gated-count twin of
//                         `id_decoded_image_count` op 246 on the
//                         failed word, exactly as
//                         `failed_id_decoded_image_count` op 223
//                         counts on the failed img_id+decoded
//                         gate and this count twins op 223 on
//                         the failed word — the sixteenth
//                         complement read in the family,
//                         arriving as the decoded-gated twin of
//                         batch 148's img_id-gated count twin)
//   Numeric op 271 is the next free slot after numeric op 270
//   (unfailed img_id-gated count, batch 148); numeric ops 0-270
//   keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 271 counts unfailed records with an img_id at
//   decoded dims exactly as the failed word op 117 reports per
//   record, the img_id word op 112 reports per record, and the
//   decoded dims ops 115/116 report per record; probe-verified
//   against probe-batch149.log pins op 223/op 246 directly): a
//   fresh record at img_id 0 counts zero here while op 256
//   counts it at once (the img_id+dec separation pinned below),
//   a failed record falls here while op 246 still counts it (the
//   complement separation pinned below), and an adopted
//   not-failed record at decoded dims counts here at once
//   (pinned overlap with op 246's first 1).
//   No natural-nonzero terms here: an unfailed record at nat_w 0
//   still counts here in full while falling out of op 260
//   (separated from op 260 which demands natural dims — pinned
//   overlap at nat-nonzero stamps), and at dec_w 0 falls here
//   while still counting under op 270 (the dec separation,
//   pinned below).
//   Lifecycle (probe-verified, probe-batch149 — same stamps as
//   probe-batch148, partition op 271 + op 223 vs op 246 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 271 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 271 answers 0/0; op 19 fuses cores as
//     pinned (page 1377, chrome 1279, fused 2656/1279) [titles
//     page-unfailediddec / chrome-unfailediddec];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 271 page 1 at once, op 223 pinned 0, op 246
//     pinned 1 (partition 1+0==1), op 259/260/261/270 pinned
//     1/1/1/1 (twin overlap), op 269 pinned 160 (charge
//     separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 271 page 1
//     still, op 223 pinned 1, op 246 pinned 2
//     (partition 1+1==2);
//   - img0 restamp on the failed record: op 271 1 still
//     (op223 0, op246 1 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 271 nothing (1 still in full;
//     op223 stands at 1, partition 1+1==2 against op246 at
//     2 — NO nat term); dec-zero restamps on the FAILED record
//     move op 271 nothing (1 still from idx 0 alone) while the
//     dec-zero charge falls on BOTH counts (op223 0, op246 1 —
//     partition 1+0==1 holds beside op 270 + op 222 == 2);
//   - idx 0 restamped failed -> op 271 page 0, op 223/246
//     pinned 1/1 (partition 0+1==1; idx 1 at dec_h 0 falls out
//     of both, beside op 270 + op 222 == 0+2==2);
//   - chrome failed nat 4x4 dec 2x6 -> op 271 chrome 0,
//     op 223/246 chrome pinned 1/1;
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
pathlib.Path("judges/multidoc/unfailediddec_route_doc_test.c").write_text(s)
print("len", len(s))
print("define271", s.count("#define DOC_IMAGE_UNFAILED_IDDECCNT_COUNT 271u"))
print("define270", s.count("#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u"))
print("stale idcnt judge name", s.count("unfailedidcnt_route"))
print("IDDECCNT==1 page checks", s.count("DOC_IMAGE_UNFAILED_IDDECCNT_COUNT, DOC_PAGE, 0, 0, 0) == 1"))
print("PAGE_CORE", "1377ULL" in s, "CHROME_CORE", "1279ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 270 page" in l or "op 270 chrome" in l:
        print("STALE270-PROTAG", i, l[:150])
