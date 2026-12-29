#!/usr/bin/env python3
"""Batch187: transpose bgbothc (op 306 bg both count) judge -> ownbothc (op 309 owned both count).

Op 309 = owned both-gated COUNT:
  count(records dom_dense!=NONE && nat!=0 && dec!=0);
owned-gate twin of op 253; partitions op 253 with op 306, mirroring batch 184
(op306 + owned scan == op253). Probe-verified (probe-batch187.log, 0 MISMATCH):
  fresh 0+0==0; owned adopted 1+0==1; owned failed 2+0==2;
  bg stamp-failed 2+1==3 (op306=1, op307=36, op308=24);
  bg dec_w0/dec_h0/nat_w0/nat_h0: owned held 2 beside op253 falling to 2;
  owned dec_w0/dec_h0/nat_w0/nat_h0: 1+1==2 while op306 holds 1;
  chrome owned 1+1==2 (op306=1, op307=72, op308=8).
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ownbothc_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    n = s.count(old)
    s = s.replace(old, new)
    return n

# ---- identifiers: target BG_BOTH_COUNT(306) -> OWNED_BOTH_COUNT(309); restore companions ----
repall("DOC_IMAGE_BG_BOTH_COUNT", "DOC_IMAGE_OWNED_BOTH_COUNT")
rep("#define DOC_IMAGE_OWNED_BOTH_COUNT 306u",
    "// Batch-184 background both-gated count / batch-185/186 twins.\n"
    "#define DOC_IMAGE_BG_BOTH_COUNT 306u\n"
    "#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u\n"
    "#define DOC_IMAGE_BG_BOTH_DEC_BYTES 308u\n\n"
    "// Batch-187 owned both-gated count.\n"
    "#define DOC_IMAGE_OWNED_BOTH_COUNT 309u")

# ---- scan definitions keep names/bodies; only their role comments swap ----
rep("// Owned both-gated count by per-record scan — partition twin vs op 253.",
    "// Owned both-gated count by per-record scan — cross-check of op 309.")
rep("// Background both-gated count by per-record scan — cross-check of op 306.",
    "// Background both-gated count by per-record scan — partition twin vs op 253.")

# ---- call sites in main(): swap scan names (owned scan <-> bg scan) ----
head, sep, tail = s.partition("int main(int argc, char **argv) {")
assert sep, "main not found"
tail = tail.replace("owned_both_count_scan", "@@@SCAN@@@")
tail = tail.replace("bg_both_count_scan", "owned_both_count_scan")
tail = tail.replace("@@@SCAN@@@", "bg_both_count_scan")
s = head + sep + tail

# ---- fixtures / titles: 306 -> 309 (fixture tokens only) ----
for a, b in [("cbg306.png", "cbg309.png"), ("page-bg306", "page-bg309"),
             ("bg306.png", "bg309.png"), ("page306.png", "page309.png"),
             ("page2-306.png", "page2-309.png"),
             ("chrome-bg306", "chrome-bg309"),
             ("chrome306.png", "chrome309.png")]:
    repall(a, b)
repall("probe-batch184", "probe-batch187")

# ---- target identifier in prose: op 306 -> op 309 (header blocks rewritten below) ----
repall("op 306", "op 309")
repall("page_bg_both", "page_own_both")
repall("chrome_bg_both", "chrome_own_both")

# ---- header title ----
rep("bgbothc_route_doc_test.c — the per-document background-image\n//            BOTH-GATED COUNT resolve in the named document (batch 184)",
    "ownbothc_route_doc_test.c — the per-document owned-image\n//            BOTH-GATED COUNT resolve in the named document (batch 187)")

# ---- WHY block rewrite ----
rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 300 (batch 178)
//   counts the ownerless records at natural dims and op 294
//   (batch 172) counts them at decoded dims, but no aggregate
//   counts the ownerless records at BOTH dims, and op 253 counts
//   every record at both dims without the owner split. A host
//   auditing background resources could not weigh how many of
//   them stand fully sized without an op-118 scan. This count
//   resolves op 309 + ownedBothGatedCount == op 253 on EVERY
//   stamp (pinned 1+2==3 page / 1+1==2 chrome; it falls at bg
//   dec_w 0 / dec_h 0 beside op 253 while op 300 holds at 1 —
//   the both-gate separation — and at bg nat_w 0 / nat_h 0 beside
//   op 294 holding at 1; held at owned dec/nat stamps beside
//   op 253 falling — the separations below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 309's ownerless twin op 306 (batch 184)
//   counts the ownerless records at BOTH dims, op 308
//   (batch 186) weighs them by decoded pixels and op 253 counts
//   every record at both dims without the owner split, but no
//   aggregate counts the OWNED records at BOTH dims. A host
//   auditing owned resources could not weigh how many of them
//   stand fully sized without an op-118 scan. This count
//   resolves op 309 + bgBothGatedCount == op 253 on EVERY stamp
//   (pinned 2+1==3 page / 1+1==2 chrome; it falls at owned
//   dec_w 0 / dec_h 0 beside op 253 while op 306 holds at 1 —
//   the both-gate separation — and at owned nat_w 0 / nat_h 0
//   beside op 297 holding at 2; held at bg dec/nat stamps
//   beside op 253 falling — the separations below). Pure,
//   keyed by nothing.""")

