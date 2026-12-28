#!/usr/bin/env python3
"""Batch143 judge fixup: protagonist DECDEC blocks currently carry op264's 800 values.
Correct them to 160 (dec5x8) and retitle strings 264->265 with partition op265+op236 vs op248.
Also add op264 predecessor legs? Batch142 judge did NOT keep op263 legs, so batch143 keeps no op264 legs
beyond the renamed protagonist blocks; instead insert op264 checks inside protagonist blocks is unnecessary.
Follow batch142 precedent: protagonist-only, ops 0-264 pinned via other checks already present.
"""
import pathlib, re
p = pathlib.Path("judges/multidoc/unfaileddecdedb_route_doc_test.c")
s = p.read_text()
# 1. numeric positives for protagonist: ==800 -> ==160 (only DECDEC macro lines)
s = s.replace("DOC_IMAGE_UNFAILED_DECDEC_BYTES, DOC_PAGE, 0, 0, 0) == 800",
              "DOC_IMAGE_UNFAILED_DECDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160")
# 2. check-string protagonist values
repls = [
 ("op 265 page 800", "op 265 page 160"),  # safety if any
]
for a,b in repls: s = s.replace(a,b)
# strings currently say "op 264 page 800..." for protagonist blocks -> retitle per-stage with correct partition text
# Stage A idx0 adopted
s = s.replace(
 '"page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 264 page 800 (unfailed record at decoded dims weighs its natural bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 235 pinned 0 (decoded-gated natural-bytes twin), op 247 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 257/262 pinned 800/800 (ungated and both-dims twin overlap), op 259 pinned 1 (count twin)"',
 '"page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 265 page 160 (unfailed record at decoded dims weighs its decoded bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 236 pinned 0 (decoded-gated decoded-bytes twin), op 248 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 258/263 pinned 160/160 (ungated and both-dims twin overlap), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"')
# Stage B idx1 failed
s = s.replace(
 '"page idx 1 failed nat5x5 dec3x7 img9: op 264 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed at decoded dims), op 5 pinned 2 (complement separation: op 264 + op 235 == 900 == op 247, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 235 pinned 100 (decoded-gated natural-bytes twin), op 247 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 257/262 pinned 800/800 (twin overlap), op 259 pinned 1 (count twin)"',
 '"page idx 1 failed nat5x5 dec3x7 img9: op 265 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed at decoded dims), op 5 pinned 2 (complement separation: op 265 + op 236 == 244 == op 248, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 236 pinned 84 (decoded-gated decoded-bytes twin), op 248 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 258/263 pinned 160/160 (twin overlap), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"')
# Stage C img0
s = s.replace(
 '"page idx 1 failed img0 nat9x1 dec2x3: op 264 page 800 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at decoded dims; op 264 + op 235 == 836 against op 247 at 800 - the pinned img_id separation of the img_id-gated parent), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 235 pinned 36 (decoded-gated natural-bytes twin), op 247 pinned 800 (img_id separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (count twin)"',
 '"page idx 1 failed img0 nat9x1 dec2x3: op 265 page 160 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at decoded dims; op 265 + op 236 == 184 against op 248 at 160 - the pinned img_id separation of the img_id-gated parent), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 236 pinned 24 (decoded-gated decoded-bytes twin), op 248 pinned 160 (img_id separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (count twin), op 264 pinned 800 (charge separation)"')
# Stage D nat0x5
s = s.replace(
 '"page idx 1 failed img4 nat0x5 dec3x7: op 264 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin - zero term on the failed record), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap)"',
 '"page idx 1 failed img4 nat0x5 dec3x7: op 265 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO nat term; adopted idx 0 stands unfailed at decoded dims weighing 160 decoded), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin - zero term on the failed record), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 84, op 248 pinned 244 (partition 160+84==244)"')
# Stage E nat5x0
s = s.replace(
 '"page idx 1 failed img4 nat5x0 dec3x7: op 264 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap)"',
 '"page idx 1 failed img4 nat5x0 dec3x7: op 265 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 84, op 248 pinned 244 (partition 160+84==244)"')
# Stage F dec0x9
s = s.replace(
 '"page idx 1 failed img4 nat5x5 dec0x9: op 264 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap)"',
 '"page idx 1 failed img4 nat5x5 dec0x9: op 265 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 0, op 248 pinned 160 (partition 160+0==160)"')
# Stage G dec3x0
s = s.replace(
 '"page idx 1 failed img4 nat5x5 dec3x0: op 264 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap)"',
 '"page idx 1 failed img4 nat5x5 dec3x0: op 265 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at decoded dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 236 pinned 0, op 248 pinned 160 (partition 160+0==160)"')
# Stage H idx0 restamp failed
s = s.replace(
 '"page idx 0 restamped failed: op 264 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 235 pinned 800 and op 247 pinned 800, partition 0+800==800), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins)"',
 '"page idx 0 restamped failed: op 265 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 236 pinned 160 and op 248 pinned 160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 264 pinned 0 (natural-charge twin)"')
# Stage I chrome mirror
s = s.replace(
 '"chrome idx 0 failed nat4x4 dec2x6: op 264 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+1==1 / 0+1==1 on both documents for op 253; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins)"',
 '"chrome idx 0 failed nat4x4 dec2x6: op 265 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 248 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 236 chrome pinned 48, op 248 chrome pinned 48, op 264 chrome pinned 0)"')
# generic remaining protagonist strings: fresh/pure/reset/reload/unknown/far-arg
s = s.replace("op 264 answers 0/0 (fresh records stand at zero decoded dims here - the dims separation at load)",
              "op 265 answers 0/0 (fresh records stand at zero decoded dims here - the dims separation at load)")
s = s.replace("op 264 identical from chrome selection (fresh figures)", "op 265 identical from chrome selection (fresh figures)")
s = s.replace("op 264 identical from page selection (selection-independent)", "op 265 identical from page selection (selection-independent)")
s = s.replace("op 264 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)",
              "op 265 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)")
s = s.replace("op 264 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
              "op 265 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0")
s = s.replace('"op 264 with unknown doc_id answers 0"', '"op 265 with unknown doc_id answers 0"')
s = s.replace('"arg1/arg2/arg_bytes ignored for op 264: far-out-of-range args still answer standing figures"',
              '"arg1/arg2/arg_bytes ignored for op 265: far-out-of-range args still answer standing figures"')
s = s.replace("op 264/counts/bytes/out_buf unmoved (page selection)", "op 265/counts/bytes/out_buf unmoved (page selection)")
s = s.replace("page_unfailed_dec_nat_bytes", "page_unfailed_dec_dec_bytes")
s = s.replace("chrome_unfailed_dec_nat_bytes", "chrome_unfailed_dec_dec_bytes")
# fix header lifecycle line that says probe-batch142
s = s.replace("probe-batch141, partition op 264 + op 235 vs op 247", "probe-batch142, partition op 265 + op 236 vs op 248")
p.write_text(s)
print("DECDEC page160", s.count("DOC_IMAGE_UNFAILED_DECDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("DECDEC page800 left", s.count("DOC_IMAGE_UNFAILED_DECDEC_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("op264 page 800 strings left", s.count("op 264 page 800"))
print("op265 strings", s.count("op 265"))
for i,l in enumerate(s.splitlines(),1):
    if "op 264 page" in l: print("STALE264", i, l[:200])
