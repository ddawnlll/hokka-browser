#!/usr/bin/env python3
"""Batch142 RED judge generation: op264 = unfailed DECODED-gated NATURAL bytes.

Derived from batch141 judge (unfailedbothdb, op263 both-dims decoded bytes).
Transformation: protagonist define 263->264, page positives 160->800
(nat bytes of idx0 nat20x10 = 20*10*4 = 800). Partition: op264 + op235
== op247 whenever every dec-gated record carries img_id != 0; PINNED
exception at img0 restamp (op264 800 + op235 36 == 836 != op247 800: the
img_id-0 failed record weighs under op235 but not op247 -- the img_id
separation, same shape as batch141's op255 parent being img_id-free while
op231 is not). Values probe-verified in probe-batch142.log (235/247/264?
columns; 264? is pre-fix 0 by construction).
"""
import pathlib, re
old = pathlib.Path("judges/multidoc/unfailedbothdb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedbothdb_route_doc_test.c", "unfaileddecnatb_route_doc_test.c")
s = s.replace("unfailedbothdb", "unfaileddecnatb")
s = s.replace("page263.png", "page264.png").replace("page2-263.png", "page2-264.png").replace("chrome263.png", "chrome264.png")
# protagonist rename
s = s.replace("DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES", "DOC_IMAGE_UNFAILED_DECNAT_BYTES")
s = s.replace("unfailed_both_dec_bytes", "unfailed_dec_nat_bytes")
s = s.replace("#define DOC_IMAGE_UNFAILED_DECNAT_BYTES 263u", "#define DOC_IMAGE_UNFAILED_DECNAT_BYTES 264u")
# page positive values 160 -> 800 for protagonist only (== 160 &&
s = s.replace("DOC_IMAGE_UNFAILED_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160",
              "DOC_IMAGE_UNFAILED_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800")
# check-string protagonist values: "op 263 page 160" -> "op 264 page 800"
s = s.replace("op 263 page 160 still", "op 264 page 800 still")
s = s.replace("op 263 page 160 in full", "op 264 page 800 in full")
s = s.replace("op 263 page 160 (", "op 264 page 800 (")
s = s.replace("op 263 page 160", "op 264 page 800")
s = s.replace("op 263 page 0", "op 264 page 0")
s = s.replace("op 263 chrome 0", "op 264 chrome 0")
s = s.replace("op 263 answers", "op 264 answers")
s = s.replace("op 263 identical", "op 264 identical")
s = s.replace("op 263/counts", "op 264/counts")
s = s.replace("op 263 falls", "op 264 falls")
s = s.replace("op 263 stays", "op 264 stays")
s = s.replace("op 263 with unknown", "op 264 with unknown")
s = s.replace("for op 263:", "for op 264:")
s = s.replace("op 263 page", "op 264 page")
s = s.replace("op 263", "op 264")
s = s.replace("op263", "op264")
pathlib.Path("judges/multidoc/unfaileddecnatb_route_doc_test.c").write_text(s)
print("len", len(s))
print("PAGE800", s.count("DOC_IMAGE_UNFAILED_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("PAGE160-left", s.count("UNFAILED_DECNAT_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("define264", s.count("#define DOC_IMAGE_UNFAILED_DECNAT_BYTES 264u"))
print("stale263u", s.count("263u"), "stale-op263-str", s.count("op 263"), "stale-bothdb", s.count("unfailedbothdb"))
for i, l in enumerate(s.splitlines(), 1):
    if "263" in l and "264" not in l:
        if "batch 141" in l or "op 262" in l or "ops 0-262" in l:
            continue
        print("CHECK263", i, l[:180])
