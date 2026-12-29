#!/usr/bin/env python3
"""Batch166 RED judge generation (derived from batch165 idnatb3 judge).
NOTE: the from-idnatb3 derivation below was ABANDONED mid-batch — the
4128-line judge's companion pins all shift on a 3-record bg fixture, so
bgimgcnt_route_doc_test.c was written directly (compact, probe-verified)
instead. This script is preserved only as the abandoned derivation record.
Op288 = background-image (ownerless) record COUNT: dom_dense == NONE_U32,
charge 1 (NO failed term, NO img_id term, NO nat terms, NO dec terms).
Fixtures gain a CSS body background-image record per document:
 page: 2 owned <img> + 1 bg (idx2); chrome: 1 owned + 1 bg (idx1).
Stamps in the idnatb3 sequence must be re-pointed: idx1 stamps hit the SECOND
owned record on page (keep), bg record idx2 stamped at the img0 leg.
Predicted op288 per stamp block (same 16 blocks as batch165 generator):
 fresh 1/1; adopted-owned 1/1; failed-owned 1/1; bg-failed-img0 1/1;
 nat0 1/1; nat0 1/1; dec0 1/1; dec0 1/1; restamp-failed-owned 1/1;
 chrome-failed-owned 1/1; reset 0/1; reload 1/1 ... (blocks enumerated after rewrite by probe values)
All companion pins inside the copied judge assert owned-only figures on a
2-record page; on the 3-record bg fixture many pins shift. Rather than patching
4128 lines of pins, this generator REWRITES the numeric expectations of the
protagonist op only and REPLACES the fixture + stamps, then a manual pass
(fix pins via probe) is recorded in fix notes. To keep the judge honest with
least churn: protagonist blocks get NEWVALS; companion pins that read
count-sensitive ops (5, 256, 209, 211, 213, 243, 284, ...) are re-pinned by
the probe-verified table below where the bg record participates.
"""
import pathlib, re, sys
old = pathlib.Path("judges/multidoc/idnatb3_route_doc_test.c").read_text()
s = old
s = s.replace("idnatb3_route_doc_test.c", "bgimgcnt_route_doc_test.c")
s = s.replace("idnatb3", "bgimgcnt")
s = s.replace("page287.png", "page288.png").replace("page2-287.png", "page2-288.png").replace("chrome287.png", "chrome288.png")
# fixtures: add CSS background-image registration
s = s.replace(
  '"<p id=pageone>hi</p><img src=page288.png><img src=page2-288.png>"',
  '"<style>body{background-image:url(bg288.png)}</style>"\n    "<p id=pageone>hi</p><img src=page288.png><img src=page2-288.png>"')
s = s.replace(
  '"<p id=chromex>z</p><img src=chrome288.png>"',
  '"<style>body{background-image:url(cbg288.png)}</style>"\n    "<p id=chromex>z</p><img src=chrome288.png>"')
assert "bg288.png" in s and "cbg288.png" in s
# fresh cores from probe-batch166 (208): page 1589, chrome 1494
s = s.replace("#define PAGE_CORE_FRESH    1371ULL", "#define PAGE_CORE_FRESH    1589ULL")
s = s.replace("#define CHROME_CORE_FRESH  1273ULL", "#define CHROME_CORE_FRESH  1494ULL")
assert "1589ULL" in s and "1494ULL" in s
# add op288 define after op287 define
s = s.replace(
"""// Batch-165 with-img_id natural-gated natural image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge nat_w*nat_h*4).
#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u""",
"""// Batch-165 with-img_id natural-gated natural image bytes
// (img_id != 0 && nat_w != 0 && nat_h != 0; NO failed term,
// NO dec-nonzero terms, charge nat_w*nat_h*4).
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u

// Batch-166 background-image record count
// (dom_dense == NONE_U32; NO failed term, NO img_id term,
// NO nat terms, NO dec terms, charge 1).
#define DOC_IMAGE_BG_COUNT 288u""")
assert s.count("#define DOC_IMAGE_BG_COUNT 288u") == 1
pathlib.Path("/tmp/bg166-stage1.c").write_text(s)
print("stage1 written", len(s))
