import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op329":g(r" op329"),"op311":g(r" op311"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    p=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and nw and nh and dw and dh)
    op311pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and nw and nh and dw and dh)
    op335pred = p - (b["op329"] or 0)
    okp = (b["op329"] is None or p==b["op329"]+op335pred)
    oki = p<=op311pred
    ok311 = (b["op311"] is None or op311pred==b["op311"])
    if okp is False or not oki or not ok311: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred341dec={p} op329={b['op329']} op335pred={op335pred} op311pred={op311pred} op311col={b['op311']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'} op311={'OK' if ok311 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
