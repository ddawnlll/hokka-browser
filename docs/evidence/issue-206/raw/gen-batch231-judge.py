#!/usr/bin/env python3
"""Batch231 judge: transpose batch230 fownidnatb (FAILED OWNED img_id-gated
NATURAL BYTES op352) -> fowniddecb (FAILED OWNED img_id-gated DECODED BYTES
op353).
Target: dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0, charge dec_w*dec_h*4,
NO nat term and NO dims gate.
Parent op344 (plain owned id decoded): partition op344 == unfailed-owned-id
decoded scan + op353. Inside op344/op293, >= op335 (dims).
Companions: op352 natural charge, op351 count.
Per-stamp target values (probe-derived, derive-batch231-faileddecown.py;
fused stamp sequence of the judge, idx1 failed owned survives at 84 except
its dec_w/dec_h zero stamps at 0; both-failed 244; img0-failed 84; chrome
48): fresh 0; owned-adopted 0; idx1-failed 84; bg stamps 84 still;
idx0-failed-dec0 84; idx0-failed-nat0 244; idx1-failed-dec0/decH0 0;
idx1-failed-nat0/natH0 84; both-failed 244; img0-failed 84; chrome 48.
Literal pins are recomputed by simulating the judge stamp sequence.
"""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fownidnatb_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fowniddecb_route_doc_test.c - the per-document FAILED OWNED
//            image IMG_ID-GATED DECODED BYTES resolves in the named
//            document (batch 231)
// ============================================================================
//
// WHY
//   Op 344 (batch 222) charges the owned records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 335 (batch 213) charges the failed owned records
//   at BOTH dims that ALSO carry a nonzero img_id, op 317
//   (batch 195) charges the failed owned records at BOTH
//   dims without the img_id split, op 293 charges the
//   owned records without the img_id split and NO dims
//   gate, op 229 charges the failed adopted records with
//   an img_id without the owner split, op 350 (batch 228)
//   charges the failed background records with a nonzero
//   img_id with NO dims gate (decoded charge), op 352
//   (batch 230) charges the failed owned records with a
//   nonzero img_id with NO dims gate (natural charge),
//   op 351 (batch 229) counts the failed owned records
//   with a nonzero img_id with NO dims gate, but no
//   aggregate charges the FAILED OWNED records that carry
//   a nonzero img_id with NO dims gate at their DECODED
//   bytes - the decoded-bytes twin of
//   `failed_owned_id_natural_image_bytes` op 352 (batch
//   230) on the charge, exactly as
//   `owned_id_decoded_image_bytes` op 344 (batch 222)
//   twins `owned_id_natural_image_bytes` op 343 (batch
//   221) on the charge and this charge twins op 344 on
//   the failed term - the failed owned img_id-gated
//   family decoded member completing the family
//   (count op 351, natural op 352, decoded op 353; the
//   owned mirror of failed_background family 348/349/350);
//   it partitions op 344's failed slice (with the
//   unfailed scan complement) and sits inside op 293.
//   A host auditing the decoded bytes of failed owned
//   resources could not charge how many decoded bytes
//   failed owned records stand for with an identity
//   without per-record op-112/115/116/117/118 scans. This
//   charge resolves op 344 == unfailed-owned-id decoded
//   scan + op 353 on EVERY stamp (pinned 0==0+0 fresh,
//   160==160+0 at the owned adopted stamp, 244==160+84
//   with the owned record itself stamp-failed at img 9 -
//   the failed gate drops the adopted record here while
//   op 344 holds at 244, 244==160+84 with the background
//   record failed at img 0 - the owner gate drops the
//   background record here while op 314 charges it,
//   244==160+84 with the background record adopted at
//   img 77 - the failed gate drops the background record
//   here while op 326 charges it, 244==160+84 with the
//   background record adopted at img 0 - the img_id gate
//   drops the background record here while op 323 charges
//   it, 244==160+84 with the background record failed at
//   img 77, 244==160+84 at every bg zero-dims stamp - the
//   bg stamps there all stand at img_id 0, 84==0+84 with
//   the owned idx0 record itself stamp-failed at dec_w 0
//   beside the surviving failed owned record - the dec
//   product rides the charge here, 244==0+244 with that
//   record failed at nat_w 0 - no nat term drops nothing
//   here while op 335 falls to 84, 84==0+84 with that
//   record re-stamped failed at img_id 0 while op 293
//   still charges 244, 48==0+48 in chrome with the failed
//   owned record beside the background record failed at
//   img 5, 48==0+48 in chrome with the background record
//   adopted at img 5). Op 353 also sits inside op 344
//   (every charged record carries an img_id and is an
//   owned record): pinned 84<=244 at the owned-failed
//   stamp, 244<=244 at the both-failed stamp, 0<=0
//   fresh, 48<=48 in chrome; and inside op 293 (every
//   charged record is an owned record): pinned 84<=244
//   at the owned-failed stamp, 244<=244 at the
//   both-failed stamps, 0<=0 fresh, 48<=48 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 353 -> the FAILED OWNED img_id-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND failed != 0, each charging
//                         dec_w*dec_h*4
//                         - NO nat/dims terms -
//                         the failed twin of
//                         `owned_id_decoded_image_bytes`
//                         op 344 (batch 222) on the failed term,
//                         exactly as
//                         `failed_background_id_decoded_image_bytes`
//                         op 350 (batch 228) twins
//                         `background_id_decoded_image_bytes`
//                         op 347 (batch 225) on the failed
//                         term and this charge twins op 344
//                         on the failed term; this charge
//                         partitions op 344's failed slice
//                         with its unfailed complement)
//   Numeric op 353 is the next free slot after numeric op 352
//   (failed owned img_id-gated natural bytes, batch 230);
//   numeric ops 0-352 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 344 read as the plain owned parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 115/116 pinning the dec words, per-record
//   op 117 pinning the failed word, per-record op
//   118 pinning the owner word on the owned record only,
//   companion aggregates pinned (op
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
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 232/233/234
//   failed both-gated trio, op 312/313/314 failed background
//   both-gated trio, op 315/316/317 failed owned both-gated
//   trio, op 330/331/332 failed background img_id+both-gated
//   trio, op 333 failed owned img_id+both-gated count, op 334
//   failed owned img_id+both-gated natural bytes, op 335
//   failed owned img_id+both-gated decoded bytes, op 336
//   background img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 340 owned img_id+both-gated
//   natural bytes, op 341 owned img_id+both-gated decoded
//   bytes, op 342 owned img_id-gated count, op 343 owned
//   img_id-gated natural bytes, op 344 owned img_id-gated
//   decoded bytes, op 345 background img_id-gated count,
//   op 346 background img_id-gated natural bytes, op 347
//   background img_id-gated decoded bytes, op 348 failed
//   background img_id-gated count, op 349 failed background
//   img_id-gated natural bytes, op 350 failed background
//   img_id-gated decoded bytes, op 351 failed owned
//   img_id-gated count, op 352 failed owned img_id-gated
//   natural bytes (natural companion), op 243 with-img_id
//   count, op 245 with-img_id decoded bytes, op 211 failed
//   count),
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
body = s[hdr_end:]

