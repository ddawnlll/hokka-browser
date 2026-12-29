#!/usr/bin/env python3
"""Append op353 to core. Adds failed_owned_id_decoded_image_bytes (failed
owned+id decoded bytes, no dims term) after failed_owned_id_natural_image_bytes
in lifecycle.goose and the op==353 dispatch after op==352 in hokka.goose.
Decoded-bytes twin of op352-natural on the charge; failed twin of
owned_id_decoded_image_bytes op344 on the failed term; partitions op344
(unfailed scan + op353); inside op344/op293."""
import pathlib
ROOT = pathlib.Path.cwd()

lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_owned_id_natural_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed owned-image IMG_ID-GATED DECODED BYTES: every
// record whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO nat term
// and NO dims gate. The decoded-bytes twin of
// `failed_owned_id_natural_image_bytes` op 352 (batch 230,
// #206) on the charge, exactly as
// `owned_id_decoded_image_bytes` op 344 (batch 222, #206)
// twins `owned_id_natural_image_bytes` op 343 (batch 221,
// #206) on the charge and this charge twins op 344 on the
// failed term. This charge partitions op 344's failed
// slice with its unfailed complement — pinned equality
// on every stamp (0 fresh, 160==160+0 at the owned
// adopted stamp, 244==160+84 with the owned record
// itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate
// drops the background record here while op 314 charges
// it — 244==160+84 with the background record adopted at
// img 77 — the failed word drops the background record
// here while op 326 charges it — 244==160+84 with the
// background record adopted at img 0 — the img_id gate
// drops the background record here while op 323 charges
// it — 244==160+84 with the background record failed at
// img 77 — 244==160+84 at every bg zero-dims stamp — the
// bg stamps there all stand at img_id 0 — 84==0+84 with
// the owned idx0 record itself stamp-failed at dec_w 0
// beside the surviving failed owned record — the dec
// product rides the charge here — 244==0+244 with that
// record failed at nat_w 0 — no nat term drops nothing
// here while op 335 falls to 84 — 84==0+84 with that
// record re-stamped failed at img_id 0 while op 293 still
// charges 244 — 48==0+48 in chrome with the failed owned
// record beside the background record failed at img 5 —
// 48==0+48 in chrome with the background record adopted
// at img 5).
// The img_id separation from op 317 (an owned record
// restamped failed at img_id 0 charges there at 244 while
// dropping here to 84 — the img_id separation rides the
// owned gate); the bg separation from op 350 (a failed
// background record with img_id charges there at 24 while
// this charge holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 344 (an owned record restamped
// adopted drops here to 84 while op 344 holds at 244 —
// pinned 160==160+0 at the adopted stamp and 244==160+84
// at the failed stamp — the failed word drops nothing
// there); the dims separation from op 335 (a failed owned
// record with img_id at any zero nat dim charges here at
// 244 while op 335 falls to 84 — no dims term here); the
// nat separation from op 352's natural charge (a failed
// owned record at any zero nat dim charges here at its
// decoded bytes while op 352 charges its natural bytes
// — the nat separation rides the charge here, pinned
// 84<=244 at the nat_w-0 stamp where op 352 holds at
// 100); this charge sits inside op 344 (every charged
// record carries an img_id and is an owned record —
// pinned 84<=244 at the owned-failed stamp, 244<=244 at
// the both-failed stamp, 0<=0 fresh, 48<=48 in chrome)
// and inside op 293 (every charged record is an owned
// record — pinned 84<=244 at the owned-failed stamp,
// 244<=244 at the both-failed stamps, 0<=0 fresh,
// 48<=48 in chrome).
fn failed_owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)

hp = ROOT / "core/hokka.goose"
t = hp.read_text()
danchor = "    if op == 352 { return failed_owned_id_natural_image_bytes(eng); }\n    0\n}\n"
assert t.count(danchor) == 1, t.count(danchor)
dispatch = """    if op == 352 { return failed_owned_id_natural_image_bytes(eng); }
// Op 353 charges records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — at
// dec_w*dec_h*4, with NO nat term and NO dims gate. The
// decoded-bytes twin of
// `failed_owned_id_natural_image_bytes` op 352 (batch
// 230, #206) on the charge, exactly as
// `owned_id_decoded_image_bytes` op 344 (batch 222)
// twins `owned_id_natural_image_bytes` op 343 (batch
// 221) on the charge and this charge twins op 344 on
// the failed term. This charge partitions op 344's
// failed slice with its unfailed complement on every
// stamp (pinned 0==0+0 fresh, 160==160+0 at the owned
// adopted stamp, 244==160+84 with the owned record
// itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate
// drops the background record here while op 314 charges
// it — 244==160+84 with the background record adopted at
// img 77, 244==160+84 with the background record failed
// at img 77, 84==0+84 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record, 244==0+244 with that record failed at
// nat_w 0, 84==0+84 with that record re-stamped failed
// at img_id 0 while op 293 still charges 244, 48==0+48
// in chrome with the failed owned record beside the
// background record failed/adopted at img 5).
// Until op 353 a host auditing failed owned resources
// could charge the failed owned records at both dims
// with an identity (op 335 — the same zero-nat-dims
// failed stamps charge 244 here while falling to 84
// there), charge every owned record with an identity
// (op 344 — the same adopted stamps charge there while
// charging 0 here), charge the failed background
// records with an identity (op 350 — the same bg stamps
// charge there while charging here at the owned
// stamps), charge every owned record (op 293 — the
// same img_id-0 stamps charge 244 there while charging
// 84 here), charge the failed owned records' natural
// bytes with an identity (op 352 — the same stamps
// charge 100 there while charging 84 here), count the
// failed owned records with an identity (op 351 — the
// same stamps count there while charging decoded bytes
// here), and read one record's raw `img_id`/`dec_w`/
// `dec_h`/`failed`/`dom_dense` words (ops
// 112/115/116/117/118 — the per-record parents) yet
// never how many decoded bytes failed owned records
// stand for with an identity without an
// op-112/115/116/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 353 charges the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as set, at the `dec_w`/`dec_h`
// words ops 115/116 report; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch231-faileddecown.py): a fresh owned record
// charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), a background record never
// charges here (the owner gate — pinned at the background
// stamps below), an owned record at img_id 0 never
// charges here (the img_id gate — pinned at the img_id-0
// stamp below), an adopted owned record never charges
// here (the failed gate — pinned 160==160+0 at the adopted
// stamp below), and a failed owned record charges here
// whatever its nat dims (a zero-nat failed stamp still
// charges its decoded bytes), falling to a zero term at
// a zero dec dim (the charge rides the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 353 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-352 keep exact semantics (op 352 keeps its natural
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 353 { return failed_owned_id_decoded_image_bytes(eng); }
    0
}
"""
t = t.replace(danchor, dispatch, 1)
hp.write_text(t)
print("op353 appended")
