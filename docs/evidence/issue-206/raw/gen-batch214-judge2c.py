#!/usr/bin/env python3
"""Stage 2c of gen-batch214: fix remaining inside-parent comparisons
(op336 <= op306, not op335<=op317) and rewrite comments/messages
op335->op336 with correct stamp truths. Companion op335 pins in
sec4/sec7 messages stay (they describe op335 as companion)."""
import pathlib

P = pathlib.Path("judges/multidoc/bgidbothc_route_doc_test.c")
s = P.read_text()

# Inside-parent: 6 remaining "<= FAILED_OWNED_BOTH_DEC (317)" with LHS now
# the NEW target pin (stage2a replaced LHS macro; RHS still op317).
# The LHS line now reads BG_ID_BOTH_COUNT == v && FAILED_OWNED...DEC_BYTES <=
# FAILED_OWNED_BOTH_DEC_BYTES -- wait: stage2a replaced the <= LHS pins too
# (they matched the == pin pattern? No: <= pins did NOT match == pattern).
# Check actual current text and fix by targeted replaces.
n1 = s.count("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=")
n2 = s.count("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=")
print("inside LHS op335 PAGE/CHROME:", n1, n2)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=")
# RHS parent op317 -> op306 (BG_BOTH_COUNT), only for these <= lines:
s = s.replace("hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0)")
print("remaining op335 refs:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"))
P.write_text(s)