# Target define: 352 nat -> 353 dec (value corrected in the define line).
old_def = """// Batch-230 FAILED OWNED img_id-gated NATURAL BYTES (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u"""
new_def = """// Batch-230 failed owned img_id-gated natural bytes (natural companion).
#define DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u
// Batch-231 FAILED OWNED img_id-gated DECODED BYTES (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES 353u
// Batch-170 owned decoded bytes (op 293, inside parent).
#define DOC_IMAGE_OWNED_DEC_BYTES 293u
// Batch-123 with-img_id decoded bytes (op 245, partition parent).
#define DOC_IMAGE_ID_DEC_BYTES 245u
// Batch-225 background img_id-gated decoded bytes (op 347, scan complement parent).
#define DOC_IMAGE_BG_ID_DEC_BYTES 347u"""
assert body.count(old_def) == 1
body = body.replace(old_def, new_def, 1)

for a, b in [("page-bgx230", "page-bgx231"), ("chrome-bgx230", "chrome-bgx231"),
             ("bgx230", "bgx231"), ("cbgx231", "cbgx231"),
             ("page230.png", "page231.png"),
             ("page2-230.png", "page2-231.png"),
             ("chrome230.png", "chrome231.png")]:
    assert a in body or a == "cbgx231", a
    body = body.replace(a, b)

