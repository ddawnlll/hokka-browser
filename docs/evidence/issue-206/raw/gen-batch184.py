#!/usr/bin/env python3
"""Stage 1 (batch 184): copy bgnatc judge (op 300 target) to bgbothc shell.

Keeps the bgnatc body verbatim apart from header/defines/fixtures so stage 2
(gen-batch184-main.py) can transpose every leg: op 300 -> op 306, partition
parent op 252 -> op 253, nat gate -> both gate. Values probe-verified in
probe-batch184.c/.log (bgbothC + ownbothC == op253 on every stamp).
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgnatc_route_doc_test.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

rep("""// bgnatc_route_doc_test.c — the per-document background-image
//            NATURAL-GATED COUNT resolve in the named document (batch 178)""",
"""// bgbothc_route_doc_test.c — the per-document background-image
//            BOTH-GATED COUNT resolve in the named document (batch 184)""")

rep("""// Probe-verified fixtures (raw/probe-batch178.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""",
"""// Probe-verified fixtures (raw/probe-batch184.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""")

rep("""    "<!doctype html><html><head><title>page-bg300</title>"
    "<style>body{background-image:url(bg300.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page300.png><img src=page2-300.png>\"""",
"""    "<!doctype html><html><head><title>page-bg306</title>"
    "<style>body{background-image:url(bg306.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page306.png><img src=page2-306.png>\"""")

rep("""    "<!doctype html><html><head><title>chrome-bg300</title>"
    "<style>body{background-image:url(cbg300.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome300.png>\"""",
"""    "<!doctype html><html><head><title>chrome-bg306</title>"
    "<style>body{background-image:url(cbg306.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome306.png>\"""")

rep('static const char kPageTitle[] = "page-bg300";',
    'static const char kPageTitle[] = "page-bg306";')
rep('static const char kChromeTitle[] = "chrome-bg300";',
    'static const char kChromeTitle[] = "chrome-bg306";')

out = pathlib.Path("judges/multidoc/bgbothc_route_doc_test.c")
out.write_text(body)
print("stage1 copied bgnatc ->", out)
