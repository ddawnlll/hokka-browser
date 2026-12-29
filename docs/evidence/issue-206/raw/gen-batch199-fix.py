#!/usr/bin/env python3
"""Batch199 fix: insert unfailed_background_both_image_count (op 321)
into lifecycle.goose after unfailed_owned_both_decoded_image_bytes, and
the op-321 dispatch block into hokka.goose after op 320. Mirrors op318/320."""
import pathlib

# ---- lifecycle.goose ----
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
old_tail = """fn unfailed_owned_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(old_tail) == 1, s.count(old_tail)
new_fn = old_tail + """// Unfailed background-image BOTH-GATED COUNT: every record
// whose host decode stamp did not fail (`failed == 0`, the
// word op 117 reports) AND whose `dom_dense` is NONE_U32
// (4294967295) — the parse-time owner word for CSS
// background-image resources (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns) —
// AND whose natural AND decoded dims are ALL nonzero
// (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
// `dec_h != 0`, the words ops 113/114/115/116 report) — NO
// img_id term, each counting 1. The unfailed-background
// count twin of `background_both_image_count` op 306
// (batch 184, #206) on the failed word, exactly as
// `failed_background_both_image_count` op 312 (batch 190)
// twins op 306 on the failed word and this count twins
// `unfailed_owned_both_image_count` op 318 (batch 196) on
// the owner gate — the unfailed-background twin of op 306.
// This count and op 312 partition op 306 itself — pinned
// equality of the partition on every stamp (0+1==1 with the
// background record itself stamp-failed at img_id 0 nat 9x1
// dec 2x3, 1+0==1 with the background record adopted
// not-failed at img 77, 1+0==1 in chrome with the background
// record adopted not-failed at nat 6x3 dec 2x1) — and this
// count and op 318 partition op 261 itself (pinned 0+1==1
// at the background-failed stamp, 1+1==2 at the
// background-adopted stamp, 1+0==1 in chrome). The failed
// separation from op 306 (a failed background record counts
// there at 1 while this count stands at 0 — the failed word
// drops it here); the owner separation from op 318 (an
// unfailed owned record counts there at 1 while this count
// stands at 0 at the owned stamps — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 300's background natural-gated
// count (a background record restamped at dec_w 0 or dec_h 0
// drops here to 0 while op 300 holds at 1 — the dec
// separation rides the both gate); the nat terms separate
// it from op 294's background decoded-gated count (a
// background record restamped at nat_w 0 or nat_h 0 drops
// here to 0 while op 294 holds at 1 — the nat separation);
// the count separation from op 307's natural charge on the
// same gate (the pinned stamps count 1 here while weighing
// 36 there — the count/charge separation); the ownerless
// gate separates it from op 261's ungated unfailed count
// (the pinned stamps count 1 here while counting 2 there at
// the background-adopted stamp — the gate separation); the
// failed gate separates it from op 312's failed-background
// count (the pinned stamps count 1 here while counting 0
// there at the adopted stamp, and 0 here while counting 1
// there at the failed stamp — the failed separation).
fn unfailed_background_both_image_count(eng: Engine&) -> u64 {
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
s = s.replace(old_tail, new_fn, 1)
p.write_text(s)
print("lifecycle ok")

# ---- hokka.goose ----
p = pathlib.Path("core/hokka.goose")
s = p.read_text()
anchor = "    if op == 320 { return unfailed_owned_both_decoded_image_bytes(eng); }\n    0\n}\n"
assert s.count(anchor) == 1, s.count(anchor)
block = """    if op == 320 { return unfailed_owned_both_decoded_image_bytes(eng); }
// Unfailed background-image BOTH-GATED COUNT (batch 199, #206):
    // the per-document unfailed ownerless count at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 321 counts records with
    // `failed == 0` AND `dom_dense == NONE_U32` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed CSS background-image
    // resources `css_compute_styles` (core/css.goose)
    // registers with no owning `<img>` node, behind the both
    // gate — NO img_id term: the unfailed-background count
    // twin of `background_both_image_count` op 306 on the
    // failed word, exactly as
    // `failed_background_both_image_count` op 312 twins
    // op 306 on the failed word and this count twins
    // `unfailed_owned_both_image_count` op 318 on the owner
    // gate — the unfailed-background twin of op 306. This
    // count and op 312 partition op 306 on every stamp
    // (pinned 0+1==1 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 1+0==1 with
    // the background record adopted not-failed at img 77,
    // 1+0==1 in chrome with the background record adopted
    // not-failed at nat 6x3 dec 2x1), and this count and op
    // 318 partition op 261 on every stamp (pinned 0+1==1 at
    // the background-failed stamp, 1+1==2 at the
    // background-adopted stamp, 1+0==1 in chrome).
    // Until op 321 a host auditing live background resources
    // could count the ownerless records at both dims (op 306
    // — the same stamps count 1 there while counting 0 here
    // at the background-failed stamp), count the failed
    // ownerless records at both dims (op 312 — the same
    // stamps count 1 there while counting 0 here), count the
    // unfailed owned records at both dims (op 318 — the same
    // stamps count 1 there while counting 0 here at the
    // owned stamps, and count 1 there while counting 1 here
    // at the background-adopted stamp), count the unfailed
    // records at both dims (op 261 — the same stamps count 1
    // there while counting 0 here at the background-failed
    // stamp), count the failed records (op 211), and read
    // one record's raw `failed`/`dom_dense` words (ops
    // 117/118 — the per-record parents) yet never how many
    // UNFAILED ownerless records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 321 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch199.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never counts here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record counts here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 321 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-320 keep exact semantics (op 320 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 321 { return unfailed_background_both_image_count(eng); }
    0
}
"""
s = s.replace(anchor, block, 1)
p.write_text(s)
print("hokka ok")
