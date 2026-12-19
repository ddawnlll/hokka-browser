#!/usr/bin/env python3
# ============================================================================
# judges/goose_portability_judge.py — validate the Goose Portability Gate evidence
# ============================================================================
#
# WHY
#   The v0.8.0 Goose Portability Gate report (docs/research/goose-portability-0.8.0)
#   makes claims about cross-target compilation and runtime behaviour of the
#   Hokka Goose core under Goose v2026.5. The monograph requires independent
#   judges for subsystem evidence and forbids trusting prose over raw data
#   [M:I10] [M:REPO_EVIDENCE]. This judge re-derives the gate's verdicts from
#   the committed raw JSON/logs instead of reading the report.
#
# WHAT
#   Runs only stdlib Python. Checks raw/gate_matrix.json against the raw
#   investigation logs (matrix_results*.json, smallstack_results.json,
#   fp_results.json, environment.txt, win95 guest notes and screenshots) and
#   fails closed on any missing file, inconsistent status, non-deterministic
#   run, wrong cross-target hash or unverified PASS. Exit 0 = all checks PASS.
#
# WHERE
#   Usage: python3 judges/goose_portability_judge.py [raw_dir]
#   raw_dir defaults to docs/research/goose-portability-0.8.0/raw.
#   The raw logs were produced by the scratch harness committed beside them
#   (probe_main.c, leaf_stubs.c, run_matrix.py, run_smallstack.py).
#
# INVARIANTS
#   - PASS requires real execution evidence with rc == 0 and matching hashes;
#     compile-only and unrun targets are BLOCKED/NOT_TESTED, never PASS [M:UNVERIFIED].
#   - A judge never weakens a check; unknown status strings fail [M:I10].
#   - Deterministic output hashes must match the baseline across every PASS
#     target recorded in the same fixture set [M:I8].
#
# MONOGRAPH   [M:I10] [M:I8] [M:REPO_EVIDENCE] [M:UNVERIFIED]
# ============================================================================
import json
import re
import sys
from pathlib import Path

DEFAULT_RAW = Path(__file__).resolve().parent.parent / "docs" / "research" / "goose-portability-0.8.0" / "raw"

REQUIRED_TARGETS = [
    "linux_x86_64", "linux_i386", "linux_aarch64", "linux_arm32", "netbsd",
    "openbsd", "windows_95_i386", "windows_x64", "macos", "linux_ppc64_be",
    "linux_riscv64", "linux_mips32_be",
]
VALID_STATUS = {"PASS", "FAIL", "BLOCKED", "NOT_TESTED"}
BASELINE_WELCOME = "7d9eb29ec399772a"
BASELINE_PORTAL = "92e04446023d6399"
STACK_ERROR = "cannot reserve data stack address space"
VISTA_ERROR = "Goose requires Windows Vista or later"
EXPECTED_PE_DLLS = ["KERNEL32.dll", "msvcrt.dll"]
GENERATED_C_SHA = "512234cae1a14c15023ee6b42949a02ed9908aa37101ff999afef6a560700e07"


def load_json(path: Path, errors: list):
    if not path.exists():
        errors.append(f"missing required evidence file: {path}")
        return {}
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:
        errors.append(f"unreadable JSON {path}: {exc}")
        return {}


def fail_if(cond: bool, msg: str, errors: list, passes: list, ok_text: str = ""):
    if cond:
        errors.append(msg)
    else:
        passes.append(ok_text or msg)


