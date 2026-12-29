#!/usr/bin/env python3
"""Append op346 to core. Adds background_id_natural_image_bytes (bg+id
natural bytes, no dims term, no failed term) after background_id_image_count
in lifecycle.goose and the op==346 dispatch after op==345 in hokka.goose.
Natural-bytes twin of op345 on the charge; partitions op244's background
slice; inside op244/op289."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID-GATED NATURAL BYTES: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO failed
// term and NO nat/dec terms. The natural-bytes twin of
// `background_id_image_count` op 345 (batch 223, #206) on the
// charge, exactly as `id_natural_image_bytes` op 244 (batch
// 122) twins `id_image_count` op 243 (batch 121) on the
// charge and this sum twins op 244 on the owner term. This
// sum partitions op 244's background slice with its owned
// complement — pinned equality on every stamp (0 fresh, 0 at
// the owned adopted stamp, 0 with the owned record itself
// stamp-failed at img 9, 0 with the background record failed
// at img 0 — the img_id gate drops it here while op 289
// still weighs it at 36 — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it from the failed scan while op 325 weighs it at
// 36 — 0 with the background record adopted at img 0 — the
// img_id gate drops it here while op 289 still weighs it
// at 36 — 36==0+36 with the background record failed at
// img 77 — 0 at every bg zero-dims stamp — the bg stamps
// there all stand at img_id 0 — 0 at the owned zero-dims
// stamps — 0 with the second owned record stamp-failed at
// img 7 — 0 with that record re-stamped failed at img_id 0
// — 72==0+72 in chrome with the failed owned record beside
// the background record failed at img 5 — 72==72+0 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 289 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 289 holds at 36 — the img_id separation rides the
// background gate); the owner separation from op 244's
// with-img_id charge (an owned record adopted weighs there
// at 800 while this sum stands at 0 from the background
// records pinned beside it at the owned-adopted stamp —
// the owner word drops the owned record here); the failed
// separation (a background record restamped failed moves
// between the unfailed/failed background-id natural scans
// while this sum holds at 36 — pinned 36==36+0 at the
// adopted stamp and 36==0+36 at the failed stamp — the
// failed word drops nothing here); the dec separation from
// op 337 (a background record restamped img77 at any zero
// dec dim holds here at 36 while op 337 falls to 0 — the
// dec separation rides the gate, not the product); the nat
// separation from op 345's count (a background record
// restamped img77 at any zero nat dim charges 0 here while
// op 345 holds at 1 — the nat separation rides the product,
// not the gate); the owner separation from op 343's owned
// img_id-gated natural bytes (the pinned stamps weigh 900
// there while weighing 0 here); the owner separation from
// op 306's background both-gated count (a background record
// at img 0 counts there while this sum stands at 0); this
// sum sits inside op 244 (every weighed record carries an
// img_id — pinned 36<=936 at the bg-img77 stamps, 0<=900 at
// the bg-img0 stamps, 0<=0 fresh, 72<=136 in chrome) and
// inside op 289 (every weighed record is a background
// record — pinned 36<=36 at the bg-img77 stamps, 0<=36 at
// the bg-img0 stamps, 0<=0 fresh, 72<=72 in chrome).
fn background_id_natural_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 345 { return background_id_image_count(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Background-image IMG_ID-GATED NATURAL BYTES (batch 224,
    // #206): the per-document background adopted natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 346 charges
    // nat_w*nat_h*4 over records with `dom_dense ==
    // NONE_U32` AND `img_id != 0` — the CSS background-image
    // resources the host has adopted with an identity —
    // with NO failed term and NO nat/dec terms. The
    // natural-bytes twin of `background_id_image_count`
    // op 345 (batch 223, #206) on the charge, exactly as
    // `id_natural_image_bytes` op 244 (batch 122) twins
    // `id_image_count` op 243 (batch 121) on the charge and
    // this sum twins op 244 on the owner term. This sum
    // partitions op 244's background slice with its owned
    // complement on every stamp (pinned 0 fresh, 0 at the
    // owned adopted stamp, 0 with the owned record itself
    // stamp-failed at img 9, 0 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 289 still weighs it at 36 — 36==36+0 with
    // the background record adopted not-failed at img 77 —
    // the failed word drops it from the failed scan while
    // op 325 weighs it at 36 — 0 with the background record
    // adopted at img 0 — the img_id gate drops it here
    // while op 289 still weighs it at 36 — 36==0+36 with
    // the background record failed at img 77 — 0 at every
    // bg zero-dims stamp — the bg stamps there all stand
    // at img_id 0 — 0 at the owned zero-dims stamps — 0
    // with the second owned record stamp-failed at img 7 —
    // 0 with that record re-stamped failed at img_id 0 —
    // 72==0+72 in chrome with the failed owned record
    // beside the background record failed at img 5 —
    // 72==72+0 in chrome with the background record adopted
    // at img 5).
    // Until op 346 a host auditing background resources
    // could weigh the background records at both dims with
    // an identity (op 337 — the same dec-zero stamps hold
    // at 36 here while falling to 0 there), count the
    // background records with an identity (op 345 — the
    // same nat-zero stamps count 1 there while charging 0
    // here), weigh every record with an identity (op 244 —
    // the same owned-adopted stamps weigh 800 there while
    // weighing 0 here), weigh the background records with
    // no identity split (op 289 — the same bg-img0 stamps
    // weigh 36 there while weighing 0 here), weigh the
    // owned records with an identity (op 343 — the same
    // owned stamps weigh 900 there while weighing 0 here),
    // and read one record's raw `img_id`/`dom_dense` words
    // (ops 112/118 — the per-record parents) yet never how
    // many natural bytes the adopted background records
    // stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 346 charges the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch224-natural.py): a fresh
    // background record charges 0 here (page 0 / chrome 0
    // at load, behind img_id 0), an owned record never
    // charges here (the owner gate — pinned at the owned
    // stamps below), a background record at img_id 0 never
    // charges here (the img_id gate — pinned at the
    // img_id-0 stamps below), and a background record
    // charges here its nat_w*nat_h*4 only while its img_id
    // stands, whatever its dec dims, failed or not (a
    // nat-zero stamp charges a zero term here).
    // Lifecycle (probe-verified via probe-batch211): a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 346 in the stamped document only when
    // the restamped record stands background and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records
    // in that document.
    // Ops 0-345 keep exact semantics (op 345 keeps its
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 346 { return background_id_natural_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 224 done")
