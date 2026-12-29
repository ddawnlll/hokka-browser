#!/usr/bin/env python3
"""Batch167 WPT batch165->166->167 count comparison (url suite)."""
import json, sys
paths = ["docs/evidence/issue-206/raw/judges-batch165-wpt.json",
         "docs/evidence/issue-206/raw/judges-batch166-wpt.json",
         "docs/evidence/issue-206/raw/judges-batch167-wpt.json"]
counts = []
for p in paths:
    try:
        d = json.load(open(p)); s = d["execution_summary"]
        counts.append((s["passed"], s["failed"], s["crashed"], s["timed_out"]))
    except Exception as e:
        counts.append(("ERR", str(e)[:60], "", ""))
for p, c in zip(paths, counts):
    print(p, "passed/failed/crashed/timed_out =", c)
print("identical-minus-duration:", counts[1][0] == counts[2][0] and counts[1][1] == counts[2][1])
sys.exit(0 if counts[1][:2] == counts[2][:2] else 1)
