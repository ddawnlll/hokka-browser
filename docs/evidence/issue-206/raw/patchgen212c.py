#!/usr/bin/env python3
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/gen-batch212-judge2.py")
s = p.read_text()
old = '''rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&", cnt=1)'''
new = '''rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=")'''
assert old in s
s = s.replace(old, new)
p.write_text(s)
print("patched stage2")
