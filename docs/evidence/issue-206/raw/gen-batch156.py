#!/usr/bin/env python3
"""Batch156 RED judge generation (derived from batch155 judge).

Batch 156 = numeric op 278: UNFAILED img_id+natural-gated DECODED
bytes (failed==0 && img_id!=0 && nat_w!=0 && nat_h!=0, NO dec term,
charge dec_w*dec_h*4) -- the decoded-charge twin of batch152 op274,
complement twin of op240 against parent op245.
Partition op278+op240==op245 on EVERY stamp EXCEPT the nat-zero
stamps (160+0 != 244 there: the nat-zero failed record weighs its
84 decoded bytes under op245 but under NEITHER twin -- the DENIAL
pinned here, unlike batch154 op276 where the img_id-0 record
weighed 0 under op231 too and the partition held). At img_id-0
both sums exclude the record (op245 gates on img_id too), so the
partition HOLDS there (160+0==160).

Derived from batch155 judge (unfailedidbothcntb, op277):
  - protagonist macro DOC_IMAGE_UNFAILED_IDBOTH_CNT (277) ->
    new DOC_IMAGE_UNFAILED_IDNATDEC_BYTES (278); protagonist
    check blocks relabelled op278; values 160/0 in place of 1/0;
    twin/parent pins 227/253 -> 240/245 (0/0, 84/244, 0/160,
    0/244-denial, 0/244-denial, 0/160, 0/160, 160/160, 48/48).
  - titles unfailedidbothcntb -> unfailedidnatdecb (same length 17;
    fresh cores probe156: page 1381, chrome 1283, fused 2664).
  - save-progress: add op278 locals beside op277 locals.
Stage-label pairs derived from batch155 labels; MISS is fatal.
Judge and implementation change in separate commits [M:I10].
"""
import pathlib

old = pathlib.Path("judges/multidoc/unfailedidbothcntb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedidbothcntb_route_doc_test.c", "unfailedidnatdecb_route_doc_test.c")
s = s.replace("unfailedidbothcntb", "unfailedidnatdecb")
s = s.replace("page277.png", "page278.png").replace("page2-277.png", "page2-278.png").replace("chrome277.png", "chrome278.png")

# --- protagonist define: add op278 after the op277 define ---
s = s.replace(
"""// Batch-155 unfailed-image img_id+both-dims-gated count (failed == 0
// with an img_id at natural AND decoded dims).
#define DOC_IMAGE_UNFAILED_IDBOTH_CNT 277u""",
"""// Batch-155 unfailed-image img_id+both-dims-gated count (failed == 0
// with an img_id at natural AND decoded dims) (pinned predecessor
// in this judge).
#define DOC_IMAGE_UNFAILED_IDBOTH_CNT 277u

// Batch-156 unfailed-image img_id+natural-gated decoded bytes
// (failed == 0 with an img_id at natural dims, charging decoded
// bytes; NO decoded-dims term).
#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u""")
assert s.count("#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u") == 1

# --- fresh cores: same-length titles (17), srcs 277->278 same length;
# probe156 measured page 1381 / chrome 1283 / fused 2664 ---
assert s.count("#define PAGE_CORE_FRESH    1382ULL") == 1
assert s.count("#define CHROME_CORE_FRESH  1284ULL") == 1
s = s.replace("#define PAGE_CORE_FRESH    1382ULL", "#define PAGE_CORE_FRESH    1381ULL")
s = s.replace("#define CHROME_CORE_FRESH  1284ULL", "#define CHROME_CORE_FRESH  1283ULL")
s = s.replace("page 1382, chrome 1284, fused 2666/1284", "page 1381, chrome 1283, fused 2664/1283")
s = s.replace("page core 1382, chrome core 1284, page fused\n// op 19 under page selection 2666 = 1382+1284, chrome 1284",
              "page core 1381, chrome core 1283, page fused\n// op 19 under page selection 2664 = 1381+1283, chrome 1283")
