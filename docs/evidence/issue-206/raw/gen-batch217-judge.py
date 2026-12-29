#!/usr/bin/env python3
"""Generate batch217 RED judge by transposing batch214 bgidbothc (op336 bg)
to batch217 ownidbothc (op339 owned). Owner gate flips; partition parents
324/330(bg) -> 327/333(owned); inside parent 306(bg both) -> 309(owned both).
Target values per derive-batch217 (70 rows 0 bad): fresh 0/0, owned adopted
idx0 1, owned failed idx1 2, bg stamps hold 2 page, owned zero-dims drops,
rec0 failed img0 drops to 1 (img_id gate, inside op309=2), chrome owned
failed 1 (partition 1==0+1), chrome bg adopted holds 1 (1==0+1 there).
Fresh cores: same-length titles own217 vs bg336 (page+chrome +9 bytes:
page 3085? measured by judge pins 1589/1494 for bg336 titles; own titles
same length -> same cores; judge asserts them, RED run will confirm)."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/bgidbothc_route_doc_test.c").read_text()

# --- header: rewrite wholesale (lines 1..117 comment block) ---
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ownidbothc_route_doc_test.c - the per-document OWNED image
//            IMG_ID+BOTH-GATED COUNT resolves in the named
//            document (batch 217)
// ============================================================================
//
// WHY
//   Op 327 (batch 205) counts the unfailed owned records at
//   BOTH dims that ALSO carry a nonzero img_id, op 333
//   (batch 211) counts the failed owned records at BOTH
//   dims that ALSO carry a nonzero img_id, op 309 (batch
//   187) counts the owned records at BOTH dims without the
//   img_id split, op 277 counts the unfailed adopted
//   records at BOTH dims with an img_id without the owner
//   split, op 227 counts the failed adopted records at BOTH
//   dims with an img_id without the owner split, op 291
//   counts the owned records without a dims or img_id gate,
//   op 253 counts every record at BOTH dims, op 336 counts
//   the BACKGROUND records at BOTH dims with an img_id and
//   NO failed term, but no aggregate counts the OWNED
//   records at BOTH dims that ALSO carry a nonzero img_id
//   with NO failed term - the plain-count twin of
//   `unfailed_owned_id_both_image_count` op 327 (batch 205)
//   on the failed gate and of
//   `failed_owned_id_both_image_count` op 333 (batch 211)
//   on the failed gate, exactly as `owned_both_image_count`
//   op 309 (batch 187) twins `unfailed_owned_both_image_count`
//   op 318 (batch 196) and `failed_owned_both_image_count`
//   op 315 (batch 193) on the failed gate, opening the plain
//   owned img_id+both family on the both gate (count op
//   339, then natural and decoded charges; the owned mirror
//   of the plain background family 336/337/338). A host
//   auditing owned resources could not count how many such
//   records stand at both dims with an identity without
//   per-record op-112/113/114/115/116/118 scans. This count
//   resolves op 339 == op 327 + op 333 on EVERY stamp
//   (pinned 0==0+0 fresh, 1==1+0 at the owned adopted stamp,
//   2==1+1 with the owned record itself stamp-failed at
//   img 9, 2==1+1 with the background record failed at
//   img 0 - the owner gate drops the background record
//   here while op 330 still holds at 0 and op 312 counts
//   it, 2==1+1 with the background record adopted
//   not-failed at img 77 - the owner gate holds it out
//   here while op 324 counts it, 2==1+1 with the background
//   record adopted not-failed at img 0, 1==0+1 with the
//   owned record restamped failed at dec_w 0 beside the
//   surviving failed owned record, 2==0+2 with the second
//   owned record stamp-failed at img 7, 1==0+1 with that
//   record re-stamped failed at img_id 0 - the img_id gate
//   drops it here while op 309 still counts 2, 1==0+1 in
//   chrome with the failed owned record beside the
//   background record adopted not-failed at img 5). Op 339
//   also sits inside op 309 (every counted record is an
//   owned both-gated record): pinned 1<=1 at the owned
//   adopted stamp, 2<=2 at the owned-failed stamps, 1<=2 at
//   the owned img_id-0 stamp, 0<=0 at the owned zero-dims
//   stamps, 1<=1 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 339 -> the OWNED img_id+both-gated
//                         COUNT of the document `doc_id`
//                         names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero - NO failed term - the
//                         plain-count twin of
//                         `unfailed_owned_id_both_image_count`
//                         op 327 (batch 205) on the failed gate
//                         and of
//                         `failed_owned_id_both_image_count`
//                         op 333 (batch 211) on the failed gate,
//                         exactly as
//                         `owned_both_image_count` op 309
//                         (batch 187) twins
//                         `unfailed_owned_both_image_count`
//                         op 318 (batch 196) on the failed
//                         gate; this count twins op 327 on the
//                         failed gate and partitions op 309's
//                         img_id slice with op 327 and op 333;
//                         the owned mirror of op 336)
//   Numeric op 339 is the next free slot after numeric op 338
//   (background img_id+both-gated decoded bytes, batch 216);
//   numeric ops 0-338 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 309 read as the owned both-gated parent, op 327
//   and op 333 read as the partition parents, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op
//   253 total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op
//   276 unfailed img_id+both-gated charge twins, op 263
//   unfailed both-gated decoded bytes, op 318/319/320
//   unfailed owned both-gated trio, op 321/322/323 unfailed
//   background both-gated trio, op 324/325/326 unfailed
//   background img_id+both-gated trio, op 327/328/329
//   unfailed owned img_id+both-gated trio, op 227 failed
//   img_id+both-gated count, op 228 failed img_id+both-gated
//   natural bytes, op 229 failed img_id+both-gated decoded
//   bytes, op 231 adopted both-gated decoded bytes, op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op
//   232/233/234 failed both-gated trio, op 312/313/314 failed
//   background both-gated trio, op 315/316/317 failed owned
//   both-gated trio, op 330/331/332 failed background
//   img_id+both-gated trio, op 333 failed owned
//   img_id+both-gated count, op 334 failed owned
//   img_id+both-gated natural bytes, op 335 failed owned
//   img_id+both-gated decoded bytes, op 336 background
//   img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 211 failed count),
//   far-args identity, unknown-doc 0, reset/reload lifecycle.
//
// WHERE
//   `make multidoc-test` --builds/runs--> this test --> core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
"""
s = header + s[hdr_end:]

