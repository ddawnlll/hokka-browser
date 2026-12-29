#!/usr/bin/env python3
"""Fix judge legs: op227-count pins wrongly renamed to op228 must be op227,
with op228 byte pin added alongside. Same correction batch211 made for chrome."""
import pathlib
P = pathlib.Path("judges/multidoc/fownbothidnb_route_doc_test.c")
lines = P.read_text().splitlines(keepends=True)
# (line1-indexed, new lines to insert after) known from grep:
fixes = {
    552: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n"],
    566: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"],
    656: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"],
    688: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"],
    706: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"],
    721: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&\n"],
    734: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"],
    777: ["              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&\n"],
}
# change the pin value on those lines to the byte figure
byteval = {552: "136", 566: "100", 656: "100", 688: "100", 706: "100", 721: "900", 734: "100", 777: "136"}
for ln, val in byteval.items():
    i = ln - 1
    assert "DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES" in lines[i], (ln, lines[i])
    import re
    lines[i] = re.sub(r"== \d+ &&", f"== {val} &&", lines[i], count=1)
for ln in sorted(fixes, reverse=True):
    for j, extra in enumerate(fixes[ln]):
        lines.insert(ln + j, extra)  # after original line (ln is 1-indexed; insert at ln)
P.write_text("".join(lines))
print("pins fixed")