# ---- WHAT op description rewrite ----
rep("""//       numeric op 309 -> the BACKGROUND both-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense == NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — the both-gated count twin of
//                         `background_image_count` op 288 on
//                         the ownerless gate; this count and
//                         the owned both-gated scan
//                         partition op 253)
//   Numeric op 309 is the next free slot after numeric op 305
//   (owned natural-gated decoded bytes, batch 183); numeric ops
//   0-305 keep their exact semantics.""",
"""//       numeric op 309 -> the OWNED both-gated COUNT of the
//                         document `doc_id` names (records
//                         with dom_dense != NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — the both-gated count twin of
//                         `total_both_image_count` op 253 on
//                         the owned gate, exactly as
//                         `background_both_image_count`
//                         op 306 (batch 184) twins op 253 on
//                         the ownerless gate and this count
//                         twins op 306 on the owned gate;
//                         this count and op 306 partition
//                         op 253)
//   Numeric op 309 is the next free slot after numeric op 308
//   (background both-gated decoded bytes, batch 186); numeric
//   ops 0-308 keep their exact semantics.""")

rep("""//   then requires, from EITHER selection, on every stamp:
//   op 309 page/chrome figures, op 253 read as the partition
//   parent, op 254/op 255 read as the both-gated charge twins,""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 309 page/chrome figures, op 253 read as the partition
//   parent, op 306/op 307/op 308 read as the ownerless twins,""")

rep("""//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 211 failed
//   count, op 256 unfailed count), far-args identity,""",
"""//   op 300 ownerless natural-gated count, op 301 ownerless
//   natural-gated natural bytes, op 302 ownerless natural-gated
//   decoded bytes, op 303 owned natural-gated count,
//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 211 failed
//   count, op 256 unfailed count), far-args identity,""")

# ---- leg 1: add companion pins 306/307/308 fresh 0 beside op 309 ----
rep("""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")

# ---- leg 3 (owned adopted): op309 page 0 -> 1; pin op306=0, op303=1 ----
rep("""    // 3. Owned adopted stamp: op 309 holds 0, op 253 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&""",
"""    // 3. Owned adopted stamp: op 309 climbs to 1, op 253 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&""")
rep('"page idx0 owned adopted img7 nat20x10 dec5x8: op 309 page 0 still (owned record never counts here), op 253 pinned 1, partition 0+1==1"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 309 page 1 (adopted owned record counts here; op 306 holds 0 beside it), op 253 pinned 1, partition 1+0==1"')

