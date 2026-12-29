#!/usr/bin/env python3
"""Batch189 completion comment for #206 (posted after fix commit + verify)."""
import json, os, urllib.request

body = ("Batch 189 (#206): op 311 — owned both-gated decoded bytes resolve in named document.\n\n"
        "New numeric op 311 on `hokka_doc_state_op` sums dec_w*dec_h*4 over records with `dom_dense != NONE_U32` at both dims (nat_w/nat_h and dec_w/dec_h nonzero, NO failed/img_id terms) — the both-gated decoded-bytes twin of op 255 on the owned gate, exactly as op 308 twins op 255 on the ownerless gate and this sum twins op 310 on the charge. Partition op311 + op308 == op255 holds on every stamp (0+0 fresh, 160+0==160 adopted, 244+0==244 owned failed, 244+24==268 bg stamp, 244+0==244 at bg dec_w0/dec_h0/nat_w0/nat_h0 beside op308 falling, 84+24==108 owned dec_w0/dec_h0/nat_w0/nat_h0 beside op309 falling/op299 holding 244, 48+8==56 chrome). The both-gated family (count/natural/decoded × owned/ownerless/total) is now complete.\n\n"
        "Commits on integrate/hermes-336h: RED `7577027`, fix `{FIXSHA}`.\n"
        "Verified (Linux): RED FAIL exit 1 (21 legs); ownbothdb PASS; multidoc-test PASS ({LEGS} PASS legs, 0 FAIL); prior family PASS (25 re-runs incl. ownbothnb, bgbothdb); v8 ALL V0; page-click/form-input/pointer PASS; citations {CIT} verified; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch188.\n"
        "Evidence: docs/evidence/issue-206/raw/judges-batch189*.log.\n"
        "#206 stays OPEN. Not pushed to main.")

def main(fixsha, legs, cit):
    tok = os.environ.get("GH_TOKEN", "")
    if not tok:
        print("no GH_TOKEN"); return
    b = body.replace("{FIXSHA}", fixsha).replace("{LEGS}", legs).replace("{CIT}", cit)
    req = urllib.request.Request(
        "https://api.github.com/repos/ddawnlll/hokka-browser/issues/206/comments",
        data=json.dumps({"body": b}).encode(),
        headers={"Authorization": f"Bearer {tok}",
                 "Accept": "application/vnd.github+json",
                 "Content-Type": "application/json"}, method="POST")
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            d = json.loads(r.read())
            print("comment id", d.get("id"), d.get("html_url"))
    except Exception as e:
        print("COMMENT ERR", type(e).__name__, str(e)[:200])

if __name__ == "__main__":
    import sys
    main(sys.argv[1], sys.argv[2], sys.argv[3])
