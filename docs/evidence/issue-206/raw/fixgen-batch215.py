#!/usr/bin/env python3
"""Append op337 (background img_id+both-gated NATURAL BYTES) to core.
Transposes the op336 blocks: lifecycle.goose fn after
background_id_both_image_count, and hokka.goose dispatch
after `if op == 336`. Returns 0; asserts anchors unique."""
import pathlib

ROOT = pathlib.Path.cwd()

# ---------------- lifecycle.goose ----------------
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn background_id_both_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID+BOTH-GATED NATURAL BYTES
// (RGBA8 per natural pixel): every record whose `dom_dense`
// is NONE_U32 (4294967295) — the parse-time owner word for
// CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each charging nat_w*nat_h*4, with
// NO failed term. The natural-bytes twin of
// `background_id_both_image_count` op 336 (batch 214, #206)
// on the charge, exactly as
// `background_both_natural_image_bytes` op 307 twins
// `background_both_image_count` op 306 (batch 184) on the
// charge and this sum twins op 307 on the img_id term — the
// natural-bytes twin of op 336. This sum twins
// `unfailed_background_id_both_natural_image_bytes` op 325
// (batch 203) on the failed gate and
// `failed_background_id_both_natural_image_bytes` op 331
// (batch 209) on the failed gate. This sum and op 325/op 331
// partition op 307's img_id slice — pinned equality of the
// partition on every stamp (0==0+0 fresh, 0==0+0 at the owned
// adopted stamp, 0==0+0 with the owned record itself
// stamp-failed at img 9, 0==0+0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 307 still weighs it at 36 and op 313 weighs it at 36 —
// 36==36+0 with the background record adopted not-failed at
// img 77 — 0==0+0 with the background record adopted
// not-failed at img 0 — the img_id gate drops it here while
// op 322 still weighs it at 36 — 36==0+36 with the background
// record failed at img 77 — 0==0+0 with the background record
// failed at img 0 again — 0==0+0 with the background record
// at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 0==0+0 at the
// owned zero-dims stamps — 0==0+0 with the second owned
// record stamp-failed at img 7 beside the surviving failed
// owned record — 72==0+72 in chrome with the background
// record failed at img 5 beside the failed owned record —
// 72==72+0 in chrome with the background record adopted
// not-failed at img 5).
// The img_id separation from op 307 (a background record
// restamped at img_id 0 drops here to 0 while op 307 holds
// at 36 — the img_id separation rides the background gate);
// the owner separation from op 328's unfailed owned
// img_id+both natural bytes (an unfailed owned adopted
// record weighs there at 800 while this sum stands at 0 at
// the owned stamps — the owner word drops it here and the
// img_id stamps on owned records move nothing here); the
// failed separation from op 325/op 331 (a background record
// restamped failed moves between op 325 and op 331 while
// this sum holds at 36 — pinned 36==36+0 at the adopted stamp
// and 36==0+36 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 295's
// background decoded-gated natural bytes (a background
// record restamped at dec_w 0 or dec_h 0 drops here to 0
// while op 295 holds — the dec separation rides the both
// gate); the nat terms separate it from op 301's background
// natural-gated natural bytes (a background record
// restamped at nat_w 0 or nat_h 0 drops here to 0 while
// op 301 holds — the nat separation); the charge separation
// from op 336's count on the same gate (the pinned stamps
// weigh 36 here while counting 1 there — the count/charge
// separation); this sum sits inside op 307 (every weighed
// record is a background both-gated record — pinned 36<=36
// at the background-adopted stamps, 0<=36 at the background
// img_id-0 stamps, 72<=72 in chrome).
fn background_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense == NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)
print("lifecycle.goose: op337 fn appended")

# ---------------- hokka.goose dispatch ----------------
hp = ROOT / "core/hokka.goose"
t = hp.read_text()
old336_tail = """    // Ops 0-335 keep exact semantics (op 335 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 336 { return background_id_both_image_count(eng); }
    0
}
"""
assert t.count(old336_tail) == 1, t.count(old336_tail)
new_tail = """    // Ops 0-336 keep exact semantics (op 336 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 336 { return background_id_both_image_count(eng); }
// Background-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 215, #206):
    // the per-document background adopted both-gated natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 337 sums nat_w*nat_h*4 over
    // records with `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The natural-bytes twin of
    // `background_id_both_image_count` op 336 (batch 214, #206)
    // on the charge, exactly as
    // `background_both_natural_image_bytes` op 307 twins
    // `background_both_image_count` op 306 (batch 184) on the
    // charge and this sum twins op 307 on the img_id term —
    // the natural-bytes twin of op 336. This sum twins op 325
    // and op 331 on the failed gate. This sum partitions
    // op 307's img_id slice with op 325 and op 331 on every
    // stamp (pinned 0==0+0 fresh, 0==0+0 at the owned adopted
    // stamp, 0==0+0 with the owned record itself stamp-failed
    // at img 9, 0==0+0 with the background record failed at
    // img 0 — the img_id gate drops it here while op 307 still
    // weighs it at 36 and op 313 weighs it at 36 — 36==36+0
    // with the background record adopted not-failed at img 77
    // — 0==0+0 with the background record adopted not-failed
    // at img 0 — the img_id gate drops it here while op 322
    // still weighs it at 36 — 36==0+36 with the background
    // record failed at img 77 — 0==0+0 with the background
    // record failed at img 0 again — 0==0+0 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 0==0+0 at the owned zero-dims stamps —
    // 0==0+0 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record —
    // 72==0+72 in chrome with the background record failed at
    // img 5 beside the failed owned record — 72==72+0 in
    // chrome with the background record adopted not-failed at
    // img 5).
    // Until op 337 a host auditing background resources
    // could weigh the unfailed background records at both
    // dims with an identity (op 325 — the same stamp weighs
    // 36 there while weighing 36 here at the adopted stamps),
    // weigh the failed background records at both dims with
    // an identity (op 331 — the same stamp weighs 36 there
    // while weighing 36 here at the failed stamps), weigh
    // the background records at both dims without the
    // img_id split (op 307 — the same stamp weighs 36 there
    // while weighing 0 here at the img_id-0 stamps), weigh
    // the owned records at both dims with an identity (op
    // 328 — the same stamps weigh 0 here), count the
    // background records at both dims with an identity
    // (op 336 — the same stamps count 1 here while weighing
    // 36), and read one record's raw
    // `nat_w`/`nat_h`/`img_id`/`dom_dense` words (ops
    // 113/114/112/118 — the per-record parents) yet never how
    // many NATURAL BYTES the BACKGROUND records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/113/114/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 337 sums nat_w*nat_h*4 over the records
    // whose `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch215.py): a fresh background record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), an owned record never weighs here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never weighs here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record weighs here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 337 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-336 keep exact semantics (op 336 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 337 { return background_id_both_natural_image_bytes(eng); }
    0
}
"""
t = t.replace(old336_tail, new_tail, 1)
hp.write_text(t)
print("hokka.goose: op337 dispatch appended")
print("done")
