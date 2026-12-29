#!/usr/bin/env python3
"""Append op338 (background img_id+both-gated DECODED BYTES) to core.
Transposes op337 blocks: lifecycle fn after background_id_both_natural_image_bytes,
hokka dispatch after `if op == 337`. NO failed term, charge dec_w*dec_h*4."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4, with
// NO failed term. The decoded-bytes twin of
// `background_id_both_natural_image_bytes` op 337 (batch 215,
// #206) on the charge, exactly as
// `background_both_decoded_image_bytes` op 308 twins
// `background_both_natural_image_bytes` op 307 (batch 185) on
// the charge and this sum twins op 308 on the img_id term —
// the decoded-bytes twin of op 337. This sum twins
// `unfailed_background_id_both_decoded_image_bytes` op 326
// (batch 204) on the failed gate and
// `failed_background_id_both_decoded_image_bytes` op 332
// (batch 210) on the failed gate. This sum and op 326/op 332
// partition op 308's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 0==0+0 at the owned
// adopted stamp, 0==0+0 with the owned record itself
// stamp-failed at img 9, 0==0+0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 308 still weighs it at 24 and op 314 weighs it at 24 —
// 24==24+0 with the background record adopted not-failed at
// img 77 — 0==0+0 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 323 still weighs it at 24 — 24==0+24 with the background
// record failed at img 77 — 0==0+0 with the background record
// failed at img 0 again — 0==0+0 with the background record
// at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 0==0+0 at the
// owned zero-dims stamps — 0==0+0 with the second owned
// record stamp-failed at img 7 beside the surviving failed
// owned record — 8==0+8 in chrome with the background
// record failed at img 5 beside the failed owned record —
// 8==8+0 in chrome with the background record adopted
// not-failed at img 5).
// The img_id separation from op 308 (a background record
// restamped at img_id 0 drops here to 0 while op 308 holds
// at 24 — the img_id separation rides the background gate);
// the owner separation from op 329's unfailed owned
// img_id+both decoded bytes (an unfailed owned adopted
// record weighs there at 160 while this sum stands at 0 at
// the owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 326/op 332 (a background record
// restamped failed moves between op 326 and op 332 while
// this sum holds at 24 — pinned 24==24+0 at the adopted stamp
// and 24==0+24 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 301's
// background natural-gated decoded bytes (a background
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 301 holds — the dec separation rides the both
// gate); the nat terms separate it from op 296's background
// decoded-gated decoded bytes (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 296 holds — the nat separation); the charge separation
// from op 337's natural bytes on the same gate (the pinned
// stamps weigh 24 here while weighing 36 there — the
// count/charge separation); this sum sits inside op 308
// (every weighed record is a background both-gated record —
// pinned 24<=24 at the background-adopted stamps, 0<=24 at
// the background img_id-0 stamps, 8<=8 in chrome).
fn background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)
print("lifecycle.goose: op338 fn appended")

hp = ROOT / "core/hokka.goose"
t = hp.read_text()
old_tail = """    // Ops 0-336 keep exact semantics (op 336 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 337 { return background_id_both_natural_image_bytes(eng); }
    0
}
"""
assert t.count(old_tail) == 1, t.count(old_tail)
new_tail = """    // Ops 0-337 keep exact semantics (op 337 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 337 { return background_id_both_natural_image_bytes(eng); }
// Background-image IMG_ID+BOTH-GATED DECODED BYTES (batch 216, #206):
    // the per-document background adopted both-gated decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 338 sums dec_w*dec_h*4 over
    // records with `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The decoded-bytes twin of
    // `background_id_both_natural_image_bytes` op 337 (batch
    // 215, #206) on the charge, exactly as
    // `background_both_decoded_image_bytes` op 308 twins
    // `background_both_natural_image_bytes` op 307 (batch 185)
    // on the charge and this sum twins op 308 on the img_id
    // term — the decoded-bytes twin of op 337. This sum twins
    // op 326 and op 332 on the failed gate. This sum partitions
    // op 308's img_id slice with op 326 and op 332 on every
    // stamp (pinned 0==0+0 fresh, 0==0+0 at the owned adopted
    // stamp, 0==0+0 with the owned record itself stamp-failed
    // at img 9, 0==0+0 with the background record failed at
    // img 0 — the img_id gate drops it here while op 308 still
    // weighs it at 24 and op 314 weighs it at 24 — 24==24+0
    // with the background record adopted not-failed at img 77
    // — 0==0+0 with the background record adopted not-failed
    // at img 0 — the img_id gate drops it here while op 323
    // still weighs it at 24 — 24==0+24 with the background
    // record failed at img 77 — 0==0+0 with the background
    // record failed at img 0 again — 0==0+0 with the background
    // record at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 —
    // 0==0+0 at the owned zero-dims stamps — 0==0+0 with the
    // second owned record stamp-failed at img 7 beside the
    // surviving failed owned record — 8==0+8 in chrome with
    // the background record failed at img 5 beside the failed
    // owned record — 8==8+0 in chrome with the background
    // record adopted not-failed at img 5).
    // Until op 338 a host auditing background resources
    // could weigh the unfailed background records at both
    // dims with an identity (op 326 — the same stamp weighs
    // 24 there while weighing 24 here at the adopted stamps),
    // weigh the failed background records at both dims with
    // an identity (op 332 — the same stamp weighs 24 there
    // while weighing 24 here at the failed stamps), weigh
    // the background records at both dims without the
    // img_id split (op 308 — the same stamp weighs 24 there
    // while weighing 0 here at the img_id-0 stamps), weigh
    // the owned records at both dims with an identity (op
    // 329 — the same stamps weigh 0 here), weigh the natural
    // bytes at both dims with an identity (op 337 — the same
    // stamps weigh 36 there while weighing 24 here), and read
    // one record's raw
    // `dec_w`/`dec_h`/`img_id`/`dom_dense` words (ops
    // 115/116/112/118 — the per-record parents) yet never how
    // many DECODED BYTES the BACKGROUND records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/115/116/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 338 sums dec_w*dec_h*4 over the records
    // whose `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch216-decoded.py): a fresh background
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims), an owned record never weighs here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never weighs here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record weighs here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 338 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-337 keep exact semantics (op 337 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 338 { return background_id_both_decoded_image_bytes(eng); }
    0
}
"""
t = t.replace(old_tail, new_tail, 1)
hp.write_text(t)
print("hokka.goose: op338 dispatch appended")
print("done")
