#!/usr/bin/env python3
# ============================================================================
# tests/judges/image_memory_judge.py — 20-run image residency/transient judge (#126)
# ============================================================================
#
# WHY
#   Issue #126 requires measured attribution, not an assertion: decoded image
#   residency, transient decode peaks, offscreen retention and recovery must be
#   distinguished on an exact candidate SHA with a frozen corpus.
#
# WHAT
#   Verifies tests/fixtures/image_memory/manifest.json, runs `build/hokka --image-mem`
#   twenty times per fixture in fresh processes with --no-sized-decode so this
#   frozen #126 comparator always measures intrinsic decode, checks ledger invariants and
#   writes raw metrics, per-run CSV/JSONL, representative timelines, a summary,
#   and a PASS/FAIL judge report under docs/evidence/issue-126/.
#
# WHERE
#   make image-mem-judge ──runs──▶ this file
#   tools/gen-image-mem-charts.py ──reads──▶ summary.json + timelines/
#
# INVARIANTS
#   - One ledger: resident bytes must equal the sum of adopted image bytes.
#   - No hidden images: every decoded image is attributed by URL and geometry.
#   - Missing native platform is BLOCKED, never PASS.
#
# MONOGRAPH   [M:I1] [M:I8] [M:M1c]
# ============================================================================
import argparse
import csv
import hashlib
import json
import platform
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"
CORPUS = ROOT / "tests" / "fixtures" / "image_memory"
MANIFEST = CORPUS / "manifest.json"
EVIDENCE = ROOT / "docs" / "evidence" / "issue-126"
RUNS = 20

# (fixture name, page, dpr, expected adopted count, expected resident bytes)
FIXTURES = [
    ("hero_png", "hero_png.html", 1.0, 1, 48_000_000),
    ("hero_png_dpr2", "hero_png.html", 2.0, 1, 48_000_000),
    ("hero_jpeg", "hero_jpeg.html", 1.0, 1, 48_000_000),
    ("alpha", "alpha.html", 1.0, 1, 1_920_000),
    ("sprite", "sprite.html", 1.0, 4, 16_777_216),
    ("repeated", "repeated.html", 1.0, 12, 59_534_336),
    ("offscreen_many", "offscreen_many.html", 1.0, 12, 59_534_336),
    ("scroll", "scroll.html", 1.0, 10, 10_485_760),
    ("text_only", "text_only.html", 1.0, 0, 0),
]


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def percentile(values: list[float], pct: float) -> float:
    """Nearest-rank percentile; deterministic for the fixed 20-run denominator."""
    if not values:
        return 0.0
    ordered = sorted(values)
    idx = max(0, min(len(ordered) - 1, int((pct / 100.0) * len(ordered) + 0.999999) - 1))
    return ordered[idx]


def repo_metadata() -> dict:
    def run(cmd):
        try:
            return subprocess.check_output(cmd, cwd=ROOT, text=True,
                                           stderr=subprocess.DEVNULL).strip()
        except Exception:
            return "unknown"
    cpu = "unknown"
    try:
        for line in Path("/proc/cpuinfo").read_text().splitlines():
            if line.startswith("model name"):
                cpu = line.split(":", 1)[1].strip()
                break
    except Exception:
        pass
    mem_kib = 0
    try:
        for line in Path("/proc/meminfo").read_text().splitlines():
            if line.startswith("MemTotal:"):
                mem_kib = int(line.split()[1])
                break
    except Exception:
        pass
    return {
        "git_sha": run(["git", "rev-parse", "HEAD"]),
        "git_short": run(["git", "rev-parse", "--short", "HEAD"]),
        "git_branch": run(["git", "rev-parse", "--abbrev-ref", "HEAD"]),
        "goose_pin": (ROOT / "toolchain" / "goose-version.txt").read_text().strip()
        if (ROOT / "toolchain" / "goose-version.txt").is_file() else "unknown",
        "date_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "host_platform": platform.system(),
        "host_machine": platform.machine(),
        "host_release": platform.release(),
        "cpu": cpu,
        "mem_total_kib": mem_kib,
        "python": platform.python_version(),
        "cc": run(["cc", "--version"]).splitlines()[0] if run(["cc", "--version"]) else "unknown",
    }


