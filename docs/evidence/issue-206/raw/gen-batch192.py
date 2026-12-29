#!/usr/bin/env python3
"""Batch192: transpose fbgbothnb judge (op 313 failed ownerless both natural bytes)
-> fbgbothdb (op 314 FAILED ownerless both decoded bytes). Probe-verified
(probe-batch192.log, 0 MISMATCH): op314+unfailedBgBothDec==op308 and
op314+failedOwnedBothDec==op234 on every stamp. Run once; kept as record."""
import pathlib

src = pathlib.Path("judges/multidoc/fbgbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/fbgbothdb_route_doc_test.c")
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

# ---- fixtures 313 -> 314 ----
for a, b in [("cbg313.png", "cbg314.png"), ("page-bg313", "page-bg314"),
             ("bg313.png", "bg314.png"), ("page313.png", "page314.png"),
             ("page2-313.png", "page2-314.png"),
             ("chrome-bg313", "chrome-bg314"),
             ("chrome313.png", "chrome314.png"),
             ("probe-batch191", "probe-batch192")]:
    repall(a, b)

# ---- target tokens (placeholder swaps) ----
repall("DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES", "@@@TGT@@@")
repall("DOC_IMAGE_FAILED_BOTH_NAT_BYTES", "@@@FP@@@")
repall("DOC_IMAGE_BG_BOTH_NAT_BYTES", "@@@BP@@@")
repall("unfailed_bg_both_nat_bytes_scan", "@@@USCAN@@@")
repall("failed_owned_both_nat_bytes_scan", "@@@OSCAN@@@")
repall("failed_bg_both_nat_bytes_scan", "@@@SCAN@@@")

# ---- scans: natural charge -> decoded charge (ops 115/116) ----
repall("""            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;""",
"""            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;""")
repall("natural bytes by per-record scan", "decoded bytes by per-record scan")
s = s.replace("@@@SCAN@@@", "failed_bg_both_dec_bytes_scan")
s = s.replace("@@@USCAN@@@", "unfailed_bg_both_dec_bytes_scan")
s = s.replace("@@@OSCAN@@@", "failed_owned_both_dec_bytes_scan")
s = s.replace("@@@TGT@@@", "DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES")
s = s.replace("@@@FP@@@", "DOC_IMAGE_FAILED_BOTH_DEC_BYTES")
s = s.replace("@@@BP@@@", "DOC_IMAGE_BG_BOTH_DEC_BYTES")

# scan comment partition parents (charge words already swapped above)
rep("// vs op 307 (op 313 + this scan == op 307).",
    "// vs op 308 (op 314 + this scan == op 308).")
rep("// vs op 233 (op 313 + this scan == op 233).",
    "// vs op 234 (op 314 + this scan == op 234).")
rep("cross-check of op 313.", "cross-check of op 314.")

# ---- numeric pins: target 36 -> 24 (bg stamp dec 2x3) ----
repall("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36",
       "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24")
