#!/usr/bin/env python3
# ============================================================================
# tests/judges/image_display_decode_judge.py — display-sized image decode judge (#127)
# ============================================================================
#
# WHY
#   #127 must prove that decode follows the CSS display box and DPR, not the
#   source dimensions, without trading image quality for a smaller buffer.
#
# WHAT
#   Runs build/hokka --image-mem with and without sized decode, checks ledger
#   invariants and decoded dimensions, compares decoded PPMs against frozen
#   area-scaled references, and writes raw evidence under
#   docs/evidence/issue-127/.
#
# WHERE
#   make image-display-judge ──runs──▶ this file
#   tests/fixtures/image_display/reference/*.ppm ──read──▶ visual comparison
#
# INVARIANTS
#   - No upscaling: decoded dimensions never exceed intrinsic dimensions.
#   - Display target = CSS box * DPR, packed by hokka_image_target_size().
#   - CSS background images stay intrinsic until a later residency issue.
#
# MONOGRAPH   [M:I1] [M:I6] [M:M1c]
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
REFERENCE = ROOT / "tests" / "fixtures" / "image_display" / "reference"
REF_MANIFEST = ROOT / "tests" / "fixtures" / "image_display" / "manifest.json"
EVIDENCE = ROOT / "docs" / "evidence" / "issue-127"
RUNS = 20
WIDTH, HEIGHT = 900, 700

# (name, page, dpr, adopted, resident bytes, first decoded dims, reference ppm)
FIXTURES = [
    ("hero_png_1x", "hero_png.html", 1.0, 1, 480_000, (400, 300), "hero_png.ppm"),
    ("hero_png_2x", "hero_png.html", 2.0, 1, 1_920_000, (800, 600), "hero_png_2x.ppm"),
    ("hero_jpeg_1x", "hero_jpeg.html", 1.0, 1, 480_000, (400, 300), "hero_jpeg.ppm"),
    ("hero_jpeg_2x", "hero_jpeg.html", 2.0, 1, 1_920_000, (800, 600), "hero_jpeg_2x.ppm"),
    ("alpha", "alpha.html", 1.0, 1, 480_000, (400, 300), None),
    ("repeated", "repeated.html", 1.0, 12, 12_014_336, (400, 300), None),
    ("offscreen_many", "offscreen_many.html", 1.0, 13, 12_284_336, (400, 300), None),
    ("scroll", "scroll.html", 1.0, 10, 10_485_760, (512, 512), None),
    ("sprite", "sprite.html", 1.0, 4, 16_777_216, (1024, 1024), None),
    ("text_only", "text_only.html", 1.0, 0, 0, None, None),
    ("exif_rot", "tests/fixtures/image_display/exif_hero.html", 1.0, 1, 480_000, (400, 300), "exif_rot_400x300.ppm"),
    ("width_only", "tests/fixtures/image_display/width_only.html", 1.0, 1, 480_000, (400, 300), "hero_jpeg.ppm"),
]
BASELINE = ("hero_jpeg_2x_intrinsic", "hero_jpeg.html", 2.0, 1, 48_000_000, (4000, 3000), None)


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def percentile(values, pct):
    if not values:
        return 0.0
    ordered = sorted(values)
    idx = max(0, min(len(ordered) - 1, int((pct / 100.0) * len(ordered) + 0.999999) - 1))
    return ordered[idx]


def repo_metadata():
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


def verify_references():
    errs = []
    if not REF_MANIFEST.is_file():
        return ["missing tests/fixtures/image_display/manifest.json"]
    manifest = json.loads(REF_MANIFEST.read_text())
    for name, entry in manifest.get("files", {}).items():
        path = REFERENCE / name
        if not path.is_file():
            errs.append(f"missing reference: {name}")
        elif path.stat().st_size != entry["bytes"] or sha256_file(path) != entry["sha256"]:
            errs.append(f"reference drift: {name}")
    return errs


