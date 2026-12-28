#!/usr/bin/env python3
"""Batch145 RED judge generation: op267 = unfailed NATURAL-gated NATURAL bytes.

Derived from batch144 judge (unfailednatdecb, op266 natural-gated decoded bytes).
Transformation: protagonist define NATDEC 266 -> NATNAT 267 (266 kept as pinned
predecessor), page positive 160 -> 800 (nat bytes of idx0 nat20x10 = 20*10*4).
Complement twin of op241 (failed natural-gated natural bytes); partition
op267 + op241 == op249 on EVERY stamp (nat-zero stamps charge a zero term under
op249 too -- NO denial, unlike op266/op237 vs op250). Values probe-verified in
probe-batch145.log (241/242/249 columns; 267? pre-fix 0).
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailednatdecb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailednatdecb_route_doc_test.c", "unfailednatnatb_route_doc_test.c")
s = s.replace("unfailednatdecb", "unfailednatnatb")
s = s.replace("page266.png", "page267.png").replace("page2-266.png", "page2-267.png").replace("chrome266.png", "chrome267.png")

# protagonist rename: NATDEC -> NATNAT everywhere (incl. its define line value below)
s = s.replace("DOC_IMAGE_UNFAILED_NATDEC_BYTES", "DOC_IMAGE_UNFAILED_NATNAT_BYTES")
s = s.replace("unfailed_nat_dec_bytes", "unfailed_nat_nat_bytes")
# fix define: NATNAT becomes 267, NATDEC 266 restored as pinned predecessor
s = s.replace("// Batch-144 unfailed-image natural-gated decoded bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 266u",
              "// Batch-144 unfailed-image natural-gated decoded bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u\n\n// Batch-145 unfailed-image natural-gated natural bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 267u")

# protagonist page positive 160 -> 800 (stages A-G only; zero legs stay 0)
n160 = s.count("hokka_doc_state_op(DOC_IMAGE_UNFAILED_NATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_NATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_NATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800")
print("stage positives renamed:", n160)

STAGES = [
 ("chrome idx 0 failed nat4x4 dec2x6: op 266 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+48==48 on op 250 in chrome and 0+160==160 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 237/240/250 chrome pinned 48/48/48, op 265 chrome pinned 0, op 264 chrome pinned 0)",
  '"chrome idx 0 failed nat4x4 dec2x6: op 267 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 249 in chrome and 0+900==900 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 241/242/249 chrome pinned 64/64/64, op 266 chrome pinned 0, op 257 chrome pinned 0)"'),
 ("page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 266 page 160 (unfailed record at natural dims weighs its decoded bytes here at once - NO img_id term needed beyond the failed word)",
  '"page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 267 page 800 (unfailed record at natural dims weighs its natural bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 241 pinned 0 (natural-gated natural-bytes twin), op 242 pinned 0 (img_id-gated twin), op 249 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 257/262 pinned 800/800 (ungated and both-dims twin overlap), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)"'),
 ("page idx 1 failed nat5x5 dec3x7 img9: op 266 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed at natural dims), op 5 pinned 2 (complement separation: op 266 + op 237 == 244 == op 250, the partition)",
  '"page idx 1 failed nat5x5 dec3x7 img9: op 267 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed at natural dims), op 5 pinned 2 (complement separation: op 267 + op 241 == 900 == op 249, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 241/242 pinned 100/100 (natural-gated natural-bytes twins), op 249 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 257/262/266 pinned 800/800/160 (twin overlap), op 260 pinned 1 (count twin)"'),
 ("page idx 1 failed img0 nat9x1 dec2x3: op 266 page 160 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at natural dims; op 266 + op 237 == 184 == op 250 at 184, against op 240 at 0 - the pinned img_id separation of the img_id-gated twin), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 237 pinned 24 (natural-gated decoded-bytes twin), op 240 pinned 0 (img_id separation), op 250 pinned 184 (partition), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 264 pinned 800 (charge separation)",
  '"page idx 1 failed img0 nat9x1 dec2x3: op 267 page 800 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at natural dims; op 267 + op 241 == 836 == op 249 at 836, against op 242 at 0 - the pinned img_id separation of the img_id-gated twin), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 241 pinned 36 (natural-gated natural-bytes twin), op 242 pinned 0 (img_id separation), op 249 pinned 836 (partition), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)"'),
 ("page idx 1 failed img4 nat0x5 dec3x7: op 266 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at natural dims weighing 160 decoded; op 266 + op 237 == 160 against op 250 at 244 - the PINNED partition denial, the failed record at nat_w 0 falls BOTH sums while op 265 + op 236 == 244 == op 248 still partitions), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0 (natural-gated twins fall with the nat term), op 250 pinned 244, op 265 pinned 160 (decoded-gated twin overlap), op 236/248 pinned 84/244 (decoded-gated partition at the same stamps)",
  '"page idx 1 failed img4 nat0x5 dec3x7: op 267 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at natural dims weighing 800 natural; op 267 + op 241 == 800 == op 249 at 800 - the partition HOLDS at a zero term, NO denial here unlike op 266 + op 237 == 160 against op 250 at 244 whose failed record loses its 84 decoded bytes under BOTH sums), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 0/0 (natural-gated twins fall with the nat term), op 249 pinned 800, op 266 pinned 160 (decoded-charge twin), op 237/240 pinned 0/0 (decoded-charge twins fall with the nat term)"'),
 ("page idx 1 failed img4 nat5x0 dec3x7: op 266 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0, op 250 pinned 244, op 265 pinned 160, op 236/248 pinned 84/244 (decoded-gated partition at the same stamps)",
  '"page idx 1 failed img4 nat5x0 dec3x7: op 267 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 0/0, op 249 pinned 800, op 266 pinned 160, op 237/240 pinned 0/0 (decoded-charge twins fall with the nat term)"'),
 ("page idx 1 failed img4 nat5x5 dec0x9: op 266 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0 (zero dec charge on the failed record), op 250 pinned 160 (partition 160+0==160), op 265 pinned 160 (decoded-gated twin)",
  '"page idx 1 failed img4 nat5x5 dec0x9: op 267 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 100/100 (natural twins stand in full - NO dec term here, the dec separation inverted), op 249 pinned 900 (partition 800+100==900), op 266 pinned 160 (decoded-charge twin)"'),
 ("page idx 1 failed img4 nat5x5 dec3x0: op 266 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 237/240 pinned 0/0, op 250 pinned 160 (partition 160+0==160), op 265 pinned 160 (decoded-gated twin)",
  '"page idx 1 failed img4 nat5x5 dec3x0: op 267 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 100/100, op 249 pinned 900 (partition 800+100==900), op 266 pinned 160 (decoded-charge twin)"'),
 ("page idx 0 restamped failed: op 266 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 237/240/250 pinned 160/160/160, partition 0+160==160), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 264/265 pinned 0/0 (natural-charge and decoded-gated twins)",
  '"page idx 0 restamped failed: op 267 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 241/242/249 pinned 900/900/900, partition 0+900==900), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 257/262/266 pinned 0/0/0 (natural-charge, both-dims and decoded-charge twins)"'),
]
miss = []
for needle_start, new_line in STAGES:
    # find the full line containing needle_start
    lines = s.split("\n")
    found = False
    for i, l in enumerate(lines):
        if needle_start in l:
            indent = l[:len(l) - len(l.lstrip())]
            lines[i] = indent + new_line  # new_line already ends with '",'
            found = True
            break
    if not found:
        miss.append(needle_start[:80])
    s = "\n".join(lines)
print("missed stages:", miss)

# generic protagonist strings (fresh / selection / pure / reset / unknown / far-args)
gen = [
 ("op 266 answers 0/0 (fresh records stand at zero natural dims here - the dims separation at load)",
  "op 267 answers 0/0 (fresh records stand at zero natural dims here - the dims separation at load)"),
 ("op 266 identical from chrome selection (fresh figures)", "op 267 identical from chrome selection (fresh figures)"),
 ("op 266 identical from page selection (selection-independent)", "op 267 identical from page selection (selection-independent)"),
 ("op 266 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
  "op 267 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
 ("op 266 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
  "op 267 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0"),
 ('"op 266 with unknown doc_id answers 0"', '"op 267 with unknown doc_id answers 0"'),
 ('"arg1/arg2/arg_bytes ignored for op 266: far-out-of-range args still answer standing figures"',
  '"arg1/arg2/arg_bytes ignored for op 267: far-out-of-range args still answer standing figures"'),
 ("op 266/counts/bytes/out_buf unmoved (page selection)", "op 267/counts/bytes/out_buf unmoved (page selection)"),
 ("nonzero op 266 identical from chrome selection (far args ignored)", "nonzero op 267 identical from chrome selection (far args ignored)"),
]
for a, b in gen:
    if a not in s:
        print("GEN MISS:", a[:90])
    s = s.replace(a, b)

pathlib.Path("judges/multidoc/unfailednatnatb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define267", s.count("#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 267u"))
print("define266", s.count("#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u"))
print("stale file name", s.count("unfailednatdecb"))
for i, l in enumerate(s.splitlines(), 1):
    if "op 266 page" in l or "op 266 chrome" in l:
        print("STALE266", i, l[:160])
print("NATNAT800", s.count("DOC_IMAGE_UNFAILED_NATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
