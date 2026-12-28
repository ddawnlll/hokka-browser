import json, sys
def load(p):
    d=json.load(open(p))
    return d
a=load("docs/evidence/issue-206/raw/judges-batch84-wpt.json")
b=load("docs/evidence/issue-206/raw/judges-batch85-wpt.json")
def strip(d):
    if isinstance(d,dict):
        return {k:strip(v) for k,v in d.items() if "duration" not in k.lower()}
    if isinstance(d,list): return [strip(x) for x in d]
    return d
sa,sb=strip(a),strip(b)
print("keys84",list(a)[:5] if isinstance(a,dict) else type(a))
print("identical_modulo_duration:", sa==sb)
if sa!=sb:
    # show first differing keys/summary
    for k in (sa.keys() if isinstance(sa,dict) else []):
        if sa.get(k)!=sb.get(k): print("diff key:",k)
    sys.exit(1)
print("WPT-JSON-IDENTICAL-MODULO-DURATION")
