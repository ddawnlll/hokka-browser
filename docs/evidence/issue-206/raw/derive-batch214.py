#!/usr/bin/env python3
"""Batch214 figures derived from probe-batch211.log (same per-record words).
Log order per stamp: op-values line (doc0), then doc0 rec lines, then doc1
op line, then doc1 rec lines. Pair each op line with the FOLLOWING rec lines.
op336 pred = count over dom_dense==NONE && img_id!=0 && nat/dec all nonzero
(no failed term; plain background img_id+both count).
Partition: pred336 == op324 (unfailed bg id both count) + op330 (failed bg id both count).
Inside: pred336 <= op306 (background both-gated count)."""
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
               "op306": g(r"op306"),
               "op324": g(r"op324"),
               "op330": g(r"op330x"),
               "recs": []}
        blocks.append(cur)
        continue
    m = re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)", ln)
    if m and cur is not None:
        cur["recs"].append(tuple(int(x) for x in m.groups()))
bad = 0
for b in blocks:
    p = sum(1 for _i, img, nw, nh, dw, dh, failed, dom in b["recs"]
            if dom == 4294967295 and img != 0 and nw and nh and dw and dh)
    okp = p == b["op324"] + b["op330"]
    oki = p <= b["op306"]
    if not (okp and oki):
        bad += 1
    print(f"{b['stamp']} doc{b['doc']}: pred336={p} op324={b['op324']} op330={b['op330']} op306={b['op306']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
