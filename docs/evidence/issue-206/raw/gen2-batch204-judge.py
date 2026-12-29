#!/usr/bin/env python3
"""Generate batch204 RED judge from batch203 judge, line-based transforms.
Op326 = decoded twin of op325: page adopted 24 (dec2x3), chrome 8 (dec2x1);
partitions op276 (160 owned, 184 adopted, 8 chrome); inside op323."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ubgidbothnb_route_doc_test.c").read_text()

# filename + fixtures (order: longer first)
s = s.replace("ubgidbothnb_route_doc_test.c", "ubgidbothdb_route_doc_test.c")
s = s.replace("ubgidbothnb", "ubgidbothdb")
for a, b in [("page-bg325", "page-bg326"), ("chrome-bg325", "chrome-bg326"),
             ("cbg325.png", "cbg326.png"), ("bg325.png", "bg326.png"),
             ("page325.png", "page326.png"), ("page2-325.png", "page2-326.png"),
             ("chrome325.png", "chrome326.png")]:
    assert a in s, a
    s = s.replace(a, b)

# header
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ubgidbothdb_route_doc_test.c — the per-document UNFAILED
//            background image IMG_ID+BOTH-GATED DECODED BYTES
//            resolves in the named document (batch 204)
// ============================================================================
//
// WHY
//   Op 325 (batch 203) weighs the unfailed background records at
//   BOTH dims that ALSO carry a nonzero img_id by natural bytes,
//   op 323 weighs the unfailed ownerless records at BOTH dims by
//   decoded bytes without the img_id split, op 276 weighs the
//   unfailed adopted records at BOTH dims by decoded bytes
//   without the owner split, op 306 counts the background
//   records at BOTH dims, and op 253 counts every record at
//   BOTH dims, but no aggregate weighs the UNFAILED background
//   records at BOTH dims that ALSO carry a nonzero img_id by
//   DECODED bytes — the decoded-bytes twin of op 325 on the
//   charge, completing the owner x img_id x charge matrix on
//   the both gate (count op 324 / natural op 325 / decoded
//   op 326). A host auditing live background resources could
//   not weigh how many decoded bytes such records stand at
//   without per-record op-112/113/114/115/116/117/118 scans.
//   This sum resolves op 326 + (unfailed owned img_id+both-
//   gated decoded scan) == op 276 on EVERY stamp (pinned
//   0+0==0 fresh, 0+160==160 at the owned stamps,
//   24+160==184 with the background record adopted at img_id 77,
//   0+160==160 with the background record adopted at img_id 0 —
//   the img_id gate drops it here while op 323 still weighs it
//   at 24 — 8+0==8 in chrome with the background record adopted
//   at img_id 5). Op 326 also sits inside op 323 (every weighed
//   record is an unfailed background both-gated record): pinned
//   24<=24 at the background-adopted stamp, 0<=24 at the
//   img_id-0 stamp, 8<=8 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 326 -> the UNFAILED background img_id+both-gated
//                         DECODED BYTES of the document `doc_id` names
//                         (dec_w*dec_h*4 over records with failed == 0
//                         AND dom_dense == NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — the decoded-bytes twin of
//                         op 325 (batch 203) on the charge, exactly as
//                         `unfailed_background_both_decoded_image_bytes`
//                         op 323 (batch 201) twins
//                         `unfailed_background_both_natural_image_bytes`
//                         op 322 (batch 200) on the charge and this sum
//                         twins op 323 on the img_id term; this sum
//                         twins `unfailed_id_nat_dec_decoded_image_bytes`
//                         op 276 (batch 154) on the owner gate; this sum
//                         partitions op 276 with the unfailed owned
//                         img_id+both-gated decoded scan)
//   Numeric op 326 is the next free slot after numeric op 325
//   (unfailed background img_id+both-gated natural bytes, batch 203);
//   numeric ops 0-325 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 312/op 321 read as the background both-gated
//   parents, op 276 read as the partition parent, per-record
//   op 112 pinning the img_id word on the background record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 227 failed img_id+both-gated
//   count, op 229 failed img_id+both-gated decoded bytes, op 231
//   adopted both-gated decoded bytes, op 288 ownerless count,
//   op 289 ownerless natural bytes, op 290 ownerless decoded
//   bytes, op 291 owned count, op 232/233/234 failed both-gated
//   trio, op 211 failed count), far-args identity, unknown-doc 0,
//   reset/reload lifecycle.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
"""
s = header + s[hdr_end:]

