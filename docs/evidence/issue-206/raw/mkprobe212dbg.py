#!/usr/bin/env python3
"""Debug batch212: print actual op334 vs scan/op331/op228/op316 at failing stamps."""
import pathlib
code = pathlib.Path("judges/multidoc/fownbothidnb_route_doc_test.c").read_text()
probe = code.replace("fownbothidnb_route_doc_test.c - the per-document FAILED",
                     "probe212 - debug")
# instrument: after each failing stamp, also print values. Simpler: insert prints at sec6 bg-failed76 and sec7.
probe = probe.replace(
    'stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100',
    'stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);\n        printf("DBG bgfailed77 op334=%llu scan=%llu op331=%llu op228=%llu op316=%llu op333=%llu\\n", (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)failed_owned_id_both_nat_scan(DOC_PAGE), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0));\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100')
probe = probe.replace(
    'stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);',
    'printf("DBG chrome pre op334page=%llu scanpage=%llu ops316p=%llu op228p=%llu\\n", (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)failed_owned_id_both_nat_scan(DOC_PAGE), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0));\n        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);')
probe = probe.replace(
    'stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);\n        check(',
    'stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);\n        printf("DBG chrome post op334ch=%llu scanch=%llu op331ch=%llu op228ch=%llu op316ch=%llu op334pg=%llu scanpg=%llu\\n", (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0), (unsigned long long)failed_owned_id_both_nat_scan(DOC_CHROME), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0), (unsigned long long)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0), (unsigned long long)failed_owned_id_both_nat_scan(DOC_PAGE));\n        check(')
pathlib.Path("docs/evidence/issue-206/raw/probe-batch212dbg.c").write_text(probe)
print("wrote probe")
