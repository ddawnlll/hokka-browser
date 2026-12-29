#!/usr/bin/env python3
"""Batch201 fix: insert unfailed_background_both_decoded_image_bytes (op 323)
into lifecycle.goose after unfailed_background_both_natural_image_bytes, and
the op-323 dispatch block into hokka.goose after op 322. Mirrors op322/320."""
import pathlib

# ---- lifecycle.goose ----
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
old_tail = """fn unfailed_background_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(old_tail) == 1, s.count(old_tail)
new_fn = old_tail + """// Unfailed background-image BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each charging dec_w*dec_h*4. The decoded-bytes
// twin of `unfailed_background_both_natural_image_bytes`
// op 322 (batch 200, #206) on the charge, exactly as
// `failed_background_both_decoded_image_bytes` op 314
// (batch 192, #206) twins `failed_background_both_natural_image_bytes`
// op 313 on the charge and this sum twins op 314 on the failed
// word — the unfailed-background twin of op 308. This sum
// twins `unfailed_owned_both_decoded_image_bytes` op 320
// (batch 198) on the owner gate. This sum and op 314
// partition op 308 itself — pinned equality of the
// partition on every stamp (0+24==24 with the background
// record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
// 24+0==24 with the background record adopted not-failed at
// img 77, 8+0==8 in chrome with the background record
// adopted not-failed at nat 6x3 dec 2x1) — and this sum and
// op 320 partition op 263 itself (pinned 0+160==160 at the
// background-failed stamp, 24+160==184 at the
// background-adopted stamp, 8+0==8 in chrome). The failed
// separation from op 308 (a failed background record weighs
// there at 24 while this sum stands at 0 — the failed word
// drops it here); the owner separation from op 320 (an
// unfailed owned record weighs there at 160 while this sum
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 302's background natural-gated
// decoded bytes (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 302 holds at 24 — the dec
// separation rides the both gate); the nat terms separate it
// from op 296's background decoded-gated decoded bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 296 holds at 24 — the nat separation);
// the charge separation from op 322's natural bytes on the
// same gate (the pinned stamps weigh 24 here while weighing
// 36 there — the count/charge separation); the ownerless
// gate separates it from op 263's ungated unfailed decoded
// charge (the pinned stamps weigh 24 here while weighing
// 184 there at the background-adopted stamp — the gate
// separation); the failed gate separates it from op 314's
// failed-background decoded charge (the pinned stamps weigh
// 24 here while weighing 0 there at the adopted stamp, and
// 0 here while weighing 24 there at the failed stamp — the
// failed separation).
fn unfailed_background_both_decoded_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(old_tail, new_fn)
p.write_text(s)
print("lifecycle.goose: op323 fn inserted")

# ---- hokka.goose ----
p = pathlib.Path("core/hokka.goose")
s = p.read_text()
old_dispatch = """    if op == 322 { return unfailed_background_both_natural_image_bytes(eng); }
    0
}
"""
assert s.count(old_dispatch) == 1, s.count(old_dispatch)
new_dispatch = """    if op == 322 { return unfailed_background_both_natural_image_bytes(eng); }
// Unfailed background-image BOTH-GATED DECODED BYTES (batch 201, #206):
    // the per-document unfailed ownerless decoded bytes at
    // both dims, keyed by nothing (arg1/arg2/arg_bytes unused
    // — the op-92/op-190 precedent). Op 323 sums dec_w*dec_h*4
    // over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate weighed by
    // decoded pixels — NO img_id term: the decoded-bytes
    // twin of `unfailed_background_both_natural_image_bytes`
    // op 322 (batch 200, #206) on the charge, exactly as
    // `failed_background_both_decoded_image_bytes` op 314
    // (batch 192) twins `failed_background_both_natural_image_bytes`
    // op 313 on the charge and this sum twins op 314 on the
    // failed word — the unfailed-background twin of op 308.
    // This sum twins `unfailed_owned_both_decoded_image_bytes`
    // op 320 (batch 198) on the owner gate. This sum and op
    // 314 partition op 308 on every stamp (pinned 0+24==24
    // with the background record itself stamp-failed at
    // img_id 0 nat 9x1 dec 2x3, 24+0==24 with the background
    // record adopted not-failed at img 77, 8+0==8 in chrome
    // with the background record adopted not-failed at nat
    // 6x3 dec 2x1), and this sum and op 320 partition op 263
    // on every stamp (pinned 0+160==160 at the
    // background-failed stamp, 24+160==184 at the
    // background-adopted stamp, 8+0==8 in chrome).
    // Until op 323 a host auditing live background resources
    // could weigh the ownerless records at both dims by
    // decoded bytes (op 308 — the same stamps weigh 24 there
    // while weighing 0 here at the background-failed stamp),
    // weigh the failed ownerless records at both dims by
    // decoded bytes (op 314 — the same stamps weigh 24 there
    // while weighing 0 here), weigh the unfailed owned
    // records at both dims by decoded bytes (op 320 — the
    // same stamps weigh 160 there while weighing 0 here at
    // the owned stamps, and weigh 160 there while weighing
    // 24 here at the background-adopted stamp), weigh the
    // unfailed records at both dims by decoded bytes (op 263
    // — the same stamps weigh 160 there while weighing 0
    // here at the background-failed stamp), weigh the failed
    // records (op 234), weigh the unfailed ownerless records
    // at both dims by natural bytes (op 322), and read one
    // record's raw `failed`/`dom_dense` words (ops 117/118 —
    // the per-record parents) yet never how many DECODED
    // BYTES the UNFAILED ownerless records stand AT BOTH
    // DIMS in the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 323 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch201.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 323 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-322 keep exact semantics (op 322 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 323 { return unfailed_background_both_decoded_image_bytes(eng); }
    0
}
"""
s = s.replace(old_dispatch, new_dispatch)
p.write_text(s)
print("hokka.goose: op323 dispatch inserted")
