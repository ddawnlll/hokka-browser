#!/usr/bin/env python3
"""Batch191: transpose fbgbothc judge (op 312 failed ownerless both count)
-> fbgbothnb (op 313 FAILED ownerless both natural bytes). Probe-verified
(probe-batch191.log, 0 MISMATCH): op313+unfailedBgBothNat==op307 and
op313+failedOwnedBothNat==op233 on every stamp. Run once; kept as record."""
import pathlib

src = pathlib.Path("judges/multidoc/fbgbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/fbgbothnb_route_doc_test.c")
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

# ---- fixtures 312 -> 313 ----
for a, b in [("cbg312.png", "cbg313.png"), ("page-bg312", "page-bg313"),
             ("bg312.png", "bg313.png"), ("page312.png", "page313.png"),
             ("page2-312.png", "page2-313.png"),
             ("chrome-bg312", "chrome-bg313"),
             ("chrome312.png", "chrome313.png"),
             ("probe-batch190", "probe-batch191")]:
    repall(a, b)

# ---- target tokens ----
repall("DOC_IMAGE_FAILED_BG_BOTH_COUNT", "@@@TGT@@@")
repall("unfailed_bg_both_count_scan", "@@@USCAN@@@")
repall("failed_owned_both_count_scan", "@@@OSCAN@@@")
repall("failed_bg_both_count_scan", "@@@SCAN@@@")

# ---- scans: count -> natural bytes ----
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }""")
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }""")
rep("""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }""",
"""        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }""")
s = s.replace("@@@SCAN@@@", "failed_bg_both_nat_bytes_scan")
s = s.replace("@@@USCAN@@@", "unfailed_bg_both_nat_bytes_scan")
s = s.replace("@@@OSCAN@@@", "failed_owned_both_nat_bytes_scan")
s = s.replace("@@@TGT@@@", "DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES")

# scan comment lines name the new charge
repall("Failed background both-gated count by per-record scan — cross-check of op 312.",
       "Failed background both-gated natural bytes by per-record scan — cross-check of op 313.")
repall("""// Unfailed background both-gated count by per-record scan — partition twin
// vs op 306 (op 312 + this scan == op 306).""",
"""// Unfailed background both-gated natural bytes by per-record scan — partition twin
// vs op 307 (op 313 + this scan == op 307).""")
repall("""// Failed owned both-gated count by per-record scan — partition twin
// vs op 232 (op 312 + this scan == op 232).""",
"""// Failed owned both-gated natural bytes by per-record scan — partition twin
// vs op 233 (op 313 + this scan == op 233).""")

# ---- partition parent op 306 -> op 307 (expression form, in checks) ----
repall("""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)""",
       """hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)""")
repall("""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0)""",
       """hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)""")
# op232 parent token -> op233 in partition pins (define added below; pins use it)
# existing pins: DOC_IMAGE_FAILED_BOTH_COUNT already 232; add nat variant define
# and switch the three partition uses to it.
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_nat_bytes_scan(DOC_PAGE) ==""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_nat_bytes_scan(DOC_PAGE) ==""")
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&""")
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&""")
# partition RHS token names (DOC_IMAGE_FAILED_BOTH_COUNT on RHS of ==)
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&""")
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&""")
# restore the standalone pins that should stay (op232 count pins elsewhere)
# leg5/leg6 pins above already converted; add op312==1 pins beside op313 where count was pinned:
# (handled in discriminating reps below)

# ---- leg comments/messages that assert op306 figures ----
# Leg 1 fresh: header numbers stay 0; message text updated generically below via reps.

# Leg 3 (owned adopted): target holds 0 (unchanged). Nothing to change.
# Leg 4 + leg 6 adopted: both pins are op232==1 / op233==100 (probe-verified);
# add the op232 count pin at both sites.
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""")
# Leg 5 (bg failed): target == 1 (count) -> 36 (bytes). All `== 1` target pins
# on the bg stamp become 36 via the repall below; add the op312==1 pin here.
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_nat_bytes_scan(DOC_PAGE) ==""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_nat_bytes_scan(DOC_PAGE) ==""")
# Leg 6 restamps on target == 1 / == 0 : 1 -> 36 on the bg stamp, 0 stays 0.
# The restamp block uses ==1 on DOC_PAGE target in several checks; convert those
# that assert the bg-record standing (idx1 restamp, restored, owned stamps).
# Distinct contexts:
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&""",
       """hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""")
