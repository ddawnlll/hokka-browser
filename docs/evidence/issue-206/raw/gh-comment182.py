#!/usr/bin/env python3
"""Batch182 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 182 (#206): op 304 — owned natural-gated natural bytes resolve in named document.

New numeric op 304 on `hokka_doc_state_op` sums nat_w*nat_h*4 over records with `dom_dense != NONE_U32` at natural dims (nat_w/nat_h nonzero, NO failed/img_id/dec terms) — the natural-byte charge twin of op 303. Partition op304 + bgNatB(op301) == op282 holds on every stamp (0+0 fresh, 800+0==800 adopted, 900+36==936 bg stamp, 900+36 at bg dec_w0/dec_h0, 900+0==900 at bg nat_w0/nat_h0 beside op301, 100+36==136 owned nat_w0/nat_h0, 64+72==136 chrome; held through bg/owned dec stamps).

Commits on integrate/hermes-336h: RED `8bf7c85`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (21 legs); ownnatb2 PASS; multidoc-test PASS (165 PASS legs, 0 FAIL); prior family PASS (18 re-runs); v8 ALL V0; page-click/form-input/pointer PASS; citations 2370; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch181.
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