def main() -> int:
    raw = Path(sys.argv[1]) if len(sys.argv) > 1 else DEFAULT_RAW
    errors: list[str] = []
    passes: list[str] = []

    matrix = load_json(raw / "gate_matrix.json", errors)
    m = load_json(raw / "matrix_results.json", errors)
    mp = load_json(raw / "matrix_results_ppc64.json", errors)
    sm = load_json(raw / "smallstack_results.json", errors)
    fp = load_json(raw / "fp_results.json", errors)
    if errors:
        for e in errors:
            print("FAIL", e)
        return 1

    targets = matrix.get("targets", {})

    # 1. Scope: every requested architectural target is classified.
    for t in REQUIRED_TARGETS:
        fail_if(t not in targets, f"gate_matrix.json missing requested target: {t}", errors, passes,
                f"requested target present: {t}")

    # 2. Status vocabulary and PASS cannot be compile-only / unrun.
    for name, t in sorted(targets.items()):
        for key in ("compile_status", "runtime_status"):
            status = t.get(key)
            fail_if(status not in VALID_STATUS, f"{name}.{key} invalid status: {status!r}", errors, passes)
        default = t.get("default") or {}
        if default.get("status") == "PASS":
            fail_if(t.get("runtime_status") != "PASS",
                    f"{name}: raw PASS but summary runtime_status={t.get('runtime_status')}", errors, passes)
        if default.get("status") == "FAIL_RUNTIME":
            fail_if(t.get("runtime_status") == "PASS",
                    f"{name}: raw FAIL_RUNTIME but summary runtime_status=PASS", errors, passes,
                    f"{name}: summary does not upgrade raw FAIL_RUNTIME")
        fail_if(t.get("runtime_status") == "PASS" and t.get("compile_status") != "PASS",
                f"{name}: runtime PASS without compile PASS", errors, passes)

    # 3. Goose / Hokka identity and generated C hash agree with environment report.
    env_text = (raw / "environment.txt").read_text(encoding="utf-8") if (raw / "environment.txt").exists() else ""
    fail_if("goose v2026.5 (runtime e5a0f153665a)" not in env_text,
            "environment.txt does not record goose v2026.5 runtime e5a0f153665a", errors, passes,
            "goose v2026.5 runtime hash recorded in environment.txt")
    fail_if(GENERATED_C_SHA not in env_text,
            "environment.txt does not record generated hokka_core.c sha256", errors, passes,
            "generated C sha256 recorded in environment.txt")
    fail_if(matrix.get("hokka", {}).get("generated_c_sha256") != GENERATED_C_SHA,
            "gate_matrix generated_c_sha256 mismatch", errors, passes)
    fail_if(matrix.get("hokka", {}).get("mainregions") != 100 or matrix.get("hokka", {}).get("mainstacks") != 14,
            "gate_matrix mainstacks/mainregions do not match generated core constants", errors, passes,
            "generated core stack constants recorded (14 stacks, 100 regions, 0 workers)")

    # 4. 64-bit Linux PASS rows: raw rc 0 twice, deterministic, baseline hashes.
    pass64 = ["x86_64_linux", "aarch64_linux", "riscv64_linux"]
    for src in (m, mp):
        for key, entry in src.items():
            if key.startswith("qemu") or key in ("win95_compile_probe",):
                continue
            if not isinstance(entry, dict) or "runs" not in entry:
                continue
            runs = entry.get("runs") or []
            if not isinstance(runs, list) or len(runs) != 2:
                continue
            if entry.get("status") != "PASS":
                continue
            ok = all(r.get("rc") == 0 and r.get("fields") for r in runs)
            fail_if(not ok, f"{key}: PASS without two rc=0 probe runs", errors, passes,
                    f"{key}: PASS backed by two rc=0 probe runs")
            hs = [r.get("fields", {}).get("scene_hash") for r in runs]
            fail_if(not (hs[0] == hs[1] == BASELINE_WELCOME),
                    f"{key}: welcome scene_hash {hs} != baseline {BASELINE_WELCOME}", errors, passes,
                    f"{key}: welcome scene_hash deterministic and equals baseline")
            smh = [r.get("fields", {}).get("sem_hash") for r in runs]
            ledh = [r.get("fields", {}).get("led_hash") for r in runs]
            fail_if(not (smh[0] == smh[1] and ledh[0] == ledh[1]),
                    f"{key}: semantic/ledger hashes not deterministic across runs", errors, passes,
                    f"{key}: semantic/ledger hashes deterministic")

    # 5. Big-endian 64-bit PASS and portal parity.
    ppc = targets.get("linux_ppc64_be", {})
    ppc_fields = (ppc.get("default") or {}).get("fields") or {}
    fail_if(ppc.get("runtime_status") != "PASS",
            "linux_ppc64_be runtime_status is not PASS", errors, passes,
            "linux_ppc64_be runtime PASS")
    fail_if(ppc_fields.get("le") != "0", f"linux_ppc64_be probe did not report le=0: {ppc_fields.get('le')}",
            errors, passes, "linux_ppc64_be probe reports big-endian (le=0)")
    fail_if(ppc_fields.get("scene_hash") != BASELINE_WELCOME,
            "linux_ppc64_be welcome scene_hash != baseline", errors, passes,
            "linux_ppc64_be welcome scene_hash equals x86-64 baseline")
    portal_line = ppc.get("portal_probe_line", "")
    fail_if("scene_hash=" + BASELINE_PORTAL not in portal_line or "le=0" not in portal_line,
            "linux_ppc64_be portal output missing or hash differs from baseline", errors, passes,
            "linux_ppc64_be portal scene_hash equals x86-64 baseline")

    # 6. 32-bit: default runtime FAIL with the recorded error, 1M reserve PASS,
    #    and FP-fix variants restore the i686 portal hash.
    for key in ("i686_linux", "arm32_linux", "ppc32_be_linux", "mips32_be_linux"):
        entry = m.get(key) or {}
        runs = entry.get("runs") or []
        fail_if(entry.get("status") != "FAIL_RUNTIME",
                f"{key}: default config expected FAIL_RUNTIME, got {entry.get('status')}", errors, passes,
                f"{key}: default config FAIL_RUNTIME recorded")
        err_ok = bool(runs) and all(STACK_ERROR in (r.get("stderr_tail") or "") for r in runs)
        fail_if(not err_ok, f"{key}: default FAIL_RUNTIME does not record {STACK_ERROR!r}", errors, passes,
                f"{key}: failure cause is data-stack address-space reservation")
        fail_if((entry.get("core_compile") or {}).get("rc") != 0,
                f"{key}: compile should PASS before runtime FAIL", errors, passes,
                f"{key}: compile PASS, runtime FAIL (compilation is not proof)")
    for key in ("i686_linux", "arm32_linux", "ppc32_be_linux", "mips32_be_linux"):
        s = sm.get(key) or {}
        fail_if(s.get("status") != "PASS", f"smallstack {key}: expected PASS, got {s.get('status')}", errors, passes,
                f"smallstack 1M {key}: PASS")
        r = (s.get("runs") or {})
        wf = ((r.get("fixtures/welcome.html") or {}).get("fields") or {})
        pf = ((r.get("fixtures/wikipedia_portal.html") or {}).get("fields") or {})
        fail_if(wf.get("scene_hash") != BASELINE_WELCOME,
                f"smallstack {key}: welcome hash {wf.get('scene_hash')} != baseline", errors, passes,
                f"smallstack 1M {key}: welcome hash equals baseline")
        if key == "i686_linux":
            fail_if(pf.get("scene_hash") == BASELINE_PORTAL,
                    "smallstack i686: expected documented portal hash outlier before FP flags", errors, passes,
                    "smallstack i686: portal hash outlier recorded (x87 excess precision)")
        else:
            fail_if(pf.get("scene_hash") != BASELINE_PORTAL,
                    f"smallstack {key}: portal hash {pf.get('scene_hash')} != baseline", errors, passes,
                    f"smallstack 1M {key}: portal hash equals baseline (32-bit and big-endian)")
    for variant in ("i686_sse2", "i686_excess_std"):
        v = fp.get(variant) or {}
        fail_if(v.get("status") != "PASS", f"{variant}: expected PASS, got {v.get('status')}", errors, passes,
                f"{variant}: PASS")
        for fx, want in (("fixtures/welcome.html", BASELINE_WELCOME), ("fixtures/wikipedia_portal.html", BASELINE_PORTAL)):
            got = (((v.get("runs") or {}).get(fx) or {}).get("fields") or {}).get("scene_hash")
            fail_if(got != want, f"{variant} {fx}: scene_hash {got} != baseline {want}", errors, passes,
                    f"{variant} {fx}: scene_hash equals baseline")

    # 7. Windows modules: PE DLLs and blocked runtime; Win95 compile + guest fail.
    for key in ("windows_x64", "windows_i686"):
        t = targets.get(key, {})
        fail_if(t.get("compile_status") != "PASS", f"{key}: compile_status not PASS", errors, passes)
        fail_if(t.get("runtime_status") != "BLOCKED",
                f"{key}: runtime_status must be BLOCKED without a Windows host", errors, passes,
                f"{key}: runtime BLOCKED (compile-only)")
        dlls = sorted((t.get("link") or {}).get("pe_dlls") or [])
        fail_if(dlls != EXPECTED_PE_DLLS, f"{key}: PE DLLs {dlls} != {EXPECTED_PE_DLLS}", errors, passes,
                f"{key}: PE imports exactly KERNEL32.dll and msvcrt.dll")
    w95 = targets.get("windows_95_i386", {})
    probe = w95.get("compile_probe") or {}
    fail_if(probe.get("status") != "FAIL_COMPILE" or VISTA_ERROR not in (probe.get("error") or ""),
            "windows_95_i386: compile probe did not fail with the Vista runtime guard", errors, passes,
            "windows_95_i386: compile fails at 'Goose requires Windows Vista or later'")
    fail_if(w95.get("runtime_status") != "FAIL", "windows_95_i386: runtime_status must be FAIL", errors, passes)
    wg = (raw / "win95_guest.md").read_text(encoding="utf-8") if (raw / "win95_guest.md").exists() else ""
    fail_if("MSVCRT.DLL" not in wg or "was not found" not in wg,
            "win95_guest.md does not record the MSVCRT.DLL loader failure", errors, passes,
            "win95_guest.md records the real-guest MSVCRT.DLL failure")
    fail_if("GPROBE.EXE" not in wg, "win95_guest.md missing GPROBE.EXE run", errors, passes)
    for shot in (raw / "win95" / "run_hello.png", raw / "win95" / "run_gprobe.png"):
        fail_if(not shot.exists() or shot.stat().st_size < 1000,
                f"missing Win95 guest screenshot: {shot}", errors, passes,
                f"Win95 guest screenshot present: {shot.name}")

    # 8. Unrun platforms must not claim PASS.
    for key in ("netbsd", "openbsd", "macos"):
        t = targets.get(key, {})
        fail_if(t.get("compile_status") == "PASS" or t.get("runtime_status") == "PASS",
                f"{key}: unrun platform claims PASS", errors, passes,
                f"{key}: correctly BLOCKED/NOT_TESTED (never PASS)")

    # 9. Scratch harness sources committed beside the logs.
    for f in ("probe_main.c", "leaf_stubs.c", "run_matrix.py", "run_smallstack.py", "run_fp_tests.py",
              "environment.txt", "gate_matrix.json"):
        fail_if(not (raw / f).exists(), f"missing committed harness/evidence file: {f}", errors, passes,
                f"evidence file present: {f}")

    passes_count = len(passes)
    if errors:
        for e in errors:
            print("FAIL", e)
        print(f"GOOSE-PORTABILITY: {len(errors)} failure(s), {passes_count} check(s) passed")
        return 1
    for p in passes:
        print("PASS", p)
    print(f"GOOSE-PORTABILITY: {passes_count} checks PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
