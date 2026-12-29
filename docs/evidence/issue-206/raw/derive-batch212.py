#!/usr/bin/env python3
"""Batch212 figures derived from probe-batch211.log.

Log order per stamp: op values line (doc0), then doc0 rec lines, then doc1
op line, then doc1 rec lines. Pair each op line with the FOLLOWING rec lines.
op334 pred = sum nat_w*nat_h*4 over failed!=0 && dom_dense!=NONE && img_id!=0
&& nat/dec all nonzero. Partition: pred334 + op331 == op228. Inside: <= op316.
Also emits per-stamp pred334 table for the judge pins.
"""
import pathlib, re

log = pathlib.Path("docs/evidence/issue-206/raw/probe-batch211.log").read_text().splitlines()
blocks = []  # (stamp, doc, opsdict, recs_after)
stamp = "?"
cur = None
for ln in log:
    if ln.startswith("after-"):
        stamp = ln.rstrip(":")
    m = re.match(r"  doc(\d) ", ln)
    if m:
        cur = {"stamp": stamp, "doc": int(m.group(1)),
               "op331": int(re.search(r"op331=(\d+)", ln).group(1)),
               "op228": int(re.search(r"op228=(\d+)", ln).group(1)),
               "op316": int(re.search(r"op316=(\d+)", ln).group(1)),
               "recs": []}
        blocks.append(cur)
        continue
    m = re.match(r"    rec(\d+) img=(\d+) nat=(\d+)x(\d+) dec=(\d+)x(\d+) failed=(\d+) dom_dense=(\d+)", ln)
    if m and cur is not None:
        cur["recs"].append(tuple(int(x) for x in m.groups()))

bad = 0
for b in blocks:
    p = sum(nw * nh * 4 for _i, img, nw, nh, dw, dh, failed, dom in b["recs"]
            if failed != 0 and dom != 4294967295 and img != 0 and nw and nh and dw and dh)
    okp = p + b["op331"] == b["op228"]
    oki = p <= b["op316"]
    if not (okp and oki):
        bad += 1
    print(f"{b['stamp']} doc{b['doc']}: pred334={p} op331={b['op331']} op228={b['op228']} op316={b['op316']} part={'OK' if okp else 'MISMATCH'} inside={'OK' if oki else 'MISMATCH'}")
print(f"rows={len(blocks)} bad={bad}")
