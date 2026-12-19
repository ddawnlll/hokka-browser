#!/usr/bin/env python3
# ============================================================================
# judges/regression_gate.py — Deterministic v0.6.2 correctness, perf, RAM & security gate (#68)
# ============================================================================
#
# WHY
#   Enforces independent release gates on exact PR head / candidate tree:
#   preserves previously passing tests, rejects denominator changes, stale
#   artifacts, security failures (#19), and noise-calibrated perf/RAM regressions.
#
# MONOGRAPH   [M:I8] [M:I10] [M:0.5.2§12.1]
# ============================================================================
import argparse
import json
import platform
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
WPT_DIR = ROOT / ".toolchain" / "wpt"


def check_wpt_regression(baseline: dict, candidate: dict) -> list[str]:
    """Compares WPT baseline and candidate reports; rejects regressions or shrunk denominators."""
    errs = []
    if baseline.get("wpt_commit") != candidate.get("wpt_commit"):
        errs.append(f"wpt_commit mismatch: {baseline.get('wpt_commit')} != {candidate.get('wpt_commit')}")
    if baseline.get("manifest_path") != candidate.get("manifest_path"):
        errs.append(f"manifest_path changed: {baseline.get('manifest_path')} != {candidate.get('manifest_path')}")
    # v2 reports carry manifest_sha256 (wpt071_manifest.json); a changed
    # manifest hash with equal pass counts is a denominator change in disguise.
    b_sha, c_sha = baseline.get("manifest_sha256"), candidate.get("manifest_sha256")
    if b_sha and c_sha and b_sha != c_sha:
        errs.append(f"manifest_sha256 changed: {b_sha[:12]} != {c_sha[:12]}")
    if baseline.get("hokka_commit") and candidate.get("hokka_commit") \
            and baseline["hokka_commit"] != candidate["hokka_commit"]:
        pass  # different Hokka commits are expected (before/after evidence)
    b_sum = baseline.get("execution_summary", {})
    c_sum = candidate.get("execution_summary", {})
    if c_sum.get("selected_subtests_and_tests", 0) < b_sum.get("selected_subtests_and_tests", 0):
        errs.append(
            f"WPT denominator shrunk: {c_sum.get('selected_subtests_and_tests')} < {b_sum.get('selected_subtests_and_tests')}"
        )
    b_suites = {s["suite"]: s for s in baseline.get("suites", [])}
    for cs in candidate.get("suites", []):
        bs = b_suites.get(cs["suite"])
        if bs and cs["hokka"] < bs["hokka"]:
            errs.append(f"WPT suite regression in {cs['suite']}: {cs['hokka']} < {bs['hokka']}")
    b_refs = {s["suite"]: s for s in baseline.get("reftest_suites", [])}
    for cr in candidate.get("reftest_suites", []):
        br = b_refs.get(cr["suite"])
        if br and cr["hokka"] < br["hokka"]:
            errs.append(f"WPT reftest regression in {cr['suite']}: {cr['hokka']} < {br['hokka']}")
    return errs


def check_perf_ram_regression(baseline: dict, candidate: dict) -> list[str]:
    """Enforces noise-calibrated FRT p95 (+5% AND +10ms) and Peak RSS (+5% AND +8MiB) gates."""
    errs = []
    b_map = {w["name"]: w for w in baseline.get("workloads", [])}
    c_map = {w["name"]: w for w in candidate.get("workloads", [])}
    for name, bw in b_map.items():
        cw = c_map.get(name)
        if not cw:
            errs.append(f"missing corpus workload in candidate: {name}")
            continue
        if cw.get("fixture_sha256") != bw.get("fixture_sha256"):
            errs.append(f"fixture SHA mismatch for {name}: {cw.get('fixture_sha256')} != {bw.get('fixture_sha256')}")
        b_p95 = float(bw.get("frt_p95_ms", 0.0))
        c_p95 = float(cw.get("frt_p95_ms", 0.0))
        d_ms = c_p95 - b_p95
        d_pct = (100.0 * d_ms / b_p95) if b_p95 > 0 else 0.0
        if d_pct > 5.0 and d_ms > 10.0:
            errs.append(f"FRT p95 regression on {name}: {b_p95:.2f}ms -> {c_p95:.2f}ms (+{d_pct:.1f}%, +{d_ms:.2f}ms)")
        b_mib = float(bw.get("mem_peak_kib", 0)) / 1024.0
        c_mib = float(cw.get("mem_peak_kib", 0)) / 1024.0
        dm = c_mib - b_mib
        dmp = (100.0 * dm / b_mib) if b_mib > 0 else 0.0
        if dmp > 5.0 and dm > 8.0:
            errs.append(f"Peak RSS regression on {name}: {b_mib:.1f}MiB -> {c_mib:.1f}MiB (+{dmp:.1f}%, +{dm:.1f}MiB)")
    return errs