HEAD = "DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES"
HEAD326 = "DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES"

# defines: insert companions before headline define, retitle headline
old_def = ("// Batch-203 unfailed background img_id+both-gated natural bytes.\n"
           "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u")
assert s.count(old_def) == 1
s = s.replace(old_def,
    "// Batch-201 unfailed background both-gated decoded bytes (op 323, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u\n"
    "// Batch-203 unfailed background img_id+both-gated natural bytes (op 325, charge twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u\n\n"
    "// Batch-204 unfailed background img_id+both-gated decoded bytes.\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u")

# headline uses -> 326 (keep the define line for 325 intact: uses have ", DOC_")
s = s.replace(f"{HEAD}, DOC_PAGE", f"{HEAD326}, DOC_PAGE")
s = s.replace(f"{HEAD}, DOC_CHROME", f"{HEAD326}, DOC_CHROME")
s = s.replace(f"{HEAD}, DOC_UNKNOWN", f"{HEAD326}, DOC_UNKNOWN")
assert f"{HEAD} 325u" in s and f"{HEAD326} 326u" in s

# scan names + charges
s = s.replace("unfailed_bg_id_both_nat_scan", "unfailed_bg_id_both_dec_scan")
s = s.replace("unfailed_owned_id_both_nat_scan", "unfailed_owned_id_both_dec_scan")
old_charge = ("hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *\n"
              "                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;")
new_charge = ("hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *\n"
              "                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;")
assert s.count(old_charge) == 2, s.count(old_charge)
s = s.replace(old_charge, new_charge)
s = s.replace("// Unfailed background img_id+both-gated count by per-record scan —",
              "// Unfailed background img_id+both-gated decoded bytes by per-record scan —")
s = s.replace("// Unfailed owned img_id+both-gated count by per-record scan —",
              "// Unfailed owned img_id+both-gated decoded bytes by per-record scan —")
s = s.replace("cross-check of op 325", "cross-check of op 326")
s = s.replace("op 325 + unfailed_owned_id_both_dec_scan == op 277", "op 326 + unfailed_owned_id_both_dec_scan == op 276")
s = s.replace("op 325 + this scan == op 277", "op 326 + this scan == op 276")
s = s.replace("raw/probe-batch203.c", "raw/probe-batch204.c")

# partition RHS: owned_scan == op275(NAT_BYTES) -> op276(DEC_BYTES), preceded by scan line
for doc in ("DOC_PAGE", "DOC_CHROME"):
    a = (f"unfailed_owned_id_both_dec_scan({doc}) ==\n"
         f"                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0)")
    b = (f"unfailed_owned_id_both_dec_scan({doc}) ==\n"
         f"                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, {doc}, 0, 0, 0)")
    assert a in s, doc
    s = s.replace(a, b)

lines = s.split("\n")
out = []
for ln in lines:
    # headline figures on headline-define lines only
    if HEAD326 in ln and "== 36" in ln:
        ln = ln.replace("== 36", "== 24")
    if HEAD326 in ln and "== 72" in ln:
        ln = ln.replace("== 72", "== 8")
    out.append(ln)
s = "\n".join(out)

# inside pin: the <= line in again-check becomes headline <= op323; add op325==36 + op323==24 companions after it
lines = s.split("\n")
out = []
fixed = 0
for i, ln in enumerate(lines):
    if ln.strip().startswith("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <="):
        # <= spans two lines: RHS define on i+1, headline ==24 line on i+2 (already retargeted)
        rhs = lines[i+1]
        assert "DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES" in rhs, rhs
        out.append(ln)
        out.append(rhs.replace("DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES", "DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES"))
        out.append("              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&")
        fixed += 1
        lines[i+1] = rhs  # keep; only skip nothing extra
        continue
    if ln is not None:
        out.append(ln)
s = "\n".join(x for x in out if x is not None)
assert fixed == 1, fixed

# sec7 companions: after chrome headline ==8 line add op325 chrome 72 + op323 chrome 8
lines = s.split("\n")
out = []
added = 0
for ln in lines:
    out.append(ln)
    if (HEAD326 + ", DOC_CHROME, 0, 0, 0) == 8 &&" in ln and added == 0
        and "IMG_ID" not in ln):
        # only the sec7 headline line (followed by page==0 line); guard by next-line check below via flag
        pass
