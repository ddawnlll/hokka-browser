#!/usr/bin/env python3
"""Batch-136 step 2: insert op-258 sibling checks after op-257 checks.
Figures (page, chrome) for op258 = sum over failed==0 records of dec_w*dec_h*4:
fresh (0,0); idx0 adopted (160,0); idx1-failed (160,0); img0 (160,0);
nat0x5 (160,0); nat5x0 (160,0); dec0x9 (160,0); dec3x0 (160,0);
idx0-failed (0,0); chrome (0,0); after reset (0,0); after reload (0,0).
Partition: op258 + op215 == op250 (pins: idx0 160+0==160, idx1f 160+84==244,
img0 160+24==184, nat0/dec0 cases 160+84==244 (dec0: 160+0==160), idx0f 0+160==160, chrome 0+48==48).
"""
import pathlib

p = pathlib.Path("judges/multidoc/unfaileddecb_route_doc_test.c")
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

# --- fresh leg: extend pinned check with op258==0/0 term (in-place) ---
old = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
       '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n')
assert s.count(old) >= 1, "fresh block not found"
# replace only the occurrence inside the big fresh check (the one followed by op 248... text)
idx = s.find('op 257 answers 0/0 (fresh records weigh zero natural bytes')
assert idx >= 0
start = s.rfind(old.strip()[:60], 0, idx)
# safer: replace the first occurrence of old that is within 600 chars before idx
pos = s.rfind(old, 0, idx)
assert pos >= 0 and idx - pos < 800, (pos, idx)
new = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n')
s = s[:pos] + new + s[pos+len(old):]
# extend the fresh string
oldstr = 'op 257 answers 0/0 (fresh records weigh zero natural bytes here too - the charge separation at load)'
assert oldstr in s
s = s.replace(oldstr, oldstr + '; op 258 answers 0/0 (fresh records weigh zero decoded bytes here too - the charge separation at load)', 1)
print("fresh extended")

# --- selection independence siblings ---
after("op 257 identical from chrome selection (fresh",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 258 identical from chrome selection (fresh figures)");
''')
after("op 257 identical from page selection",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 258 identical from page selection (selection-independent)");
''')

# --- stage siblings (probe-batch136 pins) ---
STAGES = [
 ("op 257 page 800 (unfailed record weighs its natural bytes here at once",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 258 page 160 (unfailed record weighs its decoded bytes here at once - NO img_id term needed beyond the failed word), op 5 pinned 2 (pinned overlap), op 209 pinned 1 (adopted separation narrows here), op 211 pinned 0 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (pinned overlap at both dims), op 250 pinned 160 (partition 160+0==160), op 215 pinned 0 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 2 (count twin)");
'''),
 ("op 257 page 800 still (idx 1 drops here by the failed term",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x5 dec3x7 img9: op 258 page 160 still (idx 1 drops here by the failed term; idx 0 stands unfailed weighing 160 decoded), op 5 pinned 2 (complement separation: op 258 + op 215 == 244 == op 250, the partition), op 211 pinned 1 (complement twin count), op 209 pinned 2 (adopted separation), op 253 pinned 2 (dims separation), op 255 pinned 244 (charge overlap), op 215 pinned 84 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 800 still (img_id-0 restamp moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 258 page 160 still (img_id-0 restamp moves nothing here - NO img_id term; adopted idx 0 stands unfailed weighing 160 decoded), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count, partition 160+24==184), op 253 pinned 2 (dims separation), op 255 pinned 184 (charge overlap), op 215 pinned 24 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 800 still (nat_w 0 on the FAILED record moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 258 page 160 still (nat_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed weighing 160 decoded), op 209 pinned 1 (adopted separation through the nat terms), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation), op 250 pinned 244 (partition 160+84==244), op 215 pinned 84 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 800 in full (nat_h 0 likewise",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x0 dec3x7: op 258 page 160 in full (nat_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed weighing 160 decoded), op 209 pinned 1 (adopted separation), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (charge separation), op 250 pinned 244 (partition 160+84==244), op 215 pinned 84 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 800 still (dec_w 0 moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 258 page 160 still (dec_w 0 on the FAILED record moves nothing here - the failed term already dropped it; adopted idx 0 stands unfailed weighing 160 decoded), op 209 pinned 2 (adopted separation through the dec zero charge), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (pinned overlap), op 250 pinned 160 (partition 160+0==160), op 215 pinned 0 (decoded-bytes twin - zero term on the failed record), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 800 in full (dec_h 0 likewise - moves nothing",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 258 page 160 in full (dec_h 0 likewise - moves nothing here; adopted idx 0 stands unfailed weighing 160 decoded), op 209 pinned 2 (adopted separation), op 211 pinned 1 (complement twin count), op 253 pinned 1 (dims separation), op 255 pinned 160 (pinned overlap), op 250 pinned 160 (partition 160+0==160), op 215 pinned 0 (decoded-bytes twin), op 257 pinned 800 (charge separation), op 256 pinned 1 (count twin)");
'''),
 ("op 257 page 0 (every record stands failed now",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 258 page 0 (every record stands failed now - the failed toggle moves this sum to 0 while op 255 stands pinned at 160), op 211 pinned 2 (complement twin count, partition 0+160==160 on op 250), op 5 pinned 2 (complement separation), op 209 pinned 2 (adopted separation), op 253 pinned 1 (dims separation), op 215 pinned 160 (decoded-bytes twin), op 257 pinned 0 (natural twin), op 256 pinned 0 (count twin)");
'''),
 ("op 257 chrome 0, page pinned 0 (op 5 pinned",
  '''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "chrome idx 0 failed nat4x4 dec2x6: op 258 chrome 0, page pinned 0 (op 5 pinned 2/1 - complement separation; op 211 pinned 2/1 - complement twin count, partitions 0+160==160 and 0+48==48 on op 250; op 209 pinned 2/1 - adopted separation; op 255 pinned 160/48 - charge overlap; op 215 pinned 160/48 - decoded-bytes twin; op 257 pinned 0/0 - natural twin; op 256 pinned 0/0 - count twin)");
'''),
]
for label, block in STAGES:
    after(label, block)

# --- leg-8 twins: standing consts after unfailed_nat_bytes consts ---
old_const = ('        const uint64_t page_unfailed_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0);\n'
             '        const uint64_t chrome_unfailed_nat_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0);\n')
assert old_const in s
s = s.replace(old_const, old_const +
'        const uint64_t page_unfailed_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0);\n'
'        const uint64_t chrome_unfailed_dec_bytes = hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0);\n', 1)
print("consts added")

# unknown-doc check sibling
after("op 257 with unknown doc_id answers 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 258 with unknown doc_id answers 0");
''')

# far-arg leg sibling
after("arg1/arg2/arg_bytes ignored for op 257:",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_unfailed_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_unfailed_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 258: far-out-of-range args still answer standing figures");
''')

# final mutate-nothing leg: extend in-place with op258 terms
old_tail = ('              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_unfailed_nat_bytes &&\n'
            '              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_unfailed_nat_bytes &&\n'
            '              slice_len(999, DOC_PAGE, 0) == 0,\n')
assert old_tail in s, "tail block not found"
s = s.replace(old_tail,
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_unfailed_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_unfailed_nat_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_unfailed_dec_bytes &&\n'
'              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_unfailed_dec_bytes &&\n'
'              slice_len(999, DOC_PAGE, 0) == 0,\n', 1)
print("tail extended")

p.write_text(s)
print("step2 done, len", len(s), "op258 checks:", s.count("DOC_IMAGE_UNFAILED_DEC_BYTES"))
