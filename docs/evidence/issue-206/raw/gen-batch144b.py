#!/usr/bin/env python3
"""Batch144 judge fixup (gen2): protagonist strings 265->266 with op266+op237 vs op250
partition (incl. pinned nat-zero denial), stage values from probe-batch144.log.
Protagonist positives stay 160. Predecessor op265 legs inside the renamed
protagonist blocks are retitled to op237/op240/op250/op265 pins; the standalone
op265 predecessor define/checks added later only where gen143 pattern kept them
(unknown-doc, far-args, mute vars are handled by macro rename to NATDEC=266)."""
import pathlib
p = pathlib.Path("judges/multidoc/unfailednatdecb_route_doc_test.c")
s = p.read_text()
repls = [
 # Stage A idx0 adopted
 ('"page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 265 page 160 (unfailed record at decoded dims weighs its decoded bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 236 pinned 0 (decoded-gated decoded-bytes twin), op 248 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 258/263 pinned 160/160 (ungated and both-dims twin overlap), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"',
  '"page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 266 page 160 (unfailed record at natural dims weighs its decoded bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 237 pinned 0 (natural-gated decoded-bytes twin), op 240 pinned 0 (img_id-gated twin), op 250 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 258/263/265 pinned 160/160/160 (ungated, both-dims and decoded-gated twin overlap), op 260 pinned 1 (count twin), op 264 pinned 800 (charge separation)"'),
 # Stage B idx1 failed
 ('"page idx 1 failed nat5x5 dec3x7 img9: op 265 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed at decoded dims), op 5 pinned 2 (complement separation: op 265 + op 236 == 244 == op 248, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 236 pinned 84 (decoded-gated decoded-bytes twin), op 248 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 258/263 pinned 160/160 (twin overlap), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"',
  '"page idx 1 failed nat5x5 dec3x7 img9: op 266 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed at natural dims), op 5 pinned 2 (complement separation: op 266 + op 237 == 244 == op 250, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 237/240 pinned 84/84 (natural-gated decoded-bytes twins), op 250 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 258/263/265 pinned 160/160/160 (twin overlap), op 260 pinned 1 (count twin), op 264 pinned 800 (charge separation)"'),
 # Stage C img0
 ('"page idx 1 failed img0 nat9x1 dec2x3: op 265 page 160 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at decoded dims; op 265 + op 236 == 184 against op 248 at 160 - the pinned img_id separation of the img_id-gated parent), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 236 pinned 24 (decoded-gated decoded-bytes twin), op 248 pinned 160 (img_id separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"',
  '"page idx 1 failed img0 nat9x1 dec2x3: op 266 page 160 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at natural dims; op 266 + op 237 == 184 == op 250 at 184, against op 240 at 0 - the pinned img_id separation of the img_id-gated twin), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 237 pinned 24 (natural-gated decoded-bytes twin), op 240 pinned 0 (img_id separation), op 250 pinned 184 (partition), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 264 pinned 800 (charge separation)"'),
 # Stage D nat0x5
 ('"page idx 1 failed img4 nat0x5 dec3x7: op 265 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO nat term; adopted idx 0 stands unfailed at decoded dims weighing 160 decoded), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin - zero term on the failed record), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 84, op 248 pinned 244 (partition 160+84==244)"',
  '"page idx 1 failed img4 nat0x5 dec3x7: op 266 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at natural dims weighing 160 decoded; op 266 + op 237 == 160 against op 250 at 244 - the PINNED partition denial, the failed record at nat_w 0 falls BOTH sums while op 265 + op 236 == 244 == op 248 still partitions), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0 (natural-gated twins fall with the nat term), op 250 pinned 244, op 265 pinned 160 (decoded-gated twin overlap), op 236/248 pinned 84/244 (decoded-gated partition at the same stamps)"'),
 # Stage E nat5x0
 ('"page idx 1 failed img4 nat5x0 dec3x7: op 265 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 84, op 248 pinned 244 (partition 160+84==244)"',
  '"page idx 1 failed img4 nat5x0 dec3x7: op 266 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0, op 250 pinned 244, op 265 pinned 160, op 236/248 pinned 84/244 (decoded-gated partition at the same stamps)"'),
 # Stage F dec0x9
 ('"page idx 1 failed img4 nat5x5 dec0x9: op 265 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 0, op 248 pinned 160 (partition 160+0==160)"',
  '"page idx 1 failed img4 nat5x5 dec0x9: op 266 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0 (zero dec charge on the failed record), op 250 pinned 160 (partition 160+0==160), op 265 pinned 160 (decoded-gated twin)"'),
 # Stage G dec3x0
 ('"page idx 1 failed img4 nat5x5 dec3x0: op 265 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 0, op 248 pinned 160 (partition 160+0==160)"',
  '"page idx 1 failed img4 nat5x5 dec3x0: op 266 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0, op 250 pinned 160 (partition 160+0==160), op 265 pinned 160 (decoded-gated twin)"'),
 # Stage H idx0 restamp failed
 ('"page idx 0 restamped failed: op 265 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 236 pinned 160 and op 248 pinned 160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 264 pinned 0 (natural-charge twin)"',
  '"page idx 0 restamped failed: op 266 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 237/240/250 pinned 160/160/160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 264/265 pinned 0/0 (natural-charge and decoded-gated twins)"'),
 # Stage I chrome mirror
 ('"chrome idx 0 failed nat4x4 dec2x6: op 265 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 248 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 236 chrome pinned 48, op 248 chrome pinned 48, op 264 chrome pinned 0)"',
  '"chrome idx 0 failed nat4x4 dec2x6: op 266 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 250 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 237/240/250 chrome pinned 48/48/48, op 265 chrome pinned 0, op 264 chrome pinned 0)"'),
]
miss = []
for a, b in repls:
    if a not in s:
        miss.append(a[:90])
    s = s.replace(a, b)
print("missed stages:", miss)
# generic protagonist strings
gen = [
 ("op 265 answers 0/0 (fresh records stand at zero decoded dims here - the dims separation at load)",
  "op 266 answers 0/0 (fresh records stand at zero natural dims here - the dims separation at load)"),
 ("op 265 identical from chrome selection (fresh figures)", "op 266 identical from chrome selection (fresh figures)"),
 ("op 265 identical from page selection (selection-independent)", "op 266 identical from page selection (selection-independent)"),
 ("op 265 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
  "op 266 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
 ("op 265 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
  "op 266 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0"),
 ('"op 265 with unknown doc_id answers 0"', '"op 266 with unknown doc_id answers 0"'),
 ('"arg1/arg2/arg_bytes ignored for op 265: far-out-of-range args still answer standing figures"',
  '"arg1/arg2/arg_bytes ignored for op 266: far-out-of-range args still answer standing figures"'),
 ("op 265/counts/bytes/out_buf unmoved (page selection)", "op 266/counts/bytes/out_buf unmoved (page selection)"),
 ("nonzero op 265 identical from chrome selection (far args ignored)", "nonzero op 266 identical from chrome selection (far args ignored)"),
]
for a, b in gen:
    if a not in s:
        print("GEN MISS:", a[:90])
    s = s.replace(a, b)
p.write_text(s)
print("op266 strings", s.count("op 266"))
for i, l in enumerate(s.splitlines(), 1):
    if "op 265 page" in l or "op 265 chrome" in l:
        print("STALE265", i, l[:180])
print("NATDEC160", s.count("DOC_IMAGE_UNFAILED_NATDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
