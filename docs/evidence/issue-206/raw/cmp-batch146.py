#!/usr/bin/env python3
"""Compare batch146 WPT json vs batch145 (modulo duration/time keys)."""
import json, pathlib
a = json.load(open("docs/evidence/issue-206/raw/judges-batch145-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch146-wpt.json"))

def strip(d):
    if isinstance(d, dict):
        return {k: strip(v) for k, v in d.items() if k not in ("duration", "time", "timestamp", "hokka_duration_ms")}
    if isinstance(d, list):
        return [strip(x) for x in d]
    return d

sa, sb = strip(a), strip(b)
print("identical modulo duration/time:", sa == sb)
if sa != sb:
    print("keys a:", list(a)[:10] if isinstance(a, dict) else type(a))
pathlib.Path("docs/evidence/issue-206/raw/cmp-batch146.log").write_text(
    "identical modulo duration/time: %s\n" % (sa == sb))
