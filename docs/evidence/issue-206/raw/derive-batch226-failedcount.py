import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op288":g(r" op288"),"op312":g(r" op312"),"op330":g(r" op330x"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op348: FAILED background img_id-gated count (dom_dense==NONE_U32 AND img_id!=0 AND failed!=0, NO dims term)
    p=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0)
    # op345 cross-check: plain background img_id-gated count (no failed term)
    op345pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # unfailed complement scan (for partition op345 == unfailed + op348)
    opU=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed==0)
    # op288 cross-check: all background records
    op288pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op330x cross-check: failed background img_id+both-gated count (dims gate)
    op330pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok288 = (b["op288"] is None or op288pred==b["op288"])
    ok330 = (b["op330"] is None or op330pred==b["op330"])
    oki = p<=op345pred and opU+p==op345pred and p<=op288pred and p>=op330pred
    if not oki or not ok288 or not ok330: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred348fcnt={p} op345pred={op345pred} unfailedpred={opU} op288pred={op288pred} op288col={b['op288']} op330pred={op330pred} op330col={b['op330']} inside/part={'OK' if oki else 'MISMATCH'} op288={'OK' if ok288 else 'MISMATCH'} op330={'OK' if ok330 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