def read_ppm(path: Path):
    data = path.read_bytes()
    if not data.startswith(b"P6\n"):
        raise ValueError(f"not a P6 PPM: {path}")
    parts = data.split(b"\n", 3)
    if len(parts) != 4:
        raise ValueError(f"truncated PPM: {path}")
    w, h = (int(v) for v in parts[1].split())
    pixels = parts[3]
    if len(pixels) != w * h * 3:
        raise ValueError(f"pixel length mismatch: {path}")
    return w, h, pixels


def ppm_diff(a: Path, b: Path):
    wa, ha, pa = read_ppm(a)
    wb, hb, pb = read_ppm(b)
    if (wa, ha) != (wb, hb):
        return {"dims": [wa, ha, wb, hb], "error": "dimension mismatch"}
    deltas = [abs(pa[i] - pb[i]) for i in range(len(pa))]
    n = len(deltas)
    return {
        "mean": sum(deltas) / n,
        "p99": percentile(deltas, 99),
        "p999": percentile(deltas, 99.9),
        "max": max(deltas),
        "over8_pct": 100.0 * sum(1 for d in deltas if d > 8) / n,
    }


def run_once(page: str, dpr: float, dump: Path, no_sized: bool):
    scene = dump.with_suffix(".scene.ppm")
    page_path = (ROOT / page) if page.startswith("tests/fixtures/") else (CORPUS / page)
    cmd = [str(CLI), "--image-mem", str(page_path), "--width", str(WIDTH),
           "--height", str(HEIGHT), "--dpr", str(dpr), "--dump-decoded", str(dump)]
    if no_sized:
        cmd.append("--no-sized-decode")
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=120)
    if proc.returncode != 0:
        raise RuntimeError(f"exit {proc.returncode}: {proc.stderr[-400:]}")
    data = json.loads(proc.stdout)
    return data, scene


def check_run(expect, data, dump: Path, ref_name, no_sized=False):
    name, page, dpr, adopted_n, resident, dims, _ = expect
    errs = []
    stats = data["image_stats"]
    images = data["images"]
    adopted = [im for im in images if im["img_id"] > 0 and not im["failed"]]
    if data.get("mode") != "image-mem":
        errs.append("mode is not image-mem")
    if abs(float(data.get("device_pixel_ratio", 0)) - dpr) > 1e-6:
        errs.append(f"dpr mismatch: {data.get('device_pixel_ratio')} != {dpr}")
    jobs = data.get("jobs", {})
    if jobs.get("attempted") != jobs.get("total"):
        errs.append("jobs attempted != total")
    if jobs.get("failed") != sum(1 for im in images if im["failed"]):
        errs.append("jobs failed != failed image rows")
    if stats["resident_bytes"] != sum(im["decoded_bytes"] for im in adopted):
        errs.append("resident_bytes != sum(adopted decoded_bytes)")
    if stats["table_count"] != len(adopted) or stats["table_count"] != adopted_n:
        errs.append(f"adopted {stats['table_count']} != {len(adopted)}/{adopted_n}")
    if stats["resident_bytes"] != resident:
        errs.append(f"resident {stats['resident_bytes']} != expected {resident}")
    if stats["decode_failures"] != 0:
        errs.append(f"decode failures: {stats['decode_failures']}")
    if data["recovery"]["resident_bytes"] != 0:
        errs.append("recovery did not release adopted images")
    if len(data.get("samples", [])) < 1:
        errs.append("no memory samples")
    if dims is not None:
        if not adopted:
            errs.append("no adopted image to check dimensions")
        elif (adopted[0]["decoded_w"], adopted[0]["decoded_h"]) != dims:
            errs.append(f"decoded dims {(adopted[0]['decoded_w'], adopted[0]['decoded_h'])} != {dims}")
        if not no_sized and adopted and (adopted[0]["decoded_w"] > adopted[0]["nat_w"] or
                                         adopted[0]["decoded_h"] > adopted[0]["nat_h"]):
            errs.append("decoded variant upscaled beyond intrinsic size")
        for im in adopted:
            target = (im["decoded_w"], im["decoded_h"])
            if target[0] <= 0 or target[1] <= 0:
                errs.append("zero decoded dimension")
    if name == "text_only":
        if images or stats["decode_count"] != 0:
            errs.append("text-only control performed image decode work")
    elif stats["inflight_peak_bytes"] <= 0:
        errs.append("no transient decode peak recorded")
    if name == "sprite":
        # Background images have no DOM box yet; intrinsic decode is the honest
        # current state and #128/#129 own their reduction.
        if stats["resident_bytes"] != 16_777_216:
            errs.append("background sprite unexpectedly changed residency")
    if ref_name:
        w, h, _ = read_ppm(dump)
        if dims is not None and (w, h) != dims:
            errs.append(f"dump dimensions {(w, h)} != {dims}")
        diff = ppm_diff(dump, REFERENCE / ref_name)
        if "error" in diff:
            errs.append(diff["error"])
        else:
            if diff["mean"] > 2.0:
                errs.append(f"visual mean delta {diff['mean']:.3f} > 2.0")
            if diff["p99"] > 16:
                errs.append(f"visual p99 delta {diff['p99']} > 16")
            if diff["p999"] > 128:
                errs.append(f"visual p99.9 delta {diff['p999']} > 128")
        data["visual"] = diff
    return errs


