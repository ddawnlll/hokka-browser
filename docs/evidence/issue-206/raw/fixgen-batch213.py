#!/usr/bin/env python3
"""Append op335 (failed owned img_id+both decoded bytes) to core.
Transposes the op334 blocks: lifecycle.goose fn after
failed_owned_id_both_natural_image_bytes, and hokka.goose dispatch
after `if op == 334`. Returns 0; asserts anchors unique."""
import pathlib

ROOT = pathlib.Path.cwd()

# ---------------- lifecycle.goose ----------------
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Failed owned-image IMG_ID+BOTH-GATED DECODED BYTES
// (RGBA8 per decoded pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging dec_w*dec_h*4. The
// decoded-bytes twin of `failed_owned_id_both_natural_image_
// bytes` op 334 (batch 212, #206) on the charge, exactly as
// `failed_background_id_both_decoded_image_bytes` op 332
// (batch 210, #206) twins `failed_background_id_both_
// natural_image_bytes` op 331 (batch 209, #206) on the
// charge, completing the failed owned img_id+both family
// on the both gate (count op 333 / natural op 334 / decoded
// op 335; the failed mirror of the unfailed owned family
// 327/328/329). This sum twins
// `failed_id_nat_dec_decoded_image_bytes` op 229
// (batch 107) on the owner gate and
// `unfailed_owned_id_both_decoded_image_bytes` op 329
// (batch 207) on the failed gate. This sum twins op 332 on
// the owner gate. This sum and op 332 partition op 229
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp,
// 84+0==84 with the owned record itself stamp-failed at
// img 9, 84+0==84 with the background record failed at
// img 0 — the owner gate holds it out here while op 332
// still holds at 0 and op 314 weighs it at 24 — 84+0==84
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 326 weighs
// it at 24 — 84+0==84 with the background record adopted
// not-failed at img 0 — 84+24==108 with the background
// record failed at img 77 — 84+0==84 with the background
// record failed at img 0 again — 244+0==244 with the second
// owned record stamp-failed at img 7 beside the surviving
// failed owned record — 84+0==84 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 317 still weighs 244 — 48+8==56 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 48+0==48 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 317 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 317 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 332 (a failed
// background adopted record weighs there at 24 while this
// sum stands at 84 pinned beside it at the
// background-failed stamp — the owner word drops it here
// and the img_id stamps on background records move nothing
// here); the failed separation from op 329's unfailed
// owned img_id+both decoded bytes (an unfailed owned
// adopted record weighs there at 160 while this sum stands
// at 84 from the surviving failed owned record at the
// restored stamps — the failed word drops the unfailed
// record here); the dec terms separate it from op 311's
// owned natural-gated decoded bytes (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 311 holds — the dec separation rides the both gate);
// the nat terms separate it from op 303's owned
// decoded-gated decoded bytes (an owned record restamped
// at nat_w 0 or nat_h 0 drops here to 0 while op 303 holds
// — the nat separation); the charge separation from op
// 334's natural bytes on the same gate (the pinned stamps
// weigh 84 here while weighing 100 there — the
// natural/decoded charge separation); this sum sits
// inside op 317 (every weighed record is a failed owned
// both-gated record — pinned 84<=84 at the owned-failed
// stamps, 244<=244 at the second-failed-owned stamp,
// 84<=244 at the owned img_id-0 stamp, 0<=0 at the owned
// zero-dims stamps, 48<=48 in chrome).
fn failed_owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)
print("lifecycle.goose: op335 fn appended")

# ---------------- hokka.goose dispatch ----------------
hp = ROOT / "core/hokka.goose"
t = hp.read_text()
old334_tail = """    // Ops 0-333 keep exact semantics (op 333 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 334 { return failed_owned_id_both_natural_image_bytes(eng); }
    0
}
"""
assert t.count(old334_tail) == 1, t.count(old334_tail)
new_tail = """    // Ops 0-334 keep exact semantics (op 334 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 334 { return failed_owned_id_both_natural_image_bytes(eng); }
// Failed owned-image IMG_ID+BOTH-GATED DECODED BYTES (batch 213, #206):
    // the per-document failed owned adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 335 sums
    // dec_w*dec_h*4 over records with `failed != 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity, weighed by decoded bytes — the
    // decoded-bytes twin of
    // `failed_owned_id_both_natural_image_bytes` op 334
    // (batch 212, #206) on the charge, exactly as
    // `failed_background_id_both_decoded_image_bytes`
    // op 332 (batch 210) twins
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209) on the charge, completing the failed
    // owned img_id+both family on the both gate (count op 333 /
    // natural op 334 / decoded op 335; the failed mirror of
    // the unfailed owned family 327/328/329). This sum twins
    // `failed_id_nat_dec_decoded_image_bytes` op 229
    // (batch 107, #206) on the owner gate and
    // `unfailed_owned_id_both_decoded_image_bytes` op 329
    // (batch 207) on the failed gate. This sum twins op 332
    // on the owner gate. This sum and op 332 partition
    // op 229 on every stamp (pinned 0+0==0 fresh, 0+0==0 at
    // the owned adopted stamp, 84+0==84 with the owned
    // record itself stamp-failed at img 9, 84+0==84 with
    // the background record failed at img 0 — the owner
    // gate holds it out here while op 332 still holds at 0
    // and op 314 weighs it at 24 — 84+0==84 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 326 weighs
    // it at 24 — 84+0==84 with the background record adopted
    // not-failed at img 0 — 84+24==108 with the background
    // record failed at img 77 — 84+0==84 with the
    // background record failed at img 0 again — 244+0==244
    // with the second owned record stamp-failed at img 7
    // beside the surviving failed owned record — 84+0==84
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 317 still weighs
    // 244 — 48+8==56 in chrome with the background record
    // failed at img 5 beside the failed owned record —
    // 48+0==48 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 335 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // with an identity (op 333 — the same stamp counts 1
    // there while weighing 84 here), weigh the failed
    // owned records at both dims by natural bytes with an
    // identity (op 334 — the same stamp weighs 100 there
    // while weighing 84 here), weigh the failed owned
    // records at both dims by decoded bytes (op 317 — the
    // same stamp weighs 244 there while weighing 84 here
    // at the img_id-0 stamp), weigh the failed background
    // records at both dims with an identity by decoded
    // bytes (op 332), weigh the failed adopted records at
    // both dims by decoded bytes without the owner split
    // (op 229 — the same stamps weigh 84 there while
    // weighing 0 here at the owned adopted stamp), weigh
    // the unfailed owned records at both dims with an
    // identity by decoded bytes (op 329), and read one
    // record's raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many DECODED BYTES the FAILED OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 335 sums dec_w*dec_h*4 over the
    // records whose `failed` word op 117 reports as nonzero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch213.py): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero dims), an
    // unfailed owned record never weighs here (the failed
    // gate — pinned at the owned adopted stamps below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and a failed
    // owned record weighs here only while its failed stamp
    // AND its nonzero img_id both stand.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 335 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-334 keep exact semantics (op 334 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 335 { return failed_owned_id_both_decoded_image_bytes(eng); }
    0
}
"""
t = t.replace(old334_tail, new_tail, 1)
hp.write_text(t)
print("hokka.goose: op335 dispatch appended")
print("done")
