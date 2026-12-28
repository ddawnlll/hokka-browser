import json

def load(p):
    with open(p) as f:
        return json.load(f)

base = load('docs/evidence/issue-206/raw/judges-batch100-wpt.json')
cand = load('docs/evidence/issue-206/raw/judges-batch101-wpt.json')

def strip_durations(x):
    if isinstance(x, dict):
        return {k: strip_durations(v) for k, v in x.items() if 'duration' not in k}
    if isinstance(x, list):
        return [strip_durations(v) for v in x]
    return x

same = strip_durations(base) == strip_durations(cand)
print('identical modulo duration keys:', same)
if not same:
    import difflib
    a = json.dumps(strip_durations(base), indent=1, sort_keys=True).splitlines()
    b = json.dumps(strip_durations(cand), indent=1, sort_keys=True).splitlines()
    print('\n'.join(list(difflib.unified_diff(a, b, 'batch100', 'batch101'))[:40]))
