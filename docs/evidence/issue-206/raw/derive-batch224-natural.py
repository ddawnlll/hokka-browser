import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op289":g(r" op289"),"op254":g(r" op254"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op346: plain background img_id-gated natural bytes (dom_dense==NONE_U32 AND img_id!=0, NO dims term, NO failed term, charge nat_w*nat_h*4)
    p=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # op244 cross-check: all records with img_id!=0 charging natural bytes
    op244pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if img!=0)
    # op289 cross-check: all background records charging natural bytes
    op289pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op343 cross-check: owned img_id-gated natural bytes (complement inside op244)
    op343pred=sum(nw*nh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    # op254 column cross-check: total both-gated natural bytes is NOT op244 (needs both-dims gate); skip equality, only report
    ok289 = (b["op289"] is None or op289pred==b["op289"])
    oki = p<=op244pred and p<=op289pred and p+op343pred==op244pred
    if not oki or not ok289: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred346nat={p} op244pred={op244pred} op289pred={op289pred} op289col={b['op289']} op343pred={op343pred} inside/part={'OK' if oki else 'MISMATCH'} op289={'OK' if ok289 else 'MISMATCH'} op254col={b['op254']}")
print(f"rows={len(blocks)} bad={bad}")
