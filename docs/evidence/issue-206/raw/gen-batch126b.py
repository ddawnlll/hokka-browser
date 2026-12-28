#!/usr/bin/env python3
"""Insert op-248 twin checks after each batch-125 op-247 standing check in iddecdec judge.

Matching: find each `check(...DOC_IMAGE_ID_DEC_NAT_BYTES...` block ending `");`
and append a sibling check for DOC_IMAGE_ID_DEC_DEC_BYTES with probe figures.
Skips: header comments, the #define, const snapshot reads (page_id_dec_nat_bytes),
unknown-doc (DOC_UNKNOWN) and far-arg snapshot comparisons — those get dedicated
248 twins appended separately in leg 8 handling below.
"""
import pathlib, re

p = pathlib.Path("judges/multidoc/iddecdec_route_doc_test.c")
lines = p.read_text().splitlines(keepends=True)

# Figure map keyed by the block's label string (substring -> (page, chrome, label, pins))
# pins clause appended to label.
FIGS = [
    # fresh loads
    ("fresh loads: op 247 answers 0", (0, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,\n'
     '              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims)");\n'),
    ("op 247 identical from chrome selection (fresh", (0, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 248 identical from chrome selection (fresh figures)");\n'),
    ("op 247 identical from page selection", (0, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,\n'
     '              "op 248 identical from page selection (selection-independent)");\n'),
    ("op 247 page 800 at once", (160, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 248 page 160 at once (NO failed term here; img_id+dec gate charging dec bytes), op 231 pinned 160 (pinned overlap), op 211/239 pinned 0/0 (failed separation, inverted), op 247 pinned 800 (charge separation)");\n'),
    ("op 247 page 900 (both records", (244, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,\n'
     '              "page idx 1 failed nat5x5 dec3x7 img9: op 248 page 244 (both records weigh decoded bytes under the img_id+dec gate: 160+84), op 231 pinned 244, op 239 pinned 84 (failed separation), op 247 pinned 900 (charge separation)");\n'),
    ("op 247 page 800 (idx 1 falls at img_id 0", (160, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img0 nat9x1 dec2x3: op 248 page 160 (idx 1 falls at img_id 0, adopted idx 0 weighs its decoded bytes - the img_id term), op 236 pinned 24, op 239 pinned 0, op 231 pinned 160, op 247 pinned 800 (charge separation)");\n'),
    ("op 247 page 800 (idx 1 charges a zero term here - NO nat-nonzero terms), op 230", (244, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat0x5 dec3x7: op 248 page 244 in full (idx 1 weighs its decoded bytes here - NO nat-nonzero terms), op 231 pinned 160, op 239 pinned 84, op 246 pinned 2, op 247 pinned 800 (nat separation + charge separation)");\n'),
    ("op 247 page 800 (nat_h 0 likewise", (244, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,\n'
     '              "page idx 1 failed img4 nat5x0 dec3x7: op 248 page 244 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 231 pinned 160, op 246 pinned 2, op 247 pinned 800 (nat separation + charge separation)");\n'),
    ("op 247 page 800 (idx 1 falls at dec_w 0", (160, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,\n'
     '              "page idx 1 failed img4 nat5x5 dec0x9: op 248 page 160 (idx 1 falls at dec_w 0 - the dec terms here; adopted idx 0 stands), op 245 pinned 160 (zero term there - dec-gate separation), op 247 pinned 800 (charge separation), op 239 pinned 0, op 231 pinned 160");\n'),
    ("op 247 page 800 (dec_h 0 likewise", (160, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 1 failed img4 nat5x5 dec3x0: op 248 page 160 (dec_h 0 likewise - idx 1 falls), op 245 pinned 160 (zero term there - dec-gate separation), op 247 pinned 800 (charge separation), op 213 pinned 1");\n'),
    ("op 247 page 800 (failed toggle moves nothing", (160, 0),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,\n'
     '              "page idx 0 restamped failed: op 248 page 160 (failed toggle moves nothing here - NO failed term; idx 0 weighs at dec 5x8, idx 1 falls at dec_h 0), op 211/222 pinned 2/2, op 239 pinned 160, op 247 pinned 800 (charge separation), op 213 pinned 1");\n'),
    ("op 247 chrome 64, page pinned 800\");", (160, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,\n'
     '              "chrome idx 0 failed nat4x4 dec2x6: op 248 chrome 48, page pinned 160 (op 247 pinned 800/64 - charge separation)");\n'),
    ("out-of-range stamp (idx 99) moves no with-img_id decoded-gated natural bytes", (160, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "out-of-range stamp (idx 99) moves no with-img_id decoded-gated decoded bytes");\n'),
    ("nonzero op 247 identical from chrome selection", (160, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,\n'
     '              "nonzero op 248 identical from chrome selection (far args ignored)");\n'),
    ("pure reads: op 247/counts", (160, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "pure reads: op 248/counts/bytes/out_buf unmoved (page selection)");\n'),
    ("page reset: op 247 falls to 0", (0, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "page reset: op 248 falls to 0 with cleared records, chrome pinned 48");\n'),
    ("246/247 0); chrome pinned 64", (0, 48),
     '        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n'
     '              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,\n'
     '              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248 0); chrome pinned 48");\n'),
]

text = "".join(lines)
# Insert after each matched block: find label, find enclosing check(...) ");" that ends the block.
# Simpler: for each fig, the block text contains the label; the block ends at the first '");\n' after label start.
# We insert twin right after that line.
insertions = []
for key, fig, twin in FIGS:
    idx = text.find(key)
    if idx < 0:
        print(f"MISS key: {key[:60]}")
        continue
    endpos = text.find('");\n', idx)
    if endpos < 0:
        print(f"MISS end for {key[:40]}"); continue
    at = endpos + len('");\n')
    insertions.append((at, twin, key[:50]))
    print(f"OK {key[:60]!r} fig={fig} at={at}")

# apply reverse order
for at, twin, k in sorted(insertions, reverse=True):
    text = text[:at] + twin + text[at:]

p.write_text(text)
print("inserted", len(insertions))
