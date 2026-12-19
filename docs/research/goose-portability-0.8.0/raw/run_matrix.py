#!/usr/bin/env python3
"""Goose portability gate: cross-compile the real Hokka Goose core (generated
by pinned Goose v2026.5) plus the probe host for every available target, run
it where a runner exists, and record results incrementally as JSON.

Scratch investigation harness (not part of the Hokka repository).
"""
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys
import time
from pathlib import Path

S = Path("/home/quant/.hermes/profiles/hokka/cache/scratch/goosegate")
W = Path("/home/quant/src/hokka-goosegate")
OUT = S / "out"
LOGS = OUT / "logs"
OUT.mkdir(parents=True, exist_ok=True)
LOGS.mkdir(parents=True, exist_ok=True)
RESULTS = Path(os.environ.get("MATRIX_RESULTS", str(OUT / "matrix_results.json")))

TARGETS = [
    # name, cc, kind, runner prefix, qemu flag, reuse existing core object
    {"name": "x86_64_linux", "cc": "gcc", "kind": "linux", "run": [], "qemu": False, "reuse": True},
    {"name": "i686_linux", "cc": "i686-linux-gnu-gcc", "kind": "linux", "run": [], "qemu": False},
    {"name": "aarch64_linux", "cc": "aarch64-linux-gnu-gcc", "kind": "linux",
     "run": ["qemu-aarch64", "-L", "/usr/aarch64-linux-gnu"], "qemu": True},
    {"name": "arm32_linux", "cc": "arm-linux-gnueabihf-gcc", "kind": "linux",
     "run": ["qemu-arm", "-L", "/usr/arm-linux-gnueabihf"], "qemu": True},
    {"name": "riscv64_linux", "cc": "riscv64-linux-gnu-gcc", "kind": "linux",
     "run": ["qemu-riscv64", "-L", "/usr/riscv64-linux-gnu"], "qemu": True},
    {"name": "ppc32_be_linux", "cc": "powerpc-linux-gnu-gcc", "kind": "linux",
     "run": ["qemu-ppc", "-L", "/usr/powerpc-linux-gnu"], "qemu": True},
    {"name": "mips32_be_linux", "cc": "mips-linux-gnu-gcc", "kind": "linux",
     "run": ["qemu-mips", "-L", "/usr/mips-linux-gnu"], "qemu": True},
    {"name": "ppc64_be_linux", "cc": "powerpc64-linux-gnu-gcc", "kind": "linux",
     "run": ["qemu-ppc64", "-L", "/usr/powerpc64-linux-gnu"], "qemu": True},
    {"name": "windows_x64", "cc": "x86_64-w64-mingw32-gcc", "kind": "windows"},
    {"name": "windows_i686", "cc": "i686-w64-mingw32-gcc", "kind": "windows"},
]

FIXTURE = "fixtures/welcome.html"


def run_cmd(cmd, timeout, cwd=W):
    t0 = time.time()
    try:
        p = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True, timeout=timeout)
        return {"cmd": cmd, "rc": p.returncode, "sec": round(time.time() - t0, 3),
                "stdout": p.stdout, "stderr": p.stderr}
    except subprocess.TimeoutExpired as e:
        return {"cmd": cmd, "rc": None, "sec": round(time.time() - t0, 3), "timeout": True,
                "stdout": (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or ""),
                "stderr": (e.stderr or b"").decode(errors="replace") if isinstance(e.stderr, bytes) else (e.stderr or "")}
    except Exception as e:  # missing compiler etc.
        return {"cmd": cmd, "rc": -1, "sec": round(time.time() - t0, 3), "error": repr(e)}


def parse_probe(line):
    fields = {}
    for tok in line.split():
        if "=" in tok:
            k, v = tok.split("=", 1)
            fields[k] = v
    return fields


