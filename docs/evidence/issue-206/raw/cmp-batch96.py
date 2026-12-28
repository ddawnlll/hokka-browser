# Compare batch96 WPT JSON vs batch95 modulo duration keys.
import json, sys

def scrub(obj):
    if isinstance(obj, dict):
        return {k: scrub(v) for k, v in obj.items() if not k.endswith('_duration_ms') and k != 'duration'}
    if isinstance(obj, list):
        return [scrub(v) for v in obj]
    return obj

a = scrub(json.load(open(sys.argv[1])))
b = scrub(json.load(open(sys.argv[2])))
print("identical-modulo-duration:", a == b)
if a != b:
    for k in sorted(set(a) | set(b)):
        if a.get(k) != b.get(k):
            print("DIFF", k)
    sys.exit(1)
