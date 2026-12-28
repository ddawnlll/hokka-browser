#!/usr/bin/env python3
"""Batch155 core fix: add unfailed_id_nat_dec_image_count (op 277).

Inserts the count function after unfailed_id_nat_dec_decoded_image_bytes
in core/lifecycle.goose and the op-277 dispatch + comment after the
op-276 dispatch in core/hokka.goose. All anchors asserted exactly once.
"""
import pathlib

# --- lifecycle.goose: insert count fn before tab_gpu_bytes_total ---
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
anchor = """// Tab GPU-byte TOTAL of one engine: the sum of `gpu_bytes` over"""
assert s.count(anchor) == 1, s.count(anchor)
count_fn = """// UNFAILED img_id+both-dims-gated image COUNT: the count of every
// record whose host decode stamp did not fail (`failed == 0`, the
// word the per-record read reports) AND which carries a nonzero
// `img_id` (the identity word the per-record read reports op 112)
// AND whose natural dims are BOTH nonzero AND whose decoded dims
// are BOTH nonzero (the words the per-record reads report ops
// 113/114/115/116) — the count twin of
// `unfailed_id_nat_dec_natural_image_bytes` op 275 and
// `unfailed_id_nat_dec_decoded_image_bytes` op 276 on the same gate
// (batch 155, #206), exactly as `failed_id_nat_dec_image_count`
// op 227 counts on the failed img_id+both-dims gate and this count
// twins op 227 on the failed word — the twenty-second complement
// read in the family, arriving as the count twin of batch 154's
// decoded-bytes twin; the gate trio op275/op276/op277 is now
// complete. The complement separation from op 253 (once any record
// stands failed at both dims, op 253 still counts it at 2 total
// while this count stands at 1; with the adopted record restamped
// failed op 227/op 253 stand at 1/1 — idx 0 failed at both dims
// counting there, idx 1 behind dec_h 0 falling out of all three —
// while this count stands at 0); the partition separation from
// op 227 (this count resolves op 277 + op 227 == op 253 on EVERY
// stamp EXCEPT the img_id-0 stamp — pinned 1+0==1 with the adopted
// record, 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
// 1+0 != 2 at img_id 0 — the partition DENIED at the img_id-0 stamp,
// the denial pinned: the img_id-0 failed record counts under op 253
// alone while falling BOTH twins alike (its 24 decoded bytes weigh
// under op 236/op 250 while standing 0 in both twins here) — unlike
// batch154 op 276, where the same record weighed 0 decoded bytes
// under op 231 too and the partition held — beside op 275 + op 228
// == 800 == op 230 and op 276 + op 229 == 160 == op 231 partitioning
// at their parents at the same stamps; 1+0==1 at nat_w 0 and nat_h 0
// (the nat-zero charge falls on ALL THREE alike: op 227 falls to 0
// and op 253 falls to 1 — beside op 273 + op 239 == 244 == op 248 at
// 244, the failed record's decoded bytes still charging there, NO
// nat term); 1+0==1 at dec_w 0 and dec_h 0 (the dec-zero charge
// falls on ALL THREE alike: op 227 falls to 0 and op 253 falls to 1
// — beside op 276 + op 229 == 160 == op 231 partitioning at 160, the
// dec-gated twin standing there with op 239 at 0; the failed record
// still charges its natural bytes under op 242/op 244 there);
// 0+1==1 with idx 0 restamped failed — idx 0 failed at both dims
// counts under op 227/op 253, idx 1 behind dec_h 0 falling out of
// all three, beside op 275 + op 228 == 0+800==800 == op 230 and
// op 276 + op 229 == 0+160==160 == op 231 — and 0+1==1 in chrome);
// the adopted separation from op 253 (the adopted idx 0 counts the
// same 1 here at once — pinned overlap); the img_id separation from
// op 261 (identical figures on every stamp where the unfailed
// record carries an img_id at both dims — separated structurally
// by the img_id term here against the both-dims count there, and
// pinned apart jointly, never by a figure alone here, by the
// img_id+both-dims-gated op 227 twin here against the both-dims
// count op 253 beside it at the img_id-0 stamp, where op 261 still
// counts the img_id-0 failed record at 1 while op 253 stands at 2
// and both twins stand at 0/1); the gate twin overlap with op 275
// and op 276 (identical gate, count charge here — the same stamps
// weigh 800/160 there while counting 1 here); the decoded-gated
// separation from op 271 (identical figures on every stamp in this
// judge where the unfailed record stands at both dims — separated
// jointly, never by a figure alone here, by the
// img_id+both-dims-gated op 227 twin here against the
// img_id+decoded-gated count op 271 beside it at the nat-zero
// stamps: op 271 stands at 1 while op 253 falls to 1 with op 227
// at 0); the charge separation from op 275/op 276 (the same stamps
// weigh 800/160 there while counting 1 here).
// This count and op 227 partition the img_id+both-dims-gated
// record total against the ungated both-dims parent op 253 —
// pinned equality of the partition on every stamp except the
// img_id-0 stamp, where the img_id-0 record counts under op 253
// alone and the partition is DENIED (1+0 != 2).
fn unfailed_id_nat_dec_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
s = s.replace(anchor, count_fn + anchor, 1)
p.write_text(s)
print("lifecycle ok")

# --- hokka.goose: insert op-277 comment + dispatch after op-276 dispatch ---
p = pathlib.Path("core/hokka.goose")
s = p.read_text()
anchor = "    if op == 276 { return unfailed_id_nat_dec_decoded_image_bytes(eng); }\n    0\n}"
assert s.count(anchor) == 1, s.count(anchor)
dispatch = """    if op == 276 { return unfailed_id_nat_dec_decoded_image_bytes(eng); }
    // Batch 155 (#206): the per-document UNFAILED img_id+both-dims
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 277 answers the count of records
    // with `failed == 0` AND `img_id != 0` AND natural dims both
    // nonzero AND decoded dims both nonzero: the count twin of
    // `unfailed_id_nat_dec_natural_image_bytes` op 275 and
    // `unfailed_id_nat_dec_decoded_image_bytes` op 276 on the same
    // gate — the gate trio op275/op276/op277 now complete — exactly
    // as `failed_id_nat_dec_image_count` op 227 counts on the failed
    // img_id+both-dims gate and this count twins op 227 on the
    // failed word — the twenty-second complement read in the family,
    // arriving as the count twin of batch 154's decoded-bytes twin.
    // Until op 277 a host auditing image adoption could count the
    // unfailed records at both dims without an identity term
    // (op 261 — the ungated twin: the same stamps count 1 there
    // while counting 1 here on the adopted record; separated
    // structurally by the img_id term here against the ungated
    // count there, and pinned apart jointly by the op 227 twin here
    // at the img_id-0 stamp, where op 261 still counts the img_id-0
    // failed record at 1 while op 253 stands at 2 and both twins
    // stand at 0/1 — the img_id denial), weigh the unfailed records
    // with an img_id at both dims at natural dims (op 275 — the
    // natural-charge twin: the same stamps weigh 800 there while
    // counting 1 here), weigh the unfailed records with an img_id
    // at both dims at decoded dims (op 276 — the decoded-charge
    // twin: the same stamps weigh 160 there while counting 1 here),
    // count the unfailed img_id+decoded records (op 271 — the
    // decoded-gated count twin: identical figures here where the
    // unfailed record stands at both dims; separated jointly by
    // the op 227 twin here at the nat-zero stamps, where op 271
    // stands at 1 while op 253 falls to 1 with op 227 at 0), and
    // count the FAILED records with an img_id at both dims
    // (op 227 — the complement itself: this count resolves
    // op 277 + op 227 against op 253 on EVERY stamp EXCEPT the
    // img_id-0 stamp, pinned 1+0==1 with the adopted record,
    // 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
    // 1+0 != 2 at img_id 0 — the partition DENIED at the img_id-0
    // stamp, the denial pinned: the img_id-0 failed record counts
    // under op 253 alone while falling BOTH twins alike (its 24
    // decoded bytes weigh under op 236/op 250 while standing 0 in
    // both twins here) — unlike batch154 op 276, where the same
    // record weighed 0 decoded bytes under op 231 too and the
    // partition held — beside op 275 + op 228 == 800 == op 230 and
    // op 276 + op 229 == 160 == op 231 partitioning at their
    // parents at the same stamps — 1+0==1 at nat_w 0 and nat_h 0
    // (the nat-zero charge falls on ALL THREE alike: op 227 falls
    // to 0 and op 253 falls to 1 — beside op 273 + op 239 == 244 ==
    // op 248 at 244, the failed record's decoded bytes still
    // charging there, NO nat term) — 1+0==1 at dec_w 0 and dec_h 0
    // (the dec-zero charge falls on ALL THREE alike: op 227 falls
    // to 0 and op 253 falls to 1 — beside op 276 + op 229 == 160 ==
    // op 231 partitioning at 160, the failed record still charging
    // its natural bytes under op 242/op 244 there) — 0+1==1 with
    // idx 0 restamped failed (idx 0 failed at both dims counts
    // under op 227/op 253, idx 1 behind dec_h 0 falling out of all
    // three beside op 275 + op 228 == 0+800==800 == op 230 and
    // op 276 + op 229 == 0+160==160 == op 231), and 0+1==1 in
    // chrome), and count the adopted img_id+both-dims records
    // (op 253 — the parent: the adopted idx 0 counts the same 1
    // here at once — pinned overlap; the nat-zero/dec-zero failed
    // records fall out of op 253 too, so the partition holds
    // there; the img_id-0 failed record counts under op 253 alone
    // — the partition denied) yet never how many records stand
    // UNFAILED WITH an img_id AT BOTH DIMS, because op 227 counts
    // the failed complement, op 253 asks for no failed word,
    // op 261 asks for no identity term, op 270 asks for no
    // both-dims terms, op 271 asks for no natural-dims term, and
    // ops 275/276 charge bytes instead of counting records.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 277 counts unfailed records with an img_id at both
    // dims exactly as the failed word op 117, the img_id word
    // op 112 and the nat/dec dims words ops 113/114/115/116 report
    // per record; values probe-verified, probe-batch155.c/.log
    // op 227/op 253 pins): a fresh record at img_id 0 counts zero
    // here while op 261 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 253 still
    // counts it (the complement separation pinned below), and an
    // adopted not-failed record at both dims counts here at once
    // (pinned overlap with op 253's first 1).
    // Lifecycle (probe-verified): a fresh load counts zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 277 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 at once with op 253
    // pinned 1, op 227 pinned 0, op 261 pinned 1, op 275 pinned
    // 800 and op 276 pinned 160 — the partition, twin overlap and
    // gate separation; idx 1 failed nat 5x5 dec 3x7 img 9: 1
    // still with op 227 pinned 1 and op 253 pinned 2 — the
    // complement and partition separations (partition 1+1==2);
    // restamp failed img 0 nat 9x1 dec 2x3: 1 still with op 227
    // pinned 0, op 253 pinned 2, op 241 pinned 36 and op 250
    // pinned 184 — the partition DENIED at img_id 0 (1+0 != 2),
    // the denial pinned here, unlike batch154; restamps at
    // nat 0x5 / nat 5x0 on the failed record: 1 still each with
    // op 227 pinned 0 and op 253 pinned 1 (partition 1+0==1
    // restored — the nat charge falls on ALL THREE alike,
    // zero-count stamps, beside op 273 + op 239 == 244 == op 248
    // at 244, NO nat terms there — the nat separation); restamps
    // at dec 0x9 / dec 3x0 on the failed record: 1 still each
    // with op 227 pinned 0 and op 253 pinned 1 — the dec-zero
    // charge falls on ALL THREE alike, zero-count stamps, beside
    // op 276 + op 229 == 160 == op 231 standing at 160 (the failed
    // record still charges its natural bytes under op 242/op 244
    // there, op 275 at 800 — the dec separation); idx 0 restamp
    // failed: 0 (no record stands unfailed with an img_id at both
    // dims — idx 0 failed at both dims counts under op 227/op 253,
    // idx 1 behind dec_h 0 falling out of all three) with ops
    // 227/253 pinned 1/1 — the partition 0+1==1 beside op 275 +
    // op 228 == 0+800==800 == op 230 and op 276 + op 229 ==
    // 0+160==160 == op 231; chrome failed nat 4x4 dec 2x6: 0 with
    // ops 227/253 pinned 1/1; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document (back to the zero count while
    // op 256 returns to 2).
    // Ops 0-276 keep exact semantics (ops 227/228/229/230/231/236/239/241/242/244/248/249/250/253/254/256/257/260/261/262/263/268/269/270/271/272/273/274/275/276
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 277 { return unfailed_id_nat_dec_image_count(eng); }
    0
}"""
s = s.replace(anchor, dispatch, 1)
p.write_text(s)
print("hokka ok")
print("op277 dispatch:", s.count("if op == 277 { return unfailed_id_nat_dec_image_count(eng); }"))
