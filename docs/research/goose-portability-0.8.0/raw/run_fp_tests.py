#!/usr/bin/env python3
"""Follow-up: i686 scene_hash outlier (43 vs 44 rect height) root-cause test.
Recompile the i686 1M-stack build with GCC floating-point flags that remove
x87 extended precision, to confirm the cause and find an existing-flag fix.
Scratch investigation harness (not part of the Hokka repository)."""
import concurrent.futures
import json
import subprocess
import time
from pathlib import Path

S = Path("/home/quant/.hermes/profiles/hokka/cache/scratch/goosegate")
W = Path("/home/quant/src/hokka-goosegate")
OUT = S / "out"
RES = OUT / "fp_results.json"
DEF = "-DGS_STACK_RESERVE=1048576ull"
VARIANTS = [
    {"label": "i686_sse2", "flags": ["-msse2", "-mfpmath=sse"]},
    {"label": "i686_excess_std", "flags": ["-fexcess-precision=standard"]},
]
FIXTURES = ["fixtures/welcome.html", "fixtures/wikipedia_portal.html"]


def run(cmd, timeout):
    t0 = time.time()
    try:
        p = subprocess.run(cmd, cwd=str(W), capture_output=True, text=True, timeout=timeout)
        return p.returncode, round(time.time() - t0, 3), p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return None, round(time.time() - t0, 3), "", "TIMEOUT"
    except Exception as e:
        return -1, round(time.time() - t0, 3), "", repr(e)


def parse(line):
    return {k: v for tok in line.split() if "=" in tok for k, v in [tok.split("=", 1)]}


def one(v):
    label = v["label"]
    fl = v["flags"]
    cc = "i686-linux-gnu-gcc"
    obj = OUT / f"hokka_core_{label}.o"
    r = {}
    rc, sec, so, se = run([cc, "-O2", "-fno-ipa-sra", "-w", *fl, DEF, "-Ibuild",
                           "-c", "build/hokka_core.c", "-o", str(obj)], 1200)
    r["compile"] = {"rc": rc, "sec": sec, "stderr_tail": se[-1000:], "obj_bytes": obj.stat().st_size if obj.exists() else 0}
    if rc != 0:
        r["status"] = "FAIL_COMPILE"
        return label, r
    exe = OUT / f"probe_{label}"
    rc, sec, so, se = run([cc, "-O2", "-w", *fl, DEF, str(S / "probe_main.c"), str(S / "leaf_stubs.c"),
                           str(obj), "-lm", "-o", str(exe)], 300)
    r["link"] = {"rc": rc, "sec": sec, "stderr_tail": se[-1000:]}
    if rc != 0:
        r["status"] = "LINK_FAIL"
        return label, r
    runs = {}
    for fx in FIXTURES:
        rc, sec, so, se = run([str(exe), fx], 600)
        ln = next((l for l in so.splitlines() if l.startswith("PROBE")), "")
        runs[fx] = {"rc": rc, "sec": sec, "stderr_tail": se[-1000:], "fields": parse(ln) if ln else {}}
    r["runs"] = runs
    r["status"] = "PASS" if all(x["rc"] == 0 and x["fields"] for x in runs.values()) else "FAIL_RUNTIME"
    return label, r


def main():
    results = {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        for fut in concurrent.futures.as_completed([pool.submit(one, v) for v in VARIANTS]):
            label, r = fut.result()
            results[label] = r
            RES.write_text(json.dumps(results, indent=2, sort_keys=True))
            print("==>", label, r.get("status"), flush=True)
    print("DONE", flush=True)


if __name__ == "__main__":
    main()
