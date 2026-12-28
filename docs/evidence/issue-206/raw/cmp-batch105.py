import json, sys
a = json.load(open("docs/evidence/issue-206/raw/judges-batch104-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch105-wpt.json"))

def walk(x):
    if isinstance(x, dict):
        return {k: walk(v) for k, v in x.items() if "dur" not in k.lower()}
    if isinstance(x, list):
        return [walk(v) for v in x]
    return x

print("WPT-JSON-IDENTICAL-MODULO-DURATION:", walk(a) == walk(b))
