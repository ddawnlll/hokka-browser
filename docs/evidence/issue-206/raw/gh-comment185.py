#!/usr/bin/env python3
"""Batch185 gh issue comment via REST (GH_TOKEN env; never print it)."""
import json, os, urllib.request
body = """Batch 185 (#206): op 307 — background both-gated natural bytes resolve in named document.

New numeric op 307 on `hokka_doc_state_op` sums nat_w*nat_h*4 over records with `dom_dense == NONE_U32` at both dims (nat_w/nat_h and dec_w/dec_h nonzero, NO failed/img_id terms) — the both-gated natural-bytes twin of op 254 on the ownerless gate, exactly as op 306 twins op 253 on the count. Partition op307 + ownedBothNaturalBytes(scan) == op254 holds on every stamp (0+0 fresh, 0+800==800 adopted, 36+900==936 bg stamp, 0+900==900 at bg dec_w0/dec_h0 beside op301 holding 36, 0+900==900 at bg nat_w0/nat_h0, 36+100==136 owned dec_w0/nat_w0, 72+64==136 chrome).

Commits on integrate/hermes-336h: RED `f70d3d4`, fix `__FIXSHA__`.
Verified (Linux): RED FAIL exit 1 (15 legs); bgbothnb PASS; multidoc-test PASS (__MULTIDOC__ PASS legs, 0 FAIL); prior family PASS (21 re-runs incl. bgbothc); v8 ALL V0; page-click/form-input/pointer PASS; citations __CITATIONS__; regression_gate --help + --self-test PASS; WPT url __WPT__ identical to batch184.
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
