#!/usr/bin/env python3
"""Batch212 fix: add failed_owned_id_both_natural_image_bytes (lifecycle)
and op 334 dispatch (hokka.goose). Mirrors op331 (bg nat) transposed on
the owner gate and op333 (owned count) on the charge."""
import pathlib

lf = pathlib.Path("core/lifecycle.goose")
s = lf.read_text()
anchor = """fn failed_owned_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}"""
assert s.count(anchor) == 1
new_fn = anchor + """
// Failed owned-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose host decode
// stamp failed (`failed != 0`, the word op 117 reports) AND
// whose `dom_dense` is NOT NONE_U32 (4294967295) — the
// parse-time owner word for `<img>`-owned records
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background resources, which no `<img>` node
// owns) — AND which carries a nonzero `img_id` (the identity
// word op 112 reports) — AND whose natural AND decoded dims
// are ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND
// `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4. The
// natural-bytes twin of `failed_owned_id_both_image_count`
// op 333 (batch 211, #206) on the charge, exactly as
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209, #206) twins `failed_background_id_both_image_
// count` op 330 (batch 208, #206) on the charge, continuing
// the failed owned img_id+both family on the both gate
// (count op 333 / natural op 334 / decoded follows; the
// failed mirror of the unfailed owned family 327/328/329).
// This sum twins `failed_id_nat_dec_natural_image_bytes`
// op 228 (batch 107) on the owner gate and
// `unfailed_owned_id_both_natural_image_bytes` op 328
// (batch 206) on the failed gate. This sum twins op 331 on
// the owner gate. This sum and op 331 partition op 228
// itself — pinned equality of the partition on every stamp
// (0+0==0 fresh, 0+0==0 at the owned adopted stamp,
// 100+0==100 with the owned record itself stamp-failed at
// img 9, 100+0==100 with the background record failed at
// img 0 — the owner gate holds it out here while op 331
// still holds at 0 and op 313 weighs it at 36 — 100+0==100
// with the background record adopted not-failed at img 77
// — the owner gate holds it out here while op 325 weighs
// it at 36 — 100+0==100 with the background record adopted
// not-failed at img 0 — 100+36==136 with the background
// record failed at img 77 — 100+0==100 with the background
// record failed at img 0 again — 900+0==900 with the second
// owned record stamp-failed at img 7 beside the surviving
// failed owned record — 100+0==100 with that record
// re-stamped failed at img_id 0 — the img_id gate drops it
// here while op 316 still weighs 900 — 64+72==136 in chrome
// with the background record failed at img 5 beside the
// failed owned record — 64+0==64 in chrome with the
// background record adopted not-failed at img 5).
// The img_id separation from op 316 (an owned record
// restamped failed at img_id 0 drops here to 100 while
// op 316 holds at 900 — the img_id separation rides the
// owned gate); the owner separation from op 331 (a failed
// background adopted record weighs there at 36 while this
// sum stands at 100 pinned beside it at the
// background-failed stamp — the owner word drops it here
// and the img_id stamps on background records move nothing
// here); the failed separation from op 328's unfailed
// owned img_id+both natural bytes (an unfailed owned
// adopted record weighs there at 800 while this sum stands
// at 100 from the surviving failed owned record at the
// restored stamps — the failed word drops the unfailed
// record here); the dec terms separate it from op 304's
// owned natural-gated natural bytes (an owned record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 304 holds — the dec separation rides the both gate);
// the nat terms separate it from op 310's owned
// decoded-gated natural bytes (an owned record restamped
// at nat_w 0 or nat_h 0 drops here to 0 while op 310 holds
// — the nat separation); the charge separation from op
// 333's count on the same gate (the pinned stamps weigh
// 100 here while counting 1 there — the count/charge
// separation); this sum sits inside op 316 (every weighed
// record is a failed owned both-gated record — pinned
// 100<=100 at the owned-failed stamps, 900<=900 at the
// second-failed-owned stamp, 100<=900 at the owned
// img_id-0 stamp, 0<=0 at the owned zero-dims stamps,
// 64<=64 in chrome).
fn failed_owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed != 0 && im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}"""
lf.write_text(s.replace(anchor, new_fn))
print("lifecycle ok")

hk = pathlib.Path("core/hokka.goose")
t = hk.read_text()
old_tail = """    // Ops 0-332 keep exact semantics (op 332 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 333 { return failed_owned_id_both_image_count(eng); }
    0
}"""
assert t.count(old_tail) == 1, t.count(old_tail)
new_tail = """    // Ops 0-333 keep exact semantics (op 333 keeps its count —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 333 { return failed_owned_id_both_image_count(eng); }
// Failed owned-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 212, #206):
    // the per-document failed owned adopted both-gated
    // natural bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 334 sums
    // nat_w*nat_h*4 over records with `failed != 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity, weighed by natural bytes — the
    // natural-bytes twin of
    // `failed_owned_id_both_image_count` op 333 (batch 211,
    // #206) on the charge, exactly as
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209) twins
    // `failed_background_id_both_image_count` op 330
    // (batch 208) on the charge, continuing the failed owned
    // img_id+both family on the both gate (count op 333 /
    // natural op 334 / decoded follows; the failed mirror of
    // the unfailed owned family 327/328/329). This sum twins
    // `failed_id_nat_dec_natural_image_bytes` op 228
    // (batch 107, #206) on the owner gate and
    // `unfailed_owned_id_both_natural_image_bytes` op 328
    // (batch 206) on the failed gate. This sum twins op 331
    // on the owner gate. This sum and op 331 partition
    // op 228 on every stamp (pinned 0+0==0 fresh, 0+0==0 at
    // the owned adopted stamp, 100+0==100 with the owned
    // record itself stamp-failed at img 9, 100+0==100 with
    // the background record failed at img 0 — the owner
    // gate holds it out here while op 331 still holds at 0
    // and op 313 weighs it at 36 — 100+0==100 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 325 weighs it
    // at 36 — 100+0==100 with the background record adopted
    // not-failed at img 0 — 100+36==136 with the background
    // record failed at img 77 — 100+0==100 with the
    // background record failed at img 0 again — 900+0==900
    // with the second owned record stamp-failed at img 7
    // beside the surviving failed owned record — 100+0==100
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 316 still weighs
    // 900 — 64+72==136 in chrome with the background record
    // failed at img 5 beside the failed owned record —
    // 64+0==64 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 334 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // with an identity (op 333 — the same stamp counts 1
    // there while weighing 100 here), weigh the failed
    // owned records at both dims by natural bytes (op 316
    // — the same stamp weighs 900 there while weighing 100
    // here at the img_id-0 stamp), weigh the failed
    // background records at both dims with an identity by
    // natural bytes (op 331), weigh the failed adopted
    // records at both dims by natural bytes without the
    // owner split (op 228 — the same stamps weigh 100 there
    // while weighing 0 here at the owned adopted stamp),
    // weigh the unfailed owned records at both dims with an
    // identity by natural bytes (op 328), and read one
    // record's raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many NATURAL BYTES the FAILED OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 334 sums nat_w*nat_h*4 over the
    // records whose `failed` word op 117 reports as nonzero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch212.py): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero dims), an
    // unfailed owned record never weighs here (the failed
    // gate — pinned at the owned adopted stamps below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and a failed
    // owned record weighs here only while its failed stamp
    // AND its nonzero img_id both stand.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 334 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-333 keep exact semantics (op 333 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 334 { return failed_owned_id_both_natural_image_bytes(eng); }
    0
}"""
hk.write_text(t.replace(old_tail, new_tail))
print("hokka.goose ok")
