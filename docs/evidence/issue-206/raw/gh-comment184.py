#!/usr/bin/env python3
"""Batch184 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 184 (#206): op 306 — background both-gated count resolve in named document.

New numeric op 306 on `hokka_doc_state_op` counts records with `dom_dense == NONE_U32` at both dims (nat_w/nat_h and dec_w/dec_h nonzero, NO failed/img_id terms) — the both-gated count twin of op 288, opening the both-dims family. Partition op306 + ownedBothCount(scan) == op253 holds on every stamp (0+0 fresh, 0+1==1 adopted, 1+2==3 bg stamp, 0+2==2 at bg dec_w0/dec_h0 beside op300 holding 1, 0+2==2 at bg nat_w0/nat_h0 beside op294 holding 1, 1+1==2 owned dec_w0/dec_h0, 1+1==2 owned nat_w0/nat_h0, 1+1==2 chrome).

Commits on integrate/hermes-336h: RED `5559e29`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (15 legs); bgbothc PASS; multidoc-test PASS (167 PASS legs, 0 FAIL); prior family PASS (20 re-runs); v8 ALL V0; page-click/form-input/pointer PASS; citations __CITATIONS__; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch183.
#206 stays OPEN. Not pushed to main.
"""
body = body.replace("__FIXSHA__", os.environ.get("FIXSHA", "PENDING"))
body = body.replace("__CITATIONS__", os.environ.get("CITATIONS", "PENDING"))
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
    print("ERR", type(e).__name__, str(e)[:300])
