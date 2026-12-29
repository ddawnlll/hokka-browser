#!/usr/bin/env python3
"""Batch193: transpose fbgbothc judge (op 312 failed ownerless both count)
-> fownbothc (op 315 FAILED owned both count). Probe-verified
(probe-batch193.log, 0 MISMATCH): op315+unfailedOwnedBoth==op309 and
op315+op312==op232 on every stamp. Run once; kept as record.
NOTE(record): judge pins at the two idx0 failed re-stamp legs
(dec_w 0, nat_w 0) were corrected 2 -> 1 after the GREEN run
showed the probe values (dec/nat gate drops the re-stamp);
the implementation was already correct. See fix commit."""
import pathlib

src = pathlib.Path("judges/multidoc/fbgbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/fownbothc_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    s = s.replace(old, new)

# ---- fixtures 312 -> 315 ----
for a, b in [("cbg312.png", "cbg315.png"), ("page-bg312", "page-bg315"),
             ("bg312.png", "bg315.png"), ("page312.png", "page315.png"),
             ("page2-312.png", "page2-315.png"),
             ("chrome-bg312", "chrome-bg315"),
             ("chrome312.png", "chrome315.png"),
             ("probe-batch190", "probe-batch193")]:
    repall(a, b)

# ---- target + scan tokens (unfailed first: substring trap) ----
repall("DOC_IMAGE_FAILED_BG_BOTH_COUNT", "@@@TGT@@@")
repall("unfailed_bg_both_count_scan", "@@@USCAN@@@")
repall("failed_bg_both_count_scan", "@@@SCAN@@@")
repall("failed_owned_both_count_scan", "@@@OSCAN@@@")
s = s.replace("@@@SCAN@@@", "failed_owned_both_count_scan")
s = s.replace("@@@USCAN@@@", "unfailed_owned_both_count_scan")
s = s.replace("@@@OSCAN@@@", "failed_bg_both_count_scan")
s = s.replace("@@@TGT@@@", "DOC_IMAGE_FAILED_OWNED_BOTH_COUNT")

# ---- scan gates: scan3 (now failed_bg) owned->ownerless FIRST (unique),
#      then scan1 (failed_owned) and scan2 (unfailed_owned) ownerless->owned ----
repall("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&""")
repall("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&""")
repall("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&"""
# step-2 above also flipped scan3 (now failed_bg) to owned; restore its
# ownerless gate (unique: scan comments were already renamed).
repall("""static uint64_t failed_bg_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&""",
"""static uint64_t failed_bg_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&""""),
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&""")

# ---- scan comments ----
rep("// Failed background both-gated count by per-record scan — cross-check of op 312.",
    "// Failed owned both-gated count by per-record scan — cross-check of op 315.")
rep("""// Unfailed background both-gated count by per-record scan — partition twin
// vs op 306 (op 312 + this scan == op 306).""",
"""// Unfailed owned both-gated count by per-record scan — partition twin
// vs op 309 (op 315 + this scan == op 309).""")
rep("""// Failed owned both-gated count by per-record scan — partition twin
// vs op 232 (op 312 + this scan == op 232).""",
"""// Failed background both-gated count by per-record scan — partition twin
// vs op 232 (op 315 + this scan == op 232).""")

# ---- partition parent op306 -> op309 (only where unfailed_owned scan precedes) ----
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  unfailed_owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  unfailed_owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""")
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  unfailed_owned_both_count_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0)""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  unfailed_owned_both_count_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0)""")

# ---- defines ----
rep("""// Batch-184 background both-gated count (op 306, partition parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-190 failed background both-gated count.
#define DOC_IMAGE_FAILED_OWNED_BOTH_COUNT 312u""",
"""// Batch-184 background both-gated count (op 306).
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-187 owned both-gated count (op 309, partition parent).
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u

// Batch-190 failed background both-gated count (op 312, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 312u

// Batch-193 failed owned both-gated count.
#define DOC_IMAGE_FAILED_OWNED_BOTH_COUNT 315u""")

# ---- header ----
rep("""// fbgbothc_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED COUNT resolve in the named document (batch 190)""",
"""// fownbothc_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED COUNT resolve in the named document (batch 193)""")
rep("""//   #206 stage 1: op 232 (batch 111) counts the FAILED records
//   at BOTH dims without the owner split, op 306 (batch 184)
//   counts the ownerless records at BOTH dims without the
//   failed split, but no aggregate counts the FAILED ownerless
//   records at BOTH dims. A host auditing failed background
//   resources could not weigh how many of them stand fully
//   sized without per-record op-117/118 scans. This count
//   resolves op 312 + unfailedBgBoth == op 306 and op 312 +
//   failedOwnedBoth == op 232 on EVERY stamp (pinned 1+0==1 /
//   1+1==2 at the bg-failed stamp, 0+1==1 / 0+1==1 at the
//   adopted-not-failed stamp beside op 306 holding at 1 —
//   the failed separation — and falls at bg dec_w 0 / dec_h 0 /
//   nat_w 0 / nat_h 0 beside op 300/op 294 — the gates below).
//   Pure, keyed by nothing.""",
"""//   #206 stage 1: op 232 (batch 111) counts the FAILED records
//   at BOTH dims without the owner split, op 309 (batch 187)
//   counts the owned records at BOTH dims without the
//   failed split, but no aggregate counts the FAILED owned
//   records at BOTH dims. A host auditing failed element
//   resources could not weigh how many of them stand fully
//   sized without per-record op-117/118 scans. This count
//   resolves op 315 + unfailedOwnedBoth == op 309 and op 315 +
//   op 312 == op 232 on EVERY stamp (pinned 1+1==2 / 1+1==2 at
//   the owned-failed stamp, 0+2==2 / 0+2==2 at the owned
//   dec_w 0 stamp beside op 309 fallen to 1 — the dec gate
//   separation — and falls at owned dec_w 0 / dec_h 0 /
//   nat_w 0 / nat_h 0 beside op 297/op 303 — the gates below).
//   Pure, keyed by nothing.""")
rep("""//       numeric op 312 -> the FAILED BACKGROUND both-gated
//                         COUNT of the document `doc_id` names
//                         (records with failed != 0 AND
//                         dom_dense == NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO img_id term — the failed
//                         twin of `background_both_image_count`
//                         op 306 on the failed word, exactly as
//                         `unfailed_both_image_count` op 261
//                         twins `total_both_image_count` op 253
//                         on the failed word and this count
//                         twins op 232 on the ownerless gate;
//                         this count partitions op 306 with the
//                         unfailed-ownerless scan and op 232
//                         with the failed-owned scan)
//   Numeric op 312 is the next free slot after numeric op 311
//   (owned both-gated decoded bytes, batch 189); numeric ops
//   0-311 keep their exact semantics.""",
"""//       numeric op 315 -> the FAILED OWNED both-gated
//                         COUNT of the document `doc_id` names
//                         (records with failed != 0 AND
//                         dom_dense != NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO img_id term — the failed
//                         twin of `owned_both_image_count`
//                         op 309 on the failed word, exactly as
//                         `failed_background_both_image_count`
//                         op 312 twins `background_both_image_count`
//                         op 306 on the failed word and this count
//                         twins op 232 on the owned gate;
//                         this count partitions op 309 with the
//                         unfailed-owned scan and op 232
//                         with op 312)
//   Numeric op 315 is the next free slot after numeric op 314
//   (failed background both-gated decoded bytes, batch 192); numeric ops
//   0-314 keep their exact semantics.""")
rep("""//   bytes, op 281 decoded-gated decoded bytes, op 306 background both-gated count, op 232 failed both-gated
//   count, op 211 failed count, op 256 unfailed count), far-args identity,""",
"""//   bytes, op 281 decoded-gated decoded bytes, op 309 owned both-gated count, op 306 background both-gated count, op 312 failed background both-gated count, op 232 failed both-gated
//   count, op 211 failed count, op 256 unfailed count), far-args identity,""")

# ---- numeric pins (probe-batch193 verified) ----
# leg4 owned-failed: page 0 -> 1 (context: FAILED_N pin)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""")
# leg6 bg-adopted: page 0 -> 1 (context: TOTAL 3 + FAILED_N 1)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""")
# leg6 bg-dec0 / dech0 / natw0 / nath0: page 0 -> 1 each (unique contexts)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==""")
# check bg-dech0 exact shape in fbgbothc: TGT==0, TOTAL==2, BG_NAT_COUNT==1, BG_COUNT==1, FAILED==scan -- handled above w/ BG_COUNT line? bg-dech0 lines 418-423: TGT, TOTAL, BG_NAT_COUNT, BG_COUNT, TGT==scan. yes.
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_owned_both_count_scan(DOC_PAGE),""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_owned_both_count_scan(DOC_PAGE),""")
# leg6 owned-dec0: page 1 -> 2 (context OWNED_DEC_COUNT==1)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# leg6 owned-natw0: page 1 -> 2 (context OWNED_NAT_BYTES==100 after OWNED_COUNT==2)
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""")
# leg7 chrome: 0 -> 1
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# leg8 far-args chrome 0 -> 1
rep("""        check(page_bg_both == 1 && chrome_bg_both == 0 &&""",
    """        check(page_bg_both == 1 && chrome_bg_both == 1 &&""")
