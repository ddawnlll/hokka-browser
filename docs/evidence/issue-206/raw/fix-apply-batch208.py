#!/usr/bin/env python3
"""Apply batch208 fix: failed_background_id_both_image_count (op330) in
core/lifecycle.goose + dispatch in core/hokka.goose. Mirrors op329 style.
Figures from probe-batch208.log (0 MISMATCH): partition pred+failed-owned-scan==op227;
sits inside op312; pred=1 only at bg-failed-img77 (page)/bg-failed-img5 (chrome)."""
import pathlib
ROOT = pathlib.Path.cwd()

# --- lifecycle.goose: insert new fn after unfailed_owned_id_both_decoded fn ---
lp = ROOT / "core/lifecycle.goose"
ls = lp.read_text()
anchor_fn = """fn unfailed_owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert ls.count(anchor_fn) == 1, ls.count(anchor_fn)
new_fn = anchor_fn + """// Failed background-image IMG_ID+BOTH-GATED COUNT: every record
// whose host decode stamp failed (`failed != 0`, the word
// op 117 reports) AND whose `dom_dense` IS NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background
// resources, which no `<img>` node owns) — AND which carries
// a nonzero `img_id` (the identity word op 112 reports) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) —
// each counting 1. The count twin of
// `failed_background_both_image_count` op 312 (batch 190,
// #206) on the img_id term, opening the failed background
// img_id+both family on the both gate. This count twins
// `failed_id_nat_dec_image_count` op 227 (batch 106) on
// the owner gate and `unfailed_background_id_both_image_
// count` op 324 (batch 202) on the failed gate. This count
// twins op 324 on the failed gate. This count and the
// failed owned img_id+both-gated scan partition op 227
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+1==1 at the owned stamps, 1+1==2 with
// the background record failed at img 77, 0+1==1 with the
// background record failed at img 0 — the img_id gate
// drops it here while op 312 still counts it — 0+1==1
// with the background record adopted not-failed at img 77
// — the failed gate drops it here while op 324 counts it —
// 0+1==1 in chrome with the failed owned record and the
// background record adopted not-failed at img 5).
// The img_id separation from op 312 (a background record
// restamped failed at img_id 0 drops here to 0 while
// op 312 holds at 1 — the img_id separation); the owner
// separation from op 227 (a failed owned adopted record
// counts there at 1 while this count stands at 0 at the
// owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 324's unfailed background
// img_id+both count (an unfailed background adopted record
// counts there at 1 while this count stands at 0 — the
// failed word drops it here); the dec terms separate it
// from op 294's background decoded-gated count (a
// background record restamped failed at dec_w 0 or dec_h 0
// drops here to 0 while op 294's count holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 300's background natural-gated count (a
// background record restamped failed at nat_w 0 or nat_h 0
// drops here to 0 while op 300's count holds — the nat
// separation); this count sits inside op 312 (every
// counted record is a failed background both-gated record
// — pinned 1<=1 at the background-failed stamp, 0<=1 at
// the img_id-0 stamp).
fn failed_background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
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

# --- hokka.goose: insert dispatch after op329 line ---
hp = ROOT / "core/hokka.goose"
hs = hp.read_text()
anchor_op = "    if op == 329 { return unfailed_owned_id_both_decoded_image_bytes(eng); }\n    0\n}"
assert hs.count(anchor_op) == 1, hs.count(anchor_op)
new_op = """    if op == 329 { return unfailed_owned_id_both_decoded_image_bytes(eng); }
// Failed background-image IMG_ID+BOTH-GATED COUNT (batch 208, #206):
    // the per-document failed background adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 330 counts
    // records with `failed != 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed CSS background-image
    // resources behind the both gate that the host has
    // adopted with an identity — the count twin of
    // `failed_background_both_image_count` op 312
    // (batch 190, #206) on the img_id term, opening the
    // failed background img_id+both family on the both
    // gate (count op 330, then natural and decoded charges;
    // the failed mirror of the unfailed background family
    // 324/325/326). This count twins
    // `failed_id_nat_dec_image_count` op 227 (batch 106,
    // #206) on the owner gate and
    // `unfailed_background_id_both_image_count` op 324
    // (batch 202) on the failed gate. This count and the
    // failed owned img_id+both-gated scan partition op 227
    // on every stamp (pinned 0+0==0 fresh, 0+1==1 at the
    // owned stamps, 1+1==2 with the background record
    // failed at img 77, 0+1==1 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 312 still counts it — 0+1==1 with the
    // background record adopted not-failed at img 77 — the
    // failed gate drops it here while op 324 counts it —
    // 0+1==1 in chrome with the failed owned record and
    // the background record adopted not-failed at img 5).
    // Until op 330 a host auditing failed background
    // resources could count the failed background records
    // at both dims (op 312 — the same stamp counts 1 there
    // while counting 0 here at the img_id-0 stamp), count
    // the failed adopted records at both dims (op 227 —
    // the same stamps count 1 there while counting 0 here
    // at the owned stamps), count the unfailed background
    // adopted records at both dims (op 324), count the
    // unfailed background records at both dims (op 321),
    // weigh the unfailed owned adopted records at both
    // dims by decoded bytes (op 329), and read one record's
    // raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many FAILED background records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 330 counts the records whose
    // `failed` word op 117 reports as nonzero, whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch208.c/.log): a
    // fresh background record counts 0 here (page 0 /
    // chrome 0 at load, behind zero dims), an unfailed
    // background record never counts here (the failed
    // gate — pinned at the background-adopted stamps
    // below), an owned record never counts here (the
    // owner gate — pinned at the owned stamps below), and
    // a failed background record counts here only while
    // its failed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 330 in the stamped document only when the
    // restamped record stands failed, background, adopted,
    // and at both dims; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index,
    // never NONE_U32) and only an explicit reload
    // re-registers the background records in that document.
    // Ops 0-329 keep exact semantics (op 329 keeps its
    // decoded charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 330 { return failed_background_id_both_image_count(eng); }
    0
}"""
hs = hs.replace(anchor_op, new_op)
hp.write_text(hs)
print("hokka.goose patched")
print("op330 refs:", hs.count("op == 330"), ls.count("fn failed_background_id_both_image_count"))
