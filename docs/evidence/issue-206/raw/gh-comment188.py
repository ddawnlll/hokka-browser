#!/usr/bin/env python3
"""Batch188 completion comment for #206 (posted after fix commit + verify)."""
import json, os, urllib.request

body = ("Batch 188 (#206): op 310 — owned both-gated natural bytes resolve in named document.\n\n"
        "New numeric op 310 on `hokka_doc_state_op` sums nat_w*nat_h*4 over records with `dom_dense != NONE_U32` at both dims (nat_w/nat_h and dec_w/dec_h nonzero, NO failed/img_id terms) — the both-gated natural-bytes twin of op 254 on the owned gate, exactly as op 307 twins op 254 on the ownerless gate and this sum twins op 309 on the charge. Partition op310 + op307 == op254 holds on every stamp (0+0 fresh, 800+0==800 adopted, 900+0==900 owned failed, 900+36==936 bg stamp, 900+0==900 at bg dec_w0/dec_h0/nat_w0/nat_h0 beside op307 falling, 100+36==136 owned dec_w0/dec_h0/nat_w0/nat_h0 beside op304 holding 900, 64+72==136 chrome).\n\n"
        "Commits on integrate/hermes-336h: RED `727e12e`, fix `{FIXSHA}`.\n"
        "Verified (Linux): RED FAIL exit 1 (21 legs); ownbothnb PASS; multidoc-test PASS ({LEGS} PASS legs, 0 FAIL); prior family PASS (24 re-runs incl. ownbothc, bgbothnb); v8 ALL V0; page-click/form-input/pointer PASS; citations {CIT} verified; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch187.\n"
        "Evidence: docs/evidence/issue-206/raw/judges-batch188*.log.\n"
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
