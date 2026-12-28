#!/usr/bin/env python3
"""Batch162 implementation: lifecycle fn + hokka dispatch op284.
Placement: lifecycle fn after total_natural_decoded_image_bytes;
dispatch after op283, before fallthrough 0."""
import pathlib

life = pathlib.Path("core/lifecycle.goose")
s = life.read_text()
anchor = """fn total_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1
new_fn = anchor + """// TOTAL image RECORD count: every record in `images` (`eng.images.len`
// itself — NO failed term, NO img_id term, NO nat terms, NO dec
// terms) — the ungated twin of `unfailed_image_count` op 256
// and `failed_image_count` op 211, exactly as
// `total_natural_image_bytes` op 249 stands as the ungated
// parent inside the ungated family; this count is the ungated
// parent of ops 211/243/256 and the count twin of
// `total_natural_image_bytes` op 249 on the charge inside the
// ungated family (batch 162, #206).
// The rw partition equality with op 5 (this count resolves
// op 256 + op 211 == op 284 == op 5 on EVERY stamp — pinned
// 2+0==2 on a fresh load, 2+0==2 with the adopted record,
// 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
// 1+1==2 at img_id 0 — the partition HOLDS at the img_id-0
// stamp against op 243 at 1, the pinned img_id separation
// arriving from the ungated side: the img_id-0 failed record
// counts here and under op 211 alone while standing 0 under
// the img_id-gated parent op 243, beside
// op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 1+1==2 at nat_w 0 and
// nat_h 0 (NO nat term gates this count: the nat-zero failed
// record still counts here beside op 252 falling to 1 on its
// nat gate — the nat separation, inverse of batch161) —
// 1+1==2 at dec_w 0 and dec_h 0 (NO dec term gates this
// count: the dec-zero failed record still counts here beside
// op 251 falling to 1 on its dec gate — the dec separation,
// inverse of batch161) — 0+2==2 with idx 0 restamped failed
// (idx 0 failed still counts here in full beside idx 1 behind
// dec_h 0 still counted here) — and 0+1==1 in chrome); the
// failed-word separation from op 256 (once any record stands
// failed, op 256 falls to 1 total while this count stands at
// 2; with the adopted record restamped failed op 256 stands
// at 0 while this count stands at 2 — the failed toggle moves
// op 256 and leaves this count untouched); the img_id
// separation from op 243 (identical figures on every stamp
// where every record carries an img_id — separated
// structurally by the img_id term there against the ungated
// gate here, and pinned apart at the img_id-0 stamp: op 243
// falls to 1 while this count holds at 2); the dims-gate
// separations from ops 251/252/253 (a fresh record at zero
// dims counts here at once while ops 251/252/253 stand at 0 —
// pinned at load 2/1 here against 0/0 there; a record behind
// nat_w 0 still counts here while op 252 falls to 1; a record
// behind dec_w 0 still counts here while op 251 falls to 1);
// the count/charge separation from op 249 (the same stamps
// weigh 900 there while counting 2 here). This count and
// ops 256/211 partition the record total against the raw
// length op 5 itself — pinned equality of the partition on
// every stamp.
fn total_image_count(eng: Engine&) -> u64 {
    eng.images.len as u64
}
"""
s = s.replace(anchor, new_fn)
life.write_text(s)
print("lifecycle: total_image_count added")

hok = pathlib.Path("core/hokka.goose")
h = hok.read_text()
old_tail = """    if op == 283 { return total_natural_decoded_image_bytes(eng); }
    0
}
"""
assert h.count(old_tail) == 1
new_tail = """    if op == 283 { return total_natural_decoded_image_bytes(eng); }
    // Batch 162 (#206): the per-document TOTAL image RECORD
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 284 answers the count
    // of every record (NO failed term, NO img_id term, NO nat
    // terms, NO dec terms): the ungated twin of
    // `unfailed_image_count` op 256 and `failed_image_count`
    // op 211 — the ungated parent of ops 211/243/256, exactly
    // as `total_natural_image_bytes` op 249 stands as the
    // ungated parent inside the ungated family; this count is
    // the count twin of batch 158's `total_natural_image_bytes`
    // op 249 (charge twin).
    // Until op 284 a host auditing image adoption could count
    // the unfailed records (op 256 — the unfailed twin: the
    // same stamps count 1 there while counting 2 here once a
    // failed record stands), count the failed records
    // (op 211 — the failed twin: the same stamps count 1
    // there while counting 2 here), count every with-img_id
    // record (op 243 — the img_id-gated twin: the same stamps
    // count 1 there at the img_id-0 stamp while counting 2
    // here), count the records at decoded dims (op 251 — the
    // decoded-gated count twin: a record behind dec_w 0 falls
    // there while counting here), count the records at natural
    // dims (op 252 — the natural-gated count twin: a record
    // behind nat_w 0 falls there while counting here), count
    // the records at both dims (op 253 — additionally demanding
    // both dims: a record at either zero falls there while
    // counting here), weigh every record at natural dims with
    // no gate at all (op 249 — the ungated natural parent: the
    // same stamps weigh 900 there while counting 2 here), and
    // read the raw record length (op 5 — the pinned parent:
    // the same figures here on every stamp, separated
    // structurally by the aggregate-read gate here against
    // the raw len there) yet never how many RECORDS stand in
    // the document with no other term inside the gated family,
    // because op 256 drops the failed records, op 211 drops
    // the unfailed records, op 243 demands an img_id and
    // ops 251/252/253 demand dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 284 counts records exactly as the raw
    // length op 5 reports per document; values probe-verified,
    // probe-batch162.c/.log op 211/op 256 pins): a fresh
    // record at zero dims counts here at once while
    // op 249/op 250 weigh it at zero (the count/charge
    // separation pinned below), a failed record counts here
    // in full while op 256 drops it (the failed-word
    // separation pinned below), and an adopted not-failed
    // record counts here at once (pinned overlap with
    // op 5's first 2).
    // Lifecycle (probe-verified): a fresh load counts every
    // record (img_id/nat/dec all 0, failed 0 — page 2,
    // chrome 1, while op 249/op 250 weigh 0/0); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // nothing here in any document (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 2 still with
    // op 256 pinned 2, op 211 pinned 0 and op 5 pinned 2 —
    // the partition 2+0==2==op 5, op 249 pinned 800; idx 1
    // failed nat 5x5 dec 3x7 img 9: 2 still with op 256
    // pinned 1, op 211 pinned 1 and op 5 pinned 2 — the
    // partition 1+1==2==op 5, op 249 pinned 900; restamp
    // failed img 0 nat 9x1 dec 2x3: 2 still with op 211
    // pinned 1 and op 243 pinned 1 — the partition HOLDS at
    // img_id 0 against the img_id-gated parent, the pinned
    // img_id separation, op 249 pinned 836 there; restamps
    // at nat 0x5 / nat 5x0 on the failed record: 2 still each
    // (NO nat term gates this count: the nat-zero failed
    // record still counts here beside op 252 falling to 1 —
    // the nat separation, inverse of batch161); restamps at
    // dec 0x9 / dec 3x0 on the failed record: 2 still each
    // (NO dec term gates this count beside op 251 falling
    // to 1 — the dec separation, inverse of batch161); idx 0
    // restamp failed: 2 still (the failed toggle moves
    // nothing here: idx 0 failed still counts here beside
    // idx 1 behind dec_h 0 still counted here) with op 256
    // pinned 0, op 211 pinned 2 and op 5 pinned 2 — the
    // partition 0+2==2==op 5, op 283 pinned 160; chrome
    // failed nat 4x4 dec 2x6: 1 with op 211 pinned 1, op 5
    // pinned 1 and op 256 pinned 0 (partition 0+1==1),
    // op 249 pinned 64, op 253 pinned 1; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the count 2 while op 256 returns
    // to 2 and chrome still counting its failed record's 1
    // here — NO failed term, op 5 pinned 1 there).
    // Ops 0-283 keep exact semantics (ops
    // 211/243/249/251/252/253/256/280/281/282/283
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 284 { return total_image_count(eng); }
    0
}
"""
h = h.replace(old_tail, new_tail)
hok.write_text(h)
print("hokka: op284 dispatch added")
