#!/usr/bin/env python3
"""Apply batch210 fix: failed_background_id_both_decoded_image_bytes (op332)
in core/lifecycle.goose + dispatch in core/hokka.goose. Mirrors op331 style.
Figures from probe-batch210.log (0 MISMATCH): partition pred+failed-owned-dec-scan==op229;
sits inside op314; pred=24 page at bg-failed-img77 / 8 chrome at bg-failed-img5, else 0."""
import pathlib
ROOT = pathlib.Path.cwd()

# --- lifecycle.goose: insert new fn after failed_background_id_both_natural_image_bytes ---
lp = ROOT / "core/lifecycle.goose"
ls = lp.read_text()
anchor_fn = """fn failed_background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert ls.count(anchor_fn) == 1, ls.count(anchor_fn)
new_fn = anchor_fn + """// Failed background-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` IS NONE_U32 (4294967295) — the
// parse-time owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of `failed_background_id_both_image_
// count` op 330 (batch 208, #206) on the charge and of
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209, #206) on the charge, exactly as
// `failed_background_both_decoded_image_bytes` op 314
// (batch 192, #206) twins `failed_background_both_image_
// count` op 312 (batch 190) on the charge, completing the
// failed background img_id+both family on the both gate
// (count op 330 / natural op 331 / decoded op 332; the
// failed mirror of the unfailed background family
// 324/325/326). This sum twins `failed_id_nat_dec_decoded_
// image_bytes` op 229 (batch 107) on the owner gate and
// `unfailed_background_id_both_decoded_image_bytes` op 326
// (batch 204) on the failed gate. This sum and the failed
// owned img_id+both-gated decoded scan partition op 229
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+84==84 with the failed owned record at
// img 9, 24+84==108 with the background record failed at
// img 77, 0+84==84 with the background record failed at
// img 0 — the img_id gate drops it here while op 314 still
// weighs it at 24 — 0+84==84 with the background record
// adopted not-failed at img 77 — the failed gate drops it
// here while op 326 weighs it at 24 — 8+48==56 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 0+48==48 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 314 (a background record
// restamped failed at img_id 0 drops here to 0 while
// op 314 holds at 24 — the img_id separation); the owner
// separation from op 229 (a failed owned adopted record
// weighs there at 84 while this sum stands at 0 at the
// owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 326's unfailed background
// img_id+both decoded bytes (an unfailed background adopted
// record weighs there at 24 while this sum stands at 0 —
// the failed word drops it here); the dec terms separate
// it from op 294's background decoded-gated count (a
// background record restamped failed at dec_w 0 or dec_h 0
// drops here to 0 while op 294's count holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 300's background natural-gated count (a
// background record restamped failed at nat_w 0 or nat_h 0
// drops here to 0 while op 300's count holds — the nat
// separation); the charge separation from op 330's count
// and op 331's natural charge on the same gate (the pinned
// stamps count 1 there while weighing 36 there and
// weighing 24 here — the count/charge separation); this
// sum sits inside op 314 (every weighed record is a failed
// background both-gated record — pinned 24<=24 at the
// background-failed stamp, 0<=24 at the img_id-0 stamp,
// 8<=8 in chrome at the bg-failed stamp).
fn failed_background_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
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
ls = ls.replace(anchor_fn, new_fn)
lp.write_text(ls)
print("lifecycle.goose: op332 fn inserted")

# --- hokka.goose: dispatch after op331 ---
hp = ROOT / "core/hokka.goose"
hs = hp.read_text()
anchor = "    if op == 331 { return failed_background_id_both_natural_image_bytes(eng); }\n    0\n}\n"
assert hs.count(anchor) == 1, hs.count(anchor)
dispatch = """    if op == 331 { return failed_background_id_both_natural_image_bytes(eng); }
// Failed background-image IMG_ID+BOTH-GATED DECODED BYTES (batch 210, #206):
    // the per-document failed background adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 332 sums
    // dec_w*dec_h*4 over records with `failed != 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed CSS background-image
    // resources behind the both gate that the host has
    // adopted with an identity, weighed by decoded bytes —
    // the decoded-bytes twin of
    // `failed_background_id_both_image_count` op 330
    // (batch 208, #206) on the charge and of
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209, #206) on the charge, exactly as
    // `failed_background_both_decoded_image_bytes` op 314
    // (batch 192) twins `failed_background_both_image_count`
    // op 312 (batch 190) on the charge, completing the
    // failed background img_id+both family on the both
    // gate (count op 330 / natural op 331 / decoded op 332;
    // the failed mirror of the unfailed background family
    // 324/325/326). This sum twins
    // `failed_id_nat_dec_decoded_image_bytes` op 229
    // (batch 107, #206) on the owner gate and
    // `unfailed_background_id_both_decoded_image_bytes`
    // op 326 (batch 204, #206) on the failed gate. This sum
    // and the failed owned img_id+both-gated decoded scan
    // partition op 229 on every stamp (pinned 0+0==0 fresh,
    // 0+84==84 at the owned stamps, 24+84==108 with the
    // background record failed at img 77, 0+84==84 with
    // the background record failed at img 0 — the img_id
    // gate drops it here while op 314 still weighs it at
    // 24 — 0+84==84 with the background record adopted
    // not-failed at img 77 — the failed gate drops it here
    // while op 326 weighs it at 24 — 8+48==56 in chrome
    // with the background record failed at img 5 beside the
    // failed owned record — 0+48==48 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 332 a host auditing failed background
    // resources could count the failed background records
    // at both dims with an identity (op 330 — the same
    // stamp counts 1 there while weighing 24 here), weigh
    // the failed background records at both dims with an
    // identity by natural bytes (op 331 — the same stamp
    // weighs 36 there while weighing 24 here), weigh the
    // failed background records at both dims by decoded
    // bytes (op 314 — the same stamp weighs 24 there while
    // weighing 0 here at the img_id-0 stamp), weigh the
    // failed adopted records at both dims by decoded bytes
    // (op 229 — the same stamps weigh 84 there while
    // weighing 0 here at the owned stamps), weigh the
    // unfailed background adopted records at both dims by
    // decoded bytes (op 326), weigh the unfailed background
    // records at both dims by decoded bytes (op 323), weigh
    // the unfailed owned adopted records at both dims by
    // decoded bytes (op 329), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many DECODED
    // BYTES the FAILED background records stand at ADOPTED
    // AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 332 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense`
    // word op 118 reports as NONE_U32, whose `img_id` word
    // op 112 reports as nonzero, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch210.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), an unfailed background
    // record never weighs here (the failed gate — pinned
    // at the background-adopted stamps below), an owned
    // record never weighs here (the owner gate — pinned at
    // the owned stamps below), and a failed background
    // record weighs here only while its failed stamp AND
    // its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 332 in the stamped document only when the
    // restamped record stands failed, background, adopted,
    // and at both dims; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index,
    // never NONE_U32) and only an explicit reload
    // re-registers the background records in that document.
    // Ops 0-331 keep exact semantics (op 331 keeps its
    // natural charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 332 { return failed_background_id_both_decoded_image_bytes(eng); }
    0
}
"""
hs = hs.replace(anchor, dispatch)
hp.write_text(hs)
print("hokka.goose: op332 dispatch inserted")
