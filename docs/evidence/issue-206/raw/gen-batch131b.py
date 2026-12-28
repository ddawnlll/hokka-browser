#!/usr/bin/env python3
"""Insert op-253 twin checks after each batch-130 op-252 standing check.

Matching: find each label substring, then the first '");\n' after it ends the
block; append a sibling check for DOC_IMAGE_TOTAL_BOTH_COUNT with probe figures.
Also extends the fresh-leg op252 check with an op253==0 term (in-place), and
appends leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figures (page, chrome) for op253 = count of records with nat_w!=0 && nat_h!=0
&& dec_w!=0 && dec_h!=0 over ALL records:
fresh (0,0); idx0 adopted 1; idx1 failed 2; img0 2; nat0x5 1;
nat5x0 1; dec0x9 1; dec3x0 1; idx0-failed 1; chrome (1,1);
after reset (0,1); after reload (0,1).
Pins chosen per stage (probe-batch131):
 idx0: 213=1, 227=0, 232=0, 249=800, 251=1, 252=1
 idx1f: 213=2, 227=1, 232=1, 249=900, 251=2, 252=2
 img0: 213=1, 227=0, 232=1, 243=1, 249=836, 251=2, 252=2
 nat0x5/nat5x0: 213=1, 251=2, 252=1
 dec0x9/dec3x0: 213=1, 251=1, 252=2
 idx0f: 213=1, 227=1, 232=1, 251=1, 252=2
 chrome: page 213=1,227=1,232=1 / chrome 213=1,227=1,232=1; page pinned 1, chrome 1
"""
import pathlib

p = pathlib.Path("judges/multidoc/totalbothc_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op252 check with op253 ---
old_fresh = (
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0");\n')
assert old_fresh in s, "fresh op252 block not found"
s = s.replace(old_fresh,
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0");\n', 1)

FIGS = [
    ("op 252 identical from chrome selection (fresh",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 253 identical from chrome selection (fresh figures)");\n'),
    ("op 252 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 253 identical from page selection (selection-independent)");\n'),
    ("op 252 page 1 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 253 page 1 at once (ungated; every record at nonzero natural AND decoded dims), op 213 pinned 1 (pinned overlap), op 211/227 pinned 0/0 (failed separation, inverted), op 252/251 pinned 1/1 (twin overlap)");\n'),
    ("op 252 page 2 (both records stand at natural dims",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 253 page 2 (both records stand at natural AND decoded dims - ungated), op 213 pinned 2 (pinned overlap), op 227 pinned 1 (failed separation), op 252/251 pinned 2/2 (twin overlap)");\n'),
    ("op 252 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at nat 20x10)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 253 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at nat 20x10 dec 5x8), op 213/227 pinned 1/0 (img_id separation), op 252/251 pinned 2/2 (twin overlap)");\n'),
    ("op 252 page 1 (idx 1 drops here by the nat terms themselves - nat_w 0;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 253 page 1 (idx 1 drops here by the nat terms themselves - nat_w 0; adopted idx 0 stands at both dims), op 213 pinned 1 (nat separation), op 251 pinned 2 (twin separation), op 252 pinned 1 (nat separation)");\n'),
    ("op 252 page 1 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 253 page 1 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 213 pinned 1 (nat separation), op 251 pinned 2 (twin separation), op 252 pinned 1 (nat separation)");\n'),
    ("op 252 page 2 in full (idx 1 still counts here - NO dec-nonzero terms;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 253 page 1 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands at both dims), op 213/251 pinned 1/1, op 252 pinned 2 (dec separation - twin separation)");\n'),
    ("op 252 page 2 in full (dec_h 0 likewise - idx 1 still counts here;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 253 page 1 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 213/251 pinned 1/1, op 252 pinned 2 (dec separation - twin separation)");\n'),
    ("op 252 page 2 (failed toggle moves nothing here - NO failed term; both records stand at natural dims:",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,\n'
     '              "page idx 0 restamped failed: op 253 page 1 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 227/232 pinned 1/1 (pinned overlap), op 252/251 pinned 2/1 (twin separation)");\n'),
    ("op 252 chrome 1, page pinned 2 (op 209 pinned 2/1",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 253 chrome 1, page pinned 1 (op 213 pinned 1/1 - pinned overlap; op 227 pinned 1/1 - failed separation pinned; op 252 pinned 2/1 - twin separation)");\n'),
    ("out-of-range stamp (idx 99) moves no total natural count",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "out-of-range stamp (idx 99) moves no total both-dims count");\n'),
    ("nonzero op 252 identical from chrome selection (far args ignored)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,\n'
     '              "nonzero op 253 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 252/counts/bytes/out_buf unmoved (page selection)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n'
     '              "pure reads: op 253/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 252 falls to 0 with cleared records, chrome pinned 1",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "page reset: op 253 falls to 0 with cleared records, chrome pinned 1");\n'),
]

for label, twin in FIGS:
    i = s.find(label)
    assert i >= 0, f"label not found: {label[:60]}"
    j = s.find('");\n', i)
    assert j >= 0, label[:40]
    end = j + len('");\n')
    s = s[:end] + twin + s[end:]

# --- leg-8 twins ---
# snapshot consts after chrome_total_nat_count
old = ('        const uint64_t chrome_total_nat_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0);\n')
assert old in s
s = s.replace(old, old +
'        const uint64_t page_total_both_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_total_both_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0);\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 252 with unknown doc_id answers 0");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 253 with unknown doc_id answers 0");\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_nat_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_nat_count,\n'
'              "arg1/arg2/arg_bytes ignored for op 252: far-out-of-range args still answer standing figures");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_count,\n'
'              "arg1/arg2/arg_bytes ignored for op 253: far-out-of-range args still answer standing figures");\n', 1)

old = ('              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_total_nat_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_nat_count &&\n')
assert old in s
s = s.replace(old, old +
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_total_both_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_both_count &&\n', 1)

p.write_text(s)
print("op253 twins inserted; total_both_count refs:", s.count("DOC_IMAGE_TOTAL_BOTH_COUNT"),
      "checks:", s.count("check("))
