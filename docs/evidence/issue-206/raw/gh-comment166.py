#!/usr/bin/env python3
"""Batch166 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 166 (#206): op 288 — background-image ownerless count resolve in named document.

New numeric op 288 on `hokka_doc_state_op` counts records with `dom_dense == NONE_U32` (CSS background-image resources `css_compute_styles` registers with no owning `<img>` node) — charge 1, NO failed/img_id/nat/dec terms — the ownerless-gate twin of op 284, complement of the owned records against op 284. Partition op288 + owned(op-118 scan) == op284 == op5 holds on every stamp (1+2==3 page, 1+1==2 chrome; held with the background record itself stamp-failed at img_id 0).

Commits on integrate/hermes-336h: RED `e30927f`, fix follows (see evidence README batch 166).
Verified (Linux): RED FAIL exit 1 (10 legs); bgimgcnt PASS; multidoc-test PASS / 0 FAIL (151 legs); prior family 74 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations 2272; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch165.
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
