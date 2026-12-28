import json, sys
a="/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch99-wpt.json"
b="/home/quant/src/hokka-336h/docs/evidence/issue-206/raw/judges-batch100-wpt.json"
def strip(x):
    if isinstance(x, dict):
        return {k: strip(v) for k, v in x.items() if "duration" not in k.lower()}
    if isinstance(x, list):
        return [strip(v) for v in x]
    return x
da = strip(json.load(open(a)))
db = strip(json.load(open(b)))
same = da == db
print("WPT JSON identical modulo duration keys:", same)
if not same:
    for k in sorted(set(da) | set(db)):
        if da.get(k) != db.get(k):
            print(" differs at key:", k)
    # deeper diff hint
    def diff(x,y,path=""):
        if isinstance(x,dict) and isinstance(y,dict):
            for k in sorted(set(x)|set(y)):
                if x.get(k)!=y.get(k): diff(x.get(k),y.get(k),path+"/"+str(k))
        elif isinstance(x,list) and isinstance(y,list):
            if len(x)!=len(y): print("len diff",path,len(x),len(y))
            for i,(u,v) in enumerate(zip(x,y)):
                if u!=v: diff(u,v,path+f"[{i}]")
        else:
            print("diff",path,repr(x)[:200],"vs",repr(y)[:200])
    diff(da,db)
sys.exit(0 if same else 1)
