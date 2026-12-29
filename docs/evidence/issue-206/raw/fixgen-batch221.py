#!/usr/bin/env python3
"""Append op343 to core. Adds owned_id_natural_image_bytes (own+id natural
charge, no dims, no failed term) after owned_id_image_count in lifecycle.goose
and the op==343 dispatch after op==342 in hokka.goose. Natural twin of op342
on the charge; partitions op244's owned slice; inside op244/op292."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID-GATED NATURAL BYTES: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each charging nat_w*nat_h*4 (RGBA8 per
// natural pixel), with NO failed term and NO nat/dec terms.
// The natural-bytes twin of `owned_id_image_count` op 342
// (batch 220, #206) on the charge, exactly as
// `id_natural_image_bytes` op 244 (batch 122) twins
// `id_image_count` op 243 (batch 121) on the charge and this
// sum twins op 244 on the owner term. This sum partitions
// op 244's owned slice with its background complement —
// pinned equality on every stamp (0 fresh, 800 at the owned
// adopted stamp, 900==800+100 with the owned record itself
// stamp-failed at img 9, 900==800+100 with the background
// record failed at img 0 — the owner gate drops it here
// while op 307 still weighs it at 36 — 900+36==936 with the
// background record adopted not-failed at img 77 — the
// owner gate holds it out here while op 325 weighs it at 36
// — 900==800+100 with the background record adopted at
// img 0 and failed at img 77 — 900==800+100 at every
// dec-zero stamp — the dims gate drops nothing here while
// op 340 falls to 100 — 100==0+100 at the owned nat_w-0
// stamp — the nat charge rides the product — 800==800+0 at
// the owned nat_h-0 stamps of the failed record —
// 900==0+900 with the second owned record stamp-failed at
// img 7 — 100==0+100 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 292
// still weighs 900 — 64==0+64 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 64==0+64 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 292 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 292 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 244's
// with-img_id charge (a background adopted record weighs
// there at 936 while this sum stands at 900 from the owned
// records pinned beside it at the background-adopted stamp
// — the owner word drops the background record here); the
// failed separation (an owned record restamped failed
// moves between the unfailed/failed owned-id natural scans
// while this sum holds at 900 — pinned 800==800+0 at the
// adopted stamp and 900==800+100 at the failed stamp — the
// failed word drops nothing here); the dec separation from
// op 340 (an owned record restamped at any zero dec dim
// holds here at 900 while op 340 falls to 100 — the dec
// separation); the nat separation from op 342's count (an
// owned record restamped at nat_w 0 falls here to 100
// while op 342 holds at 2 — the nat separation rides the
// product, not the gate); the owner separation from op 289's
// background natural charge (a background record at img77
// weighs 36 there while this sum holds at 900); the charge
// separation from op 341's decoded bytes on the both gate
// (the pinned stamps weigh 244 there while weighing 900
// here); this sum sits inside op 244 (every weighed record
// carries an img_id — pinned 800<=800 at the owned adopted
// stamp, 900<=936 at the bg-img77 stamps, 100<=100 at the
// img_id-0 stamp, 0<=0 fresh, 64<=136 in chrome) and inside
// op 292 (every weighed record is an owned record — pinned
// 800<=800, 900<=900, 100<=900 at the img_id-0 stamp,
// 0<=0 fresh, 64<=64 in chrome).
fn owned_id_natural_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 342 { return owned_id_image_count(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Owned-image IMG_ID-GATED NATURAL BYTES (batch 221, #206):
    // the per-document owned adopted natural charge, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 343 charges nat_w*nat_h*4
    // over records with `dom_dense != NONE_U32` AND
    // `img_id != 0` — the `<img>`-owned resources the host
    // has adopted with an identity — with NO failed term
    // and NO nat/dec terms. The natural-bytes twin of
    // `owned_id_image_count` op 342 (batch 220, #206) on
    // the charge, exactly as `id_natural_image_bytes`
    // op 244 (batch 122) twins `id_image_count` op 243
    // (batch 121) on the charge and this sum twins op 244
    // on the owner term. This sum partitions op 244's
    // owned slice with its background complement on every
    // stamp (pinned 0 fresh, 800 at the owned adopted
    // stamp, 900 with the owned record itself stamp-failed
    // at img 9, 900 with the background record failed at
    // img 0 — the owner gate drops it here while op 307
    // still weighs it at 36 — 900+36==936 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 325 weighs it
    // at 36 — 900 with the background record adopted at
    // img 0 and failed at img 77 — 900 at every dec-zero
    // stamp — the dims gate drops nothing here while op 340
    // falls to 100 — 100 at the owned nat_w-0 stamp — the
    // nat charge rides the product — 800 at the owned
    // nat_h-0 stamps of the failed record — 900 with the
    // second owned record stamp-failed at img 7 — 100 with
    // that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 292 still weighs
    // 900 — 64 in chrome with the failed owned record
    // beside the background record failed at img 5 — 64 in
    // chrome with the background record adopted not-failed
    // at img 5).
    // Until op 343 a host auditing owned resources could
    // count the owned records with an identity (op 342 —
    // the same nat-zero stamps count 2 there while weighing
    // 100 here), weigh the owned records at both dims with
    // an identity (op 340 — the same dec-zero stamps weigh
    // 100 there while weighing 900 here), weigh every
    // record with an identity (op 244 — the same
    // background-adopted stamps weigh 936 there while
    // weighing 900 here), weigh the owned records with no
    // identity split (op 292 — the same img_id-0 stamp
    // weighs 900 there while weighing 100 here), weigh the
    // background records (op 289 — the same bg stamps weigh
    // 36 there while weighing 900 here), and read one
    // record's raw `img_id`/`nat_w`/`nat_h`/`dom_dense`
    // words (ops 112/113/114/118 — the per-record parents)
    // yet never how many natural bytes the OWNED adopted
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 343 charges the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch221-natural.py): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never weighs
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // weighs here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record weighs here only
    // while its img_id stands, whatever its dec dims,
    // failed or not (a zero natural dim charges a zero
    // term — the product rides the charge, not the gate).
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 343 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-342 keep exact semantics (op 342 keeps its
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 343 { return owned_id_natural_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 221 done")
