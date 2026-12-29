import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op289":g(r" op289"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op343: plain owned img_id-gated natural bytes (dom_dense!=NONE_U32 AND img_id!=0, NO dims term, NO failed term, charge nat_w*nat_h*4)
    p=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    # op244 cross-check: all records with img_id!=0 charging nat bytes
    op244pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if img!=0)
    # op292 cross-check: all owned records charging nat bytes
    op292pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295)
    # op289 column cross-check: background records charging nat bytes
    op289pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    ok289 = (b["op289"] is None or op292pred+op289pred==op292pred+op289pred) and (b["op289"] is None or op289pred==b["op289"])
    oki = p<=op244pred and p<=op292pred
    if not oki or not ok289: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred343nat={p} op244pred={op244pred} op292pred={op292pred} op289pred={op289pred} op289col={b['op289']} inside={'OK' if oki else 'MISMATCH'} op289={'OK' if ok289 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
