#!/usr/bin/env python3
"""Compare batch161 WPT json vs batch160 (modulo duration/time keys)."""
import json, pathlib
a = json.load(open("docs/evidence/issue-206/raw/judges-batch161-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch160-wpt.json"))

def strip(d):
    if isinstance(d, dict):
        return {k: strip(v) for k, v in d.items() if k not in ("duration", "time", "timestamp", "hokka_duration_ms")}
    if isinstance(d, list):
        return [strip(x) for x in d]
    return d

sa, sb = strip(a), strip(b)
print("identical modulo duration/time:", sa == sb)
pathlib.Path("docs/evidence/issue-206/raw/cmp-batch161.log").write_text(
    "identical modulo duration/time: %s\n" % (sa == sb))
