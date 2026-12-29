#!/usr/bin/env python3
"""Generate batch216 RED judge from batch215 judge by charge transpose.
Base: bgidbothnb (NATURAL bytes op337). Target: bgidbothdb (DECODED op338).
Same gate. Partition op326+op332, inside op308. Pins: page bg 24, chrome bg 8."""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT/"judges/multidoc/bgidbothnb_route_doc_test.c").read_text()
s = s.replace("bgidbothnb_route_doc_test.c","bgidbothdb_route_doc_test.c")
s = s.replace("bgidbothnb","bgidbothdb")
for a,b in [("page-bg337","page-bg338"),("chrome-bg337","chrome-bg338"),("cbg337.png","cbg338.png"),("bg337.png","bg338.png"),("page337.png","page338.png"),("page2-337.png","page2-338.png"),("chrome337.png","chrome338.png")]:
    assert a in s, a
    s = s.replace(a,b)
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgidbothdb_route_doc_test.c - the per-document BACKGROUND
//            image IMG_ID+BOTH-GATED DECODED BYTES resolves
//            in the named document (batch 216)
// ============================================================================
//
// WHY
//   Op 337 (batch 215) sums the natural bytes of the background
//   records at BOTH dims that ALSO carry a nonzero img_id with
//   NO failed term, op 326 (batch 204) sums the decoded bytes
//   of the unfailed background records at BOTH dims that ALSO
//   carry a nonzero img_id, op 332 (batch 210) sums the decoded
//   bytes of the failed background records at BOTH dims that
//   ALSO carry a nonzero img_id, op 308 sums the decoded bytes
//   of the background records at BOTH dims without the img_id
//   split, op 276 sums the decoded bytes of the unfailed
//   adopted records at BOTH dims with an img_id without the
//   owner split, op 229 sums the decoded bytes of the failed
//   adopted records at BOTH dims with an img_id without the
//   owner split, op 290 sums the decoded bytes of the ownerless
//   records without a dims or img_id gate, op 255 sums the
//   decoded bytes of every record at BOTH dims, but no
//   aggregate sums the decoded bytes of the BACKGROUND records
//   at BOTH dims that ALSO carry a nonzero img_id with NO
//   failed term - the decoded-bytes twin of
//   `background_id_both_natural_image_bytes` op 337 (batch 215)
//   on the charge, exactly as `background_both_decoded_image_bytes`
//   op 308 twins `background_both_natural_image_bytes` op 307
//   (batch 185) on the charge and this sum twins op 308 on the
//   img_id term - the decoded-bytes twin of op 337; it also
//   twins `unfailed_background_id_both_decoded_image_bytes`
//   op 326 (batch 204) on the failed gate and of
//   `failed_background_id_both_decoded_image_bytes` op 332
//   (batch 210) on the failed gate. A host auditing background
//   resources could not weigh how many decoded bytes the
//   background records at both dims with an identity stand at
//   without per-record op-112/113/114/115/116/118 scans. This
//   sum resolves op 338 == op 326 + op 332 on EVERY stamp
//   (pinned 0==0+0 fresh, 0==0+0 at the owned adopted/failed
//   stamps, 0==0+0 with the background record failed at img_id
//   0 - the img_id gate drops it here while op 308 still
//   weighs it and op 314 weighs it, 24==24+0 with the
//   background record adopted not-failed at img_id 77,
//   0==0+0 with the background record adopted at img_id 0 -
//   the img_id gate drops it here while op 323 still weighs
//   it, 24==0+24 with the background record failed at img_id
//   77, 0==0+0 with the background record failed at img_id 0
//   again, 8==0+8 in chrome with the background record
//   failed at img_id 5, and 8==8+0 in chrome with the
//   background record adopted not-failed at img_id 5). Op 338
//   also sits inside op 308 (every weighed record is a
//   background both-gated record): pinned 24<=24 at the
//   background-adopted stamps, 0<=24 at the background img_id-0
//   stamps, 8<=8 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 338 -> the BACKGROUND img_id+both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging
//                         dec_w*dec_h*4 - NO failed term - the
//                         decoded-bytes twin of
//                         `background_id_both_natural_image_bytes`
//                         op 337 (batch 215) on the charge,
//                         exactly as
//                         `background_both_decoded_image_bytes`
//                         op 308 twins
//                         `background_both_natural_image_bytes`
//                         op 307 (batch 185) on the charge and
//                         this sum twins op 308 on the img_id
//                         term; this sum twins op 326 on the
//                         failed gate and partitions op 308's
//                         img_id slice with op 326 and op 332)
//   Numeric op 338 is the next free slot after numeric op 337
//   (background img_id+both-gated natural bytes, batch 215);
//   numeric ops 0-337 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 308 read as the background both-gated parent, op 326
//   and op 332 read as the partition parents, per-record op
//   112 pinning the img_id word on the background record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 318/319/320 unfailed owned
//   both-gated trio, op 321/322/323 unfailed background
//   both-gated trio, op 324/325/326 unfailed background
//   img_id+both-gated trio, op 327/328/329 unfailed owned
//   img_id+both-gated trio, op 227 failed img_id+both-gated
//   count, op 228 failed img_id+both-gated natural bytes,
//   op 229 failed img_id+both-gated decoded bytes,
//   op 231 adopted both-gated decoded bytes, op 288 ownerless
//   count, op 289 ownerless natural bytes, op 290 ownerless
//   decoded bytes, op 291 owned count, op 232/233/234 failed
//   both-gated trio, op 312/313/314 failed background both-gated
//   trio, op 315/316/317 failed owned both-gated trio,
//   op 330/331/332 failed background img_id+both-gated trio,
//   op 333 failed owned img_id+both-gated count,
//   op 334 failed owned img_id+both-gated natural bytes,
//   op 335 failed owned img_id+both-gated decoded bytes,
//   op 336 background img_id+both-gated count,
//   op 337 background img_id+both-gated natural bytes,
//   op 211 failed count), far-args identity,
//   unknown-doc 0, reset/reload lifecycle.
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
# op308 define instead of op307 define; add op338
s = s.replace("// Batch-185 background both-gated natural bytes (op 307, inside parent).\n#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u\n// Batch-215 background img_id+both-gated natural bytes.\n#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u\n",
"// Batch-185 background both-gated natural bytes (op 307, inside parent).\n#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u\n// Batch-186 background both-gated decoded bytes (op 308, inside parent).\n#define DOC_IMAGE_BG_BOTH_DEC_BYTES 308u\n// Batch-215 background img_id+both-gated natural bytes.\n#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u\n// Batch-216 background img_id+both-gated decoded bytes.\n#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u\n")
assert "DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u" in s
# scans: replace three helpers wholesale
start = s.index("// Background img_id+both-gated natural bytes by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Background img_id+both-gated decoded bytes by per-record
// scan - cross-check of op 338. (partition: op 338 == op 326
// + op 332 == unfailed_bg_id_both_dec_scan +
// failed_bg_id_both_dec_scan).
static uint64_t bg_id_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated decoded bytes by
// per-record scan - partition twin (op 338 == this scan +
// failed twin).
static uint64_t unfailed_bg_id_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Failed background img_id+both-gated decoded bytes by
// per-record scan - partition twin (op 338 == unfailed twin +
// this scan).
static uint64_t failed_bg_id_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]
# main body transposes: do ordered token swaps via placeholders
# 1) target identifiers (only the 337 ones)
s = s.replace("DOC_IMAGE_BG_ID_BOTH_NAT_BYTES", "DOC_IMAGE_BG_ID_BOTH_DEC_BYTES")
s = s.replace("bg_id_both_nat_scan", "bg_id_both_dec_scan")
s = s.replace("unfailed_bg_id_both_nat_scan", "unfailed_bg_id_both_dec_scan")
s = s.replace("failed_bg_id_both_nat_scan", "failed_bg_id_both_dec_scan")
# partition parents in expressions: UNFAILED_BG_ID_BOTH_NAT_BYTES -> DEC, FAILED_..._NAT -> DEC
# (these are companion op325/op331 pins used as partition; target is dec twins)
s = s.replace("DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES", "DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES")
s = s.replace("DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES", "DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES")
# inside parent: BG_BOTH_NAT_BYTES -> BG_BOTH_DEC_BYTES only where it is the <= parent.
# All occurrences of DOC_IMAGE_BG_BOTH_NAT_BYTES in body are the inside-parent (check).
s = s.replace("DOC_IMAGE_BG_BOTH_NAT_BYTES", "DOC_IMAGE_BG_BOTH_DEC_BYTES")
# locals page_bg_id_both_nat / chrome_... -> dec (names only)
s = s.replace("page_bg_id_both_nat", "page_bg_id_both_dec")
s = s.replace("chrome_bg_id_both_nat", "chrome_bg_id_both_dec")
# text pins + comments: op 337 -> op 338 carefully: first protect companion "op 337" mentions?
# In strings/comments, target references say "op 337 page/chrome"; companion op337 (natural) is mentioned
# in a few strings as e.g. "op 337 weighs" ? Search: companion mentions are "op 325 weighs 36" (now wrong value),
# "op 326 weighs 24" stays, "op 331 holds/climbs" values change, "op 307 weighs 36" -> op308? etc.
# Simplest: replace all "op 337" with "op 338" in strings/comments, then fix back companion natural references:
s = s.replace("op 337", "op 338")
# Now fix companion natural twins in strings: op 325 (nat) values 36, op 331 (nat) values 36, op 307/313 natural refs.
# We do targeted string replacements:
repl = [
 ("op 325 weighs 36", "op 325 weighs 36"), # natural companion unchanged textually? but partition parent now 326; strings mentioning 325 as companion keep 36 - fine, they are natural-charge companions, still correct values.
 ("op 331 climbs to 36", "op 331 climbs to 36"),
 ("op 331 holds at 0", "op 331 holds at 0"),
 ("op 307 weighs it at 36", "op 307 weighs it at 36"),
 ("op 307 still weighs it at 36", "op 307 still weighs it at 36"),
]
# value pins for target: DOC_IMAGE_BG_ID_BOTH_DEC_BYTES ... == 36 (page) -> 24 ; == 72 (chrome/far) -> 8
# Use regex limited to target define name occurrences followed within same check line by == N
def fixpin(m):
    name, doc, val = m.group(1), m.group(2), m.group(3)
    nv = "24" if val=="36" else ("8" if val=="72" else val)
    return f"{name}, {doc} == {nv}" if False else m.group(0)  # placeholder