# leg9 reset + reload chrome 0 -> 1
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

# ---- leg messages + section comments ----
repall("op 306 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0",
       "op 309 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0")
repall("op 306 identical from chrome selection (fresh figures)",
       "op 315 identical from chrome selection (fresh figures)")
repall("op 306 identical from page selection (selection-independent)",
       "op 315 identical from page selection (selection-independent)")
repall("page idx0 owned adopted img7 nat20x10 dec5x8: op 306 page 0 still (owned record never counts here), op 253 pinned 1, partition 0+1==1",
       "page idx0 owned adopted img7 nat20x10 dec5x8: op 315 page 0 still (unfailed owned record never counts here), op 253 pinned 1, partition 0+1==1")
repall("page idx1 owned failed img9 nat5x5 dec3x7: op 306 page 0 still, op 253 pinned 2, op 211 pinned 1",
       "page idx1 owned failed img9 nat5x5 dec3x7: op 315 page 1 (failed owned record counts here; op 309 holds at 2), op 253 pinned 2, op 211 pinned 1, partitions 1+1==2 / 1+0==1")
repall("page idx2 bg failed img0 nat9x1 dec2x3: op 306 page 1 (failed record still counts here; no failed term), op 253 pinned 3, partition 1+2==3",
       "page idx2 bg failed img0 nat9x1 dec2x3: op 315 page 1 still (ownerless record never counts here), op 253 pinned 3, partitions 1+1==2 / 1+1==2")
