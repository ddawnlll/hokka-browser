#!/usr/bin/env python3
"""Batch146 RED judge generation: op268 = unfailed IMG_ID-gated NATURAL bytes.

Derived from batch145 judge (unfailednatnatb, op267 natural-gated natural bytes).
Transformation: protagonist NATNAT 267 -> IDNAT 268 (267 kept as pinned
predecessor), values probe-verified in probe-batch146.log (225/244 pins;
268? pre-fix 0). Partition op268+op225==op244 on EVERY stamp (the img_id-0
failed record weighs 0 under op244 too -- NO denial; nat/dec zero stamps
charge zero terms under op225/244 alike). Fresh cores with new titles:
page 1378 / chrome 1280 (probe-batch146.log).
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailednatnatb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailednatnatb_route_doc_test.c", "unfailedidnatb_route_doc_test.c")
s = s.replace("unfailednatnatb", "unfailedidnatb")
s = s.replace("page267.png", "page268.png").replace("page2-267.png", "page2-268.png").replace("chrome267.png", "chrome268.png")
s = s.replace("1379", "1378").replace("1281", "1280")
# protagonist rename: NATNAT -> IDNAT everywhere, then restore 267 define
s = s.replace("DOC_IMAGE_UNFAILED_NATNAT_BYTES", "DOC_IMAGE_UNFAILED_IDNAT_BYTES")
s = s.replace("unfailed_nat_nat_bytes", "unfailed_id_nat_bytes")
s = s.replace("// Batch-145 unfailed-image natural-gated natural bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 267u",
              "// Batch-145 unfailed-image natural-gated natural bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 267u\n\n// Batch-146 unfailed-image img_id-gated natural bytes (failed == 0 with an img_id).\n#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 268u")

# --- protagonist string replacements (stage labels + generics) ---
# Each old protagonist phrase is unique to stage/generic checks; replace by substring.
REPL = [
 # stage A adopted (contains "NO img_id term needed beyond the failed word")
 ("op 267 page 800 (unfailed record at natural dims weighs its natural bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 241 pinned 0 (natural-gated natural-bytes twin), op 242 pinned 0 (img_id-gated twin), op 249 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 257/262 pinned 800/800 (ungated and both-dims twin overlap), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)",
  "op 268 page 800 (unfailed record WITH an img_id weighs its natural bytes here at once - the img_id term admits it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 225 pinned 0 (img_id-gated natural-bytes twin), op 244 pinned 800 (partition 800+0==800), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 257/262/267 pinned 800/800/800 (ungated, both-dims and natural-gated twin overlap), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)"),
 # stage B idx1 failed
 ("op 267 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed at natural dims), op 5 pinned 2 (complement separation: op 267 + op 241 == 900 == op 249, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 241/242 pinned 100/100 (natural-gated natural-bytes twins), op 249 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 257/262/266 pinned 800/800/160 (twin overlap), op 260 pinned 1 (count twin)",
  "op 268 page 800 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id), op 5 pinned 2 (complement separation: op 268 + op 225 == 900 == op 244, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 225 pinned 100 (img_id-gated natural-bytes twin), op 244 pinned 900 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 257/262/267 pinned 800/800/800 (twin overlap), op 260 pinned 1 (count twin)"),
 # stage C img0 failed
 ("op 267 page 800 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at natural dims; op 267 + op 241 == 836 == op 249 at 836, against op 242 at 0 - the pinned img_id separation of the img_id-gated twin), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 241 pinned 36 (natural-gated natural-bytes twin), op 242 pinned 0 (img_id separation), op 249 pinned 836 (partition), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)",
  "op 268 page 800 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 244 falls to 800 with it; op 268 + op 225 == 800 == op 244 at 800 - the partition HOLDS at the img_id-0 stamp, NO denial here unlike op 267 + op 241 == 836 == op 249 at 836 whose img_id-0 failed record weighs 36 under op 241/op 249 while standing 0 under op 225/op 244 - the pinned img_id separation), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 225 pinned 0 (img_id-gated twin), op 241 pinned 36 (natural-gated separation), op 242 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition), op 249 pinned 836 (ungated separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260 pinned 1 (count twin), op 266 pinned 160 (charge separation)"),
 # stage D nat0x5
 ("op 267 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at natural dims weighing 800 natural; op 267 + op 241 == 800 == op 249 at 800 - the partition HOLDS at a zero term, NO denial here unlike op 266 + op 237 == 160 against op 250 at 244 whose failed record loses its 84 decoded bytes under BOTH sums), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 0/0 (natural-gated twins fall with the nat term), op 249 pinned 800, op 266 pinned 160 (decoded-charge twin), op 237/240 pinned 0/0 (decoded-charge twins fall with the nat term)",
  "op 268 page 800 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed WITH an img_id weighing 800 natural; op 268 + op 225 == 800 == op 244 at 800 - the partition HOLDS at a zero term, NO denial: the failed record charges 0 under op 225/op 244 alike while op 267 + op 241 == 800 == op 249 also partitions - figures coincide, gates differ structurally), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 0 (img_id-gated twin falls with the nat term), op 244 pinned 800, op 241/242 pinned 0/0 (natural-gated twins pinned), op 249 pinned 800, op 266 pinned 160 (decoded-charge twin)"),
 # stage E nat5x0
 ("op 267 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 0/0, op 249 pinned 800, op 266 pinned 160, op 237/240 pinned 0/0 (decoded-charge twins fall with the nat term)",
  "op 268 page 800 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 0 (img_id-gated twin), op 244 pinned 800 (partition 800+0==800), op 241/242 pinned 0/0, op 249 pinned 800, op 266 pinned 160"),
 # stage F dec0x9
 ("op 267 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 100/100 (natural twins stand in full - NO dec term here, the dec separation inverted), op 249 pinned 900 (partition 800+100==900), op 266 pinned 160 (decoded-charge twin)",
  "op 268 page 800 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it and there is NO dec term; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 100 (img_id-gated twin stands in full - NO dec term here, the dec separation inverted), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 266 pinned 160 (decoded-charge twin)"),
 # stage G dec3x0
 ("op 267 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 241/242 pinned 100/100, op 249 pinned 900 (partition 800+100==900), op 266 pinned 160 (decoded-charge twin)",
  "op 268 page 800 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed WITH an img_id), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 232 pinned 0 (both-dims twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259/260 pinned 1/1 (single-dims twin overlap), op 225 pinned 100 (img_id-gated twin), op 244 pinned 900 (partition 800+100==900), op 241/242 pinned 100/100, op 249 pinned 900, op 266 pinned 160 (decoded-charge twin)"),
 # stage H restamp failed
 ("op 267 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 241/242/249 pinned 900/900/900, partition 0+900==900), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 257/262/266 pinned 0/0/0 (natural-charge, both-dims and decoded-charge twins)",
  "op 268 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this sum to 0 while op 225/244 pinned 900/900, partition 0+900==900), op 211 pinned 2 (complement twin count, partition 0+1==1 on op 253), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 232 pinned 1 (both-dims twin), op 253 pinned 1 (partition), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259/260 pinned 0/0 (single-dims twins), op 257/262/266/267 pinned 0/0/0/0 (natural-charge, both-dims, decoded-charge and natural-gated twins)"),
 # chrome mirror
 ("op 267 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 249 in chrome and 0+900==900 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 241/242/249 chrome pinned 64/64/64, op 266 chrome pinned 0, op 257 chrome pinned 0)",
  "op 268 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+64==64 on op 244 in chrome and 0+900==900 on page; op 209 pinned 2/1 - adopted separation; op 232 pinned 1/1 - both-dims twin; op 253 pinned 1/1 - partition; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259/260 pinned 0/0 - single-dims twins; op 225/244 chrome pinned 64/64, op 242/249 chrome pinned 64/64, op 241 chrome pinned 64, op 266/267 chrome pinned 0/0, op 257 chrome pinned 0)"),
 # generics
 ("op 267 answers 0/0 (fresh records stand at zero natural dims here - the dims separation at load)",
  "op 268 answers 0/0 (fresh records stand at img_id 0 here - the img_id separation at load)"),
 ("op 267 identical from chrome selection (fresh figures)", "op 268 identical from chrome selection (fresh figures)"),
 ("op 267 identical from page selection (selection-independent)", "op 268 identical from page selection (selection-independent)"),
 ("op 267 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)",
  "op 268 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"),
 ("op 267 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
  "op 268 stays 0 while op 256 returns to 2 - the img_id separation); chrome pinned 0"),
 ("op 267 stays 0 while op 256 returns to 2 - the dims separation",
  "op 268 stays 0 while op 256 returns to 2 - the img_id separation"),
 ('"op 267 with unknown doc_id answers 0"', '"op 268 with unknown doc_id answers 0"'),
 ('"arg1/arg2/arg_bytes ignored for op 267: far-out-of-range args still answer standing figures"',
  '"arg1/arg2/arg_bytes ignored for op 268: far-out-of-range args still answer standing figures"'),
 ("op 267/counts/bytes/out_buf unmoved (page selection)", "op 268/counts/bytes/out_buf unmoved (page selection)"),
 ("nonzero op 267 identical from chrome selection (far args ignored)", "nonzero op 268 identical from chrome selection (far args ignored)"),
]
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:110])
    s = s.replace(a, b)

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidnatb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID-gated NATURAL BYTES resolve in
//            the named document (batch 146)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image img_id-gated
//   natural bytes (the records whose host decode stamp did not fail
//   and which carry an adopted identity, weighed at natural dims) has
//   no aggregate read on the batch-16 numeric multiplex. Batches
//   90-145 filled the gated image-ledger matrix: the adopted gate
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
//   (batch 143, op 265) and its natural-gated-decoded-bytes twin
//   (batch 144, op 266) and its natural-gated-natural-bytes twin
//   (batch 145, op 267) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed
//   records at natural dims without natural terms (op 257), weigh
//   the unfailed records at decoded dims without natural terms
//   (op 258), count the unfailed records at decoded dims (op 259),
//   count the unfailed records at natural dims (op 260), count the
//   unfailed records at both dims (op 261), weigh the unfailed
//   records at both dims at natural dims (op 262), weigh the
//   unfailed records at both dims at decoded dims (op 263), weigh
//   the unfailed records at decoded dims at natural dims (op 264),
//   weigh the unfailed records at decoded dims at decoded dims
//   (op 265), weigh the unfailed records at natural dims at
//   decoded dims (op 266), weigh the unfailed records at natural
//   dims at natural dims (op 267 — the natural-gated twin: the
//   same stamps weigh 800 there while weighing 800 here — pinned
//   overlap on every stamp where the unfailed record carries an
//   img_id; separated structurally by the img_id term here against
//   the natural-dims gate there, and pinned apart on the
//   img_id-0 FAILED neighbour: op 267 + op 241 == 836 == op 249
//   while op 268 + op 225 == 800 == op 244 at the same stamp),
//   weigh the FAILED records with an img_id at natural dims
//   (op 225 — the complement itself: this sum resolves
//   op 268 + op 225 against op 244 on EVERY stamp, pinned
//   800+100==900 with one record failed at 5x5 dec 3x7 img 9,
//   800+0==800 at img_id 0 (the partition HOLDS — the img_id-0
//   failed record weighing 0 under op 244 too, NO denial here
//   unlike op 267 + op 241 against op 249 whose img_id-0 failed
//   record weighs 36 under both those sums while falling out of
//   op 225/op 244/op 268 alike), 800+0==800 at nat_w 0 and nat_h 0
//   (zero-term stamps, again NO denial), 800+100==900 at dec_w 0
//   and dec_h 0, 0+900==900 with idx 0 restamped failed, and
//   0+64==64 in chrome) and weigh the with-img_id natural bytes
//   (op 244 — the parent: the adopted idx 0 weighs the same 800
//   here at once — pinned overlap; the img_id-0 failed record
//   falls out of op 244 too, so the partition holds where
//   op 267's parent op 249 weighs 836) yet never how many NATURAL
//   bytes the records stand UNFAILED WITH an img_id weigh under
//   no other term, because op 225 counts the failed complement,
//   op 244 asks for no failed word, op 267 asks for natural dims
//   instead of an identity, and op 257 asks for no identity
//   term. The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 268 -> the UNFAILED image IMG_ID-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (the sum of nat_w*nat_h*4 over
//                         records with failed == 0 AND
//                         img_id != 0 — NO nat/dec-nonzero
//                         terms; the img_id-gated-natural-bytes
//                         twin of `id_natural_image_bytes`
//                         op 244 on the failed word, exactly as
//                         `failed_id_natural_image_bytes`
//                         op 225 charges natural bytes on the
//                         failed img_id gate and this sum
//                         twins op 225 on the failed word —
//                         the thirteenth complement read in the
//                         family, arriving as the img_id-gated
//                         twin of batch 145's natural-gated
//                         natural-bytes twin)
//   Numeric op 268 is the next free slot after numeric op 267
//   (unfailed natural-gated natural bytes, batch 145);
//   numeric ops 0-267 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 268 sums unfailed records with an img_id exactly
//   as the failed word op 117 reports per record and the img_id
//   word op 112 reports per record; probe-verified against
//   probe-batch146.log pins op 225/op 244 directly): a fresh
//   record at img_id 0 weighs zero here while op 256 counts it
//   at once (the img_id separation pinned below), a failed record
//   falls here while op 244 still weighs it (the complement
//   separation pinned below), and an adopted not-failed record
//   weighs here at once (pinned overlap with op 244's first 800).
//   No natural/decoded-nonzero terms here: an unfailed record at
//   nat_w 0 still weighs its (zero) natural bytes here in full
//   while falling out of op 267 (separated from op 267 which
//   demands natural dims — pinned overlap at nat-nonzero stamps,
//   img_id separation here).
//   Lifecycle (probe-verified, probe-batch146 — same stamps as
//   probe-batch145, partition op 268 + op 225 vs op 244 with NO
//   img_id-0 denial): `hokka_image_set_meta_decoded`
//   (routed image op 4) stamps fresh records at load (img_id/
//   nat/dec all 0, failed 0), so op 268 answers 0 on a fresh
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
//   - fresh-load pin: op 268 answers 0/0; op 19 fuses cores as
//     pinned (page 1378, chrome 1280, fused 2658/1280) [titles
//     page-unfailedidnatb / chrome-unfailedidnatb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 268 page 800 at once, op 225 pinned 0, op 244
//     pinned 800 (partition 800+0==800), op 257/262/267 pinned
//     800/800/800 (overlap twins), op 266 pinned 160 (charge
//     separation), op 260 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 268 page 800
//     still, op 225 pinned 100, op 244 pinned 900
//     (partition 800+100==900);
//   - img0 restamp on the failed record: op 268 800 still
//     (op225 0, op244 800 — the partition HOLDS at img_id 0, NO
//     denial; op241 36 / op249 836 pinned apart);
//     nat-zero restamps move op 268 nothing (800 still; op225
//     falls to 0 and the partition HOLDS 800+0==800 against
//     op244 at 800); dec-zero restamps move op 268 nothing
//     (800 still; op225 stands at 100, partition 800+100==900,
//     while op262 falls);
//   - idx 0 restamped failed -> op 268 page 0, op 225/244
//     pinned 900/900 (partition 0+900==900);
//   - chrome failed nat 4x4 dec 2x6 -> op 268 chrome 0,
//     op 225/244 chrome pinned 64/64;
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
# fix truncations introduced by naive earlier replace inside copied comments:
# protagonist stage labels that still say "op 267" outside header are pinned checks of the predecessor -- fine.
pathlib.Path("judges/multidoc/unfailedidnatb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define268", s.count("#define DOC_IMAGE_UNFAILED_IDNAT_BYTES 268u"))
print("define267", s.count("#define DOC_IMAGE_UNFAILED_NATNAT_BYTES 267u"))
print("stale natnatb", s.count("unfailednatnatb"))
print("IDNAT800 checks", s.count("DOC_IMAGE_UNFAILED_IDNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("IDNAT total refs", s.count("DOC_IMAGE_UNFAILED_IDNAT_BYTES"))
for i, l in enumerate(s.splitlines(), 1):
    if "op 267 page" in l or "op 267 chrome" in l:
        print("STALE267-PROTAG", i, l[:120])
