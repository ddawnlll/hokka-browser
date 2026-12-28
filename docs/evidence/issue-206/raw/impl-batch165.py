import pathlib
# --- lifecycle: add id_natural_natural_image_bytes after id_natural_decoded_image_bytes ---
p = pathlib.Path("core/lifecycle.goose"); s = p.read_text()
anchor = """fn id_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
newfn = anchor + """// With-img_id NATURAL-gated NATURAL image BYTES (RGBA8 per
// natural pixel): every record carrying a nonzero `img_id`
// whose natural dims are BOTH nonzero — NO failed term, NO
// dec-nonzero terms — each charging nat_w*nat_h*4 — the
// natural-charge twin of `id_natural_decoded_image_bytes` op 286
// (batch 164, #206) on the img_id+natural gate, exactly as
// `id_natural_image_count` op 285 (batch 163, #206) twins
// op 244 on the charge inside the same gate and this sum
// twins op 286 on the charge — the ungated twin of
// `unfailed_id_natural_natural_image_bytes` op 274
// (batch 152, #206). The img_id separation from op 282 (a
// failed record restamped to img_id 0 still weighs its 36
// natural bytes there at 836 total while this falls to 800);
// NO failed term separates it from op 242 (an adopted
// not-failed record weighs here at once at 800 while op 242
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 244 (a record restamped to nat_w
// 0 still weighs its natural bytes here in full at 800
// under op 244 while this falls to 800 with a zero term —
// the nat separation); NO dec-nonzero terms separate it
// from op 230 (a record restamped to dec_w 0 still weighs
// its natural bytes here in full at 900 while falling out
// of op 230 — the dec separation); the natural charge
// separates it from op 286's decoded charge on the
// img_id+natural gate (the idx 0 stamp weighs 800 here
// while weighing 160 there — the charge separation).
// This sum and ops 274/242 partition the img_id+natural
// natural-byte total against the parent op 244 itself —
// pinned equality of the partition on every stamp.
fn id_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1
s = s.replace(anchor, newfn)
p.write_text(s); print("lifecycle ok")

# --- hokka.goose: dispatch op 287 after op 286 ---
p = pathlib.Path("core/hokka.goose"); s = p.read_text()
anchor2 = "    if op == 286 { return id_natural_decoded_image_bytes(eng); }\n"
dispatch = anchor2 + """    // Batch 165 (#206): the per-document with-img_id
    // NATURAL-gated NATURAL image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 287 answers the natural byte charge
    // `nat_w*nat_h*4` of records with `img_id != 0` AND
    // natural dims both nonzero (NO failed term, NO
    // dec-nonzero terms): the natural-charge twin of
    // `id_natural_decoded_image_bytes` op 286 (batch 164) on
    // the img_id+natural gate — the ungated twin of
    // `unfailed_id_natural_natural_image_bytes` op 274
    // (batch 152) and `failed_id_natural_natural_image_bytes`
    // op 242 on the img_id+natural gate, exactly as
    // `total_natural_natural_image_bytes` op 282 stands as
    // the ungated parent inside the ungated family; this
    // sum is the ungated parent of ops 242/274 and the
    // natural-charge twin of op 286.
    // Until op 287 a host auditing image adoption could
    // weigh the unfailed records with an img_id at natural
    // dims by their natural pixels (op 274 — the unfailed
    // twin: the same stamps weigh 800 there while weighing
    // 900 here once a failed record with an img_id stands
    // at natural dims), weigh the FAILED records with an
    // img_id at natural dims by their natural pixels
    // (op 242 — the failed twin: the same stamps weigh 100
    // there while weighing 900 here), weigh every with-img_id
    // record by its natural pixels (op 244 — the img_id-gated
    // parent: a record behind nat_w 0 still weighs there at
    // 800 while falling here to 800 with a zero term — the
    // nat separation), weigh the records at natural dims by
    // their natural pixels with no identity term (op 282 —
    // the ungated natural parent: the img_id-0 failed record
    // still weighs there at 836 while falling here to 800 —
    // the img_id separation), weigh the with-img_id records
    // at natural dims by their decoded pixels (op 286 — the
    // decoded-charge twin on the img_id gate: the same
    // stamps weigh 160 there while weighing 800 here), and
    // weigh the unfailed records at natural dims by their
    // natural pixels (op 267 — the same stamps weigh 800
    // there while weighing 900 here with the failed record)
    // yet never how many NATURAL BYTES stand WITH an img_id
    // AT NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 287 sums records exactly as the
    // img_id word op 112 and the nat/dec dims words ops
    // 113/114/115/116 report per record; values
    // probe-verified, probe-batch165.c/.log op 242/op 274
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 282 weighs it once decoded (the img_id
    // separation pinned below), a failed record with an
    // img_id at natural dims weighs here in full while
    // op 274 drops it (the failed separation pinned
    // below), and an adopted not-failed record at natural
    // dims weighs here at once (pinned overlap with
    // op 244's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 282 stands at 0/0 and op 274 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 287 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 800 at once with op 244 pinned 800, op 242 pinned
    // 0, op 274 pinned 800, op 282 pinned 800 — the
    // partition 800+0==800, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 900
    // with op 242 pinned 100 and op 244 pinned 900 — the
    // complement standing here in full beside idx 0,
    // partition 800+100==900; restamp failed img 0 nat 9x1
    // dec 2x3: 800 with op 242 pinned 0, op 244 pinned 800,
    // op 282 pinned 836 and op 274 pinned 800 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 282 holding at 836 — the
    // partition 800+0==800 HOLDS at img_id 0, the pinned
    // img_id separation; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 800 still each with op 242 pinned
    // 0 and op 244 pinned 800 — the nat-zero failed record
    // charges a zero term here and in both split twins
    // alike while the parent op 244 still weighs its zero
    // term (the nat separation, inverse of batch164's dec
    // separation); restamps at dec 0x9 / dec 3x0 on the
    // failed record: 900 still each with op 242 pinned 100
    // and op 244 pinned 900 — NO dec term gates this sum,
    // the failed record behind dec_w 0 still weighing its
    // 100 natural bytes here and in both split twins alike
    // (partition 800+100==900 beside op 230 falling to 800
    // — the dec separation, inverse of batch163's dec
    // separation at the count); idx 0 restamp failed: 900
    // still with op 274 pinned 0, op 242 pinned 900 and op
    // 244 pinned 900 — the failed toggle moves nothing
    // here (partition 0+900==900; idx 1 behind dec_h 0
    // still weighing here); chrome failed nat 4x4 dec 2x6:
    // 64 with op 242 pinned 64, op 244 pinned 64 and op 274
    // pinned 0 (partition 0+64==64); out-of-range stamps
    // move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero weight while op 274 returns to 0 and chrome
    // still weighing its failed record's 64 here).
    // Ops 0-286 keep exact semantics (ops
    // 242/244/274/282/286
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 287 { return id_natural_natural_image_bytes(eng); }
"""
assert s.count(anchor2) == 1
s = s.replace(anchor2, dispatch)
p.write_text(s); print("hokka dispatch ok")
