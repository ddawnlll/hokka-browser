#!/usr/bin/env python3
"""Batch195: transpose fownbothnb judge (op 316 failed owned both natural bytes)
-> fownbothdb (op 317 FAILED owned both decoded bytes). Probe-verified
(probe-batch195.log, 0 MISMATCH): op317+unfailedOwnedBothDec==op311 and
op317+op314==op234 on every stamp. Golden stamps: owned adopted dec 160
(5x8), owned failed dec 84 (3x7), bg failed dec 24 (2x3), chrome owned
failed dec 48 (2x6), chrome bg dec 8 (2x1). Run once; kept as record."""
import pathlib

src = pathlib.Path("judges/multidoc/fownbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/fownbothdb_route_doc_test.c")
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

# ---- fixtures 316 -> 317 + probe ref ----
for a, b in [("cbg316.png", "cbg317.png"), ("page-bg316", "page-bg317"),
             ("bg316.png", "bg317.png"), ("page316.png", "page317.png"),
             ("page2-316.png", "page2-317.png"),
             ("chrome-bg316", "chrome-bg317"),
             ("chrome316.png", "chrome317.png"),
             ("probe-batch194", "probe-batch195")]:
    repall(a, b)

# ---- token swaps (order matters: decoded first) ----
# Target token, scans, charge helper, companion defines.
repall("DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES", "@@@TGT@@@")
# nat_bytes_of helper -> dec_bytes_of (definition + all call sites use nat_bytes_of)
repall("nat_bytes_of", "dec_bytes_of")
# scan fn names
repall("unfailed_owned_both_nat_scan", "@@@USCAN@@@")
repall("failed_owned_both_nat_scan", "@@@OSCAN@@@")
repall("failed_bg_both_nat_scan", "@@@BSCAN@@@")
s = s.replace("@@@OSCAN@@@", "failed_owned_both_dec_scan")
s = s.replace("@@@USCAN@@@", "unfailed_owned_both_dec_scan")
s = s.replace("@@@BSCAN@@@", "failed_bg_both_dec_scan")
s = s.replace("@@@TGT@@@", "DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES")

# ---- dec_bytes_of body: nat_w*nat_h -> dec_w*dec_h ----
rep("""// Probe-verified fixtures (raw/probe-batch195.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""",
"""// Probe-verified fixtures (raw/probe-batch195.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""")
rep("""static uint64_t dec_bytes_of(uint32_t doc_id, uint32_t i) {
    return hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, i, 0, 0) *
           hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, i, 0, 0) * 4ULL;
}""",
"""static uint64_t dec_bytes_of(uint32_t doc_id, uint32_t i) {
    return hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, i, 0, 0) *
           hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, i, 0, 0) * 4ULL;
}""")

# ---- scan comments ----
rep("// Failed owned both-gated natural bytes by per-record scan — cross-check of op 316.",
    "// Failed owned both-gated decoded bytes by per-record scan — cross-check of op 317.")
rep("""// Unfailed owned both-gated natural bytes by per-record scan — partition twin
// vs op 310 (op 316 + this scan == op 310).""",
"""// Unfailed owned both-gated decoded bytes by per-record scan — partition twin
// vs op 311 (op 317 + this scan == op 311).""")
rep("""// Failed background both-gated natural bytes by per-record scan — partition twin
// vs op 233 (op 316 + this scan == op 233; the scan is op 313's gate).""",
"""// Failed background both-gated decoded bytes by per-record scan — partition twin
// vs op 234 (op 317 + this scan == op 234; the scan is op 314's gate).""")

# ---- defines: add companion defines, retarget 316 define ----
rep("""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u""",
"""#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u""")
rep("""// Batch-188 owned both-gated natural bytes (op 310, partition parent).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u""",
"""// Batch-188 owned both-gated natural bytes (op 310).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u
// Batch-189 owned both-gated decoded bytes (op 311, partition parent).
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u""")
rep("""// Batch-191 failed background both-gated natural bytes (op 313, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u""",
"""// Batch-191 failed background both-gated natural bytes (op 313, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u
// Batch-192 failed background both-gated decoded bytes (op 314, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES 314u""")
rep("""// Batch-194 failed owned both-gated natural bytes.
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 316u""",
"""// Batch-194 failed owned both-gated natural bytes (op 316, charge twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES 316u

// Batch-195 failed owned both-gated decoded bytes.
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u""")

