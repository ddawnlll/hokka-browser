#!/usr/bin/env python3
"""Insert op-251 twin checks after each batch-128 op-250 standing check.

Matching: find each label substring, then the first '");\n' after it ends the
block; append a sibling check for DOC_IMAGE_TOTAL_DEC_COUNT with probe figures.
Also extends the fresh-leg op250 check with an op251==0 term (in-place), and
appends leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figures (page, chrome) for op251 = count of records with dec_w!=0 && dec_h!=0
over ALL records:
fresh (0,0); idx0 adopted 1; idx1 failed 2; img0 2; nat0x5 2;
nat5x0 2; dec0x9 1; dec3x0 1; idx0-failed 1; chrome (1,1);
after reset (0,1); after reload (0,1).
"""
import pathlib

p = pathlib.Path("judges/multidoc/totaldecc_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op250 check with op251 ---
old_fresh = (
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0");\n')
assert old_fresh in s, "fresh op250 block not found"
s = s.replace(old_fresh,
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0");\n', 1)

FIGS = [
    ("op 250 identical from chrome selection (fresh",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 251 identical from chrome selection (fresh figures)");\n'),
    ("op 250 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 251 identical from page selection (selection-independent)");\n'),
    ("op 250 page 160 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 251 page 1 at once (ungated; every record at nonzero decoded dims), op 213/246 pinned 1/1 (pinned overlap), op 211/216 pinned 0/0 (failed separation, inverted), op 250 pinned 160 (count/charge separation), op 249 pinned 800 (charge separation)");\n'),
    ("op 250 page 244 (both records weighed at decoded dims",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 251 page 2 (both records stand at decoded dims: 160+84 bytes under op 250 - ungated), op 213/246 pinned 2/2, op 250 pinned 244 (count/charge separation), op 249 pinned 900 (charge separation)");\n'),
    ("op 250 page 184 in full",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 251 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at dec 5x8), op 213/246 pinned 1/1 (img_id separation), op 216 pinned 1, op 250 pinned 184 (count/charge separation), op 249 pinned 836 (charge separation)");\n'),
    ("op 250 page 244 in full (idx 1 weighs its decoded bytes here - NO nat-nonzero terms), op 248 pinned 244, op 231 pinned 160 (nat separation), op 249 pinned 800 (charge separation)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 251 page 2 in full (idx 1 counts here - NO nat-nonzero terms), op 213 pinned 1 (nat separation), op 246 pinned 2, op 250 pinned 244 (count/charge separation), op 249 pinned 800 (charge separation)");\n'),
    ("op 250 page 244 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 251 page 2 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 213 pinned 1 (nat separation), op 246 pinned 2, op 250 pinned 244 (count/charge separation), op 249 pinned 800 (charge separation)");\n'),
    ("op 250 page 160 (idx 1 charges a zero decoded term here",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 251 page 1 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands), op 213/246 pinned 1/1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");\n'),
    ("op 250 page 160 in full (dec_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 251 page 1 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands), op 213/246 pinned 1/1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");\n'),
    ("op 250 page 160 (failed toggle moves nothing here",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 0 restamped failed: op 251 page 1 (failed toggle moves nothing here - NO failed term; idx 0 counts at dec 5x8, idx 1 drops here behind dec_h 0), op 211 pinned 2, op 246 pinned 1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation)");\n'),
    ("op 250 chrome 48, page pinned 160",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 251 chrome 1, page pinned 1 (op 213 pinned 1/1 - pinned overlap; op 250 pinned 160/48 - count/charge separation; op 249 pinned 900/64 - charge separation)");\n'),
    ("out-of-range stamp (idx 99) moves no total decoded bytes",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "out-of-range stamp (idx 99) moves no total decoded count");\n'),
    ("nonzero op 250 identical from chrome selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,\n'
     '              "nonzero op 251 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 250/counts",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "pure reads: op 251/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 250 falls to 0",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "page reset: op 251 falls to 0 with cleared records, chrome pinned 1");\n'),
    ("ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250 0); chrome pinned 48",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,\n'
     '              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251 0); chrome pinned 1");\n'),
]

text = s
insertions = []
for key, twin in FIGS:
    idx = text.find(key)
    if idx < 0:
        print(f"MISS key: {key[:70]!r}")
        continue
    endpos = text.find('");\n', idx)
    if endpos < 0:
        print(f"MISS end for {key[:40]!r}"); continue
    at = endpos + len('");\n')
    insertions.append((at, twin, key[:50]))
    print(f"OK {key[:70]!r} at={at}")

for at, twin, k in sorted(insertions, reverse=True):
    text = text[:at] + twin + text[at:]

# --- leg-8 twins ---
def rep(old, new, n=1):
    global text
    assert old in text, f"leg8 anchor missing: {old[:80]!r}"
    text = text.replace(old, new, n)

rep("""        const uint64_t chrome_total_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0);
""",
"""        const uint64_t chrome_total_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_dec_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_dec_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0);
""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 250 with unknown doc_id answers 0");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 250 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 251 with unknown doc_id answers 0");
""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 250: far-out-of-range args still answer standing figures");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 250: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_dec_count,
              "arg1/arg2/arg_bytes ignored for op 251: far-out-of-range args still answer standing figures");
""")

rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_total_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_dec_count &&
              slice_len(999, DOC_PAGE, 0) == 0,
""")

p.write_text(text)
print("inserted", len(insertions), "leg8 done; lines=", text.count(chr(10))+1)
