#!/usr/bin/env python3
"""Batch181 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 181 (#206): op 303 — owned natural-gated count resolves in named document.

New numeric op 303 on `hokka_doc_state_op` counts records with `dom_dense != NONE_U32` at natural dims (nat_w/nat_h nonzero, NO failed/img_id/dec terms) — the owned-gate complement of op 300. Partition op303 + bgNatGateCount(op300) == op252 holds on every stamp (0+0 fresh, 1+0==1 adopted, 2+0==2 owned-failed, 2+1==3 bg stamp, 2+1 at bg dec_w0/dec_h0, 2+0==2 at bg nat_w0/nat_h0 beside op300, 1+1==2 owned nat_w0/nat_h0, 1+1==2 chrome; held through bg/owned dec stamps).

Commits on integrate/hermes-336h: RED `fc32e28`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (21 legs); ownnatc PASS; multidoc-test PASS (164 PASS legs, 0 FAIL); prior family PASS (16 re-runs); v8 ALL V0; page-click/form-input/pointer PASS; citations 2363; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch180.
#206 stays OPEN. Not pushed to main.
"""
body = body.replace("__FIXSHA__", os.environ.get("FIXSHA", "PENDING"))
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
