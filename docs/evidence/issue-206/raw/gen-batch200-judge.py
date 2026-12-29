#!/usr/bin/env python3
"""Batch200 RED judge generator: transpose ubgbothc (batch199, op321 count)
to ubgbothnb (op322 natural bytes). Pure textual transpose, verified by
asserts on every replacement count. The stamp sequence, companion pins
that do not involve the target op, and lifecycle are carried over from
the verified batch199 judge; only the target-op figure and its scan /
partition parents change:
  op321 count -> op322 nat bytes; op312 -> op313; op306 -> op307;
  op318 -> op319; op261 -> op262; 1 -> 36 (page bg), 1 -> 72 (chrome bg).
Fresh cores are probe-verified in probe-batch200.log (page 1589 / chrome 1494).
"""
import pathlib

src = pathlib.Path("judges/multidoc/ubgbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ubgbothnb_route_doc_test.c")
s = src.read_text()

def rep(old, new, count=None):
    global s
    n = s.count(old)
    assert n >= 1, f"not found: {old[:90]!r}"
    if count is not None:
        assert n == count, f"count {n} != {count} for {old[:90]!r}"
    s = s.replace(old, new)
    print(f"replaced x{n}: {old[:70]!r}")

# ---- fixture titles must match probe-batch200.c ----
rep("page-bg321", "page-bg322")
rep("chrome-bg321", "chrome-bg322")
rep("cbg321.png", "cbg322.png")
rep("bg321.png", "bg322.png")
rep("page321.png", "page322.png")
rep("page2-321.png", "page2-322.png")
rep("chrome321.png", "chrome322.png")

# ---- op-number defines: add 307/313/319/262 neighbours, retarget 321->322 ----
rep("""#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u""",
    """#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u
#define DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES 262u""")
rep("""// Batch-184 background both-gated count (op 306).
#define DOC_IMAGE_BG_BOTH_COUNT 306u""",
    """// Batch-184 background both-gated count (op 306).
#define DOC_IMAGE_BG_BOTH_COUNT 306u
// Batch-185 background both-gated natural bytes (op 307, partition parent).
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u""")
rep("""// Batch-191 failed background both-gated natural bytes (op 313, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u""",
    """// Batch-191 failed background both-gated natural bytes (op 313, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u""")
rep("""// Batch-199 unfailed background both-gated count.
#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 321u""",
    """// Batch-197 unfailed owned both-gated natural bytes (op 319, partition twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u

// Batch-200 unfailed background both-gated natural bytes.
#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u""")

# The batch199 judge defines op321 as DOC_IMAGE_UNFAILED_BG_BOTH_COUNT;
# rename the macro to the new name/number everywhere it is used.
rep("DOC_IMAGE_UNFAILED_BG_BOTH_COUNT", "DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES")

# ---- scans: count scans -> natural-bytes scans ----
rep("// Probe-verified fixtures (raw/probe-batch199.c): page bg idx2,",
    "// Probe-verified fixtures (raw/probe-batch200.c): page bg idx2,")
rep("""// Unfailed background both-gated count by per-record scan — cross-check of op 321.
// (also partition twin vs op 261: op 321 + op 318 == op 261).""",
    """// Unfailed background both-gated natural bytes by per-record scan —
// cross-check of op 322. (also partition twin vs op 262:
// op 322 + op 319 == op 262).""")
rep("""// Failed background both-gated count by per-record scan — partition twin
// vs op 306 (op 321 + this scan == op 306; the scan is op 312's gate).""",
    """// Failed background both-gated natural bytes by per-record scan —
// partition twin vs op 307 (op 322 + this scan == op 307; the scan is
// op 313's gate).""")
rep("unfailed_bg_both_cnt_scan", "unfailed_bg_both_nb_scan")
rep("failed_bg_both_cnt_scan", "failed_bg_both_nb_scan")
# scan bodies: count 1 -> nat_w*nat_h*4 (both bg scans only)
rep("""static uint64_t unfailed_bg_both_nb_scan(uint32_t doc_id) {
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
}""",
    """static uint64_t unfailed_bg_both_nb_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}""")
rep("""static uint64_t failed_bg_both_nb_scan(uint32_t doc_id) {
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
}""",
    """static uint64_t failed_bg_both_nb_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}""")

