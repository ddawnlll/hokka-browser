#!/usr/bin/env python3
"""Batch-138 step 2: insert op-260 sibling checks after op-259 checks.
Figures (page, chrome) for op260 = count over failed==0 records of nat_w!=0 && nat_h!=0:
fresh (0,0); idx0 adopted (1,0); idx1-failed (1,0); img0 (1,0);
nat0x5 (1,0); nat5x0 (1,0); dec0x9 (1,0); dec3x0 (1,0);
idx0-failed (0,0); chrome (0,0); after reset (0,0); after reload (0,0).
Partition: op260 + op217 == op252 (pins: fresh 0+0==0, idx0 1+0==1, idx1f 1+1==2,
img0 1+1==2, nat0/dec-nonzero 1+0==1, dec0 1+1==2, idx0f 0+2==2, chrome 0+1==1).
Pins from probe-batch138.log.
"""
import pathlib

p = pathlib.Path("judges/multidoc/unfailednatc_route_doc_test.c")
s = p.read_text()

def after(label_substr, block, occ=1):
    global s
    i = s.find(label_substr)
    assert i >= 0, f"not found: {label_substr[:80]}"
    j = s.find('");\n', i)
    assert j >= 0
    j += len('");\n')
    s = s[:j] + block + s[j:]
    print("inserted after:", label_substr[:60])

# --- fresh leg: extend pinned check with op260==0/0 term (in-place) ---
old = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
       '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n')
assert s.count(old) >= 1, "fresh block not found"
idx = s.find('op 259 answers 0/0 (fresh records stand at zero decoded dims')
assert idx >= 0
pos = s.rfind(old, 0, idx)
assert pos >= 0 and idx - pos < 800, (pos, idx)
new = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n')
s = s[:pos] + new + s[pos+len(old):]
oldstr = 'op 259 answers 0/0 (fresh records stand at zero decoded dims here - the dims separation at load)'
assert oldstr in s
s = s.replace(oldstr, oldstr + '; op 260 answers 0/0 (fresh records stand at zero natural dims here - the dims separation at load)', 1)
print("fresh extended")

# --- selection independence siblings ---
after("op 259 identical from chrome selection (fresh",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 260 identical from chrome selection (fresh figures)");
''')
after("op 259 identical from page selection",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 260 identical from page selection (selection-independent)");
''')

# --- stage siblings (probe-batch138 pins) ---
STAGES = [
 ("op 259 page 1 (unfailed record at decoded dims counts here at once",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 260 page 1 (unfailed record at natural dims counts here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation), op 252 pinned 1 (partition 1+0==1), op 217 pinned 0 (natural-count twin), op 213 pinned 1 (pinned overlap), op 256 pinned 2 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 still (idx 1 drops here by the failed term",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x5 dec3x7 img9: op 260 page 1 still (idx 1 drops here by the failed term; idx 0 stands unfailed at natural dims), op 5 pinned 2 (complement separation: op 260 + op 217 == 2 == op 252, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 253 pinned 2 (dims separation), op 255 pinned 244 (charge separation), op 217 pinned 1 (natural-count twin), op 213 pinned 2 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 still (img_id-0 restamp moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 260 page 1 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count, partition 1+1==2 on op 252), op 253 pinned 2 (dims separation), op 255 pinned 184 (charge separation), op 217 pinned 1 (natural-count twin), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 still (nat_w 0 on the FAILED record moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 260 page 1 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation), op 252 pinned 1 (partition 1+0==1), op 217 pinned 0 (natural-count twin - zero term on the failed record), op 213 pinned 1 (adopted separation), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 in full (nat_h 0 likewise",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x0 dec3x7: op 260 page 1 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation), op 252 pinned 1 (partition 1+0==1), op 217 pinned 0 (natural-count twin), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 still (dec_w 0 on the FAILED record moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 260 page 1 still (dec_w 0 on the FAILED record moves nothing here - NO dec term, the failed term already dropped it; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (pinned overlap), op 252 pinned 2 (partition 1+1==2), op 217 pinned 1 (natural-count twin), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 1 in full (dec_h 0 likewise - moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 260 page 1 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed at natural dims), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (pinned overlap), op 252 pinned 2 (partition 1+1==2), op 217 pinned 1 (natural-count twin), op 213 pinned 1 (pinned overlap), op 256 pinned 1 (dims separation), op 259 pinned 1 (nat/dec twin overlap)");
'''),
 ("op 259 page 0 (every record stands failed now",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 260 page 0 (every record stands failed now - both records drop behind the failed term; the failed toggle moves this count to 0 while op 255 stands pinned at 160), op 211 pinned 2 (complement twin count, partition 0+2==2 on op 252), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 253 pinned 1 (dims separation), op 217 pinned 2 (natural-count twin), op 213 pinned 1 (pinned overlap), op 256 pinned 0 (dims separation), op 259 pinned 0 (dec twin)");
'''),
 ("op 259 chrome 0, page pinned 0 (op 5 pinned",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "chrome idx 0 failed nat4x4 dec2x6: op 260 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+2==2 / 0+1==1 on both documents for op 252; op 209 pinned 2/1 - adopted separation; op 255 pinned 160/48 - charge overlap; op 217 pinned 2/1 - natural-count twin; op 213 pinned 1/1 - pinned overlap; op 256 pinned 0/0 - dims separation; op 259 pinned 0/0 - dec twin)");
'''),
]
for label, block in STAGES:
    after(label, block)

# --- leg-8 twins: standing consts after unfailed_dec_count consts ---
old_const = ('        const uint64_t page_unfailed_dec_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0);\n'
             '        const uint64_t chrome_unfailed_dec_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0);\n')
assert old_const in s
s = s.replace(old_const, old_const +
'        const uint64_t page_unfailed_nat_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_unfailed_nat_count = hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0);\n', 1)
print("consts added")

# unknown-doc check sibling
after("op 259 with unknown doc_id answers 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 260 with unknown doc_id answers 0");
''')

# far-arg leg sibling
after("arg1/arg2/arg_bytes ignored for op 259:",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_nat_count,
              "arg1/arg2/arg_bytes ignored for op 260: far-out-of-range args still answer standing figures");
''')

# final mutate-nothing leg: extend in-place with op260 terms
old_tail = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_unfailed_dec_count &&\n'
            '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_unfailed_dec_count &&\n'
            '              slice_len(999, DOC_PAGE, 0) == 0,\n')
assert old_tail in s, "tail block not found"
s = s.replace(old_tail,
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_unfailed_dec_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_unfailed_dec_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_unfailed_nat_count &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_unfailed_nat_count &&\n'
'              slice_len(999, DOC_PAGE, 0) == 0,\n', 1)
print("tail extended")

p.write_text(s)
print("step2 done, len", len(s), "op260 checks:", s.count("DOC_IMAGE_UNFAILED_NAT_COUNT"))
