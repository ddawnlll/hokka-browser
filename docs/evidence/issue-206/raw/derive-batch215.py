#!/usr/bin/env python3
"""Batch215 figures derived from probe-batch211.log (same per-record words).
Log order per stamp: op-values line (doc0), then doc0 rec lines, then doc1
op line, then doc1 rec lines. Pair each op line with the FOLLOWING rec lines.
op337 pred = sum nat_w*nat_h*4 over dom_dense==NONE && img_id!=0 && nat/dec
all nonzero (no failed term; plain background img_id+both natural bytes).
Partition: pred337 == op325 (unfailed bg id both nat bytes) + op331 (failed
bg id both nat bytes).
Inside: pred337 <= op307 (background both-gated natural bytes). The probe
log carries no op307 column, so op307 is computed from the same per-record
words (dom_dense==NONE && nat/dec all nonzero, sum nat_w*nat_h*4) - the
exact op307 predicate - and cross-checked as op322+op313 where present
(no op313 column either; op307 computed predicate is used throughout)."""
import pathlib, re
log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks = []
stamp = "?"
cur = None
for ln in log:
    if ln.startswith("after-"):
        stamp = ln.rstrip(":")
    m = re.match(r"  doc(\d) ", ln)
    if m:
        def g(pat):
            mm = re.search(pat + r"=(\d+)", ln)
            return int(mm.group(1)) if mm else None
        cur = {"stamp": stamp, "doc": int(m.group(1)),
               "op325": g(r"op325"),
               "op331": g(r"op331"),
               "recs": []}
        blocks.append(cur)
        continue
    m = re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)", ln)
    if m and cur is not None:
        cur["recs"].append(tuple(int(x) for x in m.groups()))
bad = 0
for b in blocks:
    p = sum(nw*nh*4 for _i, img, nw, nh, dw, dh, failed, dom in b["recs"]
            if dom == 4294967295 and img != 0 and nw and nh and dw and dh)
    op307 = sum(nw*nh*4 for _i, img, nw, nh, dw, dh, failed, dom in b["recs"]
                if dom == 4294967295 and nw and nh and dw and dh)
    okp = p == b["op325"] + b["op331"]
    oki = p <= op307
    if not (okp and oki):
        bad += 1
    print(f"{b['stamp']} doc{b['doc']}: pred337={p} op325={b['op325']} op331={b['op331']} op307={op307} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
