#!/usr/bin/env python3
"""Batch232 judge: transpose batch231 fowniddecb (FAILED OWNED img_id-gated
DECODED BYTES op353) -> uownidcnt (UNFAILED OWNED img_id-gated COUNT op354).
Target: dom_dense!=NONE_U32 AND img_id!=0 AND failed==0, charge 1,
NO dims term.
Parent op342 (plain owned id count): partition op342 == op354 + op351.
Inside op342/op291, >= op327 (dims+both).
Companions: op351 failed count, op352/op353 failed bytes.
Per-stamp target values (probe-derived, derive-batch232-unfailedowncount.py;
judge stamp sequence fused = probe sequence plus sec9 restamps):
fresh 0; owned-adopted 1; idx1-failed 1; bg stamps 1 (bg record is bg,
idx0 adopted survives); idx0-failed-dec0 0; idx0-failed-nat0 0;
idx1 zero-dims stamps 1 (idx0 adopted survives); both-failed 0;
img0-failed 0; chrome 0 (owned rec failed; bg rec is bg).
Literal pins recomputed by simulating the judge stamp sequence.
"""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fowniddecb_route_doc_test.c").read_text()
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// uownidcnt_route_doc_test.c - the per-document UNFAILED OWNED
//            image IMG_ID-GATED COUNT resolves in the named
//            document (batch 232)
// ============================================================================
//
// WHY
//   Op 342 (batch 220) counts the owned records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 327 (batch 205) counts the unfailed owned records
//   at BOTH dims that ALSO carry a nonzero img_id, op 318
//   (batch 196) counts the unfailed owned records at BOTH
//   dims without the img_id split, op 291 charges the
//   owned records without the img_id split and NO dims
//   gate (count), op 270 counts the unfailed records with
//   an img_id without the owner split, op 351 (batch 229)
//   counts the failed owned records with a nonzero img_id
//   with NO dims gate, but no aggregate counts the
//   UNFAILED OWNED records that carry a nonzero img_id
//   with NO dims gate - the unfailed twin of
//   `failed_owned_id_image_count` op 351 (batch 229) on the
//   failed term, exactly as
//   `unfailed_owned_id_both_image_count` op 327 (batch 205)
//   twins `failed_owned_id_both_image_count` op 333 (batch
//   211) on the failed term and this count twins op 342 on
//   the failed term - the unfailed owned img_id-gated
//   family count member (count op 354; natural/decoded
//   charges follow; the unfailed complement of failed
//   owned family 351/352/353); it partitions op 342's
//   unfailed slice (with op 351) and sits inside op 291.
//   A host auditing the count of unfailed owned resources
//   could not count how many unfailed owned records stand
//   with an identity without per-record
//   op-112/117/118 scans. This count resolves
//   op 342 == op 354 + op 351 on EVERY stamp (pinned
//   0==0+0 fresh, 1==1+0 at the owned adopted stamp,
//   2==1+1 with the owned record itself stamp-failed at
//   img 9 - the failed gate drops the failed record here
//   while op 342 holds at 2, 2==1+1 with the background
//   record failed at img 0 - the owner gate drops the
//   background record here while op 312 counts it,
//   2==1+1 with the background record adopted at img 77 -
//   the owner gate drops the background record here while
//   op 324 counts it, 2==1+1 with the background record
//   adopted at img 0 - the img_id gate drops the background
//   record here while op 321 counts it, 2==1+1 with the
//   background record failed at img 77, 2==1+1 at every bg
//   zero-dims stamp - the bg stamps there all stand at
//   img_id 0, 1==0+1 with the owned idx0 record itself
//   stamp-failed at dec_w 0 beside the surviving failed
//   owned record - no dims term here while op 327 falls
//   to 0, 1==0+1 with that record failed at nat_w 0,
//   1==0+1 with that record re-stamped failed at img_id 0
//   while op 291 still counts 2, 1==0+1 in chrome with the
//   failed owned record beside the background record
//   failed at img 5 - the owner+failed gates drop both
//   here). Op 354 also sits inside op 342 (every counted
//   record carries an img_id and is an owned record):
//   pinned 1<=2 at the owned-failed stamp, 0<=2 at the
//   both-failed stamp, 0<=0 fresh, 0<=1 in chrome; and
//   inside op 291 (every counted record is an owned
//   record): pinned 1<=2 at the owned-failed stamp,
//   0<=2 at the both-failed stamps, 0<=2 fresh, 0<=1 in
//   chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 354 -> the UNFAILED OWNED img_id-gated
//                         COUNT of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND failed == 0, each charging 1
//                         - NO dims term -
//                         the unfailed twin of
//                         `failed_owned_id_image_count`
//                         op 351 (batch 229) on the failed term,
//                         exactly as
//                         `unfailed_owned_id_both_image_count`
//                         op 327 (batch 205) twins
//                         `failed_owned_id_both_image_count`
//                         op 333 (batch 211) on the failed
//                         term and this count twins op 342
//                         on the failed term; this count
//                         partitions op 342's unfailed slice
//                         with op 351)
//   Numeric op 354 is the next free slot after numeric op 353
//   (failed owned img_id-gated decoded bytes, batch 231);
//   numeric ops 0-353 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 342 read as the plain owned parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 117 pinning the failed word,
//   per-record op 118 pinning the owner word on the owned
//   record only,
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
//   background img_id-gated decoded bytes, op 248 failed
//   background img_id-gated count, op 349 failed background
//   img_id-gated natural bytes, op 350 failed background
//   img_id-gated decoded bytes, op 351 failed owned
//   img_id-gated count (failed companion), op 352 failed
//   owned img_id-gated natural bytes, op 353 failed owned
//   img_id-gated decoded bytes, op 243 with-img_id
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
# Fixture rename 231 -> 232 (bgx231 etc.)
for a,b in [("page-bgx231","page-bgx232"),("chrome-bgx231","chrome-bgx232"),
            ("bgx231","bgx232"),("page231.png","page232.png"),
            ("page2-231.png","page2-232.png"),("chrome231.png","chrome232.png")]:
    assert a in body, a
    body = body.replace(a,b)
