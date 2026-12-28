#!/usr/bin/env python3
"""Batch144 RED judge generation: op266 = unfailed NATURAL-gated DECODED bytes.

Derived from batch143 judge (unfaileddecdedb, op265 decoded-gated decoded bytes).
Transformation: protagonist define 265->266, name DECDEC -> NATDEC,
page positive stays 160 (dec bytes of idx0 dec5x8 = 5*8*4 = 160, as in op258/263/265).
Complement twin of op237 (failed natural-gated decoded bytes); partition
op266 + op237 == op250 ONLY where every nat-gated record carries dec dims
below the charge -- PINNED DENIAL at nat0x5/nat5x0 stamps on the failed record
(op266 160 + op237 0 == 160 != op250 244: the failed record's 84 decoded bytes
fall BOTH sums, contrast op265+op236==244==248 at the same stamps).
Values probe-verified in probe-batch144.log (237/240/250/265 columns; 266? pre-fix 0).
Also keeps the op265 protagonist block as a pinned predecessor rename target:
here DECDEC define restored for 265, new NATDEC define 266 becomes protagonist.
"""
import pathlib
old = pathlib.Path("judges/multidoc/unfaileddecdedb_route_doc_test.c").read_text()
s = old
s = s.replace("unfaileddecdedb_route_doc_test.c", "unfailednatdecb_route_doc_test.c")
s = s.replace("unfaileddecdedb", "unfailednatdecb")
s = s.replace("page265.png", "page266.png").replace("page2-265.png", "page2-266.png").replace("chrome265.png", "chrome266.png")
# protagonist rename: keep DECDEC define (265), add NATDEC define (266) after it
s = s.replace("DOC_IMAGE_UNFAILED_DECDEC_BYTES", "DOC_IMAGE_UNFAILED_NATDEC_BYTES")
s = s.replace("unfailed_dec_dec_bytes", "unfailed_nat_dec_bytes")
s = s.replace("#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 265u", "#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u")
# restore predecessor define for op265 (was renamed away)
s = s.replace("// Batch-143 unfailed-image decoded-gated decoded bytes (failed == 0 at decoded dims).\n#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u",
              "// Batch-143 unfailed-image decoded-gated decoded bytes (failed == 0 at decoded dims).\n#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u\n\n// Batch-144 unfailed-image natural-gated decoded bytes (failed == 0 at natural dims).\n#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u")
pathlib.Path("judges/multidoc/unfailednatdecb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define266", s.count("#define DOC_IMAGE_UNFAILED_NATDEC_BYTES 266u"))
print("define265", s.count("#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u"))
print("stale", s.count("unfaileddecdedb"), s.count("265u\n"))
