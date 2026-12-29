#!/usr/bin/env python3
"""Append op354 to core. Adds unfailed_owned_id_image_count (unfailed
owned+id count, no dims term) after failed_owned_id_decoded_image_bytes
in lifecycle.goose and the op==354 dispatch after op==353 in hokka.goose.
Unfailed twin of op351-failed on the failed term; partitions op342
(op342 == op354 + op351); inside op342/op291, >= op327 dims separation."""
import pathlib
ROOT = pathlib.Path.cwd()

lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Unfailed owned-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is not NONE_U32 — the owned word
// (an `<img>` node owns the record; op 118 reports a live
// dense index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which does NOT
// stand failed (the failed word op 117 reports clear) —
// each charging 1, with NO dims gate. The unfailed twin of
// `failed_owned_id_image_count` op 351 (batch 229, #206) on
// the failed term, exactly as
// `unfailed_owned_id_both_image_count` op 327 (batch 205,
// #206) twins `failed_owned_id_both_image_count` op 333
// (batch 211, #206) on the failed term and this count twins
// op 342 on the failed term. This count partitions op 342
// with op 351 — pinned equality on every stamp (0==0+0
// fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with
// the owned record itself stamp-failed at img 9, 2==1+1
// with the background record failed at img 0 — the owner
// gate drops the background record here while op 312
// counts it — 2==1+1 with the background record adopted
// at img 77 — the owner gate drops the background record
// here while op 324 counts it — 2==1+1 with the background
// record adopted at img 0 — the img_id gate drops the
// background record here while op 321 counts it — 2==1+1
// with the background record failed at img 77 — 2==1+1 at
// every bg zero-dims stamp — the bg stamps there all stand
// at img_id 0 — 2==0+2 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record — no dims term here while op 327 falls to
// 0 — 2==0+2 with that record failed at nat_w 0 — 1==0+1
// with that record re-stamped failed at img_id 0 while
// op 291 still counts 2 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — the failed+owner gates drop both here).
// The img_id separation from op 318 (an owned record
// restamped unfailed at img_id 0 charges there at 1 while
// dropping here to 0 — the img_id separation rides the
// owned gate); the bg separation from op 324 (an unfailed
// background record with img_id charges there at 1 while
// this count holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 351 (an owned record restamped
// failed drops here to 0 while op 351 climbs to 2 — the
// failed word drops the record here, pinned 1==1+0 at
// the adopted stamp and 2==1+1 at the failed stamp); the
// dims separation from op 327 (an unfailed owned record
// with img_id at any zero dim charges here at 1 while
// op 327 falls to 0 — no dims term here); the charge
// separation from op 352/op 353 (an unfailed owned record
// with img_id counts here at 1 while op 352/op 353 hold
// at their failed stamps); this count sits inside op 342
// (every counted record carries an img_id and is an owned
// record — pinned 1<=2 at the owned-failed stamp, 0<=2 at
// the both-failed stamp, 0<=0 fresh, 0<=1 in chrome) and
// inside op 291 (every counted record is an owned record
// — pinned 1<=2 at the owned-failed stamp, 0<=2 at the
// both-failed stamps, 0<=2 fresh, 0<=1 in chrome).
fn unfailed_owned_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)

hp = ROOT / "core/hokka.goose"
t = hp.read_text()
danchor = "    if op == 353 { return failed_owned_id_decoded_image_bytes(eng); }\n    0\n}\n"
assert t.count(danchor) == 1, t.count(danchor)
dispatch = """    if op == 353 { return failed_owned_id_decoded_image_bytes(eng); }
// Op 354 counts records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND NOT failed — the `<img>`-owned
// resources the host has stamped adopted with an
// identity — each charging 1, with NO dims gate. The
// unfailed twin of `failed_owned_id_image_count` op 351
// (batch 229, #206) on the failed term, exactly as
// `unfailed_owned_id_both_image_count` op 327 (batch
// 205) twins `failed_owned_id_both_image_count` op 333
// (batch 211) on the failed term and this count twins
// op 342 on the failed term. This count partitions
// op 342 with op 351 on every stamp (pinned 0==0+0
// fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with
// the owned record itself stamp-failed at img 9,
// 2==1+1 with the background record failed at img 0 —
// the owner gate drops the background record here while
// op 312 counts it — 2==1+1 with the background record
// adopted at img 77, 2==1+1 with the background record
// failed at img 77, 2==0+2 with the owned idx0 record
// itself stamp-failed at dec_w 0 beside the surviving
// failed owned record, 1==0+1 with that record re-stamped
// failed at img_id 0 while op 291 still counts 2,
// 1==0+1 in chrome with the failed owned record beside
// the background record failed at img 5).
// Until op 354 a host auditing unfailed owned resources
// could count the unfailed owned records at both dims
// with an identity (op 327 — the same zero-dim unfailed
// stamps count 1 here while falling to 0 there), count
// every owned record with an identity (op 342 — the same
// failed stamps count there while counting 0 here),
// count the failed owned records with an identity
// (op 351 — the same stamps count there while counting
// here at the adopted stamps), count every owned record
// (op 291 — the same img_id-0 stamps count 2 there while
// counting 0 here), and read one record's raw
// `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
// the per-record parents) yet never how many unfailed
// owned records stand with an identity without an
// op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 354 counts the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as clear; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch232-unfailedowncount.py): a fresh owned
// record counts 0 here (page 0 / chrome 0 at load, behind
// img_id 0), a background record never counts here (the
// owner gate — pinned at the background stamps below),
// an owned record at img_id 0 never counts here (the
// img_id gate — pinned at the img_id-0 stamp below), a
// failed owned record never counts here (the failed
// gate — pinned 1==1+0 at the adopted stamp below), and
// an unfailed owned record counts here whatever its
// dims (a zero-dim unfailed stamp still counts).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 354 in the stamped document only when the restamped
// record stands owned, unfailed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-353 keep exact semantics (op 353 keeps its decoded
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 354 { return unfailed_owned_id_image_count(eng); }
    0
}
"""
t = t.replace(danchor, dispatch, 1)
hp.write_text(t)
print("op354 appended")
