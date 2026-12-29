#!/usr/bin/env python3
"""Append op350 to core. Adds failed_background_id_decoded_image_bytes (failed
bg+id decoded bytes, no dims term) after failed_background_id_natural_image_bytes
in lifecycle.goose and the op==350 dispatch after op==349 in hokka.goose.
Decoded-bytes twin of op349-natural on the charge; failed twin of
background_id_decoded_image_bytes op347 on the failed term; partitions op347
(unfailed scan + op350); inside op347/op290."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_background_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed background-image IMG_ID-GATED DECODED BYTES: every
// record whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time background word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// dec_w*dec_h*4 (RGBA8 per decoded pixel), with NO nat term
// and NO dims gate. The decoded-bytes twin of
// `failed_background_id_natural_image_bytes` op 349 (batch
// 227, #206) on the charge, exactly as
// `background_id_decoded_image_bytes` op 347 (batch 225,
// #206) twins `background_id_natural_image_bytes` op 346
// (batch 224, #206) on the charge and this charge twins
// op 347 on the failed term. This charge partitions op
// 347's failed slice with its unfailed complement — pinned
// equality on every stamp (0 fresh, 0 at the owned adopted
// stamp, 0 with the owned record itself stamp-failed at img
// 9 — the owner gate drops it here while op 335 charges it
// — 0 with the background record failed at img 0 — the
// img_id gate drops it here while op 314 charges it —
// 24==24+0 with the background record adopted not-failed at
// img 77 — the failed word drops it here while op 326
// charges it — 0 with the background record adopted at img
// 0 — the img_id gate drops it here while op 290 charges
// it — 24==0+24 with the background record failed at img 77
// — 0 at every bg zero-dims stamp — the bg stamps there all
// stand at img_id 0 — 0 at the owned zero-dims stamps — 0
// with the second owned record stamp-failed at img 7 — 0
// with that record re-stamped failed at img_id 0 — 8==0+8 in
// chrome with the failed owned record beside the background
// record failed at img 5 — 8==8+0 in chrome with the
// background record adopted at img 5).
// The img_id separation from op 314 (a background record
// restamped failed at img_id 0 charges there at 24 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 335's
// failed owned img_id+both-gated decoded charge (a failed
// owned record with img_id charges there at 84 while this
// charge stands at 0 from the background records pinned
// beside it at the owned-failed stamp — the owner word
// drops the owned record here); the failed separation from
// op 347 (a background record restamped adopted drops here
// to 0 while op 347 holds at 24 — pinned 24==24+0 at the
// adopted stamp and 24==0+24 at the failed stamp — the
// failed word drops nothing there); the nat separation from
// op 332 (a background record restamped failed img77 at any
// zero nat dim charges here at 24 while op 332 falls to 0
// — no nat term here); the dec separation from op 349's
// natural charge (a background record restamped failed
// img77 at any zero dec dim charges 0 here while op 349
// holds at 36 — the dec separation rides the product, not
// the gate); the owner separation from op 314's failed
// background both-gated decoded charge (a failed background
// record at img 0 charges there while this charge stands at
// 0); this charge sits inside op 347 (every charged record
// carries an img_id and is a background record — pinned
// 24<=24 at the bg-failed-img77 stamps, 0<=24 at the adopted
// stamps, 0<=0 fresh, 8<=8 in chrome) and inside op 290
// (every charged record is a background record — pinned
// 24<=24 at the bg-failed-img77 stamps, 0<=24 at the bg-img0
// stamps, 0<=0 fresh, 8<=8 in chrome).
fn failed_background_id_decoded_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 349 { return failed_background_id_natural_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Failed background-image IMG_ID-GATED DECODED BYTES
// (batch 228, #206): the per-document failed background
// decoded charge, keyed by nothing (arg1/arg2/arg_bytes
// unused — the op-92/op-190 precedent). Op 350 charges
// records with `dom_dense == NONE_U32` AND `img_id != 0`
// AND failed — the CSS background-image resources the host
// has stamped failed with an identity — at
// dec_w*dec_h*4, with NO nat term and NO dims gate. The
// decoded-bytes twin of
// `failed_background_id_natural_image_bytes` op 349 (batch
// 227, #206) on the charge, exactly as
// `background_id_decoded_image_bytes` op 347 (batch 225)
// twins `background_id_natural_image_bytes` op 346 (batch
// 224) on the charge and this charge twins op 347 on the
// failed term. This charge partitions op 347's failed slice
// with its unfailed complement on every stamp (pinned 0
// fresh, 0 at the owned adopted stamp, 0 with the owned
// record itself stamp-failed at img 9 — the owner gate
// drops it here while op 335 charges it — 0 with the
// background record failed at img 0 — the img_id gate drops
// it here while op 314 charges it — 24==24+0 with the
// background record adopted not-failed at img 77 — the
// failed word drops it here while op 326 charges it — 0
// with the background record adopted at img 0 — the img_id
// gate drops it here while op 290 charges it — 24==0+24
// with the background record failed at img 77 — 0 at every
// bg zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 8==0+8 in chrome
// with the failed owned record beside the background record
// failed at img 5 — 8==8+0 in chrome with the background
// record adopted at img 5).
// Until op 350 a host auditing the decoded bytes of failed
// background resources could charge the failed background
// records at both dims with an identity (op 332 — the same
// zero-nat-dims failed stamps charge 24 here while falling
// to 0 there), charge every background record with an
// identity (op 347 — the same adopted stamps charge 24
// there while charging 0 here), charge the failed
// background records' natural bytes with an identity (op
// 349 — the same stamps charge 36 there while charging 24
// here), charge every background record (op 290 — the same
// img_id-0 stamps charge 24 there while charging 0 here),
// and read one record's raw `img_id`/`failed`/`dom_dense`
// words (ops 112/117/118 — the per-record parents) yet
// never how many decoded bytes failed background records
// stand with an identity without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 350 charges the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch228-faileddec.py): a fresh background record
// charges 0 here (page 0 / chrome 0 at load, behind img_id
// 0 and not failed), an owned record never charges here
// (the owner gate — pinned at the owned stamps below), a
// background record at img_id 0 never charges here (the
// img_id gate — pinned at the img_id-0 stamps below), an
// adopted background record never charges here (the failed
// gate — pinned 24==24+0 at the adopted stamps below), and
// a failed background record charges here at dec_w*dec_h*4
// only while its img_id stands, whatever its nat dims (a
// zero-nat-dims failed stamp still charges here; a
// zero-dec-dim failed stamp charges 0 by the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 350 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-349 keep exact semantics (op 349 keeps its natural
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 350 { return failed_background_id_decoded_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen228 done")
