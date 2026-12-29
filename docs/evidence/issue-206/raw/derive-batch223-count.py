import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op243":g(r" op243"),"op288":g(r" op288"),"op336":g(r" op336"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op345: plain background img_id-gated count (dom_dense==NONE_U32 AND img_id!=0, NO dims term, NO failed term)
    p=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # op243 cross-check: all records with img_id!=0
    op243pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if img!=0)
    # op288 cross-check: all background records
    op288pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op342 cross-check: owned img_id-gated count (complement inside op243)
    op342pred=sum(1 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    ok243 = (b["op243"] is None or op243pred==b["op243"])
    ok288 = (b["op288"] is None or op288pred==b["op288"])
    oki = p<=op243pred and p<=op288pred and p+op342pred==op243pred
    if not oki or not ok243 or not ok288: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred345cnt={p} op243pred={op243pred} op243col={b['op243']} op288pred={op288pred} op288col={b['op288']} op342pred={op342pred} inside/part={'OK' if oki else 'MISMATCH'} op243={'OK' if ok243 else 'MISMATCH'} op288={'OK' if ok288 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
