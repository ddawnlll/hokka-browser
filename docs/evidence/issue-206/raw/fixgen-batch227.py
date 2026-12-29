#!/usr/bin/env python3
"""Append op349 to core. Adds failed_background_id_natural_image_bytes (failed
bg+id natural bytes, no dims term) after failed_background_id_image_count in
lifecycle.goose and the op==349 dispatch after op==348 in hokka.goose.
Natural-bytes twin of op348-count on the charge; failed twin of
background_id_natural_image_bytes op346 on the failed term; partitions op346
(unfailed scan + op349); inside op346/op289."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_background_id_image_count(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed background-image IMG_ID-GATED NATURAL BYTES: every
// record whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time background word for CSS background-image
// resources (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background-image resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND which stands
// failed (the failed word op 117 reports) — each charging
// nat_w*nat_h*4 (RGBA8 per natural pixel), with NO dec term
// and NO dims gate. The natural-bytes twin of
// `failed_background_id_image_count` op 348 (batch 226,
// #206) on the charge, exactly as
// `background_id_natural_image_bytes` op 346 (batch 224) twins
// `background_id_image_count` op 345 (batch 223) on the
// charge and this charge twins op 346 on the failed term.
// This charge partitions op 346's failed slice with its
// unfailed complement — pinned equality on every stamp (0
// fresh, 0 at the owned adopted stamp, 0 with the owned
// record itself stamp-failed at img 9 — the owner gate drops
// it here while op 334 charges it — 0 with the background
// record failed at img 0 — the img_id gate drops it here
// while op 313 charges it — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it here while op 325 charges it — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 289 charges it — 36==0+36 with
// the background record failed at img 77 — 0 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 72==0+72 in chrome
// with the failed owned record beside the background
// record failed at img 5 — 72==72+0 in chrome with the
// background record adopted at img 5).
// The img_id separation from op 313 (a background record
// restamped failed at img_id 0 charges there at 36 while
// dropping here to 0 — the img_id separation rides the
// background gate); the owner separation from op 334's
// failed owned img_id+both-gated natural charge (a failed
// owned record with img_id charges there at 100 while this
// charge stands at 0 from the background records pinned
// beside it at the owned-failed stamp — the owner word
// drops the owned record here); the failed separation from
// op 346 (a background record restamped adopted drops here
// to 0 while op 346 holds at 36 — pinned 36==36+0 at the
// adopted stamp and 36==0+36 at the failed stamp — the
// failed word drops nothing there); the dec separation from
// op 331 (a background record restamped failed img77 at any
// zero dec dim charges here at 36 while op 331 falls to 0 —
// no dec term here); the nat separation from op 348's count
// (a background record restamped failed img77 at any zero
// nat dim charges 0 here while op 348 holds at 1 — the nat
// separation rides the product, not the gate); the owner
// separation from op 313's failed background both-gated
// natural charge (a failed background record at img 0
// charges there while this charge stands at 0); this charge
// sits inside op 346 (every charged record carries an
// img_id and is a background record — pinned 36<=36 at the
// bg-failed-img77 stamps, 0<=36 at the adopted stamps,
// 0<=0 fresh, 72<=72 in chrome) and inside op 289 (every
// charged record is a background record — pinned 36<=36 at
// the bg-failed-img77 stamps, 0<=36 at the bg-img0 stamps,
// 0<=0 fresh, 72<=72 in chrome).
fn failed_background_id_natural_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 348 { return failed_background_id_image_count(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Failed background-image IMG_ID-GATED NATURAL BYTES
// (batch 227, #206): the per-document failed background
// natural charge, keyed by nothing (arg1/arg2/arg_bytes
// unused — the op-92/op-190 precedent). Op 349 charges
// records with `dom_dense == NONE_U32` AND `img_id != 0`
// AND failed — the CSS background-image resources the host
// has stamped failed with an identity — at
// nat_w*nat_h*4, with NO dec term and NO dims gate. The
// natural-bytes twin of `failed_background_id_image_count`
// op 348 (batch 226, #206) on the charge, exactly as
// `background_id_natural_image_bytes` op 346 (batch 224)
// twins `background_id_image_count` op 345 (batch 223) on
// the charge and this charge twins op 346 on the failed
// term. This charge partitions op 346's failed slice with
// its unfailed complement on every stamp (pinned 0 fresh,
// 0 at the owned adopted stamp, 0 with the owned record
// itself stamp-failed at img 9 — the owner gate drops it
// here while op 334 charges it — 0 with the background
// record failed at img 0 — the img_id gate drops it here
// while op 313 charges it — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it here while op 325 charges it — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 289 charges it — 36==0+36 with
// the background record failed at img 77 — 0 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 72==0+72 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 72==72+0 in chrome
// with the background record adopted at img 5).
// Until op 349 a host auditing the natural bytes of failed
// background resources could charge the failed background
// records at both dims with an identity (op 331 — the same
// zero-dec-dims failed stamps charge 36 here while falling
// to 0 there), charge every background record with an
// identity (op 346 — the same adopted stamps charge 36
// there while charging 0 here), count the failed
// background records with an identity (op 348 — the same
// stamps count 1 there while charging 36 here), charge
// every background record (op 289 — the same img_id-0
// stamps charge 36 there while charging 0 here), and read
// one record's raw `img_id`/`failed`/`dom_dense` words
// (ops 112/117/118 — the per-record parents) yet never how
// many natural bytes failed background records stand with
// an identity without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 349 charges the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch227-failednat.py): a fresh background
// record charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), an owned record never charges
// here (the owner gate — pinned at the owned stamps
// below), a background record at img_id 0 never charges
// here (the img_id gate — pinned at the img_id-0 stamps
// below), an adopted background record never charges here
// (the failed gate — pinned 36==36+0 at the adopted stamps
// below), and a failed background record charges here at
// nat_w*nat_h*4 only while its img_id stands, whatever its
// dec dims (a zero-dec-dims failed stamp still charges
// here; a zero-nat-dim failed stamp charges 0 by the
// product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 349 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-348 keep exact semantics (op 348 keeps its count —
// pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 349 { return failed_background_id_natural_image_bytes(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 227 done")
