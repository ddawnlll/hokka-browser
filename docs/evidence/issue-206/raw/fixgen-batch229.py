#!/usr/bin/env python3
"""Append op351 to core. Adds failed_owned_id_image_count (failed owned+id count,
no dims term) after failed_background_id_decoded_image_bytes in lifecycle.goose
and the op==351 dispatch after op==350 in hokka.goose. Failed twin of
owned_id_image_count op342 on the failed term; owned mirror of op348-count;
partitions op342 (unfailed scan + op351); inside op342/op291; >=op333."""
import pathlib
ROOT = pathlib.Path.cwd()

lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_background_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed owned-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is not NONE_U32 — the owned word (an
// `<img>` node owns the record; op 118 reports a live dense
// index for it) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each counting
// one, with NO dims term. The failed twin of
// `owned_id_image_count` op 342 (batch 220, #206) on the
// failed term, exactly as
// `failed_background_id_image_count` op 348 (batch 226,
// #206) twins `background_id_image_count` op 345
// (batch 223, #206) on the failed term and this count
// twins op 342 on the failed term. This count partitions
// op 342's failed slice with its unfailed complement —
// pinned equality on every stamp (0==0+0 fresh, 1==1+0 at
// the owned adopted stamp, 2==1+1 with the owned record
// itself stamp-failed at img 9, 2==1+1 with the background
// record failed at img 0 — the owner gate drops the
// background record here while op 312 counts it —
// 2==1+1 with the background record adopted at img 77 —
// the failed word drops the background record here while
// op 324 counts it — 2==1+1 with the background record
// adopted at img 0 — the img_id gate drops the background
// record here while op 306 counts it — 2==1+1 with the
// background record failed at img 77 — 2==1+1 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 2==0+2 with the owned idx0 record itself
// stamp-failed at dec_w 0 / nat_w 0 beside the surviving
// failed owned record — 1==0+1 with that record re-stamped
// failed at img_id 0 while op 309 still counts 2 —
// 1==0+1 in chrome with the failed owned record beside
// the background record failed at img 5 — 1==0+1 in
// chrome with the background record adopted at img 5).
// The img_id separation from op 315 (an owned record
// restamped failed at img_id 0 counts there at 2 while
// dropping here to 1 — the img_id separation rides the
// owned gate); the bg separation from op 348 (a failed
// background record with img_id counts there at 1 while
// this count holds at its owned stamps — the owner word
// drops the background record here); the failed
// separation from op 342 (an owned record restamped
// adopted drops here while op 342 holds — pinned 1==1+0
// at the adopted stamp and 2==1+1 at the failed stamp —
// the failed word drops nothing there); the dims
// separation from op 333 (a failed owned record with
// img_id at any zero dim counts here at 2 while op 333
// falls to 1 — no dims term here); the owner separation
// from op 330's failed background img_id+both-gated
// count (a failed background record at img 77 counts
// there while this count stands at its owned stamps);
// this count sits inside op 342 (every counted record
// carries an img_id and is an owned record — pinned
// 1<=2 at the owned-failed stamp, 2<=2 at the
// both-failed stamps, 0<=0 fresh, 1<=1 in chrome) and
// inside op 291 (every counted record is an owned record
// — pinned 1<=2 at the owned-failed stamp, 2<=2 at the
// both-failed stamps, 0<=2 fresh, 1<=1 in chrome).
fn failed_owned_id_image_count(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)

hp = ROOT / "core/hokka.goose"
t = hp.read_text()
danchor = "    if op == 350 { return failed_background_id_decoded_image_bytes(eng); }\n    0\n}\n"
assert t.count(danchor) == 1, t.count(danchor)
dispatch = """    if op == 350 { return failed_background_id_decoded_image_bytes(eng); }
// Op 351 counts records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — with NO
// dims term. The failed twin of `owned_id_image_count`
// op 342 (batch 220, #206) on the failed term, exactly as
// `failed_background_id_image_count` op 348 (batch 226)
// twins `background_id_image_count` op 345 (batch 223)
// on the failed term and this count twins op 342 on the
// failed term. This count partitions op 342's failed
// slice with its unfailed complement on every stamp
// (pinned 0==0+0 fresh, 1==1+0 at the owned adopted
// stamp, 2==1+1 with the owned record itself stamp-failed
// at img 9, 2==1+1 with the background record failed at
// img 0 — the owner gate drops the background record
// here while op 312 counts it — 2==1+1 with the
// background record adopted at img 77, 2==1+1 with the
// background record failed at img 77, 2==0+2 with the
// owned idx0 record itself stamp-failed at dec_w 0 /
// nat_w 0 beside the surviving failed owned record,
// 1==0+1 with that record re-stamped failed at img_id 0
// while op 309 still counts 2, 1==0+1 in chrome with the
// failed owned record beside the background record
// failed/adopted at img 5).
// Until op 351 a host auditing failed owned resources
// could count the failed owned records at both dims with
// an identity (op 333 — the same zero-dims failed stamps
// count 2 here while falling to 1 there), count every
// owned record with an identity (op 342 — the same
// adopted stamps count there while counting 0 here),
// count the failed background records with an identity
// (op 348 — the same bg stamps count there while counting
// here at the owned stamps), count every owned record
// (op 291 — the same img_id-0 stamps count 2 there while
// counting 1 here), and read one record's raw
// `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
// the per-record parents) yet never how many failed
// owned records stand with an identity without an
// op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 351 counts the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived
// from probe-batch211.c/.log per-record words,
// derive-batch229-failedowncount.py): a fresh owned record
// counts 0 here (page 0 / chrome 0 at load, behind img_id
// 0 and not failed), a background record never counts
// here (the owner gate — pinned at the background stamps
// below), an owned record at img_id 0 never counts here
// (the img_id gate — pinned at the img_id-0 stamp below),
// an adopted owned record never counts here (the failed
// gate — pinned 1==1+0 at the adopted stamp below), and a
// failed owned record counts here whatever its dims (a
// zero-dims failed stamp still counts here).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 351 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-350 keep exact semantics (op 350 keeps its decoded
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 351 { return failed_owned_id_image_count(eng); }
    0
}
"""
t = t.replace(danchor, dispatch, 1)
hp.write_text(t)
print("op351 appended")
