#!/usr/bin/env python3
"""Batch183 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 183 (#206): op 305 — owned natural-gated decoded bytes resolve in named document.

New numeric op 305 on `hokka_doc_state_op` sums dec_w*dec_h*4 over records with `dom_dense != NONE_U32` at natural dims (nat_w/nat_h nonzero, NO failed/img_id/dec-nonzero terms) — the decoded-byte charge twin of op 304. Partition op305 + bgNatDecB(op302) == op283 holds on every stamp (0+0 fresh, 160+0==160 adopted, 244+24==268 bg stamp, 244+0 at bg dec_w0/dec_h0, 244+0 at bg nat_w0/nat_h0 beside op302, 84+24==108 owned dec_w0/dec_h0, 84+24==108 owned nat_w0/nat_h0, 48+8==56 chrome).

Commits on integrate/hermes-336h: RED `782c85b`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (21 legs); ownnatdecb PASS; multidoc-test PASS (166 PASS legs, 0 FAIL); prior family PASS (19 re-runs); v8 ALL V0; page-click/form-input/pointer PASS; citations 2377; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch182.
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
