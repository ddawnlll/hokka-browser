#!/usr/bin/env python3
"""Batch201 RED judge generator: transpose ubgbothnb (batch200, op322 natural bytes)
to ubgbothdb (op323 decoded bytes). Pure textual transpose, verified by
asserts on every replacement count. The stamp sequence, companion pins
that do not involve the target op, and lifecycle are carried over from
the verified batch200 judge; only the target-op figure and its scan /
partition parents change:
  op322 nat bytes -> op323 dec bytes; op313 -> op314; op307 -> op308;
  op319 -> op320; op262 -> op263; 36 -> 24 (page bg), 72 -> 8 (chrome bg).
Fresh cores are probe-verified in probe-batch201.log (page 1589 / chrome 1494).
"""
import pathlib

src = pathlib.Path("judges/multidoc/ubgbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ubgbothdb_route_doc_test.c")
s = src.read_text()

def rep(old, new, count=None):
    global s
    n = s.count(old)
    assert n >= 1, f"not found: {old[:90]!r}"
    if count is not None:
        assert n == count, f"count {n} != {count} for {old[:90]!r}"
    s = s.replace(old, new)
    print(f"replaced x{n}: {old[:70]!r}")

# ---- fixture titles must match probe-batch201.c ----
rep("page-bg322", "page-bg323")
rep("chrome-bg322", "chrome-bg323")
rep("cbg322.png", "cbg323.png")
rep("bg322.png", "bg323.png")
rep("page322.png", "page323.png")
rep("page2-322.png", "page2-323.png")
rep("chrome322.png", "chrome323.png")

# ---- op-number defines: add 308/263, retarget 322->323, keep 307/313/319/262 ----
rep("""#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u
#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u""",
    """#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u
#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u
#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u""")
rep("""// Batch-185 background both-gated natural bytes (op 307, partition parent).
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u""",
    """// Batch-185 background both-gated natural bytes (op 307, partition parent).
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u
// Batch-186 background both-gated decoded bytes (op 308, partition parent).
#define DOC_IMAGE_BG_BOTH_DEC_BYTES 308u""")
rep("""// Batch-197 unfailed owned both-gated natural bytes (op 319, partition twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u""",
    """// Batch-197 unfailed owned both-gated natural bytes (op 319, partition twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u
// Batch-198 unfailed owned both-gated decoded bytes (op 320, partition twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 320u""")
rep("""// Batch-200 unfailed background both-gated natural bytes.
#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u""",
    """// Batch-200 unfailed background both-gated natural bytes (op 322).
#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u

// Batch-201 unfailed background both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u""")

rep("DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE")
rep("DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME")
rep("DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_UNKNOWN", "DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_UNKNOWN")

# ---- scans: natural-bytes scans -> decoded-bytes scans ----
rep("// Probe-verified fixtures (raw/probe-batch200.c): page bg idx2,",
    "// Probe-verified fixtures (raw/probe-batch201.c): page bg idx2,")
rep("""// Unfailed background both-gated natural bytes by per-record scan —
// cross-check of op 322. (also partition twin vs op 262:
// op 322 + op 319 == op 262).""",
    """// Unfailed background both-gated decoded bytes by per-record scan —
// cross-check of op 323. (also partition twin vs op 263:
// op 323 + op 320 == op 263).""")
rep("""// Failed background both-gated natural bytes by per-record scan —
// partition twin vs op 307 (op 322 + this scan == op 307; the scan is
// op 313's gate).""",
    """// Failed background both-gated decoded bytes by per-record scan —
// partition twin vs op 308 (op 323 + this scan == op 308; the scan is
// op 314's gate).""")
rep("unfailed_bg_both_nb_scan", "unfailed_bg_both_db_scan")
rep("failed_bg_both_nb_scan", "failed_bg_both_db_scan")
# scan bodies: nat_w*nat_h*4 -> dec_w*dec_h*4 (both bg scans only)
rep("""            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;""",
    """            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;""", 2)