# Leg 6 adopted stamp already carries the op232/op233 pins (repall above).
# Leg 6 owned stamps keep 36 (converted by repall above). Restored2 op253==3 pin stays.
# Leg 7 chrome: target chrome 0 (unchanged); add op306 chrome==1 pin already via NAT_BYTES? op306 pin:
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&""")
# Leg 8 far args: page 1 -> 36
rep("""check(page_bg_both == 1 && chrome_bg_both == 0 &&""",
    """check(page_bg_both == 36 && chrome_bg_both == 0 &&""")
rep('arg1/arg2/arg_bytes (1/0)', 'arg1/arg2/arg_bytes (36/0)')

# ---- defines ----
rep("""// Batch-190 failed background both-gated count.
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 312u""",
"""// Batch-190 failed background both-gated count (op 312, count twin).
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 312u

// Batch-191 failed background both-gated natural bytes.
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u""")
# fix the define that got renamed by the TGT swap above: the line now reads
# DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 312u already handled; ensure 232 define remains and add 233.
rep("""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u""",
"""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u""")
# BG_BOTH_COUNT define (306) now also needs NAT_BYTES 307 define for partition pins:
rep("""// Batch-184 background both-gated count (op 306, partition parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u""",
"""// Batch-184 background both-gated count (op 306, count parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-185 background both-gated natural bytes (op 307, partition parent).
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u""")

# ---- header ----
rep("""// fbgbothc_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED COUNT resolve in the named document (batch 190)""",
"""// fbgbothnb_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 191)""")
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
"""//   #206 stage 1: op 233 (batch 112) weighs the FAILED records
//   at BOTH dims by natural bytes without the owner split,
//   op 307 (batch 185) weighs the ownerless records at BOTH
//   dims by natural bytes without the failed split, but no
//   aggregate weighs the FAILED ownerless records at BOTH
//   dims by natural bytes. A host auditing failed background
//   resources could not weigh how many natural bytes of them
//   stand fully sized without per-record op-117/118 scans.
//   This sum resolves op 313 + unfailedBgBothNat == op 307
//   and op 313 + failedOwnedBothNat == op 233 on EVERY stamp
//   (pinned 36+0==36 / 36+100==136 at the bg-failed stamp,
//   0+36==36 / 0+100==100 at the adopted-not-failed stamp
//   beside op 307 holding at 36 — the failed separation —
//   and falls at bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
//   beside op 301/op 295 — the gates below). Pure, keyed by nothing.""")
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
"""//       numeric op 313 -> the FAILED BACKGROUND both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense ==
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero — NO
//                         img_id term — each charging
//                         nat_w*nat_h*4 — the failed twin
//                         of `background_both_natural_image_bytes`
//                         op 307 on the failed word, exactly as
//                         `unfailed_both_natural_image_bytes`
//                         op 262 twins `total_both_natural_image_bytes`
//                         op 254 on the failed word and this sum
//                         twins op 233 on the ownerless gate;
//                         this sum partitions op 307 with the
//                         unfailed-ownerless scan and op 233
//                         with the failed-owned scan)
//   Numeric op 313 is the next free slot after numeric op 312
//   (failed background both-gated count, batch 190); numeric ops
//   0-312 keep their exact semantics.""")
rep("""//   bytes, op 281 decoded-gated decoded bytes, op 306 background both-gated count, op 232 failed both-gated
//   count, op 211 failed count, op 256 unfailed count), far-args identity,""",
"""//   bytes, op 281 decoded-gated decoded bytes, op 307 background both-gated natural bytes, op 233 failed both-gated
//   natural bytes, op 312 failed background both-gated count, op 232 failed
//   both-gated count, op 211 failed count, op 256 unfailed count), far-args identity,""")

