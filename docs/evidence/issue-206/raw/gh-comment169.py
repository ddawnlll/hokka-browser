#!/usr/bin/env python3
"""Batch169 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 169 (#206): op 291 — owned image count resolve in named document.

New numeric op 291 on `hokka_doc_state_op` counts records with `dom_dense != NONE_U32` (the `<img>`-owned records) — NO failed/img_id/nat/dec terms — the owned-gate complement of op 288. Partition op291 + op288 == op284 holds on every stamp (2+1==3 page, 1+1==2 chrome; held with the background record itself stamp-failed/adopted img 77).

Commits on integrate/hermes-336h: RED `4e7ef7a`, fix in this batch (see evidence README batch 169).
Verified (Linux): RED FAIL exit 1 (14 legs); ownimgcnt PASS; multidoc-test PASS / 0 FAIL; prior family PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch167/168.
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
