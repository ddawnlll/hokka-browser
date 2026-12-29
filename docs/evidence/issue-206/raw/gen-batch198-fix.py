#!/usr/bin/env python3
"""Batch198 fix: insert unfailed_owned_both_decoded_image_bytes (op 320)
into lifecycle.goose after unfailed_owned_both_natural_image_bytes, and
the op-320 dispatch block into hokka.goose after op 319. Mirrors op317/319."""
import pathlib

# ---- lifecycle.goose ----
p = pathlib.Path("core/lifecycle.goose")
s = p.read_text()
old_tail = """fn unfailed_owned_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.dom_dense != NONE_U32 && im.nat_w != 0 && im.nat_h != 0 &&
           im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
new_fn = old_tail + """// Unfailed owned-image BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose host decode stamp did
// not fail (`failed == 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND whose natural AND decoded dims are ALL
// nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report)
// — NO img_id term, each charging dec_w*dec_h*4. The
// decoded-bytes twin of `unfailed_owned_both_natural_image_bytes`
// op 319 (batch 197, #206) on the charge, exactly as
// `failed_owned_both_decoded_image_bytes` op 317 (batch
// 195, #206) twins `failed_owned_both_natural_image_bytes`
// op 316 on the charge and this sum twins op 317 on the failed
// word — the unfailed-owned twin of op 311. This sum and
// op 317 partition op 311 itself — pinned equality of the
// partition on every stamp (160+84==244 with the owned
// record itself stamp-failed at img_id 9 nat 5x5 dec 3x7,
// 0+84==84 with the unfailed owned record re-stamped
// failed at dec_w 0 — the dec gate drops it there —
// 0+48==48 in chrome with the owned record stamp-failed at
// dec 2x6) — and this sum and the unfailed-ownerless
// records at both dims (summed by op-113/114/115/116/117/118
// scan in the judge) partition op 263 itself (pinned
// 160+0==160 at the owned-failed stamp, 160+24==184 at the
// background-adopted stamp, 0+8==8 in chrome). The failed
// separation from op 311 (a failed owned record weighs
// there at 84 while this sum stands at 160 — the failed
// word drops it here); the owned separation from op 263's
// ungated unfailed charge (an unfailed ownerless record
// weighs there at 24 with the adopted background record
// while this sum stands at 160 — the owner word drops it
// here and the img_id stamps move nothing here); the dec
// terms separate it from op 304's ungated-logic owned
// natural bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 0 while the surviving owned record
// still weighs there — the dec separation rides the both
// gate); the nat terms separate it from op 319's unfailed
// owned natural charge on the nat gate (an owned record
// restamped at nat_w 0 or nat_h 0 drops here to 0 — the nat
// separation); the charge separation from op 319's natural
// bytes on the same gate (the pinned stamps weigh 160 here
// while weighing 800 there — the count/charge separation);
// the failed gate separates it from op 317's failed-owned
// charge (the pinned stamps weigh 160 here while weighing
// 84 there at the owned-failed stamp, and 0 here while
// weighing 48 there in chrome — the failed separation).
fn unfailed_owned_both_decoded_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(old_tail, new_fn, 1)
p.write_text(s)
print("lifecycle ok")

# ---- hokka.goose dispatch ----
q = pathlib.Path("core/hokka.goose")
t = q.read_text()
old_disp = """    if op == 319 { return unfailed_owned_both_natural_image_bytes(eng); }
    0
}
"""
new_disp = """    if op == 319 { return unfailed_owned_both_natural_image_bytes(eng); }
// Unfailed owned-image BOTH-GATED DECODED BYTES (batch 198, #206):
    // the per-document unfailed owned decoded bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 320 sums dec_w*dec_h*4 over
    // records with `failed == 0` AND `dom_dense != NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed owned records behind the
    // both gate weighed by decoded pixels — NO img_id term:
    // the decoded-bytes twin of
    // `unfailed_owned_both_natural_image_bytes` op 319 on the
    // charge, exactly as `failed_owned_both_decoded_image_bytes`
    // op 317 twins `failed_owned_both_natural_image_bytes`
    // op 316 on the charge and this sum twins op 317 on the
    // failed word — the unfailed-owned twin of op 311. This
    // sum and op 317 partition op 311 on every stamp (pinned
    // 160+84==244 with the owned record itself stamp-failed
    // at img_id 9 nat 5x5 dec 3x7, 0+84==84 with the unfailed
    // owned record re-stamped failed at dec_w 0 — the dec
    // gate drops it there — 0+48==48 in chrome with the owned
    // record stamp-failed), and this sum and the unfailed
    // ownerless records at both dims partition op 263 on
    // every stamp (pinned 160+0==160 at the owned-failed
    // stamp, 160+24==184 at the background-adopted stamp,
    // 0+8==8 in chrome).
    // Until op 320 a host auditing live element resources
    // could weigh the owned records at both dims by decoded
    // bytes (op 311 — the same stamps weigh 244 there while
    // weighing 160 here at the owned-failed stamp), weigh
    // the failed owned records at both dims by decoded bytes
    // (op 317 — the same stamps weigh 84 there), weigh the
    // unfailed records at both dims by decoded bytes (op 263
    // — the same stamps weigh 184 there while weighing 160
    // here at the background-adopted stamp), weigh the failed
    // records (op 234), weigh every record at both dims by
    // decoded bytes (op 255), weigh the unfailed owned
    // records at both dims by natural bytes (op 319), and
    // read one record's raw `failed`/`dom_dense` words (ops
    // 117/118 — the per-record parents) yet never how many
    // DECODED BYTES the UNFAILED owned records stand AT BOTH
    // DIMS in the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 320 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch198.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims), a failed owned record never weighs here
    // (the failed gate — pinned at the owned-failed stamp
    // below), and an adopted owned record weighs here only
    // while its unfailed stamp stands (the failed separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 320 in the stamped document only when the restamped
    // record stands unfailed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-319 keep exact semantics (op 319 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 320 { return unfailed_owned_both_decoded_image_bytes(eng); }
    0
}
"""
assert t.count(old_disp) == 1, t.count(old_disp)
t = t.replace(old_disp, new_disp, 1)
q.write_text(t)
print("hokka ok")
