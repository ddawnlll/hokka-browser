#!/usr/bin/env python3
"""Append op342 to core. Adds owned_id_image_count (own+id count, no dims,
no failed term) after owned_id_both_decoded_image_bytes in lifecycle.goose
and the op==342 dispatch after op==341 in hokka.goose. Count twin of op339
on the dims gate; partitions op243's owned slice; inside op291/op243."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records (`css_compute_styles`
// in core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — each counting 1, with NO failed term
// and NO nat/dec terms. The count twin of
// `owned_id_both_image_count` op 339 (batch 217, #206) on
// the dims gate, exactly as `id_image_count` op 243 (batch
// 121) twins `id_natural_image_count` op 285 (batch 163) on
// the charge and this count twins op 243 on the owner term
// — the plain owned img_id-gated family count. This count
// partitions op 243's owned slice with its background
// complement — pinned equality on every stamp (0 fresh,
// 1 at the owned adopted stamp, 2==1+1 with the owned
// record itself stamp-failed at img 9, 2==1+1 with the
// background record failed at img 0 — the owner gate drops
// it here while op 306 still counts it and op 314 weighs
// it at 24 — 2+1==3 with the background record adopted
// not-failed at img 77 — the owner gate holds it out here
// while op 324 counts it — 2==1+1 with the background
// record adopted at img 0 and failed at img 77 — 2==1+1
// at every zero-dims stamp — the dims gate drops nothing
// here while op 339 falls to 1 — 2==0+2 with the second
// owned record stamp-failed at img 7 — 1==0+1 with that
// record re-stamped failed at img_id 0 — the img_id gate
// drops it here while op 309 still counts 2 — 1==0+1 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 1==1+0 in chrome
// with the background record adopted not-failed at img 5).
// The img_id separation from op 291 (an owned record
// restamped failed at img_id 0 drops here to 1 while
// op 291 holds at 2 — the img_id separation rides the
// owned gate); the owner separation from op 243's
// with-img_id count (a background adopted record counts
// there at 3 while this count stands at 2 from the owned
// records pinned beside it at the background-adopted
// stamp — the owner word drops the background record
// here); the failed separation (an owned record restamped
// failed moves between the unfailed/failed owned-id scans
// while this count holds at 2 — pinned 1==1+0 at the
// adopted stamp and 2==1+1 at the failed stamp — the
// failed word drops nothing here); the dims separation
// from op 339 (an owned record restamped at any zero dim
// holds here at 2 while op 339 falls to 1 — the dims
// separation); the owner/dims separation from op 306's
// background both-gated count (a background record at
// img77 dec_w 0 falls there to 0 while this count holds
// at 2); the count separation from op 340's natural bytes
// on the both gate (the pinned stamps weigh 900 there
// while counting 2 here); this count sits inside op 291
// (every counted record is an owned record — pinned
// 1<=2 at the owned adopted stamp, 2<=2 at the owned
// failed stamps, 1<=2 at the owned img_id-0 stamp, 0<=2
// fresh, 1<=1 in chrome) and inside op 243 (2<=3 at the
// background-img77 stamps).
fn owned_id_image_count(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
lp.write_text(s)
hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = """    if op == 341 { return owned_id_both_decoded_image_bytes(eng); }
"""
assert h.count(anchor2) == 1, h.count(anchor2)
new_disp = anchor2 + """// Owned-image IMG_ID-GATED COUNT (batch 220, #206):
    // the per-document owned adopted count, keyed by
    // nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 342 counts records with
    // `dom_dense != NONE_U32` AND `img_id != 0` — the
    // `<img>`-owned resources the host has adopted with an
    // identity — with NO failed term and NO nat/dec terms.
    // The count twin of `owned_id_both_image_count` op 339
    // (batch 217, #206) on the dims gate, exactly as
    // `id_image_count` op 243 (batch 121) twins
    // `id_natural_image_count` op 285 (batch 163) on the
    // charge and this count twins op 243 on the owner term
    // — the plain owned img_id-gated family count. This
    // count partitions op 243's owned slice with its
    // background complement on every stamp (pinned 0 fresh,
    // 1 at the owned adopted stamp, 2 with the owned record
    // itself stamp-failed at img 9, 2 with the background
    // record failed at img 0 — the owner gate drops it here
    // while op 306 still counts it and op 314 weighs it at
    // 24 — 2+1==3 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 324 counts it — 2 with the background
    // record adopted at img 0 and failed at img 77 — 2 at
    // every zero-dims stamp — the dims gate drops nothing
    // here while op 339 falls to 1 — 2 with the second
    // owned record stamp-failed at img 7 — 1 with that
    // record re-stamped failed at img_id 0 — the img_id
    // gate drops it here while op 309 still counts 2 — 1
    // in chrome with the failed owned record beside the
    // background record failed at img 5 — 1 in chrome with
    // the background record adopted not-failed at img 5).
    // Until op 342 a host auditing owned resources could
    // count the owned records at both dims with an identity
    // (op 339 — the same zero-dims stamps count 1 there
    // while counting 2 here), count the owned records with
    // no identity split (op 291 — the same img_id-0 stamp
    // counts 2 there while counting 1 here), count every
    // record with an identity (op 243 — the same
    // background-adopted stamps count 3 there while
    // counting 2 here), count the background records at
    // both dims (op 306 — the same bg dec_w-0 stamp falls
    // to 0 there while holding at 2 here), weigh the owned
    // records at both dims by natural bytes with an
    // identity (op 340 — the same stamps weigh 900 there
    // while counting 2 here), and read one record's raw
    // `img_id`/`dom_dense` words (ops 112/118 — the
    // per-record parents) yet never how many OWNED records
    // stand ADOPTED in the document without an
    // op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 342 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch220-count.py): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never counts
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // counts here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record counts here only
    // while its img_id stands, whatever its dims, failed
    // or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 342 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-341 keep exact semantics (op 341 keeps its
    // decoded bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 342 { return owned_id_image_count(eng); }
"""
h = h.replace(anchor2, new_disp)
hp.write_text(h)
print("fixgen 220 done")
