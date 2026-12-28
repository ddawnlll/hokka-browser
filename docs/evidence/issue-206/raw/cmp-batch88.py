import json, sys
a = json.load(open("docs/evidence/issue-206/raw/judges-batch87-wpt.json"))
b = json.load(open("docs/evidence/issue-206/raw/judges-batch88-wpt.json"))

def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if "duration" not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x

sa, sb = strip(a), strip(b)
print("identical modulo duration keys:", sa == sb)
if sa != sb:
    print("keys87:", sorted(sa.keys()) if isinstance(sa, dict) else type(sa))
    print("keys88:", sorted(sb.keys()) if isinstance(sb, dict) else type(sb))
    sys.exit(1)
print("PASS")
