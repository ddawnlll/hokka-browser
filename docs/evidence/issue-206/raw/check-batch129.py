#!/usr/bin/env python3
import json, pathlib
RAW = pathlib.Path("docs/evidence/issue-206/raw")
def norm(d):
    if isinstance(d, dict):
        return {k: norm(v) for k, v in d.items() if "duration" not in k and k != "timestamp"}
    if isinstance(d, list):
        return [norm(x) for x in d]
    return d
a = norm(json.loads((RAW/"judges-batch128-wpt.json").read_text()))
b = norm(json.loads((RAW/"judges-batch129-wpt.json").read_text()))
print("WPT129 identical to batch128 modulo duration/time:", a == b)
print("129 summary:", json.dumps(b["execution_summary"]))
# sanity on evidence logs
import glob
logs = sorted(glob.glob(str(RAW/"judges-batch129*.log")))
npass = 0; nfail = 0
for f in logs:
    t = pathlib.Path(f).read_text(errors="replace")
    npass += t.count("RESULT PASS"); nfail += t.count("RESULT FAIL")
print(f"batch129 logs={len(logs)} RESULT PASS={npass} RESULT FAIL={nfail}")
for name in ["totaldecc","v8","pageclick","forminput","pointersel","rg-help","rg-selftest","citations"]:
    f = RAW/f"judges-batch129-{name}.log"
    t = f.read_text(errors="replace") if f.exists() else "(missing)"
    lines = t.strip().splitlines()
    print(f"{name}: {lines[-1][:120] if lines else '(empty)'}")
md = (RAW/"judges-batch129-multidoc.log").read_text(errors="replace")
print("multidoc RESULT PASS legs:", md.count("RESULT PASS"), "FAILs:", md.count("RESULT FAIL"))
