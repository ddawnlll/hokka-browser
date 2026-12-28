#!/usr/bin/env python3
"""Batch142 probe: print neighbour ops for unfailed decoded-gated natural bytes.

Question: for same stamps as batch141, what do ops 247, 251, 235, 259
answer, so predicted op264 = sum nat_w*nat_h*4 over failed==0 &&
dec_w!=0 && dec_h!=0 can be verified? Partition: op264 + op235 == op247
on every stamp (op235 = failed decoded-gated natural bytes;
op247 = ungated img_id+dec natural bytes -- WAIT: op247 has img_id term.
Correct parent with NO img_id term: op264+op235 == total decoded-gated
natural bytes... does that op exist? op251 counts, op250 charges decoded.
The nat-charge ungated dec-gated sum may not exist as a single op.
Partition checked against op247+op235 only when idx0 carries img_id.)
"""
import pathlib
src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch141.c").read_text()
s = src
s = s.replace("probe-batch141.c -- unfailed-both-dims-decoded-bytes discriminator (batch 141)",
              "probe-batch142.c -- unfailed-decoded-gated-natural-bytes discriminator (batch 142)")
s = s.replace("bothdb", "decnatb")
s = s.replace("263.png", "264.png").replace("2-263.png", "2-264.png").replace("chrome263.png", "chrome264.png")
s = s.replace("probe-batch141", "probe-batch142").replace("batch 141", "batch 142")
old_start = s.index("// Predicted op 263")
old_end = s.index("#include <stdint.h>")
new_pred = """// Predicted op 264 = sum nat_w*nat_h*4 over records with failed == 0 &&
// dec_w != 0 && dec_h != 0 (NO img_id term, NO nat-nonzero terms --
// complement twin of failed_decoded_natural_image_bytes op 235;
// decoded-gated-natural-bytes twin of unfailed_decoded_image_count op 259):
// fresh (0,0); idx0 adopted img7 nat20x10 dec5x8 (800, op235 0, op247 800);
// idx1 failed img9 nat5x5 dec3x7 (800 still, op235 100, op247 900);
// img0 failed nat9x1 dec2x3 (800 still, op235 36, op247 800);
// nat0x5 failed (800 still, op235 0, op247 800);
// nat5x0 failed (800 still, op235 0, op247 800);
// dec0x9 failed (800 still, op235 0, op247 800);
// dec3x0 failed (800 still, op235 0, op247 800);
// idx0 restamped failed (0, op235 800, op247 800);
// chrome failed img11 nat4x4 dec2x6 (0, op235 64, op247 64);
// OOR no move; after page reset (0,0); after page reload (0,0).
// Derived from probe-batch141.log op247/op235 structure: op235 printed
// directly here (235 = failed dec-gated nat bytes); op247 printed directly.
// Partition sanity: op264 + op235 equals op247 whenever every dec-gated
// record carries img_id != 0 (all probe stamps except img0 restamp).
"""
s = s[:old_start] + new_pred + s[old_end:]
# Question line
s = s.replace("260 261 262? 263? answer?", "260 263 264? answer?")
# show() format: append 235/247/264? to existing line.
s = s.replace("263?=%llu 255=%llu 234=%llu\\n", "263=%llu 255=%llu 234=%llu 235=%llu 247=%llu 264?=%llu\\n")
for doc in ("DOC_PAGE", "DOC_CHROME"):
    s = s.replace(
        f"(unsigned long long)hokka_doc_state_op(263,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(234,{doc},0,0,0));",
        f"(unsigned long long)hokka_doc_state_op(263,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(234,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(235,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(247,{doc},0,0,0),\n    (unsigned long long)hokka_doc_state_op(264,{doc},0,0,0));")
s = s.replace('printf("capstone op263 page=%llu chrome=%llu op255 page=%llu chrome=%llu op234 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",',
              'printf("capstone op264 page=%llu chrome=%llu op247 page=%llu chrome=%llu op235 page=%llu chrome=%llu op256 page=%llu chrome=%llu\\n",')
i = s.index('printf("capstone op264')
seg = s[i:]
seg = seg.replace("hokka_doc_state_op(263,", "hokka_doc_state_op(264,", 1).replace("hokka_doc_state_op(263,", "hokka_doc_state_op(264,", 1)
seg = seg.replace("hokka_doc_state_op(255,", "hokka_doc_state_op(247,", 1).replace("hokka_doc_state_op(255,", "hokka_doc_state_op(247,", 1)
seg = seg.replace("hokka_doc_state_op(234,", "hokka_doc_state_op(235,", 1).replace("hokka_doc_state_op(234,", "hokka_doc_state_op(235,", 1)
s = s[:i] + seg
s = s.replace('printf("unknown op263=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(263,9u,0,0,0));',
              'printf("unknown op264=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(264,9u,0,0,0));')
assert s.count("264?=") == 2, s.count("264?=")
pathlib.Path("docs/evidence/issue-206/raw/probe-batch142.c").write_text(s)
print("probe written", len(s))
