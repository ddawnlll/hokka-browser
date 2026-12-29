#!/usr/bin/env python3
"""Batch179 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 179 (#206): op 301 — background natural-gated natural bytes resolve in named document.

New numeric op 301 on `hokka_doc_state_op` sums nat_w*nat_h*4 over records with `dom_dense == NONE_U32` at natural dims (nat_w/nat_h nonzero, NO failed/img_id/dec terms) — the natural-gated natural-byte twin of op 300. Partition op301 + ownedNatScan == op282 holds on every stamp (0+800==800 adopted, 36+900==936 page, 0+900==900 at bg nat_w0/nat_h0, 72+64==136 chrome; held through bg/owned dec/nat stamps).

Commits on integrate/hermes-336h: RED `04c326a`, fix `d7ffe33`.
Verified (Linux): RED FAIL exit 1 (17 legs); bgnatb PASS; multidoc-test PASS (163 PASS legs, 0 FAIL); prior family PASS (16 re-runs); v8 ALL V0; page-click/form-input/pointer PASS; citations 2356; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch178.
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
    print("ERR", type(e).__name__, str(e)[:300])