# ---- leg messages ----
repall("op 306 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0",
       "op 307 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0")
repall("op 306 identical from chrome selection (fresh figures)",
       "op 313 identical from chrome selection (fresh figures)")
repall("op 306 identical from page selection (selection-independent)",
       "op 313 identical from page selection (selection-independent)")
repall("op 306 page 0 still (owned record never counts here), op 253 pinned 1, partition 0+1==1",
       "op 313 page 0 still (owned record never weighs here), op 253 pinned 1, partition 0+800==800")
repall("op 306 page 0 still, op 253 pinned 2, op 211 pinned 1",
       "op 313 page 0 still, op 253 pinned 2, op 211 pinned 1")
repall("op 306 page 1 (failed record still counts here; no failed term), op 253 pinned 3, partition 1+2==3",
       "op 313 page 36 (failed record still weighs here; no failed term), op 312/op 253 pinned 1/3, partitions 36+0==36 / 36+100==136")
repall("op 306 page 1 still (img_id stamps move nothing here), partition 1+2==3",
       "op 313 page 36 still (img_id stamps move nothing here), partition 36+0==36")
repall("op 312 page 0 (failed word drops the adopted bg record here; op 306 holds at 1), partitions 0+1==1 / 0+1==1",
       "op 313 page 0 (failed word drops the adopted bg record here; op 307 holds at 36), partitions 0+36==36 / 0+100==100")
repall("op 306 page 0 (dec gate drops the bg record here; op 300 holds at 1 beside it, op 294 falls), partition 0+2==2",
       "op 313 page 0 (dec gate drops the bg record here; op 301 holds at 36 beside it, op 294 falls), partition 0+900==900")
repall("op 306 page 0 still (dec_h gate drops beside op 253; op 300 holds at 1)",
       "op 313 page 0 still (dec_h gate drops beside op 254; op 301 holds at 36)")
repall("op 306 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+2==2",
       "op 313 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+900==900")
repall("op 306 page 0 still (nat_h gate drops beside op 253)",
       "op 313 page 0 still (nat_h gate drops beside op 254)")
repall("op 306 page 1 restored, op 289 pinned 36",
       "op 313 page 36 restored, op 289 pinned 36")
repall("op 306 page 1 still (owned dec stamps move nothing here; op 253 falls to 2 beside it, partition 1+1==2)",
       "op 313 page 36 still (owned dec stamps move nothing here; op 254 falls to 136 beside it, partition 36+100==136)")
repall("op 306 page 1 still (owned dec_h stamps move nothing here)",
       "op 313 page 36 still (owned dec_h stamps move nothing here)")
repall("op 306 page 1 still (bg both gate unaffected by owned stamps; op 253 falls to 2 beside it)",
       "op 313 page 36 still (bg both gate unaffected by owned stamps; op 254 falls to 136 beside it)")
repall("op 306 page 1 still (owned nat_h stamps move nothing here)",
       "op 313 page 36 still (owned nat_h stamps move nothing here)")
repall("op 306 page 1 still, op 253 pinned 3",
       "op 313 page 36 still, op 253 pinned 3")
repall("op 312 chrome 0 (chrome bg record not failed; op 306 holds at 1) / page 1 still, partitions 0+1==1 / 0+1==1 chrome",
       "op 313 chrome 0 (chrome bg record not failed; op 307 holds at 72) / page 36 still, partitions 0+72==72 / 0+64==64 chrome")
repall("op 312 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32",
       "op 313 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32")
repall("op 312 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
       "op 313 page 0 restored (records re-registered unstamped at load), partition 0+0==0")
repall("pure-read control: repeated op 306 reads move nothing",
       "pure-read control: repeated op 313 reads move nothing")

dst.write_text(s)
print("wrote", dst, len(s.splitlines()), "lines")
