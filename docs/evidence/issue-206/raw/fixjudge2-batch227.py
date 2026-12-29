#!/usr/bin/env python3
"""Fix judge227 <= legs: bytes parents, not count parents. Transposed fbgidcnt
carried `op349 <= op288(count)` legs (72<=1 false) and one `op349 <= op345 ->
op346` already remapped? Check each: replace DOC_IMAGE_BG_COUNT (288) with
DOC_IMAGE_BG_NAT_BYTES (289) on the line following a FAILED_BG_ID_NAT_BYTES
<= leg, and any DOC_IMAGE_BG_ID_COUNT parent with DOC_IMAGE_BG_ID_NAT_BYTES."""
import pathlib, re
p = pathlib.Path("judges/multidoc/fbgidnatb_route_doc_test.c")
lines = p.read_text().splitlines(keepends=True)
out = []
fixed = 0
for i, ln in enumerate(lines):
    out.append(ln)
    if "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES" in ln and "<=" in ln:
        # next non-empty line holds the parent op read
        pass
s = "".join(out)
# Direct text fixes on the <= parent lines (each unique by surrounding context)
fixes = [
 ("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) &&""",
  """              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&"""),
 ("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&""",
  """              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&"""),
]
for a, b in fixes:
    n = s.count(a)
    s = s.replace(a, b)
    print("fix", n, a.splitlines()[1].strip()[:60])
    fixed += n
# sec9 leg already uses BG_ID_NAT_BYTES parent (346) - correct. Also the
# sec9 dec0 leg <= DOC_IMAGE_BG_NAT_BYTES - correct (289).
p.write_text(s)
print("total <= parent fixes:", fixed)
print("remaining FAILED_BG_ID_NAT <= BG_COUNT:", s.count("DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_UNFAILED"))
