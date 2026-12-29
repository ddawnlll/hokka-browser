#!/usr/bin/env python3
"""Surgical fixes to generated fbgbothidnb judge (batch209 transpose).
Figures from probe-batch209.log (0 MISMATCH): op331 page pred =
0 fresh, 0 at owned adopted/failed stamps, 0 at bg failed img0,
0 at bg adopted img77/img0/again, 36 at bg failed img77, 0 at
bg failed img0 again, 0 at bg zero-dim stamps, 0 at bg restored-failed
(img0), 0 at owned zero/restore stamps; chrome 0 at bg adopted img5,
72 at bg failed img5 (after chrome stamp block adds bg failed).
Partition: op331 + fown_nat_scan == op228. Inside: op331 <= op313."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/fbgbothidnb_route_doc_test.c"
s = p.read_text()
orig = s
HEAD = "DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES"
CNT = "DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT"

def rep(old, new):
    global s
    assert s.count(old) == 1, (old[:80], s.count(old))
    s = s.replace(old, new)

# add op330 count twin pin where the bg-failed-img77 stamp is checked:
# after HEAD==1 check, companion op330==1 is already implied? Insert via
# the existing FAILED_ID_BOTH_COUNT==2 pin line (unique in sec6 bgf77).
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")

# --- figures: headline values 0 (most stamps) stay; the two nonzero
# stamps (bg failed img77 page, chrome bg failed img5) need 36/72 and
# chrome-stamp restructuring. Chrome block currently stamps bg adopted
# (failed=0) — probe stamps bg failed first (72), then adopted (0).
# We insert a first chrome check after the two stamps by flipping the
# first chrome stamp to failed and adding a second check. Simpler:
# change first chrome stamp calls to failed, set first chrome check
# figures to the bg-failed pin, then append adopted restamp + check.

# chrome stamps: make bg failed first
rep("stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);",
    "stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);")
# chrome check figures (first chrome check only — its leading lines):
rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&")
# chrome companion pins that assumed bg adopted: FAILED_N 1->2,
# FAILED_BOTH_COUNT 1->2, FAILED_BG_BOTH_* 0->(count1 nat72 dec8),
# UNFAILED_BG_BOTH_COUNT 1->0, UNFAILED_ID_BOTH_* 72/8->0... careful:
# these companion lines also appear in page stamps with different DOC.
# Restrict by chrome tokens.
pairs = [
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&",
  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&",
  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&",
  "hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 2 &&"),
]
for a,b in pairs:
    # some chrome tokens repeat inside the same check (UNFAILED_ID_BOTH_NAT
    # appears twice: once before BG_BOTH_COUNT, once after DEC). Handle:
    if a == "hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&":
        assert s.count(a) == 2, s.count(a)
        s = s.replace(a, b)
    elif a == "hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&":
        assert s.count(a) >= 1, s.count(a)
        s = s.replace(a, b)
    else:
        rep(a, b)
# FAILED_BOTH_* == 1 could also be in... chrome check has FAILED_BOTH_COUNT 1
# (now 2) once. OK.
# chrome UNFAILED_BG_ID_BOTH_NAT ==72 and UNFAILED_BG_BOTH_DEC ==8 pins stay
# WRONG for bg-failed stamp (both 0). Fix:
for a,b in [
 ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&",
  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&"),
 ("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&",
  "hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&"),
]:
    rep(a,b)

# page bg-failed-img77 stamp: HEAD 1 -> 36
rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&")
# inside-parent line in sec6 (tautology now): HEAD <= FAILED_BG_BOTH_COUNT
# -> HEAD <= FAILED_BG_BOTH_NAT_BYTES (313)
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&")

p.write_text(s)
print("fixed part 1; changed bytes:", len(s)-len(orig))
