import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks=[]; stamp="?"; cur=None
for ln in log:
    if ln.startswith("after-"): stamp=ln.rstrip(":")
    m=re.match(r"  doc(\d) ",ln)
    if m:
        def g(pat, ln=ln):
            mm=re.search(pat+r"=(\d+)",ln); return int(mm.group(1)) if mm else None
        cur={"stamp":stamp,"doc":int(m.group(1)),"op293":g(r" op311"),"op317":g(r" op317"),"op335":g(r" op335"),"recs":[]}
        # probe columns: op311=owned decoded plain (all owned), op317=failed owned both-gated decoded, op335 not in probe (computed)
        blocks.append(cur); continue
    m=re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)",ln)
    if m and cur is not None: cur["recs"].append(tuple(int(x) for x in m.groups()))
bad=0
for b in blocks:
    # op353: FAILED owned img_id-gated DECODED BYTES (dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0, charge dec_w*dec_h*4, NO nat term and NO dims gate)
    p=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0)
    # op344 cross-check: plain owned img_id-gated decoded bytes
    op344pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0)
    opU=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed==0)
    # op293(=probe op311) cross-check: all owned decoded bytes
    op293pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295)
    # op335 cross-check: failed owned img_id+both-gated decoded bytes (dims gate)
    op335pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and img!=0 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    # op317 cross-check: failed owned both-gated decoded bytes (no img_id gate)
    op317pred=sum(dw*dh*4 for _i,img,nw,nh,dw,dh,failed,dom in b["recs"] if dom!=4294967295 and failed!=0 and nw!=0 and nh!=0 and dw!=0 and dh!=0)
    ok293 = (b["op293"] is None or op293pred==b["op293"])
    ok317 = (b["op317"] is None or op317pred==b["op317"])
    oki = p<=op344pred and opU+p==op344pred and p<=op293pred and p>=op335pred
    if not oki or not ok293 or not ok317: bad+=1
    print(f"{b['stamp']} doc{b['doc']}: pred353fdec={p} op344pred={op344pred} unfailedpred={opU} op293pred={op293pred} op311col={b['op293']} op335pred={op335pred} op317pred={op317pred} op317col={b['op317']} inside/part={'OK' if oki else 'MISMATCH'} op293={'OK' if ok293 else 'MISMATCH'} op317={'OK' if ok317 else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
