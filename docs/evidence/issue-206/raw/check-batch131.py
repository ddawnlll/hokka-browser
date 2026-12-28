#!/usr/bin/env python3
"""Batch-131 WPT parity check: batch130 vs batch131 JSON modulo duration/time."""
import json, sys
a = json.load(open('docs/evidence/issue-206/raw/judges-batch130-wpt.json'))
b = json.load(open('docs/evidence/issue-206/raw/judges-batch131-wpt.json'))
def strip(d):
    if isinstance(d, dict):
        return {k: strip(v) for k, v in d.items() if 'duration' not in k and 'time' not in k.lower()}
    if isinstance(d, list):
        return [strip(x) for x in d]
    return d
ok = strip(a) == strip(b)
print("wpt identical modulo duration/time:", ok)
print("batch131 summary:", b['execution_summary'])
sys.exit(0 if ok else 1)
