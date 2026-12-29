#!/usr/bin/env python3
"""Append op340 to core. Transposes op339 blocks (owned_id_both_image_count):
lifecycle fn after owned_id_both_image_count, hokka dispatch after
`if op == 339`. Charge nat_w*nat_h*4; partition 328/334; inside 310.
NO failed term."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID+BOTH-GATED NATURAL BYTES (RGBA8 per
// natural pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — AND whose natural AND decoded dims are
// ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report) —
// each charging nat_w*nat_h*4, with NO failed term. The
// natural-bytes twin of `owned_id_both_image_count` op 339
// (batch 217, #206) on the charge, exactly as
// `owned_both_natural_image_bytes` op 310 (batch 188) twins
// `owned_both_image_count` op 309 (batch 187) on the charge
// and this sum twins op 310 on the img_id term — the
// natural-bytes twin of op 339. This sum twins
// `unfailed_owned_id_both_natural_image_bytes` op 328
// (batch 206) on the failed gate and
// `failed_owned_id_both_natural_image_bytes` op 334
// (batch 212) on the failed gate. This sum and op 328/op
// 334 partition op 310's img_id slice — pinned equality of
// the partition on every stamp (0==0+0 fresh, 800==800+0 at
// the owned adopted stamp, 900==800+100 with the owned
// record itself stamp-failed at img 9, 900==800+100 with
// the background record failed at img 0 — the owner gate
// drops it here while op 330 still holds at 0 and op 313
// weighs it at 36 — 900==800+100 with the background record
// adopted not-failed at img 77 — the owner gate holds it
// out here while op 325 weighs it at 36 — 900==800+100 with
// the background record adopted not-failed at img 0 —
// 900==800+100 with the background record failed at img 77
// — 900==800+100 with the background record failed at
// img 0 again — 900==800+100 with the background record at
// dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 100==0+100 at the
// owned zero-dims stamps beside the surviving failed owned
// record — 900==800+100 at the owned restored stamps —
// 900==0+900 with the second owned record stamp-failed at
// img 7 — 100==0+100 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 310
// still weighs 900 — 64==0+64 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 64==0+64 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 310 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 310 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 337's plain
// background img_id+both natural bytes (a background
// adopted record weighs there at 36 while this sum stands
// at 900 from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 328/op 334
// (an owned record restamped failed moves between op 328
// and op 334 while this sum holds at 900 — pinned
// 800==800+0 at the adopted stamp and 900==800+100 at the
// failed stamp — the failed word drops nothing here); the
// dec terms separate it from op 304's owned natural-gated
// natural bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 100 while op 304 holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 311's owned decoded-gated natural bytes (an
// owned record restamped at nat_w 0 or nat_h 0 drops here
// to 100 while op 311 holds — the nat separation); the
// charge separation from op 339's count on the same gate
// (the pinned stamps weigh 900 here while counting 2
// there — the count/charge separation); this sum sits
// inside op 310 (every weighed record is an owned
// both-gated record — pinned 800<=800 at the
// owned-adopted stamp, 900<=900 at the owned-failed
// stamps, 100<=900 at the owned img_id-0 stamp, 0<=0
// fresh, 64<=64 in chrome).
fn owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
lp.write_text(s.replace(anchor, new_fn))

hp = ROOT / "core/hokka.goose"
h = hp.read_text()
old_ledger = """    // Ops 0-338 keep exact semantics (op 338 keeps its decoded
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 339 { return owned_id_both_image_count(eng); }
"""
assert h.count(old_ledger) == 1, h.count(old_ledger)
new_block = """    // Ops 0-339 keep exact semantics (op 339 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 339 { return owned_id_both_image_count(eng); }
// Owned-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 218, #206):
    // the per-document owned adopted both-gated natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 340 sums
    // nat_w*nat_h*4 over records with `dom_dense !=
    // NONE_U32` AND `img_id != 0` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned resources behind the both gate that the
    // host has adopted with an identity — with NO failed
    // term. The natural-bytes twin of
    // `owned_id_both_image_count` op 339 (batch 217, #206)
    // on the charge, exactly as
    // `owned_both_natural_image_bytes` op 310 (batch 188)
    // twins `owned_both_image_count` op 309 (batch 187) on
    // the charge and this sum twins op 310 on the img_id
    // term — the natural-bytes twin of op 339. This sum
    // twins op 328 and op 334 on the failed gate. This sum
    // partitions op 310's img_id slice with op 328 and op
    // 334 on every stamp (pinned 0==0+0 fresh, 800==800+0
    // at the owned adopted stamp, 900==800+100 with the
    // owned record itself stamp-failed at img 9,
    // 900==800+100 with the background record failed at
    // img 0 — the owner gate drops it here while op 330
    // still holds at 0 and op 313 weighs it at 36 —
    // 900==800+100 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 325 weighs it at 36 — 900==800+100 with
    // the background record adopted not-failed at img 0 —
    // 900==800+100 with the background record failed at
    // img 77 — 900==800+100 with the background record
    // failed at img 0 again — 900==800+100 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 100==0+100 at the owned zero-dims stamps
    // beside the surviving failed owned record —
    // 900==800+100 at the owned restored stamps —
    // 900==0+900 with the second owned record stamp-failed
    // at img 7 — 100==0+100 with that record re-stamped
    // failed at img_id 0 — the img_id gate drops it here
    // while op 310 still weighs 900 — 64==0+64 in chrome
    // with the failed owned record beside the background
    // record failed at img 5 — 64==0+64 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 340 a host auditing owned resources could
    // weigh the unfailed owned records at both dims by
    // natural bytes with an identity (op 328 — the same
    // stamps weigh 800 there while weighing 800 here at the
    // adopted stamps), weigh the failed owned records at
    // both dims by natural bytes with an identity (op 334 —
    // the same stamps weigh 100 there while the plain sum
    // holds at 900 at the failed-owned stamps), weigh the
    // owned records at both dims by natural bytes without
    // the img_id split (op 310 — the same stamp weighs 900
    // there while weighing 100 here at the img_id-0 stamp),
    // weigh the background records at both dims by natural
    // bytes with an identity (op 337 — the same stamps
    // weigh 0 here), count the owned records at both dims
    // with an identity (op 339 — the same stamps count 2
    // here while weighing 900), and read one record's raw
    // `nat_w`/`nat_h`/`img_id`/`dom_dense` words (ops
    // 113/114/112/118 — the per-record parents) yet never
    // how many NATURAL BYTES the OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/113/114/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 340 sums nat_w*nat_h*4 over the
    // records whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch218-natural.py): a fresh owned record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), a background record never weighs here (the
    // owner gate — pinned at the background stamps below),
    // an owned record at img_id 0 never weighs here (the
    // img_id gate — pinned at the img_id-0 stamp below), and
    // an owned record weighs here only while its img_id AND
    // both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 340 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-339 keep exact semantics (op 339 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 340 { return owned_id_both_natural_image_bytes(eng); }
"""
h = h.replace(old_ledger, new_block)
hp.write_text(h)
print("op340 appended; lifecycle fn:", "fn owned_id_both_natural_image_bytes" in lp.read_text(),
      "; dispatch:", "if op == 340" in hp.read_text())
