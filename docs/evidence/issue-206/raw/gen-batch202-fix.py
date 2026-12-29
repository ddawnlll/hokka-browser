#!/usr/bin/env python3
"""Batch202 fix: insert unfailed_background_id_both_image_count (op 324)
into lifecycle.goose after unfailed_background_both_decoded_image_bytes, and
the op-324 dispatch block into hokka.goose after op 323. Mirrors op321/277."""
import pathlib

# ---- lifecycle.goose ----
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
old_tail = """fn unfailed_background_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(old_tail) == 1, s.count(old_tail)
new_fn = old_tail + """// Unfailed background-image IMG_ID+BOTH-GATED COUNT: every
// record whose host decode stamp did not fail (`failed == 0`,
// the word op 117 reports) AND whose `dom_dense` is NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS background-image
// resources, which no `<img>` node owns) — AND which carries a
// nonzero `img_id` (the identity word op 112 reports) — AND
// whose natural AND decoded dims are ALL nonzero (`nat_w != 0`
// AND `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0`, the words
// ops 113/114/115/116 report). The count twin of
// `unfailed_background_both_image_count` op 321 (batch 199,
// #206) on the img_id term — the first owner x img_id cell on
// the both gate (no owner-and-img_id op exists before this
// one; op 321 counts without the img_id term and
// `unfailed_id_nat_dec_image_count` op 277 (batch 155) counts
// with the img_id term but without the owner gate). This count
// twins op 277 on the owner gate. This count and the unfailed
// owned img_id+both-gated scan partition op 277 itself —
// pinned equality of the partition on every stamp (0+0==0
// fresh, 0+1==1 at the owned stamps, 1+1==2 with the background
// record adopted not-failed at img 77, 0+1==1 with the
// background record adopted not-failed at img 0 — the img_id
// gate drops it here while op 321 still counts it — 1+0==1 in
// chrome with the background record adopted not-failed at
// img 5). The img_id separation from op 321 (a background
// record restamped at img_id 0 drops here to 0 while op 321
// holds at 1 — the img_id separation); the owner separation
// from op 277 (an unfailed owned adopted record counts there
// at 1 while this count stands at 0 at the owned stamps — the
// owner word drops it here and the img_id stamps on owned
// records move nothing here); the failed separation from
// op 312's failed background both-gated count (a failed
// background record counts there at 1 while this count stands
// at 0 — the failed word drops it here); the dec terms
// separate it from op 294's background decoded-gated count (a
// background record restamped at dec_w 0 or dec_h 0 drops here
// to 0 while op 294's count holds — the dec separation rides
// the both gate); the nat terms separate it from op 300's
// background natural-gated count (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while op
// 300's count holds — the nat separation); the count sits
// inside op 321 (every counted record is an unfailed
// background both-gated record — pinned 1<=1 at the
// background-adopted stamp, 0<=1 at the img_id-0 stamp).
fn unfailed_background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
s = s.replace(old_tail, new_fn)
p.write_text(s)
print("lifecycle.goose: op324 fn inserted")

# ---- hokka.goose ----
p = pathlib.Path("core/hokka.goose")
s = p.read_text()
old_dispatch = """    if op == 323 { return unfailed_background_both_decoded_image_bytes(eng); }
    0
}
"""
assert s.count(old_dispatch) == 1, s.count(old_dispatch)
new_dispatch = """    if op == 323 { return unfailed_background_both_decoded_image_bytes(eng); }
// Unfailed background-image IMG_ID+BOTH-GATED COUNT (batch 202, #206):
    // the per-document unfailed ownerless adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 324 counts records with
    // `failed == 0` AND `dom_dense == NONE_U32` AND
    // `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
    // `dec_w != 0` AND `dec_h != 0` — the unfailed CSS
    // background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node,
    // behind the both gate, that the host has adopted with an
    // identity — the count twin of
    // `unfailed_background_both_image_count` op 321 (batch 199,
    // #206) on the img_id term — the first owner x img_id cell
    // on the both gate. This count twins
    // `unfailed_id_nat_dec_image_count` op 277 (batch 155) on
    // the owner gate. This count and the unfailed owned
    // img_id+both-gated scan partition op 277 on every stamp
    // (pinned 0+0==0 fresh, 0+1==1 at the owned stamps, 1+1==2
    // with the background record adopted not-failed at img 77,
    // 0+1==1 with the background record adopted not-failed at
    // img 0 — the img_id gate drops it here while op 321 still
    // counts it — 1+0==1 in chrome with the background record
    // adopted not-failed at img 5).
    // Until op 324 a host auditing live background resources
    // could count the unfailed ownerless records at both dims
    // (op 321 — the same stamps count 1 there while counting 0
    // here at the img_id-0 stamp), count the unfailed adopted
    // records at both dims (op 277 — the same stamps count 1
    // there while counting 0 here at the owned stamps), count
    // the failed ownerless records at both dims (op 312),
    // count every record at both dims (op 253), weigh the
    // unfailed ownerless records at both dims by decoded bytes
    // (op 323), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many UNFAILED
    // ownerless records stand ADOPTED AT BOTH DIMS in the
    // document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 324 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, whose `img_id` word op 112
    // reports as nonzero, and whose nat/dec words ops
    // 113/114/115/116 report as nonzero; values probe-verified,
    // probe-batch202.c/.log): a fresh background record counts
    // 0 here (page 0 / chrome 0 at load, behind zero dims), a
    // failed background record never counts here (the failed
    // gate — pinned at the background-failed stamp below), and
    // an adopted background record counts here only while its
    // unfailed stamp AND its nonzero img_id both stand (the
    // failed and img_id separations pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 324 in the stamped document only when the restamped
    // record stands unfailed, ownerless, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-323 keep exact semantics (op 323 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 324 { return unfailed_background_id_both_image_count(eng); }
    0
}
"""
s = s.replace(old_dispatch, new_dispatch)
p.write_text(s)
print("hokka.goose: op324 dispatch inserted")
