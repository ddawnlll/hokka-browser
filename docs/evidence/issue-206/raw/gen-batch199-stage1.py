#!/usr/bin/env python3
"""Batch199 stage1: transpose uownbothc judge (op 318 UNFAILED owned both-gated
count) -> ubgbothc (op 321 UNFAILED background both-gated COUNT).
Token/define/fixture swaps only; numeric expectations retargeted in stage2
by probe-batch199 values. Probe-verified (0 MISMATCH):
op321+op312==op306 and op321+op318==op261 on every stamp.
Fresh cores page 1589 / chrome 1494 (same 321 titles)."""
import pathlib

src = pathlib.Path("judges/multidoc/uownbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ubgbothc_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    s = s.replace(old, new)

repall("uownbothc_route_doc_test.c", "ubgbothc_route_doc_test.c")
repall("probe-batch196", "probe-batch199")
for a, b in [("cbg318.png", "cbg321.png"), ("page-bg318", "page-bg321"),
             ("chrome-bg318", "chrome-bg321"), ("bg318.png", "bg321.png"),
             ("page2-318.png", "page2-321.png"), ("page318.png", "page321.png"),
             ("chrome317.png", "chrome321.png")]:
    repall(a, b)

# scan names: target scan = unfailed bg; partition scans swap roles
repall("unfailed_owned_both_cnt_scan", "@@@UOSCAN@@@")
repall("failed_owned_both_cnt_scan", "@@@FOSCAN@@@")
repall("unfailed_bg_both_cnt_scan", "@@@UBSCAN@@@")
s = s.replace("@@@UBSCAN@@@", "unfailed_bg_both_cnt_scan")  # body already correct
# failed_bg_both_cnt_scan does not exist in source; added in stage2.

# After name swap, function bodies are already correct by gate for the two
# partition scans (unfailed_owned is op318 gate, failed_owned is op315 gate,
# unfailed_bg is op321 gate) — only the failed_bg scan is missing; add it
# after unfailed_bg scan definition by transposing failed_owned body.
rep("""// Unfailed background both-gated count by per-record scan — partition twin
// vs op 261 (op 318 + this scan == op 261).""",
"""// Unfailed background both-gated count by per-record scan — cross-check of op 321.
// (also partition twin vs op 261: op 321 + op 318 == op 261).""")

# header WHY/WHAT rewritten in stage3; here token swaps for target op
repall("DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT", "DOC_IMAGE_UNFAILED_BG_BOTH_COUNT")
rep("// Batch-196 unfailed owned both-gated count.\n#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 318u",
    "// Batch-196 unfailed owned both-gated count (op 318, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT 318u\n\n"
    "// Batch-199 unfailed background both-gated count.\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 321u")

dst.write_text(s)
print("wrote", dst, len(s))
