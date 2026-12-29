#!/usr/bin/env python3
"""Apply batch211 fix: failed_owned_id_both_image_count (op333)
in core/lifecycle.goose + dispatch in core/hokka.goose. Mirrors op330 style
(owner gate transposed to owned). Figures from probe-batch211.log
(0 MISMATCH): partition pred+op330==op227; sits inside op315;
pred=1 page at owned-failed stamps, 2 at second-failed-owned stamp,
1 chrome at owned-failed stamp, else 0."""
import pathlib
ROOT = pathlib.Path.cwd()

# --- lifecycle.goose: insert new fn after failed_background_id_both_decoded_image_bytes ---
lp = ROOT / "core/lifecycle.goose"
ls = lp.read_text()
anchor_fn = """fn failed_background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert ls.count(anchor_fn) == 1, ls.count(anchor_fn)
new_fn = anchor_fn + """// Failed owned-image IMG_ID+BOTH-GATED COUNT: every record
// whose host decode stamp failed (`failed != 0`, the word
// op 117 reports) AND whose `dom_dense` is NOT NONE_U32
// (4294967295) — the parse-time owner word for `<img>`-owned
// records (`css_compute_styles` in core/css.goose stamps
// NONE_U32 only on CSS background resources, which no
// `<img>` node owns) — AND which carries a nonzero `img_id`
// (the identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1. The count twin
// of `failed_owned_both_image_count` op 315 (batch 193,
// #206) on the img_id term, exactly as
// `failed_background_id_both_image_count` op 330 (batch 208,
// #206) twins `failed_background_both_image_count` op 312
// (batch 190, #206) on the img_id term and this count twins
// op 330 on the owner gate — opening the failed owned
// img_id+both family on the both gate (count op 333, then
// natural and decoded charges; the failed mirror of the
// unfailed owned family 327/328/329). This count twins
// `failed_id_nat_dec_image_count` op 227 (batch 106) on the
// owner gate and `unfailed_owned_id_both_image_count` op 327
// (batch 205) on the failed gate. This count and op 330
// partition op 227 itself — pinned equality on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp, 1+0==1
// with the owned record itself stamp-failed at img 9, 1+0==1
// with the background record failed at img 0 — the owner
// gate holds it out here while op 330 still holds at 0 and
// op 312 counts it — 1+0==1 with the background record
// adopted not-failed at img 77 — the owner gate holds it out
// here while op 324 counts it — 1+0==1 with the background
// record adopted not-failed at img 0 — 1+1==2 with the
// background record failed at img 77 — 1+0==1 with the
// background record failed at img 0 again — 2+0==2 with the
// second owned record stamp-failed at img 7 beside the
// surviving failed owned record — 1+0==1 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 315 still counts 2 — 1+1==2 in chrome with
// the background record failed at img 5 beside the failed
// owned record — 1+0==1 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 315 (an owned record
// restamped failed at img_id 0 drops here to 1 while op 315
// holds at 2 — the img_id separation rides the owned gate);
// the owner separation from op 330 (a failed background
// adopted record counts there at 1 while this count stands
// at 1 pinned beside it at the background-failed stamp —
// the owner word drops it here and the img_id stamps on
// background records move nothing here); the failed
// separation from op 327's unfailed owned img_id+both count
// (an unfailed owned adopted record counts there at 1 while
// this count stands at 1 from the surviving failed owned
// record at the restored stamps — the failed word drops the
// unfailed record here); the dec terms separate it from op
// 303's owned natural-gated count (an owned record restamped
// at dec_w 0 or dec_h 0 drops here to 0 while the
// natural-gated parent holds — the dec separation rides the
// both gate); the nat terms separate it from op 297's owned
// decoded-gated count (an owned record restamped at nat_w 0
// or nat_h 0 drops here to 0 while the decoded-gated parent
// holds — the nat separation); this count sits inside op
// 315 (every counted record is a failed owned both-gated
// record — pinned 1<=1 at the owned-failed stamps, 2<=2 at
// the second-failed-owned stamp, 1<=2 at the owned img_id-0
// stamp, 0<=0 at the owned zero-dims stamps, 1<=1 in chrome).
fn failed_owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
ls = ls.replace(anchor_fn, new_fn)
lp.write_text(ls)
print("lifecycle.goose patched")

