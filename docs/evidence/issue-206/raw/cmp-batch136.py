#!/usr/bin/env python3
import json, sys
a=json.load(open("docs/evidence/issue-206/raw/judges-batch135-wpt.json"))
b=json.load(open("docs/evidence/issue-206/raw/judges-batch136-wpt.json"))
def strip(d):
    if isinstance(d,dict):
        return {k:strip(v) for k,v in d.items() if ("duration" not in k and "time" not in k.lower())}
    if isinstance(d,list): return [strip(x) for x in d]
    return d
sa,sb=strip(a),strip(b)
print("batch135 summary", a.get("execution_summary"))
print("batch136 summary", b.get("execution_summary"))
print("IDENTICAL modulo duration/time keys:", sa==sb)
if sa!=sb:
    # show first differing top keys
    for k in sa:
        if sa.get(k)!=sb.get(k): print("DIFF key",k)
    sys.exit(1)
print("WPT130 cmp PASS")