# ---- header comment (lines 1-77) : rewrite op322->op323 narrative ----
p = s.index("#include <stdint.h>")
head, tail = s[:p], s[p:]
head_ = head
for old, new in [
    ("ubgbothnb_route_doc_test.c — the per-document UNFAILED background-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 200)",
     "ubgbothdb_route_doc_test.c — the per-document UNFAILED background-image\n//            BOTH-GATED DECODED BYTES resolve in the named document (batch 201)"),
    ("//   #206 stage 1: op 307 (batch 185) weighs the background records\n//   at BOTH dims without the failed split, op 313 (batch 191)\n//   weighs the FAILED background records at BOTH dims, op 262\n//   weighs the unfailed records at BOTH dims without the owner\n//   split, and op 319 (batch 197) weighs the unfailed OWNED\n//   records at BOTH dims, but no aggregate weighs the UNFAILED\n//   background records at BOTH dims. A host auditing live\n//   element resources could not weigh how many bytes of them\n//   stand fully sized and unfailed without per-record\n//   op-113/114/115/116/117/118 scans. This sum resolves\n//   op 322 + op 313 == op 307 and op 322 + op 319 == op 262 on\n//   EVERY stamp (pinned 0+0==0 fresh and at the owned stamps,\n//   0+36==36 at the background-failed stamp, 36+0==36 at the\n//   background-adopted stamp with 36+800==836 vs op 262,\n//   72+0==72 in chrome, and falls at the bg idx2 dec_w 0 /\n//   dec_h 0 / nat_w 0 / nat_h 0 failed restamps beside op 300/\n//   op 294 — the gates below). Pure, keyed by nothing.",
     "//   #206 stage 1: op 308 (batch 186) weighs the background records\n//   at BOTH dims by decoded bytes without the failed split,\n//   op 314 (batch 192) weighs the FAILED background records\n//   at BOTH dims by decoded bytes, op 263 weighs the unfailed\n//   records at BOTH dims by decoded bytes without the owner\n//   split, and op 320 (batch 198) weighs the unfailed OWNED\n//   records at BOTH dims by decoded bytes, but no aggregate\n//   weighs the UNFAILED background records at BOTH dims by\n//   decoded bytes. A host auditing live element resources\n//   could not weigh how many DECODED BYTES of them stand\n//   fully sized and unfailed without per-record\n//   op-113/114/115/116/117/118 scans. This sum resolves\n//   op 323 + op 314 == op 308 and op 323 + op 320 == op 263 on\n//   EVERY stamp (pinned 0+0==0 fresh and at the owned stamps,\n//   0+24==24 at the background-failed stamp, 24+0==24 at the\n//   background-adopted stamp with 24+160==184 vs op 263,\n//   8+0==8 in chrome, and falls at the bg idx2 dec_w 0 /\n//   dec_h 0 / nat_w 0 / nat_h 0 failed restamps beside op 300/\n//   op 294 — the gates below). Pure, keyed by nothing."),
    ("//       numeric op 322 -> the UNFAILED background both-gated\n//                         NATURAL BYTES of the document\n//                         `doc_id` names (records with\n//                         failed == 0 AND dom_dense ==\n//                         NONE_U32 AND nat_w/nat_h AND\n//                         dec_w/dec_h all nonzero, each\n//                         charging nat_w*nat_h*4 — NO\n//                         img_id term — the unfailed-background\n//                         natural-bytes twin of\n//                         `background_both_natural_image_bytes`\n//                         op 307 on the failed word, exactly as\n//                         `failed_background_both_natural_image_bytes`\n//                         op 313 twins op 307 on the failed word and\n//                         this sum twins `unfailed_owned_both_natural_image_bytes`\n//                         op 319 (batch 197) on the owner gate;\n//                         this sum partitions op 307 with op 313\n//                         and op 262 with op 319)",
     "//       numeric op 323 -> the UNFAILED background both-gated\n//                         DECODED BYTES of the document\n//                         `doc_id` names (records with\n//                         failed == 0 AND dom_dense ==\n//                         NONE_U32 AND nat_w/nat_h AND\n//                         dec_w/dec_h all nonzero, each\n//                         charging dec_w*dec_h*4 — NO\n//                         img_id term — the decoded-bytes\n//                         twin of `unfailed_background_both_natural_image_bytes`\n//                         op 322 (batch 200) on the charge,\n//                         exactly as `failed_background_both_decoded_image_bytes`\n//                         op 314 (batch 192) twins\n//                         `failed_background_both_natural_image_bytes`\n//                         op 313 on the charge and this sum\n//                         twins op 314 on the failed word —\n//                         the unfailed-background twin of op 308;\n//                         this sum twins\n//                         `unfailed_owned_both_decoded_image_bytes`\n//                         op 320 (batch 198) on the owner gate;\n//                         this sum partitions op 308 with op 314\n//                         and op 263 with op 320)"),
    ("//   Numeric op 322 is the next free slot after numeric op 321\n//   (unfailed background both-gated count, batch 199); numeric ops\n//   0-321 keep their exact semantics.",
     "//   Numeric op 323 is the next free slot after numeric op 322\n//   (unfailed background both-gated natural bytes, batch 200);\n//   numeric ops 0-322 keep their exact semantics."),
    ("op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 320 unfailed owned both-gated decoded bytes, op 321 unfailed background both-gated count), far-args identity,",
     "op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 320 unfailed owned both-gated decoded bytes, op 321 unfailed background both-gated count, op 322 unfailed background both-gated natural bytes), far-args identity,"),
]:
    assert head_.count(old) == 1, f"header not found x{head_.count(old)}: {old[:80]!r}"
    head_ = head_.replace(old, new)
