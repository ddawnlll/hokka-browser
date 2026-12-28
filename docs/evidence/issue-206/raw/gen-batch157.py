#!/usr/bin/env python3
"""Batch157 RED judge generation (derived from batch156 judge).

Batch 157 = numeric op 279: UNFAILED img_id+natural-gated COUNT
(failed==0 && img_id!=0 && nat_w!=0 && nat_h!=0, NO dec term) --
the count twin of batch152 op274 / batch156 op278 (gate trio
274/278/279 complete), complement twin of op226 against parent op243.
Partition op279+op226==op243 HOLDS on adopted (1+0==1), failed-9x9
(1+1==2), img_id-0 (1+0==1: parent counts 1 there -- the img_id-0
record carries no img_id so it is invisible to the parent too),
dec-zero (1+1==2, NO dec term); DENIED at nat-zero stamps only
(1+0 != 2: the parent counts the nat-zero record while both twins
drop it -- unlike batch156 op278, whose parent op245 also drops
the 84 decoded bytes' record? no: op245 weighs them; batch156
denial values 160+0 != 244).

Derived from batch156 judge (unfailedidnatdecb, op278):
  - protagonist macro DOC_IMAGE_UNFAILED_IDNATDEC_BYTES (278) ->
    new DOC_IMAGE_UNFAILED_IDNAT_CNT (279); protagonist check
    blocks relabelled op279; values 1/0 in place of 160/0;
    twin/parent pins 240/245 -> 226/243 (0/0, 1/2, 0/1,
    0/2-denial, 0/2-denial, 1/2, 1/2, 226@2/243@2, 1/1).
  - titles unfailedidnatdecb (17) -> unfailedidnatcnt (17);
    page278.png->page279.png etc (same length); fresh cores
    probe157: page 1380, chrome 1282, fused 2662.
  - save-progress: add op279 locals beside op278 locals.
Stage-label pairs derived from batch156 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidnatdecb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidnatdecb_route_doc_test.c", "unfailedidnatcnt_route_doc_test.c")
s = s.replace("unfailedidnatdecb", "unfailedidnatcnt")
s = s.replace("page278.png", "page279.png").replace("page2-278.png", "page2-279.png").replace("chrome278.png", "chrome279.png")

# --- protagonist define: add op279 after the op278 define ---
s = s.replace(
"""// Batch-156 unfailed-image img_id+natural-gated decoded bytes
// (failed == 0 with an img_id at natural dims, charging decoded
// bytes; NO decoded-dims term).
#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u""",
"""// Batch-156 unfailed-image img_id+natural-gated decoded bytes
// (failed == 0 with an img_id at natural dims, charging decoded
// bytes; NO decoded-dims term). (pinned predecessor in this judge).
#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u

// Batch-157 unfailed-image img_id+natural-gated count
// (failed == 0 with an img_id at natural dims; NO decoded-dims
// term).
#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u") == 1

# --- fresh cores: same-length titles (17), srcs 278->279 same length;
# probe157 measured page 1380 / chrome 1282 / fused 2662 ---
assert s.count("#define PAGE_CORE_FRESH    1381ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1283ULL") == 1
s = s.replace("#define PAGE_CORE_FRESH    1381ULL", "#define PAGE_CORE_FRESH    1380ULL")
s = s.replace("#define CHROME_CORE_FRESH  1283ULL", "#define CHROME_CORE_FRESH  1282ULL")
s = s.replace("page 1381, chrome 1283, fused 2664/1283", "page 1380, chrome 1282, fused 2662/1282")
s = s.replace("page cores page 1381", "page cores page 1380")
s = s.replace("(2664/1283)", "(2662/1282)")
s = s.replace("2666/1284", "2662/1282")
s = s.replace("(2666/1284)", "(2662/1282)")
s = s.replace("page 1381 / chrome 1283", "page 1380 / chrome 1282")
s = s.replace("Page core 1381", "Page core 1380")
s = s.replace("page core 1381, chrome core 1283, page fused\n// op 19 under page selection 2664 = 1381+1283, chrome 1283",
              "page core 1380, chrome core 1282, page fused\n// op 19 under page selection 2662 = 1380+1282, chrome 1282")
s = s.replace("page 1381, chrome 1283, fused 2664/1283", "page 1380, chrome 1282, fused 2662/1282")
s = s.replace("2664 = 1381+1283", "2662 = 1380+1282")
s = s.replace("page 2664 = 1381+1283", "page 2662 = 1380+1282")
s = s.replace("2664/1283", "2662/1282")

# --- protagonist token rewrite: relabel op 278 blocks, swap macro ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 278 page 160 (unfailed record WITH an img_id AT NATURAL DIMS weighs its decoded bytes here at once",
    "op 278 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, weighing its decoded bytes)",
    "op 278 page 160 still (img_id-0 restamp on the FAILED record moves nothing here",
    "op 278 page 160 still (nat_w 0 on the FAILED record moves nothing here",
    "op 278 page 160 in full (nat_h 0 likewise",
    "op 278 page 160 still (dec_w 0 on the FAILED record moves nothing here",
    "op 278 page 160 in full (dec_h 0 likewise",
    "op 278 page 0 (every record stands failed now",
    "op 278 chrome 0, page pinned 0",
    "op 278 answers 0/0",
    "op 278 identical",
    "op 278 falls to 0",
    "op 278 stays 0",
    "op 278 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 278",
    "nonzero op 278",
    "op 278/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDNATDEC_BYTES" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES", "DOC_IMAGE_UNFAILED_IDNAT_CNT")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDNAT_CNT refs:", s.count("DOC_IMAGE_UNFAILED_IDNAT_CNT"))
print("IDNATDEC refs (predecessor pins kept):", s.count("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES"))

# --- values: protagonist == 160 -> == 1 inside protagonist blocks only ---
s = s.replace("DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0) == 160",
              "DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0) == 1")
print("protag1:", s.count("DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0) == 1"))

# --- save-progress vars: add op279 locals beside op278 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_nat_count" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_dec_bytes,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_dec_bytes,""")
# protagonist far-args block: swap macro + locals in the op279 protagonist block,
# found by its label (applied after generic rewrite above we now relabel below);
# instead handle the far-args block explicitly here by its old label.
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 278: far-out-of-range args still answer standing figures");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_count,
              "arg1/arg2/arg_bytes ignored for op 279: far-out-of-range args still answer standing figures");""")
assert "page_unfailed_id_nat_count &&" in s, "far-args locals swap missed"

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 278 page 160 (unfailed record WITH an img_id AT NATURAL DIMS weighs its decoded bytes here at once - the img_id+nat terms admit it, NO dec term needed), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 240 pinned 0 (img_id+natural decoded-bytes twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin - value-identical here), op 274 pinned 800 (natural-charge twin separation), op 275/276 pinned 800/160 (both-dims charge twins separation), op 277 pinned 1 (both-dims count twin separation)",
 "op 279 page 1 (unfailed record WITH an img_id AT NATURAL DIMS counts here at once - the img_id+nat terms admit it, NO dec term needed), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 226 pinned 0 (img_id+natural count twin), op 243 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin separation), op 274 pinned 800 (natural-charge twin separation), op 275 pinned 800 (both-dims natural-charge twin separation), op 276 pinned 160 (both-dims decoded-charge twin separation), op 277 pinned 1 (both-dims count twin separation), op 278 pinned 160 (decoded-charge twin separation)"),
("op 278 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, weighing its decoded bytes), op 5 pinned 2 (complement separation: op 278 + op 240 == 244 == op 245, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 240 pinned 84 (img_id+natural decoded-bytes twin), op 245 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 275 pinned 800 (both-dims natural-charge twin separation), op 276 pinned 160 (both-dims decoded-charge twin separation), op 277 pinned 1 (both-dims count twin separation)",
 "op 279 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, counting here), op 5 pinned 2 (complement separation: op 279 + op 226 == 2 == op 243, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 226 pinned 1 (img_id+natural count twin), op 243 pinned 2 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 275 pinned 800 (both-dims natural-charge twin separation), op 276 pinned 160 (both-dims decoded-charge twin separation), op 277 pinned 1 (both-dims count twin separation), op 278 pinned 160 (decoded-charge twin separation)"),
("op 278 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 245 falls to 160 with it; op 278 + op 240 == 160 == op 245 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 decoded bytes under op 245 too falls both sums alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 here), beside op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 240 pinned 0 (img_id+natural decoded-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 245 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 277 pinned 1 (both-dims count twin separation)",
 "op 279 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND the parent falls to 1 with it; op 279 + op 226 == 1 == op 243 at 1 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record carrying no img_id counts under the parent too under NONE of the three (the parent falls to 1 there, the img_id-0 record standing invisible to every gated read alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 here), beside op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 226 pinned 0 (img_id+natural count twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 243 pinned 1 (parent falls - the img_id-0 record invisible), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 277 pinned 1 (both-dims count twin separation), op 278 pinned 160 (decoded-charge twin separation)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- manual label patches (nat-zero/dec-zero/restamp/chrome legs) ---
MANUAL = [
("op 278 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it, BUT op 245 HOLDS at 244; op 278 + op 240 == 160 != 244 == op 245 at 244 - the partition DENIED at the nat_w-0 stamp, the denial pinned: the nat_w-0 failed record weighs its 84 decoded bytes under op 245 alone while falling BOTH twins alike (its 84 decoded bytes weigh under op 239/op 248 while standing 0 here), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there)",
 "op 279 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it, BUT op 243 HOLDS at 2; op 279 + op 226 == 1 != 2 == op 243 at 2 - the partition DENIED at the nat_w-0 stamp, the denial pinned: the nat_w-0 failed record counts under op 243 alone while falling BOTH twins alike (its 84 decoded bytes weigh under op 239/op 248 while standing 0 here), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there)"),
("op 232 pinned 0 (failed both-dims twin), op 245 pinned 244 (parent still weighs the nat_w-0 record - the denial), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 240 pinned 0 (img_id+natural decoded-bytes twin falls with the failed record at nat_w 0)",
 "op 232 pinned 0 (failed both-dims twin), op 243 pinned 2 (parent still counts the nat_w-0 record - the denial), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 226 pinned 0 (img_id+natural count twin falls with the failed record at nat_w 0)"),
("op 278 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing its decoded bytes here; op 278 + op 240 == 160 != 244 == op 245 at 244, the failed record still weighing its 84 decoded bytes under op 245 alone beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230)",
 "op 279 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here; op 279 + op 226 == 1 != 2 == op 243 at 2, the failed record still counting under op 243 alone beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230)"),
("op 232 pinned 0 (failed both-dims twin), op 245 pinned 244 (parent still weighs the nat_h-0 record - the denial), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 240 pinned 0 (img_id+natural decoded-bytes twin falls at nat_h 0)",
 "op 232 pinned 0 (failed both-dims twin), op 243 pinned 2 (parent still counts the nat_h-0 record - the denial), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 226 pinned 0 (img_id+natural count twin falls at nat_h 0)"),
("op 278 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing its decoded bytes here in full; NO dec term gates this sum: the failed record behind dec_w 0 charges a zero term in ALL THREE (op 240 falls to 0, op 245 falls to 160; op 278 + op 240 == 160 == op 245 at 160, while op 276 + op 229 == 160 == op 231 stands at 160 beside it and op 275 + op 228 == 800 == op 230 at 800 - the dec separation pinned here; the failed record behind dec_w 0 still charges its natural bytes under op 242/op 244, NO dec term there)",
 "op 279 page 1 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here in full; NO dec term gates this count: the failed record behind dec_w 0 still counts in BOTH twins and the parent (op 226 stands at 1, op 243 at 2; op 279 + op 226 == 2 == op 243 at 2, while op 276 + op 229 == 160 == op 231 stands at 160 beside it and op 275 + op 228 == 800 == op 230 at 800 - the dec separation pinned here; the failed record behind dec_w 0 still charges its natural bytes under op 242/op 244, NO dec term there)"),
("op 232 pinned 0 (failed both-dims twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 240 pinned 0 (img_id+natural decoded-bytes twin charges a zero term), op 269 pinned 160 (img_id-gated decoded-charge twin), op 241/242 pinned 100/100 (natural-gated twins stand in full - dec separation), op 244 pinned 900, op 249 pinned 900, op 274 pinned 800 (natural-charge twin stands in full), op 275 pinned 800 (both-dims natural-charge twin stands in full), op 276 pinned 160 (both-dims decoded-charge twin stands in full), op 277 pinned 1 (both-dims count twin)",
 "op 232 pinned 0 (failed both-dims twin), op 243 pinned 2 (partition 1+1==2), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 226 pinned 1 (img_id+natural count twin stands in full - NO dec term), op 269 pinned 160 (img_id-gated decoded-charge twin), op 241/242 pinned 100/100 (natural-gated twins stand in full - dec separation), op 244 pinned 900, op 249 pinned 900, op 274 pinned 800 (natural-charge twin stands in full), op 275 pinned 800 (both-dims natural-charge twin stands in full), op 276 pinned 160 (both-dims decoded-charge twin stands in full), op 277 pinned 1 (both-dims count twin), op 278 pinned 160 (decoded-charge twin stands in full)"),
("op 278 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims weighing its decoded bytes here; NO dec term gates this sum: the failed record behind dec_h 0 charges a zero term in ALL THREE (op 240 stands at 0, op 245 at 160, partition 160+0==160==op 245 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 228/op 230 there, op 275 at 800) and op 275 + op 228 == 800 == op 230 at 800)",
 "op 279 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here; NO dec term gates this count: the failed record behind dec_h 0 still counts in BOTH twins and the parent (op 226 stands at 1, op 243 at 2, partition 1+1==2==op 243 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 228/op 230 there, op 275 at 800) and op 275 + op 228 == 800 == op 230 at 800)"),
("op 232 pinned 0 (failed both-dims twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 240 pinned 0 (img_id+natural decoded-bytes twin charges a zero term), op 269 pinned 160 (img_id-gated decoded-charge twin), op 241/242 pinned 100/100, op 244 pinned 900, op 249 pinned 900, op 274 pinned 800 (natural-charge twin stands in full), op 275 pinned 800 (both-dims natural-charge twin stands in full), op 276 pinned 160 (both-dims decoded-charge twin stands in full), op 277 pinned 1 (both-dims count twin)",
 "op 232 pinned 0 (failed both-dims twin), op 243 pinned 2 (partition 1+1==2), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/270/271 pinned 1/1/1/1 (single-dims and img_id-gated twin overlap), op 271 pinned 1 (count twin stands in full), op 226 pinned 1 (img_id+natural count twin stands in full - NO dec term), op 269 pinned 160 (img_id-gated decoded-charge twin), op 241/242 pinned 100/100, op 244 pinned 900, op 249 pinned 900, op 274 pinned 800 (natural-charge twin stands in full), op 275 pinned 800 (both-dims natural-charge twin stands in full), op 276 pinned 160 (both-dims decoded-charge twin stands in full), op 277 pinned 1 (both-dims count twin), op 278 pinned 160 (decoded-charge twin stands in full)"),
("op 278 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 240/245 pinned 160/160 - idx 0 failed at natural dims nat 20x10 dec 5x8 weighs under op 240/op 245, idx 1 failed nat 5x5 behind dec_h 0 charging a zero term in all three, NO dec term, partition 0+160==160 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+160==160 on op 245), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (failed both-dims twin), op 245 pinned 160 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/274/275 pinned 0/0/0/0/0/0 (both-dims decoded-charge, decoded-gated, img_id-gated natural-charge, img_id-gated decoded-charge and natural-charge twins - op 274 falls with both records failed, its pair op 242 standing at 900)",
 "op 279 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 226/243 pinned 2/2 - idx 0 failed at natural dims nat 20x10 dec 5x8 counts under op 226/op 243, idx 1 failed nat 5x5 behind dec_h 0 still counting in all three, NO dec term, partition 0+2==2 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 270 + op 222 == 0+2==2 == op 243 at 2), op 211 pinned 2 (complement twin count, partition 0+2==2 on op 243), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (failed both-dims twin), op 243 pinned 2 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260/270/271 pinned 0/0/0/0 (decoded-count, natural-count, img_id-gated and img_id+decoded count twins), op 263/265/268/269/274/275 pinned 0/0/0/0/0/0 (both-dims decoded-charge, decoded-gated, img_id-gated natural-charge, img_id-gated decoded-charge and natural-charge twins - op 274 falls with both records failed, its pair op 242 standing at 900)"),
("op 278 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 245 in chrome and 0+160==160 on page beside 0+800==800 on op 230, 0+160==160 on op 231 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - failed both-dims twin; op 253 pinned 1/1 - both-dims twin; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twins; op 240/245 chrome pinned 48/48, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 228/230 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 263/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0)",
 "op 279 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 on op 243 in chrome and 0+2==2 on page beside 0+800==800 on op 230, 0+160==160 on op 231 and 0+2==2 on op 243; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - failed both-dims twin; op 253 pinned 1/1 - both-dims twin; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260/270/271 pinned 0/0/0/0 - decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twins; op 226/243 chrome pinned 1/1, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 228/230 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 263/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0, op 278 chrome pinned 0)"),
]
mmiss = 0
for a, b in MANUAL:
    if a not in s:
        print("MMISS:", a[:130]); mmiss += 1
    s = s.replace(a, b)
print("manual misses:", mmiss)
assert mmiss == 0, "fatal: manual labels"

# --- remaining small label relabels ---
s = s.replace("op 277 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load); op 278 answers 0/0 (fresh records stand at img_id 0 here - the img_id+natural separation at load)",
              "op 277 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load); op 278 answers 0/0 (fresh records stand at img_id 0 here - the img_id+natural separation at load); op 279 answers 0/0 (fresh records stand at img_id 0 here - the img_id+natural separation at load)")
s = s.replace('"op 278 identical from chrome selection (fresh figures)"', '"op 279 identical from chrome selection (fresh figures)"')
s = s.replace('"op 278 identical from page selection (selection-independent)"', '"op 279 identical from page selection (selection-independent)"')
s = s.replace('"nonzero op 278 identical from chrome selection (far args ignored)"', '"nonzero op 279 identical from chrome selection (far args ignored)"')
s = s.replace('"pure reads: op 278/counts/bytes/out_buf unmoved (page selection)"', '"pure reads: op 279/counts/bytes/out_buf unmoved (page selection)"')
s = s.replace('"page reset: op 278 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"',
              '"page reset: op 279 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)"')
s = s.replace('"page reload restamps its records (fresh records stand at zero dims: op 278 stays 0 while op 256 returns to 2 - the img_id+natural separation); chrome pinned 0"',
              '"page reload restamps its records (fresh records stand at zero dims: op 279 stays 0 while op 256 returns to 2 - the img_id+natural separation); chrome pinned 0"')
s = s.replace('"op 278 with unknown doc_id answers 0"', '"op 279 with unknown doc_id answers 0"')
# fixture comment stale numbers
s = s.replace("page-unfailedidnatdecb / chrome-unfailedidnatdecb", "page-unfailedidnatcnt / chrome-unfailedidnatcnt")
s = s.replace("page core 1381, chrome core 1283, page fused\n// op 19 under page selection 2664 = 1381+1283, chrome 1283",
              "page core 1380, chrome core 1282, page fused\n// op 19 under page selection 2662 = 1380+1282, chrome 1282")
s = s.replace("2664 = 1381+1283", "2662 = 1380+1282")
s = s.replace("2664/1283", "2662/1282")
s = s.replace("2666/1284", "2662/1282")
s = s.replace("1381+1283", "1380+1282")
s = s.replace("page 1381, chrome 1283", "page 1380, chrome 1282")
s = s.replace("fused 2664", "fused 2662")
s = s.replace("(2664/1283)", "(2662/1282)")
s = s.replace("2662/1382", "2662/1282")
s = s.replace("(page 1381, chrome 1283, fused 2664/1283)", "(page 1380, chrome 1282, fused 2662/1282)")

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidnatcnt_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+NATURAL-gated COUNT resolve
//            in the named document (batch 157)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image
//   img_id+natural-gated count (the records whose host decode
//   stamp did not fail, which carry an adopted identity, and which
//   stand at natural dims, counted) has no aggregate read on the
//   batch-16 numeric multiplex. Batches 90-156 filled the gated
//   image-ledger matrix: the adopted gate (img_id+nat, ops
//   194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248), the ungated totals (ops 249-255), the
//   unfailed record COUNT (batch 134, op 256), its
//   natural-bytes twin (batch 135, op 257), its decoded-bytes
//   twin (batch 136, op 258), its decoded-count twin (batch 137,
//   op 259), its natural-count twin (batch 138, op 260), its
//   both-dims-count twin (batch 139, op 261), its
//   both-dims-natural-bytes twin (batch 140, op 262), its
//   both-dims-decoded-bytes twin (batch 141, op 263), its
//   decoded-gated-natural-bytes twin (batch 142, op 264), its
//   decoded-gated-decoded-bytes twin (batch 143, op 265), its
//   natural-gated-decoded-bytes twin (batch 144, op 266), its
//   natural-gated-natural-bytes twin (batch 145, op 267), its
//   img_id-gated natural-bytes twin (batch 146, op 268), its
//   img_id-gated decoded-bytes twin (batch 147, op 269), its
//   img_id-gated count twin (batch 148, op 270), its
//   img_id+decoded-gated count twin (batch 149, op 271), its
//   img_id+decoded-gated natural-bytes twin (batch 150, op 272),
//   its img_id+decoded-gated decoded-bytes twin (batch 151, op
//   273), its img_id+natural-gated natural-bytes twin (batch
//   152, op 274), its img_id+both-dims-gated natural-bytes twin
//   (batch 153, op 275), its img_id+both-dims-gated
//   decoded-bytes twin (batch 154, op 276), its
//   img_id+both-dims-gated count twin (batch 155, op 277) and
//   its img_id+natural-gated decoded-bytes twin (batch 156, op
//   278)
//   — but a host auditing image adoption can weigh the unfailed
//   records at natural dims without an identity term (op 266 —
//   the ungated twin: the same stamps weigh 160 there while
//   counting 1 here on the adopted record; separated
//   structurally by the img_id term here against the ungated
//   charge there, and pinned apart jointly, never by a figure
//   alone here, by the img_id+natural-gated op 226 twin here at
//   the img_id-0 stamp, where op 266 still weighs the img_id-0
//   failed record at a zero term while op 237 stands at 24 and
//   both twins stand at 160/0 in the op278 judge), weigh the
//   unfailed records with an img_id at natural dims at natural
//   dims (op 274 — the natural-charge twin on this gate: the
//   same stamps weigh 800 there while counting 1 here), weigh
//   the unfailed records with an img_id at natural dims at
//   decoded dims (op 278 — the decoded-charge twin on this
//   gate: the same stamps weigh 160 there while counting 1
//   here), weigh the unfailed records with an img_id at decoded
//   dims (op 269 — the img_id-gated decoded twin: identical
//   figures here where the unfailed record stands at natural
//   dims; separated jointly by the op 226 twin here at the
//   nat-zero stamps, where op 269 still weighs the failed
//   record's decoded bytes under op 240/op 245 while op 243
//   holds at 2), weigh the unfailed img_id+decoded records at
//   decoded dims (op 273 — the decoded-gated twin: the same
//   stamps weigh 160 there while counting 1 here on the adopted
//   record; separated jointly by the op 226 twin here at the
//   nat-zero stamps), and count the FAILED records with an
//   img_id at natural dims (op 226 — the complement itself:
//   this count resolves op 279 + op 226 against op 243 on EVERY
//   stamp EXCEPT the nat-zero stamps, pinned 1+0==1 with the
//   adopted record, 1+1==2 with one record failed at nat 5x5
//   dec 3x7 img 9, 1+0==1 at img_id 0 — the partition HOLDS
//   there, NO denial: the img_id-0 failed record carries no
//   img_id, so the parent op 243 counts NOTHING for it either
//   (the parent falls to 1 there; its 24 decoded bytes weigh
//   under op 236/op 250 while standing 0 in all three) —
//   beside op 274 + op 242 == 800 == op 244 and op 275 + op 228
//   == 800 == op 230 partitioning at their parents at the same
//   stamps — 1+0 != 2 at nat_w 0 and nat_h 0 (the nat-zero
//   charge falls on BOTH twins alike but NOT on the parent: op
//   226 falls to 0 while op 243 HOLDS at 2 — the partition
//   DENIED at the nat-zero stamps, the denial pinned: the
//   nat-zero failed record counts under op 243 alone while
//   falling BOTH twins alike (its 84 decoded bytes weigh under
//   op 239/op 248, NO nat term there, while standing 0 in both
//   twins here) — unlike batch156 op 278, whose parent op 245
//   weighs decoded bytes so the img_id-0/denial pattern differs
//   by the charge) — 1+1==2 at dec_w 0 and dec_h 0 (NO dec term
//   gates this count: the failed record behind dec_w 0 still
//   counts in BOTH twins and the parent — beside op 276 + op
//   229 == 160 == op 231 at 160, the failed record still
//   charging its natural bytes under op 242/op 244 there) —
//   0+2==2 with idx 0 restamped failed (idx 0 failed at natural
//   dims counts under op 226/op 243, idx 1 behind dec_h 0 still
//   counting in all three, NO dec term, beside op 274 + op 242
//   == 0+900==900 == op 244), and 0+1==1 in chrome), and count
//   the with-img_id records (op 243 — the parent: the adopted
//   idx 0 counts the same 1 here at once — pinned overlap; the
//   img_id-0 failed record counts under NONE of the three, so
//   the partition holds there; the nat-zero failed record
//   counts under op 243 alone — the partition denied) yet never
//   how many RECORDS stand UNFAILED WITH an img_id AT NATURAL
//   DIMS, because op 226 counts the failed complement, op 243
//   asks for no failed word, op 266 asks for no identity term,
//   op 269 asks for no natural-dims term, op 273 asks for no
//   natural-dims term, and ops 274/278 charge bytes instead of
//   counting records.
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 279 -> the UNFAILED image IMG_ID+NATURAL-gated
//                         COUNT of the document `doc_id` names
//                         (the count of records with failed == 0
//                         AND img_id != 0 AND nat_w != 0 AND
//                         nat_h != 0 — NO decoded-dims term —
//                         the count twin of batch152 op 274
//                         (unfailed img_id+natural natural bytes)
//                         and batch156 op 278 (unfailed
//                         img_id+natural decoded bytes) on the
//                         same gate — the gate trio
//                         op274/op278/op279 now complete —
//                         exactly as
//                         `failed_id_natural_image_count`
//                         op 226 counts on the failed
//                         img_id+natural gate and this count
//                         twins op 226 on the failed word —
//                         the twenty-fourth complement read in
//                         the family, arriving as the count
//                         twin of batch 152's natural-gated
//                         twin as completed by batch 156's
//                         decoded-charge twin)
//   Numeric op 279 is the next free slot after numeric op 278
//   (unfailed img_id+natural decoded bytes, batch 156);
//   numeric ops 0-278 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 279 counts unfailed records with an img_id at
//   natural dims exactly as the failed word op 117, the img_id
//   word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified,
//   probe-batch157.c/.log op 226/op 243 pins): a fresh record
//   at img_id 0 counts zero here while op 266 weighs it at once
//   (the img_id separation pinned below), a failed record falls
//   here while op 243 still counts it (the complement
//   separation pinned below), and an adopted not-failed record
//   at natural dims counts here at once (pinned overlap with
//   op 243's first 1).
//   Decoded-dims terms here: NO decoded-dims term — an unfailed
//   record at dec_w 0 still counts here while its natural
//   bytes still weigh under op 274 (the dec separation, pinned
//   below), and at nat_w 0 falls here while still weighing
//   under op 269 (the nat separation, pinned below).
//   Lifecycle (probe-verified, probe-batch157 — same stamps as
//   probe-batch156, partition op 279 + op 226 vs op 243 with
//   the nat-zero DENIAL and img_id-0/dec-zero holding):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 279 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 279 answers 0/0; op 19 fuses cores as
//     pinned (page 1380, chrome 1282, fused 2662/1282) [titles
//     page-unfailedidnatcnt / chrome-unfailedidnatcnt];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 279 page 1 at once, op 226 pinned 0, op 243
//     pinned 1 (partition 1+0==1), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 266 pinned 160
//     (natural-gated decoded-charge twin separation), op 274
//     pinned 800 (natural-charge twin), op 275/276 pinned
//     800/160 (both-dims charge twins), op 277 pinned 1
//     (both-dims count twin), op 278 pinned 160 (decoded-charge
//     twin);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 279 page 1
//     still, op 226 pinned 1, op 243 pinned 2
//     (partition 1+1==2);
//   - img0 restamp on the failed record: op 279 1 still
//     (op226 0, op243 1 — the partition HOLDS at img_id 0:
//     op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 279 nothing (1 still in full —
//     BUT op 226/op 243 fall to 0/2 behind the nat term: the
//     partition DENIED at the nat-zero stamps, 1+0 != 2 —
//     the denial pinned); dec-zero restamps on the FAILED
//     record move op 279 nothing (1 still from idx 0 alone)
//     while the failed record still counts in ALL THREE
//     (op226 1, op243 2 — partition 1+1==2, beside op 276 +
//     op 229 == 160 == op 231 where the failed record still
//     charges its natural bytes in full, NO dec term there on
//     the charge — the dec separation);
//   - idx 0 restamped failed -> op 279 page 0, op 226/243
//     pinned 2/2 (partition 0+2==2; idx 1 behind dec_h 0 still
//     counting in all three — beside op 274 + op 242 ==
//     0+900==900);
//   - chrome failed nat 4x4 dec 2x6 -> op 279 chrome 0,
//     op 226/243 chrome pinned 1/1;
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
pathlib.Path("judges/multidoc/unfailedidnatcnt_route_doc_test.c").write_text(s)
print("len", len(s))
print("define279", s.count("#define DOC_IMAGE_UNFAILED_IDNAT_CNT 279u"))
print("define278", s.count("#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u"))
print("stale natdecb judge name", s.count("unfailedidnatdecb_route"))
print("protag1:", s.count("DOC_IMAGE_UNFAILED_IDNAT_CNT, DOC_PAGE, 0, 0, 0) == 1"))
print("PAGE_CORE", "1380ULL" in s, "CHROME_CORE", "1282ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 279 page" in l or "op 279 chrome" in l:
        print("CHECK279-PROTAG", i, l[:170])
