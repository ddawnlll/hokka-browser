#!/usr/bin/env python3
"""Append op336 (background img_id+both-gated COUNT) to core.
Transposes the op335 blocks: lifecycle.goose fn after
failed_owned_id_both_decoded_image_bytes, and hokka.goose dispatch
after `if op == 335`. Returns 0; asserts anchors unique."""
import pathlib

ROOT = pathlib.Path.cwd()

# ---------------- lifecycle.goose ----------------
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn failed_owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Background-image IMG_ID+BOTH-GATED COUNT: every record
// whose `dom_dense` is NONE_U32 (4294967295) — the parse-time
// owner word for CSS background-image resources
// (`css_compute_styles` in core/css.goose stamps NONE_U32
// only on CSS background-image resources, which no `<img>`
// node owns) — AND which carries a nonzero `img_id` (the
// identity word op 112 reports) — AND whose natural AND
// decoded dims are ALL nonzero (`nat_w != 0` AND `nat_h != 0`
// AND `dec_w != 0` AND `dec_h != 0`, the words ops
// 113/114/115/116 report) — each counting 1, with NO failed
// term. The plain-count twin of
// `unfailed_background_id_both_image_count` op 324 (batch 202,
// #206) on the failed gate and of
// `failed_background_id_both_image_count` op 330 (batch 208)
// on the failed gate, exactly as
// `background_both_image_count` op 306 (batch 184) twins
// `unfailed_background_both_image_count` op 321 (batch 199)
// and `failed_background_both_image_count` op 312 on the
// failed gate, opening the plain background img_id+both
// family on the both gate (count op 336; natural and decoded
// charges follow). This count and op 324/op 330 partition
// op 306's img_id slice — pinned equality of the partition
// on every stamp (0==0+0 fresh, 0==0+0 at the owned adopted
// stamp, 0==0+0 with the owned record itself stamp-failed
// at img 9, 0==0+0 with the background record failed at
// img 0 — the img_id gate drops it here while op 306 still
// counts it and op 312 counts it — 1==1+0 with the background
// record adopted not-failed at img 77 — 0==0+0 with the
// background record adopted not-failed at img 0 — the img_id
// gate drops it here while op 323 still weighs it — 1==0+1
// with the background record failed at img 77 — 0==0+0 with
// the background record failed at img 0 again — 0==0+0 with
// the background record at dec_w 0 / dec_h 0 / nat_w 0 /
// nat_h 0 — 0==0+0 at the owned zero-dims stamps — 0==0+0
// with the second owned record stamp-failed at img 7 beside
// the surviving failed owned record — 1==0+1 in chrome with
// the background record failed at img 5 beside the failed
// owned record — 1==1+0 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 306 (a background record
// restamped at img_id 0 drops here to 0 while op 306 holds
// at 1 — the img_id separation rides the background gate);
// the owner separation from op 327's unfailed owned
// img_id+both count (an unfailed owned adopted record counts
// there at 1 while this count stands at 0 at the owned
// stamps — the owner word drops it here and the img_id
// stamps on owned records move nothing here); the failed
// separation from op 324/op 330 (a background record
// restamped failed moves between op 324 and op 330 while
// this count holds at 1 — pinned 1==1+0 at the adopted stamp
// and 1==0+1 at the failed stamp — the failed word drops
// nothing here); the dec terms separate it from op 294's
// background decoded-gated count (a background record
// restamped at dec_w 0 or dec_h 0 drops here to 0 while
// op 294 holds — the dec separation rides the both gate);
// the nat terms separate it from op 300's background
// natural-gated count (a background record restamped at
// nat_w 0 or nat_h 0 drops here to 0 while op 300 holds —
// the nat separation); this count sits inside op 306
// (every counted record is a background both-gated record —
// pinned 1<=1 at the background-adopted stamps, 0<=1 at the
// background img_id-0 stamps, 1<=1 in chrome).
fn background_id_both_image_count(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn, 1)
lp.write_text(s)
print("lifecycle.goose: op336 fn appended")

# ---------------- hokka.goose dispatch ----------------
hp = ROOT / "core/hokka.goose"
t = hp.read_text()
old335_tail = """    // Ops 0-334 keep exact semantics (op 334 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 335 { return failed_owned_id_both_decoded_image_bytes(eng); }
    0
}
"""
assert t.count(old335_tail) == 1, t.count(old335_tail)
new_tail = """    // Ops 0-335 keep exact semantics (op 335 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 335 { return failed_owned_id_both_decoded_image_bytes(eng); }
// Background-image IMG_ID+BOTH-GATED COUNT (batch 214, #206):
    // the per-document background adopted both-gated count,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 336 counts records with
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The plain-count twin of
    // `unfailed_background_id_both_image_count` op 324
    // (batch 202, #206) on the failed gate and of
    // `failed_background_id_both_image_count` op 330
    // (batch 208) on the failed gate, exactly as
    // `background_both_image_count` op 306 (batch 184) twins
    // `unfailed_background_both_image_count` op 321
    // (batch 199) on the failed gate, opening the plain
    // background img_id+both family on the both gate (count
    // op 336; natural and decoded charges follow). This
    // count twins op 324 and op 330 on the failed gate. This
    // count partitions op 306's img_id slice with op 324 and
    // op 330 on every stamp (pinned 0==0+0 fresh, 0==0+0 at
    // the owned adopted stamp, 0==0+0 with the owned record
    // itself stamp-failed at img 9, 0==0+0 with the background
    // record failed at img 0 — the img_id gate drops it here
    // while op 306 still counts it and op 312 counts it —
    // 1==1+0 with the background record adopted not-failed
    // at img 77 — 0==0+0 with the background record adopted
    // not-failed at img 0 — the img_id gate drops it here
    // while op 323 still weighs it — 1==0+1 with the
    // background record failed at img 77 — 0==0+0 with the
    // background record failed at img 0 again — 0==0+0 with
    // the background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 0==0+0 at the owned zero-dims stamps —
    // 0==0+0 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record —
    // 1==0+1 in chrome with the background record failed at
    // img 5 beside the failed owned record — 1==1+0 in
    // chrome with the background record adopted not-failed
    // at img 5).
    // Until op 336 a host auditing background resources
    // could count the unfailed background records at both
    // dims with an identity (op 324 — the same stamp counts
    // 1 there while counting 1 here at the adopted stamps),
    // count the failed background records at both dims with
    // an identity (op 330 — the same stamp counts 1 there
    // while counting 1 here at the failed stamps), count
    // the background records at both dims without the
    // img_id split (op 306 — the same stamp counts 1 there
    // while counting 0 here at the img_id-0 stamps), count
    // the owned records at both dims with an identity (op
    // 327 — the same stamps count 0 here), and read one
    // record's raw `img_id`/`dom_dense` words (ops 112/118 —
    // the per-record parents) yet never how many BACKGROUND
    // records stand at ADOPTED AT BOTH DIMS in the document
    // without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 336 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch214.py): a fresh background record
    // counts 0 here (page 0 / chrome 0 at load, behind zero
    // dims), an owned record never counts here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never counts here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record counts here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 336 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-335 keep exact semantics (op 335 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 336 { return background_id_both_image_count(eng); }
    0
}
"""
t = t.replace(old335_tail, new_tail, 1)
hp.write_text(t)
print("hokka.goose: op336 dispatch appended")
print("done")
