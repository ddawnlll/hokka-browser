import json, sys
a = json.load(open(sys.argv[1])); b = json.load(open(sys.argv[2]))
def norm(x):
    if isinstance(x, dict):
        return {k: norm(v) for k, v in x.items() if k not in ("duration", "duration_ms", "hokka_duration_ms", "elapsed", "time")}
    if isinstance(x, list):
        return [norm(v) for v in x]
    return x
na, nb = norm(a), norm(b)
if na == nb:
    print("IDENTICAL (modulo duration keys): batch96 == batch97")
else:
    print("DIFFER")
    if isinstance(na, dict) and isinstance(nb, dict):
        for k in sorted(set(na) | set(nb)):
            if na.get(k) != nb.get(k):
                print(" key differs:", k)
                if isinstance(na.get(k), list) and isinstance(nb.get(k), list):
                    sa, sb = na[k], nb[k]
                    for i, (x, y) in enumerate(zip(sa, sb)):
                        if x != y:
                            print("  first list diff at index", i)
                            print("   A:", str(x)[:300])
                            print("   B:", str(y)[:300])
                            break
                    print("  lens:", len(sa), len(sb))
                else:
                    print("  A:", str(na.get(k))[:300]); print("  B:", str(nb.get(k))[:300])