def verify_manifest() -> tuple[dict, list[str]]:
    errs = []
    if not MANIFEST.is_file():
        return {}, ["missing tests/fixtures/image_memory/manifest.json"]
    manifest = json.loads(MANIFEST.read_text())
    for name, entry in manifest.get("files", {}).items():
        path = CORPUS / name
        if not path.is_file():
            errs.append(f"missing corpus file: {name}")
            continue
        if path.stat().st_size != entry["bytes"]:
            errs.append(f"size drift: {name}")
        if sha256_file(path) != entry["sha256"]:
            errs.append(f"sha256 drift: {name}")
    if len(manifest.get("files", {})) < len(FIXTURES):
        errs.append("manifest has fewer files than the fixture list")
    return manifest, errs


def ppm_has_variance(path: Path) -> bool:
    """Rejects an all-one-value PPM, which would otherwise be stable and non-empty."""
    data = path.read_bytes()
    if not data.startswith(b"P6\n"):
        return False
    pos = 0
    for _ in range(3):
        newline = data.find(b"\n", pos)
        if newline < 0:
            return False
        pos = newline + 1
    pixels = data[pos:]
    if len(pixels) < 3:
        return False
    step = max(1, len(pixels) // 4096)
    return len(set(pixels[::step])) > 1


def run_once(page: Path, dpr: float, ppm: Path) -> tuple[dict, str, bool]:
    cmd = [str(CLI), "--image-mem", str(page), "--width", "900", "--height", "700",
           "--dpr", str(dpr), "--ppm-out", str(ppm), "--no-sized-decode"]
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=120)
    if proc.returncode != 0:
        raise RuntimeError(f"exit {proc.returncode}: {proc.stderr[-400:]}")
    data = json.loads(proc.stdout)
    return data, sha256_file(ppm), ppm_has_variance(ppm)


def check_run(name: str, dpr: float, expect_adopted: int, expect_bytes: int,
              data: dict, ppm_sha: str, ppm_bytes: int, ppm_var: bool) -> list[str]:
    errs = []
    stats = data["image_stats"]
    images = data["images"]
    adopted = [im for im in images if im["img_id"] > 0 and not im["failed"]]
    if data.get("mode") != "image-mem":
        errs.append("mode is not image-mem")
    if abs(float(data.get("device_pixel_ratio", 0)) - dpr) > 1e-6:
        errs.append(f"dpr mismatch: {data.get('device_pixel_ratio')} != {dpr}")
    if ppm_bytes <= 0 or not ppm_sha:
        errs.append("empty PPM output")
    if not ppm_var:
        errs.append("PPM has no pixel variance")
    jobs = data.get("jobs", {})
    if jobs.get("attempted") != jobs.get("total"):
        errs.append("jobs attempted != total")
    failed_rows = sum(1 for im in images if im["failed"])
    if jobs.get("failed") != failed_rows:
        errs.append("jobs failed != failed image rows")
    if stats["resident_bytes"] != sum(im["decoded_bytes"] for im in adopted):
        errs.append("resident_bytes != sum(adopted decoded_bytes)")
    if stats["table_count"] != len(adopted):
        errs.append("table_count != adopted image count")
    if stats["resident_peak_bytes"] < stats["resident_bytes"]:
        errs.append("resident peak below steady resident")
    if stats["owned_peak_bytes"] < stats["resident_peak_bytes"]:
        errs.append("owned peak below resident peak")
    if stats["owned_peak_bytes"] < stats["inflight_peak_bytes"]:
        errs.append("owned peak below inflight peak")
    if stats["table_count"] != expect_adopted:
        errs.append(f"adopted {stats['table_count']} != expected {expect_adopted}")
    if stats["resident_bytes"] != expect_bytes:
        errs.append(f"resident {stats['resident_bytes']} != expected {expect_bytes}")
    if stats["decode_failures"] != 0:
        errs.append(f"decode failures: {stats['decode_failures']}")
    if data["recovery"]["resident_bytes"] != 0:
        errs.append("recovery did not release adopted images")
    if len(data.get("samples", [])) < 1:
        errs.append("no memory samples")
    if name == "text_only":
        if images or stats["decode_count"] != 0:
            errs.append("text-only control performed image decode work")
    else:
        if stats["inflight_peak_bytes"] <= 0:
            errs.append("no transient decode peak recorded")
        if data.get("jobs", {}).get("pending_peak", 0) <= 0:
            errs.append("no pending decode job was attributed")
    if name == "offscreen_many" and stats["budget_rejections"] < 1:
        errs.append("offscreen budget rejection was not attributed")
    if name == "hero_png_dpr2" and stats["resident_bytes"] != 48_000_000:
        errs.append("DPR 2 decode still used original-size residency unexpectedly")
    return errs


