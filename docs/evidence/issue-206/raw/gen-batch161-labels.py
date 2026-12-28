#!/usr/bin/env python3
"""Batch161 label rewrite after gen-batch161.py.
Relabels protagonist stage labels op282 -> op283 with figures
from probe-batch161 pins (266+237 == 283 on every stamp;
nat gate drops idx1 at nat-zero (160) and holds it at dec-zero
(160, zero term) beside op281 falling to 160 -- nat/dec
separations; img0 partition holds 184 vs op240 at 160).
MISS is fatal."""
import pathlib

p = pathlib.Path("judges/multidoc/totalnatdecb_route_doc_test.c")
s = p.read_text()

def rep(old, new):
    global s
    c = s.count(old)
    assert c >= 1, f"MISS ({c}): {old[:120]!r}"
    s = s.replace(old, new)
    print(f"replaced x{c}: {old[:80]!r}")

rep('"op 282 identical from chrome selection (fresh figures)"',
    '"op 283 identical from chrome selection (fresh figures)"')
rep('"op 282 identical from page selection (selection-independent)"',
    '"op 283 identical from page selection (selection-independent)"')
rep("op 282 page 800 (record at NATURAL dims weighs its NATURAL bytes here at once - NO failed term, NO img_id term, NO dec term needed)",
    "op 283 page 160 (record at NATURAL dims weighs its DECODED bytes here at once - NO failed term, NO img_id term, NO dec-nonzero terms needed)")
rep("op 267 pinned 800 (unfailed natural-gated natural twin), op 241 pinned 0 (failed natural-gated natural twin), op 249 pinned 800 (partition 800+0==800 against the ungated parent), op 281 pinned 160 (decoded-charge twin separation)",
    "op 266 pinned 160 (unfailed natural-gated decoded twin), op 237 pinned 0 (failed natural-gated decoded twin), op 250 pinned 160 (partition 160+0==160 against the ungated decoded parent), op 282 pinned 800 (natural-charge twin separation), op 281 pinned 160 (decoded-gated decoded twin)")
rep("op 282 page 900 (idx 1 failed record WITH natural dims weighs its natural bytes here in full beside idx 0: 800+100 - NO failed term drops it), op 5 pinned 2 (complement separation: op 267 + op 241 == 800+100 == 900 == op 282, the partition)",
    "op 283 page 244 (idx 1 failed record WITH natural dims weighs its decoded bytes here in full beside idx 0: 160+84 - NO failed term drops it), op 5 pinned 2 (complement separation: op 266 + op 237 == 160+84 == 244 == op 283, the partition)")
rep("op 267 pinned 800 (unfailed twin still), op 241 pinned 100 (failed natural-gated natural twin), op 249 pinned 900 (partition 800+100==900 at the ungated parent), op 281 pinned 244 (decoded-charge twin separation), op 280 pinned 900 (decoded-gated natural twin)",
    "op 266 pinned 160 (unfailed twin still), op 237 pinned 84 (failed natural-gated decoded twin), op 250 pinned 244 (partition 160+84==244 at the ungated decoded parent), op 282 pinned 900 (natural-charge twin separation), op 281 pinned 244 (decoded-gated decoded twin), op 280 pinned 900 (decoded-gated natural twin)")
rep("op 282 page 836 (img_id-0 restamp on the FAILED record still weighs its 36 natural bytes here in full beside idx 0: 800+36 - NO img_id term; op 267 + op 241 == 800+36 == 836 == op 282, the partition HOLDS at the img_id-0 stamp, beside op 242 at 0 - the pinned img_id separation: the img_id-gated parent falls to 800 there while this ungated sum holds at 836 (the img_id-0 record's 36 natural bytes weigh under op 241/op 249, its 24 decoded bytes under op 236/op 250), op 281 pinned 184 there, op 280 pinned 836 there",
    "op 283 page 184 (img_id-0 restamp on the FAILED record still weighs its 24 decoded bytes here in full beside idx 0: 160+24 - NO img_id term; op 266 + op 237 == 160+24 == 184 == op 283, the partition HOLDS at the img_id-0 stamp, beside op 240 at 0 - the pinned img_id separation: the img_id-gated twin falls to 160 there while this ungated sum holds at 184 (the img_id-0 record's 36 natural bytes weigh under op 241/op 249, its 24 decoded bytes under op 237/op 250 here), op 281 pinned 184 there, op 282 pinned 836 there, op 280 pinned 836 there")
rep("op 282 page 800 still (nat_w 0 on the FAILED record drops it here by the nat gate itself: idx 0 alone weighs 800 - the nat separation pinned here; op 267 + op 241 == 800+0 == 800 == op 282, the partition HOLDS at nat_w 0 beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there, op 247 holding at 800 there too, op 280 at 800 here, op 281 at 244 here -- the nat-zero failed record still weighs its 84 decoded bytes under op 281/op 236/op 248 while standing 0 under the nat-gated op 282)",
    "op 283 page 160 still (nat_w 0 on the FAILED record drops it here by the nat gate itself: idx 0 alone weighs 160 - the nat separation pinned here; op 266 + op 237 == 160+0 == 160 == op 283, the partition HOLDS at nat_w 0 beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230 partitioning at their parents there, op 247 holding at 800 there too, op 280 at 800 here, op 281 at 244 here, op 282 at 800 here -- the nat-zero failed record still weighs its 84 decoded bytes under op 281/op 236/op 248 while standing 0 under the nat-gated op 283)")