# Keep title strings consistent (page-bgx232 etc. via names above)
# --- defines: add target+parents, demote old target to companion ---
old_def = """// Batch-231 FAILED OWNED img_id-gated DECODED BYTES (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES 353u"""
assert body.count(old_def)==1
new_def = """// Batch-231 failed owned img_id-gated decoded bytes (failed companion).
#define DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES 353u
// Batch-232 UNFAILED OWNED img_id-gated COUNT (no dims term).
#define DOC_IMAGE_UNFAILED_OWNED_ID_COUNT 354u
// Batch-220 owned img_id-gated count (op 342, plain parent).
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-169 owned count (op 291, inside parent).
#define DOC_IMAGE_OWNED_COUNT 291u"""
body = body.replace(old_def, new_def, 1)
# --- scans: replace whole scan block ---
start = body.index("// Failed owned img_id-gated decoded bytes by per-record")
end = body.index("int main(int argc, char **argv) {", start)
scans = """// Unfailed owned img_id-gated count by per-record
// scan - cross-check of op 354. (partition: op 342 ==
// op 354 + failed_own_id_count_scan).
static uint64_t unfailed_own_id_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed owned img_id-gated count by per-record scan -
// partition complement of op 354 inside op 342
// (op 342 == op 354 + this scan; cross-checks op 351).
static uint64_t failed_own_id_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Owned img_id-gated count by per-record scan - plain
// parent cross-check (op 342 == op 354 + failed twin).
static uint64_t own_id_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Background img_id-gated count by per-record scan -
// partition complement of op 354 inside op 243
// (op 243 == op 339-count twin + this scan; here:
// op 243 == own_id_count_scan + bg_id_count_scan).
static uint64_t bg_id_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

"""
body = body[:start] + scans + body[end:]
# --- renames: target macro + scan names + parent uses ---
body = body.replace("DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_", "DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_")
# scans: dec-scan names -> count-scan names (order matters)
body = body.replace("unfailed_own_id_dec_scan", "unfailed_own_id_count_scan")
body = body.replace("failed_own_id_dec_scan", "failed_own_id_count_scan")
body = body.replace("own_id_dec_scan", "own_id_count_scan")
body = body.replace("bg_id_dec_scan", "bg_id_count_scan")
# parent: owned id decoded (344) -> owned id count (342). NOTE: substring! DOC_IMAGE_OWNED_ID_DEC_BYTES contains? No overlap with target macro.
body = body.replace("DOC_IMAGE_OWNED_ID_DEC_BYTES", "DOC_IMAGE_OWNED_ID_COUNT")
# sec9 partition leg: bg dec + owned dec == id dec(245) -> bg count + owned count == id count(243)
a9 = """bg_id_count_scan(DOC_PAGE) + own_id_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0)"""
# after renames, ID_DEC_BYTES still present (define 245)
assert a9 in body, "sec9 leg not found after renames"
body = body.replace(a9, """bg_id_count_scan(DOC_PAGE) + own_id_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0)""", 1)
# inside legs pinned to op293 (owned dec bytes): keep? For count op354 inside op291 is correct parent.
# The 231 judge's <= DOC_IMAGE_OWNED_DEC_BYTES legs: 84<=244 etc. For count target (0/1) <= owned dec bytes also holds numerically in most stamps but semantically wrong; replace macro with OWNED_COUNT (291).
body = body.replace("DOC_IMAGE_OWNED_DEC_BYTES", "DOC_IMAGE_OWNED_COUNT")
# sec8 local vars
body = body.replace("page_bg_id_dec", "page_uown_id_count").replace("chrome_bg_id_dec", "chrome_uown_id_count")
s = header + body
# --- recompute literal target pins by simulating stamp sequence ---
def fresh(owners):
    return [{"owner": o, "img": 0, "failed": 0} for o in owners]
