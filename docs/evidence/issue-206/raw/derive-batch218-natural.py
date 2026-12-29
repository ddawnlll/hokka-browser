import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op328":g(r" op328"),"op310":g(r" op310"),"op334":None,"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    p=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and nw and nh and dw and dh)
    op310pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and nw and nh and dw and dh)
    # op334 derived: failed owned nat bytes = failed-owned slice of p, i.e. p - op328
    op334pred = p - (b["op328"] or 0)
    okp = (b["op328"] is None or p==b["op328"]+op334pred)
    oki = p<=op310pred
    ok310 = (b["op310"] is None or op310pred==b["op310"])
    if okp is False or not oki or not ok310: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred340nat={p} op328={b['op328']} op334pred={op334pred} op310pred={op310pred} op310col={b['op310']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'} op310={'OK' if ok310 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