# ---- header comment (lines 1-77) : rewrite op321->op322 narrative ----
p = s.index("#include <stdint.h>")
head, tail = s[:p], s[p:]
head_ = head
for old, new in [
    ("ubgbothc_route_doc_test.c — the per-document UNFAILED background-image\n//            BOTH-GATED COUNT resolve in the named document (batch 199)",
     "ubgbothnb_route_doc_test.c — the per-document UNFAILED background-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 200)"),
    ("//   #206 stage 1: op 306 (batch 184) counts the background records\n//   at BOTH dims without the failed split, op 312 (batch 190)\n//   counts the FAILED background records at BOTH dims, op 261\n//   counts the unfailed records at BOTH dims without the owner\n//   split, and op 318 (batch 196) counts the unfailed OWNED\n//   records at BOTH dims, but no aggregate counts the UNFAILED\n//   background records at BOTH dims. A host auditing live\n//   element resources could not count how many of them stand\n//   fully sized and unfailed without per-record op-117/118\n//   scans. This count resolves op 321 + op 312 == op 306 and\n//   op 321 + op 318 == op 261 on EVERY stamp (pinned 0+0==0\n//   fresh and at the owned stamps, 0+1==1 at the background-\n//   failed stamp, 1+0==1 at the background-adopted stamp with\n//   1+1==2 vs op 261, 1+0==1 in chrome, and falls at the bg\n//   idx2 dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed restamps\n//   beside op 300/op 294 — the gates below). Pure, keyed by\n//   nothing.",
     "//   #206 stage 1: op 307 (batch 185) weighs the background records\n//   at BOTH dims without the failed split, op 313 (batch 191)\n//   weighs the FAILED background records at BOTH dims, op 262\n//   weighs the unfailed records at BOTH dims without the owner\n//   split, and op 319 (batch 197) weighs the unfailed OWNED\n//   records at BOTH dims, but no aggregate weighs the UNFAILED\n//   background records at BOTH dims. A host auditing live\n//   element resources could not weigh how many bytes of them\n//   stand fully sized and unfailed without per-record\n//   op-113/114/115/116/117/118 scans. This sum resolves\n//   op 322 + op 313 == op 307 and op 322 + op 319 == op 262 on\n//   EVERY stamp (pinned 0+0==0 fresh and at the owned stamps,\n//   0+36==36 at the background-failed stamp, 36+0==36 at the\n//   background-adopted stamp with 36+800==836 vs op 262,\n//   72+0==72 in chrome, and falls at the bg idx2 dec_w 0 /\n//   dec_h 0 / nat_w 0 / nat_h 0 failed restamps beside op 300/\n//   op 294 — the gates below). Pure, keyed by nothing."),
    ("//       numeric op 321 -> the UNFAILED background both-gated\n//                         COUNT of the document\n//                         `doc_id` names (records with\n//                         failed == 0 AND dom_dense ==\n//                         NONE_U32 AND nat_w/nat_h AND\n//                         dec_w/dec_h all nonzero — NO\n//                         img_id term — the unfailed-background\n//                         count twin of `background_both_image_count`\n//                         op 306 on the failed word, exactly as\n//                         `failed_background_both_image_count` op 312\n//                         twins op 306 on the failed word and\n//                         this count twins `unfailed_owned_both_image_count`\n//                         op 318 (batch 196) on the owner gate;\n//                         this count partitions op 306 with op 312\n//                         and op 261 with op 318)",
     "//       numeric op 322 -> the UNFAILED background both-gated\n//                         NATURAL BYTES of the document\n//                         `doc_id` names (records with\n//                         failed == 0 AND dom_dense ==\n//                         NONE_U32 AND nat_w/nat_h AND\n//                         dec_w/dec_h all nonzero, each\n//                         charging nat_w*nat_h*4 — NO\n//                         img_id term — the unfailed-background\n//                         natural-bytes twin of\n//                         `background_both_natural_image_bytes`\n//                         op 307 on the failed word, exactly as\n//                         `failed_background_both_natural_image_bytes`\n//                         op 313 twins op 307 on the failed word and\n//                         this sum twins `unfailed_owned_both_natural_image_bytes`\n//                         op 319 (batch 197) on the owner gate;\n//                         this sum partitions op 307 with op 313\n//                         and op 262 with op 319)"),
    ("//   Numeric op 321 is the next free slot after numeric op 320\n//   (unfailed owned both-gated decoded bytes, batch 198); numeric ops\n//   0-320 keep their exact semantics.",
     "//   Numeric op 322 is the next free slot after numeric op 321\n//   (unfailed background both-gated count, batch 199); numeric ops\n//   0-321 keep their exact semantics."),
    ("op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 320 unfailed owned both-gated decoded bytes), far-args identity,",
     "op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 320 unfailed owned both-gated decoded bytes, op 321 unfailed background both-gated count), far-args identity,"),
]:
    assert head_.count(old) == 1, f"header not found x{head_.count(old)}: {old[:80]!r}"
    head_ = head_.replace(old, new)
