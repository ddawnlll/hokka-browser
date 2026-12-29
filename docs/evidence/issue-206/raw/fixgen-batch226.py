#!/usr/bin/env python3
"""Append op348 to core. Adds failed_background_id_image_count (failed bg+id
count, no dims term) after background_id_decoded_image_bytes in lifecycle.goose
and the op==348 dispatch after op==347 in hokka.goose.
Failed twin of op345 on the failed term; partitions op345 (unfailed scan +
op348); inside op345/op288."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_decoded_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed background-image IMG_ID-GATED COUNT: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND which stands failed
// (the failed word op 117 reports) — each counting 1, with
// NO nat/dec terms. The failed twin of
// `background_id_image_count` op 345 (batch 223, #206) on the
// failed term, exactly as
// `failed_background_id_both_image_count` op 330 (batch 208,
// #206) twins `unfailed_background_id_both_image_count`
// op 324 (batch 202, #206) on the failed term and this count
// twins op 345 on the failed term. This count partitions
// op 345's failed slice with its unfailed complement —
// pinned equality on every stamp (0 fresh, 0 at the owned
// adopted stamp, 0 with the owned record itself
// stamp-failed at img 9 — the owner gate drops it here
// while op 333 counts it — 0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 312 counts it — 1==1+0 with the background record
// adopted not-failed at img 77 — the failed word drops it
// here while op 324 counts it — 0 with the background
// record adopted at img 0 — the img_id gate drops it here
// while op 306 counts it — 1==0+1 with the background
// record failed at img 77 — 0 at every bg zero-dims stamp
// — the bg stamps there all stand at img_id 0 — 0 at the
// owned zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 1==1+0 in chrome with the background record
// adopted at img 5).
// The img_id separation from op 312 (a background record
// restamped failed at img_id 0 counts there at 1 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 333's
// failed owned img_id+both-gated count (a failed owned
// record with img_id counts there while this count stands
// at 0 from the background records pinned beside it at the
// owned-failed stamp — the owner word drops the owned
// record here); the failed separation from op 345 (a
// background record restamped adopted drops here to 0
// while op 345 holds at 1 — pinned 1==1+0 at the adopted
// stamp and 1==0+1 at the failed stamp — the failed word
// drops nothing there); the dims separation from op 330
// (a background record restamped failed img77 at any zero
// nat/dec dim counts here at 1 while op 330 falls to 0 —
// no dims term here); the owner separation from op 312's
// failed background both-gated count (a failed background
// record at img 0 counts there while this count stands at
// 0); this count sits inside op 345 (every counted record
// carries an img_id and is a background record — pinned
// 1<=1 at the bg-failed-img77 stamps, 0<=1 at the adopted
// stamps, 0<=0 fresh, 1<=1 in chrome) and inside op 288
// (every counted record is a background record — pinned
// 1<=1 at the bg-failed-img77 stamps, 0<=1 at the bg-img0
// stamps, 0<=1 fresh, 1<=1 in chrome).
fn failed_background_id_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += 1;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 347 { return background_id_decoded_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Failed background-image IMG_ID-GATED COUNT (batch 226,
// #206): the per-document failed background count, keyed by
// nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
// precedent). Op 348 counts records with `dom_dense ==
// NONE_U32` AND `img_id != 0` AND failed — the CSS
// background-image resources the host has stamped failed
// with an identity — with NO nat/dec terms. The failed
// twin of `background_id_image_count` op 345 (batch 223,
// #206) on the failed term, exactly as
// `failed_background_id_both_image_count` op 330 (batch
// 208, #206) twins `unfailed_background_id_both_image_count`
// op 324 (batch 202, #206) on the failed term and this
// count twins op 345 on the failed term. This count
// partitions op 345's failed slice with its unfailed
// complement on every stamp (pinned 0 fresh, 0 at the
// owned adopted stamp, 0 with the owned record itself
// stamp-failed at img 9 — the owner gate drops it here
// while op 333 counts it — 0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 312 counts it — 1==1+0 with the background record
// adopted not-failed at img 77 — the failed word drops it
// here while op 324 counts it — 0 with the background
// record adopted at img 0 — the img_id gate drops it here
// while op 306 counts it — 1==0+1 with the background
// record failed at img 77 — 0 at every bg zero-dims stamp
// — the bg stamps there all stand at img_id 0 — 0 at the
// owned zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 1==1+0 in chrome with the background record
// adopted at img 5).
// Until op 348 a host auditing failed background resources
// could count the failed background records at both dims
// with an identity (op 330 — the same zero-dims failed
// stamps count 1 here while falling to 0 there), count
// every background record with an identity (op 345 — the
// same adopted stamps count 1 there while counting 0
// here), count the failed background records at both dims
// without the identity split (op 312 — the same img_id-0
// stamps count 1 there while counting 0 here), count every
// background record (op 288 — the same img_id-0 stamps
// count 1 there while counting 0 here), and read one
// record's raw `img_id`/`failed`/`dom_dense` words
// (ops 112/117/118 — the per-record parents) yet never how
// many failed background records stand with an identity
// without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 348 counts the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch226-failedcount.py): a fresh background
// record counts 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), an owned record never counts
// here (the owner gate — pinned at the owned stamps
// below), a background record at img_id 0 never counts
// here (the img_id gate — pinned at the img_id-0 stamps
// below), an adopted background record never counts here
// (the failed gate — pinned 1==1+0 at the adopted stamps
// below), and a failed background record counts here at 1
// only while its img_id stands, whatever its nat/dec dims
// (a zero-dims failed stamp still counts here).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 348 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-347 keep exact semantics (op 347 keeps its decoded
// bytes — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 348 { return failed_background_id_image_count(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 226 done")
