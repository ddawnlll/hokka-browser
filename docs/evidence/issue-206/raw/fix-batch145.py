#!/usr/bin/env python3
import pathlib
p = pathlib.Path("judges/multidoc/unfailednatnatb_route_doc_test.c")
out = []
n = 0
for l in p.read_text().split("\n"):
    if (l.rstrip().endswith(')"') and ("op 267 page" in l or "op 267 chrome" in l)):
        l = l.rstrip() + ");"
        n += 1
    out.append(l)
p.write_text("\n".join(out))
print("fixed lines:", n)
