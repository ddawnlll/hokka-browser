#!/usr/bin/env python3
"""Batch159 label rewrite after gen-batch159.py.
Relabels protagonist stage labels op280 -> op281 with figures
from probe-batch159 pins (265+236 == 281 on every stamp;
248 img_id separation at img_id-0: 184 vs 160).
MISS is fatal."""
import pathlib

p = pathlib.Path("judges/multidoc/totaldecdecb_route_doc_test.c")
s = p.read_text()

def rep(old, new):
    global s
    c = s.count(old)
    assert c >= 1, f"MISS ({c}): {old[:120]!r}"
    s = s.replace(old, new)
    print(f"replaced x{c}: {old[:80]!r}")

rep('"op 280 identical from chrome selection (fresh figures)"',
    '"op 281 identical from chrome selection (fresh figures)"')
rep('"op 280 identical from page selection (selection-independent)"',
    '"op 281 identical from page selection (selection-independent)"')
rep("op 280 answers 0/0 (fresh records stand at zero decoded dims here - the decoded-gated separation at load)",
    "op 280 answers 0/0 (pinned predecessor: fresh records stand at zero decoded dims here); op 281 answers 0/0 (fresh records stand at zero decoded dims here - the decoded-gated separation at load)")
rep("op 280 page 800 (record at DECODED dims weighs its NATURAL bytes here at once - NO failed term, NO img_id term, NO nat term needed)",
    "op 281 page 160 (record at DECODED dims weighs its DECODED bytes here at once - NO failed term, NO img_id term, NO nat term needed)")
rep("op 264 pinned 800 (unfailed decoded-gated natural twin), op 235 pinned 0 (failed decoded-gated natural twin), op 247 pinned 800 (partition 800+0==800 against the img_id-gated parent)",
    "op 265 pinned 160 (unfailed decoded-gated decoded twin), op 236 pinned 0 (failed decoded-gated decoded twin), op 248 pinned 160 (partition 160+0==160 against the img_id-gated parent), op 280 pinned 800 (natural-charge twin separation)")
rep("op 280 page 900 (idx 1 failed record WITH decoded dims weighs its natural bytes here in full beside idx 0: 800+100 - NO failed term drops it), op 5 pinned 2 (complement separation: op 264 + op 235 == 800+100 == 900 == op 280, the partition)",
    "op 281 page 244 (idx 1 failed record WITH decoded dims weighs its decoded bytes here in full beside idx 0: 160+84 - NO failed term drops it), op 5 pinned 2 (complement separation: op 265 + op 236 == 160+84 == 244 == op 281, the partition)")
rep("op 264 pinned 800 (unfailed twin still), op 235 pinned 100 (failed decoded-gated natural twin), op 247 pinned 900 (partition 800+100==900 at the img_id parent)",
    "op 265 pinned 160 (unfailed twin still), op 236 pinned 84 (failed decoded-gated decoded twin), op 248 pinned 244 (partition 160+84==244 at the img_id parent), op 280 pinned 900 (natural-charge twin separation)")
rep("op 280 page 836 (img_id-0 restamp on the FAILED record still weighs its 36 natural bytes here in full beside idx 0: 800+36 - NO img_id term; op 264 + op 235 == 800+36 == 836 == op 280, the partition HOLDS at the img_id-0 stamp, beside op 247 at 800 - the pinned img_id separation: the img_id-gated parent falls to 800 there while this ungated sum holds at 836 (the img_id-0 record's 24 decoded bytes weigh under op 236/op 250, its 36 natural bytes here)",
    "op 281 page 184 (img_id-0 restamp on the FAILED record still weighs its 24 decoded bytes here in full beside idx 0: 160+24 - NO img_id term; op 265 + op 236 == 160+24 == 184 == op 281, the partition HOLDS at the img_id-0 stamp, beside op 248 at 160 - the pinned img_id separation: the img_id-gated parent falls to 160 there while this ungated sum holds at 184 (the img_id-0 record's 36 natural bytes weigh under op 235/op 249, its 24 decoded bytes here), op 280 pinned 836 there")
rep("op 280 page 800 still (nat_w 0 on the FAILED record charges a zero natural term here: 800+0 - NO nat term can drop it beyond its zero charge; op 264 + op 235 == 800+0 == 800 == op 280, the partition HOLDS at nat_w 0 - NO denial: the nat_w-0 failed record weighs zero natural bytes under op 280 and both split twins alike (its 84 decoded bytes weigh under op 239/op 248 while standing at a zero term here), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there, op 247 holding at 800 there too)",
    "op 281 page 244 still (nat_w 0 on the FAILED record moves nothing here - NO nat term; its 84 decoded bytes weigh here in full beside idx 0: 160+84; op 265 + op 236 == 160+84 == 244 == op 281, the partition HOLDS at nat_w 0 - NO denial: the nat_w-0 failed record weighs its decoded bytes under op 281, op 236 and the img_id-seeking op 248 alike (its natural charge is a zero term under op 280/op 235 there), beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there, op 247 holding at 800 there too, op 280 at 800 here)")
