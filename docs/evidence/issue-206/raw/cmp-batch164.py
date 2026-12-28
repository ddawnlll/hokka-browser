import json


def load(p):
    d = json.load(open(p))
    fails = {(s["subtest"], s.get("status")) for s in d["suites"][0].get("failure_samples", [])}
    return fails, d["execution_summary"]


a, _ = load("docs/evidence/issue-206/raw/judges-batch163-wpt.json")
b, s = load("docs/evidence/issue-206/raw/judges-batch164-wpt.json")
print("batch163 failures:", sorted(a))
print("batch164 failures:", sorted(b))
print("identical modulo duration:", a == b)
print(s)
