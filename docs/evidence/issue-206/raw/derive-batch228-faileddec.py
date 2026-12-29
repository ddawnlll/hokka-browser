import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op290":g(r" op290"),"op332":g(r" op332"),"op314":g(r" op314"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op350: FAILED background img_id-gated DECODED BYTES (dom_dense==NONE_U32 AND img_id!=0 AND failed!=0, charge dec_w*dec_h*4, NO nat term)
    p=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0)
    # op347 cross-check: plain background img_id-gated decoded bytes
    op347pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # unfailed complement scan (for partition op347 == unfailed + op350)
    opU=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed==0)
    # op290 cross-check: all background decoded bytes
    op290pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op332 cross-check: failed background img_id+both-gated decoded bytes (dims gate -- same values as op350 when nat nonzero)
    op332pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok290 = (b["op290"] is None or op290pred==b["op290"])
    ok332 = (b["op332"] is None or op332pred==b["op332"]) if "op332" in b else True
    oki = p<=op347pred and opU+p==op347pred and p<=op290pred and p>=op332pred
    if not oki or not ok290 or not ok332: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred350fdec={p} op347pred={op347pred} unfailedpred={opU} op290pred={op290pred} op290col={b['op290']} op332pred={op332pred} op332col={b.get('op332')} inside/part={'OK' if oki else 'MISMATCH'} op290={'OK' if ok290 else 'MISMATCH'} op332={'OK' if ok332 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
