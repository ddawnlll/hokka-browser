import json, sys
pa = "docs/evidence/issue-206/raw/judges-batch105-wpt.json"
pb = "docs/evidence/issue-206/raw/judges-batch106-wpt.json"
a = json.load(open(pa)); b = json.load(open(pb))
def walk(x):
    if isinstance(x, dict):
        return {k: walk(v) for k, v in x.items() if "dur" not in k.lower()}
    if isinstance(x, list):
        return [walk(v) for v in x]
    return x
print("WPT-JSON-IDENTICAL-MODULO-DURATION:", walk(a) == walk(b))
# summary counts if present
def find_totals(d, path=""):
    if isinstance(d, dict):
        for k, v in d.items():
            if k.lower() in ("passed", "failed", "total", "crashed", "timed_out", "timeout") and isinstance(v, (int, float)):
                print(path + "/" + k, "=", v)
            elif isinstance(v, (dict, list)):
                find_totals(v, path + "/" + str(k))
    elif isinstance(d, list):
        pass
print("--- batch106 totals ---")
find_totals(b)
