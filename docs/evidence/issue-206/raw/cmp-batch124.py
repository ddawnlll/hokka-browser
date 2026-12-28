import json
a = json.load(open('docs/evidence/issue-206/raw/judges-batch123-wpt.json'))
b = json.load(open('docs/evidence/issue-206/raw/judges-batch124-wpt.json'))
def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if 'duration' not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x
print("identical modulo duration keys:", strip(a) == strip(b))
