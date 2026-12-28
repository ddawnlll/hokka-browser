import pathlib
import re

p = pathlib.Path('judges/multidoc/iddecb_route_doc_test.c')
s = p.read_text()


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# ---------- leg 8 variables (final standing figures: page 0, chrome 48) ----------
rep(
    '''        const uint64_t page_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);''',
    '''        const uint64_t page_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);''')

# ---------- final pin: insert op-245 lines before slice_len(999...) ----------
rep(
    '''              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''',
    '''              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''')

# ---------- the 19 op-244 check blocks, in file order ----------
BLOCKS = [
    # 1 fresh loads
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 245 answers 0 in both documents (no record carries an img_id)");''',
    # 2 selection from chrome
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 245 identical from chrome selection (fresh figures)");''',
    # 3 selection from page
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 245 identical from page selection (selection-independent)");''',
    # 4 idx0 adopted not-failed (identity overlap with op 212)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 245 page 160 at once (NO failed term here; dec_w*dec_h*4 over img_id records), op 212 pinned 160 (pinned overlap), op 211/224 pinned 0/0 (failed separation, inverted)");''',
    # 5 idx1 failed img9 (overlap)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x5 dec3x7 img9: op 245 page 244 (both records carry img_ids: 160+84), op 212 pinned 244, op 222 pinned 1 (failed separation)");''',
    # 6 img_id separation (img 0 falls)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 1 failed img0 nat9x1 dec2x3: op 245 page 160 (idx 1 falls at img_id 0, adopted idx 0 stands at 160 - the img_id term), op 211 pinned 1, op 215 pinned 24, op 212 pinned 160");''',
    # 7 nat separation (nat_w 0 weighs in full)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 245 page 244 in full (NO nat-nonzero terms here), op 212 pinned 160, op 221 pinned 0, op 222 pinned 1 (nat separation)");''',
    # 8 nat separation (nat_h 0)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 1 failed nat5x0: op 245 page 244 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 224 pinned 84, op 212 pinned 160");''',
    # 9 dec separation (dec_w 0, zero term)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 245 page 160 in full (idx 1 charges a zero term - NO dec-nonzero terms here), op 229 pinned 0, op 224 pinned 0 (dec separation)");''',
    # 10 dec separation (dec_h 0)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed img4 nat5x5 dec3x0: op 245 page 160 in full (dec_h 0 likewise, idx 1 charges a zero term - NO dec-nonzero terms here), op 244 pinned 900");''',
    # 11 restamp-failed mirror (failed toggle moves nothing)
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 245 page 160 (failed toggle moves nothing here - NO failed term), op 211/222 pinned 2/2");''',
    # 12 chrome mirror
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 245 chrome 48, page pinned 160");''',
    # 13 out-of-range refusal
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no with-img_id decoded bytes");''',
    # 14 nonzero cross-selection
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 245 identical from chrome selection (far args ignored)");''',
    # 15 pure reads
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 245/counts/bytes/out_buf unmoved (page selection)");''',
    # 16 reset pin
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 245 falls to 0 with cleared records, chrome pinned 48");''',
    # 17 reload pin
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245 0); chrome pinned 48");''',
    # 18 unknown doc
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 245 with unknown doc_id answers 0");''',
    # 19 far-arg ignored
    '''check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 245: far-out-of-range args still answer standing figures");''',
]

it = iter(BLOCKS)
pat = re.compile(r'check\(hokka_doc_state_op\(DOC_IMAGE_ID_NAT_BYTES.*?\"\);', re.S)
s, n = pat.subn(lambda m: next(it), s)
print(f'blocks replaced: {n} (expected {len(BLOCKS)})')
if n != len(BLOCKS):
    raise SystemExit('block count mismatch')

p.write_text(s)
print(f'assertions added; file {len(s.splitlines())} lines')