def aggregate(metrics: list[dict]) -> dict:
    keys = [
        "resident_bytes", "resident_peak_bytes", "inflight_peak_bytes",
        "owned_peak_bytes", "rss_steady_kib", "rss_recovery_kib",
        "pss_steady_kib", "private_steady_kib", "load_us", "decode_us",
        "layout_us", "draw_us", "sample_owned_peak", "sample_rss_peak_kib",
        "pending_jobs_peak",
    ]
    out = {"runs": len(metrics)}
    for key in keys:
        values = [float(m[key]) for m in metrics]
        out[key] = {
            "p50": statistics.median(values),
            "p95": percentile(values, 95),
            "peak": max(values),
            "min": min(values),
        }
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Hokka #126 image-memory judge")
    ap.add_argument("--runs", type=int, default=RUNS)
    ap.add_argument("--out", default=str(EVIDENCE))
    args = ap.parse_args()
    runs = max(1, args.runs)
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "timelines").mkdir(exist_ok=True)

    errors = []
    if not CLI.is_file():
        print(f"error: missing {CLI}; run make cli", file=sys.stderr)
        return 2
    manifest, manifest_errs = verify_manifest()
    errors.extend(manifest_errs)

    meta = repo_metadata()
    all_metrics = []
    representative = {}
    ppm_hashes = {}
    aggregates = {}

    with tempfile.TemporaryDirectory(prefix="hokka-image-mem-") as td:
        ppm = Path(td) / "frame.ppm"
        for name, page_name, dpr, expect_adopted, expect_bytes in FIXTURES:
            page = CORPUS / page_name
            if not page.is_file():
                errors.append(f"missing fixture: {page}")
                continue
            page_sha = sha256_file(page)
            fixture_metrics = []
            fixture_ppm = set()
            for i in range(runs):
                try:
                    data, ppm_sha, ppm_var = run_once(page, dpr, ppm)
                except Exception as exc:
                    errors.append(f"{name} run {i}: {exc}")
                    break
                ppm_bytes = ppm.stat().st_size if ppm.is_file() else 0
                fixture_ppm.add(ppm_sha)
                run_errs = check_run(name, dpr, expect_adopted, expect_bytes,
                                     data, ppm_sha, ppm_bytes, ppm_var)
                errors.extend(f"{name} run {i}: {e}" for e in run_errs)
                stats = data["image_stats"]
                samples = data.get("samples", [])
                metric = {
                    "fixture": name,
                    "page": page_name,
                    "page_sha256": page_sha,
                    "dpr": dpr,
                    "run": i,
                    "ppm_sha256": ppm_sha,
                    "ppm_bytes": ppm_bytes,
                    "image_count": len(data["images"]),
                    "adopted_count": stats["table_count"],
                    "onscreen_count": sum(1 for im in data["images"] if im["onscreen"]),
                    "resident_bytes": stats["resident_bytes"],
                    "resident_peak_bytes": stats["resident_peak_bytes"],
                    "inflight_peak_bytes": stats["inflight_peak_bytes"],
                    "owned_peak_bytes": stats["owned_peak_bytes"],
                    "total_decoded_bytes": stats["total_decoded_bytes"],
                    "total_encoded_bytes": stats["total_encoded_bytes"],
                    "decode_count": stats["decode_count"],
                    "decode_failures": stats["decode_failures"],
                    "budget_rejections": stats["budget_rejections"],
                    "rss_steady_kib": data["steady"]["rss_kib"],
                    "pss_steady_kib": data["steady"]["pss_kib"],
                    "private_steady_kib": data["steady"]["private_kib"],
                    "rss_recovery_kib": data["recovery"]["rss_kib"],
                    "load_us": data["load_us"],
                    "decode_us": data["decode_us"],
                    "layout_us": data["layout_us"],
                    "draw_us": data["draw_us"],
                    "sample_count": len(samples),
                    "sample_owned_peak": max((s["owned_bytes"] for s in samples), default=0),
                    "sample_rss_peak_kib": max((s["rss_kib"] for s in samples), default=0),
                    "pending_jobs_peak": data.get("jobs", {}).get("pending_peak", 0),
                    "jobs_failed": data.get("jobs", {}).get("failed", 0),
                }
                fixture_metrics.append(metric)
                all_metrics.append(metric)
                if i == 0:
                    representative[name] = data
            if len(fixture_ppm) > 1:
                errors.append(f"{name}: drawn PPM output changed across runs")
            ppm_hashes[name] = sorted(fixture_ppm)
            if fixture_metrics:
                aggregates[name] = aggregate(fixture_metrics)
                (out_dir / "timelines" / f"{name}.json").write_text(
                    json.dumps(representative[name], indent=2) + "\n")

    # Cross-fixture checks that make the baseline findings explicit.
    if "hero_png" in aggregates and "hero_png_dpr2" in aggregates:
        a = aggregates["hero_png"]["resident_bytes"]["p50"]
        b = aggregates["hero_png_dpr2"]["resident_bytes"]["p50"]
        if a != b:
            errors.append("DPR baseline changed unexpectedly; investigate before claiming display-sized decode")
        if ppm_hashes.get("hero_png") != ppm_hashes.get("hero_png_dpr2"):
            errors.append("DPR baseline PPM changed; the #126 comparator is no longer DPR-blind")
    if "offscreen_many" in aggregates:
        if aggregates["offscreen_many"]["resident_bytes"]["p50"] <= 0:
            errors.append("offscreen fixture retained no images")

    host = platform.system()
    summary = {
        "issue": 126,
        "title": "Measure and attribute decoded-image residency, transient decode peaks and scroll memory",
        "metadata": meta,
        "corpus": {
            "manifest": str(MANIFEST.relative_to(ROOT)),
            "files": manifest.get("files", {}),
            "fixtures": [
                {"name": n, "page": p, "dpr": d, "expected_adopted": a,
                 "expected_resident_bytes": b}
                for n, p, d, a, b in FIXTURES
            ],
        },
        "commands": {
            "judge": "python3 tests/judges/image_memory_judge.py",
            "fixture": "build/hokka --image-mem tests/fixtures/image_memory/<page> --width 900 --height 700 [--dpr N] --ppm-out <tmp>",
            "charts": "python3 tools/gen-image-mem-charts.py",
        },
        "runs_per_fixture": runs,
        "platforms": {
            "linux": "PASS" if host == "Linux" and not errors else
                     ("FAIL" if host == "Linux" else "BLOCKED (no Linux host in this run)"),
            "macos": "PASS" if host == "Darwin" and not errors else
                     ("FAIL" if host == "Darwin" else "BLOCKED (no macOS host in this run)"),
            "windows": "BLOCKED (no Windows host in this run)",
            "gpu_upload_retired": "NOT_APPLICABLE for per-image textures in this renderer; "
                                  "images composite into the tab surface measured by #60",
            "navigation_cancellation": "BLOCKED (macOS app path; CI build only)",
        },
        "ppm_hashes": ppm_hashes,
        "aggregates": aggregates,
        "errors": errors,
        "overall_pass": not errors,
    }
    (out_dir / "summary.json").write_text(json.dumps(summary, indent=2) + "\n")

    with (out_dir / "runs.jsonl").open("w") as f:
        for m in all_metrics:
            f.write(json.dumps(m, sort_keys=True) + "\n")
    with (out_dir / "summary.csv").open("w", newline="") as f:
        fields = ["fixture", "run", "dpr", "resident_bytes", "resident_peak_bytes",
                  "inflight_peak_bytes", "owned_peak_bytes", "rss_steady_kib",
                  "rss_recovery_kib", "load_us", "decode_us", "layout_us", "draw_us",
                  "image_count", "adopted_count", "onscreen_count", "decode_failures",
                  "budget_rejections", "pending_jobs_peak", "jobs_failed",
                  "ppm_sha256", "page_sha256"]
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        for m in all_metrics:
            w.writerow(m)

    report = {
        "issue": 126,
        "git_sha": meta["git_sha"],
        "overall_pass": not errors,
        "runs": len(all_metrics),
        "fixtures": len(aggregates),
        "errors": errors,
    }
    (out_dir / "judge-report.json").write_text(json.dumps(report, indent=2) + "\n")

    print(f"[{'PASS' if not errors else 'FAIL'}] image-memory judge: "
          f"{len(all_metrics)} runs across {len(aggregates)} fixtures")
    for name, agg in aggregates.items():
        r = agg["resident_bytes"]["p50"] / (1024 * 1024)
        i = agg["inflight_peak_bytes"]["p50"] / (1024 * 1024)
        o = agg["owned_peak_bytes"]["p50"] / (1024 * 1024)
        rss = agg["rss_steady_kib"]["p50"] / 1024
        print(f"  {name:16s} resident={r:6.1f}MiB transient={i:6.1f}MiB "
              f"owned_peak={o:6.1f}MiB rss={rss:6.1f}MiB")
    for err in errors[:20]:
        print(f"  ERROR: {err}")
    return 0 if not errors else 1


if __name__ == "__main__":
    raise SystemExit(main())
