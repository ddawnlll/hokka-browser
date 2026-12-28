#!/usr/bin/env python3
"""Insert op-256 twin checks after each batch-133 op-255 standing check.

Matching: find each label substring, then the first '");\\n' after it ends the
block; append a sibling check for DOC_IMAGE_UNFAILED_COUNT with probe
figures. Also extends the fresh-leg op255 check with an op256==2/1 term
(in-place), and appends leg-8 twins (snapshot consts, unknown-doc, far-arg,
mutate-nothing).
Figures (page, chrome) for op256 = count of records with failed==0 over
ALL records; no img_id/nat/dec terms:
fresh (2,1); idx0 adopted (2,1); idx1 failed (1,1); img0 (1,1);
nat0x5 (1,1); nat5x0 (1,1); dec0x9 (1,1); dec3x0 (1,1); idx0-failed (0,1);
chrome (0,0); after reset (0,0); after reload (2,0).
Pins chosen per stage (probe-batch134):
 idx0: 5=2, 209=1, 211=0, 253=1, 255=160
 idx1f: 5=2, 209=2, 211=1, 253=2, 255=244
 img0: 5=2, 209=1, 211=1, 253=2, 255=184
 nat0x5/nat5x0: 5=2, 209=1, 211=1, 253=1, 255=160
 dec0x9/dec3x0: 5=2, 209=2, 211=1, 253=1, 255=160
 idx0f: 5=2, 209=2, 211=2, 253=1, 255=160
 chrome: page 5=2,211=2,255=160 / chrome 5=1,211=1,209=1,255=48; page 0, chrome 0
"""
import pathlib

p = pathlib.Path("judges/multidoc/unfailedc_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op255 check with op256 ---
old_fresh = (
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0; op 255 answers 0");\n')
assert old_fresh in s, "fresh op255 block not found"
s = s.replace(old_fresh,
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0; op 255 answers 0; op 256 answers 2/1 (every fresh record stands unfailed at zero dims - the dims/adopted separations)");\n', 1)

FIGS = [
    ("op 255 identical from chrome selection (fresh",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "op 256 identical from chrome selection (fresh figures)");\n'),
    ("op 255 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "op 256 identical from page selection (selection-independent)");\n'),
    ("op 255 page 160 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 256 page 2 still (unfailed record stands stamped - NO failed term changed), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation)");\n'),
    ("op 255 page 244",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 256 page 1 (idx 1 drops here by the failed term; idx 0 stands unfailed), op 5 pinned 2 (complement separation: op 256 + op 211 == 2, the partition), op 211 pinned 1 (complement twin), op 209 pinned 2 (adopted separation), op 253 pinned 2 (dims separation), op 255 pinned 244 (charge separation)");\n'),
    ("op 255 page 184 in full",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 256 page 1 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin, partition 1+1==2), op 253 pinned 2 (dims separation), op 255 pinned 184 (charge separation)");\n'),
    ("op 255 page 160 (idx 1 drops here by the nat terms themselves - nat_w 0;",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 256 page 1 still (nat_w 0 moves nothing here - NO nat term; adopted idx 0 stands unfailed), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation)");\n'),
    ("op 255 page 160 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 256 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation)");\n'),
    ("op 255 page 160 (idx 1 drops here by the dec terms themselves - dec_w 0 charges nothing either way;",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 256 page 1 still (dec_w 0 moves nothing here - NO dec term; adopted idx 0 stands unfailed), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation)");\n'),
    ("op 255 page 160 in full (dec_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 256 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation)");\n'),
    ("page idx 0 restamped failed: op 255 page 160",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 0 restamped failed: op 256 page 0 (every record stands failed now - the failed toggle moves this count to 0 while op 255 stands pinned at 160), op 211 pinned 2 (complement twin, partition 0+2==2), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 253 pinned 1 (dims separation)");\n'),
    ("op 255 chrome 48, page pinned 160",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 256 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin, partitions 0+2==2 and 0+1==1; op 209 pinned 2/1 - adopted separation; op 255 pinned 160/48 - charge separation)");\n'),
    ("out-of-range stamp (idx 99) moves no total both-dims decoded bytes",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "out-of-range stamp (idx 99) moves no unfailed count");\n'),
    ("nonzero op 255 identical from chrome selection (far args ignored)",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 0,\n'
     '              "nonzero op 256 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 255/counts/bytes/out_buf unmoved (page selection)",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n'
     '              "pure reads: op 256/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 255 falls to 0 with cleared records, chrome pinned 48",
     '        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "page reset: op 256 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record)");\n'),
]

for label, twin in FIGS:
    i = s.find(label)
    assert i >= 0, f"label not found: {label[:60]}"
    j = s.find('");\n', i)
    assert j >= 0, label[:40]
    end = j + len('");\n')
    s = s[:end] + twin + s[end:]

# --- reload pin: after the op-252 reload check, append op256 reload check ---
old_rel = ('              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252 0); chrome pinned 1");\n')
assert old_rel in s, "reload op252 label not found"
rel_twin = (
'        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "page reload restamps its records (fresh records stand unfailed: op 256 back to 2); chrome pinned 0");\n')
s = s.replace(old_rel, old_rel + rel_twin, 1)

# --- leg-8 twins ---
old = ('        const uint64_t chrome_total_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);\n')
assert old in s
s = s.replace(old, old +
'        const uint64_t page_unfailed_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_unfailed_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0);\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 255 with unknown doc_id answers 0");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 256 with unknown doc_id answers 0");\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_dec_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_dec_bytes,\n'
'              "arg1/arg2/arg_bytes ignored for op 255: far-out-of-range args still answer standing figures");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_count,\n'
'              "arg1/arg2/arg_bytes ignored for op 256: far-out-of-range args still answer standing figures");\n', 1)

old = ('              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_dec_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_dec_bytes &&\n')
assert old in s
s = s.replace(old, old +
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == page_unfailed_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_unfailed_count &&\n', 1)

p.write_text(s)
print("op256 twins inserted; unfailed_count refs:", s.count("DOC_IMAGE_UNFAILED_COUNT"),
      "checks:", s.count("check("))
