#!/usr/bin/env python3
"""Batch141 RED judge generation: op263 = unfailed both-dims DECODED bytes.
Derived from batch140 judge (unfailedbothnb, op262 nat bytes).
Transformation: protagonist define 262->263, page positives 800->160
(dec bytes of idx0 dec5x8 = 5*8*4 = 160), partition op263+op234==op255.
Values from probe-batch140.log op255/op234 pins:
 fresh 0/0; idx0 adopted: op255 160 op234 0 => 160
 idx1 failed nat5x5 dec3x7: op255 244 op234 84 => 160
 img0 nat9x1 dec2x3 failed: op255 184 op234 24 => 160
 nat0x5/nat5x0 failed: op255 160 op234 0 => 160
 dec0x9/dec3x0 failed: op255 160 op234 0 => 160
 idx0 restamp failed: op255 160 op234 160 => 0
 chrome failed nat4x4 dec2x6: op255 48 op234 48 => 0
 OOR/reset/reload: 0.
Chrome op234=48 check: probe140 log shows chrome op214=64 (nat bytes 4*4*4);
 op234 dec bytes = 2*6*4 = 48. Verified by running probe141.
"""
import pathlib, re
old = pathlib.Path("judges/multidoc/unfailedbothnb_route_doc_test.c").read_text()
s = old
s = s.replace("unfailedbothnb_route_doc_test.c", "unfailedbothdb_route_doc_test.c")
s = s.replace("unfailedbothnb", "unfailedbothdb")
s = s.replace("page262.png", "page263.png").replace("page2-262.png", "page2-263.png").replace("chrome262.png", "chrome263.png")
# protagonist rename (careful: only NAT_BYTES protagonist -> DEC_BYTES)
s = s.replace("DOC_IMAGE_UNFAILED_BOTH_NAT_BYTES", "DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES")
s = s.replace("unfailed_both_nat_bytes", "unfailed_both_dec_bytes")
s = s.replace("#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 262u", "#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u")
# page positive values 800 -> 160 for protagonist only
s = s.replace("DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800",
              "DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160")
# check-string protagonist values: "op 262 page 800" -> "op 263 page 160"
s = s.replace("op 262 page 800 still", "op 263 page 160 still")
s = s.replace("op 262 page 800 in full", "op 263 page 160 in full")
s = s.replace("op 262 page 800 (", "op 263 page 160 (")
s = s.replace("op 262 page 0", "op 263 page 0")
s = s.replace("op 262 chrome 0", "op 263 chrome 0")
s = s.replace("op 262 answers", "op 263 answers")
s = s.replace("op 262 identical", "op 263 identical")
s = s.replace("op 262/counts", "op 263/counts")
s = s.replace("op 262 falls", "op 263 falls")
s = s.replace("op 262 stays", "op 263 stays")
s = s.replace("op 262 with unknown", "op 263 with unknown")
s = s.replace("for op 262:", "for op 263:")
s = s.replace("op 262 page", "op 263 page")
# remaining bare protagonist mentions in strings ("op 262" alone) -> 263, but avoid touching pinned-neighbour refs:
# In check strings of this file, protagonist refs are exactly the ones above; neighbour refs use op numbers !=262
# except header/history. Global replace remaining "op 262" -> "op 263" is safe (262 only protagonist + partition)
s = s.replace("op 262", "op 263")
s = s.replace("op262", "op263")
pathlib.Path("judges/multidoc/unfailedbothdb_route_doc_test.c").write_text(s)
print("len", len(s))
print("PAGE160", s.count("DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160"))
print("PAGE800-left", s.count("UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800"))
print("define263", s.count("#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u"))
print("stale262u", s.count("262u"), "stale-op262-str", s.count("op 262"), "stale-bothnb", s.count("unfailedbothnb"))
for i, l in enumerate(s.splitlines(), 1):
    if "262" in l and "263" not in l and "262" not in ("263",):
        # report lines still mentioning 262 (history refs to batch140 ok, protagonist refs not ok)
        if "batch 140" in l or "op 261" in l or "ops 0-261" in l:
            continue
        print("CHECK262", i, l[:180])
