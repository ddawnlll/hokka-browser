#!/usr/bin/env python3
"""Batch213 figures derived from probe-batch211.log (same per-record words).
Log order per stamp: op-values line (doc0), then doc0 rec lines, then doc1
op line, then doc1 rec lines. Pair each op line with the FOLLOWING rec lines.
op335 pred = sum dec_w*dec_h*4 over failed!=0 && dom_dense!=NONE && img_id!=0
&& nat/dec all nonzero (decoded twin of op334 batch212 on the charge).
Partition: pred335 + op332 == op229. Inside: <= op317."""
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
        cur = {"stamp": stamp, "doc": int(m.group(1)),
               "op332": int(re.search(r"op332=(\d+)", ln).group(1)),
               "op229": int(re.search(r"op229=(\d+)", ln).group(1)),
               "op317": int(re.search(r"op317=(\d+)", ln).group(1)),
               "recs": []}
        blocks.append(cur)
        continue
    m = re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)", ln)
    if m and cur is not None:
        cur["recs"].append(tuple(int(x) for x in m.groups()))
bad = 0
for b in blocks:
    p = sum(dw * dh * 4 for _i, img, nw, nh, dw, dh, failed, dom in b["recs"]
            if failed != 0 and dom != 4294967295 and img != 0 and nw and nh and dw and dh)
    okp = p + b["op332"] == b["op229"]
    oki = p <= b["op317"]
    if not (okp and oki):
        bad += 1
    print(f"{b['stamp']} doc{b['doc']}: pred335={p} op332={b['op332']} op229={b['op229']} op317={b['op317']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
