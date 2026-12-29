#!/usr/bin/env python3
"""Fix batch229 judge sections: parent op342 (not op345), partition=owned scans,
target literals from derive-batch229 (page doc0 values per stamp)."""
import pathlib, re
ROOT = pathlib.Path.cwd()
P = ROOT / "judges/multidoc/fownidcnt_route_doc_test.c"
s = P.read_text()
def rep(a,b,cnt=1):
    global s
    if a not in s: print("MISSING:", a[:100]); return
    s = s.replace(a,b,cnt)

# 1. Parent in partition checks: op345 -> op342 wherever paired with owned scans.
# All DOC_IMAGE_BG_ID_COUNT uses in checks are the plain parent; swap to OWNED_ID_COUNT
# EXCEPT sec9 where bg parent pins stay (handled separately below by context).
# Strategy: replace all, then restore sec9 bg pins.
s = s.replace("DOC_IMAGE_BG_ID_COUNT", "DOC_IMAGE_OWNED_ID_COUNT")
# In sec9 (after "// 9. Dims/owner separations") background parent checks reference
# bg record counts; those specific lines: op345 counts bg record at 1 etc.
# Restore lines containing "bg" in the check string within sec9 is complex;
# instead: sec9 bg pins use BG_ID_COUNT define (345) -- re-swap only lines in sec9
# that mention bg record / op 345. Simpler: in sec9, the first three checks'
# OWNED_ID_COUNT-as-parent lines and "== 1" literals refer to bg parent.
# We fix sec9 wholesale below.

# 2. Partition companions: bg_id_nogate_scan checks paired with target scan become own scan.
# Pattern: OWNED_ID_COUNT(parent now) == bg_id_nogate_scan  -> own_id_nogate_scan
s = s.replace("==\n                  bg_id_nogate_scan(", "==\n                  own_id_nogate_scan(")

# 3. Inside pins: <= DOC_IMAGE_BG_COUNT -> <= DOC_IMAGE_OWNED_COUNT (op291) for target.
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0)",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0)")

P.write_text(s)
print("phase1 done")
