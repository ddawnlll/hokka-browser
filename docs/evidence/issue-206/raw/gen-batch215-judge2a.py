#!/usr/bin/env python3
"""Stage 2a-fix of gen-batch215: the partition equalities in
judges/multidoc/bgidbothnb_route_doc_test.c still read
op336-target == op324 + op330 (stage2's exact-string partition rewrite
matched 0 times: the batch214 judge uses a 16-space continuation
indent variant). Rewrite them to the op337 form:
op337 == op325 + op331, with the scan cross-checks as the nat scans.
Patterns are matched by regex over the two indent variants."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothnb_route_doc_test.c")
s = P.read_text()

pat = re.compile(
    r"hokka_doc_state_op\(DOC_IMAGE_BG_ID_BOTH_COUNT, (?P<doc>DOC_(?:PAGE|CHROME)), 0, 0, 0\) ==\n"
    r"(?P<ind1>[ ]*)hokka_doc_state_op\(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, (?P=doc), 0, 0, 0\) \+\n"
    r"(?P<ind2>[ ]*)hokka_doc_state_op\(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, (?P=doc), 0, 0, 0\) &&\n"
    r"(?P<ind3>[ ]*)hokka_doc_state_op\(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, (?P=doc), 0, 0, 0\) ==\n"
    r"(?P<ind4>[ ]*)unfailed_bg_id_both_nat_scan\((?P=doc)\) &&\n"
    r"(?P<ind5>[ ]*)hokka_doc_state_op\(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, (?P=doc), 0, 0, 0\) ==\n"
    r"(?P<ind6>[ ]*)failed_bg_id_both_nat_scan\((?P=doc)\)")

def repl(m):
    doc = m.group("doc"); i1 = m.group("ind1"); i2 = m.group("ind2")
    i3 = m.group("ind3"); i4 = m.group("ind4"); i5 = m.group("ind5"); i6 = m.group("ind6")
    return (f"hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
            f"{i1}hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) +\n"
            f"{i2}hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) &&\n"
            f"{i3}hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
            f"{i4}unfailed_bg_id_both_nat_scan({doc}) &&\n"
            f"{i5}hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) ==\n"
            f"{i6}failed_bg_id_both_nat_scan({doc})")

s, n = pat.subn(repl, s)
print("partition rewrites (op336==op324+op330 -> op337==op325+op331):", n)
assert n > 0
P.write_text(s)
print("stage2a-fix done; remaining op324/op330 partition refs:",
      s.count("DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT") + s.count("DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT"))
