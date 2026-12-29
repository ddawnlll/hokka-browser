#!/usr/bin/env python3
"""Batch167 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 167 (#206): op 289 — background-image ownerless natural bytes resolve in named document.

New numeric op 289 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records with `dom_dense == NONE_U32` (CSS background-image resources `css_compute_styles` registers with no owning `<img>` node) — NO failed/img_id/nat/dec terms — the natural-charge twin of op 288. Partition op289 + owned(op-113/114/118 scan) == op249 holds on every stamp (0+900==900, 36+900==936, 72+64==136 chrome; held with the background record itself stamp-failed at img_id 0 nat 9x1).

Commits on integrate/hermes-336h: RED `d3c6a14`, fix in this batch (see evidence README batch 167).
Verified (Linux): RED FAIL exit 1 (8 legs); bgnatb PASS; multidoc-test PASS / 0 FAIL (152 legs); prior family 75 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations 2279; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch165/166.
#206 stays OPEN. Not pushed to main.
"""
req = urllib.request.Request(
    "https://api.github.com/repos/ddawnlll/hokka-browser/issues/206/comments",
    data=json.dumps({"body": body}).encode(),
    headers={"Authorization": f"Bearer {os.environ['GH_TOKEN']}",
             "Accept": "application/vnd.github+json", "Content-Type": "application/json"},
    method="POST")
try:
    with urllib.request.urlopen(req, timeout=30) as r:
        d = json.loads(r.read())
        print("comment id", d.get("id"), d.get("html_url"))
except Exception as e:
    print("gh comment failed:", e)
