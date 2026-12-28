#!/usr/bin/env python3
"""Batch-139 probe: op261 = count of failed==0 && nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0.
Derives from probe-batch138.c: rename 260 -> 261 plus add op 232 (its complement twin);
predictions computed by hand from probe-batch138.log pins:
fresh (0,0); idx0-adopted (1,0); idx1-failed (1,0); img0 idx1 (1,0);
nat0x5 (1,0); nat5x0 (1,0); dec0x9 (1,0); dec3x0 (1,0);
idx0 restamp-failed (0,0); chrome failed (0,0); OOR (0,0);
after reset (0,0); after reload (0,0).
Partition: op261 + op232 == op253 on every stamp (fresh 0+0==0, idx0 1+0==1,
idx1f 1+1==2, img0 1+1==2, nat0/dec-nonzero 1+0==1, dec0 1+0==1, idx0f 0+1==1, chrome 0+1==1).
NOTE: on this stamp sequence op261 == op260 == op259 numerically -- the
separations are structural (both-dims terms here vs single-dims terms there);
the chromed/idx0-failed legs + op232/op253 pins carry the partition identity.
Proved by constraining against ops 253/232 logged figures.
"""
import pathlib
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch138.c").read_text()
s = src
s = s.replace("probe-batch138.c -- unfailed-natural-count discriminator (batch 138)",
              "probe-batch139.c -- unfailed-both-dims-count discriminator (batch 139)")
s = s.replace("natc", "bothc2")
s = s.replace("260.png", "261.png").replace("2-260.png", "2-261.png").replace("chrome260.png", "chrome261.png")
s = s.replace("probe-batch138", "probe-batch139")
s = s.replace("batch 138", "batch 139")
# header prediction block: replace the whole predicted op260 paragraph
old_pred_start = s.index("// Predicted op 260")
old_pred_end = s.index("#include <stdint.h>")
new_pred = """// Predicted op 261 = count over records with failed == 0 && nat_w != 0 && nat_h != 0
// && dec_w != 0 && dec_h != 0 (NO img_id term -- complement twin of
// failed both-dims count op 232; both-dims-count twin of unfailed_image_count op 256;
// partition op261 + op232 == op253, ungated both-dims total, on every stamp):
// fresh (0,0); idx0 adopted (1,0); idx1-failed (1,0); img0 (1,0);
// nat0x5-failedrec (1,0); nat5x0-failedrec (1,0); dec0x9 (1,0); dec3x0 (1,0);
// idx0 restamped failed (0,0); chrome failed (0,0); OOR (0,0);
// after page reset (0,0); after page reload (0,0).
// Separates from op 232 (the failed complement) once any unfailed record stands
// at both dims, from op 253 (ungated total) once any record stands failed at
// both dims, from op 213 (adopted gate), and from op 256 at fresh load (2/1 vs 0/0).
"""
s = s[:old_pred_start] + new_pred + s[old_pred_end:]
# op wiring: append op261 and add op232 to the show lines.
s = s.replace("260?=%llu\\n\",", "260=%llu 261?=%llu 232=%llu\\n\",")
s = s.replace("    (unsigned long long)hokka_doc_state_op(260,DOC_PAGE,0,0,0));",
              "    (unsigned long long)hokka_doc_state_op(260,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(261,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0));")
s = s.replace("    (unsigned long long)hokka_doc_state_op(260,DOC_CHROME,0,0,0));",
              "    (unsigned long long)hokka_doc_state_op(260,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(261,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0));")
s = s.replace('printf("  page 19=', 'printf("  page 19=')
# capstone
s = s.replace('printf("capstone op260 page=%llu chrome=%llu op252 page=%llu chrome=%llu op217 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",',
              'printf("capstone op261 page=%llu chrome=%llu op253 page=%llu chrome=%llu op232 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",')
s = s.replace('(unsigned long long)hokka_doc_state_op(260,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(260,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(252,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(252,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),',
              '(unsigned long long)hokka_doc_state_op(261,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(261,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(253,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(253,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0),')
s = s.replace('printf("unknown op260=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(260,9u,0,0,0));',
              'printf("unknown op261=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(261,9u,0,0,0));')
assert "261?" in s and s.count("261?=") == 2, s.count("261?=")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch139.c").write_text(s)
print("probe-batch139.c written", len(s))
