"""Summarize paired GPU samples; abort on invalid or incomplete data."""
import json,sys,statistics,math
from pathlib import Path
from collections import defaultdict
rows=defaultdict(list)
for p in sys.argv[1:]:
    for r in json.loads(Path(p).read_text()):
        rows[(p,r['width'],r['height'],r['depth'])].append(r)
if not rows: raise SystemExit('usage: python3 summarize.py results/*.json')
for (p,w,h,d), rs in rows.items():
    paired=defaultdict(dict)
    for r in rs:
        m=r['method']; t=r['trial']
        assert m in ('fused','multipass') and m not in paired[t]
        assert all(math.isfinite(r[k]) and r[k]>0 for k in ('gpuMs','wallMs'))
        paired[t][m]=r
    assert len(paired)>=10 and all(set(v)=={'multipass','fused'} for v in paired.values())
    assert all(v['multipass']['order']!=v['fused']['order'] for v in paired.values())
    print(f'{p}: {w}x{h}, depth={d}, pairs={len(paired)}')
    for metric in ('gpuMs','wallMs'):
        for m in ('multipass','fused'):
            a=sorted(v[m][metric] for v in paired.values())
            q=statistics.quantiles(a,n=4,method='inclusive')
            print(f'  {metric} {m}: median={statistics.median(a):.4f} IQR={q[2]-q[0]:.4f} p95={a[math.ceil(.95*len(a))-1]:.4f}')
        ratios=[v['multipass'][metric]/v['fused'][metric] for v in paired.values()]
        print(f'  paired median ratio={statistics.median(ratios):.4f}x (above 1 favors fused)')
    print('  Logical intermediate bytes only; physical memory is not measured.')
