import pathlib, re
ROOT = pathlib.Path.cwd()
log = (ROOT/"docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op291":g(r" op291"),"op333":g(r" op333x"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op354: UNFAILED owned img_id-gated COUNT (dom_dense!=NONE AND img_id!=0 AND failed==0, charge 1, NO dims)
    p=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed==0)
    op342=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    op351=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0)
    op291pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295)
    op327pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed==0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    op333pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok = (p+op351==op342 and p<=op342 and p<=op291pred and p>=op327pred)
    ok291 = (b["op291"] is None or op291pred==b["op291"])
    if not ok or not ok291: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred354={p} op342pred={op342} op351pred={op351} part={'OK' if p+op351==op342 else 'MISMATCH'} op291pred={op291pred} op291col={b['op291']} op327pred={op327pred} op333pred={op333pred}")
print(f"rows={len(blocks)} bad={bad}")
# values along judge stamp sequence are same fixture sequence; distinct pred354 values:
import collections
print(collections.Counter(sum(1 for _i,img,nw,nh,dw,dh,f,dom in b["recs"] if dom!=4294967295 and img!=0 and f==0) for b in blocks))
