#!/usr/bin/env python3
"""Insert op-254 twin checks after each batch-131 op-253 standing check.

Matching: find each label substring, then the first '");\n' after it ends the
block; append a sibling check for DOC_IMAGE_TOTAL_BOTH_NAT_BYTES with probe
figures. Also extends the fresh-leg op253 check with an op254==0 term
(in-place), and appends leg-8 twins (snapshot consts, unknown-doc, far-arg,
mutate-nothing).
Figures (page, chrome) for op254 = sum over records with nat_w!=0 &&
nat_h!=0 && dec_w!=0 && dec_h!=0 (nat_w*nat_h*4) over ALL records:
fresh (0,0); idx0 adopted 800; idx1 failed 900; img0 836; nat0x5 800;
nat5x0 800; dec0x9 800; dec3x0 800; idx0-failed 800; chrome (800,64);
after reset (0,64); after reload (0,64).
Pins chosen per stage (probe-batch132):
 idx0: 230=800, 233=0, 249=800, 253=1
 idx1f: 230=900, 233=100, 249=900, 253=2
 img0: 230=800, 233=36, 247=800, 249=836, 253=2
 nat0x5/nat5x0: 230=800, 249=800, 253=1
 dec0x9/dec3x0: 230=800, 249=900, 253=1
 idx0f: 230=800, 233=800, 249=900, 253=1
 chrome: page 230=800,233=800,253=1 / chrome 230=64,233=64,253=1; page 800, chrome 64
"""
import pathlib

p = pathlib.Path("judges/multidoc/totalbothb_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op253 check with op254 ---
old_fresh = (
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0");\n')
assert old_fresh in s, "fresh op253 block not found"
s = s.replace(old_fresh,
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0");\n', 1)

FIGS = [
    ("op 253 identical from chrome selection (fresh",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 254 identical from chrome selection (fresh figures)");\n'),
    ("op 253 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 254 identical from page selection (selection-independent)");\n'),
    ("op 253 page 1 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 254 page 800 at once (ungated; every both-dims record weighed at natural dims), op 230 pinned 800 (pinned overlap), op 211/233 pinned 0/0 (failed separation, inverted), op 253 pinned 1 (count/charge separation), op 249 pinned 800 (charge overlap)");\n'),
    ("op 253 page 2 (both records stand at natural AND decoded dims",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 254 page 900 (both records stand at natural AND decoded dims, weighed 800+100 - ungated), op 230 pinned 900 (pinned overlap), op 233 pinned 100 (failed separation), op 253 pinned 2 (count/charge separation), op 249 pinned 900 (charge overlap)");\n'),
    ("op 253 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at nat 20x10 dec 5x8)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 254 page 836 in full (idx 1 still weighs 36 here - NO img_id term; adopted idx 0 stands at both dims), op 230/247 pinned 800/800 (img_id separation), op 233 pinned 36, op 253 pinned 2 (count/charge separation), op 249 pinned 836 (charge overlap)");\n'),
    ("op 253 page 1 (idx 1 drops here by the nat terms themselves - nat_w 0;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 254 page 800 (idx 1 drops here by the nat terms themselves - nat_w 0 charges nothing either way; adopted idx 0 stands at both dims), op 230 pinned 800 (pinned overlap), op 253 pinned 1 (count/charge separation), op 249 pinned 800 (charge overlap)");\n'),
    ("op 253 page 1 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 254 page 800 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 230 pinned 800, op 253 pinned 1, op 249 pinned 800");\n'),
    ("op 253 page 1 (idx 1 drops here by the dec terms themselves - dec_w 0;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 254 page 800 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands at both dims), op 230 pinned 800 (pinned overlap), op 253 pinned 1 (count/charge separation), op 249 pinned 900 (dec separation - charge separation)");\n'),
    ("op 253 page 1 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves;",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 254 page 800 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 230 pinned 800, op 253 pinned 1, op 249 pinned 900 (dec separation - charge separation)");\n'),
    ("op 253 page 1 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 0 restamped failed: op 254 page 800 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 230 pinned 800 (pinned overlap), op 233 pinned 800 (pinned overlap, failed-gated twin), op 253 pinned 1 (count/charge separation), op 249 pinned 900 (charge separation)");\n'),
    ("op 253 chrome 1, page pinned 1 (op 213 pinned 1/1",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 254 chrome 64, page pinned 800 (op 230 pinned 800/64 - pinned overlap; op 233 pinned 800/64 - failed-gated twin; op 253 pinned 1/1 - count/charge separation)");\n'),
    ("out-of-range stamp (idx 99) moves no total both-dims count",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "out-of-range stamp (idx 99) moves no total both-dims natural bytes");\n'),
    ("nonzero op 253 identical from chrome selection (far args ignored)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,\n'
     '              "nonzero op 254 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 253/counts/bytes/out_buf unmoved (page selection)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,\n'
     '              "pure reads: op 254/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 253 falls to 0 with cleared records, chrome pinned 1",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "page reset: op 254 falls to 0 with cleared records, chrome pinned 64");\n'),
]

for label, twin in FIGS:
    i = s.find(label)
    assert i >= 0, f"label not found: {label[:60]}"
    j = s.find('");\n', i)
    assert j >= 0, label[:40]
    end = j + len('");\n')
    s = s[:end] + twin + s[end:]

# --- leg-8 twins ---
# snapshot consts after chrome_total_both_count
old = ('        const uint64_t chrome_total_both_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0);\n')
assert old in s
s = s.replace(old, old +
'        const uint64_t page_total_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_total_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 253 with unknown doc_id answers 0");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n'
'              "op 254 with unknown doc_id answers 0");\n', 1)

old = ('        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_count,\n'
'              "arg1/arg2/arg_bytes ignored for op 253: far-out-of-range args still answer standing figures");\n')
assert old in s
s = s.replace(old, old +
'        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_nat_bytes,\n'
'              "arg1/arg2/arg_bytes ignored for op 254: far-out-of-range args still answer standing figures");\n', 1)

old = ('              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_total_both_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_both_count &&\n')
assert old in s
s = s.replace(old, old +
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_nat_bytes &&\n', 1)

p.write_text(s)
print("op254 twins inserted; total_both_nat_bytes refs:", s.count("DOC_IMAGE_TOTAL_BOTH_NAT_BYTES"),
      "checks:", s.count("check("))
