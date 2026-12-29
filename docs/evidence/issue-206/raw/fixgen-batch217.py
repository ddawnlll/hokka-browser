#!/usr/bin/env python3
"""Append op339 to core. Transposes op336 blocks (background_id_both_image_count):
lifecycle fn after background_id_both_decoded_image_bytes, hokka dispatch after
`if op == 338`. Owner gate flips (dom_dense != NONE_U32); partition parents
327/333; inside parent op309. NO failed term; count charge."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID+BOTH-GATED COUNT: every record whose
// `dom_dense` is NOT NONE_U32 (4294967295) — the parse-time
// owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1, with NO failed
// term. The plain-count twin of
// `unfailed_owned_id_both_image_count` op 327 (batch 205,
// #206) on the failed gate and of
// `failed_owned_id_both_image_count` op 333 (batch 211,
// #206) on the failed gate, exactly as
// `owned_both_image_count` op 309 (batch 187) twins
// `unfailed_owned_both_image_count` op 318 (batch 196) and
// `failed_owned_both_image_count` op 315 (batch 193) on the
// failed gate, opening the plain owned img_id+both family
// on the both gate (count op 339; natural and decoded
// charges follow; the owned mirror of the plain background
// family 336/337/338). This count and op 327/op 333
// partition op 309's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 1==1+0 at the
// owned adopted stamp, 2==1+1 with the owned record itself
// stamp-failed at img 9, 2==1+1 with the background record
// failed at img 0 — the owner gate drops it here while
// op 330 still holds at 0 and op 312 counts it — 2==1+1
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 324 counts
// 1 — 2==1+1 with the background record adopted
// not-failed at img 0 — 2==1+1 with the background record
// failed at img 77 — 2==1+1 with the background record
// failed at img 0 again — 2==1+1 with the background
// record at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 —
// 1==0+1 at the owned zero-dims stamps beside the surviving
// failed owned record — 2==1+1 at the owned restored
// stamps — 2==0+2 with the second owned record
// stamp-failed at img 7 — 1==0+1 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 309 still counts 2 — 1==0+1 in chrome with
// the failed owned record beside the background record
// failed at img 5 — 1==0+1 in chrome with the background
// record adopted not-failed at img 5).
// The img_id separation from op 309 (an owned record
// restamped failed at img_id 0 drops here to 1 while
// op 309 holds at 2 — the img_id separation rides the
// owned gate); the owner separation from op 336's plain
// background img_id+both count (a background adopted
// record counts there at 1 while this count stands at 2
// from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 327/op 333
// (an owned record restamped failed moves between op 327
// and op 333 while this count holds at 2 — pinned 1==1+0
// at the adopted stamp and 2==1+1 at the failed stamp —
// the failed word drops nothing here); the dec terms
// separate it from op 297's owned decoded-gated count (an
// owned record restamped at dec_w 0 or dec_h 0 drops here
// to 1 while op 297 holds — the dec separation rides the
// both gate); the nat terms separate it from op 303's
// owned natural-gated count (an owned record restamped at
// nat_w 0 or nat_h 0 drops here to 1 while op 303 holds —
// the nat separation); this count sits inside op 309
// (every counted record is an owned both-gated record —
// pinned 1<=1 at the owned-adopted stamp, 2<=2 at the
// owned-failed stamps, 1<=2 at the owned img_id-0 stamp,
// 0<=0 at the fresh stamps, 1<=1 in chrome).
fn owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
lp.write_text(s.replace(anchor, new_fn))

hp = ROOT / "core/hokka.goose"
h = hp.read_text()
anchor2 = "    if op == 338 { return background_id_both_decoded_image_bytes(eng); }\n"
assert h.count(anchor2) == 1, h.count(anchor2)
# update the ledger line above op338 dispatch ("Ops 0-337 keep...") to 0-338 keeping its decoded charge
old_ledger = """    // Ops 0-337 keep exact semantics (op 337 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 338 { return background_id_both_decoded_image_bytes(eng); }
"""
assert h.count(old_ledger) == 1, h.count(old_ledger)
new_block = """    // Ops 0-338 keep exact semantics (op 338 keeps its decoded
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 338 { return background_id_both_decoded_image_bytes(eng); }
// Owned-image IMG_ID+BOTH-GATED COUNT (batch 217, #206):
    // the per-document owned adopted both-gated count,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 339 counts records with
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the `<img>`-owned resources behind the
    // both gate that the host has adopted with an identity
    // — with NO failed term. The plain-count twin of
    // `unfailed_owned_id_both_image_count` op 327 (batch
    // 205, #206) on the failed gate and of
    // `failed_owned_id_both_image_count` op 333 (batch
    // 211, #206) on the failed gate, exactly as
    // `owned_both_image_count` op 309 (batch 187) twins
    // `unfailed_owned_both_image_count` op 318 (batch 196)
    // and `failed_owned_both_image_count` op 315 (batch
    // 193) on the failed gate, opening the plain owned
    // img_id+both family on the both gate (count op 339;
    // natural and decoded charges follow; the owned mirror
    // of the plain background family 336/337/338). This
    // count twins op 327 and op 333 on the failed gate.
    // This count partitions op 309's img_id slice with op
    // 327 and op 333 on every stamp (pinned 0==0+0 fresh,
    // 1==1+0 at the owned adopted stamp, 2==1+1 with the
    // owned record itself stamp-failed at img 9, 2==1+1
    // with the background record failed at img 0 — the
    // owner gate drops it here while op 330 still holds at
    // 0 and op 312 counts it — 2==1+1 with the background
    // record adopted not-failed at img 77 — the owner gate
    // holds it out here while op 324 counts 1 — 2==1+1 with
    // the background record adopted not-failed at img 0 —
    // 2==1+1 with the background record failed at img 77 —
    // 2==1+1 with the background record failed at img 0
    // again — 2==1+1 with the background record at dec_w 0
    // / dec_h 0 / nat_w 0 / nat_h 0 — 1==0+1 at the owned
    // zero-dims stamps beside the surviving failed owned
    // record — 2==1+1 at the owned restored stamps —
    // 2==0+2 with the second owned record stamp-failed at
    // img 7 — 1==0+1 with that record re-stamped failed at
    // img_id 0 — the img_id gate drops it here while op
    // 309 still counts 2 — 1==0+1 in chrome with the failed
    // owned record beside the background record failed at
    // img 5 — 1==0+1 in chrome with the background record
    // adopted not-failed at img 5).
    // Until op 339 a host auditing owned resources could
    // count the unfailed owned records at both dims with
    // an identity (op 327 — the same stamps count 1 there
    // while counting 1 here at the adopted stamps), count
    // the failed owned records at both dims with an
    // identity (op 333 — the same stamps count 1 there
    // while the plain count holds at 2 at the failed-owned
    // stamps), count the owned records at both dims
    // without the img_id split (op 309 — the same stamp
    // counts 2 there while counting 1 here at the
    // img_id-0 stamp), count the background records at
    // both dims with an identity (op 336 — the same stamps
    // count 0 here), and read one record's raw
    // `img_id`/`dom_dense` words (ops 112/118 — the
    // per-record parents) yet never how many OWNED records
    // stand at ADOPTED AT BOTH DIMS in the document without
    // an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 339 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32,
    // whose `img_id` word op 112 reports as nonzero, and
    // whose nat/dec words ops 113/114/115/116 report as
    // nonzero; values derived from probe-batch211.c/.log
    // per-record words, derive-batch217-count.py): a fresh
    // owned record counts 0 here (page 0 / chrome 0 at load,
    // behind zero dims), a background record never counts
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // counts here (the img_id gate — pinned at the
    // img_id-0 stamp below), and an owned record counts
    // here only while its img_id AND both dims all stand,
    // failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 339 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-338 keep exact semantics (op 338 keeps its
    // decoded bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 339 { return owned_id_both_image_count(eng); }
"""
h = h.replace(old_ledger, new_block)
hp.write_text(h)
print("op339 appended; lifecycle fn:", "fn owned_id_both_image_count" in lp.read_text(),
      "; dispatch:", "if op == 339" in hp.read_text())
