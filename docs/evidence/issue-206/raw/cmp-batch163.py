import json
def load(p):
    d=json.load(open(p)); return {(s["subtest"],s.get("status")) for s in d["suites"][0].get("failure_samples",[])}, d["execution_summary"]
a,_=load("docs/evidence/issue-206/raw/judges-batch162-wpt.json"); b,s=load("docs/evidence/issue-206/raw/judges-batch163-wpt.json")
print("batch162 failures:",sorted(a)); print("batch163 failures:",sorted(b)); print("identical modulo duration:",a==b); print(s)
