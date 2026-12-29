#!/usr/bin/env python3
"""Stage 2b of gen-batch215: finish the transpose in
judges/multidoc/bgidbothnb_route_doc_test.c (stage1+stage2a already ran:
header, scans, target value pins, inside-parent, scan renames,
partition parents).
Remaining: (a) all non-pin TARGET uses (far-args locals, pure-read,
reset/reload pins) -> op337 with values 0/36/72, (b) comments/messages
op336->op337 with stamp truths. Companion op336 pins/mentions stay
where they describe op336 itself."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothnb_route_doc_test.c")
s = P.read_text()

TARGET = "DOC_IMAGE_BG_ID_BOTH_COUNT"
NEW = "DOC_IMAGE_BG_ID_BOTH_NAT_BYTES"

# (a) far-args block.
old_far = """        const uint64_t page_bg_id_both_count = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_id_both_count = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_bg_id_both_count == 0 && chrome_bg_id_both_count == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&"""
new_far = """        const uint64_t page_bg_id_both_nat = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_id_both_nat = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_id_both_nat == 0 && chrome_bg_id_both_nat == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_id_both_nat &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_id_both_nat &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&"""
assert s.count(old_far) == 1
s = s.replace(old_far, new_far)

# pure-read block.
old_pure = """        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_now &&"""
new_pure = """        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&"""
assert s.count(old_pure) == 1
s = s.replace(old_pure, new_pure)

# scan cross-checks: TARGET == bg_id_both_nat_scan -> NEW == ...
s = s.replace(f"hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) ==\n                  bg_id_both_nat_scan(DOC_PAGE)",
              f"hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) ==\n                  bg_id_both_nat_scan(DOC_PAGE)")
s = s.replace(f"hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) ==\n                  bg_id_both_nat_scan(DOC_CHROME)",
              f"hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) ==\n                  bg_id_both_nat_scan(DOC_CHROME)")

# sec9 reset/reload target-role pins: reset check TARGET_PAGE==0 &&
# TARGET_CHROME==1 -> NEW 0/72; reload check same.
s = s.replace(
  f"check(hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
  f"check(hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) == 72 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&")
s = s.replace(
  f"check(hokka_doc_state_op({TARGET}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({TARGET}, DOC_CHROME, 0, 0, 0) == 1 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
  f"check(hokka_doc_state_op({NEW}, DOC_PAGE, 0, 0, 0) == 0 &&\n"
  f"              hokka_doc_state_op({NEW}, DOC_CHROME, 0, 0, 0) == 72 &&\n"
  f"              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")

P.write_text(s)
print("remaining TARGET refs:", s.count(TARGET), "(define + companion pins expected)")
print("NEW refs:", s.count(NEW))
