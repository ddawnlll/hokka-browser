#!/usr/bin/env python3
"""Batch157 probe generation (derived from probe-batch156.c).

Probe switches protagonist 278 -> 279 (count) and columns 240/245 ->
226/243 (parent counts); keeps 274/278 pinned as charge twins.
Titles/srcs same length (279): unfailedidnatdecb -> unfailedidnatcnt
plus one char; earlier unfailedidcnt is 14 chars, this is 18.
Fresh cores measured by running this probe.
Predicted op279 = count of records with failed == 0 && img_id != 0
&& nat_w != 0 && nat_h != 0 && (NO dec term) (complement twin of
failed_id_natural_image_count op 226; count twin of op274/op278;
partition op279+op226==op243 on EVERY stamp EXCEPT img_id-0 and
nat-zero stamps... see header block; pre-fix fallthrough 0).
Also prints op279 csv per stage (279-page/279-chrome) for judge gen.
"""
import pathlib

src = pathlib.Path("docs/evidence/issue-206/raw/probe-batch156.c").read_text()
s = src
s = s.replace("unfailedidnatdecb", "unfailedidnatcnt")
s = s.replace("page278.png", "page279.png").replace("page2-278.png", "page2-279.png").replace("chrome278.png", "chrome279.png")
s = s.replace("probe-batch156.c -- unfailed-img_id+natural-gated-decoded-bytes discriminator (batch 156)",
              "probe-batch157.c -- unfailed-img_id+natural-gated-count discriminator (batch 157)")
start = s.index("// Question:")
end = s.index("// Same stamps")
block = """// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 226/243/260/270/274/275/276/277/278/279 answer?
// Predicted op279 = count of records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && (NO dec term) (complement twin of
// failed_id_natural_image_count op 226; count twin of
// unfailed_id_natural_natural_image_bytes op 274 and
// unfailed_id_natural_decoded_image_bytes op 278 on the same gate;
// partition op279+op226==op243 on EVERY stamp EXCEPT img_id-0 and
// nat-zero stamps, where the parent counts records the twins both
// drop -- DENIED pinned there):
// fresh (279 0, 226 0, 243 0); idx0 adopted img7 nat20x10 dec5x8 (279 1, 226 0, 243 1);
// idx1 failed img9 nat5x5 dec3x7 (279 1, 226 1, 243 2);
// img0 failed nat9x1 dec2x3 (279 1, 226 0, 243 1 -- partition HOLDS 1+0==1: the img_id-0 parent counts NOTHING there, both records zero terms);
// nat0x5 failed img4 (279 1, 226 0, 243 2 -- partition DENIED 1+0 != 2);
// nat5x0 failed img4 (279 1, 226 0, 243 2 -- DENIED);
// dec0x9 failed img4 (279 1, 226 1, 243 2 -- NO dec term, partition holds);
// dec3x0 failed img4 (279 1, 226 1, 243 2);
// idx0 restamped failed (279 0, 226 1, 243 2 -- idx1 behind dec_h 0 still counts, NO dec term);
// chrome failed img11 nat4x4 dec2x6 (279 0, 226 1, 243 1);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.
"""
s = s[:start] + block + s[end:]
s = s.replace("// Same stamps as probe-batch155 (titles/srcs renumbered 156/278); op240/245/266/269/273 columns added.",
              "// Same stamps as probe-batch156 (titles/srcs renumbered 157/279); op226/243 columns added.")
# protagonist column: rename 278? -> 279? and repoint to op279
s = s.replace("278?=%llu", "279?=%llu")
s = s.replace("hokka_doc_state_op(278,DOC_PAGE,0,0,0)", "hokka_doc_state_op(279,DOC_PAGE,0,0,0)")
s = s.replace("hokka_doc_state_op(278,DOC_CHROME,0,0,0)", "hokka_doc_state_op(279,DOC_CHROME,0,0,0)")
s = s.replace("hokka_doc_state_op(278,9u,0,0,0)", "hokka_doc_state_op(279,9u,0,0,0)")
s = s.replace('printf("unknown op278=%llu\\n",', 'printf("unknown op279=%llu\\n",')
# add op226 + op243 columns after 240 in show() format (page and chrome share format string)
assert s.count("240=%llu 245=%llu 269=%llu 247=%llu") == 2
s = s.replace("240=%llu 245=%llu 269=%llu 247=%llu", "240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu")
# wire args: insert after each "(240,COMMON)" arg; page and chrome lines
for doc in ("DOC_PAGE", "DOC_CHROME"):
    old = ("hokka_doc_state_op(240,%s,0,0,0),\n    (unsigned long long)hokka_doc_state_op(245,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(269,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(247,%s,0,0,0),") % (doc, doc, doc, doc)
    new = ("hokka_doc_state_op(240,%s,0,0,0),\n    (unsigned long long)hokka_doc_state_op(245,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(269,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(226,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(243,%s,0,0,0),\n"
           "    (unsigned long long)hokka_doc_state_op(247,%s,0,0,0),") % (doc, doc, doc, doc, doc, doc)
    assert s.count(old) == 1, doc
    s = s.replace(old, new)
# capstone: repoint to 279 with 226/243 pins
idx = s.index('printf("capstone op278')
tail = s[idx:]
tail = tail.replace('printf("capstone op278 page=%llu chrome=%llu op240 page=%llu chrome=%llu op245 page=%llu chrome=%llu',
                    'printf("capstone op279 page=%llu chrome=%llu op226 page=%llu chrome=%llu op243 page=%llu chrome=%llu', 1)
tail = tail.replace("hokka_doc_state_op(279,DOC_PAGE,0,0,0)", "hokka_doc_state_op(279,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(279,DOC_CHROME,0,0,0)", "hokka_doc_state_op(279,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(240,DOC_PAGE,0,0,0)", "hokka_doc_state_op(226,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(240,DOC_CHROME,0,0,0)", "hokka_doc_state_op(226,DOC_CHROME,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(245,DOC_PAGE,0,0,0)", "hokka_doc_state_op(243,DOC_PAGE,0,0,0)", 1)
tail = tail.replace("hokka_doc_state_op(245,DOC_CHROME,0,0,0)", "hokka_doc_state_op(243,DOC_CHROME,0,0,0)", 1)
s = s[:idx] + tail
pathlib.Path("docs/evidence/issue-206/raw/probe-batch157.c").write_text(s)
print("probe len", len(s), "279?=", s.count("279?="), "(279,", s.count("(279,"), "stale titles", s.count("unfailedidnatdecb"), "278?=", s.count("278?="))

r = pathlib.Path("docs/evidence/issue-206/raw/run-probe156.py").read_text()
r = r.replace("probe-batch156.c", "probe-batch157.c").replace("probe156_bin", "probe157_bin")
r = r.replace("probe-batch156.log", "probe-batch157.log")
r = r.replace("op278 is expected to answer 0 pre-fix (fallthrough);\nop240/op245 pins carry the predicted op278 figures",
              "op279 is expected to answer 0 pre-fix (fallthrough);\nop226/op243 pins carry the predicted op279 figures")
pathlib.Path("docs/evidence/issue-206/raw/run-probe157.py").write_text(r)
print("run-probe157 ok, 279 refs:", r.count("279"), "stale156:", r.count("probe-batch156"), "log157:", r.count("probe-batch157.log"))
