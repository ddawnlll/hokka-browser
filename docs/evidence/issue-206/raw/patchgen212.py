#!/usr/bin/env python3
p = "docs/evidence/issue-206/raw/gen-batch212-judge.py"
s = open(p).read()
start = s.index("# --- figures: headline pins")
end = s.index('out = ROOT / "judges/multidoc/fownbothidnb_route_doc_test.c"')
new = '''# --- figures: headline pins count->bytes per stamp (probe-verified) ---
def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:80], s.count(old))
    s = s.replace(old, new)

np_ = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
print("page ==1 pins -> 100:", np_)
nc = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&")
print("chrome ==1 pins -> 64:", nc)
assert s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 2 &&") == 1
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 2 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&")
assert s.count("check(page_fown_id_both_nat == 1 && chrome_fown_id_both_nat == 1 &&") == 1
s = s.replace("check(page_fown_id_both_nat == 1 && chrome_fown_id_both_nat == 1 &&",
              "check(page_fown_id_both_nat == 100 && chrome_fown_id_both_nat == 64 &&")
assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1" not in s
assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1" not in s
# op333 count-twin pins at distinctive stamps (sec4, second-failed)
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&", cnt=1)
print("remaining page ==1:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"))
print("remaining chrome ==1:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))

'''
open(p, "w").write(s[:start] + new + s[end:])
print("patched generator ok")
