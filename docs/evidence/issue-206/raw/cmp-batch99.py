import json, sys
paths = [
    "/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch98-wpt.json",
    "/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch99-wpt.json",
]
def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if "duration" not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x
d98 = strip(json.load(open(paths[0])))
d99 = strip(json.load(open(paths[1])))
same = d98 == d99
print("WPT JSON identical modulo duration keys:", same)
if not same:
    for k in set(d98) | set(d99):
        if d98.get(k) != d99.get(k):
            print(" differs at key:", k)
sys.exit(0 if same else 1)