def do_target(t):
    name = t["name"]
    cc = t["cc"]
    log = LOGS / f"{name}.log"
    res = {"name": name, "cc": cc, "kind": t["kind"], "qemu_user": t.get("qemu", False),
           "runner": t.get("run", []), "fixture": FIXTURE}
    lines = []

    def say(msg):
        lines.append(msg)
        print(f"[{name}] {msg}", flush=True)

    obj = OUT / f"hokka_core_{name}.o"
    if t.get("reuse") and obj.exists():
        res["core_compile"] = {"rc": 0, "reused_existing": True, "obj_bytes": obj.stat().st_size,
                               "sec": 120.8, "note": "compiled in the first foreground run"}
        say(f"core object reused ({obj.stat().st_size} bytes)")
    else:
        c = run_cmd([cc, "-O2", "-fno-ipa-sra", "-w", "-Ibuild", "-c", "build/hokka_core.c", "-o", str(obj)], 1200)
        res["core_compile"] = {k: c.get(k) for k in ("rc", "sec", "timeout", "error")}
        res["core_compile"]["stderr_tail"] = c.get("stderr", "")[-1500:]
        res["core_compile"]["obj_bytes"] = obj.stat().st_size if obj.exists() else 0
        say(f"core compile rc={c.get('rc')} sec={c.get('sec')} bytes={res['core_compile']['obj_bytes']}")
        if c.get("rc") != 0:
            res["status"] = "FAIL_COMPILE"
            log.write_text("\n".join(lines) + "\n")
            return res

    exe_name = f"probe_{name}" + (".exe" if t["kind"] == "windows" else "")
    exe = OUT / exe_name
    c = run_cmd([cc, "-O2", "-w", "-Ibuild", str(S / "probe_main.c"), str(S / "leaf_stubs.c"),
                 str(obj), "-lm", "-o", str(exe)], 300)
    res["probe_link"] = {k: c.get(k) for k in ("rc", "sec", "timeout", "error")}
    res["probe_link"]["stderr_tail"] = c.get("stderr", "")[-1500:]
    res["probe_link"]["exe_bytes"] = exe.stat().st_size if exe.exists() else 0
    say(f"probe link rc={c.get('rc')} sec={c.get('sec')} bytes={res['probe_link']['exe_bytes']}")
    if c.get("rc") != 0:
        res["status"] = "LINK_FAIL"
        log.write_text("\n".join(lines) + "\n")
        return res

    if t["kind"] == "windows":
        od = t["cc"].replace("-gcc", "-objdump")
        p = run_cmd([od, "-p", str(exe)], 60)
        dlls = sorted(set(re.findall(r"DLL Name: (\S+)", p.get("stdout", ""))))
        imports = sorted(set(re.findall(r"^\s+[0-9a-f]+\s+\d+\s+(\S+)$", p.get("stdout", ""), re.M)))
        res["pe_dlls"] = dlls
        res["pe_import_count"] = len(imports)
        res["pe_import_first"] = imports[:80]
        res["status"] = "COMPILED_ONLY_RUNTIME_BLOCKED_NO_WINDOWS_HOST"
        say(f"windows PE dlls={dlls}")
        log.write_text("\n".join(lines) + "\n")
        return res

    # Linux-family: run twice for deterministic output.
    runs = []
    for k in range(2):
        cmd = t.get("run", []) + [str(exe), FIXTURE]
        r = run_cmd(cmd, 600)
        entry = {"run": k + 1, "rc": r.get("rc"), "sec": r.get("sec"), "timeout": r.get("timeout"),
                 "stderr_tail": r.get("stderr", "")[-2000:]}
        probe_lines = [ln for ln in r.get("stdout", "").splitlines() if ln.startswith("PROBE")]
        entry["probe_line"] = probe_lines[-1] if probe_lines else ""
        entry["raw_stdout_tail"] = r.get("stdout", "")[-1000:]
        entry["fields"] = parse_probe(entry["probe_line"]) if probe_lines else {}
        runs.append(entry)
        say(f"run{k+1} rc={r.get('rc')} sec={r.get('sec')} :: {entry['probe_line'][:200]}")
    res["runs"] = runs
    ok = all(r.get("rc") == 0 and r.get("fields") for r in runs)
    same = ok and runs[0]["fields"].get("scene_hash") == runs[1]["fields"].get("scene_hash")
    res["status"] = "PASS" if ok and same else ("FAIL_RUNTIME" if not ok else "FAIL_NONDETERMINISTIC")
    res["deterministic_scene_hash"] = same
    log.write_text("\n".join(lines) + "\n")
    return res


def main():
    only = sys.argv[1:] if len(sys.argv) > 1 else None
    results = {}
    if RESULTS.exists():
        try:
            results = {r["name"]: r for r in json.loads(RESULTS.read_text())}
        except Exception:
            results = {}
    tgts = [t for t in TARGETS if not only or t["name"] in only]
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        futs = {pool.submit(do_target, t): t["name"] for t in tgts}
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
            print(f"==> {name}: {res.get('status')}", flush=True)

    # Win95 compile probe: i686 mingw with _WIN32_WINNT=0x0400 (must hit the
    # runtime's Vista #error before any code is generated).
    if not only or "win95" in only:
        c = run_cmd(["i686-w64-mingw32-gcc", "-D_WIN32_WINNT=0x0400", "-O2", "-w", "-Ibuild",
                     "-c", "build/hokka_core.c", "-o", str(OUT / "win95_probe.o")], 300)
        w = {"status": "PASS" if c.get("rc") == 0 else "FAIL_COMPILE",
             "rc": c.get("rc"), "sec": c.get("sec"),
             "stderr_head": c.get("stderr", "")[:1200]}
        results["win95_compile_probe"] = w
        tmp = RESULTS.with_suffix(".tmp")
        tmp.write_text(json.dumps(results, indent=2, sort_keys=True))
        tmp.replace(RESULTS)
        print(f"==> win95_compile_probe: {w['status']} rc={w['rc']} :: {w['stderr_head'][:300]}", flush=True)
    print("DONE", flush=True)


if __name__ == "__main__":
    main()
