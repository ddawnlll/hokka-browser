import pathlib

p = pathlib.Path('judges/multidoc/fidnatnatb_route_doc_test.c')
s = p.read_text()
orig = s


def rep(old, new, must=True):
    global s
    c = s.count(old)
    if c == 0 and must:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# ---------- leg 1: fresh loads ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 241 answers 0 in both documents (no failed record stands natural)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 241 answers 0 in both documents (no failed record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 242 answers 0 in both documents (no failed-with-img_id record stands natural)");''')

# ---------- leg 2: selection independence (two sites) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from chrome selection (fresh figures)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from chrome selection (fresh figures)");''')

rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from page selection (selection-independent)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from page selection (selection-independent)");''')

# ---------- leg 3: adopted control ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 241 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 241 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 242 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");''')

# ---------- leg 4a: overlap ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 241 page 100 (failed natural-gated natural bytes), op 214 pinned 100, op 237 pinned 84 (natural charge separates the twins)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 241 page 100 (failed natural-gated natural bytes), op 214 pinned 100, op 237 pinned 84 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 242 page 100 (failed-with-img_id natural-gated natural bytes), op 225 pinned 100, op 240 pinned 84 (natural charge separates the twins)");''')

# ---------- leg 4b: img_id separation (op 242 falls, op 241 stands) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx 1 failed img0 nat9x1 dec2x3: op 241 page 36 in full - NO img_id term here while op 225 falls to 0 (img_id separation, inverted), op 214 pinned 36");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx 1 failed img0 nat9x1 dec2x3: op 241 page 36 in full - NO img_id term here while op 225 falls to 0 (img_id separation, inverted), op 214 pinned 36");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 242 page 0 - the img_id term drops it while op 241 charges 36 in full (img_id separation), op 225 at 0");''')

# ---------- leg 4c: nat separation (nat_w 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 241 page 0 - the nat terms drop it while op 214 charges a zero term and op 239 charges 84 (nat separation)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 241 page 0 - the nat terms drop it while op 214 charges a zero term and op 239 charges 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 242 page 0 - the nat terms drop it while op 225 charges a zero term and op 239 charges 84 (nat separation)");''')

# ---------- leg 4c2: nat separation (nat_h 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 241 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 241 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 242 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");''')

# ---------- leg 4d1: dec separation (dec_w 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 241 page 100 in full (NO dec-nonzero terms here), op 233 falls to 0 (dec separation, inverted), op 225 pinned 100");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 241 page 100 in full (NO dec-nonzero terms here), op 233 falls to 0 (dec separation, inverted), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 242 page 100 in full (NO dec-nonzero terms here), op 228 falls to 0 (dec separation), op 225 pinned 100");''')

# ---------- leg 4d2: dec separation (dec_h 0) ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 241 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 241 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 242 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");''')

# ---------- leg 5: restamp-failed mirror ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 241 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 233 pinned 800, op 241 charges the dec_h-0 record's 100 that op 233 drops), op 214 pinned 900");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 241 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 233 pinned 800, op 241 charges the dec_h-0 record's 100 that op 233 drops), op 214 pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 242 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 228 pinned 800, op 242 charges the dec_h-0 record's 100 that op 228 drops), op 225 pinned 900");''')

# ---------- leg 6: chrome mirror ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 241 chrome 64, page pinned 900");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 241 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 242 chrome 64, page pinned 900");''')

# ---------- leg 6: OOR ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed natural-gated natural bytes");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed natural-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed-with-img_id natural-gated natural bytes");''')

# ---------- leg 6: cross-selection nonzero ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 241 identical from chrome selection (far args ignored)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 241 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 242 identical from chrome selection (far args ignored)");''')

# ---------- leg 6: pure reads ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 241/counts/bytes/out_buf unmoved (page selection)");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 241/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 242/counts/bytes/out_buf unmoved (page selection)");''')

# ---------- leg 7: reset ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 241 falls to 0 with cleared records, chrome pinned 64");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 241 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 242 falls to 0 with cleared records, chrome pinned 64");''')

# ---------- leg 7: reload ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241 0); chrome pinned 64");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242 0); chrome pinned 64");''')

# ---------- leg 8: unknown doc ----------
rep(
    '''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 241 with unknown doc_id answers 0");''',
    '''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 241 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 242 with unknown doc_id answers 0");''')

# ---------- leg 8: ignored args ----------
rep(
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 241: far-out-of-range args still answer standing figures");''',
    '''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 241: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 242: far-out-of-range args still answer standing figures");''')

# ---------- leg 8: snapshot locals ----------
rep(
    '''        const uint64_t page_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);''',
    '''        const uint64_t page_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);''')

# ---------- leg 8: final unmutated conjunction ----------
rep(
    '''              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''',
    '''              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''')

p.write_text(s)
print(f'wrote {p} ({len(s.splitlines())} lines, +{len(s.splitlines()) - len(orig.splitlines())} lines)')
