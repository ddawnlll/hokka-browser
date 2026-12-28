#!/usr/bin/env python3
"""Leg-8 op248 twins for iddecdec judge: snapshot consts, unknown-doc, far-arg, mutate-no-figures."""
import pathlib
p = pathlib.Path("judges/multidoc/iddecdec_route_doc_test.c")
s = p.read_text()

def rep(old, new, n=1):
    global s
    assert old in s, old[:80]
    s = s.replace(old, new, n)

# snapshot consts after chrome_id_dec_nat_bytes
rep("""        const uint64_t chrome_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
""",
"""        const uint64_t chrome_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
""")

# unknown doc after op247 unknown
rep("""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 247 with unknown doc_id answers 0");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 247 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 248 with unknown doc_id answers 0");
""")

# far-arg after op247 far-arg block
rep("""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 247: far-out-of-range args still answer standing figures");
""",
"""        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 247: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 248: far-out-of-range args still answer standing figures");
""")

# mutate-nothing mega-check: add 248 lines before slice_len(999...)
rep("""              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
""",
"""              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
""")

p.write_text(s)
print("leg8 done")
