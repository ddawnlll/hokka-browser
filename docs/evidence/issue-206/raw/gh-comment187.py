#!/usr/bin/env python3
"""Batch187 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 187 (#206): op 309 — owned both-gated count resolves in named document.

New numeric op 309 on `hokka_doc_state_op` counts records with `dom_dense != NONE_U32` at both dims (nat_w/nat_h and dec_w/dec_h nonzero, NO failed/img_id terms) — the both-gated count twin of op 253 on the owned gate, exactly as op 306 twins op 253 on the ownerless gate. Partition op309 + op306 == op253 holds on every stamp (0+0 fresh, 1+0==1 adopted, 2+0==2 owned failed, 2+1==3 bg stamp, 2+0==2 at bg dec_w0/dec_h0/nat_w0/nat_h0 beside op306 falling, 1+1==2 owned dec_w0/nat_w0 beside op303/op297 holding 2, 1+1==2 chrome).

Commits on integrate/hermes-336h: RED `e48010b`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (21 legs); ownbothc PASS; multidoc-test PASS (__MULTIDOC__ PASS legs, 0 FAIL); prior family PASS (23 re-runs incl. bgbothdb); v8 ALL V0; page-click/form-input/pointer PASS; citations __CITATIONS__; regression_gate --help + --self-test PASS; WPT url __WPT__ identical to batch186.
#206 stays OPEN. Not pushed to main.
"""
body = body.replace("__FIXSHA__", os.environ.get("FIXSHA", "PENDING"))
body = body.replace("__CITATIONS__", os.environ.get("CITATIONS", "PENDING"))
body = body.replace("__MULTIDOC__", os.environ.get("MULTIDOC", "PENDING"))
body = body.replace("__WPT__", os.environ.get("WPTSUM", "PENDING"))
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