# ---- header ----
rep("""// fownbothnb_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 194)""",
"""// fownbothdb_route_doc_test.c — the per-document FAILED owned-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 195)""")
rep("""//   #206 stage 1: op 233 (batch 112) weighs the FAILED records
//   at BOTH dims by natural bytes without the owner split,
//   op 310 (batch 188) weighs the owned records at BOTH dims
//   by natural bytes without the failed split, and op 315
//   (batch 193) counts the FAILED owned records at BOTH dims
//   without weighing them, but no aggregate weighs the FAILED
//   owned records at BOTH dims by natural bytes. A host
//   auditing failed element resources could not weigh how
//   many NATURAL BYTES of them stand fully sized without
//   per-record op-117/118 scans. This sum resolves
//   op 316 + unfailedOwnedBothNat == op 310 and op 316 +
//   op 313 == op 233 on EVERY stamp (pinned 100+0==100
//   beside op 310 at 100 / 0+800==800 / 100+800==900 at the
//   owned-failed stamp, 100+36==136 at the background stamp,
//   64+0==64 in chrome, and falls at the failed-owned
//   dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 restamps beside
//   op 297/op 303 — the gates below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 234 (failed both-gated decoded bytes,
//   ungated by owner) and op 311 (batch 189) weigh the owned
//   records at BOTH dims by decoded bytes without the failed
//   split, op 316 (batch 194) weighs the FAILED owned records
//   at BOTH dims by natural bytes, but no aggregate weighs
//   the FAILED owned records at BOTH dims by decoded bytes.
//   A host auditing failed element resources could not weigh
//   how many DECODED BYTES of them stand fully sized without
//   per-record op-117/118 scans. This sum resolves
//   op 317 + unfailedOwnedBothDec == op 311 and op 317 +
//   op 314 == op 234 on EVERY stamp (pinned 84+160==244 /
//   84+0==84 at the owned-failed stamp, 84+24==108 /
//   84+24==108 at the background stamp, 48+0==48 in chrome,
//   and falls at the failed-owned dec_w 0 / dec_h 0 /
//   nat_w 0 / nat_h 0 restamps beside op 297/op 303 — the
//   gates below). Pure, keyed by nothing.""")
rep("""//       numeric op 316 -> the FAILED OWNED both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging nat_w*nat_h*4 — NO
//                         img_id term — the natural-bytes
//                         twin of `failed_owned_both_image_count`
//                         op 315 on the charge, exactly as
//                         `failed_background_both_natural_image_bytes`
//                         op 313 twins `failed_background_both_image_count`
//                         op 312 on the charge and this sum
//                         twins op 233 on the owned gate;
//                         this sum partitions op 310 with the
//                         unfailed-owned scan and op 233
//                         with op 313)
//   Numeric op 316 is the next free slot after numeric op 315
//   (failed owned both-gated count, batch 193); numeric ops
//   0-315 keep their exact semantics.""",
"""//       numeric op 317 -> the FAILED OWNED both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         failed != 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging dec_w*dec_h*4 — NO
//                         img_id term — the decoded-bytes
//                         twin of `failed_owned_both_natural_image_bytes`
//                         op 316 on the charge, exactly as
//                         `failed_background_both_decoded_image_bytes`
//                         op 314 twins `failed_background_both_natural_image_bytes`
//                         op 313 on the charge and this sum
//                         twins op 234 on the owned gate;
//                         this sum partitions op 311 with the
//                         unfailed-owned scan and op 234
//                         with op 314)
//   Numeric op 317 is the next free slot after numeric op 316
//   (failed owned both-gated natural bytes, batch 194); numeric ops
//   0-316 keep their exact semantics.""")
rep("""op 315 failed owned both-gated count, op 233 failed both-gated
//   natural bytes, op 232 failed both-gated count, op 211""",
"""op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 315 failed owned both-gated count, op 233 failed both-gated
//   natural bytes, op 234 failed both-gated decoded bytes, op 232 failed both-gated count, op 211""")