repall("page idx1 restamped img0: op 306 page 1 still (img_id stamps move nothing here), partition 1+2==3",
       "page idx1 restamped img0: op 315 page 1 still (img_id stamps move nothing here), partitions 1+1==2 / 1+1==2")
repall("page idx2 bg adopted img77 not-failed: op 312 page 0 (failed word drops the adopted bg record here; op 306 holds at 1), partitions 0+1==1 / 0+1==1",
       "page idx2 bg adopted img77 not-failed: op 315 page 1 still (bg stamp moves nothing here; op 309 holds at 2), partitions 1+1==2 / 1+0==1")
repall("page idx2 bg failed img0 nat9x1 dec0x3: op 306 page 0 (dec gate drops the bg record here; op 300 holds at 1 beside it, op 294 falls), partition 0+2==2",
       "page idx2 bg failed img0 nat9x1 dec0x3: op 315 page 1 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partitions 1+1==2 / 1+0==1")
repall("page idx2 bg failed img0 nat9x1 dec2x0: op 306 page 0 still (dec_h gate drops beside op 253; op 300 holds at 1)",
       "page idx2 bg failed img0 nat9x1 dec2x0: op 315 page 1 still (ownerless record never weighs here; op 300 holds at 1)")
repall("page idx2 bg failed img0 nat0x1 dec2x3: op 306 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+2==2",
       "page idx2 bg failed img0 nat0x1 dec2x3: op 315 page 1 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partitions 1+1==2 / 1+0==1")
repall("page idx2 bg failed img0 nat9x0 dec2x3: op 306 page 0 still (nat_h gate drops beside op 253)",
       "page idx2 bg failed img0 nat9x0 dec2x3: op 315 page 1 still (ownerless record never weighs here)")
repall("page idx2 bg restored nat9x1 dec2x3: op 306 page 1 restored, op 289 pinned 36",
       "page idx2 bg restored nat9x1 dec2x3: op 315 page 1 still, op 289 pinned 36")
