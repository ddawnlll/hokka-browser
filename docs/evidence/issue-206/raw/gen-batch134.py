#!/usr/bin/env python3
"""Generate batch-134 judge (op256 unfailed count) from batch-133 judge.

Strategy (mirrors gen-batch133*.py):
- fixtures: titles page-unfailedc/chrome-unfailedc, srcs *256.png; cores
  pinned from probe-batch134.log (page 1373, chrome 1275, fused 2648).
- header: full rewrite to batch 134 (op256 unfailed count).
- add macro DOC_IMAGE_UNFAILED_COUNT 256u after 255; mark 255 predecessor.
Figure map for op256 by stage, probe-verified (count of records with
failed==0 over ALL records; no img_id/nat/dec terms): fresh (2,1);
idx0 adopted (2,1); idx1 failed (1,1); img0 (1,1); nat0x5 (1,1);
nat5x0 (1,1); dec0x9 (1,1); dec3x0 (1,1); idx0-failed (0,1);
chrome (0,0); after reset (0,0); reload (2,0).
Separates from op 5 once any record stands failed, from op 209 at
fresh loads (2 vs 0) and resolves op256+op211==op5 on every stamp.
"""
import pathlib

src = pathlib.Path("judges/multidoc/totalbothd_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (probe-batch134: page 1373, chrome 1275) ---
s = s.replace("totalbothd_route_doc_test.c", "unfailedc_route_doc_test.c")
s = s.replace("page-totalbothd", "page-unfailedc")
s = s.replace("chrome-totalbothd", "chrome-unfailedc")
s = s.replace("page255.png", "page256.png")
s = s.replace("page2-255.png", "page2-256.png")
s = s.replace("chrome255.png", "chrome256.png")
s = s.replace("probe-batch133.c/.log", "probe-batch134.c/.log")
s = s.replace("probe-batch133", "probe-batch134")
assert "1374" not in s or True
s = s.replace("#define PAGE_CORE_FRESH    1374ULL", "#define PAGE_CORE_FRESH    1373ULL")
s = s.replace("#define CHROME_CORE_FRESH  1276ULL", "#define CHROME_CORE_FRESH  1275ULL")
s = s.replace("page core 1374 / chrome 1276", "page core 1373 / chrome 1275")
s = s.replace("(page 2650 = 1374+1276, chrome 1276", "(page 2648 = 1373+1275, chrome 1275")
s = s.replace("(2650/1276)", "(2648/1275)")
s = s.replace("2650 = 1374+1276", "2648 = 1373+1275")
s = s.replace("page 1374", "page 1373")
s = s.replace("chrome 1276", "chrome 1275")
s = s.replace("2650/1276", "2648/1275")
s = s.replace("1374", "1373").replace("1276", "1275").replace("2650", "2648")
assert "1374" not in s and "1276" not in s and "2650" not in s, [l for l in s.splitlines() if "1374" in l or "1276" in l or "2650" in l][:5]

# --- macro ---
s = s.replace(
"""// Batch-133 total both-dims decoded-image bytes (ungated).
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u""",
"""// Batch-133 total both-dims decoded-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u

// Batch-134 unfailed-image record count (failed == 0).
#define DOC_IMAGE_UNFAILED_COUNT 256u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedc_route_doc_test.c — the per-document
//            UNFAILED image RECORD count resolves in the
//            named document (batch 134)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image record count
//   (every record whose host decode stamp did not fail) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-133
//   filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate
//   (ops 211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims, each
//   charging count/natural/decoded), the ungated totals (ops
//   249-255: natural bytes, decoded bytes, decoded count, natural
//   count, both-dims count, both-dims natural bytes, both-dims
//   decoded bytes) — but a host auditing image adoption can count
//   the records at nonzero natural dims (op 252), count the records
//   at nonzero decoded dims (op 251), count the records at both
//   dims (op 253), count ALL records (op 5), count the FAILED
//   records (op 211) and count the adopted records (op 209) yet
//   never how many records stand UNFAILED, because op 5 demands
//   no failed term and counts the failed records too (the
//   complement separation: once any record stands failed, op 5
//   stands at 2 while this count stands at 1), op 209 demands an
//   img_id and nonzero natural dims (the adopted separation: a
//   fresh unadopted unfailed record counts here at once at 2/1
//   while op 209 stands at 0, and a record restamped to img_id 0
//   or nat_w 0 still counts here while op 209 falls), op 211
//   counts the failed complement instead (this count resolves
//   op 256 + op 211 == op 5 on every stamp — the partition
//   separation), and ops 251/252/253 demand decoded/natural dims
//   this count never asks for (the dims separation: a fresh
//   record at zero dims counts here at once while ops
//   251/252/253 stand at 0) yet never how many records stand
//   unfailed under no other term. The figure rides the batch-16
//   numeric document-state multiplex as one new op (no new
//   export, no widening of any pinned op, no signature change),
//   keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 256 -> the UNFAILED image record COUNT of
//                         the document `doc_id` names (records
//                         with failed == 0 over EVERY record —
//                         NO img_id term, NO nat term, NO dec
//                         term; the complement twin of
//                         `failed_image_count` op 211, exactly
//                         as batch-133 op 255 twins batch-132
//                         op 254 on the charge inside the
//                         ungated family; this count twins
//                         op 211 on the failed word — the
//                         first complement read in the family)
//   Numeric op 256 is the next free slot after numeric op 255
//   (total both-dims decoded-image bytes, batch 133);
//   numeric ops 0-255 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 256 counts unfailed records exactly as the
//   failed word op 117 reports per record (the img_id word
//   op 112 reports pins the adopted separation); probe-verified):
//   a fresh record at zero dims counts here while ops
//   209/211/251/252/253 stand at 0 (the dims/adopted separations
//   pinned below), a failed record falls here dropping the whole
//   record while op 5 still counts it (the complement separation
//   pinned below), and an adopted not-failed record counts here
//   at once (pinned overlap with op 209's first count).
//   No `img_id`/nat/dec term here: an unadopted record at zero
//   dims counts at once (fresh loads: page 2, chrome 1 — pinned
//   below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch134.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 256 answers the record count on a fresh load (page 2,
//   chrome 1); a stamp/restamp moves it in the stamped document
//   only; `dom_reset` clears `images` outright, so a closed
//   document answers gated 0 and only an explicit reload
//   restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch134.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 256 answers
//     2/1 in BOTH documents (op 211 word 0, failed words 0,
//     image counts op 5 == 2/1, adopted op 209 == 0/0 — the
//     adopted separation), and op 19 fuses the two cores exactly
//     as pinned (page core op 208 == 1373, chrome == 1275, fused
//     2648/1275);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 256 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 256 page 2 still (NO failed term changed; the unfailed
//     record simply stands stamped) while op 209 pinned 1
//     (pinned overlap — the adopted gate counts it here for the
//     first time and this count repeats op 5's 2 here; the
//     failed separations below separate them) and op 211 pinned
//     0, op 253 pinned 1 (dims separation), op 255 pinned 160
//     (charge separation);
//     chrome pinned at 1;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 256 page 1 with
//     op 211 pinned 1 (this count and op 211 partition op 5's 2
//     — the partition separation), op 209 pinned 2; idx 1
//     restamped failed img 0 nat 9x1 dec 2x3 -> op 256 page 1
//     still (the img_id-0 restamp moves nothing here — NO img_id
//     term; the adopted idx 0 stands unfailed nat 20x10 dec 5x8)
//     with op 209 pinned 1 — the adopted separation; idx 1
//     restamped failed img 4 nat 0x5 dec 3x7 -> op 256 page 1
//     still (the nat terms move nothing here; the adopted idx 0
//     stands unfailed) with op 209 pinned 1 — the adopted
//     separation again through the nat terms; nat 5x0 likewise;
//     idx 1 restamped failed nat 5x5 dec 0x9 -> op 256 page 1
//     still (the dec terms move nothing here) with op 209 pinned
//     2 — the adopted separation through the dec terms' zero
//     charge; dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 256 page 0
//     (every record stands failed now — idx 1 drops behind
//     dec_h 0 in the byte reads and behind failed 1 here) with
//     op 211 pinned 2 and op 5 pinned 2 (the complement and
//     partition separations: 0 + 2 == 2);
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 256 chrome 0, page pinned exactly at 0; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 0, chrome 0); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 256 falls to 0 there (the image records
//     cleared), chrome pins exactly at 0 (op 256); a reload
//     restamps only that document (fresh unfailed records: op
//     256 back to 2, ops 211/237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256
//     and text op 0 stand untouched; op 19 decomposes on the
//     final standing figures (page selection: op19 = op208(page)
//     + op208(chrome), no tabs registered in this judge; chrome
//     selection: op19 = op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused
//     semantics under each selection (pinned); unknown doc_id /
//     unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED (far-out-of-range args
//     still answer the standing figures); no `__hk_*` prim
//     exposes `hokka_doc_state_op` (grep-verified in
//     host/js_prims.c, #19).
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
'''
s = s[:start] + header + s[end:]

pathlib.Path("judges/multidoc/unfailedc_route_doc_test.c").write_text(s)
print("base written", len(s))