# ---- partition parents in assertion bodies: op310->op311 (unfailed scan side), op233->op234 (bg scan side) ----
# unfailed scan == OWNED_BOTH_NAT_BYTES -> OWNED_BOTH_DEC_BYTES (all occurrences where unfailed scan precedes)
repall("""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)""")
repall("""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)""")
# bg scan == FAILED_BOTH_NAT_BYTES -> FAILED_BOTH_DEC_BYTES, but ONLY where preceded by failed_bg scan.
# Do targeted replacements per known contexts below via count-checked reps in body edits;
# generic: replace "failed_bg_both_dec_scan(DOC_PAGE) ==\n ... FAILED_BOTH_NAT" patterns.
repall("""failed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)""",
"""failed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)""")
repall("""failed_bg_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)""",
"""failed_bg_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)""")

# ---- body golden values: replace target-value assertions 100->84, 64->48,
#      and partition sums in message strings. Careful: DOC_IMAGE_TOTAL_BOTH_NAT_BYTES==800/900/936 stay.
# Target-equality lines use DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES (already swapped) == 100 / 64 / 0.
repall("DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100",
       "DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84")
repall("DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64",
       "DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48")
# var captures in far-args section compare to page 100/chrome 64
rep("check(page_bg_both == 100 && chrome_bg_both == 64 &&",
    "check(page_bg_both == 84 && chrome_bg_both == 48 &&")
rep('''"out-of-range stamp moves nothing; op 316 ignores arg1/arg2/arg_bytes (100/64); unknown doc answers 0"''',
    '''"out-of-range stamp moves nothing; op 317 ignores arg1/arg2/arg_bytes (84/48); unknown doc answers 0"''')