s = head_ + tail

# ---- body: target-op figures. Page bg adopted stamp: 36 -> 24. Chrome: 72 -> 8.
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""",
    """        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&""")
rep("""        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&""",
    """        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&""")
rep("""        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 0 && chrome_bg_both == 72 &&""",
    """        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 0 && chrome_bg_both == 8 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
    """        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
    """        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

# ---- partition parents in code: op313->op314 is already a needed pin (keep);
# op307 nat macro -> op308 dec macro in the two partition checksites that
# currently read BG_BOTH_NAT with the renamed target; op319 -> op320;
# op262 -> op263. The FAILED_BG_BOTH_NAT pins stay (companion pins).
rep("DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE")
rep("DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME")
rep("DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE")
rep("DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME")
rep("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE")
rep("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_CHROME")

# ---- string labels: transpose target-op numbers/figures ----
for old, new in [
    ('"fresh loads: op 322 page 0 / chrome 0 (no both dims yet), op 307 pinned 0/0, op 319 pinned 0/0, partitions 0+0==0 / 0+0==0 and 0+0==0"',
     '"fresh loads: op 323 page 0 / chrome 0 (no both dims yet), op 308 pinned 0/0, op 320 pinned 0/0, partitions 0+0==0 / 0+0==0 and 0+0==0"'),
    ('"op 322 identical from chrome selection (fresh figures)"',
     '"op 323 identical from chrome selection (fresh figures)"'),
    ('"op 322 identical from page selection (selection-independent)"',
     '"op 323 identical from page selection (selection-independent)"'),
    ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 322 page 0 still (owned record never weighs here; op 319 weighs 800), op 253 pinned 1, partitions 0+0==0 / 0+800==800"',
     '"page idx0 owned adopted img7 nat20x10 dec5x8: op 323 page 0 still (owned record never weighs here; op 320 weighs 160), op 253 pinned 1, partitions 0+0==0 / 0+160==160"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x7: op 322 page 0 still (owned records never weigh here; op 319 holds at 800, op 309 holds at 2, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 0+0==0 / 0+800==800"',
     '"page idx1 owned failed img9 nat5x5 dec3x7: op 323 page 0 still (owned records never weigh here; op 320 holds at 160, op 309 holds at 2, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 0+0==0 / 0+160==160"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x3: op 322 page 0 still (failed gate drops the bg record here; op 313 weighs 36), op 253 pinned 3, partitions 0+36==36 / 0+800==800"',
     '"page idx2 bg failed img0 nat9x1 dec2x3: op 323 page 0 still (failed gate drops the bg record here; op 314 weighs 24), op 253 pinned 3, partitions 0+24==24 / 0+160==160"'),
    ('"page idx1 restamped img0: op 322 page 0 still (img_id stamps move nothing here), partitions 0+36==36 / 0+800==800"',
     '"page idx1 restamped img0: op 323 page 0 still (img_id stamps move nothing here), partitions 0+24==24 / 0+160==160"'),
    ('"page idx2 bg adopted img77 not-failed: op 322 page 36 (unfailed bg record weighs here; op 313 falls to 0, op 319 holds at 800), partitions 36+0==36 / 36+800==836"',
     '"page idx2 bg adopted img77 not-failed: op 323 page 24 (unfailed bg record weighs here; op 314 falls to 0, op 320 holds at 160), partitions 24+0==24 / 24+160==184"'),
    ('"page idx2 bg failed img0 nat9x1 dec0x3: op 322 page 0 (dec gate drops the failed re-stamp here; op 300 holds at 1 beside it, op 294 falls), partitions 0+0==0 / 0+800==800"',
     '"page idx2 bg failed img0 nat9x1 dec0x3: op 323 page 0 (dec gate drops the failed re-stamp here; op 300 holds at 1 beside it, op 294 falls), partitions 0+0==0 / 0+160==160"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x0: op 322 page 0 still (dec_h gate drops the failed re-stamp here; op 300 holds at 1)"',
     '"page idx2 bg failed img0 nat9x1 dec2x0: op 323 page 0 still (dec_h gate drops the failed re-stamp here; op 300 holds at 1)"'),
    ('"page idx2 bg failed img0 nat0x1 dec2x3: op 322 page 0 still (nat gate drops the failed re-stamp here; op 288 holds at 1, op 294 holds at 1), partitions 0+0==0 / 0+800==800"',
     '"page idx2 bg failed img0 nat0x1 dec2x3: op 323 page 0 still (nat gate drops the failed re-stamp here; op 288 holds at 1, op 294 holds at 1), partitions 0+0==0 / 0+160==160"'),
    ('"page idx2 bg failed img0 nat9x0 dec2x3: op 322 page 0 still (nat_h gate drops the failed re-stamp here)"',
     '"page idx2 bg failed img0 nat9x0 dec2x3: op 323 page 0 still (nat_h gate drops the failed re-stamp here)"'),
    ('"page idx2 bg restored nat9x1 dec2x3: op 322 page 0 still (failed stamp stands), op 289 pinned 36, partitions 0+36==36 / 0+800==800"',
     '"page idx2 bg restored nat9x1 dec2x3: op 323 page 0 still (failed stamp stands), op 289 pinned 36, partitions 0+24==24 / 0+160==160"'),
    ('"page idx0 owned img7 nat20x10 dec0x8: op 322 page 0 still (owned stamps move nothing here; op 319 falls to 0, op 309 falls to 1), partitions 0+36==36 / 0+0==0"',
     '"page idx0 owned img7 nat20x10 dec0x8: op 323 page 0 still (owned stamps move nothing here; op 320 falls to 0, op 309 falls to 1), partitions 0+24==24 / 0+0==0"'),
    ('"page idx0 owned img7 nat20x10 dec5x0: op 322 page 0 still (owned stamps move nothing here; op 309 holds at 1)"',
     '"page idx0 owned img7 nat20x10 dec5x0: op 323 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
    ('"page idx0 owned restored nat20x10 dec5x8: op 322 page 0 still (owned restored weighs in op 319, not here)"',
     '"page idx0 owned restored nat20x10 dec5x8: op 323 page 0 still (owned restored weighs in op 320, not here)"'),
    ('"page idx0 owned img7 nat0x10 dec5x8: op 322 page 0 still (owned stamps move nothing here; op 309 falls to 1 beside it)"',
     '"page idx0 owned img7 nat0x10 dec5x8: op 323 page 0 still (owned stamps move nothing here; op 309 falls to 1 beside it)"'),
    ('"page idx0 owned img7 nat20x0 dec5x8: op 322 page 0 still (owned stamps move nothing here; op 309 holds at 1)"',
     '"page idx0 owned img7 nat20x0 dec5x8: op 323 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
    ('"page idx0 owned restored2 nat20x10 dec5x8: op 322 page 0 still, op 253 pinned 3"',
     '"page idx0 owned restored2 nat20x10 dec5x8: op 323 page 0 still, op 253 pinned 3"'),
    ('"page idx1 owned failed img9 nat5x5 dec0x7: op 322 page 0 still (owned stamps move nothing here; op 304 holds at 900 beside it), partitions 0+36==36 / 0+800==800"',
     '"page idx1 owned failed img9 nat5x5 dec0x7: op 323 page 0 still (owned stamps move nothing here; op 304 holds at 900 beside it), partitions 0+24==24 / 0+160==160"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x0: op 322 page 0 still (owned stamps move nothing here; op 304 holds at 900)"',
     '"page idx1 owned failed img9 nat5x5 dec3x0: op 323 page 0 still (owned stamps move nothing here; op 304 holds at 900)"'),
    ('"page idx1 owned failed restored nat5x5 dec3x7: op 322 page 0 still, partitions 0+36==36 / 0+800==800"',
     '"page idx1 owned failed restored nat5x5 dec3x7: op 323 page 0 still, partitions 0+24==24 / 0+160==160"'),
    ('"page idx1 owned failed img9 nat0x5 dec3x7: op 322 page 0 still (owned stamps move nothing here), partitions 0+36==36 / 0+800==800"',
     '"page idx1 owned failed img9 nat0x5 dec3x7: op 323 page 0 still (owned stamps move nothing here), partitions 0+24==24 / 0+160==160"'),
    ('"page idx1 owned failed img9 nat5x0 dec3x7: op 322 page 0 still (owned stamps move nothing here)"',
     '"page idx1 owned failed img9 nat5x0 dec3x7: op 323 page 0 still (owned stamps move nothing here)"'),
    ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 322 page 0 still, partitions 0+36==36 / 0+800==800"',
     '"page idx1 owned failed restored2 nat5x5 dec3x7: op 323 page 0 still, partitions 0+24==24 / 0+160==160"'),
    ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 322 chrome 72 (unfailed bg record weighs here; op 319 chrome 0, op 309 holds at 1, op 315 counts 1), op 322 page 0 still, partitions 72+0==72 / 72+0==72 chrome"',
     '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 323 chrome 8 (unfailed bg record weighs here; op 320 chrome 0, op 309 holds at 1, op 315 counts 1), op 323 page 0 still, partitions 8+0==8 / 8+0==8 chrome"'),
    ('"out-of-range stamp moves nothing; op 322 ignores arg1/arg2/arg_bytes (0/72); unknown doc answers 0"',
     '"out-of-range stamp moves nothing; op 323 ignores arg1/arg2/arg_bytes (0/8); unknown doc answers 0"'),
    ('"page reset: op 322 page 0 (records cleared outright), chrome 72 still; closed-document op 118 answers 0 not NONE_U32"',
     '"page reset: op 323 page 0 (records cleared outright), chrome 8 still; closed-document op 118 answers 0 not NONE_U32"'),
    ('"page reload: op 322 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"',
     '"page reload: op 323 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"'),
    ('"pure-read control: repeated op 322 reads move nothing"',
     '"pure-read control: repeated op 323 reads move nothing"'),
]:
    rep(old, new)

