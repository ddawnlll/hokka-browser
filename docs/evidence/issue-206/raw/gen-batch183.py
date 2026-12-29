#!/usr/bin/env python3
"""Stage 1 (batch 183): copy bgdecb judge (op 302 target) to ownnatdecb shell.

Keeps the bgdecb body verbatim apart from header/defines/fixtures so stage 2
(gen-batch183-main.py) can transpose every leg symmetrically: op 302 <-> op 305,
partition parent op 283, twin op 302. Values probe-verified in
probe-batch183.c/.log (ownnatdecB + op302 == op283 on every stamp).
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgdecb_route_doc_test.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

# File header title.
rep("""// bgdecb_route_doc_test.c — the per-document background-image
//            (ownerless) DECODED-bytes resolve in the named
//            document (batch 168); natural-gated DECODED bytes
//            op 302 (batch 180)""",
"""// ownnatdecb_route_doc_test.c — the per-document owned-image
//            NATURAL-GATED DECODED BYTES resolve in the named
//            document (batch 183)""")

# Fixtures.
rep("// Disjoint fixtures (probe-verified; raw/probe-batch168.c): page",
    "// Disjoint fixtures (probe-verified; raw/probe-batch183.c): page")
rep("""// page-bg290 / chrome-bg290 give fresh cores page 1589 /
// chrome 1494 (probe-batch168).""",
"""// titles page-own305 / chrome-own305 give fresh cores page
// 1590 / chrome 1495 (probe-batch183).""")
rep("""    "<!doctype html><html><head><title>page-bg290</title>"
    "<style>body{background-image:url(bg290.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page290.png><img src=page2-290.png>""",
"""    "<!doctype html><html><head><title>page-own305</title>"
    "<style>body{background-image:url(bg305.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page305.png><img src=page2-305.png>""")
rep("""    "<!doctype html><html><head><title>chrome-bg290</title>"
    "<style>body{background-image:url(cbg290.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome290.png>""",
"""    "<!doctype html><html><head><title>chrome-own305</title>"
    "<style>body{background-image:url(cbg305.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome305.png>""")
rep('static const char kPageTitle[] = "page-bg290";',
    'static const char kPageTitle[] = "page-own305";')
rep('static const char kChromeTitle[] = "chrome-bg290";',
    'static const char kChromeTitle[] = "chrome-own305";')
rep("""// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1589, chrome core 1494, page fused
// op 19 under page selection 3083 = 1589+1494, chrome 1494.
#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL""",
"""// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1590, chrome core 1495, page fused
// op 19 under page selection 3085 = 1590+1495, chrome 1495.
#define PAGE_CORE_FRESH    1590ULL
#define CHROME_CORE_FRESH  1495ULL""")
rep('"fresh loads: op 19 fuses the probe cores exactly (3083/1494)");',
    '"fresh loads: op 19 fuses the probe cores exactly (3085/1495)");')

out = pathlib.Path("judges/multidoc/ownnatdecb_route_doc_test.c")
out.write_text(body)
print("stage1 copied bgdecb ->", out)