# ---- message-string partition sums (op316-era numbers) ----
# Fresh / adopted / failed / bg / gates / chrome / lifecycle messages: rewrite individually.
replacements = [
    ('"fresh loads: op 310 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0"',
     '"fresh loads: op 311 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0"'),
    ('"op 316 identical from chrome selection (fresh figures)"',
     '"op 317 identical from chrome selection (fresh figures)"'),
    ('"op 316 identical from page selection (selection-independent)"',
     '"op 317 identical from page selection (selection-independent)"'),
    ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 316 page 0 still (unfailed owned record never weighs here), op 253 pinned 1, partition 0+800==800"',
     '"page idx0 owned adopted img7 nat20x10 dec5x8: op 317 page 0 still (unfailed owned record never weighs here), op 253 pinned 1, partition 0+160==160"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x7: op 316 page 100 (failed owned record weighs here; op 310 holds at 900, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 100+800==900 / 100+0==100"',
     '"page idx1 owned failed img9 nat5x5 dec3x7: op 317 page 84 (failed owned record weighs here; op 311 holds at 244, op 316 weighs 100), op 253 pinned 2, op 211 pinned 1, partitions 84+160==244 / 84+0==84"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x3: op 316 page 100 still (ownerless record never weighs here), op 253 pinned 3, partitions 100+800==900 / 100+36==136"',
     '"page idx2 bg failed img0 nat9x1 dec2x3: op 317 page 84 still (ownerless record never weighs here), op 253 pinned 3, partitions 84+160==244 / 84+24==108"'),
    ('"page idx1 restamped img0: op 316 page 100 still (img_id stamps move nothing here), partition 100+800==900"',
     '"page idx1 restamped img0: op 317 page 84 still (img_id stamps move nothing here), partition 84+160==244"'),
    ('"page idx2 bg adopted img77 not-failed: op 316 page 100 still (bg stamp moves nothing here; op 310 holds at 900), partitions 100+800==900 / 100+0==100"',
     '"page idx2 bg adopted img77 not-failed: op 317 page 84 still (bg stamp moves nothing here; op 311 holds at 244), partitions 84+160==244 / 84+0==84"'),
    ('"page idx2 bg failed img0 nat9x1 dec0x3: op 316 page 100 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 100+800==900"',
     '"page idx2 bg failed img0 nat9x1 dec0x3: op 317 page 84 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 84+160==244"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x0: op 316 page 100 still (ownerless record never weighs here; op 300 holds at 1)"',
     '"page idx2 bg failed img0 nat9x1 dec2x0: op 317 page 84 still (ownerless record never weighs here; op 300 holds at 1)"'),
    ('"page idx2 bg failed img0 nat0x1 dec2x3: op 316 page 100 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 100+800==900"',
     '"page idx2 bg failed img0 nat0x1 dec2x3: op 317 page 84 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 84+160==244"'),
    ('"page idx2 bg failed img0 nat9x0 dec2x3: op 316 page 100 still (ownerless record never weighs here)"',
     '"page idx2 bg failed img0 nat9x0 dec2x3: op 317 page 84 still (ownerless record never weighs here)"'),
    ('"page idx2 bg restored nat9x1 dec2x3: op 316 page 100 still, op 289 pinned 36"',
     '"page idx2 bg restored nat9x1 dec2x3: op 317 page 84 still, op 289 pinned 36"'),
    ('"page idx0 owned img7 nat20x10 dec0x8: op 316 page 100 still (dec gate drops the failed re-stamp here; op 310 falls to 100 beside it), partitions 100+0==100 / 100+36==136"',
     '"page idx0 owned img7 nat20x10 dec0x8: op 317 page 84 still (dec gate drops the failed re-stamp here; op 311 falls to 84 beside it), partitions 84+0==84 / 84+24==108"'),
    ('"page idx0 owned img7 nat20x10 dec5x0: op 316 page 100 (adopted re-stamp drops the owned record here; op 310 holds at 100)"',
     '"page idx0 owned img7 nat20x10 dec5x0: op 317 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)"'),
    ('"page idx0 owned restored nat20x10 dec5x8: op 316 page 100 still (unfailed owned record never weighs here)"',
     '"page idx0 owned restored nat20x10 dec5x8: op 317 page 84 still (unfailed owned record never weighs here)"'),
    ('"page idx0 owned img7 nat0x10 dec5x8: op 316 page 100 still (nat gate drops the failed re-stamp here; op 310 falls to 100 beside it)"',
     '"page idx0 owned img7 nat0x10 dec5x8: op 317 page 84 still (nat gate drops the failed re-stamp here; op 311 falls to 84 beside it)"'),
    ('"page idx0 owned img7 nat20x0 dec5x8: op 316 page 100 (adopted re-stamp drops the owned record here; op 310 holds at 100)"',
     '"page idx0 owned img7 nat20x0 dec5x8: op 317 page 84 (adopted re-stamp drops the owned record here; op 311 holds at 84)"'),
    ('"page idx0 owned restored2 nat20x10 dec5x8: op 316 page 100 still, op 253 pinned 3"',
     '"page idx0 owned restored2 nat20x10 dec5x8: op 317 page 84 still, op 253 pinned 3"'),
    ('"page idx1 owned failed img9 nat5x5 dec0x7: op 316 page 0 (dec gate drops the failed record itself; op 304 holds at 900 beside it), partitions 0+800==800 / 0+36==36"',
     '"page idx1 owned failed img9 nat5x5 dec0x7: op 317 page 0 (dec gate drops the failed record itself; op 304 holds at 900 beside it), partitions 0+160==160 / 0+24==24"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x0: op 316 page 0 still (dec_h gate drops the failed record itself; op 304 holds at 900)"',
     '"page idx1 owned failed img9 nat5x5 dec3x0: op 317 page 0 still (dec_h gate drops the failed record itself; op 304 holds at 900)"'),
    ('"page idx1 owned failed restored nat5x5 dec3x7: op 316 page 100 restored, partition 100+800==900"',
     '"page idx1 owned failed restored nat5x5 dec3x7: op 317 page 84 restored, partition 84+160==244"'),
    ('"page idx1 owned failed img9 nat0x5 dec3x7: op 316 page 0 (nat gate drops the failed record itself), partitions 0+800==800 / 0+36==36"',
     '"page idx1 owned failed img9 nat0x5 dec3x7: op 317 page 0 (nat gate drops the failed record itself), partitions 0+160==160 / 0+24==24"'),
    ('"page idx1 owned failed img9 nat5x0 dec3x7: op 316 page 0 still (nat_h gate drops the failed record itself)"',
     '"page idx1 owned failed img9 nat5x0 dec3x7: op 317 page 0 still (nat_h gate drops the failed record itself)"'),
    ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 316 page 100 restored, partitions 100+800==900 / 100+36==136"',
     '"page idx1 owned failed restored2 nat5x5 dec3x7: op 317 page 84 restored, partitions 84+160==244 / 84+24==108"'),
    ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 316 chrome 64 (failed owned record weighs here; op 313 holds at 0) / page 100 still, partitions 64+0==64 / 64+0==64 chrome"',
     '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 317 chrome 48 (failed owned record weighs here; op 314 holds at 0) / page 84 still, partitions 48+0==48 / 48+0==48 chrome"'),
    ('"page reset: op 316 page 0 (records cleared outright), chrome 64 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32"',
     '"page reset: op 317 page 0 (records cleared outright), chrome 48 still (failed owned record stands); closed-document op 118 answers 0 not NONE_U32"'),
    ('"page reload: op 316 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
     '"page reload: op 317 page 0 restored (records re-registered unstamped at load), partition 0+0==0"'),
    ('"pure-read control: repeated op 316 reads move nothing"',
     '"pure-read control: repeated op 317 reads move nothing"'),
]
for a, b in replacements:
    rep(a, b)