s = head_ + tail

# ---- body: target-op figures. Page bg adopted stamp: 1 -> 36. Chrome: 1 -> 72.
# In-code (non-string) comparisons against the renamed macro.
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&""",
    """        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&""")
rep("""        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&""",
    """        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&""")
rep("""        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 0 && chrome_bg_both == 1 &&""",
    """        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 0 && chrome_bg_both == 72 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
    """        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
    """        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

# ---- partition parents in code: op312->op313 handled via macro names already;
# op306 count macro -> op307 nat macro; op318 -> op319; op261 -> op262.
rep("DOC_IMAGE_FAILED_BG_BOTH_COUNT", "DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES", 0) if False else None
# NOTE batch200 fix (post-RED): the blanket rename above also hit the
# op-312 define; restore it below after generation (see judge patch).
rep("DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE", "DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE")
rep("DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME", "DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME")
rep("DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE", "DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE")
rep("DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_CHROME", "DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME")
rep("DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE", "DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_PAGE")
rep("DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME", "DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES, DOC_CHROME")

# ---- string labels: transpose target-op numbers/figures ----
for old, new in [
    ('"fresh loads: op 321 page 0 / chrome 0 (no both dims yet), op 306 pinned 0/0, op 318 pinned 0/0, partitions 0+0==0 / 0+0==0 and 0+0==0"',
     '"fresh loads: op 322 page 0 / chrome 0 (no both dims yet), op 307 pinned 0/0, op 319 pinned 0/0, partitions 0+0==0 / 0+0==0 and 0+0==0"'),
    ('"op 321 identical from chrome selection (fresh figures)"',
     '"op 322 identical from chrome selection (fresh figures)"'),
    ('"op 321 identical from page selection (selection-independent)"',
     '"op 322 identical from page selection (selection-independent)"'),
    ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 321 page 0 still (owned record never counts here; op 318 counts 1), op 253 pinned 1, partitions 0+0==0 / 0+1==1"',
     '"page idx0 owned adopted img7 nat20x10 dec5x8: op 322 page 0 still (owned record never weighs here; op 319 weighs 800), op 253 pinned 1, partitions 0+0==0 / 0+800==800"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x7: op 321 page 0 still (owned records never count here; op 318 holds at 1, op 309 holds at 2, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 0+0==0 / 0+1==1"',
     '"page idx1 owned failed img9 nat5x5 dec3x7: op 322 page 0 still (owned records never weigh here; op 319 holds at 800, op 309 holds at 2, op 315 counts 1), op 253 pinned 2, op 211 pinned 1, partitions 0+0==0 / 0+800==800"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x3: op 321 page 0 still (failed gate drops the bg record here; op 312 counts 1), op 253 pinned 3, partitions 0+1==1 / 0+1==1"',
     '"page idx2 bg failed img0 nat9x1 dec2x3: op 322 page 0 still (failed gate drops the bg record here; op 313 weighs 36), op 253 pinned 3, partitions 0+36==36 / 0+800==800"'),
    ('"page idx1 restamped img0: op 321 page 0 still (img_id stamps move nothing here), partitions 0+0==0 / 0+1==1"',
     '"page idx1 restamped img0: op 322 page 0 still (img_id stamps move nothing here), partitions 0+36==36 / 0+800==800"'),
    ('"page idx2 bg adopted img77 not-failed: op 321 page 1 (unfailed bg record counts here; op 312 falls to 0, op 318 holds at 1), partitions 1+0==1 / 1+1==2"',
     '"page idx2 bg adopted img77 not-failed: op 322 page 36 (unfailed bg record weighs here; op 313 falls to 0, op 319 holds at 800), partitions 36+0==36 / 36+800==836"'),
    ('"page idx2 bg failed img0 nat9x1 dec0x3: op 321 page 0 (dec gate drops the failed re-stamp here; op 300 holds at 1 beside it, op 294 falls), partitions 0+0==0 / 0+1==1"',
     '"page idx2 bg failed img0 nat9x1 dec0x3: op 322 page 0 (dec gate drops the failed re-stamp here; op 300 holds at 1 beside it, op 294 falls), partitions 0+0==0 / 0+800==800"'),
    ('"page idx2 bg failed img0 nat9x1 dec2x0: op 321 page 0 still (dec_h gate drops the failed re-stamp here; op 300 holds at 1)"',
     '"page idx2 bg failed img0 nat9x1 dec2x0: op 322 page 0 still (dec_h gate drops the failed re-stamp here; op 300 holds at 1)"'),
    ('"page idx2 bg failed img0 nat0x1 dec2x3: op 321 page 0 still (nat gate drops the failed re-stamp here; op 288 holds at 1, op 294 holds at 1), partitions 0+0==0 / 0+1==1"',
     '"page idx2 bg failed img0 nat0x1 dec2x3: op 322 page 0 still (nat gate drops the failed re-stamp here; op 288 holds at 1, op 294 holds at 1), partitions 0+0==0 / 0+800==800"'),
    ('"page idx2 bg failed img0 nat9x0 dec2x3: op 321 page 0 still (nat_h gate drops the failed re-stamp here)"',
     '"page idx2 bg failed img0 nat9x0 dec2x3: op 322 page 0 still (nat_h gate drops the failed re-stamp here)"'),
    ('"page idx2 bg restored nat9x1 dec2x3: op 321 page 0 still (failed stamp stands), op 289 pinned 36, partitions 0+1==1 / 0+1==1"',
     '"page idx2 bg restored nat9x1 dec2x3: op 322 page 0 still (failed stamp stands), op 289 pinned 36, partitions 0+36==36 / 0+800==800"'),
    ('"page idx0 owned img7 nat20x10 dec0x8: op 321 page 0 still (owned stamps move nothing here; op 318 falls to 0, op 309 falls to 1), partitions 0+1==1 / 0+0==0"',
     '"page idx0 owned img7 nat20x10 dec0x8: op 322 page 0 still (owned stamps move nothing here; op 319 falls to 0, op 309 falls to 1), partitions 0+36==36 / 0+0==0"'),
    ('"page idx0 owned img7 nat20x10 dec5x0: op 321 page 0 still (owned stamps move nothing here; op 309 holds at 1)"',
     '"page idx0 owned img7 nat20x10 dec5x0: op 322 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
    ('"page idx0 owned restored nat20x10 dec5x8: op 321 page 0 still (owned restored counts in op 318, not here)"',
     '"page idx0 owned restored nat20x10 dec5x8: op 322 page 0 still (owned restored weighs in op 319, not here)"'),
    ('"page idx0 owned img7 nat0x10 dec5x8: op 321 page 0 still (owned stamps move nothing here; op 309 falls to 1 beside it)"',
     '"page idx0 owned img7 nat0x10 dec5x8: op 322 page 0 still (owned stamps move nothing here; op 309 falls to 1 beside it)"'),
    ('"page idx0 owned img7 nat20x0 dec5x8: op 321 page 0 still (owned stamps move nothing here; op 309 holds at 1)"',
     '"page idx0 owned img7 nat20x0 dec5x8: op 322 page 0 still (owned stamps move nothing here; op 309 holds at 1)"'),
    ('"page idx0 owned restored2 nat20x10 dec5x8: op 321 page 0 still, op 253 pinned 3"',
     '"page idx0 owned restored2 nat20x10 dec5x8: op 322 page 0 still, op 253 pinned 3"'),
    ('"page idx1 owned failed img9 nat5x5 dec0x7: op 321 page 0 still (owned stamps move nothing here; op 304 holds at 900 beside it), partitions 0+1==1 / 0+1==1"',
     '"page idx1 owned failed img9 nat5x5 dec0x7: op 322 page 0 still (owned stamps move nothing here; op 304 holds at 900 beside it), partitions 0+36==36 / 0+800==800"'),
    ('"page idx1 owned failed img9 nat5x5 dec3x0: op 321 page 0 still (owned stamps move nothing here; op 304 holds at 900)"',
     '"page idx1 owned failed img9 nat5x5 dec3x0: op 322 page 0 still (owned stamps move nothing here; op 304 holds at 900)"'),
    ('"page idx1 owned failed restored nat5x5 dec3x7: op 321 page 0 still, partitions 0+1==1 / 0+1==1"',
     '"page idx1 owned failed restored nat5x5 dec3x7: op 322 page 0 still, partitions 0+36==36 / 0+800==800"'),
    ('"page idx1 owned failed img9 nat0x5 dec3x7: op 321 page 0 still (owned stamps move nothing here), partitions 0+1==1 / 0+1==1"',
     '"page idx1 owned failed img9 nat0x5 dec3x7: op 322 page 0 still (owned stamps move nothing here), partitions 0+36==36 / 0+800==800"'),
    ('"page idx1 owned failed img9 nat5x0 dec3x7: op 321 page 0 still (owned stamps move nothing here)"',
     '"page idx1 owned failed img9 nat5x0 dec3x7: op 322 page 0 still (owned stamps move nothing here)"'),
    ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 321 page 0 still, partitions 0+1==1 / 0+1==1"',
     '"page idx1 owned failed restored2 nat5x5 dec3x7: op 322 page 0 still, partitions 0+36==36 / 0+800==800"'),
    ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 321 chrome 1 (unfailed bg record counts here; op 318 chrome 0, op 309 holds at 1, op 315 counts 1), op 321 page 0 still, partitions 1+0==1 / 1+0==1 chrome"',
     '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 322 chrome 72 (unfailed bg record weighs here; op 319 chrome 0, op 309 holds at 1, op 315 counts 1), op 322 page 0 still, partitions 72+0==72 / 72+0==72 chrome"'),
    ('"out-of-range stamp moves nothing; op 321 ignores arg1/arg2/arg_bytes (0/1); unknown doc answers 0"',
     '"out-of-range stamp moves nothing; op 322 ignores arg1/arg2/arg_bytes (0/72); unknown doc answers 0"'),
    ('"page reset: op 321 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"',
     '"page reset: op 322 page 0 (records cleared outright), chrome 72 still; closed-document op 118 answers 0 not NONE_U32"'),
    ('"page reload: op 321 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"',
     '"page reload: op 322 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0"'),
    ('"pure-read control: repeated op 321 reads move nothing"',
     '"pure-read control: repeated op 322 reads move nothing"'),
]:
    rep(old, new)

