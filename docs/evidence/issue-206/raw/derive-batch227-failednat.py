import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op289":g(r" op289"),"op325":g(r" op325"),"op331":g(r" op331"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op349: FAILED background img_id-gated NATURAL BYTES (dom_dense==NONE_U32 AND img_id!=0 AND failed!=0, charge nat_w*nat_h*4, NO dims term)
    p=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0)
    # op346 cross-check: plain background img_id-gated natural bytes
    op346pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # unfailed complement scan (for partition op346 == unfailed + op349)
    opU=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed==0)
    # op289 cross-check: all background natural bytes
    op289pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op331 cross-check: failed background img_id+both-gated natural bytes (dims gate)
    op331pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok289 = (b["op289"] is None or op289pred==b["op289"])
    ok331 = (b["op331"] is None or op331pred==b["op331"])
    oki = p<=op346pred and opU+p==op346pred and p<=op289pred and p>=op331pred
    if not oki or not ok289 or not ok331: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred349fnat={p} op346pred={op346pred} unfailedpred={opU} op289pred={op289pred} op289col={b['op289']} op331pred={op331pred} op331col={b['op331']} inside/part={'OK' if oki else 'MISMATCH'} op289={'OK' if ok289 else 'MISMATCH'} op331={'OK' if ok331 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
