#!/usr/bin/env python3
"""Generate batch203 RED judge by transposing batch202 judge on the
charge: count -> natural bytes. Pure text transform of the proven
batch202 fixture; values re-derived from probe-batch203.log."""
import pathlib
ROOT = pathlib.Path.cwd()
src = (ROOT / "judges/multidoc/unfailedbgidbothc_route_doc_test.c").read_text()
s = src

s = s.replace("unfailedbgidbothc_route_doc_test.c", "ubgidbothnb_route_doc_test.c")
s = s.replace("unfailedbgidbothc", "ubgidbothnb")
s = s.replace("UNFAILED_BG_ID_BOTH_COUNT", "UNFAILED_BG_ID_BOTH_NAT_BYTES")
s = s.replace("unfailed_bg_id_both", "unfailed_bg_id_both_nat")
s = s.replace("324", "325")
s = s.replace("batch 202", "batch 203")
s = s.replace("batch202", "batch203")
s = s.replace("bg324", "bg325")
s = s.replace("bg-324", "bg-325")
s = s.replace("cbg325", "cbg325")
s = s.replace("chrome324", "chrome325")
s = s.replace("page324", "page325")
s = s.replace("page2-325", "page2-325")

out = ROOT / "judges/multidoc/ubgidbothnb_route_doc_test.c"
out.write_text(s)
print(f"wrote {out} ({len(s)} bytes)")
# sanity: headline op must be 325
assert "325u" in s, "op 325 define missing"
assert "DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u" in s
print("sanity OK")