# ---- in-code comments mentioning the target op / partitions ----
for old, new in [
    ("// 1. Fresh loads: op 321 0/0 (no record at both dims), op 253 0/0,",
     "// 1. Fresh loads: op 322 0/0 (no record at both dims), op 253 0/0,"),
    ("// 3. Owned adopted stamp: op 321 holds at 0 (owned), op 253 climbs to 1, op 318 to 1.",
     "// 3. Owned adopted stamp: op 322 holds at 0 (owned), op 253 climbs to 1, op 319 to 800."),
    ("// 4. Owned failed stamp: op 321 holds at 0, op 253 climbs to 2.",
     "// 4. Owned failed stamp: op 322 holds at 0, op 253 climbs to 2."),
    ("// 5. Background stamp (failed, img 0): op 321 holds at 0 (failed word\n    //    drops it here), op 253 to 3, op 312 counts 1 beside it.",
     "// 5. Background stamp (failed, img 0): op 322 holds at 0 (failed word\n    //    drops it here), op 253 to 3, op 313 weighs 36 beside it."),
    ("""// 6. Pinning restamps: owned img0 (holds at 0), bg adopted img77 (climbs
    //    to 1 — the unfailed bg record counts here; op 312 falls to 0),
    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed (fall to 0 — the
    //    gates drop the re-stamp), bg restored-failed (holds at 0), owned
    //    idx0 dec/nat zero restamps (hold at 0 — owned stamps move nothing
    //    here; op 318 falls to 0 beside it), owned restores (hold), then
    //    the failed-owned idx1 dec/nat zero restamps (hold) + restores.""",
     """// 6. Pinning restamps: owned img0 (holds at 0), bg adopted img77 (climbs
    //    to 36 — the unfailed bg record weighs here; op 313 falls to 0),
    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed (fall to 0 — the
    //    gates drop the re-stamp), bg restored-failed (holds at 0), owned
    //    idx0 dec/nat zero restamps (hold at 0 — owned stamps move nothing
    //    here; op 319 falls to 0 beside it), owned restores (hold), then
    //    the failed-owned idx1 dec/nat zero restamps (hold) + restores."""),
    ("// Unfailed owned both-gated count by per-record scan — cross-check of op 318.",
     "// Unfailed owned both-gated count by per-record scan — cross-check of op 318."),
]:
    rep(old, new)

assert "321" not in s.split("#include <stdint.h>", 1)[1].replace("op 321 unfailed background both-gated count", ""), \
    "leftover 321 in body"
assert "DOC_IMAGE_UNFAILED_BG_BOTH_COUNT" not in s
assert "ubgbothc" not in s
dst.write_text(s)
print(f"wrote {dst} ({len(s.splitlines())} lines)")
