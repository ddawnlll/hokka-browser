#!/usr/bin/env python3
"""Compare batch143 WPT url JSON vs batch142, modulo duration/time keys."""
import json, sys
a = json.load(open("docs/evidence/issue-206/raw/judges-batch142-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch143-wpt.json"))
def strip(d):
    if isinstance(d, dict):
        return {k: strip(v) for k, v in d.items() if k not in ("duration_ms", "duration", "elapsed", "timestamp", "time_ms", "hokka_duration_ms")}
    if isinstance(d, list):
        return [strip(x) for x in d]
    return d
sa, sb = strip(a), strip(b)
if sa == sb:
    print("IDENTICAL modulo duration/time keys")
    sys.exit(0)
print("DIFFER")
for k in sorted(set(sa) | set(sb)):
    if sa.get(k) != sb.get(k):
        print("key differs:", k)
        print("142:", json.dumps(sa.get(k))[:600])
        print("143:", json.dumps(sb.get(k))[:600])
sys.exit(1)
