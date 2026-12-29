#!/usr/bin/env python3
"""Batch200 fix: insert unfailed_background_both_natural_image_bytes (op 322)
into lifecycle.goose after unfailed_background_both_image_count, and the
op-322 dispatch block into hokka.goose after op 321. Mirrors op321/319."""
import pathlib

# ---- lifecycle.goose ----
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
old_tail = """fn unfailed_background_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense == NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(old_tail) == 1, s.count(old_tail)
new_fn = old_tail + """// Unfailed background-image BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp did not fail (`failed == 0`, the word op 117 reports)
// AND whose `dom_dense` is NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each charging nat_w*nat_h*4. The natural-bytes
// twin of `unfailed_background_both_image_count` op 321
// (batch 199, #206) on the charge, exactly as
// `failed_background_both_natural_image_bytes` op 313
// (batch 191, #206) twins `failed_background_both_image_count`
// op 312 on the charge and this sum twins op 313 on the failed
// word — the unfailed-background twin of op 307. This sum and
// op 313 partition op 307 itself — pinned equality of the
// partition on every stamp (0+36==36 with the background record
// itself stamp-failed at img_id 0 nat 9x1 dec 2x3, 36+0==36
// with the background record adopted not-failed at img 77,
// 72+0==72 in chrome with the background record adopted
// not-failed at nat 6x3 dec 2x1) — and this sum and op 319
// partition op 262 itself (pinned 0+800==800 at the
// background-failed stamp, 36+800==836 at the
// background-adopted stamp, 72+0==72 in chrome). The failed
// separation from op 307 (a failed background record weighs
// there at 36 while this sum stands at 0 — the failed word
// drops it here); the owner separation from op 319 (an
// unfailed owned record weighs there at 800 while this sum
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 301's background natural-gated
// natural bytes (a background record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while op 301 holds at 36 — the dec
// separation rides the both gate); the nat terms separate it
// from op 295's background decoded-gated natural bytes (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 295 holds at 24 — the nat separation);
// the charge separation from op 321's count on the same gate
// (the pinned stamps weigh 36 here while counting 1 there —
// the count/charge separation); the ownerless gate separates
// it from op 262's ungated unfailed natural charge (the
// pinned stamps weigh 36 here while weighing 836 there at
// the background-adopted stamp — the gate separation); the
// failed gate separates it from op 313's failed-background
// natural charge (the pinned stamps weigh 36 here while
// weighing 0 there at the adopted stamp, and 0 here while
// weighing 36 there at the failed stamp — the failed
// separation).
fn unfailed_background_both_natural_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(old_tail, new_fn)
p.write_text(s)
print("lifecycle.goose: op322 fn inserted")

# ---- hokka.goose ----
p = pathlib.Path("core/hokka.goose")
s = p.read_text()
old_dispatch = "    if op == 321 { return unfailed_background_both_image_count(eng); }\n"
assert s.count(old_dispatch) == 1, s.count(old_dispatch)
new_dispatch = old_dispatch + """// Unfailed background-image BOTH-GATED NATURAL BYTES (batch 200, #206):
    // the per-document unfailed ownerless natural bytes at
    // both dims, keyed by nothing (arg1/arg2/arg_bytes unused
    // — the op-92/op-190 precedent). Op 322 sums nat_w*nat_h*4
    // over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate weighed by
    // natural pixels — NO img_id term: the
    // unfailed-background natural-bytes twin of
    // `background_both_natural_image_bytes` op 307 on the
    // failed word, exactly as
    // `failed_background_both_natural_image_bytes` op 313
    // twins op 307 on the failed word and this sum twins
    // `unfailed_owned_both_natural_image_bytes` op 319 on the
    // owner gate — the unfailed-background twin of op 307.
    // This sum and op 313 partition op 307 on every stamp
    // (pinned 0+36==36 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 36+0==36 with
    // the background record adopted not-failed at img 77,
    // 72+0==72 in chrome with the background record adopted
    // not-failed at nat 6x3 dec 2x1), and this sum and op 319
    // partition op 262 on every stamp (pinned 0+800==800 at
    // the background-failed stamp, 36+800==836 at the
    // background-adopted stamp, 72+0==72 in chrome).
    // Until op 322 a host auditing live background resources
    // could weigh the ownerless records at both dims by
    // natural bytes (op 307 — the same stamps weigh 36 there
    // while weighing 0 here at the background-failed stamp),
    // weigh the failed ownerless records at both dims by
    // natural bytes (op 313 — the same stamps weigh 36 there
    // while weighing 0 here), weigh the unfailed owned
    // records at both dims by natural bytes (op 319 — the
    // same stamps weigh 800 there while weighing 0 here at
    // the owned stamps, and weigh 800 there while weighing
    // 36 here at the background-adopted stamp), weigh the
    // unfailed records at both dims by natural bytes (op 262
    // — the same stamps weigh 800 there while weighing 0
    // here at the background-failed stamp), weigh the failed
    // records (op 233), count the unfailed ownerless records
    // at both dims (op 321), and read one record's raw
    // `failed`/`dom_dense` words (ops 117/118 — the
    // per-record parents) yet never how many NATURAL BYTES
    // the UNFAILED ownerless records stand AT BOTH DIMS in
    // the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 322 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch200.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 322 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-321 keep exact semantics (op 321 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 322 { return unfailed_background_both_natural_image_bytes(eng); }
"""
s = s.replace(old_dispatch, new_dispatch)
p.write_text(s)
print("hokka.goose: op322 dispatch inserted")
