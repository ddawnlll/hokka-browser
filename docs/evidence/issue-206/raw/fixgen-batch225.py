#!/usr/bin/env python3
"""Append op347 to core. Adds background_id_decoded_image_bytes (bg+id
decoded bytes, no dims term, no failed term) after background_id_natural_image_bytes
in lifecycle.goose and the op==347 dispatch after op==346 in hokka.goose.
Decoded-bytes twin of op346 on the charge; partitions op245's background
slice; inside op245/op290. Completes the plain background img_id-gated
family (345 count / 346 natural / 347 decoded)."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID-GATED DECODED BYTES: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO failed
// term and NO nat/dec terms. The decoded-bytes twin of
// `background_id_natural_image_bytes` op 346 (batch 224,
// #206) on the charge, exactly as `id_decoded_image_bytes`
// op 245 (batch 123) twins `id_natural_image_bytes` op 244
// (batch 122) on the charge and this sum twins op 245 on
// the owner term. This sum completes the plain background
// img_id-gated family (op 345 count / op 346 natural / op
// 347 decoded) and partitions op 245's background slice
// with its owned complement — pinned equality on every
// stamp (0 fresh, 0 at the owned adopted stamp, 0 with the
// owned record itself stamp-failed at img 9, 0 with the
// background record failed at img 0 — the img_id gate
// drops it here while op 290 still weighs it at 24 —
// 24==24+0 with the background record adopted not-failed
// at img 77 — the failed word drops it from the failed
// scan while op 326 weighs it at 24 — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 290 still weighs it at 24 —
// 24==0+24 with the background record failed at img 77 —
// 0 at every bg zero-dims stamp — the bg stamps there all
// stand at img_id 0 — 0 at the owned zero-dims stamps — 0
// with the second owned record stamp-failed at img 7 — 0
// with that record re-stamped failed at img_id 0 —
// 8==0+8 in chrome with the failed owned record beside
// the background record failed at img 5 — 8==8+0 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 290 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 290 holds at 24 — the img_id separation rides the
// background gate); the owner separation from op 245's
// with-img_id charge (an owned record adopted weighs
// there at 160 while this sum stands at 0 from the
// background records pinned beside it at the
// owned-adopted stamp — the owner word drops the owned
// record here); the failed separation (a background
// record restamped failed moves between the
// unfailed/failed background-id decoded scans while this
// sum holds at 24 — pinned 24==24+0 at the adopted stamp
// and 24==0+24 at the failed stamp — the failed word
// drops nothing here); the dec separation from op 346
// (a background record restamped img77 at any zero dec
// dim charges 0 here while op 346 holds at 36 — the dec
// separation rides the product, not the gate); the nat
// separation from op 346 (a background record restamped
// img77 at any zero nat dim holds here at 24 while
// op 346 falls to 0 — no nat term here); the dims
// separation from op 338 (a background record restamped
// img77 at any zero nat dim holds here at 24 while
// op 338 falls to 0 — the dims separation rides the
// gate there, not the product here); the owner
// separation from op 344's owned img_id-gated decoded
// bytes (the pinned stamps weigh 244 there while
// weighing 0 here); the owner separation from op 306's
// background both-gated count (a background record at
// img 0 counts there while this sum stands at 0); this
// sum sits inside op 245 (every weighed record carries
// an img_id — pinned 24<=268 at the bg-img77 stamps,
// 0<=244 at the bg-img0 stamps, 0<=0 fresh, 8<=56 in
// chrome) and inside op 290 (every weighed record is a
// background record — pinned 24<=24 at the bg-img77
// stamps, 0<=24 at the bg-img0 stamps, 0<=0 fresh, 8<=8
// in chrome).
fn background_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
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
anchor2 = """    if op == 346 { return background_id_natural_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Background-image IMG_ID-GATED DECODED BYTES (batch 225,
    // #206): the per-document background adopted decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 347 charges
    // dec_w*dec_h*4 over records with `dom_dense ==
    // NONE_U32` AND `img_id != 0` — the CSS background-image
    // resources the host has adopted with an identity —
    // with NO failed term and NO nat/dec terms. The
    // decoded-bytes twin of
    // `background_id_natural_image_bytes` op 346 (batch
    // 224, #206) on the charge, exactly as
    // `id_decoded_image_bytes` op 245 (batch 123) twins
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // charge and this sum twins op 245 on the owner term.
    // This sum completes the plain background img_id-gated
    // family (op 345 count / op 346 natural / op 347
    // decoded) and partitions op 245's background slice
    // with its owned complement on every stamp (pinned
    // 0 fresh, 0 at the owned adopted stamp, 0 with the
    // owned record itself stamp-failed at img 9, 0 with
    // the background record failed at img 0 — the img_id
    // gate drops it here while op 290 still weighs it at
    // 24 — 24==24+0 with the background record adopted
    // not-failed at img 77 — the failed word drops it
    // from the failed scan while op 326 weighs it at 24 —
    // 0 with the background record adopted at img 0 — the
    // img_id gate drops it here while op 290 still
    // weighs it at 24 — 24==0+24 with the background
    // record failed at img 77 — 0 at every bg zero-dims
    // stamp — the bg stamps there all stand at img_id 0 —
    // 0 at the owned zero-dims stamps — 0 with the second
    // owned record stamp-failed at img 7 — 0 with that
    // record re-stamped failed at img_id 0 — 8==0+8 in
    // chrome with the failed owned record beside the
    // background record failed at img 5 — 8==8+0 in
    // chrome with the background record adopted at img 5).
    // Until op 347 a host auditing background resources
    // could weigh the background records at both dims with
    // an identity (op 338 — the same nat-zero stamps hold
    // at 24 here while falling to 0 there), weigh the
    // background records natural bytes with an identity
    // (op 346 — the same dec-zero stamps hold at 36 there
    // while charging 0 here, and the same nat-zero stamps
    // fall to 0 there while holding 24 here), count the
    // background records with an identity (op 345 — the
    // same dec-zero stamps count 1 there while charging
    // 0 here), weigh every record with an identity
    // decoded (op 245 — the same owned-adopted stamps
    // weigh 160 there while weighing 0 here), weigh the
    // background records decoded with no identity split
    // (op 290 — the same bg-img0 stamps weigh 24 there
    // while weighing 0 here), weigh the owned records
    // with an identity decoded (op 344 — the same owned
    // stamps weigh 244 there while weighing 0 here), and
    // read one record's raw `img_id`/`dom_dense` words
    // (ops 112/118 — the per-record parents) yet never
    // how many decoded bytes the adopted background
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format,
    // or dirty stamp — op 347 charges the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch225-decoded.py): a fresh
    // background record charges 0 here (page 0 / chrome 0
    // at load, behind img_id 0), an owned record never
    // charges here (the owner gate — pinned at the owned
    // stamps below), a background record at img_id 0
    // never charges here (the img_id gate — pinned at the
    // img_id-0 stamps below), and a background record
    // charges here its dec_w*dec_h*4 only while its img_id
    // stands, whatever its nat dims, failed or not (a
    // dec-zero stamp charges a zero term here).
    // Lifecycle (probe-verified via probe-batch211): a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 347 in the stamped document only
    // when the restamped record stands background and
    // adopted; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the
    // background records in that document.
    // Ops 0-346 keep exact semantics (op 346 keeps its
    // natural bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 347 { return background_id_decoded_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 225 done")