def run_self_test() -> int:
    """Injects synthetic WPT, perf, RAM, denominator, and SHA failures and verifies all reject."""
    base_wpt = {
        "wpt_commit": "7901dcf",
        "manifest_path": "tests/web_platform/v062_wpt_manifest.json",
        "execution_summary": {"selected_subtests_and_tests": 100},
        "suites": [{"suite": "dom", "hokka": 90}],
        "reftest_suites": [{"suite": "box", "hokka": 5}],
    }
    bad_wpt = json.loads(json.dumps(base_wpt))
    bad_wpt["suites"][0]["hokka"] = 89
    assert check_wpt_regression(base_wpt, bad_wpt), "failed to catch WPT suite regression"

    bad_denom = json.loads(json.dumps(base_wpt))
    bad_denom["execution_summary"]["selected_subtests_and_tests"] = 99
    assert check_wpt_regression(base_wpt, bad_denom), "failed to catch denominator shrink"

    base_perf = {
        "workloads": [{
            "name": "Welcome Page",
            "fixture_sha256": "abc123",
            "frt_p95_ms": 50.0,
            "mem_peak_kib": 20 * 1024,
        }]
    }
    bad_perf = json.loads(json.dumps(base_perf))
    bad_perf["workloads"][0]["frt_p95_ms"] = 80.0
    assert check_perf_ram_regression(base_perf, bad_perf), "failed to catch FRT p95 regression"

    bad_ram = json.loads(json.dumps(base_perf))
    bad_ram["workloads"][0]["mem_peak_kib"] = 35 * 1024
    assert check_perf_ram_regression(base_perf, bad_ram), "failed to catch Peak RSS regression"

    bad_sha = json.loads(json.dumps(base_perf))
    bad_sha["workloads"][0]["fixture_sha256"] = "deadbeef"
    assert check_perf_ram_regression(base_perf, bad_sha), "failed to catch fixture SHA mismatch"

    print("[PASS] GATE-SELFTEST: injected WPT, denominator, FRT p95, Peak RSS, and SHA regressions all rejected")
    return 0


def run_cmd(label: str, cmd: list[str]) -> tuple[bool, str]:
    p = subprocess.run(cmd, cwd=str(ROOT), capture_output=True, text=True)
    ok = (p.returncode == 0)
    detail = (p.stdout + "\n" + p.stderr).strip().splitlines()[-1] if (p.stdout or p.stderr) else f"rc={p.returncode}"
    print(f"[{'PASS' if ok else 'FAIL'}] {label}: {detail}")
    return ok, detail


def main() -> int:
    ap = argparse.ArgumentParser(description="Hokka v0.6.2 regression gate (#68)")
    ap.add_argument("--self-test", action="store_true", help="Run injected-regression self-tests")
    ap.add_argument("--wpt-baseline", default="", help="Baseline WPT JSON report")
    ap.add_argument("--wpt-candidate", default="", help="Candidate WPT JSON report")
    ap.add_argument("--perf-baseline", default="", help="Baseline corpus-bench JSON")
    ap.add_argument("--perf-candidate", default="", help="Candidate corpus-bench JSON")
    ap.add_argument("--out", default="build/regression-gate-report.json", help="Output gate report JSON")
    args = ap.parse_args()

    if args.self_test:
        return run_self_test()

    checks = [
        ("citations", ["python3", "tools/check-citations.py"]),
        ("engine_judges", ["python3", "tests/judges/run_judges.py"]),
        ("m2_net", ["python3", "tests/judges/m2_net_judge.py"]),
        ("m3_live_dom", ["python3", "tests/judges/m3_live_dom_judge.py"]),
        ("m4_lifecycle", ["python3", "tests/judges/m4_lifecycle_judge.py"]),
        ("typography_51", ["python3", "tests/judges/typography_judge.py"]),
        ("security_sandbox_19", ["python3", "tests/judges/security_sandbox_judge.py"]),
        ("v8_judge", ["make", "v8-judge"]),
    ]
    all_ok = True
    results = {}
    for name, cmd in checks:
        ok, detail = run_cmd(name, cmd)
        results[name] = {"pass": ok, "detail": detail}
        if not ok:
            all_ok = False

    if WPT_DIR.exists():
        st = subprocess.check_output(["git", "-C", str(WPT_DIR), "status", "--short"], text=True).strip()
        wpt_clean = (st == "")
        results["wpt_upstream_unmodified"] = {"pass": wpt_clean, "detail": "clean" if wpt_clean else st[:200]}
        if not wpt_clean:
            all_ok = False
            print(f"[FAIL] wpt_upstream_unmodified: {st[:200]}")

    if args.wpt_baseline and args.wpt_candidate:
        bp, cp = Path(args.wpt_baseline), Path(args.wpt_candidate)
        if not bp.is_file() or not cp.is_file():
            errs = ["missing WPT baseline or candidate artifact"]
        else:
            errs = check_wpt_regression(json.loads(bp.read_text()), json.loads(cp.read_text()))
        results["wpt_regression_gate"] = {"pass": not errs, "errors": errs}
        if errs:
            all_ok = False
            print(f"[FAIL] wpt_regression_gate: {errs}")
        else:
            print("[PASS] wpt_regression_gate")

    if args.perf_baseline and args.perf_candidate:
        bp, cp = Path(args.perf_baseline), Path(args.perf_candidate)
        if not bp.is_file() or not cp.is_file():
            errs = ["missing perf baseline or candidate artifact"]
        else:
            errs = check_perf_ram_regression(json.loads(bp.read_text()), json.loads(cp.read_text()))
        results["perf_ram_regression_gate"] = {"pass": not errs, "errors": errs}
        if errs:
            all_ok = False
            print(f"[FAIL] perf_ram_regression_gate: {errs}")
        else:
            print("[PASS] perf_ram_regression_gate")

    sysname = platform.system()
    native_scope = {
        "host_platform": sysname,
        "native_macos": "AVAILABLE" if sysname == "Darwin" else "BLOCKED (no macOS host)",
        "native_windows": "AVAILABLE" if sysname == "Windows" else "BLOCKED (no Windows host)",
    }
    report = {
        "git_sha": subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip(),
        "overall_pass": all_ok,
        "native_scope": native_scope,
        "results": results,
    }
    out_p = ROOT / args.out
    out_p.parent.mkdir(parents=True, exist_ok=True)
    out_p.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Gate report -> {out_p} (overall_pass={all_ok})")
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
