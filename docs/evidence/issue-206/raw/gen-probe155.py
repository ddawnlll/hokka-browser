#!/usr/bin/env python3
"""Batch155 probe generation (derived from gen-probe154.py, run directly).

Probe switches protagonist 276 -> 277 and twin/parent columns
229/231 -> 227/253; keeps 275/276 (batch153/154 twins) pinned.
Titles unfailedidbothdecb -> unfailedidbothcntb (same length 17).
Srcs 276 -> 277 (same length). Fresh cores measured by running this
probe (expected unchanged 1382/1284 fused 2666, same-length titles).
Predicted op277 = count-or-0 of records with failed == 0 && img_id != 0
&& nat_w != 0 && nat_h != 0 && dec_w != 0 && dec_h != 0 (complement
twin of failed_id_nat_dec_image_count op 227; count twin of batch153
op 275 / batch154 op 276 on the same gate; partition
op277+op227==op253 on EVERY stamp; pre-fix fallthrough answers 0).
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch154.c").read_text()
s = src
s = s.replace("unfailedidbothdecb", "unfailedidbothcntb")
s = s.replace("page276.png", "page277.png").replace("page2-276.png", "page2-277.png").replace("chrome276.png", "chrome277.png")
s = s.replace("probe-batch154.c -- unfailed-img_id+both-dims-gated-decoded-bytes discriminator (batch 154)",
              "probe-batch155.c -- unfailed-img_id+both-dims-gated-count discriminator (batch 155)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 227/253/261/275/276/277 answer?
// Predicted op277 = count of records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && dec_w != 0 && dec_h != 0 (complement twin of
// failed_id_nat_dec_image_count op 227; count twin of batch153 op 275 /
// batch154 op 276 on the same gate; partition op277+op227==op253 on EVERY stamp):
// fresh (277 0, 227 0, 253 0); idx0 adopted img7 nat20x10 dec5x8 (277 1, 227 0, 253 1);
// idx1 failed img9 nat5x5 dec3x7 (277 1, 227 1, 253 2);
// img0 failed nat9x1 dec2x3 (277 1, 227 0, 253 2 -- partition op277+op227==1 != op253 2: the img_id-0 failed record counts under op253 but under NEITHER twin -- DENIAL pinned here, unlike batch154 op276 where the img_id-0 record weighed 0 decoded bytes under op231 too);
// nat0x5 failed img4 (277 1, 227 0, 253 1 -- nat-zero falls all three alike, partition 1+0==1 HOLDS);
// nat5x0 failed img4 (277 1, 227 0, 253 1);
// dec0x9 failed img4 (277 1, 227 0, 253 1 -- dec-zero falls all three alike, partition holds);
// dec3x0 failed img4 (277 1, 227 0, 253 1);
// idx0 restamped failed (277 0, 227 1, 253 1 -- idx0 counts under op227/op253, idx1 behind dec_h 0 falls all three);
// chrome failed img11 nat4x4 dec2x6 (277 0, 227 1, 253 1 -- chrome partition 0+1==1);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.
"""
s = s[:start] + block + s[end:]
# the "Same stamps" line: renumber to this batch and name the new columns
s = s.replace("// Same stamps as probe-batch153 (titles/srcs renumbered 154/276); op229/231 columns added.",
              "// Same stamps as probe-batch154 (titles/srcs renumbered 155/277); op227/253 columns added.")
s = s.replace("277?=%llu", "277?=%llu")  # no-op guard (276? stays until below)
s = s.replace("276?=%llu", "277?=%llu")
s = s.replace("hokka_doc_state_op(276,DOC_PAGE,0,0,0)", "hokka_doc_state_op(277,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(276,DOC_CHROME,0,0,0)", "hokka_doc_state_op(277,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(276,9u,0,0,0)", "hokka_doc_state_op(277,9u,0,0,0)")
s = s.replace('printf("unknown op276=%llu\\n",', 'printf("unknown op277=%llu\\n",')
idx = s.index('printf("capstone op276')
tail = s[idx:]
tail = tail.replace('printf("capstone op276 page=%llu chrome=%llu op229 page=%llu chrome=%llu op231 page=%llu chrome=%llu',
                    'printf("capstone op277 page=%llu chrome=%llu op227 page=%llu chrome=%llu op253 page=%llu chrome=%llu', 1)
tail = tail.replace("hokka_doc_state_op(229,DOC_PAGE,0,0,0)", "hokka_doc_state_op(227,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(229,DOC_CHROME,0,0,0)", "hokka_doc_state_op(227,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(231,DOC_PAGE,0,0,0)", "hokka_doc_state_op(253,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(231,DOC_CHROME,0,0,0)", "hokka_doc_state_op(253,DOC_CHROME,0,0,0)", 1)
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch155.c").write_text(s)
print("probe len", len(s), "277?=", s.count("277?="), "(277,", s.count("(277,"), "stale titles", s.count("unfailedidbothdecb"), "276?=", s.count("276?="))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe154.py").read_text()
r = r.replace("probe-batch154.c", "probe-batch155.c").replace("probe154_bin", "probe155_bin")
r = r.replace("probe-batch154.log", "probe-batch155.log")
r = r.replace("op276 is expected to answer 0 pre-fix (fallthrough);\nop229/op231 pins carry the predicted op276 figures",
              "op277 is expected to answer 0 pre-fix (fallthrough);\nop227/op253 pins carry the predicted op277 figures")
pathlib.Path("docs/evidence/issue-206/raw/run-probe155.py").write_text(r)
print("run-probe155 ok, 277 refs:", r.count("277"), "stale154:", r.count("probe-batch154"), "log155:", r.count("probe-batch155.log"))
