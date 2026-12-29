import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op326":g(r"op326"),"op332":g(r"op332"),"op326b":g(r"op326"),"recs":[]}; blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    p=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0 and nw and nh and dw and dh)
    op308=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and nw and nh and dw and dh)
    okp = (b["op326"] is None or p==b["op326"]+b["op332"]) if b["op332"] is not None else None
    oki = p<=op308
    if okp is False or not oki: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred338dec={p} op326={b['op326']} op332={b['op332']} op308={op308} part={'OK' if okp else 'MISMATCH/None'} inside={'OK' if oki else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
# also print probe doc lines sample to know columns
print([l for l in log if l.startswith("  doc")][:3])