# ---- leg 4 (owned failed): op309 page 0 -> 2; pin op303=2, partition ----
rep("    // 4. Owned failed stamp: op 309 holds 0, op 253 climbs to 2 (NO failed term on parent).",
    "    // 4. Owned failed stamp: op 309 climbs to 2, op 253 climbs to 2 (NO failed term on parent).")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 309 page 0 still, op 253 pinned 2, op 211 pinned 1");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_count_scan(DOC_PAGE) == 2,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 309 page 2 (failed owned record still counts here; no failed term), op 253 pinned 2, op 211 pinned 1, partition 2+0==2");""")

# ---- leg 5 (bg stamp failed): op309 page 1 -> 2; pin 306=1/307=36/308=24, cross-check ----
rep("""    // 5. Background stamp (failed, img 0): op 309 climbs to 1 (NO failed term
    //    here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 309 holds 2 (bg record never
    //    counts here), op 253 to 3, op 306/307/308/289/290/294/300 climb beside it.""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 309 page 1 (failed record still counts here; no failed term), op 253 pinned 3, partition 1+2==3");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 309 page 2 still (bg record never counts here; op 306 climbs to 1 beside it), op 253 pinned 3, partition 2+1==3");""")

# ---- leg 6 intro comment ----
rep("""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 253; op 300 holds at 1 — both-gate
    //    separation, op 294 falls), bg dec_h 0 (holds 0), bg nat_w 0 (holds 0
    //    beside op 294 holding at 1), bg nat_h 0 (holds 0), bg restored (1),
    //    owned dec_w 0 (holds beside op 253 falling to 2; op 297 falls to 1),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 253 falling to 2), owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds 2), bg adopted img77 (holds 2),
    //    bg dec_w 0 (holds 2 beside op 253 falling to 2; op 306 falls to 0),
    //    bg dec_h 0 (holds 2), bg nat_w 0 (holds 2 beside op 253 falling),
    //    bg nat_h 0 (holds 2), bg restored (holds 2), owned dec_w 0 (falls
    //    to 1 beside op 253 falling to 2 while op 306 holds at 1 — the dec
    //    separation; op 297 falls to 1), owned dec_h 0 (holds 1), owned
    //    restored (2), owned nat_w 0 (falls to 1 beside op 253 falling to 2
    //    while op 297 holds at 2 — the nat separation), owned nat_h 0
    //    (holds 1), owned restored (2).""")

# 6a owned restamp img0: 1 -> 2, partition text
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_count_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 309 page 1 still (img_id stamps move nothing here), partition 1+2==3");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_count_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 309 page 2 still (img_id stamps move nothing here), partition 2+1==3");""")

# 6b bg adopted img77: 1 -> 2
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&""",
"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&""")
rep('"page idx2 bg adopted img77 not-failed: op 309 page 1 still (adopted bg record still counts here), partition 1+2==3"',
    '"page idx2 bg adopted img77 not-failed: op 309 page 2 still (adopted bg record never counts here), partition 2+1==3"')

# 6c bg dec_w0: 0 -> 2 (held); pin op306=0
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
rep('"page idx2 bg failed img0 nat9x1 dec0x3: op 309 page 0 (dec gate drops the bg record here; op 300 holds at 1 beside it, op 294 falls), partition 0+2==2"',
    '"page idx2 bg failed img0 nat9x1 dec0x3: op 309 page 2 still (bg dec stamps move nothing here; op 306 falls to 0 beside it, op 300 holds at 1), partition 2+0==2"')

# 6d bg dec_h0: 0 -> 2
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 309 page 0 still (dec_h gate drops beside op 253; op 300 holds at 1)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 309 page 2 still (bg dec_h stamps move nothing here; op 300 holds at 1)");""")

# 6e bg nat_w0: 0 -> 2; pin op303=2 (nat separation twin), op297=2
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep('"page idx2 bg failed img0 nat0x1 dec2x3: op 309 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+2==2"',
    '"page idx2 bg failed img0 nat0x1 dec2x3: op 309 page 2 still (bg nat stamps move nothing here; op 288 holds at 1, op 294 holds at 1), partition 2+0==2"')

# 6f bg nat_h0: 0 -> 2
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 309 page 0 still (nat_h gate drops beside op 253)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 309 page 2 still (bg nat_h stamps move nothing here)");""")

