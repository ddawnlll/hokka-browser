import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op290":g(r" op290"),"recs":[]}
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op347: plain background img_id-gated decoded bytes (dom_dense==NONE_U32 AND img_id!=0, NO dims term, NO failed term, charge dec_w*dec_h*4)
    p=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295 and img!=0)
    # op245 cross-check: all records with img_id!=0 charging decoded bytes
    op245pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if img!=0)
    # op290 cross-check: all background records charging decoded bytes (column-checked)
    op290pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom==4294967295)
    # op344 cross-check: owned img_id-gated decoded bytes (complement inside op245)
    op344pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    ok290 = (b["op290"] is None or op290pred==b["op290"])
    oki = p<=op245pred and p<=op290pred and p+op344pred==op245pred
    if not oki or not ok290: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred347dec={p} op245pred={op245pred} op290pred={op290pred} op290col={b['op290']} op344pred={op344pred} inside/part={'OK' if oki else 'MISMATCH'} op290={'OK' if ok290 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