# ---- in-code comments mentioning the target op / partitions ----
for old, new in [
    ("// 1. Fresh loads: op 322 0/0 (no record at both dims), op 253 0/0,",
     "// 1. Fresh loads: op 323 0/0 (no record at both dims), op 253 0/0,"),
    ("// 3. Owned adopted stamp: op 322 holds at 0 (owned), op 253 climbs to 1, op 319 to 800.",
     "// 3. Owned adopted stamp: op 323 holds at 0 (owned), op 253 climbs to 1, op 320 to 160."),
    ("// 4. Owned failed stamp: op 322 holds at 0, op 253 climbs to 2.",
     "// 4. Owned failed stamp: op 323 holds at 0, op 253 climbs to 2."),
    ("// 5. Background stamp (failed, img 0): op 322 holds at 0 (failed word\n    //    drops it here), op 253 to 3, op 313 weighs 36 beside it.",
     "// 5. Background stamp (failed, img 0): op 323 holds at 0 (failed word\n    //    drops it here), op 253 to 3, op 314 weighs 24 beside it."),
    ("""// 6. Pinning restamps: owned img0 (holds at 0), bg adopted img77 (climbs
    //    to 36 — the unfailed bg record weighs here; op 313 falls to 0),
    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed (fall to 0 — the
    //    gates drop the re-stamp), bg restored-failed (holds at 0), owned
    //    idx0 dec/nat zero restamps (hold at 0 — owned stamps move nothing
    //    here; op 319 falls to 0 beside it), owned restores (hold), then
    //    the failed-owned idx1 dec/nat zero restamps (hold) + restores.""",
     """// 6. Pinning restamps: owned img0 (holds at 0), bg adopted img77 (climbs
    //    to 24 — the unfailed bg record weighs here; op 314 falls to 0),
    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed (fall to 0 — the
    //    gates drop the re-stamp), bg restored-failed (holds at 0), owned
    //    idx0 dec/nat zero restamps (hold at 0 — owned stamps move nothing
    //    here; op 320 falls to 0 beside it), owned restores (hold), then
    //    the failed-owned idx1 dec/nat zero restamps (hold) + restores."""),
]:
    rep(old, new)

assert "322" not in s.split("#include <stdint.h>", 1)[1].replace("op 322 unfailed background both-gated natural bytes", "").replace("natural bytes (op 322)", "").replace("322u", ""), \
    "leftover 322 in body"
assert "DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE" not in s
assert "DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME" not in s
assert "ubgbothnb" not in s
dst.write_text(s)
print(f"wrote {dst} ({len(s.splitlines())} lines)")