# --- hokka.goose: insert dispatch after op 332 line ---
hp = ROOT / "core/hokka.goose"
hs = hp.read_text()
# The stale "Ops 0-331 keep exact semantics (op 331 keeps its natural charge" ledger
# line belongs to the op332 block; update it in the same commit (it would otherwise
# misstate the new maximum). It appears exactly once.
stale = "    // Ops 0-331 keep exact semantics (op 331 keeps its\n    // natural charge — pinned, with the legacy ledger)."
assert hs.count(stale) == 1, hs.count(stale)
hs = hs.replace(stale, "    // Ops 0-332 keep exact semantics (op 332 keeps its\n    // decoded charge — pinned, with the legacy ledger).")
anchor = "    if op == 332 { return failed_background_id_both_decoded_image_bytes(eng); }\n    0\n}"
assert hs.count(anchor) == 1, hs.count(anchor)
dispatch = """    if op == 332 { return failed_background_id_both_decoded_image_bytes(eng); }
// Failed owned-image IMG_ID+BOTH-GATED COUNT (batch 211, #206):
    // the per-document failed owned adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 333 counts records
    // with `failed != 0` AND `dom_dense != NONE_U32` AND
    // `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
    // `dec_w != 0` AND `dec_h != 0` — the failed `<img>`-owned
    // resources behind the both gate that the host has
    // adopted with an identity, each counting 1 — the count
    // twin of `failed_owned_both_image_count` op 315
    // (batch 193, #206) on the img_id term, exactly as
    // `failed_background_id_both_image_count` op 330
    // (batch 208, #206) twins `failed_background_both_image_
    // count` op 312 (batch 190, #206) on the img_id term and
    // this count twins op 330 on the owner gate — opening
    // the failed owned img_id+both family on the both gate
    // (count op 333, then natural and decoded charges; the
    // failed mirror of the unfailed owned family 327/328/329).
    // This count twins `failed_id_nat_dec_image_count` op 227
    // (batch 106, #206) on the owner gate and
    // `unfailed_owned_id_both_image_count` op 327 (batch 205,
    // #206) on the failed gate. This count and op 330
    // partition op 227 on every stamp (pinned 0+0==0 fresh,
    // 0+0==0 at the owned adopted stamp, 1+0==1 with the owned
    // record itself stamp-failed at img 9, 1+0==1 with the
    // background record failed at img 0 — the owner gate
    // holds it out here while op 330 still holds at 0 and op
    // 312 counts it — 1+0==1 with the background record
    // adopted not-failed at img 77 — the owner gate holds it
    // out here while op 324 counts it — 1+0==1 with the
    // background record adopted not-failed at img 0 — 1+1==2
    // with the background record failed at img 77 — 1+0==1
    // with the background record failed at img 0 again —
    // 2+0==2 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record — 1+0==1
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 315 still counts 2 —
    // 1+1==2 in chrome with the background record failed at
    // img 5 beside the failed owned record — 1+0==1 in chrome
    // with the background record adopted not-failed at img 5).
    // Until op 333 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // without an identity (op 315 — the same stamp counts 2
    // there while counting 1 here at the img_id-0 stamp),
    // count the failed background records at both dims with
    // an identity (op 330), count the failed adopted records
    // at both dims without the owner split (op 227 — the same
    // stamps count 1 there while counting 0 here at the owned
    // adopted stamp), count the unfailed owned records at
    // both dims with an identity (op 327), count the unfailed
    // owned records at both dims (op 318), count the failed
    // background records at both dims with an identity by
    // decoded bytes (op 332), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many FAILED OWNED
    // records stand at ADOPTED AT BOTH DIMS in the document
    // without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 333 counts the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, whose `img_id` word op
    // 112 reports as nonzero, and whose nat/dec words ops
    // 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch211.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero dims), an unfailed owned record never counts here
    // (the failed gate — pinned at the owned adopted stamps
    // below), a background record never counts here (the
    // owner gate — pinned at the background stamps below),
    // and a failed owned record counts here only while its
    // failed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 333 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118 answering
    // 0 at the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in that
    // document.
    // Ops 0-332 keep exact semantics (op 332 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 333 { return failed_owned_id_both_image_count(eng); }
    0
}"""
hs = hs.replace(anchor, dispatch)
hp.write_text(hs)
print("hokka.goose patched")
