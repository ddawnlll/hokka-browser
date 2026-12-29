import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op291":g(r" op291"),"op243x":g(r" op243"),"op333":g(r" op333"),"op309":g(r" op309"),"op227":g(r" op227"),"op315":g(r" op315"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op351: FAILED OWNED img_id-gated COUNT (dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0, NO dims term)
    p=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0)
    # op342 cross-check computed: plain owned img_id-gated count
    op342pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    opUpred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed==0)
    # op291 cross-check: all owned count (nogate)
    op291pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295)
    # op333 cross-check: failed owned img_id+both count (dims gate)
    op333pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    # op243 computed: total img_id count
    op243pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if img!=0)
    ok291 = (b["op291"] is None or op291pred==b["op291"])
    ok333 = (b["op333"] is None or op333pred==b["op333"])
    oki = p<=op342pred and opUpred+p==op342pred and p<=op291pred and p>=op333pred
    if not oki or not ok291 or not ok333: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred351fowncnt={p} op342pred={op342pred} unfailedpred={opUpred} op291pred={op291pred} op291col={b['op291']} op333pred={op333pred} op333col={b.get('op333')} op243pred={op243pred} inside/part={'OK' if oki else 'MISMATCH'} op291={'OK' if ok291 else 'MISMATCH'} op333={'OK' if ok333 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
