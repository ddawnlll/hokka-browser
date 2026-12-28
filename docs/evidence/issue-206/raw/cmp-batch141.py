import json
a=json.load(open("docs/evidence/issue-206/raw/judges-batch140-wpt.json"))
b=json.load(open("docs/evidence/issue-206/raw/judges-batch141-wpt.json"))
def strip(d):
    if isinstance(d,dict): return {k:strip(v) for k,v in d.items() if k not in ("duration_ms","duration","elapsed","timestamp","time_ms","hokka_duration_ms")}
    if isinstance(d,list): return [strip(x) for x in d]
    return d
sa,sb=strip(a),strip(b)
print("IDENTICAL modulo duration/time keys:", sa==sb)
if sa!=sb:
    print("batch140 summary", a.get("execution_summary"), a.get("totals"))
    print("batch141 summary", b.get("execution_summary"), b.get("totals"))
