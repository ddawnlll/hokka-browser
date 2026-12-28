import json, sys
pa = "docs/evidence/issue-206/raw/judges-batch107-wpt.json"
pb = "docs/evidence/issue-206/raw/judges-batch108-wpt.json"
a = json.load(open(pa)); b = json.load(open(pb))
def walk(x):
    if isinstance(x, dict):
        return {k: walk(v) for k, v in x.items() if "dur" not in k.lower()}
    if isinstance(x, list):
        return [walk(v) for v in x]
    return x
print("WPT-JSON-IDENTICAL-MODULO-DURATION:", walk(a) == walk(b))