recs = {"PAGE": fresh([True, True, False]), "CHROME": fresh([True, False])}
def target(doc):
    return sum(1 for r in recs[doc] if r["owner"] and r["img"] != 0 and r["failed"] == 0)
tok = re.compile(r"stamp_image\(DOC_(PAGE|CHROME), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+)\)"
                 r"|LIFE_RESET|legacy_load\(kPageHtml"
                 r"|DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_(PAGE|CHROME), 0, 0, 0\) == (\d+)")
out=[]; pos=0; nfix=0; dist={}
for m in tok.finditer(s):
    out.append(s[pos:m.start()])
    txt=m.group(0)
    if txt.startswith("stamp_image"):
        doc, idx, failed, img = m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))
        if idx < len(recs[doc]):
            recs[doc][idx].update({"failed": failed, "img": img})
        out.append(txt)
    elif txt=="LIFE_RESET":
        recs["PAGE"]=fresh([True,True,False]); out.append(txt)
    elif txt.startswith("legacy_load"):
        recs["PAGE"]=fresh([True,True,False]); out.append(txt)
    else:
        doc, old = m.group(9), int(m.group(10))
        val=target(doc); dist[val]=dist.get(val,0)+1
        if val!=old: nfix+=1
        out.append(f"DOC_IMAGE_UNFAILED_OWNED_ID_COUNT, DOC_{doc}, 0, 0, 0) == {val}")
    pos=m.end()
out.append(s[pos:])
s="".join(out)
(ROOT/"judges/multidoc/uownidcnt_route_doc_test.c").write_text(s)
print("wrote uownidcnt")
print("literal pins changed:", nfix)
print("target distribution:", sorted(dist.items()))
print("target define:", "DOC_IMAGE_UNFAILED_OWNED_ID_COUNT 354u" in s)
print("ownidcnt parent uses:", s.count("DOC_IMAGE_OWNED_ID_COUNT"))
print("bgx232:", s.count("bgx232"), "bgx231 leftover:", s.count("bgx231"))
print("failed-dec target uses leftover:", s.count("DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_"))
print("dec_scan leftover:", s.count("_dec_scan"))
print("ID_DEC_BYTES uses:", s.count("DOC_IMAGE_ID_DEC_BYTES"))