# failed-parent pins: nat-bytes parent values -> decoded parent values
repall("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_bytes_scan(DOC_PAGE) ==""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_bytes_scan(DOC_PAGE) ==""")
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&""")
rep("""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&""",
"""hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&""")
# adopted-stamp second pin site is covered by the repall above (both ==100 sites become ==84).
# partition parent op307 pins -> op308
rep("""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""",
"""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&""")
rep("""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&""",
"""hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&""")
# far-args pin
rep("""check(page_bg_both == 36 && chrome_bg_both == 0 &&""",
    """check(page_bg_both == 24 && chrome_bg_both == 0 &&""")
rep("arg1/arg2/arg_bytes (36/0)", "arg1/arg2/arg_bytes (24/0)")

# ---- defines ----
rep("""#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 233u""",
"""#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u""")
rep("""// Batch-185 background both-gated natural bytes (op 307, partition parent).
#define DOC_IMAGE_BG_BOTH_DEC_BYTES 307u""",
"""// Batch-185 background both-gated natural bytes (op 307).
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u

// Batch-186 background both-gated decoded bytes (op 308, partition parent).
#define DOC_IMAGE_BG_BOTH_DEC_BYTES 308u""")
rep("""// Batch-191 failed background both-gated natural bytes.
#define DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES 313u""",
"""// Batch-191 failed background both-gated natural bytes (op 313, charge twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u

// Batch-192 failed background both-gated decoded bytes.
#define DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES 314u""")

# ---- header ----
rep("""// fbgbothnb_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 191)""",
"""// fbgbothdb_route_doc_test.c — the per-document FAILED background-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 192)""")
rep("""//   #206 stage 1: op 233 (batch 112) weighs the FAILED records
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
//   beside op 301/op 295 — the gates below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 234 (batch 112) weighs the FAILED records
//   at BOTH dims by decoded bytes without the owner split,
//   op 308 (batch 186) weighs the ownerless records at BOTH
//   dims by decoded bytes without the failed split, but no
//   aggregate weighs the FAILED ownerless records at BOTH
//   dims by decoded bytes. A host auditing failed background
//   resources could not weigh how many decoded bytes of them
//   stand fully sized without per-record op-117/118 scans.
//   This sum resolves op 314 + unfailedBgBothDec == op 308
//   and op 314 + failedOwnedBothDec == op 234 on EVERY stamp
//   (pinned 24+0==24 / 24+84==108 at the bg-failed stamp,
//   0+24==24 / 0+84==84 at the adopted-not-failed stamp
//   beside op 308 holding at 24 — the failed separation —
//   and falls at bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
//   beside op 302/op 296 — the gates below). Pure, keyed by nothing.""")
rep("""//       numeric op 313 -> the FAILED BACKGROUND both-gated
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
//   0-312 keep their exact semantics.""",
"""//       numeric op 314 -> the FAILED BACKGROUND both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense ==
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero — NO
//                         img_id term — each charging
//                         dec_w*dec_h*4 — the failed twin
//                         of `background_both_decoded_image_bytes`
//                         op 308 on the failed word, exactly as
//                         `unfailed_both_decoded_image_bytes`
//                         op 263 twins `total_both_decoded_image_bytes`
//                         op 255 on the failed word and this sum
//                         twins op 234 on the ownerless gate;
//                         this sum partitions op 308 with the
//                         unfailed-ownerless scan and op 234
//                         with the failed-owned scan)
//   Numeric op 314 is the next free slot after numeric op 313
//   (failed background both-gated natural bytes, batch 191); numeric ops
//   0-313 keep their exact semantics.""")
rep("""//   bytes, op 281 decoded-gated decoded bytes, op 307 background both-gated natural bytes, op 233 failed both-gated
//   natural bytes, op 312 failed background both-gated count, op 232 failed""",
"""//   bytes, op 281 decoded-gated decoded bytes, op 308 background both-gated decoded bytes, op 234 failed both-gated
//   decoded bytes, op 313 failed background both-gated natural bytes, op 312 failed background both-gated count, op 232 failed""")

# ---- leg messages ----
repall("op 307 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0",
       "op 308 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0")
repall("op 313 identical from chrome selection (fresh figures)",
       "op 314 identical from chrome selection (fresh figures)")
repall("op 313 identical from page selection (selection-independent)",
       "op 314 identical from page selection (selection-independent)")
repall("op 313 page 0 still (owned record never weighs here), op 253 pinned 1, partition 0+800==800",
       "op 314 page 0 still (owned record never weighs here), op 253 pinned 1, partition 0+160==160")
repall("op 313 page 0 still, op 253 pinned 2, op 211 pinned 1",
       "op 314 page 0 still, op 253 pinned 2, op 211 pinned 1")
repall("op 313 page 36 (failed record still weighs here; no failed term), op 312/op 253 pinned 1/3, partitions 36+0==36 / 36+100==136",
       "op 314 page 24 (failed record still weighs here; no failed term), op 312/op 313/op 253 pinned 1/36/3, partitions 24+0==24 / 24+84==108")
repall("op 313 page 36 still (img_id stamps move nothing here), partition 36+0==36",
       "op 314 page 24 still (img_id stamps move nothing here), partition 24+0==24")
repall("op 313 page 0 (failed word drops the adopted bg record here; op 307 holds at 36), partitions 0+36==36 / 0+100==100",
       "op 314 page 0 (failed word drops the adopted bg record here; op 308 holds at 24), partitions 0+24==24 / 0+84==84")
repall("op 313 page 0 (dec gate drops the bg record here; op 301 holds at 36 beside it, op 294 falls), partition 0+900==900",
       "op 314 page 0 (dec gate drops the bg record here; op 302 holds at 24 beside it, op 294 falls), partition 0+244==244")
repall("op 313 page 0 still (dec_h gate drops beside op 254; op 301 holds at 36)",
       "op 314 page 0 still (dec_h gate drops beside op 255; op 302 holds at 24)")
repall("op 313 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+900==900",
       "op 314 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+244==244")
repall("op 313 page 0 still (nat_h gate drops beside op 254)",
       "op 314 page 0 still (nat_h gate drops beside op 255)")
repall("op 313 page 36 restored, op 289 pinned 36",
       "op 314 page 24 restored, op 289 pinned 36")
repall("op 313 page 36 still (owned dec stamps move nothing here; op 254 falls to 136 beside it, partition 36+100==136)",
       "op 314 page 24 still (owned dec stamps move nothing here; op 255 falls to 108 beside it, partition 24+84==108)")
repall("op 313 page 36 still (owned dec_h stamps move nothing here)",
       "op 314 page 24 still (owned dec_h stamps move nothing here)")
repall("op 313 page 36 still (bg both gate unaffected by owned stamps; op 254 falls to 136 beside it)",
       "op 314 page 24 still (bg both gate unaffected by owned stamps; op 255 falls to 108 beside it)")
repall("op 313 page 36 still (owned nat_h stamps move nothing here)",
       "op 314 page 24 still (owned nat_h stamps move nothing here)")
repall("op 313 page 36 still, op 253 pinned 3",
       "op 314 page 24 still, op 253 pinned 3")
repall("op 313 chrome 0 (chrome bg record not failed; op 307 holds at 72) / page 36 still, partitions 0+72==72 / 0+64==64 chrome",
       "op 314 chrome 0 (chrome bg record not failed; op 308 holds at 8) / page 24 still, partitions 0+8==8 / 0+48==48 chrome")
repall("op 313 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32",
       "op 314 page 0 (records cleared outright), chrome 0 still (chrome bg record not failed); closed-document op 118 answers 0 not NONE_U32")
repall("op 313 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
       "op 314 page 0 restored (records re-registered unstamped at load), partition 0+0==0")
repall("pure-read control: repeated op 313 reads move nothing",
       "pure-read control: repeated op 314 reads move nothing")
# remaining op-313 mentions in comments that now describe target stay; fix leg1 comment header
repall("// 1. Fresh loads: op 313 0/0", "// 1. Fresh loads: op 314 0/0")
repall("// 5. Background stamp (failed, img 0): op 313 climbs to 36", "// 5. Background stamp (failed, img 0): op 314 climbs to 24")

dst.write_text(s)
print("wrote", dst, len(s.splitlines()), "lines")
