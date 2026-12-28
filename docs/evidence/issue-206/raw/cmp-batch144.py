#!/usr/bin/env python3
"""Batch144 vs 143 WPT JSON comparator: identical modulo duration/time keys."""
import json, sys
a = json.load(open(sys.argv[1])); b = json.load(open(sys.argv[2]))
def clean(x):
    if isinstance(x, dict):
        return {k: clean(v) for k, v in x.items() if "duration" not in k and k not in ("time", "elapsed")}
    if isinstance(x, list):
        return [clean(v) for v in x]
    return x
ca, cb = clean(a), clean(b)
print("IDENTICAL" if ca == cb else "DIFFER")
if ca != cb:
    print("A:", json.dumps(ca)[:2000])
    print("B:", json.dumps(cb)[:2000])
