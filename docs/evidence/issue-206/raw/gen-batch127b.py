#!/usr/bin/env python3
"""Insert op-249 twin checks after each batch-126 op-248 standing check.

Matching: find each label substring, then the first '\");\n' after it ends the
block; append a sibling check for DOC_IMAGE_TOTAL_NAT_BYTES with probe figures.
Also extends the fresh-leg op248 check with an op249==0 term (in-place), and
appends leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
"""
import pathlib

p = pathlib.Path("judges/multidoc/totalnatb_route_doc_test.c")
s = p.read_text()

# --- in-place: extend fresh op248 check with op249 ---
old_fresh = (
'        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims)");\n')
assert old_fresh in s, "fresh op248 block not found"
s = s.replace(old_fresh,
'        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
'              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
'              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped)");\n', 1)

FIGS = [
    ("op 248 identical from chrome selection (fresh", 
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 249 identical from chrome selection (fresh figures)");\n'),
    ("op 248 identical from page selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 249 identical from page selection (selection-independent)");\n'),
    ("op 248 page 160 at once",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 249 page 800 at once (ungated; every record weighed at natural dims), op 194/244 pinned 800/800 (pinned overlap), op 211/214 pinned 0/0 (failed separation, inverted), op 247 pinned 800");\n'),
    ("op 248 page 244 (both records weigh decoded bytes",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 249 page 900 (both records weighed at natural dims: 800+100 - ungated), op 194/244 pinned 900/900, op 247 pinned 900");\n'),
    ("op 248 page 160 (idx 1 falls at img_id 0",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 249 page 836 in full (idx 1 still weighs its 36 natural bytes here - NO img_id term; adopted idx 0 at nat 20x10), op 194/244 pinned 800/800 (img_id separation), op 241 pinned 36, op 247 pinned 800");\n'),
    ("op 248 page 244 in full (idx 1 weighs its decoded bytes here - NO nat-nonzero terms), op 231 pinned 160, op 239 pinned 84, op 246 pinned 2, op 247 pinned 800 (nat separation + charge separation)",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 249 page 800 (idx 1 charges a zero term here - NO nat-nonzero term drops it), op 194/244 pinned 800/800, op 247 pinned 800 (nat separation, product-zero)");\n'),
    ("op 248 page 244 in full (nat_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 249 page 800 (nat_h 0 likewise - zero term here, NO nat-nonzero term), op 194/244 pinned 800/800");\n'),
    ("op 248 page 160 (idx 1 falls at dec_w 0",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 249 page 900 in full (idx 1 weighs its natural bytes here - NO dec terms), op 194/244 pinned 900/900, op 247 pinned 800 (dec separation)");\n'),
    ("op 248 page 160 (dec_h 0 likewise",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 249 page 900 in full (dec_h 0 likewise - NO dec terms here), op 194 pinned 900, op 247 pinned 800 (dec separation), op 213 pinned 1");\n'),
    ("op 248 page 160 (failed toggle moves nothing here - NO failed",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 restamped failed: op 249 page 900 (failed toggle moves nothing here - NO failed term; both records weigh natural bytes 800+100), op 211 pinned 2, op 214 pinned 900, op 247 pinned 800 (dec separation)");\n'),
    ("op 248 chrome 48, page pinned 160",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 249 chrome 64, page pinned 900 (op 247 pinned 800/64 - dec separation)");\n'),
    ("out-of-range stamp (idx 99) moves no with-img_id decoded-gated decoded bytes",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "out-of-range stamp (idx 99) moves no total natural bytes");\n'),
    ("nonzero op 248 identical from chrome selection",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,\n'
     '              "nonzero op 249 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 248/counts",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "pure reads: op 249/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 248 falls to 0",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "page reset: op 249 falls to 0 with cleared records, chrome pinned 64");\n'),
    ("ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248 0); chrome pinned 48",
     '        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249 0); chrome pinned 64");\n'),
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

rep("""        const uint64_t chrome_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
""",
"""        const uint64_t chrome_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0);
""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 248 with unknown doc_id answers 0");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 248 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 249 with unknown doc_id answers 0");
""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 248: far-out-of-range args still answer standing figures");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 248: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 249: far-out-of-range args still answer standing figures");
""")

rep("""              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
""",
"""              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_total_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
""")

# fix the one MARRED comment line in header (stray space before //)
text = text.replace("\n //     dec 3x0 likewise;", "\n//     dec 3x0 likewise;")

p.write_text(text)
print("inserted", len(insertions), "leg8 done; lines=", text.count(chr(10))+1)