def aggregate(metrics):
    keys = ["resident_bytes", "resident_peak_bytes", "inflight_peak_bytes",
            "owned_peak_bytes", "rss_steady_kib", "decode_us", "load_us",
            "visual_mean", "visual_p99", "visual_max"]
    out = {"runs": len(metrics)}
    for key in keys:
        values = [float(m[key]) for m in metrics if m.get(key) is not None]
        if not values:
            out[key] = None
            continue
        out[key] = {"p50": statistics.median(values), "p95": percentile(values, 95),
                    "peak": max(values), "min": min(values)}
    return out


def main() -> int:
    ap = argparse.ArgumentParser(description="Hokka #127 display-sized decode judge")
    ap.add_argument("--runs", type=int, default=RUNS)
    ap.add_argument("--out", default=str(EVIDENCE))
    args = ap.parse_args()
    runs = max(1, args.runs)
    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    errors = verify_references()
    if not CLI.is_file():
        print(f"error: missing {CLI}; run make cli", file=sys.stderr)
        return 2

    meta = repo_metadata()
    all_metrics = []
    aggregates = {}
    ppms = {}

    with tempfile.TemporaryDirectory(prefix="hokka-display-") as td:
        td = Path(td)
        for expect in FIXTURES:
            name, page, dpr, adopted_n, resident, dims, ref_name = expect
            fixture_metrics = []
            for i in range(runs):
                dump = td / f"{name}_{i}.ppm"
                try:
                    data, _ = run_once(page, dpr, dump, no_sized=False)
                except Exception as exc:
                    errors.append(f"{name} run {i}: {exc}")
                    break
                errs = check_run(expect, data, dump, ref_name)
                errors.extend(f"{name} run {i}: {e}" for e in errs)
                stats = data["image_stats"]
                visual = data.get("visual") or {}
                metric = {
                    "fixture": name, "run": i, "dpr": dpr,
                    "resident_bytes": stats["resident_bytes"],
                    "resident_peak_bytes": stats["resident_peak_bytes"],
                    "inflight_peak_bytes": stats["inflight_peak_bytes"],
                    "owned_peak_bytes": stats["owned_peak_bytes"],
                    "rss_steady_kib": data["steady"]["rss_kib"],
                    "decode_us": data["decode_us"],
                    "load_us": data["load_us"],
                    "decoded_w": data["images"][0]["decoded_w"] if data["images"] else 0,
                    "decoded_h": data["images"][0]["decoded_h"] if data["images"] else 0,
                    "visual_mean": visual.get("mean"),
                    "visual_p99": visual.get("p99"),
                    "visual_max": visual.get("max"),
                }
                fixture_metrics.append(metric)
                all_metrics.append(metric)
            if fixture_metrics:
                aggregates[name] = aggregate(fixture_metrics)
                if ref_name:
                    ppms[name] = sha256_file(td / f"{name}_0.ppm")

        # Baseline comparator: the same binary with sized decode disabled.
        base_metrics = []
        for i in range(runs):
            dump = td / f"baseline_{i}.ppm"
            try:
                data, _ = run_once(BASELINE[1], BASELINE[2], dump, no_sized=True)
            except Exception as exc:
                errors.append(f"baseline run {i}: {exc}")
                break
            errs = check_run(BASELINE, data, dump, None, no_sized=True)
            errors.extend(f"baseline run {i}: {e}" for e in errs)
            stats = data["image_stats"]
            base_metrics.append({
                "fixture": BASELINE[0], "run": i, "dpr": BASELINE[2],
                "resident_bytes": stats["resident_bytes"],
                "inflight_peak_bytes": stats["inflight_peak_bytes"],
                "rss_steady_kib": data["steady"]["rss_kib"],
                "decode_us": data["decode_us"],
            })

    baseline = aggregate(base_metrics) if base_metrics else None
    if baseline and "hero_jpeg_2x" in aggregates:
        before = baseline["resident_bytes"]["p50"]
        after = aggregates["hero_jpeg_2x"]["resident_bytes"]["p50"]
        reduction = 100.0 * (before - after) / before if before else 0.0
        if reduction < 90.0:
            errors.append(f"resident reduction {reduction:.1f}% < 90%")
    else:
        reduction = 0.0

    report = {
        "issue": 127,
        "title": "Decode at actual display resolution before allocating RGBA",
        "candidate": meta["git_sha"],
        "metadata": meta,
        "runs_per_fixture": runs,
        "overall_pass": not errors,
        "errors": errors,
        "resident_reduction_pct_at_hero_dpr2": reduction,
        "fixtures": {k: {"resident_bytes": v["resident_bytes"]["p50"],
                         "inflight_peak_bytes": v["inflight_peak_bytes"]["p50"],
                         "rss_steady_kib": v["rss_steady_kib"]["p50"],
                         "decode_us_p50": v["decode_us"]["p50"]}
                     for k, v in aggregates.items()},
        "baseline": baseline,
        "aggregates": aggregates,
        "ppm_sha256": ppms,
    }
    out_dir.joinpath("summary.json").write_text(json.dumps(report, indent=2) + "\n")
    with out_dir.joinpath("runs.jsonl").open("w") as f:
        for row in all_metrics + base_metrics:
            f.write(json.dumps(row) + "\n")
    if all_metrics:
        fields = ["fixture", "run", "dpr", "resident_bytes", "resident_peak_bytes",
                  "inflight_peak_bytes", "owned_peak_bytes", "rss_steady_kib",
                  "decode_us", "load_us", "decoded_w", "decoded_h", "visual_mean",
                  "visual_p99", "visual_max"]
        with out_dir.joinpath("summary.csv").open("w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=fields)
            writer.writeheader()
            writer.writerows(all_metrics)
    out_dir.joinpath("judge-report.json").write_text(json.dumps({
        "candidate": meta["git_sha"], "overall_pass": not errors, "errors": errors,
        "runs_per_fixture": runs, "resident_reduction_pct_at_hero_dpr2": reduction,
    }, indent=2) + "\n")

    print(f"[{'PASS' if not errors else 'FAIL'}] display-decode judge: "
          f"{len(all_metrics)} sized runs + {len(base_metrics)} baseline runs")
    for name, agg in aggregates.items():
        r = agg["resident_bytes"]
        i = agg["inflight_peak_bytes"]
        print(f"  {name:18s} resident={r['p50']/1048576:6.2f}MiB "
              f"inflight_peak={i['p50']/1048576:6.2f}MiB "
              f"rss={agg['rss_steady_kib']['p50']/1024:6.2f}MiB")
    if baseline:
        print(f"  baseline resident={baseline['resident_bytes']['p50']/1048576:6.2f}MiB "
              f"reduction={reduction:.1f}%")
    if errors:
        for e in errors[:20]:
            print(f"  error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
