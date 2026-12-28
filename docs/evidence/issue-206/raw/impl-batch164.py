import pathlib
# --- lifecycle: add id_natural_decoded_image_bytes after id_natural_image_count ---
p = pathlib.Path("core/lifecycle.goose"); s = p.read_text()
anchor = """fn id_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
"""
newfn = anchor + """// With-img_id NATURAL-gated DECODED image BYTES (RGBA8 per
// decoded pixel): every record carrying a nonzero `img_id`
// whose natural dims are BOTH nonzero — NO failed term, NO
// dec-nonzero terms — each charging dec_w*dec_h*4 — the
// decoded-charge twin of `id_natural_image_bytes` op 244
// (batch 122, #206) on the img_id+natural gate, exactly as
// `id_natural_image_count` op 285 (batch 163, #206) twins
// op 244 on the charge inside the same gate and this sum
// twins op 244 on the charge — the ungated twin of
// `unfailed_id_natural_decoded_image_bytes` op 278
// (batch 156, #206). The img_id separation from op 283 (a
// failed record restamped to img_id 0 still weighs its 24
// decoded bytes there at 184 total while this falls to 160);
// NO failed term separates it from op 240 (an adopted
// not-failed record weighs here at once at 160 while op 240
// stands at 0 — the failed separation, inverted); the nat
// terms separate it from op 245 (a record restamped to nat_w
// 0 still weighs its decoded bytes here in full at 244
// under op 245 while this falls to 160 — the nat
// separation); NO dec-nonzero terms separate it from op 231
// (a record restamped to dec_w 0 charges a zero term here
// while falling out of op 231 — the dec separation); the
// decoded charge separates it from op 244's natural charge
// on the img_id+natural gate (the idx 0 stamp weighs 160
// here while weighing 800 there — the charge separation).
// This sum and ops 278/240 partition the img_id+natural
// decoded-byte total against the parent op 245 itself —
// pinned equality of the partition on every stamp.
fn id_natural_decoded_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1
s = s.replace(anchor, newfn)
p.write_text(s); print("lifecycle ok")

# --- hokka.goose: dispatch op 286 after op 285 ---
p = pathlib.Path("core/hokka.goose"); s = p.read_text()
anchor2 = "    if op == 285 { return id_natural_image_count(eng); }\n"
dispatch = anchor2 + """    // Batch 164 (#206): the per-document with-img_id
    // NATURAL-gated DECODED image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 286 answers the decoded byte charge
    // `dec_w*dec_h*4` of records with `img_id != 0` AND
    // natural dims both nonzero (NO failed term, NO
    // dec-nonzero terms): the decoded-charge twin of
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // img_id+natural gate — the ungated twin of
    // `unfailed_id_natural_decoded_image_bytes` op 278
    // (batch 156) and `failed_id_natural_decoded_image_bytes`
    // op 240 on the img_id+natural gate, exactly as
    // `total_natural_decoded_image_bytes` op 283 stands as
    // the ungated parent inside the ungated family; this
    // sum is the ungated parent of ops 240/278 and the
    // decoded-charge twin of op 244.
    // Until op 286 a host auditing image adoption could
    // weigh the unfailed records with an img_id at natural
    // dims by their decoded pixels (op 278 — the unfailed
    // twin: the same stamps weigh 160 there while weighing
    // 244 here once a failed record with an img_id stands
    // at natural dims), weigh the FAILED records with an
    // img_id at natural dims by their decoded pixels
    // (op 240 — the failed twin: the same stamps weigh 84
    // there while weighing 244 here), weigh every with-img_id
    // record by its decoded pixels (op 245 — the img_id-gated
    // parent: a record behind nat_w 0 still weighs there at
    // 244 while falling here to 160 — the nat separation),
    // weigh the records at natural dims by their decoded
    // pixels with no identity term (op 283 — the ungated
    // natural parent: the img_id-0 failed record still
    // weighs there at 184 while falling here to 160 — the
    // img_id separation), weigh the with-img_id records at
    // natural dims by their natural pixels (op 244 — the
    // natural-charge twin on the img_id gate: the same
    // stamps weigh 800 there while weighing 160 here), and
    // weigh the unfailed records at natural dims by their
    // decoded pixels (op 266 — the same stamps weigh 160
    // there while weighing 244 here with the failed record)
    // yet never how many DECODED BYTES stand WITH an img_id
    // AT NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 286 sums records exactly as the
    // img_id word op 112 and the nat/dec dims words ops
    // 113/114/115/116 report per record; values
    // probe-verified, probe-batch164.c/.log op 240/op 278
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 283 weighs it once decoded (the img_id
    // separation pinned below), a failed record with an
    // img_id at natural dims weighs here in full while
    // op 278 drops it (the failed separation pinned
    // below), and an adopted not-failed record at natural
    // dims weighs here at once (pinned overlap with
    // op 245's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 283 stands at 0/0 and op 278 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 286 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 160 at once with op 245 pinned 160, op 240 pinned
    // 0, op 278 pinned 160, op 283 pinned 160 — the
    // partition 160+0==160, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 244
    // with op 240 pinned 84 and op 245 pinned 244 — the
    // complement standing here in full beside idx 0,
    // partition 160+84==244; restamp failed img 0 nat 9x1
    // dec 2x3: 160 with op 240 pinned 0, op 245 pinned 160,
    // op 283 pinned 184 and op 278 pinned 160 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 283 holding at 184 — the
    // partition 160+0==160 HOLDS at img_id 0, the pinned
    // img_id separation; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 160 still each with op 240 pinned
    // 0 and op 245 pinned 244 — the nat-zero failed record
    // falls here and in both split twins alike while the
    // parent op 245 still weighs it (the nat separation,
    // inverse of batch163's dec separation); restamps at
    // dec 0x9 / dec 3x0 on the failed record: 160 still
    // each with op 240 pinned 0 and op 244 pinned 900 — NO
    // dec term gates this sum, the failed record behind
    // dec_w 0 charging a zero term here and in both split
    // twins alike (partition 160+0==160 beside op 244
    // holding at 900 — the dec separation); idx 0 restamp
    // failed: 160 still with op 278 pinned 0, op 240 pinned
    // 160 and op 245 pinned 160 — the failed toggle moves
    // nothing here (partition 0+160==160; idx 1 behind
    // dec_h 0 charging a zero term here); chrome failed
    // nat 4x4 dec 2x6: 48 with op 240 pinned 48, op 245
    // pinned 48 and op 278 pinned 0 (partition 0+48==48);
    // out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero weight while op 278 returns to 0 and chrome
    // still weighing its failed record's 48 here).
    // Ops 0-285 keep exact semantics (ops
    // 240/244/245/278/283/285
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 286 { return id_natural_decoded_image_bytes(eng); }
"""
assert s.count(anchor2) == 1
s = s.replace(anchor2, dispatch)
p.write_text(s); print("hokka dispatch ok")
