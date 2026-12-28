#!/usr/bin/env python3
"""Batch158 judge label rewrite (run after gen-batch158.py + chrome fix).

Relabels protagonist stage labels op279 -> op280 with new figures
derived from probe-batch158 pins (264+235 == 280 on every stamp;
247 is the img_id-gated separation at the img_id-0 stamp).
Header block (lines 1..~215) is rewritten wholesale for batch158.
Labels in check blocks are replaced by exact-fragment pairs;
MISS is fatal. Also fixes the save-progress variable name.
"""
import pathlib, re

p = pathlib.Path("judges/multidoc/totaldecnatb_route_doc_test.c")
s = p.read_text()

# --- save-progress vars: page_unfailed_id_nat_count -> total_dec_nat_bytes ---
assert s.count("page_unfailed_id_nat_count") == 2 and s.count("chrome_unfailed_id_nat_count") == 2
s = s.replace(
  "const uint64_t page_unfailed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0);",
  "const uint64_t page_total_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_PAGE, 0, 0, 0);")
s = s.replace(
  "const uint64_t chrome_unfailed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_CHROME, 0, 0, 0);",
  "const uint64_t chrome_total_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DECNAT_BYTES, DOC_CHROME, 0, 0, 0);")
s = s.replace("page_unfailed_id_nat_count", "page_total_dec_nat_bytes")
s = s.replace("chrome_unfailed_id_nat_count", "chrome_total_dec_nat_bytes")
print("save vars:", s.count("page_total_dec_nat_bytes"), s.count("chrome_total_dec_nat_bytes"))

def rep(old, new, n=1):
    global s
    c = s.count(old)
    assert c >= n, f"MISS ({c}): {old[:120]!r}"
    s = s.replace(old, new)
    print(f"replaced x{c}: {old[:80]!r}")

# --- stage labels: fresh / selection ---
rep('"op 279 identical from chrome selection (fresh figures)"',
    '"op 280 identical from chrome selection (fresh figures)"')
rep('"op 279 identical from page selection (selection-independent)"',
    '"op 280 identical from page selection (selection-independent)"')
rep("op 279 answers 0/0 (fresh records stand at img_id 0 here - the img_id+natural separation at load)",
    "op 279 answers 0/0 (pinned predecessor: fresh records stand at img_id 0 here - the img_id+natural separation at load); op 280 answers 0/0 (fresh records stand at zero decoded dims here - the decoded-gated separation at load)")

# idx0 adopted: figure 1 -> 800, gate description
rep("op 279 page 1 (unfailed record WITH an img_id AT NATURAL DIMS counts here at once - the img_id+nat terms admit it, NO dec term needed)",
    "op 280 page 800 (record at DECODED dims weighs its NATURAL bytes here at once - NO failed term, NO img_id term, NO nat term needed)")
rep("op 226 pinned 0 (img_id+natural count twin), op 243 pinned 1 (partition 1+0==1)",
    "op 264 pinned 800 (unfailed decoded-gated natural twin), op 235 pinned 0 (failed decoded-gated natural twin), op 247 pinned 800 (partition 800+0==800 against the img_id-gated parent), op 226 pinned 0 (pinned predecessor count twin), op 243 pinned 1 (pinned predecessor parent)")
# idx1 failed img9
rep("op 279 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, counting here), op 5 pinned 2 (complement separation: op 279 + op 226 == 2 == op 243, the partition)",
    "op 280 page 900 (idx 1 failed record WITH decoded dims weighs its natural bytes here in full beside idx 0: 800+100 - NO failed term drops it), op 5 pinned 2 (complement separation: op 264 + op 235 == 800+100 == 900 == op 280, the partition)")
rep("op 226 pinned 1 (img_id+natural count twin), op 243 pinned 2 (partition)",
    "op 264 pinned 800 (unfailed twin still), op 235 pinned 100 (failed decoded-gated natural twin), op 247 pinned 900 (partition 800+100==900 at the img_id parent), op 226 pinned 1 (pinned predecessor count twin), op 243 pinned 2 (pinned predecessor parent)")

# img0 stamp
rep("op 279 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND the parent falls to 1 with it; op 279 + op 226 == 1 == op 243 at 1 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record carrying no img_id counts under the parent too under NONE of the three (the parent falls to 1 there, the img_id-0 record standing invisible to every gated read alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 here), beside op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there)",
    "op 280 page 836 (img_id-0 restamp on the FAILED record still weighs its 36 natural bytes here in full beside idx 0: 800+36 - NO img_id term; op 264 + op 235 == 800+36 == 836 == op 280, the partition HOLDS at the img_id-0 stamp, beside op 247 at 800 - the pinned img_id separation: the img_id-gated parent falls to 800 there while this ungated sum holds at 836 (the img_id-0 record's 24 decoded bytes weigh under op 236/op 250, its 36 natural bytes here), op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there)")

# nat0x5
rep("op 279 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it, BUT op 243 HOLDS at 2; op 279 + op 226 == 1 != 2 == op 243 at 2 - the partition DENIED at the nat_w-0 stamp, the denial pinned: the nat_w-0 failed record counts under op 243 alone while falling BOTH twins alike (its 84 decoded bytes weigh under op 239/op 248 while standing 0 here), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there)",
    "op 280 page 800 still (nat_w 0 on the FAILED record charges a zero natural term here: 800+0 - NO nat term can drop it beyond its zero charge; op 264 + op 235 == 800+0 == 800 == op 280, the partition HOLDS at nat_w 0 - NO denial: the nat_w-0 failed record weighs zero natural bytes under op 280 and both split twins alike (its 84 decoded bytes weigh under op 239/op 248 while standing at a zero term here), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there, op 247 holding at 800 there too)")