# ---- section comments mentioning op 316 values ----
repall("// 1. Fresh loads: op 316 0/0 (no record at both dims), op 253 0/0,",
       "// 1. Fresh loads: op 317 0/0 (no record at both dims), op 253 0/0,")
repall("// 3. Owned adopted stamp: op 316 holds 0, op 253 climbs to 1.",
       "// 3. Owned adopted stamp: op 317 holds 0, op 253 climbs to 1.")
repall("""    // 4. Owned failed stamp: op 316 climbs to 100, op 253 climbs to 2 (NO failed term on parent).""",
       """    // 4. Owned failed stamp: op 317 climbs to 84, op 253 climbs to 2 (NO failed term on parent).""")
repall("""    // 5. Background stamp (failed, img 0): op 316 holds at 100 (ownerless record""",
       """    // 5. Background stamp (failed, img 0): op 317 holds at 84 (ownerless record""")
rep("""    // 6. Pinning restamps: owned img0 (holds at 100), bg adopted img77 (holds
    //    at 100), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 100 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (holds at 100, the dec gate drops the re-stamp; op 297 falls to 1),""",
"""    // 6. Pinning restamps: owned img0 (holds at 84), bg adopted img77 (holds
    //    at 84), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 84 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (holds at 84, the dec gate drops the re-stamp; op 297 falls to 1),""")

# ---- companion pin updates: op233 pins -> op234 pins where tied to decoded charge ----
# Step 4: FAILED_BOTH_NAT==100 stays (nat charge) -- keep. Step 5: ==136 stays.
# Step 7 chrome: FAILED_BOTH_NAT==64 stays. Add DEC pins in steps 4/5/7 via targeted inserts.
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""")
# Step 6 bg-adopted pin block: FAILED_BG_BOTH_NAT==0 stays; add DEC twin 0 beside it (first occurrence context).
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""")
# Step 6 idx1 dec_w0 pin: FAILED_BOTH_NAT==36 stays; add DEC==24.
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# Step 6 idx1 nat_w0 pin: FAILED_BOTH_NAT==36 (second occurrence shape differs: followed by OWNED_NAT_COUNT)
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

dst.write_text(s)
print(f"wrote {dst} bytes={len(s)}")
