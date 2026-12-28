import pathlib
src=pathlib.Path("docs/evidence/issue-206/raw/probe-batch139.c").read_text()
s=src
s=s.replace("probe-batch139.c -- unfailed-both-dims-count discriminator (batch 139)","probe-batch140.c -- unfailed-both-dims-natural-bytes discriminator (batch 140)")
s=s.replace("bothc2","bothnb")
s=s.replace("261.png","262.png").replace("2-261.png","2-262.png").replace("chrome261.png","chrome262.png")
s=s.replace("probe-batch139","probe-batch140").replace("batch 139","batch 140")
old_start=s.index("// Predicted op 261"); old_end=s.index("#include <stdint.h>")
new_pred="""// Predicted op 262 = sum nat_w*nat_h*4 over records with failed == 0 && nat_w != 0 && nat_h != 0
// && dec_w != 0 && dec_h != 0 (NO img_id term -- complement twin of
// failed both-dims natural bytes op 233; both-dims-natural-bytes twin of
// unfailed_natural_image_bytes op 257; partition op262 + op233 == op254,
// ungated both-dims natural bytes, on every stamp):
// fresh (0,0); idx0 adopted (800,0); idx1-failed (800,100); img0 (800,36);
// nat0x5-failedrec (800,0); nat5x0-failedrec (800,0); dec0x9 (800,0); dec3x0 (800,0);
// idx0 restamped failed (0,800); chrome failed (0,64); OOR (0,800)/(0,64);
// after page reset (0,0); after page reload (0,0).
// Derived by constraining against ops 254/233 predicted from probe-batch139.log pins.
"""
s=s[:old_start]+new_pred+s[old_end:]
# Question line ops list: append 254 233 262?
s=s.replace("260? answer?","260 261? 262? answer?")
# show lines: add 254= 233= already 232 present; append 262? and 254=
s=s.replace("260=%llu 261?=%llu 232=%llu\\n","260=%llu 261=%llu 262?=%llu 254=%llu 233=%llu\\n")
s=s.replace("    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0));",
"    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(262,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(254,DOC_PAGE,0,0,0),\n    (unsigned long long)hokka_doc_state_op(233,DOC_PAGE,0,0,0));")
s=s.replace("    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0));",
"    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(262,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(254,DOC_CHROME,0,0,0),\n    (unsigned long long)hokka_doc_state_op(233,DOC_CHROME,0,0,0));")
# capstone: replace op261->262, op253->254, op232->233
s=s.replace('printf("capstone op261 page=%llu chrome=%llu op253 page=%llu chrome=%llu op232 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",',
            'printf("capstone op262 page=%llu chrome=%llu op254 page=%llu chrome=%llu op233 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",')
# capstone args currently 261P,261C,253P,253C,232P,232C,256P,256C -> retarget 261->262,253->254,232->233 in capstone block only (simple global in that segment)
i=s.index('printf("capstone op262')
seg=s[i:]
seg=seg.replace("hokka_doc_state_op(261,","hokka_doc_state_op(262,",1).replace("hokka_doc_state_op(261,","hokka_doc_state_op(262,",1)
seg=seg.replace("hokka_doc_state_op(253,","hokka_doc_state_op(254,",1).replace("hokka_doc_state_op(253,","hokka_doc_state_op(254,",1)
seg=seg.replace("hokka_doc_state_op(232,","hokka_doc_state_op(233,",1).replace("hokka_doc_state_op(232,","hokka_doc_state_op(233,",1)
s=s[:i]+seg
s=s.replace('printf("unknown op261=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(261,9u,0,0,0));',
            'printf("unknown op262=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(262,9u,0,0,0));')
assert s.count("262?=")==2, s.count("262?=")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch140.c").write_text(s)
print("probe written", len(s))
