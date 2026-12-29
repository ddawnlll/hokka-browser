#!/usr/bin/env python3
"""Append op344 to core. Adds owned_id_decoded_image_bytes (own+id decoded
charge, no dims, no failed term) after owned_id_natural_image_bytes in
lifecycle.goose and the op==344 dispatch after op==343 in hokka.goose.
Decoded twin of op343 on the charge; partitions op245's owned slice;
inside op245/op293."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID-GATED DECODED BYTES: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each charging dec_w*dec_h*4 (RGBA8 per
// decoded pixel), with NO failed term and NO nat/dec terms.
// The decoded-bytes twin of `owned_id_natural_image_bytes`
// op 343 (batch 221, #206) on the charge, exactly as
// `id_decoded_image_bytes` op 245 (batch 123) twins
// `id_natural_image_bytes` op 244 (batch 122) on the charge
// and this sum twins op 245 on the owner term. This sum
// partitions op 245's owned slice with its background
// complement — pinned equality on every stamp (0 fresh,
// 160 at the owned adopted stamp, 244==160+84 with the owned
// record itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate drops
// it here while op 314 still weighs it at 24 — 244+24==268
// with the background record adopted not-failed at img 77 —
// the owner gate holds it out here while op 326 weighs it
// at 24 — 244==160+84 with the background record adopted at
// img 0 and failed at img 77 — 84==0+84 at every owned
// dec-zero stamp — the dec charge rides the product —
// 244==160+84 at every owned nat-zero stamp — no nat dims
// term here while op 343 falls to 100 — 244==0+244 with the
// second owned record stamp-failed at img 7 — 84==0+84 with
// that record re-stamped failed at img_id 0 — the img_id
// gate drops it here while op 293 still weighs 244 —
// 48==0+48 in chrome with the failed owned record beside
// the background record failed at img 5 — 48==0+48 in
// chrome with the background record adopted not-failed at
// img 5).
// The img_id separation from op 293 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 293 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 245's
// with-img_id charge (a background adopted record weighs
// there at 268 while this sum stands at 244 from the owned
// records pinned beside it at the background-adopted stamp
// — the owner word drops the background record here); the
// failed separation (an owned record restamped failed
// moves between the unfailed/failed owned-id decoded scans
// while this sum holds at 244 — pinned 160==160+0 at the
// adopted stamp and 244==160+84 at the failed stamp — the
// failed word drops nothing here); the nat separation from
// op 343 (an owned record restamped at any zero nat dim
// holds here at 244 while op 343 falls to 100 — the nat
// separation); the dec separation from op 344's own product
// (an owned record restamped at nat_w 0 still weighs 244
// here beside op 343's 100 — the dec separation rides the
// product, not the gate); the owner separation from op
// 290's background decoded charge (a background record at
// img77 weighs 24 there while this sum holds at 244); the
// charge separation from op 343's natural bytes on the
// nogate gate (the pinned stamps weigh 900 there while
// weighing 244 here); this sum sits inside op 245 (every
// weighed record carries an img_id — pinned 160<=160 at
// the owned adopted stamp, 244<=268 at the bg-img77 stamps,
// 84<=84 at the img_id-0 stamp, 0<=0 fresh, 48<=56 in
// chrome) and inside op 293 (every weighed record is an
// owned record — pinned 160<=160, 244<=244, 84<=244 at the
// img_id-0 stamp, 0<=0 fresh, 48<=48 in chrome).
fn owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 343 { return owned_id_natural_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Owned-image IMG_ID-GATED DECODED BYTES (batch 222, #206):
    // the per-document owned adopted decoded charge, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 344 charges dec_w*dec_h*4
    // over records with `dom_dense != NONE_U32` AND
    // `img_id != 0` — the `<img>`-owned resources the host
    // has adopted with an identity — with NO failed term
    // and NO nat/dec terms. The decoded-bytes twin of
    // `owned_id_natural_image_bytes` op 343 (batch 221,
    // #206) on the charge, exactly as
    // `id_decoded_image_bytes` op 245 (batch 123) twins
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // charge and this sum twins op 245 on the owner term.
    // This sum partitions op 245's owned slice with its
    // background complement on every stamp (pinned 0 fresh,
    // 160 at the owned adopted stamp, 244 with the owned
    // record itself stamp-failed at img 9, 244 with the
    // background record failed at img 0 — the owner gate
    // drops it here while op 314 still weighs it at 24 —
    // 244+24==268 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 326 weighs it at 24 — 244 with the
    // background record adopted at img 0 and failed at
    // img 77 — 84 at every owned dec-zero stamp — the dec
    // charge rides the product — 244 at every owned nat-zero
    // stamp — no nat dims term here while op 343 falls to
    // 100 — 244 with the second owned record stamp-failed
    // at img 7 — 84 with that record re-stamped failed at
    // img_id 0 — the img_id gate drops it here while op 293
    // still weighs 244 — 48 in chrome with the failed owned
    // record beside the background record failed at img 5 —
    // 48 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 344 a host auditing owned resources could
    // weigh the owned records by natural bytes with an
    // identity (op 343 — the same nat-zero stamps weigh 100
    // there while weighing 244 here), weigh the owned
    // records at both dims with an identity (op 341 — the
    // same dec-zero stamps weigh 84 there by the gate while
    // weighing 84 here by the product), weigh every record
    // with an identity (op 245 — the same
    // background-adopted stamps weigh 268 there while
    // weighing 244 here), weigh the owned records with no
    // identity split (op 293 — the same img_id-0 stamp
    // weighs 244 there while weighing 84 here), weigh the
    // background records (op 290 — the same bg stamps weigh
    // 24 there while weighing 244 here), and read one
    // record's raw `img_id`/`dec_w`/`dec_h`/`dom_dense`
    // words (ops 112/115/116/118 — the per-record parents)
    // yet never how many decoded bytes the OWNED adopted
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 344 charges the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch222-decoded.py): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never weighs
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // weighs here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record weighs here only
    // while its img_id stands, whatever its nat dims,
    // failed or not (a zero decoded dim charges a zero
    // term — the product rides the charge, not the gate).
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 344 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-343 keep exact semantics (op 343 keeps its
    // natural bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 344 { return owned_id_decoded_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 222 done")