# nat5x0
rep("op 279 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here; op 279 + op 226 == 1 != 2 == op 243 at 2, the failed record still counting under op 243 alone beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230)",
    "op 280 page 800 in full (nat_h 0 likewise charges a zero term here - moves nothing; adopted idx 0 stands at decoded dims weighing its natural bytes here; op 264 + op 235 == 800+0 == 800 == op 280 holds beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230, op 247 holding at 800 there too)")

# dec0x9: op280 DROPS idx1 (dec gate) -> 800 still (idx0 only), partition holds 800+0
rep("op 279 page 1 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here in full; NO dec term gates this count: the failed record behind dec_w 0 still counts in BOTH twins and the parent (op 226 stands at 1, op 243 at 2; op 279 + op 226 == 2 == op 243 at 2, while op 276 + op 229 == 160 == op 231 stands at 160 beside it and op 275 + op 228 == 800 == op 230 at 800 - the dec separation pinned here; the failed record behind dec_w 0 still charges its natural bytes under op 242/op 244, NO dec term there)",
    "op 280 page 800 still (dec_w 0 on the FAILED record drops it here by the dec gate itself: idx 0 alone weighs 800 - the dec separation pinned here; op 264 + op 235 == 800+0 == 800 == op 280 holds while op 274 + op 242 == 900 == op 249 beside it - the failed record behind dec_w 0 still weighs its 100 natural bytes under the ungated op 249, NO dec term there)")

# dec3x0
rep("op 279 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id at natural dims counting here; NO dec term gates this count: the failed record behind dec_h 0 still counts in BOTH twins and the parent (op 226 stands at 1, op 243 at 2, partition 1+1==2==op 243 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 228/op 230 there, op 275 at 800) and op 275 + op 228 == 800 == op 230 at 800)",
    "op 280 page 800 in full (dec_h 0 likewise drops the failed record here by the dec gate: idx 0 alone weighs 800; op 264 + op 235 == 800+0 == 800 == op 280 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 242/op 244 there, op 274 at 800) and op 275 + op 228 == 800 == op 230 at 800, op 249 at 900)")

# idx0 restamp failed: op280 stays 800 (idx0 now failed but dec-gated counts it)
rep("op 279 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 226/243 pinned 2/2 - idx 0 failed at natural dims nat 20x10 dec 5x8 counts under op 226/op 243, idx 1 failed nat 5x5 behind dec_h 0 still counting in all three, NO dec term, partition 0+2==2 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 270 + op 222 == 0+2==2 == op 243 at 2)",
    "op 280 page 800 (every record stands failed now - the failed toggle moves NOTHING here: idx 0 failed at decoded dims nat 20x10 dec 5x8 still weighs its 800 natural bytes here beside idx 1 behind dec_h 0 dropped by the dec gate; op 264 + op 235 == 0+800 == 800 == op 280 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 247 pinned 800)")

# chrome stage
rep("op 279 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 on op 243 in chrome and 0+2==2 on page beside 0+800==800 on op 230, 0+160==160 on op 231 and 0+2==2 on op 243;",
    "op 280 chrome 64, page pinned 800 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 247 in chrome and 0+800==800 on page beside 0+800==800 on op 230, 0+160==160 on op 231;")
rep("op 226/243 chrome pinned 1/1, op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 228/230 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 263/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0, op 278 chrome pinned 0)",
    "op 264/235 chrome pinned 0/64 (split twins: 0+64==64==op 280), op 239/248 chrome pinned 48/48, op 238/247 chrome pinned 64/64, op 223/246 chrome pinned 1/1, op 222/243 chrome pinned 1/1, op 228/230 chrome pinned 64/64, op 225/249 chrome pinned 64/64, op 241 chrome pinned 64, op 263/265/269/274 chrome pinned 0/0/0/0, op 258 chrome pinned 0, op 278 chrome pinned 0, op 279 chrome pinned 0)")

# tail generic labels
rep('"nonzero op 279 identical from chrome selection (far args ignored)"',
    '"nonzero op 280 identical from chrome selection (far args ignored)"')
rep('"pure reads: op 279/counts/bytes/out_buf unmoved (page selection)"',
    '"pure reads: op 280/counts/bytes/out_buf unmoved (page selection)"')
rep('"page reset: op 279 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)"',
    '"page reset: op 280 falls to 0 with cleared records, chrome pinned 64 (already-failed chrome record still weighs here - NO failed term)"')
rep('"page reload restamps its records (fresh records stand at zero dims: op 279 stays 0 while op 256 returns to 2 - the img_id+natural separation); chrome pinned 0"',
    '"page reload restamps its records (fresh records stand at zero dims: op 280 stays 0 while op 256 returns to 2 - the decoded-gated separation); chrome pinned 64"')
rep('"op 279 with unknown doc_id answers 0"',
    '"op 280 with unknown doc_id answers 0"')
rep('"arg1/arg2/arg_bytes ignored for op 279: far-out-of-range args still answer standing figures"',
    '"arg1/arg2/arg_bytes ignored for op 280: far-out-of-range args still answer standing figures"')

p.write_text(s)
print("labels done; remaining 'op 279' count:", s.count("op 279"))