# 6g bg restored: 1 -> 2; pin op306=1
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""")
rep('"page idx2 bg restored nat9x1 dec2x3: op 309 page 1 restored, op 289 pinned 36"',
    '"page idx2 bg restored nat9x1 dec2x3: op 309 page 2 still, op 306 pinned 1 beside it, op 289 pinned 36"')

# 6h owned dec_w0: 1 (held in source) -> 1 (falls in target: same numeral, new meaning);
# pin op306=1 + op303=2 (dec separation rides both gate, not nat gate)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
rep('"page idx0 owned img7 nat20x10 dec0x8: op 309 page 1 still (owned dec stamps move nothing here; op 253 falls to 2 beside it, partition 1+1==2)"',
    '"page idx0 owned img7 nat20x10 dec0x8: op 309 page 1 (dec gate drops the owned record here; op 303 holds at 2 beside it, op 306 holds at 1), partition 1+1==2"')

# 6i owned dec_h0: same numeral 1; text only (scan already swapped)
rep('"page idx0 owned img7 nat20x10 dec5x0: op 309 page 1 still (owned dec_h stamps move nothing here)"',
    '"page idx0 owned img7 nat20x10 dec5x0: op 309 page 1 still (dec_h gate drops beside op 253; op 303 holds at 2)"')

# 6j owned restored: 1 -> 2
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 309 page 1 still");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 309 page 2 restored");""")

# 6k owned nat_w0: same numeral 1 (falls in target); pin op297=2 (nat separation)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""")
rep('"page idx0 owned img7 nat0x10 dec5x8: op 309 page 1 still (bg both gate unaffected by owned stamps; op 253 falls to 2 beside it)"',
    '"page idx0 owned img7 nat0x10 dec5x8: op 309 page 1 (nat gate drops the owned record here; op 297 holds at 2 beside it), partition 1+1==2"')

# 6l owned nat_h0: same numeral 1; text only
rep('"page idx0 owned img7 nat20x0 dec5x8: op 309 page 1 still (owned nat_h stamps move nothing here)"',
    '"page idx0 owned img7 nat20x0 dec5x8: op 309 page 1 still (nat_h gate drops beside op 253; op 297 holds at 2)"')

# 6m owned restored2: 1 -> 2; text
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 309 page 1 still, op 253 pinned 3");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 309 page 2 still, op 253 pinned 3");""")

# ---- leg 7 chrome: page 1 -> 2 (chrome stays 1); pin 306/307/308 chrome ----
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&""")
rep('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 309 chrome 1 / page 1 still, partition 1+1==2 chrome / 1+2==3 page"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 309 chrome 1 / page 2 still, partition 1+1==2 chrome / 2+1==3 page"')

# ---- leg 8 far args: page 1 -> 2 ----
rep("check(page_own_both == 1 && chrome_own_both == 1 &&",
    "check(page_own_both == 2 && chrome_own_both == 1 &&")
rep('"out-of-range stamp moves nothing; op 309 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0"',
    '"out-of-range stamp moves nothing; op 309 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0"')

dst.write_text(s)
print("wrote", dst)
print("OWNED_BOTH_COUNT refs:", s.count("DOC_IMAGE_OWNED_BOTH_COUNT"))
print("BG_BOTH_COUNT refs:", s.count("DOC_IMAGE_BG_BOTH_COUNT"))
print("BG_BOTH_NAT_BYTES refs:", s.count("DOC_IMAGE_BG_BOTH_NAT_BYTES"))
print("BG_BOTH_DEC_BYTES refs:", s.count("DOC_IMAGE_BG_BOTH_DEC_BYTES"))
print("owned_both_count_scan refs:", s.count("owned_both_count_scan"))
print("bg_both_count_scan refs:", s.count("bg_both_count_scan"))
print("stale 306.png refs:", s.count("306.png"), "stale bg306 refs:", s.count("bg306"))
print("stale 'op 306 page 1' target strings:", s.count("op 309 page 1 still (owned"))