# simpler: targeted string insert anchored on sec7 unique triple
anchor = ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&\n"
          "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n"
          "              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&")
assert s.count(anchor) == 1, s.count(anchor)
s = s.replace(anchor, anchor +
    "\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&"
    "\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&")

# sec8 var
assert "chrome_bg_id_both == 72" in s
s = s.replace("chrome_bg_id_both == 72", "chrome_bg_id_both == 8")
s = s.replace("op 325 ignores arg1/arg2/arg_bytes (0/72)", "op 326 ignores arg1/arg2/arg_bytes (0/8)")

# message prose
subs = [
 ("op 325 page 36 (unfailed bg record with img_id weighs here; op 312 falls to 0, op 322 weighs 36), partition 36+800==836",
  "op 326 page 24 (unfailed bg record with img_id weighs here; op 312 falls to 0, op 323 weighs 24, op 325 weighs 36), partition 24+160==184"),
 ("op 325 page 36 (img_id restored weighs here again; op 322 36, op 324 1), partition 36+800==836",
  "op 326 page 24 (img_id restored weighs here again; op 323 24, op 325 36, op 324 1), partition 24+160==184"),
 ("op 325 chrome 72 (unfailed bg record with img_id weighs here; op 275 chrome 72 owned-side 0, op 322 chrome 72), op 325 page 0 still, partition 72+0==72 chrome",
  "op 326 chrome 8 (unfailed bg record with img_id weighs here; op 276 chrome 8 owned-side 0, op 323 chrome 8, op 325 chrome 72), op 326 page 0 still, partition 8+0==8 chrome"),
 ("op 325 page 0 still (owned record never counts here; op 275 weighs 800 owned), op 253 pinned 1, partition 0+800==800",
  "op 326 page 0 still (owned record never weighs here; op 276 weighs 160 owned), op 253 pinned 1, partition 0+160==160"),
 ("op 325 page 0 still (owned records never count here; op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 0+800==800",
  "op 326 page 0 still (owned records never weigh here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 0+160==160"),
 ("op 325 page 0 still (failed gate + img_id gate drop the bg record here; op 312 counts 1), op 253 pinned 3, partition 0+800==800",
  "op 326 page 0 still (failed gate + img_id gate drop the bg record here; op 312 counts 1), op 253 pinned 3, partition 0+160==160"),
 ("op 325 page 0 still (img_id gate drops the bg record here while op 321 still counts 1 — the img_id separation; op 275 falls to 800), partition 0+800==800",
  "op 326 page 0 still (img_id gate drops the bg record here while op 323 still weighs 24 — the img_id separation; op 276 falls to 160), partition 0+160==160"),
 ("op 325 page 0 still (failed gate drops the bg record here; op 312 counts 1, op 227 counts 2), partition 0+800==800",
  "op 326 page 0 still (failed gate drops the bg record here; op 312 counts 1, op 227 counts 2), partition 0+160==160"),
 ("partition 0+800==800", "partition 0+160==160"),
 ("op 325 page 0 still,", "op 326 page 0 still,"),
 ("op 325 identical from chrome selection (fresh figures)", "op 326 identical from chrome selection (fresh figures)"),
 ("op 325 identical from page selection (selection-independent)", "op 326 identical from page selection (selection-independent)"),
 ("op 325 page 0 / chrome 0 (no both dims yet), op 277 pinned 0/0, op 321 pinned 0/0, partition 0+0==0",
  "op 326 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"),
 ("repeated op 325 reads move nothing", "repeated op 326 reads move nothing"),
 ("op 325 page 0 (records cleared outright), chrome 72 still", "op 326 page 0 (records cleared outright), chrome 8 still"),
 ("op 325 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
  "op 326 page 0 restored (records re-registered unstamped at load), partition 0+0==0"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b)
    else:
        print("WARN message not found:", a[:70])

outp = ROOT / "judges/multidoc/ubgidbothdb_route_doc_test.c"
outp.write_text(s)
print(f"wrote {outp} ({len(s)} bytes)")
assert f"{HEAD326} 326u" in s and f"{HEAD} 325u" in s
assert "DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u" in s
print("sanity OK")