# More direct: replace specific patterns in order
s = re.sub(r"(DOC_IMAGE_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0\) == )36\b", r"\g<1>24", s)
s = re.sub(r"(DOC_IMAGE_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0\) == )72\b", r"\g<1>8", s)
# far-args locals initial values are captured from op itself (no pin) - fine. Section 8 string "(0/72)" -> "(0/8)"
s = s.replace("(0/72)", "(0/8)")
s = s.replace("chrome 72)", "chrome 8)")
s = s.replace("chrome 72 still", "chrome 8 still")
s = s.replace("chrome 72 -", "chrome 8 -")
s = s.replace("op 338 chrome 72", "op 338 chrome 8")
# local variable comparisons chrome_bg_id_both_dec == 72 handled? section8: chrome_bg_id_both_dec == 72
s = re.sub(r"(chrome_bg_id_both_dec == )72\b", r"\g<1>8", s)
# strings: specific target value phrases
s = s.replace("op 338 page 36", "op 338 page 24")
s = s.replace("op 338 climbs to 36", "op 338 climbs to 24")
s = s.replace("op 338 page 36 still", "op 338 page 24 still")
s = s.replace("back to 36", "back to 24")
s = s.replace("partition 36==36+0", "partition 24==24+0")
s = s.replace("partition 36==0+36", "partition 24==0+24")
s = s.replace("partition 72==0+72", "partition 8==0+8")
s = s.replace("partition 72==72+0", "partition 8==8+0")
s = s.replace("36<=36", "24<=24")
s = s.replace("0<=36", "0<=24")
s = s.replace("72<=72", "8<=8")
s = s.replace("(op 338 <= op 307)", "(op 338 <= op 308)")
s = s.replace("op 338 <= op 307 still", "op 338 <= op 308 still")
# comment lines in main steps mentioning 337 values
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 338 climbs to 36 -", "// 6. Pinning restamps: bg adopted img77 (op 338 climbs to 24 -")
s = s.replace("//    bg adopted img77 again (back to 36; op 338 <= op 308),", "//    bg adopted img77 again (back to 24; op 338 <= op 308),")
s = s.replace("//    bg failed img77 (holds at 36 -", "//    bg failed img77 (holds at 24 -")
# companion rewrites inside strings that said "by natural bytes" for target -> decoded bytes
s = s.replace("weighs here by natural bytes with no failed term", "weighs here by decoded bytes with no failed term")
s = s.replace("weighs here by natural bytes", "weighs here by decoded bytes")
s = s.replace("the failed bg record with img_id weighs here by natural bytes", "the failed bg record with img_id weighs here by decoded bytes")
s = s.replace("the adopted bg record with img_id weighs here by natural bytes", "the adopted bg record with img_id weighs here by decoded bytes")
# section 7 comment header
s = s.replace("(op 338 chrome 72 - the failed bg record with img_id weighs here;", "(op 338 chrome 8 - the failed bg record with img_id weighs here;")
s = s.replace("op 332 weighs 8 beside it, partition 48+8==56)", "op 332 chrome marker beside it)")
# strings mentioning partition parents values: "op 325 weighs 36" stays natural companion; add target partitions are checked via ops 326/332 in code now.
# Fix strings that claim "op 326 weighs 24" - that is now partition parent, correct at adopted stamp. "op 331 climbs to 36" natural companion correct.
# Fix "op 314 weighs 24" etc unchanged.
# remaining raw "337" in comments/strings that refer to target op337 (e.g. "op 338 == op 325 + op 331" in scan comments already replaced via scans; step comments)
s = s.replace("op 338 == op 325 + op 331", "op 338 == op 326 + op 332")
s = s.replace("op 325/op 331 0/0", "op 326/op 332 0/0")
s = s.replace("op 325/op 331 pinned", "op 326/op 332 pinned")
# fixtures titles already 338; comment "probe-batch211.c): page bg idx2" unchanged ok.
(ROOT/"judges/multidoc/bgidbothdb_route_doc_test.c").write_text(s)
# post-fixes for define collisions / companion pins (applied in-tree)
s2 = (ROOT/"judges/multidoc/bgidbothdb_route_doc_test.c").read_text()
s2 = s2.replace("#define DOC_IMAGE_BG_BOTH_DEC_BYTES 307u\n// Batch-186","// Batch-186")
s2 = s2.replace("#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 337u\n","#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u\n")
s2 = s2.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&","hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&")
s2 = s2.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&","hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&") if False else s2
(ROOT/"judges/multidoc/bgidbothdb_route_doc_test.c").write_text(s2)
print("wrote bgidbothdb")
print("remaining DEC target ==36:", s.count("DOC_IMAGE_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36"))
print("remaining ==72 target:", s.count("DOC_IMAGE_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72"))
print("count op338 strings:", s.count("op 338"))