rep("op 282 page 800 in full (nat_h 0 likewise drops the failed record here by the nat gate: idx 0 alone weighs 800; op 267 + op 241 == 800+0 == 800 == op 282 holds beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230, op 247 holding at 800 there too, op 280 at 800, op 281 at 244)",
    "op 283 page 160 in full (nat_h 0 likewise drops the failed record here by the nat gate: idx 0 alone weighs 160; op 266 + op 237 == 160+0 == 160 == op 283 holds beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 == op 230, op 247 holding at 800 there too, op 280 at 800, op 281 at 244, op 282 at 800)")
rep("op 282 page 900 still (dec_w 0 on the FAILED record moves nothing here - NO dec term; its 100 natural bytes weigh here in full beside idx 0: 800+100; op 267 + op 241 == 800+100 == 900 == op 282, the partition HOLDS at dec_w 0 -- the nat gate holds the dec-zero record here beside op 280 falling to 800 on its dec gate there, op 281 falling to 160 there, op 249 standing at 900 ungated -- the dec separation, inverse of batch159)",
    "op 283 page 160 still (dec_w 0 on the FAILED record charges a zero decoded term here - NO dec-nonzero term, but the charge itself is zero: idx 0 alone weighs 160; op 266 + op 237 == 160+0 == 160 == op 283, the partition HOLDS at dec_w 0 -- the nat gate holds the dec-zero record here beside op 280 falling to 800 on its dec gate there, op 281 falling to 160 there, op 249 standing at 900 ungated, op 250 falling to 160 on its zero charge -- the dec separation, inverse of batch160)")
rep("op 282 page 900 in full (dec_h 0 likewise moves nothing here - NO dec term; idx 1 behind dec_h 0 still weighs its 100 natural bytes here in full; op 267 + op 241 == 800+100 == 900 == op 282 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge and op 275 + op 228 == 800 == op 230 at 800, op 249 at 900, op 280 at 800, op 281 at 160)",
    "op 283 page 160 in full (dec_h 0 likewise charges a zero decoded term here; idx 1 behind dec_h 0 still stands under the nat gate here at a zero decoded charge; op 266 + op 237 == 160+0 == 160 == op 283 holds beside op 276 + op 229 == 160 == op 231 at 160 behind the dec-zero charge and op 275 + op 228 == 800 == op 230 at 800, op 249 at 900, op 280 at 800, op 281 at 160, op 282 at 900)")
rep("op 282 page 900 (every record stands failed now - the failed toggle moves NOTHING here: idx 0 failed at natural dims nat 20x10 dec 5x8 still weighs its 800 natural bytes here beside idx 1 behind dec_h 0 still counted here by the nat gate; op 267 + op 241 == 0+900 == 900 == op 282 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 249 pinned 900, op 281 pinned 160, op 280 pinned 800)",
    "op 283 page 160 (every record stands failed now - the failed toggle moves NOTHING here: idx 0 failed at natural dims nat 20x10 dec 5x8 still weighs its 160 decoded bytes here beside idx 1 behind dec_h 0 still standing under the nat gate here at a zero decoded charge; op 266 + op 237 == 0+160 == 160 == op 283 beside op 274 + op 242 == 0+900==900 == op 244 (idx 1 still weighs there), op 275 + op 228 == 0+800==800 == op 230, op 276 + op 229 == 0+160==160 == op 231 (idx 1 still falls there) and op 250 pinned 160, op 281 pinned 160, op 282 pinned 900, op 280 pinned 800)")
rep("op 282 chrome 64, page pinned 900 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 249 in chrome and 0+900==900 on page beside 0+800==800 on op 230, 0+160==160 on op 231;",
    "op 283 chrome 48, page pinned 160 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 250 in chrome and 0+160==160 on page beside 0+800==800 on op 230, 0+160==160 on op 231;")
rep("op 267/241 chrome pinned 0/64 (split twins: 0+64==64==op 282), op 281 chrome pinned 48 (decoded-charge twin separation), op 280 chrome pinned 64 (decoded-gated natural twin),",
    "op 266/237 chrome pinned 0/48 (split twins: 0+48==48==op 283), op 282 chrome pinned 64 (natural-charge twin separation), op 281 chrome pinned 48 (decoded-gated decoded twin), op 280 chrome pinned 64 (decoded-gated natural twin),")
rep('"nonzero op 282 identical from chrome selection (far args ignored)"',
    '"nonzero op 283 identical from chrome selection (far args ignored)"')
rep('"pure reads: op 282/counts/bytes/out_buf unmoved (page selection)"',
    '"pure reads: op 283/counts/bytes/out_buf unmoved (page selection)"')
rep('"page reset: op 282 falls to 0 with cleared records, chrome pinned 64 (already-failed chrome record still weighs here - NO failed term)"',
    '"page reset: op 283 falls to 0 with cleared records, chrome pinned 48 (already-failed chrome record still weighs here - NO failed term)"')
rep('"page reload restamps its records (fresh records stand at zero dims: op 282 stays 0 while op 256 returns to 2 - the natural-gated separation); chrome pinned 64"',
    '"page reload restamps its records (fresh records stand at zero dims: op 283 stays 0 while op 256 returns to 2 - the natural-gated separation); chrome pinned 48"')
rep('"op 282 with unknown doc_id answers 0"',
    '"op 283 with unknown doc_id answers 0"')
rep('"arg1/arg2/arg_bytes ignored for op 282: far-out-of-range args still answer standing figures"',
    '"arg1/arg2/arg_bytes ignored for op 283: far-out-of-range args still answer standing figures"')

p.write_text(s)
print("labels done; remaining 'op 282' count:", s.count("op 282"))
