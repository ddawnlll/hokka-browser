#!/usr/bin/env python3
"""Batch148 RED judge generation: op270 = unfailed IMG_ID-gated COUNT.

Derived from batch147 judge (unfailediddecb, op269 unfailed img_id-gated
DECODED bytes 160). Transformations:
  - protagonist op269 (decoded charge 160) -> op270 (count 1): define
    IDDEC 269 kept as pinned predecessor, new define IDCNT 270;
    protagonist checks now assert op270 == 1 where op269 asserted 160,
    complement/parent pins op224->op222 (failed_id_image_count) and
    op245->op243 (id_image_count); values probe-verified in
    probe-batch148.log (+ judge op243 pins 1/2/1/2/2/2/2/2).
  - partition op270+op222==op243 on EVERY stamp (the img_id-0 failed record
    weighs 0 under op243 too -- NO denial beside op269+op224==op245).
  - fresh cores with new titles: page 1377 / chrome 1279 (titles
    unfailedidcnt is 1 char shorter than unfailediddecb --
    probe-batch148.log after-loads 19=2656 208=1377/1279 confirms).
Non-protagonist numeric pins are untouched (they already pin op222/op243).
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailediddecb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailediddecb_route_doc_test.c", "unfailedidcnt_route_doc_test.c")
s = s.replace("unfailediddecb", "unfailedidcnt")
s = s.replace("page269.png", "page270.png").replace("page2-269.png", "page2-270.png").replace("chrome269.png", "chrome270.png")

# --- protagonist define: add op270 after the op269 define ---
s = s.replace(
"""// Batch-147 unfailed-image img_id-gated decoded bytes (failed == 0 with an img_id).
#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u""",
"""// Batch-147 unfailed-image img_id-gated decoded bytes (failed == 0 with an img_id)
// (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u

// Batch-148 unfailed-image img_id-gated count (failed == 0 with an img_id).
#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u") == 1

# --- fresh cores: 1378/1280 -> 1377/1279, fused 2660 -> 2656 ---
s = s.replace("page_core 1378", "page_core 1377")
s = s.replace("page 1378", "page 1377")
s = s.replace("page core 1378", "page core 1377")
s = s.replace("chrome core 1280", "chrome core 1279")
s = s.replace("chrome 1280", "chrome 1279")
s = s.replace("#define PAGE_CORE_FRESH    1378ULL", "#define PAGE_CORE_FRESH    1377ULL")
s = s.replace("#define CHROME_CORE_FRESH  1280ULL", "#define CHROME_CORE_FRESH  1279ULL")
s = s.replace("2658/1280", "2656/1279")
s = s.replace("2660 = 1378+1280", "2656 = 1377+1279")
s = s.replace("page 2660 = 1378+1280", "page 2656 = 1377+1279")
s = s.replace("(2660/1280)", "(2656/1279)")
s = s.replace("fused 2658/1280", "fused 2656/1279")
# generic fused label in check strings uses PAGE_CORE_FRESH+CHROME_CORE_FRESH macro (auto),
# only literal labels above matter.

# --- protagonist token rewrite (check blocks labelled op 269 ...) ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 269 page 160",
    "op 269 page 0",
    "op 269 chrome 0",
    "op 269 answers 0/0",
    "op 269 identical",
    "op 269 falls to 0",
    "op 269 stays 0",
    "op 269 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 269",
    "nonzero op 269",
    "op 269/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDDEC_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDDEC_BYTES", "DOC_IMAGE_UNFAILED_IDCNT_COUNT")
                changed = True
            if "DOC_IMAGE_UNFAILED_IDCNT_COUNT" in lines[k] and "== 160" in lines[k]:
                lines[k] = lines[k].replace("== 160", "== 1")
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDCNT refs:", s.count("DOC_IMAGE_UNFAILED_IDCNT_COUNT"))
print("IDDEC refs:", s.count("DOC_IMAGE_UNFAILED_IDDEC_BYTES"))

# --- stage-label replacements ---
REPL = [
 ("op 269 page 160 (unfailed record WITH an img_id weighs its decoded bytes here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 224 pinned 0 (img_id-gated decoded-bytes twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 258/263/265 pinned 160/160/160 (ungated, both-dims and decoded-gated twin overlap), op 259 pinned 1 (count twin), op 268 pinned 800 (charge separation)",
  "op 270 page 1 (unfailed record WITH an img_id counts here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 222 pinned 0 (img_id-gated count twin), op 243 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261 pinned 1/1/1 (single-dims, natural-count and both-dims twin overlap), op 269 pinned 160 (charge separation)"),
 ("op 269 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 269 + op 224 == 244 == op 245, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 224 pinned 84 (img_id-gated decoded-bytes twin), op 245 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 258/263/265 pinned 160/160/160 (twin overlap), op 259 pinned 1 (count twin)",
  "op 270 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 270 + op 222 == 2 == op 243, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 222 pinned 1 (img_id-gated count twin), op 243 pinned 2 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261 pinned 1/1/1 (twin overlap), op 269 pinned 160 (charge separation)"),
 ("op 269 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 245 falls to 160 with it; op 269 + op 224 == 160 == op 245 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 268 + op 225 == 800 == op 244 at 800 / op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 224/op 245 - the pinned img_id separation; the img_id-0 failed record's 24 decoded bytes weigh under op 236/op 250 (24/184) while standing 0 under op 224/op 245/op 269 alike), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 224 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 245 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 268 pinned 800 (charge separation)",
  "op 270 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 243 falls to 1 with it; op 270 + op 222 == 1 == op 243 at 1 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 269 + op 224 == 160 == op 245 at 160 whose img_id-0 failed record still partitions in decoded bytes / op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 225/op 244 - the pinned img_id separation), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 222 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 243 pinned 1 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 269 pinned 160 (charge separation)"),
 ("op 269 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 160 decoded; op 269 + op 224 == 244 == op 245 at 244 - the partition HOLDS and the complement stands in full: the failed record still weighs its 84 decoded bytes under op 224/op 245 (NO nat term here) while op 268 + op 225 == 800 == op 244 partitions at 800 and op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 84 (img_id-gated twin stands in full - NO nat term here), op 245 pinned 244, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 268 pinned 800 (natural-charge twin)",
  "op 270 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id counting 1; op 270 + op 222 == 2 == op 243 at 2 - the partition HOLDS and the complement stands in full: the failed record still counts here under op 222/op 243 (NO nat term here) while op 269 + op 224 == 160 == op 245 partitions at 160 beside it and op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO nat term here), op 243 pinned 2, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)"),
 ("op 269 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 84 (img_id-gated twin stands in full), op 245 pinned 244 (partition 160+84==244), op 241/242 pinned 0/0, op 249 pinned 800, op 268 pinned 800 (natural-charge twin)",
  "op 270 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 0/0, op 249 pinned 800, op 269 pinned 160 (decoded-charge twin)"),
]
# The dec-zero REPLs reference op224==0 (decoded charge falls on failed record with dec 0);
# for a COUNT protagonist the failed twin op222 stands at 1 (no dec term) -- author separately below.
miss = 0
for a, b in REPL[:5]:
    if a not in s:
        print("MISS:", a[:110]); miss += 1
    s = s.replace(a, b)
print("misses (first 5):", miss)

REPL2 = [
 ("op 269 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 160 decoded in full - the dec-zero charge falls on the complement: op 224 falls to 0 and op 245 falls to 160 (zero-term stamps, NO denial: op 269 + op 224 == 160 == op 245 at 160 while op 268 + op 225 == 900 == op 244 partitions at 900 beside it), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 0 (img_id-gated twin falls with the dec term), op 245 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (natural-charge twin stands in full - NO dec term there)",
  "op 270 page 1 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id counting 1 in full - NO dec term here: the dec-zero charge falls on the decoded-charge twins (op 224 falls to 0, op 269 stands at 160 from idx 0 alone) while the count partition stands in full (op 270 + op 222 == 2 == op 243 at 2, NO denial, while op 269 + op 224 == 160 == op 245 partitions at 160 beside it), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO dec term here), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)"),
 ("op 269 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 224 pinned 0 (img_id-gated twin falls with the dec term), op 245 pinned 160 (partition 160+0==160), op 241/242 pinned 100/100, op 249 pinned 900, op 268 pinned 800 (natural-charge twin)",
  "op 270 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 222 pinned 1 (img_id-gated twin stands in full - NO dec term here), op 243 pinned 2 (partition 1+1==2), op 241/242 pinned 100/100, op 249 pinned 900, op 269 pinned 160 (decoded-charge twin)"),
 ("op 269 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 224/245 pinned 160/160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 258/263/265/268 pinned 0/0/0/0 (decoded-charge, both-dims, decoded-gated and natural-charge twins)",
  "op 270 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 222/243 pinned 2/2, partition 0+2==2), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 263/265/268/269 pinned 0/0/0/0 (both-dims, decoded-gated, natural-charge and decoded-charge twins)"),
 ("op 269 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 245 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 224/245 chrome pinned 48/48, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/268 chrome pinned 0/0, op 258 chrome pinned 0)",
  "op 270 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 on op 243 in chrome and 0+2==2 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 222/243 chrome pinned 1/1, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 265/269 chrome pinned 0/0, op 258 chrome pinned 0)"),
 ("op 269 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)",
  "op 270 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)"),
 ("op 269 identical from chrome selection (fresh figures)", "op 270 identical from chrome selection (fresh figures)"),
 ("op 269 identical from page selection (selection-independent)", "op 270 identical from page selection (selection-independent)"),
 ("op 269 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
  "op 270 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)"),
 ("op 269 stays 0 while op 256 returns to 2 - the img_id separation); chrome pinned 0",
  "op 270 stays 0 while op 256 returns to 2 - the img_id separation); chrome pinned 0"),
 ("op 269 stays 0 while op 256 returns to 2 - the img_id separation",
  "op 270 stays 0 while op 256 returns to 2 - the img_id separation"),
 ('"op 269 with unknown doc_id answers 0"', '"op 270 with unknown doc_id answers 0"'),
 ('"arg1/arg2/arg_bytes ignored for op 269: far-out-of-range args still answer standing figures"',
  '"arg1/arg2/arg_bytes ignored for op 270: far-out-of-range args still answer standing figures"'),
 ("op 269/counts/bytes/out_buf unmoved (page selection)", "op 270/counts/bytes/out_buf unmoved (page selection)"),
 ("nonzero op 269 identical from chrome selection (far args ignored)", "nonzero op 270 identical from chrome selection (far args ignored)"),
]
miss2 = 0
for a, b in REPL2:
    if a not in s:
        print("MISS2:", a[:110]); miss2 += 1
    s = s.replace(a, b)
print("misses2:", miss2)

# --- save-progress vars: add op270 locals beside op269 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDDEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_count" in s

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidcnt_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID-gated COUNT resolve in
//            the named document (batch 148)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id-gated
//   count (the records whose host decode stamp did not fail
//   and which carry an adopted identity) has
//   no aggregate read on the batch-16 numeric multiplex. Batches
//   90-147 filled the gated image-ledger matrix: the adopted gate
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
//   (batch 146, op 268) and its img_id-gated decoded-bytes twin
//   (batch 147, op 269) — but a host auditing image adoption can
//   count the unfailed records (op 256), count the unfailed records
//   at decoded dims (op 259), count the unfailed records at
//   natural dims (op 260), count the unfailed records at both
//   dims (op 261), weigh the unfailed records with an img_id at
//   natural dims (op 268 — the natural-charge twin: the same
//   stamps weigh 800 there while counting 1 here), weigh the
//   unfailed records with an img_id at decoded dims (op 269 —
//   the decoded-charge twin: the same stamps weigh 160 there
//   while counting 1 here), weigh the FAILED records with an
//   img_id (op 222 — the complement itself: this count resolves
//   op 270 + op 222 against op 243 on EVERY stamp, pinned
//   1+0==1 with the adopted record, 1+1==2 with one record
//   failed at 5x5 dec 3x7 img 9, 1+0==1 at img_id 0 — the
//   partition HOLDS, NO denial: the img_id-0 failed record
//   counts 0 under op 243 too (its 1 failed count weighs under
//   op 211 while standing 0 here) — 1+1==2 at nat_w 0 and
//   nat_h 0 (NO nat terms — the complement stands in full),
//   1+1==2 at dec_w 0 and dec_h 0 (NO dec terms here — the
//   dec-zero charge falls on the decoded-charge twins),
//   0+2==2 with idx 0 restamped failed, and 0+1==1 in chrome)
//   and count the with-img_id records (op 243 — the parent:
//   the adopted idx 0 counts the same 1 here at once — pinned
//   overlap; the img_id-0 failed record falls out of op 243
//   too, so the partition holds) yet never how many records
//   stand UNFAILED WITH an img_id under no other term,
//   because op 222 counts the failed complement, op 243 asks
//   for no failed word, op 256 asks for no identity term, and
//   op 268/op 269 weigh bytes instead of counting. The figure
//   rides the batch-16 numeric document-state multiplex as one
//   new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 270 -> the UNFAILED image IMG_ID-gated
//                         COUNT of the document `doc_id`
//                         names (the count of records with
//                         failed == 0 AND img_id != 0 — NO
//                         nat/dec-nonzero terms; the
//                         img_id-gated-count twin of
//                         `id_image_count` op 243 on the
//                         failed word, exactly as
//                         `failed_id_image_count` op 222
//                         counts on the failed img_id gate
//                         and this count twins op 222 on
//                         the failed word — the fifteenth
//                         complement read in the family,
//                         arriving as the count twin of
//                         batch 147's img_id-gated
//                         decoded-bytes twin)
//   Numeric op 270 is the next free slot after numeric op 269
//   (unfailed img_id-gated decoded bytes, batch 147);
//   numeric ops 0-269 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 270 counts unfailed records with an img_id
//   exactly as the failed word op 117 reports per record and
//   the img_id word op 112 reports per record; probe-verified
//   against probe-batch148.log pins op 222/op 243 directly): a
//   fresh record at img_id 0 counts zero here while op 256
//   counts it at once (the img_id separation pinned below), a
//   failed record falls here while op 243 still counts it (the
//   complement separation pinned below), and an adopted
//   not-failed record counts here at once (pinned overlap with
//   op 243's first 1).
//   No natural/decoded-nonzero terms here: an unfailed record
//   at nat_w 0 still counts here in full while falling out of
//   op 260 (separated from op 260 which demands natural dims —
//   pinned overlap at nat-nonzero stamps), and at dec_w 0
//   still counts here in full while falling out of op 259
//   (the dec separation, pinned below).
//   Lifecycle (probe-verified, probe-batch148 — same stamps as
//   probe-batch147, partition op 270 + op 222 vs op 243 with NO
//   img_id-0/nat-zero/dec-zero denial):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 270 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 270 answers 0/0; op 19 fuses cores as
//     pinned (page 1377, chrome 1279, fused 2656/1279) [titles
//     page-unfailedidcnt / chrome-unfailedidcnt];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 270 page 1 at once, op 222 pinned 0, op 243
//     pinned 1 (partition 1+0==1), op 259/260/261 pinned
//     1/1/1 (twin overlap), op 269 pinned 160 (charge
//     separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 270 page 1
//     still, op 222 pinned 1, op 243 pinned 2
//     (partition 1+1==2);
//   - img0 restamp on the failed record: op 270 1 still
//     (op222 0, op243 1 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 270 nothing (1 still in full;
//     op222 stands at 1, partition 1+1==2 against op243 at
//     2 — NO nat term); dec-zero restamps move op 270 nothing
//     (1 still; op222 stands at 1, partition 1+1==2 against
//     op243 at 2 — NO dec term here, the dec-zero charge
//     falls on the decoded-charge twins);
//   - idx 0 restamped failed -> op 270 page 0, op 222/243
//     pinned 2/2 (partition 0+2==2);
//   - chrome failed nat 4x4 dec 2x6 -> op 270 chrome 0,
//     op 222/243 chrome pinned 1/1;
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
pathlib.Path("judges/multidoc/unfailedidcnt_route_doc_test.c").write_text(s)
print("len", len(s))
print("define270", s.count("#define DOC_IMAGE_UNFAILED_IDCNT_COUNT 270u"))
print("define269", s.count("#define DOC_IMAGE_UNFAILED_IDDEC_BYTES 269u"))
print("stale iddecb judge name", s.count("unfailediddecb_route"))
print("IDCNT==1 page checks", s.count("DOC_IMAGE_UNFAILED_IDCNT_COUNT, DOC_PAGE, 0, 0, 0) == 1"))
print("PAGE_CORE", "1377ULL" in s, "CHROME_CORE", "1279ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 269 page" in l or "op 269 chrome" in l:
        print("STALE269-PROTAG", i, l[:140])
