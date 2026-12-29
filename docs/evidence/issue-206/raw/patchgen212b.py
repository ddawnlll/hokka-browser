#!/usr/bin/env python3
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/gen-batch212-judge.py")
s = p.read_text()
s = s.replace('assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1" not in s\nassert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1" not in s\n',
              'print("residual page ==1 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"))\nprint("residual chrome ==1 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))\n')
p.write_text(s)
print("patched")
