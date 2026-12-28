#!/usr/bin/env python3
"""Find first differing keys between batch145/146 WPT jsons (modulo time)."""
import json
a = json.load(open("docs/evidence/issue-206/raw/judges-batch145-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch146-wpt.json"))
def strip(d):
    if isinstance(d, dict):
        return {k: strip(v) for k, v in d.items() if k not in ("duration", "time", "timestamp", "hokka_duration_ms")}
    if isinstance(d, list):
        return [strip(x) for x in d]
    return d
sa, sb = strip(a), strip(b)
def diff(x, y, path=""):
    if type(x) != type(y):
        print(path, "type", repr(x)[:120], "!=", repr(y)[:120]); return
    if isinstance(x, dict):
        for k in sorted(set(x) | set(y)):
            if k not in x: print(path + "/" + k, "only-B:", repr(y[k])[:200])
            elif k not in y: print(path + "/" + k, "only-A:", repr(x[k])[:200])
            elif x[k] != y[k]: diff(x[k], y[k], path + "/" + k)
    elif isinstance(x, list):
        if len(x) != len(y): print(path, "len", len(x), len(y)); return
        for i, (u, v) in enumerate(zip(x, y)):
            if u != v: diff(u, v, f"{path}[{i}]")
    else:
        if x != y: print(path, repr(x)[:200], "!=", repr(y)[:200])
diff(sa, sb)
print("done")
