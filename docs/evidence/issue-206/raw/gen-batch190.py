#!/usr/bin/env python3
"""Batch190: transpose bgbothc judge (op 306 ownerless both count) ->
fbgbothc (op 312 FAILED ownerless both count). Probe-verified
(probe-batch190.log, 0 MISMATCH): op312+unfailedBgBoth==op306 and
op312+failedOwnedBoth==op232 on every stamp. Run once; kept as record."""
import pathlib

src = pathlib.Path("judges/multidoc/bgbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/fbgbothc_route_doc_test.c")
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

# ---- fixtures 306 -> 312 ----
for a, b in [("cbg306.png", "cbg312.png"), ("page-bg306", "page-bg312"),
             ("bg306.png", "bg312.png"), ("page306.png", "page312.png"),
             ("page2-306.png", "page2-312.png"),
             ("chrome-bg306", "chrome-bg312"),
             ("chrome306.png", "chrome312.png"),
             ("probe-batch184", "probe-batch190")]:
    repall(a, b)

# ---- target token (define line fixed below) ----
repall("DOC_IMAGE_BG_BOTH_COUNT", "DOC_IMAGE_FAILED_BG_BOTH_COUNT")
repall("bg_both_count_scan", "@@@BGSCAN@@@")

# ---- scans: replace the two fn blocks with three ----
rep("""// Owned both-gated count by per-record scan — partition twin vs op 253.
static uint64_t owned_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Background both-gated count by per-record scan — cross-check of op 306.
static uint64_t @@@BGSCAN@@@(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""",
"""// Failed background both-gated count by per-record scan — cross-check of op 312.
static uint64_t failed_bg_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Unfailed background both-gated count by per-record scan — partition twin
// vs op 306 (op 312 + this scan == op 306).
static uint64_t unfailed_bg_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed owned both-gated count by per-record scan — partition twin
// vs op 232 (op 312 + this scan == op 232).
static uint64_t failed_owned_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""")

repall("owned_both_count_scan", "unfailed_bg_both_count_scan")
s = s.replace("failed_unfailed_bg_both_count_scan", "failed_owned_both_count_scan")  # repall collision fix
repall("@@@BGSCAN@@@", "failed_bg_both_count_scan")

# ---- partition RHS: op253 parent -> op306 parent (expression form) ----
rep("""unfailed_bg_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""",
"""unfailed_bg_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""", cnt=2)
repall("unfailed_bg_both_count_scan(DOC_PAGE) == 1 &&",
       "unfailed_bg_both_count_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&")
repall("unfailed_bg_both_count_scan(DOC_PAGE) == 3,",
       "unfailed_bg_both_count_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0),")
repall("unfailed_bg_both_count_scan(DOC_PAGE) == 2,",
       "unfailed_bg_both_count_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0),")
repall("unfailed_bg_both_count_scan(DOC_PAGE) == 0,",
       "unfailed_bg_both_count_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0),")
rep("unfailed_bg_both_count_scan(DOC_CHROME) == 2 &&",
    "unfailed_bg_both_count_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&")

# ---- discriminating values (probe-batch190) + op232 pins ----
# leg4 owned failed: target holds 0; add op232==1 + failed-owned partition.
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""")
# leg5 bg failed: add op232==2 + partition.
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&""")
# leg6 adopted not-failed: target FALLS to 0; op232 falls to 1.
rep("""check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# leg7 chrome: bg record NOT failed -> target chrome 0 while op306 holds 1.
rep("""check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  failed_owned_both_count_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&""")
# leg8 far args: chrome 0.
rep("check(page_bg_both == 1 && chrome_bg_both == 1 &&",
    "check(page_bg_both == 1 && chrome_bg_both == 0 &&")
rep("unknown doc answers 0\");", "unknown doc answers 0\");")
rep("(1/1); unknown doc answers 0", "(1/0); unknown doc answers 0")
# leg9 reset/reload: chrome 0.
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

# ---- defines ----
rep("""// Batch-184 background both-gated count.
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 306u""",
"""// Batch-184 background both-gated count (op 306, partition parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-190 failed background both-gated count.
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 312u""")
rep("""#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u""",
"""#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_FAILED 117u
#define DOC_IMAGE_DOM_DENSE 118u""")
rep("""#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u""",
"""#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u
#define DOC_IMAGE_FAILED_BOTH_COUNT 232u""")

# ---- header ----
rep("""// bgbothc_route_doc_test.c — the per-document background-image
//            BOTH-GATED COUNT resolve in the named document (batch 184)""",
"""// fbgbothc_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED COUNT resolve in the named document (batch 190)""")
rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 300 (batch 178)
//   counts the ownerless records at natural dims and op 294
//   (batch 172) counts them at decoded dims, but no aggregate
//   counts the ownerless records at BOTH dims, and op 253 counts
//   every record at both dims without the owner split. A host
//   auditing background resources could not weigh how many of
//   them stand fully sized without an op-118 scan. This count
//   resolves op 306 + ownedBothGatedCount == op 253 on EVERY
//   stamp (pinned 1+2==3 page / 1+1==2 chrome; it falls at bg
//   dec_w 0 / dec_h 0 beside op 253 while op 300 holds at 1 —
//   the both-gate separation — and at bg nat_w 0 / nat_h 0 beside
//   op 294 holding at 1; held at owned dec/nat stamps beside
//   op 253 falling — the separations below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 232 (batch 111) counts the FAILED records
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
//   Pure, keyed by nothing.""")
rep("""//       numeric op 306 -> the BACKGROUND both-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense == NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — the both-gated count twin of
//                         `background_image_count` op 288 on
//                         the ownerless gate; this count and
//                         the owned both-gated scan
//                         partition op 253)
//   Numeric op 306 is the next free slot after numeric op 305
//   (owned natural-gated decoded bytes, batch 183); numeric ops
//   0-305 keep their exact semantics.""",
"""//       numeric op 312 -> the FAILED BACKGROUND both-gated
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
//   0-311 keep their exact semantics.""")
rep("op 211 failed\n//   count, op 256 unfailed count), far-args identity,",
    "op 306 background both-gated count, op 232 failed both-gated\n//   count, op 211 failed count, op 256 unfailed count), far-args identity,")

# ---- leg messages that assert the old figures ----
rep('"page idx2 bg adopted img77 not-failed: op 306 page 1 still (adopted bg record still counts here), partition 1+2==3"',
    '"page idx2 bg adopted img77 not-failed: op 312 page 0 (failed word drops the adopted bg record here; op 306 holds at 1), partitions 0+1==1 / 0+1==1"')
rep('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 306 chrome 1 / page 1 still, partition 1+1==2 chrome / 1+2==3 page"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 312 chrome 0 (chrome bg record not failed; op 306 holds at 1) / page 1 still, partitions 0+1==1 / 0+1==1 chrome"')
rep('"page reset: op 306 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"',
    '"page reset: op 312 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32"')
rep('"page reload: op 306 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
    '"page reload: op 312 page 0 restored (records re-registered unstamped at load), partition 0+0==0"')

dst.write_text(s)
print("wrote", dst, len(s.splitlines()), "lines")
