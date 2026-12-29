#!/usr/bin/env python3
"""Stage 2c of gen-batch215: the inside-parent comparisons in the
batch214 judge read op336 <= op306 (companion truths, kept). The
op337 judge needs its own inside check op337 <= op307 beside each
such line, so insert the op337<=op307 clause immediately after each
op336<=op306 clause (same indent continuation)."""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgidbothnb_route_doc_test.c")
s = P.read_text()

pat = re.compile(
    r"(?P<lhs>[ ]*hokka_doc_state_op\(DOC_IMAGE_BG_ID_BOTH_COUNT, (?P<doc>DOC_(?:PAGE|CHROME)), 0, 0, 0\) <=\n"
    r"[ ]*hokka_doc_state_op\(DOC_IMAGE_BG_BOTH_COUNT, (?P=doc), 0, 0, 0\) &&\n)")

def repl(m):
    doc = m.group("doc"); lhs = m.group("lhs")
    # indent of the continuation lines: leading spaces of the LHS line minus 0;
    # the RHS line in the source is indented 18 spaces ("                  ").
    cont = " " * 18
    return (lhs +
            f"{cont}hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, {doc}, 0, 0, 0) <=\n"
            f"{cont}    hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, {doc}, 0, 0, 0) &&\n")

s2, n = pat.subn(repl, s)
print("inside-parent insertions op337<=op307:", n)
assert n == 6, n
P.write_text(s2)
print("stage2c done")