rep("op 280 page 800 in full (nat_h 0 likewise charges a zero term here - moves nothing; adopted idx 0 stands at decoded dims weighing its natural bytes here; op 264 + op 235 == 800+0 == 800 == op 280 holds beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230, op 247 holding at 800 there too)",
    "op 281 page 244 in full (nat_h 0 likewise moves nothing here - NO nat term; adopted idx 0 stands at decoded dims weighing its decoded bytes here; op 265 + op 236 == 160+84 == 244 == op 281 holds beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230, op 247 holding at 800 there too, op 280 at 800)")
rep("op 280 page 800 still (dec_w 0 on the FAILED record drops it here by the dec gate itself: idx 0 alone weighs 800 - the dec separation pinned here; op 264 + op 235 == 800+0 == 800 == op 280 holds while op 274 + op 242 == 900 == op 249 beside it - the failed record behind dec_w 0 still weighs its 100 natural bytes under the ungated op 249, NO dec term there)",
    "op 281 page 160 still (dec_w 0 on the FAILED record drops it here by the dec gate itself: idx 0 alone weighs 160 - the dec separation pinned here; op 265 + op 236 == 160+0 == 160 == op 281 holds while op 249/op 250 stand apart beside it - the failed record behind dec_w 0 still weighs its 100 natural bytes under the ungated op 249 and a zero decoded term under op 250, NO dec term there on the charges)")
rep("op 280 page 800 in full (dec_h 0 likewise drops the failed record here by the dec gate: idx 0 alone weighs 800; op 264 + op 235 == 800+0 == 800 == op 280 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 242/op 244 there, op 274 at 800) and op 275 + op 228 == 800 == op 230 at 800, op 249 at 900)",
    "op 281 page 160 in full (dec_h 0 likewise drops the failed record here by the dec gate: idx 0 alone weighs 160; op 265 + op 236 == 160+0 == 160 == op 281 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge (the failed record still charges its natural bytes under op 242/op 244 there, op 274 at 800) and op 275 + op 228 == 800 == op 230 at 800, op 249 at 900, op 280 at 800)")
rep("op 280 page 800 (every record stands failed now - the failed toggle moves NOTHING here: idx 0 failed at decoded dims nat 20x10 dec 5x8 still weighs its 800 natural bytes here beside idx 1 behind dec_h 0 dropped by the dec gate; op 264 + op 235 == 0+800 == 800 == op 280 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 247 pinned 800)",
    "op 281 page 160 (every record stands failed now - the failed toggle moves NOTHING here: idx 0 failed at decoded dims nat 20x10 dec 5x8 still weighs its 160 decoded bytes here beside idx 1 behind dec_h 0 dropped by the dec gate; op 265 + op 236 == 0+160 == 160 == op 281 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 248 pinned 160, op 280 pinned 800)")
rep("op 280 chrome 64, page pinned 800 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 247 in chrome and 0+800==800 on page beside 0+800==800 on op 230, 0+160==160 on op 231;",
    "op 281 chrome 48, page pinned 160 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 248 in chrome and 0+160==160 on page beside 0+800==800 on op 230, 0+160==160 on op 231;")
rep("op 264/235 chrome pinned 0/64 (split twins: 0+64==64==op 280),",
    "op 265/236 chrome pinned 0/48 (split twins: 0+48==48==op 281), op 280 chrome pinned 64 (natural-charge twin separation),")
rep('"nonzero op 280 identical from chrome selection (far args ignored)"',
    '"nonzero op 281 identical from chrome selection (far args ignored)"')
rep('"pure reads: op 280/counts/bytes/out_buf unmoved (page selection)"',
    '"pure reads: op 281/counts/bytes/out_buf unmoved (page selection)"')
rep('"page reset: op 280 falls to 0 with cleared records, chrome pinned 64 (already-failed chrome record still weighs here - NO failed term)"',
    '"page reset: op 281 falls to 0 with cleared records, chrome pinned 48 (already-failed chrome record still weighs here - NO failed term)"')
rep('"page reload restamps its records (fresh records stand at zero dims: op 280 stays 0 while op 256 returns to 2 - the decoded-gated separation); chrome pinned 64"',
    '"page reload restamps its records (fresh records stand at zero dims: op 281 stays 0 while op 256 returns to 2 - the decoded-gated separation); chrome pinned 48"')
rep('"op 280 with unknown doc_id answers 0"',
    '"op 281 with unknown doc_id answers 0"')
rep('"arg1/arg2/arg_bytes ignored for op 280: far-out-of-range args still answer standing figures"',
    '"arg1/arg2/arg_bytes ignored for op 281: far-out-of-range args still answer standing figures"')

p.write_text(s)
print("labels done; remaining 'op 280' count:", s.count("op 280"))
