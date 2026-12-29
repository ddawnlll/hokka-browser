#!/usr/bin/env python3
"""Batch168 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 168 (#206): op 290 — background-image ownerless decoded bytes resolve in named document.

New numeric op 290 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records with `dom_dense == NONE_U32` (CSS background-image resources `css_compute_styles` registers with no owning `<img>` node) — NO failed/img_id/nat/dec terms — the decoded-charge twin of op 289. Partition op290 + owned(op-115/116/118 scan) == op250 holds on every stamp (0+160==160, 24+244==268, 8+48==56 chrome; held with the background record itself stamp-failed at img_id 0 dec 2x3).

Commits on integrate/hermes-336h: RED `0d198de`, fix in this batch (see evidence README batch 168).
Verified (Linux): RED FAIL exit 1 (8 legs); bgdecb PASS; multidoc-test PASS / 0 FAIL; prior family 76 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch166/167.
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
