#!/usr/bin/env python3
import pathlib
ROOT = pathlib.Path.cwd()
P = ROOT / "judges/multidoc/fownidcnt_route_doc_test.c"
s = P.read_text()
def rep(a,b):
    global s
    if a not in s: print("MISS", a[:90]); return
    s = s.replace(a,b,1)

# sec9 check1: OWNED_ID_COUNT==1 (bg parent) -> bg parent is 345; restore BG pin + fix partition line
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_scan(DOC_PAGE) ==""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_scan(DOC_PAGE) ==""")
# sec9 check3 (idx0 adopted dec0): second OWNED_ID_COUNT==1 is bg parent (op345 counts bg at 1)
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==""")
# sec9 check5 (nath0): OWNED_ID_COUNT==1 -> BG 1
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# sec9 check7 (bg failed dec0): OWNED_ID_COUNT==1 -> BG 1 (op345 counts bg)
rep("""              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
# reload: chrome target survives page reload -> 1
rep("""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")

# cosmos: remaining stale "op 348" in check strings/comments outside header -> op 351
# (header already correct; do body only)
hdr, body = s.split("#include <stdint.h>", 1)
body = body.replace("op 348", "op 351")
body = body.replace("op351", "op 351")
s = hdr + "#include <stdint.h>" + body
P.write_text(s)
print("fix3 done")