s = s.replace("page 2666 = 1382+1284, chrome\n    //    1284", "page 2664 = 1381+1283, chrome\n    //    1283")
s = s.replace("2666 = 1382+1284", "2664 = 1381+1283")

# --- protagonist token rewrite: relabel op 277 blocks, swap macro ---
lines = s.split("\n")
PROTAG_FRAGMENTS = [
    "op 277 page 1 (unfailed record WITH an img_id AT BOTH DIMS counts here at once",
    "op 277 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at both dims, counting here)",
    "op 277 page 1 still (img_id-0 restamp on the FAILED record moves nothing here",
    "op 277 page 1 still (nat_w 0 on the FAILED record moves nothing here",
    "op 277 page 1 in full (nat_h 0 likewise",
    "op 277 page 1 still (dec_w 0 on the FAILED record moves nothing here",
    "op 277 page 1 in full (dec_h 0 likewise",
    "op 277 page 0 (every record stands failed now",
    "op 277 chrome 0, page pinned 0",
    "op 277 answers 0/0",
    "op 277 identical",
    "op 277 falls to 0",
    "op 277 stays 0",
    "op 277 with unknown doc_id",
    "arg1/arg2/arg_bytes ignored for op 277",
    "nonzero op 277",
    "op 277/counts/bytes/out_buf",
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
            if "DOC_IMAGE_UNFAILED_IDBOTH_CNT" in lines[k]:
                lines[k] = lines[k].replace("DOC_IMAGE_UNFAILED_IDBOTH_CNT", "DOC_IMAGE_UNFAILED_IDNATDEC_BYTES")
                changed = True
        if changed:
            count_blocks += 1
s = "\n".join(lines)
print("protagonist blocks rewritten:", count_blocks)
print("IDNATDEC refs:", s.count("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES"))
print("IDBOTH_CNT refs (predecessor pins kept):", s.count("DOC_IMAGE_UNFAILED_IDBOTH_CNT"))

# --- values: protagonist == 1 -> == 160 inside protagonist blocks only ---
s = s.replace("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0) == 1",
              "DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160")
print("protag160:", s.count("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))

# --- save-progress vars: add op278 locals beside op277 locals ---
s = s.replace(
"""        const uint64_t page_unfailed_id_both_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTH_CNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTH_CNT, DOC_CHROME, 0, 0, 0);""",
"""        const uint64_t page_unfailed_id_both_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTH_CNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_both_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDBOTH_CNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_unfailed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 0, 0, 0);""")
assert "page_unfailed_id_nat_dec_bytes" in s
s = s.replace(
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_both_count,""",
"""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_id_nat_dec_bytes,""")
assert "page_unfailed_id_nat_dec_bytes &&" in s

# --- stage-label replacements (fatal on miss) ---
REPL = [
("op 277 page 1 (unfailed record WITH an img_id AT BOTH DIMS counts here at once - the img_id+nat+dec terms admit it), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 227 pinned 0 (img_id+both-dims count twin), op 253 pinned 1 (partition 1+0==1), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 261 pinned 1 (both-dims count twin - value-identical here), op 275 pinned 800 (natural-charge twin separation), op 276 pinned 160 (decoded-charge twin separation)",
 "op 278 page 160 (unfailed record WITH an img_id AT NATURAL DIMS weighs its decoded bytes here at once - the img_id+nat terms admit it, NO dec term needed), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 240 pinned 0 (img_id+natural decoded-bytes twin), op 245 pinned 160 (partition 160+0==160), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (decoded-count, natural-count, both-dims, img_id-gated and img_id+decoded count twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin - value-identical here), op 274 pinned 800 (natural-charge twin separation), op 275/276 pinned 800/160 (both-dims charge twins separation), op 277 pinned 1 (both-dims count twin separation)"),
("op 277 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at both dims, counting here), op 5 pinned 2 (complement separation: op 277 + op 227 == 2 == op 253, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 227 pinned 1 (img_id+both-dims count twin), op 253 pinned 2 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 261 pinned 1 (both-dims count twin), op 275 pinned 800 (natural-charge twin separation), op 276 pinned 160 (decoded-charge twin separation)",
 "op 278 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed WITH an img_id at natural dims, weighing its decoded bytes), op 5 pinned 2 (complement separation: op 278 + op 240 == 244 == op 245, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 240 pinned 84 (img_id+natural decoded-bytes twin), op 245 pinned 244 (partition), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259/260/261/270/271 pinned 1/1/1/1/1 (twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 275 pinned 800 (both-dims natural-charge twin separation), op 276 pinned 160 (both-dims decoded-charge twin separation), op 277 pinned 1 (both-dims count twin separation)"),
("op 277 page 1 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it BUT op 253 still counts it at 2; op 277 + op 227 == 1 != 2 == op 253 at 2 - the partition DENIED at the img_id-0 stamp, the denial pinned: the img_id-0 failed record counts under op 253 alone while falling BOTH twins alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 in both twins here) - unlike batch154 op276, where the same record weighed 0 decoded bytes under op 231 too and the partition held; beside op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 227 pinned 0 (img_id+both-dims count twin falls with the img_id-0 record), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 253 pinned 2 (parent still counts the img_id-0 record - the denial), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 261 pinned 1 (both-dims count twin), op 275 pinned 800 (natural-charge twin separation)",
 "op 278 page 160 still (img_id-0 restamp on the FAILED record moves nothing here - the failed term already dropped it AND op 245 falls to 160 with it; op 278 + op 240 == 160 == op 245 at 160 - the partition HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed record weighing 0 decoded bytes under op 245 too falls both sums alike (its 24 decoded bytes weigh under op 236/op 250 while standing 0 here), beside op 275 + op 228 == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning at their parents there), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 240 pinned 0 (img_id+natural decoded-bytes twin), op 241 pinned 36 (natural-gated separation), op 225 pinned 0 (img_id-gated twin), op 245 pinned 160 (partition), op 249 pinned 836 (ungated separation), op 250 pinned 184 (ungated decoded separation), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 260/270/271 pinned 1/1/1 (count twins - twin overlap), op 266 pinned 160 (natural-gated decoded-charge twin), op 274 pinned 800 (natural-charge twin separation), op 277 pinned 1 (both-dims count twin separation)"),
]
miss = 0
for a, b in REPL:
    if a not in s:
        print("MISS:", a[:130]); miss += 1
    s = s.replace(a, b)
print("misses:", miss)
assert miss == 0, "fatal: stale protagonist labels would survive"

# --- header rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedidnatdecb_route_doc_test.c — the per-document
//            UNFAILED image IMG_ID+NATURAL-gated DECODED bytes resolve
//            in the named document (batch 156)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image
//   img_id+natural-gated decoded bytes (the records whose host decode
//   stamp did not fail, which carry an adopted identity, and which
//   stand at natural dims, weighing their decoded bytes) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-155
//   filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id family
//   (ops 243-248), the ungated totals (ops 249-255), the unfailed
//   record COUNT (batch 134, op 256), its natural-bytes twin (batch
//   135, op 257), its decoded-bytes twin (batch 136, op 258), its
//   decoded-count twin (batch 137, op 259), its natural-count twin
//   (batch 138, op 260), its both-dims-count twin (batch 139, op 261),
//   its both-dims-natural-bytes twin (batch 140, op 262), its
//   both-dims-decoded-bytes twin (batch 141, op 263), its
//   decoded-gated-natural-bytes twin (batch 142, op 264), its
//   decoded-gated-decoded-bytes twin (batch 143, op 265), its
//   natural-gated-decoded-bytes twin (batch 144, op 266), its
//   natural-gated-natural-bytes twin (batch 145, op 267), its
//   img_id-gated natural-bytes twin (batch 146, op 268), its
//   img_id-gated decoded-bytes twin (batch 147, op 269), its
//   img_id-gated count twin (batch 148, op 270), its
//   img_id+decoded-gated count twin (batch 149, op 271), its
//   img_id+decoded-gated natural-bytes twin (batch 150, op 272), its
//   img_id+decoded-gated decoded-bytes twin (batch 151, op 273), its
//   img_id+natural-gated natural-bytes twin (batch 152, op 274), its
//   img_id+both-dims-gated natural-bytes twin (batch 153, op 275), its
//   img_id+both-dims-gated decoded-bytes twin (batch 154, op 276) and
//   its img_id+both-dims-gated count twin (batch 155, op 277)
//   — but a host auditing image adoption can weigh the unfailed
//   records at natural dims without an identity term (op 266 — the
//   ungated twin: the same stamps weigh 160 there while weighing 160
//   here on the adopted record; separated structurally by the
//   img_id term here against the ungated charge there, and pinned
//   apart jointly by the img_id+natural-gated op 240 twin here at
//   the img_id-0 stamp, where op 266 still weighs the img_id-0
//   failed record at a zero term while op 237 stands at 24 and both
//   twins stand at 160/0), weigh the unfailed records with an img_id
//   at natural dims at natural dims (op 274 — the natural-charge
//   twin: the same stamps weigh 800 there while weighing 160 here),
//   weigh the unfailed records with an img_id at natural dims at
//   decoded dims without a failed term against op 269 (the
//   img_id-gated decoded twin: identical figures here where the
//   unfailed record stands at natural dims; separated jointly by
//   the op 240 twin here at the nat-zero stamps, where op 269 still
//   weighs the failed record's decoded bytes under op 240/op 245
//   while op 245 holds at 244), weigh the unfailed
//   img_id+decoded records at decoded dims (op 273 — the
//   decoded-gated twin: the same stamps weigh 160 there while
//   weighing 160 here on the adopted record; separated jointly by
//   the op 240 twin here at the nat-zero stamps, where op 273 still
//   weighs the failed record's decoded bytes full while op 245
//   partitions only at 244 with op 240 at 0), and weigh the FAILED
//   records with an img_id at natural dims (op 240 — the complement
//   itself: this sum resolves op 278 + op 240 against op 245 on
//   EVERY stamp EXCEPT the nat-zero stamps, pinned 160+0==160 with
//   the adopted record, 160+84==244 with one record failed at nat
//   5x5 dec 3x7 img 9, 160+0==160 at img_id 0 — the partition HOLDS
//   there, NO denial: the img_id-0 failed record weighing 0 decoded
//   bytes under op 245 too falls both sums alike (its 24 decoded
//   bytes weigh under op 236/op 250 while standing 0 here) — beside
//   op 274 + op 242 == 800 == op 244 and op 275 + op 228 == 800 ==
//   op 230 partitioning at their parents at the same stamps —
//   160+0 != 244 at nat_w 0 and nat_h 0 (the nat-zero charge falls
//   on BOTH twins alike but NOT on the parent: op 240 falls to 0
//   while op 245 HOLDS at 244 — the partition DENIED at the
//   nat-zero stamps, the denial pinned: the nat-zero failed record
//   weighs its 84 decoded bytes under op 245 alone while falling
//   BOTH twins alike (its 84 decoded bytes weigh under op 239/op
//   248, NO nat term there, while standing 0 in both twins here) —
//   unlike batch154 op 276, where the nat-zero stamps fell both
//   sums alike and the partition held) — 160+0==160 at dec_w 0 and
//   dec_h 0 (the dec-zero charge is a zero term on ALL THREE alike,
//   NO dec-dynamic terms — beside op 276 + op 229 == 160 == op 231
//   partitioning at 160, the failed record still charging its
//   natural bytes under op 242/op 244 there) — 0+160==160 with idx 0
//   restamped failed (idx 0 failed at natural dims weighs under
//   op 240/op 245, idx 1 behind dec_h 0 charging a zero term in all
//   three — beside op 274 + op 242 == 0+900==900 == op 244), and
//   0+48==48 in chrome), and weigh the with-img_id records at
//   decoded dims (op 245 — the parent: the adopted idx 0 weighs the
//   same 160 here at once — pinned overlap; the img_id-0 and
//   dec-zero failed records weigh a zero term under op 245 too, so
//   the partition holds there; the nat-zero failed record still
//   weighs its 84 decoded bytes under op 245 alone — the partition
//   denied) yet never how many DECODED bytes stand UNFAILED WITH an
//   img_id AT NATURAL DIMS, because op 240 weighs the failed
//   complement, op 245 asks for no failed word, op 266 asks for no
//   identity term, op 269 asks for no natural-dims term, op 273
//   asks for no natural-dims term, and op 274 charges natural dims
//   instead of decoded dims.
//   The figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 278 -> the UNFAILED image IMG_ID+NATURAL-gated
//                         DECODED bytes of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND img_id != 0
//                         AND nat_w != 0 AND nat_h != 0 — NO
//                         decoded-dims term — the decoded-charge
//                         twin of batch152 op 274 (unfailed
//                         img_id+natural natural bytes) on the
//                         same gate, exactly as
//                         `failed_id_natural_decoded_image_bytes`
//                         op 240 weighs decoded bytes on the failed
//                         img_id+natural gate and this sum twins
//                         op 240 on the failed word — the twenty-third
//                         complement read in the family, arriving
//                         as the decoded-charge twin of batch 152's
//                         natural-gated twin)
//   Numeric op 278 is the next free slot after numeric op 277
//   (unfailed img_id+both-dims count, batch 155); numeric
//   ops 0-277 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 278 sums unfailed records with an img_id at natural
//   dims at decoded dims exactly as the failed word op 117, the
//   img_id word op 112 and the nat/dec dims words ops 113/114/115/116
//   report per record; values probe-verified, probe-batch156.c/.log
//   op 240/op 245 pins): a fresh record at img_id 0 weighs zero
//   here while op 266 weighs it at once (the img_id separation
//   pinned below), a failed record falls here while op 245 still
//   weighs it (the complement separation pinned below), and an
//   adopted not-failed record at natural dims weighs here at once
//   (pinned overlap with op 245's first 160).
//   Decoded-dims terms here: NO decoded-dims term — an unfailed
//   record at dec_w 0 charges a zero term here while its natural
//   bytes still weigh under op 274 (the dec separation, pinned
//   below), and at nat_w 0 falls here while still weighing under
//   op 269 (the nat separation, pinned below).
//   Lifecycle (probe-verified, probe-batch156 — same stamps as
//   probe-batch155, partition op 278 + op 240 vs op 245 with the
//   nat-zero DENIAL and img_id-0/dec-zero holding):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 278 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp
//   moves it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one
//   unadopted record), then requires, from EITHER selection:
//   - fresh-load pin: op 278 answers 0/0; op 19 fuses cores as
//     pinned (page 1381, chrome 1283, fused 2664/1283) [titles
//     page-unfailedidnatdecb / chrome-unfailedidnatdecb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 278 page 160 at once, op 240 pinned 0, op 245
//     pinned 160 (partition 160+0==160), op 259/260/261/270/271
//     pinned 1/1/1/1/1 (twin overlap), op 266 pinned 160
//     (natural-gated decoded-charge twin - value-identical here),
//     op 274 pinned 800 (natural-charge twin), op 275/276
//     pinned 800/160 (both-dims charge twins), op 277 pinned 1
//     (both-dims count twin);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 278 page 160
//     still, op 240 pinned 84, op 245 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 278 160 still
//     (op240 0, op245 160 — the partition HOLDS at img_id 0:
//     op241 36 / op249 836 / op250 184 pinned apart);
//     nat-zero restamps move op 278 nothing (160 still in full —
//     BUT op 240/op 245 fall to 0/244 behind the nat term: the
//     partition DENIED at the nat-zero stamps, 160+0 != 244 —
//     the denial pinned); dec-zero restamps on the FAILED record
//     move op 278 nothing (160 still from idx 0 alone) while the
//     failed record charges a zero term in ALL THREE (op240 0,
//     op245 160 — partition 160+0==160, beside op 276 + op 229 ==
//     160 == op 231 where the failed record still charges its
//     natural bytes in full, NO dec term there on the charge —
//     the dec separation);
//   - idx 0 restamped failed -> op 278 page 0, op 240/245
//     pinned 160/160 (partition 0+160==160; idx 1 behind dec_h 0
//     charges a zero term in all three — beside op 274 + op 242 ==
//     0+900==900);
//   - chrome failed nat 4x4 dec 2x6 -> op 278 chrome 0,
//     op 240/245 chrome pinned 48/48;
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
# fix stale core comment numbers in fixture comment region
s = s.replace("page 1382, chrome 1284, fused 2666/1284", "page 1381, chrome 1283, fused 2664/1283")
# --- manual label patches (nat-zero/dec-zero/restamp/chrome legs; applied
# after generation, kept here so this generator remains reproducible) ---
s = s.replace("op 277 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load)",
              "op 277 answers 0/0 (fresh records stand at img_id 0 here - the img_id+both separation at load); op 278 answers 0/0 (fresh records stand at img_id 0 here - the img_id+natural separation at load)")
s = s.replace('"op 277 identical from chrome selection (fresh figures)"', '"op 278 identical from chrome selection (fresh figures)"')
s = s.replace('"op 277 identical from page selection (selection-independent)"', '"op 278 identical from page selection (selection-independent)"')
s = s.replace('"nonzero op 277 identical from chrome selection (far args ignored)"', '"nonzero op 278 identical from chrome selection (far args ignored)"')
s = s.replace('"pure reads: op 277/counts/bytes/out_buf unmoved (page selection)"', '"pure reads: op 278/counts/bytes/out_buf unmoved (page selection)"')
s = s.replace('"page reset: op 277 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)"',
              '"page reset: op 278 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)"')
s = s.replace('"page reload restamps its records (fresh records stand at zero dims: op 277 stays 0 while op 256 returns to 2 - the img_id+both separation); chrome pinned 0"',
              '"page reload restamps its records (fresh records stand at zero dims: op 278 stays 0 while op 256 returns to 2 - the img_id+natural separation); chrome pinned 0"')
s = s.replace('"op 277 with unknown doc_id answers 0"', '"op 278 with unknown doc_id answers 0"')
s = s.replace('"arg1/arg2/arg_bytes ignored for op 277: far-out-of-range args still answer standing figures"',
              '"arg1/arg2/arg_bytes ignored for op 278: far-out-of-range args still answer standing figures"')
pathlib.Path("judges/multidoc/unfailedidnatdecb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define278", s.count("#define DOC_IMAGE_UNFAILED_IDNATDEC_BYTES 278u"))
print("define277", s.count("#define DOC_IMAGE_UNFAILED_IDBOTH_CNT 277u"))
print("stale bothcntb judge name", s.count("unfailedidbothcntb_route"))
print("IDNATDEC PAGE==160", s.count("DOC_IMAGE_UNFAILED_IDNATDEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("PAGE_CORE", "1381ULL" in s, "CHROME_CORE", "1283ULL" in s)
for i, l in enumerate(s.splitlines(), 1):
    if "op 278 page" in l or "op 278 chrome" in l:
        print("CHECK278-PROTAG", i, l[:170])
