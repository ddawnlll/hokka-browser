import pathlib
# --- lifecycle: add id_natural_image_count after total_image_count ---
p = pathlib.Path("core/lifecycle.goose"); s = p.read_text()
anchor = """fn total_image_count(eng: Engine&) -> u64 {
    eng.images.len as u64
}
"""
newfn = anchor + """// With-img_id NATURAL-dims image RECORD count: every record
// carrying a nonzero `img_id` whose natural dims are BOTH
// nonzero — NO failed term, NO dec-nonzero terms — the count
// twin of `id_natural_image_bytes` op 244 (batch 122, #206)
// on the natural gate, exactly as
// `failed_id_natural_image_count` op 226 twins
// `id_image_count` op 243 on the nat terms inside the failed
// family and this count twins op 226 on the failed word —
// the ungated twin of `unfailed_id_natural_image_count`
// op 279 (batch 157, #206). The img_id separation from
// op 252 (a failed record restamped to img_id 0 still counts
// there at 2 total while this falls to 1); NO failed term
// separates it from op 226 (an adopted not-failed record
// counts here at once at 1 while op 226 stands at 0 — the
// failed separation, inverted); the nat terms separate it
// from op 243 (a record restamped to nat_w 0 still counts
// there at 2 while this holds at 1 — the nat separation);
// NO dec terms separate it from op 246 (a record behind
// dec_w 0 still counts here at 2 while op 246 falls to 1 —
// the dec separation); the count separates it from op 244's
// byte charge on the img_id gate (the idx 0 stamp counts 1
// here while weighing 800 there — the count/charge
// separation). This count and ops 279/226 partition the
// img_id+natural record total against the parent op 243
// itself — pinned equality of the partition on every stamp.
fn id_natural_image_count(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1
s = s.replace(anchor, newfn)
p.write_text(s); print("lifecycle ok")

# --- hokka.goose: dispatch op 285 after op 284 ---
p = pathlib.Path("core/hokka.goose"); s = p.read_text()
anchor2 = "    if op == 284 { return total_image_count(eng); }\n"
dispatch = anchor2 + """    // Batch 163 (#206): the per-document with-img_id
    // NATURAL-dims image RECORD COUNT, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 285 answers the count of records with
    // `img_id != 0` AND natural dims both nonzero (NO failed
    // term, NO decoded-dims term): the count twin of
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // natural gate — the ungated twin of
    // `unfailed_id_natural_image_count` op 279 (batch 157)
    // and `failed_id_natural_image_count` op 226 on the
    // img_id+natural gate, exactly as
    // `total_natural_image_count` op 252 stands as the
    // ungated parent inside the ungated family; this count
    // is the ungated parent of ops 226/279 and the
    // natural-count twin of `id_image_count` op 243.
    // Until op 285 a host auditing image adoption could
    // count the unfailed records with an img_id at natural
    // dims (op 279 — the unfailed twin: the same stamps
    // count 1 there while counting 2 here once a failed
    // record with an img_id stands at natural dims), count
    // the FAILED records with an img_id at natural dims
    // (op 226 — the failed twin: the same stamps count 1
    // there while counting 2 here), count every with-img_id
    // record (op 243 — the img_id-gated parent: a record
    // behind nat_w 0 still counts there at 2 while falling
    // here to 1 — the nat separation), count the records at
    // natural dims with no identity term (op 252 — the
    // ungated natural parent: the img_id-0 failed record
    // still counts there at 2 while falling here to 1 — the
    // img_id separation), weigh the with-img_id records at
    // natural dims (op 244 — the natural-charge twin on the
    // img_id gate: the same stamps weigh 800 there while
    // counting 1 here), and count the unfailed records at
    // natural dims (op 260 — the same stamps count 1 there
    // while counting 2 here with the failed record) yet
    // never how many RECORDS stand WITH an img_id AT
    // NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 285 counts records exactly as the
    // img_id word op 112 and the nat dims words ops 113/114
    // report per record; values probe-verified,
    // probe-batch163.c/.log op 226/op 279 pins): a fresh
    // record at img_id 0 counts zero here while op 252
    // counts it at once (the img_id separation pinned
    // below), a failed record with an img_id at natural dims
    // counts here in full while op 279 drops it (the failed
    // separation pinned below), and an adopted not-failed
    // record at natural dims counts here at once (pinned
    // overlap with op 243's first 1).
    // Lifecycle (probe-verified): a fresh load counts zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 252 stands at 0/0 and op 279 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 285 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 1 at once with op 243 pinned 1, op 226 pinned 0,
    // op 279 pinned 1, op 252 pinned 1 — the partition
    // 1+0==1, twin overlap and gate separation; idx 1
    // failed nat 5x5 dec 3x7 img 9: 2 with op 226 pinned 1
    // and op 243 pinned 2 — the complement standing here in
    // full beside idx 0, partition 1+1==2; restamp failed
    // img 0 nat 9x1 dec 2x3: 1 with op 226 pinned 0, op 243
    // pinned 1, op 252 pinned 2 and op 279 pinned 1 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 252 holding at 2 — the
    // partition 1+0==1 HOLDS at img_id 0, the pinned img_id
    // separation; restamps at nat 0x5 / nat 5x0 on the
    // failed record: 1 still each with op 226 pinned 0 and
    // op 243 pinned 2 — the nat-zero failed record falls
    // here and in both split twins alike while the parent
    // op 243 still counts it (the nat separation, inverse
    // of batch162); restamps at dec 0x9 / dec 3x0 on the
    // failed record: 2 still each with op 226 pinned 1 and
    // op 243 pinned 2 — NO dec term gates this count, the
    // failed record behind dec_w 0 still counting in all
    // three (partition 1+1==2 beside op 246 falling to 1 —
    // the dec separation); idx 0 restamp failed: 2 still
    // with op 279 pinned 0, op 226 pinned 2 and op 243
    // pinned 2 — the failed toggle moves nothing here
    // (partition 0+2==2; idx 1 behind dec_h 0 still counted
    // here); chrome failed nat 4x4 dec 2x6: 1 with op 226
    // pinned 1, op 243 pinned 1 and op 279 pinned 0
    // (partition 0+1==1); out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back
    // to the zero count while op 279 returns to 0 and
    // chrome still counting its failed record's 1 here).
    // Ops 0-284 keep exact semantics (ops
    // 226/243/244/246/252/279
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 285 { return id_natural_image_count(eng); }
"""
assert s.count(anchor2) == 1
s = s.replace(anchor2, dispatch)
p.write_text(s); print("hokka dispatch ok")
