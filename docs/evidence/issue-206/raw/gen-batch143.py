#!/usr/bin/env python3
"""Batch143 RED judge generation: op265 = unfailed DECODED-gated DECODED bytes.

Derived from batch142 judge (unfaileddecnatb, op264 decoded-gated natural bytes).
Transformation: protagonist define 264->265, name DECNAT -> DECDEC,
page positive stays 160 (dec bytes of idx0 dec5x8 = 5*8*4 = 160, as in op258/263).
Partition: op265 + op236 == op248 whenever every dec-gated record carries
img_id != 0; PINNED exception at img0 restamp (op265 160 + op236 24 == 184 != op248 160).
Values probe-verified in probe-batch143.log (236/248/264 columns; 265? pre-fix 0).
Also clones the op264 protagonist block as a pinned predecessor (265 judge keeps 264 legs).
"""
import pathlib
old = pathlib.Path("judges/multidoc/unfaileddecnatb_route_doc_test.c").read_text()
s = old
s = s.replace("unfaileddecnatb_route_doc_test.c", "unfaileddecdedb_route_doc_test.c")
s = s.replace("unfaileddecnatb", "unfaileddecdedb")
s = s.replace("page264.png", "page265.png").replace("page2-264.png", "page2-265.png").replace("chrome264.png", "chrome265.png")
# protagonist rename: keep DECNAT define (264), add DECDEC define (265) after it
s = s.replace("DOC_IMAGE_UNFAILED_DECNAT_BYTES", "DOC_IMAGE_UNFAILED_DECDEC_BYTES")
s = s.replace("unfailed_dec_nat_bytes", "unfailed_dec_dec_bytes")
s = s.replace("#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 264u", "#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u")
# restore predecessor define for op264 (was renamed away)
s = s.replace("// Batch-142 unfailed-image decoded-gated natural bytes (failed == 0 at decoded dims).\n#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u",
              "// Batch-142 unfailed-image decoded-gated natural bytes (failed == 0 at decoded dims).\n#define DOC_IMAGE_UNFAILED_DECNAT_BYTES 264u\n\n// Batch-143 unfailed-image decoded-gated decoded bytes (failed == 0 at decoded dims).\n#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u")
pathlib.Path("judges/multidoc/unfaileddecdedb_route_doc_test.c").write_text(s)
print("len", len(s))
print("define265", s.count("#define DOC_IMAGE_UNFAILED_DECDEC_BYTES 265u"))
print("define264", s.count("#define DOC_IMAGE_UNFAILED_DECNAT_BYTES 264u"))
print("stale", s.count("unfaileddecnatb"), s.count("264u\n"))