repall("page idx0 owned img7 nat20x10 dec0x8: op 306 page 1 still (owned dec stamps move nothing here; op 253 falls to 2 beside it, partition 1+1==2)",
       "page idx0 owned img7 nat20x10 dec0x8: op 315 page 2 (failed re-stamp of the owned record counts here; op 309 holds at 1 beside it), partitions 2+0==2 / 2+0==2")
repall("page idx0 owned img7 nat20x10 dec5x0: op 306 page 1 still (owned dec_h stamps move nothing here)",
       "page idx0 owned img7 nat20x10 dec5x0: op 315 page 1 (adopted re-stamp drops the owned record here; op 309 holds at 1)")
repall("page idx0 owned restored nat20x10 dec5x8: op 306 page 1 still",
       "page idx0 owned restored nat20x10 dec5x8: op 315 page 1 still (unfailed owned record never counts here)")
repall("page idx0 owned img7 nat0x10 dec5x8: op 306 page 1 still (bg both gate unaffected by owned stamps; op 253 falls to 2 beside it)",
       "page idx0 owned img7 nat0x10 dec5x8: op 315 page 2 (failed re-stamp counts here; op 309 falls to 1 beside it)")
repall("page idx0 owned img7 nat20x0 dec5x8: op 306 page 1 still (owned nat_h stamps move nothing here)",
       "page idx0 owned img7 nat20x0 dec5x8: op 315 page 1 (adopted re-stamp drops the owned record here; op 309 holds at 1)")
repall("page idx0 owned restored2 nat20x10 dec5x8: op 306 page 1 still, op 253 pinned 3",
       "page idx0 owned restored2 nat20x10 dec5x8: op 315 page 1 still, op 253 pinned 3")
repall("chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 312 chrome 0 (chrome bg record not failed; op 306 holds at 1) / page 1 still, partitions 0+1==1 / 0+1==1 chrome",
       "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 315 chrome 1 (failed owned record counts here; op 312 holds at 0) / page 1 still, partitions 1+0==1 / 1+0==1 chrome")
repall("op 306 ignores arg1/arg2/arg_bytes (1/0)",
       "op 315 ignores arg1/arg2/arg_bytes (1/1)")
repall("page reset: op 312 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32",
       "page reset: op 315 page 0 (records cleared outright), chrome 1 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32")
repall("page reload: op 312 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
       "page reload: op 315 page 0 restored (records re-registered unstamped at load), partition 0+0==0")
repall("pure-read control: repeated op 306 reads move nothing",
       "pure-read control: repeated op 315 reads move nothing")
repall("// 1. Fresh loads: op 306 0/0", "// 1. Fresh loads: op 315 0/0")
repall("// 3. Owned adopted stamp: op 306 holds 0, op 253 climbs to 1.",
       "// 3. Owned adopted stamp: op 315 holds 0, op 253 climbs to 1.")
repall("// 4. Owned failed stamp: op 306 holds 0, op 253 climbs to 2 (NO failed term on parent).",
       "// 4. Owned failed stamp: op 315 climbs to 1, op 253 climbs to 2 (NO failed term on parent).")
repall("// 5. Background stamp (failed, img 0): op 306 climbs to 1 (NO failed term\n    //    here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.",
       "// 5. Background stamp (failed, img 0): op 315 holds at 1 (ownerless record\n    //    never counts here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.")
repall("""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 253; op 300 holds at 1 — both-gate
    //    separation, op 294 falls), bg dec_h 0 (holds 0), bg nat_w 0 (holds 0
    //    beside op 294 holding at 1), bg nat_h 0 (holds 0), bg restored (1),
    //    owned dec_w 0 (holds beside op 253 falling to 2; op 297 falls to 1),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 253 falling to 2), owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds at 1), bg adopted img77 (holds
    //    at 1), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 1 — the
    //    ownerless gate), bg restored (holds), owned dec_w 0 failed (climbs
    //    to 2 beside op 309 at 1; op 297 falls to 1), owned dec_h 0 adopted
    //    (falls to 1), owned restored, owned nat_w 0 failed (climbs to 2
    //    beside op 309 at 1), owned nat_h 0 adopted (falls to 1), owned
    //    restored.""")

dst.write_text(s)
print("wrote", dst, len(s.splitlines()), "lines")