start = body.index("// Failed owned img_id-gated natural bytes by per-record")
end = body.index("int main(int argc, char **argv) {", start)
scans = """// Failed owned img_id-gated decoded bytes by per-record
// scan - cross-check of op 353. (partition: op 344 ==
// unfailed_own_id_dec_scan + op 353).
static uint64_t failed_own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed owned img_id-gated decoded bytes by
// per-record scan - partition complement (op 344 ==
// this scan + op 353).
static uint64_t unfailed_own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Owned img_id-gated decoded bytes by per-record scan -
// plain parent cross-check (op 344 == op 353 + unfailed twin).
static uint64_t own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background img_id-gated decoded bytes by per-record scan -
// partition complement of op 353 inside op 245
// (op 245 == op 344 + this scan).
static uint64_t bg_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
body = body[:start] + scans + body[end:]

# Renames: target macro (uses only; define already dec), scans, parent uses.
body = body.replace("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_", "DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_")
body = body.replace("failed_own_id_nat_scan", "failed_own_id_dec_scan")
body = body.replace("unfailed_own_id_nat_scan", "unfailed_own_id_dec_scan")
body = body.replace("own_id_nat_scan", "own_id_dec_scan")
body = body.replace("bg_id_nat_scan", "bg_id_dec_scan")
body = body.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES", "hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES")
# Sec6/Sec9 inside legs: <= owned natural (292) -> <= owned decoded (293).
n_le = body.count("hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
body = body.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0)",
                    "hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0)")
# Sec7 inside leg: <= bg natural (289) -> <= bg decoded (290).
a7 = "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0)"
assert a7 in body
body = body.replace(a7, a7.replace("DOC_IMAGE_BG_NAT_BYTES", "DOC_IMAGE_BG_DEC_BYTES"), 1)
# Sec9 partition leg: bg nat + owned nat == id nat (244) -> bg dec scan + owned dec scan == id dec (245).
a9 = """hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  own_id_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0)"""
assert a9 in body, "sec9 leg not found"
body = body.replace(a9, """bg_id_dec_scan(DOC_PAGE) + own_id_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0)""", 1)

s = header + body

# --- recompute literal target pins by simulating the stamp sequence ---
def fresh(owners):
    return [{"owner": o, "img": 0, "failed": 0, "decw": 0, "dech": 0} for o in owners]
recs = {"PAGE": fresh([True, True, False]), "CHROME": fresh([True, False])}
def target(doc):
    return sum(r["decw"] * r["dech"] * 4 for r in recs[doc]
               if r["owner"] and r["img"] != 0 and r["failed"] != 0)
tok = re.compile(r"stamp_image\(DOC_(PAGE|CHROME), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+)\)"
                 r"|LIFE_RESET|legacy_load\(kPageHtml"
                 r"|DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)")
out = []
pos = 0
nfix = 0
dist = {}
for m in tok.finditer(s):
    out.append(s[pos:m.start()])
    txt = m.group(0)
    if txt.startswith("stamp_image"):
        doc, idx, failed, img = m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))
        decw, dech = int(m.group(7)), int(m.group(8))
        if idx < len(recs[doc]):
            r = recs[doc][idx]
            r.update({"failed": failed, "img": img, "decw": decw, "dech": dech})
        out.append(txt)
    elif txt == "LIFE_RESET":
        recs["PAGE"] = fresh([True, True, False])
        out.append(txt)
    elif txt.startswith("legacy_load"):
        recs["PAGE"] = fresh([True, True, False])
        out.append(txt)
    else:
        doc, old = m.group(9), int(m.group(10))
        val = target(doc)
        dist[val] = dist.get(val, 0) + 1
        if val != old:
            nfix += 1
        out.append(f"DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_{doc}, 0, 0, 0) == {val}")
    pos = m.end()
out.append(s[pos:])
s = "".join(out)

(ROOT / "judges/multidoc/fowniddecb_route_doc_test.c").write_text(s)
print("wrote fowniddecb")
print("literal pins changed:", nfix)
print("target value distribution:", sorted(dist.items()))
print("target 353 define:", "DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES 353u" in s)
print("owniddec parent uses:", s.count("DOC_IMAGE_OWNED_ID_DEC_BYTES"))
print("bgx231:", s.count("bgx231"), "bgx230 leftover:", s.count("bgx230"))
print("nat target leftover:", s.count("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_"))
print("bg_id_dec_scan uses:", s.count("bg_id_dec_scan"))