# --- defines: add owned both parent 309 + target 339; keep bg 336 as companion ---
s = s.replace(
"""// Batch-185 background both-gated count (op 306, parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u""",
"""// Batch-185 background both-gated count (op 306, parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u
// Batch-187 owned both-gated count (op 309, inside parent).
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u
// Batch-188 owned both-gated natural bytes (op 310).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u
// Batch-189 owned both-gated decoded bytes (op 311).
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u""")
s = s.replace(
"""// Batch-214 background img_id+both-gated count.
#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u""",
"""// Batch-214 background img_id+both-gated count.
#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u
// Batch-215 background img_id+both-gated natural bytes.
#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u
// Batch-216 background img_id+both-gated decoded bytes.
#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u
// Batch-217 owned img_id+both-gated count (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u""")
assert "DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u" in s
assert "DOC_IMAGE_OWNED_BOTH_COUNT 309u" in s

# --- fixtures: own217 titles (same length as bg336 -> same fresh cores) ---
for a, b in [("bg336", "own217")]:
    assert a in s, a
    s = s.replace(a, b)
for a, b in [("page336.png", "page217.png"), ("page2-336.png", "page2-217.png"),
             ("chrome336.png", "chrome217.png")]:
    assert a in s, a
    s = s.replace(a, b)
s = s.replace("fresh cores page 1590 / chrome 1495.",
              "fresh cores page 1589 / chrome 1494 (same-length titles).")

# --- scans: target + partition twins flip owner gate ---
start = s.index("// Background img_id+both-gated count by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id+both-gated count by per-record scan -
// cross-check of op 339. (partition: op 339 == op 327 +
// op 333 == unfailed_owned_id_both_count_scan +
// failed_owned_id_both_count_scan).
static uint64_t own_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Unfailed owned img_id+both-gated count by per-record
// scan - partition twin (op 339 == this scan + failed twin).
static uint64_t unfailed_own_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed owned img_id+both-gated count by per-record
// scan - partition twin (op 339 == unfailed twin + this
// scan).
static uint64_t failed_own_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# --- main transposes ---
s = s.replace("DOC_IMAGE_BG_ID_BOTH_COUNT", "DOC_IMAGE_OWNED_ID_BOTH_COUNT")
s = s.replace("bg_id_both_count_scan", "own_id_both_count_scan")
s = s.replace("unfailed_bg_id_both_count_scan", "unfailed_own_id_both_count_scan")
s = s.replace("failed_bg_id_both_count_scan", "failed_own_id_both_count_scan")
s = s.replace("DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT", "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT")
s = s.replace("DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT")
s = s.replace("DOC_IMAGE_BG_BOTH_COUNT", "DOC_IMAGE_OWNED_BOTH_COUNT")
s = s.replace("page_bg_id_both_count", "page_own_id_both_count")
s = s.replace("chrome_bg_id_both_count", "chrome_own_id_both_count")
s = s.replace("op 336", "op 339")

# value pins for target op339 -- transposed from bg336 pins:
#  section3 owned adopted: 0 -> 1 (DOC_PAGE target)
#  section4 owned failed: 0 -> 2
#  section6 bg stamps: page 1 -> 2; bg img0 stamps: 0 -> 2
#  owned zero-dims stamps in sec6: 0 -> 1 or 2 etc.
#  sec6 tail rec0 failed img0: 0 -> 1
#  sec7 chrome: 1 -> 1 (unchanged numerically, partition flips)
#  sec8 far: page 0 -> 2, chrome 1 -> 1; sec9 reset/reload chrome 1 -> 1, page 0 -> 0
# Do section-aware replacements by unique surrounding text where possible.
# Restamps in section 6 are sequential; handle the distinctive ones first.
pairs = [
    # sec6 first bg adopted img77 check: target ==1 page (bg) -> ==2 (owned pair both standing)
    ("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
     """        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&"""),
]
for a, b in pairs:
    assert a in s, a[:80]
    s = s.replace(a, b, 1)

(ROOT / "judges/multidoc/ownidbothc_route_doc_test.c").write_text(s)
print("stage1 done; target pins 339:", s.count("DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0"),
      s.count("DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1"),
      s.count("DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2"))
print("chrome target ==1:", s.count("DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1"))
