#!/usr/bin/env python3
"""Append op352 to core. Adds failed_owned_id_natural_image_bytes (failed
owned+id natural bytes, no dims term) after failed_owned_id_image_count in
lifecycle.goose and the op==352 dispatch after op==351 in hokka.goose.
Natural-bytes twin of op351-count on the charge; failed twin of
owned_id_natural_image_bytes op343 on the failed term; partitions op343
(unfailed scan + op352); inside op343/op292."""
import pathlib
ROOT = pathlib.Path.cwd()

lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed owned-image IMG_ID-GATED NATURAL BYTES: every
// record whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO dec term
// and NO dims gate. The natural-bytes twin of
// `failed_owned_id_image_count` op 351 (batch 229, #206) on
// the charge, exactly as `owned_id_natural_image_bytes`
// op 343 (batch 221, #206) twins `owned_id_image_count`
// op 342 (batch 220, #206) on the charge and this charge
// twins op 343 on the failed term. This charge partitions
// op 343's failed slice with its unfailed complement —
// pinned equality on every stamp (0 fresh, 800==800+0 at
// the owned adopted stamp, 900==800+100 with the owned
// record itself stamp-failed at img 9, 900==800+100 with
// the background record failed at img 0 — the owner gate
// drops the background record here while op 313 charges
// it — 900==800+100 with the background record adopted at
// img 77 — the failed word drops the background record
// here while op 325 charges it — 900==800+100 with the
// background record adopted at img 0 — the img_id gate
// drops the background record here while op 322 charges
// it — 900==800+100 with the background record failed at
// img 77 — 900==800+100 at every bg zero-dims stamp — the
// bg stamps there all stand at img_id 0 — 900==0+900 with
// the owned idx0 record itself stamp-failed at dec_w 0 —
// no dec term drops nothing here while op 334 falls to
// 100 — 100==0+100 with that record re-stamped failed at
// img_id 0 while op 292 still charges 900 — 64==0+64 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 64==0+64 in chrome
// with the background record adopted at img 5).
// The img_id separation from op 316 (an owned record
// restamped failed at img_id 0 charges there at 900 while
// dropping here to 100 — the img_id separation rides the
// owned gate); the bg separation from op 349 (a failed
// background record with img_id charges there at 36 while
// this charge holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 343 (an owned record restamped
// adopted drops here to 100 while op 343 holds at 900 —
// pinned 800==800+0 at the adopted stamp and 900==800+100
// at the failed stamp — the failed word drops nothing
// there); the dims separation from op 334 (a failed owned
// record with img_id at any zero dim charges here at 900
// while op 334 falls to 100 — no dims term here); the dec
// separation from op 351's count (a failed owned record
// at dec_w 0 charges here at its natural bytes while
// op 334 falls — no dec term here); this charge sits
// inside op 343 (every charged record carries an img_id
// and is an owned record — pinned 100<=900 at the
// owned-failed stamp, 900<=900 at the both-failed stamp,
// 0<=0 fresh, 64<=64 in chrome) and inside op 292 (every
// charged record is an owned record — pinned 100<=900 at
// the owned-failed stamp, 900<=900 at the both-failed
// stamps, 0<=0 fresh, 64<=64 in chrome).
fn failed_owned_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)

hp = ROOT / "core/hokka.goose"
t = hp.read_text()
danchor = "    if op == 351 { return failed_owned_id_image_count(eng); }\n    0\n}\n"
assert t.count(danchor) == 1, t.count(danchor)
dispatch = """    if op == 351 { return failed_owned_id_image_count(eng); }
// Op 352 charges records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — at
// nat_w*nat_h*4, with NO dec term and NO dims gate. The
// natural-bytes twin of `failed_owned_id_image_count`
// op 351 (batch 229, #206) on the charge, exactly as
// `owned_id_natural_image_bytes` op 343 (batch 221)
// twins `owned_id_image_count` op 342 (batch 220) on
// the charge and this charge twins op 343 on the failed
// term. This charge partitions op 343's failed slice
// with its unfailed complement on every stamp (pinned
// 0==0+0 fresh, 800==800+0 at the owned adopted stamp,
// 900==800+100 with the owned record itself stamp-failed
// at img 9, 900==800+100 with the background record
// failed at img 0 — the owner gate drops the background
// record here while op 313 charges it — 900==800+100 with
// the background record adopted at img 77, 900==800+100
// with the background record failed at img 77,
// 900==0+900 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record, 100==0+100 with that record re-stamped
// failed at img_id 0 while op 292 still charges 900,
// 64==0+64 in chrome with the failed owned record beside
// the background record failed/adopted at img 5).
// Until op 352 a host auditing failed owned resources
// could charge the failed owned records at both dims
// with an identity (op 334 — the same zero-dims failed
// stamps charge 900 here while falling to 100 there),
// charge every owned record with an identity (op 343 —
// the same adopted stamps charge there while charging 0
// here), charge the failed background records with an
// identity (op 349 — the same bg stamps charge there
// while charging here at the owned stamps), charge every
// owned record (op 292 — the same img_id-0 stamps charge
// 900 there while charging 100 here), count the failed
// owned records with an identity (op 351 — the same
// stamps count there while charging nat bytes here), and
// read one record's raw `img_id`/`nat_w`/`nat_h`/
// `failed`/`dom_dense` words (ops 112/113/114/117/118 —
// the per-record parents) yet never how many natural
// bytes failed owned records stand for with an identity
// without an op-112/113/114/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 352 charges the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as set, at the `nat_w`/`nat_h`
// words ops 113/114 report; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch230-failednatown.py): a fresh owned record
// charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), a background record never
// charges here (the owner gate — pinned at the background
// stamps below), an owned record at img_id 0 never
// charges here (the img_id gate — pinned at the img_id-0
// stamp below), an adopted owned record never charges
// here (the failed gate — pinned 800==800+0 at the adopted
// stamp below), and a failed owned record charges here
// whatever its dec dims (a zero-dec failed stamp still
// charges its natural bytes), falling to a zero term at
// a zero nat dim (the charge rides the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 352 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-351 keep exact semantics (op 351 keeps its count
// — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 352 { return failed_owned_id_natural_image_bytes(eng); }
    0
}
"""
t = t.replace(danchor, dispatch, 1)
hp.write_text(t)
print("op352 appended")
