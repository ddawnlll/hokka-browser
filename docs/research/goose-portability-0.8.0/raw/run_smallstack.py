#!/usr/bin/env python3
"""32-bit minimal-solution test: recompile the same generated Hokka core C on
32-bit targets with the existing compiler configuration flavours
(-DGS_STACK_RESERVE=<size>, the C macro `goose --stack-reserve` writes) and
see whether the runtime starts, and whether outputs match the 64-bit baseline.

Scratch investigation harness (not part of the Hokka repository).
"""
import concurrent.futures
import json
import os
import subprocess
import time
from pathlib import Path

S = Path("/home/quant/.hermes/profiles/hokka/cache/scratch/goosegate")
W = Path("/home/quant/src/hokka-goosegate")
OUT = S / "out"
LOGS = OUT / "logs"
OUT.mkdir(parents=True, exist_ok=True)
LOGS.mkdir(parents=True, exist_ok=True)
RESULTS = OUT / "smallstack_results.json"

RESERVE = os.environ.get("RESERVE", "1M")
RESERVE_BYTES = {"64K": 65536, "256K": 262144, "1M": 1048576, "4M": 4194304,
                 "16M": 16777216}[RESERVE]
DEFINE = f"-DGS_STACK_RESERVE={RESERVE_BYTES}ull"

TARGETS = [
    {"name": "i686_linux", "cc": "i686-linux-gnu-gcc", "run": []},
    {"name": "arm32_linux", "cc": "arm-linux-gnueabihf-gcc", "run": ["qemu-arm", "-L", "/usr/arm-linux-gnueabihf"]},
    {"name": "ppc32_be_linux", "cc": "powerpc-linux-gnu-gcc", "run": ["qemu-ppc", "-L", "/usr/powerpc-linux-gnu"]},
    {"name": "mips32_be_linux", "cc": "mips-linux-gnu-gcc", "run": ["qemu-mips", "-L", "/usr/mips-linux-gnu"]},
]

FIXTURES = ["fixtures/welcome.html", "fixtures/wikipedia_portal.html"]


def run_cmd(cmd, timeout, cwd=W):
    t0 = time.time()
    try:
        p = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True, timeout=timeout)
        return {"rc": p.returncode, "sec": round(time.time() - t0, 3), "stdout": p.stdout, "stderr": p.stderr}
    except subprocess.TimeoutExpired as e:
        return {"rc": None, "timeout": True, "sec": round(time.time() - t0, 3),
                "stdout": (e.stdout or "") if isinstance(e.stdout, str) else "",
                "stderr": (e.stderr or "") if isinstance(e.stderr, str) else ""}
    except Exception as e:
        return {"rc": -1, "error": repr(e), "sec": round(time.time() - t0, 3), "stdout": "", "stderr": ""}


def parse_probe(line):
    return {k: v for tok in line.split() if "=" in tok for k, v in [tok.split("=", 1)]}


def do_target(t):
    name = t["name"]
    cc = t["cc"]
    res = {"name": name, "cc": cc, "reserve": RESERVE, "define": DEFINE, "runner": t.get("run", [])}
    obj = OUT / f"hokka_core_{name}_{RESERVE}.o"
    c = run_cmd([cc, "-O2", "-fno-ipa-sra", "-w", "-Ibuild", DEFINE, "-c", "build/hokka_core.c", "-o", str(obj)], 1200)
    res["core_compile"] = {k: c.get(k) for k in ("rc", "sec", "timeout", "error")}
    res["core_compile"]["stderr_tail"] = c.get("stderr", "")[-1200:]
    res["core_compile"]["obj_bytes"] = obj.stat().st_size if obj.exists() else 0
    if c.get("rc") != 0:
        res["status"] = "FAIL_COMPILE"
        return res
    exe = OUT / f"probe_{name}_{RESERVE}"
    c = run_cmd([cc, "-O2", "-w", "-Ibuild", DEFINE, str(S / "probe_main.c"), str(S / "leaf_stubs.c"),
                 str(obj), "-lm", "-o", str(exe)], 300)
    res["probe_link"] = {k: c.get(k) for k in ("rc", "sec", "timeout", "error")}
    res["probe_link"]["stderr_tail"] = c.get("stderr", "")[-1200:]
    res["probe_link"]["exe_bytes"] = exe.stat().st_size if exe.exists() else 0
    if c.get("rc") != 0:
        res["status"] = "LINK_FAIL"
        return res
    runs = {}
    for fx in FIXTURES:
        rr = run_cmd(t.get("run", []) + [str(exe), fx], 900)
        lines = [ln for ln in rr.get("stdout", "").splitlines() if ln.startswith("PROBE")]
        runs[fx] = {"rc": rr.get("rc"), "sec": rr.get("sec"), "timeout": rr.get("timeout"),
                    "stderr_tail": rr.get("stderr", "")[-1500:],
                    "probe_line": lines[-1] if lines else "",
                    "fields": parse_probe(lines[-1]) if lines else {}}
    res["runs"] = runs
    ok = all(v["rc"] == 0 and v["fields"] for v in runs.values())
    res["status"] = "PASS" if ok else "FAIL_RUNTIME"
    return res


def main():
    results = json.loads(RESULTS.read_text()) if RESULTS.exists() else {}
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        futs = {pool.submit(do_target, t): t["name"] for t in TARGETS}
        for fut in concurrent.futures.as_completed(futs):
            name = futs[fut]
            try:
                res = fut.result()
            except Exception as e:
                res = {"name": name, "status": "HARNESS_ERROR", "error": repr(e)}
            results[name] = res
            tmp = RESULTS.with_suffix(".tmp")
            tmp.write_text(json.dumps(results, indent=2, sort_keys=True))
            tmp.replace(RESULTS)
            print(f"==> {name} ({RESERVE}): {res.get('status')}", flush=True)
    print("DONE", flush=True)


if __name__ == "__main__":
    main()
