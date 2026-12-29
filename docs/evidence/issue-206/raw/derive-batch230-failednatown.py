import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op292":g(r" op292"),"op334":g(r" op334"),"op316":g(r" op316"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op352: FAILED owned img_id-gated NATURAL BYTES (dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0, charge nat_w*nat_h*4, NO dims term)
    p=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0)
    # op343 cross-check: plain owned img_id-gated natural bytes
    op343pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    # unfailed complement scan (for partition op343 == unfailed + op352)
    opU=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed==0)
    # op292 cross-check: all owned natural bytes
    op292pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295)
    # op334 cross-check: failed owned img_id+both-gated natural bytes (dims gate)
    op334pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    # op316 cross-check: failed owned both-gated natural bytes (no img_id gate)
    op316pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok292 = (b["op292"] is None or op292pred==b["op292"])
    ok334 = (b["op334"] is None or op334pred==b["op334"])
    ok316 = (b["op316"] is None or op316pred==b["op316"])
    oki = p<=op343pred and opU+p==op343pred and p<=op292pred and p>=op334pred
    if not oki or not ok292 or not ok334 or not ok316: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred352fnat={p} op343pred={op343pred} unfailedpred={opU} op292pred={op292pred} op292col={b['op292']} op334pred={op334pred} op334col={b['op334']} op316pred={op316pred} op316col={b['op316']} inside/part={'OK' if oki else 'MISMATCH'} op292={'OK' if ok292 else 'MISMATCH'} op334={'OK' if ok334 else 'MISMATCH'} op316={'OK' if ok316 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
