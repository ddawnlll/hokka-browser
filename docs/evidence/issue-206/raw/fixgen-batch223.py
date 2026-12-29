#!/usr/bin/env python3
"""Append op345 to core. Adds background_id_image_count (bg+id count, no
dims, no failed term) after owned_id_decoded_image_bytes in lifecycle.goose
and the op==345 dispatch after op==344 in hokka.goose.
Count twin of op336 on the dims gate; partitions op243's background slice;
inside op243/op288."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID-GATED COUNT: every record whose
// `dom_dense` is NONE_U32 (4294967295) — the parse-time
// background word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — each charging 1, with NO
// failed term and NO nat/dec terms. The count twin of
// `background_id_both_image_count` op 336 (batch 214, #206)
// on the dims gate, exactly as `id_image_count` op 243
// (batch 121) twins `id_natural_image_count` op 285 (batch
// 163) on the charge and this count twins op 243 on the
// owner term. This count partitions op 243's background
// slice with its owned complement — pinned equality on
// every stamp (0 fresh, 0 at the owned adopted stamp, 0
// with the owned record itself stamp-failed at img 9, 0
// with the background record failed at img 0 — the img_id
// gate drops it here while op 306 still counts it — 1==1+0
// with the background record adopted not-failed at img 77
// — the failed word drops it from the failed scan while
// op 324 counts it — 0 with the background record adopted
// at img 0 — the img_id gate drops it here while op 306
// still counts it — 1==0+1 with the background record
// failed at img 77 — 0 at every bg zero-dims stamp — the bg
// stamps there all stand at img_id 0 — 0 at the owned
// zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at img
// 5 — 1==1+0 in chrome with the background record adopted
// at img 5).
// The img_id separation from op 288 (a background record
// restamped adopted at img_id 0 drops here to 0 while
// op 288 holds at 1 — the img_id separation rides the
// background gate); the owner separation from op 243's
// with-img_id count (an owned record adopted weighs there
// at 1 while this count stands at 0 from the background
// records pinned beside it at the owned-adopted stamp —
// the owner word drops the owned record here); the failed
// separation (a background record restamped failed moves
// between the unfailed/failed background-id scans while
// this count holds at 1 — pinned 1==1+0 at the adopted
// stamp and 1==0+1 at the failed stamp — the failed word
// drops nothing here); the dims separation from op 336 (a
// background record restamped img77 at any zero dim holds
// here at 1 while op 336 falls to 0 — the dims separation
// rides the gate, not the product); the owner separation
// from op 342's owned img_id-gated count (an owned record
// at img7 weighs 2 there while this count stands at 0); the
// owner separation from op 306's background both-gated
// count (a background record at img 0 counts there while
// this count stands at 0); this count sits inside op 243
// (every counted record carries an img_id — pinned 1<=3
// at the bg-img77 stamps, 0<=2 at the bg-img0 stamps,
// 0<=0 fresh, 1<=2 in chrome) and inside op 288 (every
// counted record is a background record — pinned 1<=1 at
// the bg-img77 stamps, 0<=1 at the bg-img0 stamps, 0<=1
// fresh, 1<=1 in chrome).
fn background_id_image_count(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 344 { return owned_id_decoded_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Background-image IMG_ID-GATED COUNT (batch 223, #206):
    // the per-document background adopted count, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 345 counts records with
    // `dom_dense == NONE_U32` AND `img_id != 0` — the
    // CSS background-image resources the host has adopted
    // with an identity — with NO failed term and NO
    // nat/dec terms. The count twin of
    // `background_id_both_image_count` op 336 (batch 214,
    // #206) on the dims gate, exactly as `id_image_count`
    // op 243 (batch 121) twins `id_natural_image_count`
    // op 285 (batch 163) on the charge and this count
    // twins op 243 on the owner term. This count partitions
    // op 243's background slice with its owned complement
    // on every stamp (pinned 0 fresh, 0 at the owned
    // adopted stamp, 0 with the owned record itself
    // stamp-failed at img 9, 0 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 306 still counts it — 1==1+0 with the
    // background record adopted not-failed at img 77 — the
    // failed word drops it from the failed scan while
    // op 324 counts it — 0 with the background record
    // adopted at img 0 — the img_id gate drops it here
    // while op 306 still counts it — 1==0+1 with the
    // background record failed at img 77 — 0 at every bg
    // zero-dims stamp — the bg stamps there all stand at
    // img_id 0 — 0 at the owned zero-dims stamps — 0 with
    // the second owned record stamp-failed at img 7 — 0
    // with that record re-stamped failed at img_id 0 —
    // 1==0+1 in chrome with the failed owned record beside
    // the background record failed at img 5 — 1==1+0 in
    // chrome with the background record adopted at img 5).
    // Until op 345 a host auditing background resources
    // could count the background records at both dims with
    // an identity (op 336 — the same zero-dims stamps hold
    // at 1 here while falling to 0 there), count every
    // record with an identity (op 243 — the same
    // owned-adopted stamps count 1 there while counting 0
    // here), count the background records with no identity
    // split (op 288 — the same bg-img0 stamps count 1 there
    // while counting 0 here), count the owned records
    // with an identity (op 342 — the same owned stamps
    // count 2 there while counting 0 here), and read one
    // record's raw `img_id`/`dom_dense` words (ops
    // 112/118 — the per-record parents) yet never how many
    // background records stand adopted without an
    // op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 345 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch223-count.py): a fresh background
    // record counts 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), an owned record never counts here
    // (the owner gate — pinned at the owned stamps below),
    // a background record at img_id 0 never counts here
    // (the img_id gate — pinned at the img_id-0 stamps
    // below), and a background record counts here only
    // while its img_id stands, whatever its nat/dec dims,
    // failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 345 in the stamped document only when the
    // restamped record stands background and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records
    // in that document.
    // Ops 0-344 keep exact semantics (op 344 keeps its
    // decoded bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 345 { return background_id_image_count(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 223 done")
