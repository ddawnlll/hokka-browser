import pathlib

src = pathlib.Path('docs/evidence/issue-206/raw/probe-batch116.c').read_text()
s = src


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


rep('failed-with-img_id DECODED-gated NATURAL-bytes discriminator (batch 116)',
    'failed-with-img_id DECODED-gated DECODED-bytes discriminator (batch 117)')
rep('''// Question: with page+chrome loaded (titles page-fiddecnat /
''', '''// Question: with page+chrome loaded (titles page-fiddecdec /
''')
rep('''// chrome-fiddecnat) and stamps ONLY via routed hokka_image_op op 4
''', '''// chrome-fiddecdec) and stamps ONLY via routed hokka_image_op op 4
''')
rep("""// (nat != dec on purpose) — what do ops 194,209,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238?
// Predicted op 238 = sum nat_w*nat_h*4 over failed!=0 && img_id!=0 && dec_w!=0 && dec_h!=0
// (NO nat-nonzero terms — failed-with-img_id decoded-gated family). Natural-charge twin of op 235 inside the failed-with-img_id family;
// separates from op 235 at img0 (falls there... op235 stands there at 36), from op 225 at dec0 (stands there at 100), from op 228 at nat0 (zero term here, falls there).""",
    """// (nat != dec on purpose) — what do ops 194,209,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239?
// Predicted op 239 = sum dec_w*dec_h*4 over failed!=0 && img_id!=0 && dec_w!=0 && dec_h!=0
// (NO nat-nonzero terms — failed-with-img_id decoded-gated decoded family). Decoded-charge twin of op 236 inside the failed-with-img_id family;
// separates from op 236 at img0 (falls here... op236 stands there at 24), from op 238 at nat0 (stands here at 84 in full), from op 229 at nat0 (stands here at 84, falls there), from op 224 at dec0 (zero term there, falls here).""")

rep('fiddecnat', 'fiddecdec')
rep('chrome102', 'chrome102')

# show() format strings: append op239 right after op238
rep('238?=%llu imgs=%llu', '238=%llu 239?=%llu imgs=%llu')

rep('''    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),''')

rep('''    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),''')

# unknown print
rep('''  printf("unknown op235=%llu op236=%llu op237=%llu op238=%llu\\n",
    (unsigned long long)hokka_doc_state_op(235,9u,0,0,0),(unsigned long long)hokka_doc_state_op(236,9u,0,0,0),(unsigned long long)hokka_doc_state_op(237,9u,0,0,0),(unsigned long long)hokka_doc_state_op(238,9u,0,0,0));''',
    '''  printf("unknown op235=%llu op236=%llu op237=%llu op238=%llu op239=%llu\\n",
    (unsigned long long)hokka_doc_state_op(235,9u,0,0,0),(unsigned long long)hokka_doc_state_op(236,9u,0,0,0),(unsigned long long)hokka_doc_state_op(237,9u,0,0,0),(unsigned long long)hokka_doc_state_op(238,9u,0,0,0),(unsigned long long)hokka_doc_state_op(239,9u,0,0,0));''')

# capstone print
rep('''  printf("capstone238 op238 page=%llu chrome=%llu op237 page=%llu chrome=%llu op236 page=%llu chrome=%llu op235 page=%llu chrome=%llu op234 page=%llu chrome=%llu op233 page=%llu chrome=%llu op217 page=%llu chrome=%llu op215 page=%llu chrome=%llu op214 page=%llu chrome=%llu\\n",''',
    '''  printf("capstone239 op239 page=%llu chrome=%llu op238 page=%llu chrome=%llu op237 page=%llu chrome=%llu op236 page=%llu chrome=%llu op235 page=%llu chrome=%llu op234 page=%llu chrome=%llu op233 page=%llu chrome=%llu op217 page=%llu chrome=%llu op215 page=%llu chrome=%llu op214 page=%llu chrome=%llu\\n",''')
rep('''    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),''',
    '''    (unsigned long long)hokka_doc_state_op(239,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),''')

out = pathlib.Path('docs/evidence/issue-206/raw/probe-batch117.c')
out.write_text(s)
print(f'wrote {out}')
