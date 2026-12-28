import pathlib

p = pathlib.Path('judges/multidoc/imgidcnt_route_doc_test.c')
s = p.read_text()


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# ---------- leg 1: fresh loads ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 242 answers 0 in both documents (no failed-with-img_id record stands natural)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 242 answers 0 in both documents (no failed-with-img_id record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 243 answers 0 in both documents (no record carries an img_id)");''')

# ---------- leg 2: selection independence (two sites) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from chrome selection (fresh figures)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 243 identical from chrome selection (fresh figures)");''')

rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from page selection (selection-independent)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 243 identical from page selection (selection-independent)");''')

# ---------- leg 3: identity overlap (adopted not-failed counts at once) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 242 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 242 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 243 page 1 at once (NO failed term here), op 209 pinned 1, op 211/222 pinned 0/0 (failed separation, inverted)");''')

# ---------- leg 4a: overlap ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 242 page 100 (failed-with-img_id natural-gated natural bytes), op 225 pinned 100, op 240 pinned 84 (natural charge separates the twins)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 242 page 100 (failed-with-img_id natural-gated natural bytes), op 225 pinned 100, op 240 pinned 84 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x5 dec3x7 img9: op 243 page 2 (both records carry img_ids), op 209 pinned 2, op 222 pinned 1 (failed separation)");''')

# ---------- leg 4b: img_id separation ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 242 page 0 - the img_id term drops it while op 241 charges 36 in full (img_id separation), op 225 at 0");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 242 page 0 - the img_id term drops it while op 241 charges 36 in full (img_id separation), op 225 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 243 page 1 (idx 1 falls at img_id 0, adopted idx 0 stands - the img_id term), op 211 pinned 1, op 209 pinned 1");''')

# ---------- leg 4c: nat separation (nat_w 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 242 page 0 - the nat terms drop it while op 225 charges a zero term and op 239 charges 84 (nat separation)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 242 page 0 - the nat terms drop it while op 225 charges a zero term and op 239 charges 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 243 page 2 in full (NO nat-nonzero terms here), op 218 pinned 0, op 222 pinned 1 (nat separation)");''')

# ---------- leg 4c2: nat separation (nat_h 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 242 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 242 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 243 page 2 in full (nat_h 0 likewise, NO nat-nonzero terms here), op 239 pinned 84");''')

# ---------- leg 4d: dec separation (dec_w 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 242 page 100 in full (NO dec-nonzero terms here), op 228 falls to 0 (dec separation), op 225 pinned 100");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 242 page 100 in full (NO dec-nonzero terms here), op 228 falls to 0 (dec separation), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 243 page 2 in full (NO dec-nonzero terms here), op 213 pinned 1 (dec separation)");''')

# ---------- leg 4d2: dec separation (dec_h 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 242 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 242 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 243 page 2 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");''')

# ---------- leg 5: restamp-failed mirror ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 242 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 228 pinned 800, op 242 charges the dec_h-0 record's 100 that op 228 drops), op 225 pinned 900");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 242 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 228 pinned 800, op 242 charges the dec_h-0 record's 100 that op 228 drops), op 225 pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 243 page 2 (failed toggle moves nothing here - NO failed term), op 211/222 pinned 2/2");''')

# ---------- leg 6: chrome mirror ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 242 chrome 64, page pinned 900");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 242 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 243 chrome 1, page pinned 2");''')

# ---------- leg 6b: out-of-range refusal ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed-with-img_id natural-gated natural bytes");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed-with-img_id natural-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no with-img_id count");''')

# ---------- leg 6c: nonzero cross-selection ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 242 identical from chrome selection (far args ignored)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 242 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2,
              "nonzero op 243 identical from chrome selection (far args ignored)");''')

# ---------- leg 6d: pure reads ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 242/counts/bytes/out_buf unmoved (page selection)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 242/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 243/counts/bytes/out_buf unmoved (page selection)");''')

# ---------- leg 7a: reset pin ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 242 falls to 0 with cleared records, chrome pinned 64");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 242 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 243 falls to 0 with cleared records, chrome pinned 1");''')

# ---------- leg 7b: reload pin ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242 0); chrome pinned 64");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243 0); chrome pinned 1");''')

# ---------- leg 8: variables + unknown-doc + far-arg + final pin ----------
rep(
    '''        const uint64_t page_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);''',
    '''        const uint64_t page_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_count = hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_count = hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0);''')

rep(
    '''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 242 with unknown doc_id answers 0");''',
    '''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 242 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 243 with unknown doc_id answers 0");''')

rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 242: far-out-of-range args still answer standing figures");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 242: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_count,
              "arg1/arg2/arg_bytes ignored for op 243: far-out-of-range args still answer standing figures");''')

rep(
    '''              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''',
    '''              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == page_id_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == chrome_id_count &&
              slice_len(999, DOC_PAGE, 0) == 0,''')

p.write_text(s)
print(f'assertions added; file {len(s.splitlines())} lines')
