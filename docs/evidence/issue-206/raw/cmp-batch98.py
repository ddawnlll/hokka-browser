import json, sys
a = {"/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch97-wpt.json": None,
     "/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch98-wpt.json": None}
def load(p):
    d = json.load(open(p))
    return d
d97 = load(list(a)[0]); d98 = load(list(a)[1])
def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if "duration" not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x
same = strip(d97) == strip(d98)
print("WPT JSON identical modulo duration keys:", same)
if not same:
    # show top-level diff keys
    for k in set(d97) | set(d98):
        if strip(d97.get(k)) != strip(d98.get(k)):
            print(" differs at key:", k)
sys.exit(0 if same else 1)
