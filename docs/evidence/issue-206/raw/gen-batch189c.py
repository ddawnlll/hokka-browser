#!/usr/bin/env python3
"""Batch189 phase3: leg 1-2/3-4 label transposition for ownbothdb judge
(partition parent 254->255 in leg 1; op labels 310->311). Run after
gen-batch189b.py. Run once; kept as generation record."""
import pathlib

p = pathlib.Path("judges/multidoc/ownbothdb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    n = s.count(old)
    assert n == cnt, f"COUNT {n} != {cnt} for: " + old[:160]
    s = s.replace(old, new, cnt)

# Leg 1: partition parent is op 255 (dec), not op 254; pin op 310 beside it.
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_PAGE),
              "fresh loads: op 310 page 0 / chrome 0 (no both dims yet), op 254 pinned 0/0, partition 0+0==0");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 311 page 0 / chrome 0 (no both dims yet), op 255 pinned 0/0, partition 0+0==0");""")

# Leg 2 labels.
rep('''              "op 310 identical from chrome selection (fresh figures)");''',
'''              "op 311 identical from chrome selection (fresh figures)");''')
rep('''              "op 310 identical from page selection (selection-independent)");''',
'''              "op 311 identical from page selection (selection-independent)");''')

# Leg 3/4 comments.
rep("""    // 3. Owned adopted stamp: op 310 climbs to 800, op 254 climbs to 800.""",
"""    // 3. Owned adopted stamp: op 311 climbs to 160, op 255 climbs to 160.""")
rep("""    // 4. Owned failed stamp: op 310 climbs to 900, op 254 climbs to 900 (NO failed term on parent).""",
"""    // 4. Owned failed stamp: op 311 climbs to 244, op 255 climbs to 244 (NO failed term on parent).""")

# Leg 1 comment: op 310 twin mention -> op 311 figure (line already says 311).
rep("""    //    op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.""",
"""    //    op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.""")

p.write_text(s)
print("gen-batch189 phase3 written")
