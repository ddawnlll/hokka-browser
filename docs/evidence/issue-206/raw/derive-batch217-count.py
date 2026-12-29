import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op327":g(r"op327"),"op333":g(r"op333"),"op309":g(r" op309"),"op273":g(r" op273"),"op276":g(r" op276"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    p=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and nw and nh and dw and dh)
    op309pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and nw and nh and dw and dh)
    okp = (b["op327"] is None or b["op333"] is None or p==b["op327"]+b["op333"])
    oki = p<=op309pred
    # cross-check probe's own op309 column where present
    ok309 = (b["op309"] is None or op309pred==b["op309"])
    if okp is False or not oki or not ok309: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred339cnt={p} op327={b['op327']} op333={b['op333']} op309pred={op309pred} op309col={b['op309']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'} op309={'OK' if ok309 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
