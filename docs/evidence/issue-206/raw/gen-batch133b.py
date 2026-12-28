#!/usr/bin/env python3
"""Insert op-255 twin checks after each batch-132 op-254 standing check.

Matching: find each label substring, then the first '");\n' after it ends the
block; append a sibling check for DOC_IMAGE_TOTAL_BOTH_DEC_BYTES with probe
figures. Also extends the fresh-leg op254 check with an op255==0 term
(in-place), and appends leg-8 twins (snapshot consts, unknown-doc, far-arg,
mutate-nothing).
Figures (page, chrome) for op255 = sum over records with nat_w!=0 &&
nat_h!=0 && dec_w!=0 && dec_h!=0 (dec_w*dec_h*4) over ALL records:
fresh (0,0); idx0 adopted 160; idx1 failed 244; img0 184; nat0x5 160;
nat5x0 160; dec0x9 160; dec3x0 160; idx0-failed 160; chrome (160,48);
after reset (0,48); after reload (0,48).
Pins chosen per stage (probe-batch133):
 idx0: 231=160, 234=0, 250=160, 254=800, 253=1
 idx1f: 231=244, 234=84, 250=244, 254=900, 253=2
 img0: 231=160, 234=24, 248=160, 250=184, 254=836, 253=2
 nat0x5/nat5x0: 231=160, 250=244, 254=800, 253=1
 dec0x9/dec3x0: 231=160, 250=160, 254=800, 253=1
 idx0f: 231=160, 234=160, 250=160, 254=800, 253=1
 chrome: page 231=160,234=160,254=800,253=1 / chrome 231=48,234=48,254=64,253=1; page 160, chrome 48
"""
import pathlib

p = pathlib.Path("judges/multidoc/totalbothd_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op254 check with op255 ---
old_fresh = (
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0");\n')
assert old_fresh in s, "fresh op254 block not found"
s = s.replace(old_fresh,
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0; op 255 answers 0");\n', 1)

FIGS = [
    ("op 254 identical from chrome selection (fresh",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 255 identical from chrome selection (fresh figures)");\n'),
    ("op 254 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 255 identical from page selection (selection-independent)");\n'),
    ("op 254 page 800 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 255 page 160 at once (ungated; every both-dims record weighed at decoded dims), op 231 pinned 160 (pinned overlap), op 211/234 pinned 0/0 (failed separation, inverted), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 page 900 (both records stand at natural AND decoded dims",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 255 page 244 (both records stand at natural AND decoded dims, weighed 160+84 - ungated), op 231 pinned 244 (pinned overlap), op 234 pinned 84 (failed separation), op 253 pinned 2 (count/charge separation), op 250 pinned 244 (charge overlap), op 254 pinned 900 (charge separation)");\n'),
    ("op 254 page 836 in full (idx 1 still weighs 36 here - NO img_id term;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 255 page 184 in full (idx 1 still weighs 24 here - NO img_id term; adopted idx 0 stands at both dims), op 231/248 pinned 160/160 (img_id separation), op 234 pinned 24, op 253 pinned 2 (count/charge separation), op 250 pinned 184 (charge overlap), op 254 pinned 836 (charge separation)");\n'),
    ("op 254 page 800 (idx 1 drops here by the nat terms themselves - nat_w 0 charges nothing either way;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 255 page 160 (idx 1 drops here by the nat terms themselves - nat_w 0; adopted idx 0 stands at both dims), op 231 pinned 160 (pinned overlap), op 253 pinned 1 (count/charge separation), op 250 pinned 244 (nat separation), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 page 800 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 255 page 160 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 231 pinned 160, op 253 pinned 1, op 250 pinned 244 (nat separation), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 page 800 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands at both dims), op 230 pinned 800 (pinned overlap), op 253 pinned 1 (count/charge separation), op 249 pinned 900",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 255 page 160 (idx 1 drops here by the dec terms themselves - dec_w 0 charges nothing either way; adopted idx 0 stands at both dims), op 231 pinned 160 (pinned overlap), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap, dec separation rides the gate), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 page 800 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 255 page 160 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 231 pinned 160, op 253 pinned 1, op 250 pinned 160 (charge overlap, dec separation rides the gate), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 page 800 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 230 pinned 800",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 restamped failed: op 255 page 160 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 231 pinned 160 (pinned overlap), op 234 pinned 160 (pinned overlap, failed-gated twin), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap), op 254 pinned 800 (charge separation)");\n'),
    ("op 254 chrome 64, page pinned 800",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 255 chrome 48, page pinned 160 (op 231 pinned 160/48 - pinned overlap; op 234 pinned 160/48 - failed-gated twin; op 253 pinned 1/1 - count/charge separation; op 254 pinned 800/64 - charge separation)");\n'),
    ("out-of-range stamp (idx 99) moves no total both-dims natural bytes",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "out-of-range stamp (idx 99) moves no total both-dims decoded bytes");\n'),
    ("nonzero op 254 identical from chrome selection (far args ignored)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,\n'
     '              "nonzero op 255 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 254/counts/bytes/out_buf unmoved (page selection)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n'
     '              "pure reads: op 255/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 254 falls to 0 with cleared records, chrome pinned 64",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "page reset: op 255 falls to 0 with cleared records, chrome pinned 48");\n'),
]

for label, twin in FIGS:
    i = s.find(label)
    assert i >= 0, f"label not found: {label[:60]}"
    j = s.find('");\n', i)
    assert j >= 0, label[:40]
    end = j + len('");\n')
    s = s[:end] + twin + s[end:]

# --- leg-8 twins ---
# snapshot consts after chrome_total_both_nat_bytes
old = ('        const uint64_t chrome_total_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);\n')
assert old in s
s = s.replace(old, old +
'        const uint64_t page_total_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_total_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 254 with unknown doc_id answers 0");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 255 with unknown doc_id answers 0");\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_nat_bytes,\n'
'              "arg1/arg2/arg_bytes ignored for op 254: far-out-of-range args still answer standing figures");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_dec_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_dec_bytes,\n'
'              "arg1/arg2/arg_bytes ignored for op 255: far-out-of-range args still answer standing figures");\n', 1)

old = ('              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_nat_bytes &&\n')
assert old in s
s = s.replace(old, old +
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_dec_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_dec_bytes &&\n', 1)

p.write_text(s)
print("op255 twins inserted; total_both_dec_bytes refs:", s.count("DOC_IMAGE_TOTAL_BOTH_DEC_BYTES"),
      "checks:", s.count("check("))
