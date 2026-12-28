import pathlib

src = pathlib.Path('docs/evidence/issue-206/raw/probe-batch115.c').read_text()
s = src


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


rep('failed NATURAL-gated DECODED-bytes discriminator (batch 115)',
    'failed-with-img_id DECODED-gated NATURAL-bytes discriminator (batch 116)')
rep('''// Question: with page+chrome loaded (titles page-fnatdec /
''', '''// Question: with page+chrome loaded (titles page-fiddecnat /
''')
rep('''// chrome-fnatdec) and stamps ONLY via routed hokka_image_op op 4
''', '''// chrome-fiddecnat) and stamps ONLY via routed hokka_image_op op 4
''')
rep("""// (nat != dec on purpose) — what do ops 194,209,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237?
// Predicted op 237 = sum dec_w*dec_h*4 over failed!=0 && nat_w!=0 && nat_h!=0
// (NO img_id term, NO dec-nonzero terms — failed natural-gated family). Decoded-charge twin of op 217;
// separates from op 215 at nat0 (falls there... op215 stands there at 84), from op 236 at nat0 (stands there at 84), from op 224 at img0 (stands here at 24).""",
    """// (nat != dec on purpose) — what do ops 194,209,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238?
// Predicted op 238 = sum nat_w*nat_h*4 over failed!=0 && img_id!=0 && dec_w!=0 && dec_h!=0
// (NO nat-nonzero terms — failed-with-img_id decoded-gated family). Natural-charge twin of op 235 inside the failed-with-img_id family;
// separates from op 235 at img0 (falls there... op235 stands there at 36), from op 225 at dec0 (stands there at 100), from op 228 at nat0 (zero term here, falls there).""")

rep('fnatdec', 'fiddecnat')
rep('chrome102', 'chrome102')

# show() format strings: append op238 right after op237?=%llu
rep('237?=%llu imgs=%llu', '237=%llu 238?=%llu imgs=%llu')

# args: page line — insert op238 pass after the op237 page arg
rep('''    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),''')

# args: chrome line (note: source has DOC_PAGE for 234/236/237 — keep the
# chrome op238 read with DOC_CHROME, fix only our new slot)
rep('''    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),''')

# unknown print
rep('''  printf("unknown op235=%llu op236=%llu op237=%llu\\n",
    (unsigned long long)hokka_doc_state_op(235,9u,0,0,0),(unsigned long long)hokka_doc_state_op(236,9u,0,0,0),(unsigned long long)hokka_doc_state_op(237,9u,0,0,0));''',
    '''  printf("unknown op235=%llu op236=%llu op237=%llu op238=%llu\\n",
    (unsigned long long)hokka_doc_state_op(235,9u,0,0,0),(unsigned long long)hokka_doc_state_op(236,9u,0,0,0),(unsigned long long)hokka_doc_state_op(237,9u,0,0,0),(unsigned long long)hokka_doc_state_op(238,9u,0,0,0));''')

# capstone print
rep('''  printf("capstone237 op237 page=%llu chrome=%llu op236 page=%llu chrome=%llu op235 page=%llu chrome=%llu op234 page=%llu chrome=%llu op233 page=%llu chrome=%llu op217 page=%llu chrome=%llu op215 page=%llu chrome=%llu op214 page=%llu chrome=%llu\\n",''',
    '''  printf("capstone238 op238 page=%llu chrome=%llu op237 page=%llu chrome=%llu op236 page=%llu chrome=%llu op235 page=%llu chrome=%llu op234 page=%llu chrome=%llu op233 page=%llu chrome=%llu op217 page=%llu chrome=%llu op215 page=%llu chrome=%llu op214 page=%llu chrome=%llu\\n",''')
rep('''    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),''')

out = pathlib.Path('docs/evidence/issue-206/raw/probe-batch116.c')
out.write_text(s)
print(f'wrote {out}')
