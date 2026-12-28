#!/usr/bin/env python3
# ============================================================================
# tests/web_platform/wpt_cluster.py — v0.7.1 failure clustering + development queue
# ============================================================================
#
# WHY
#   Phase 4 of the v0.7.1 brief: cluster baseline failures by shared root
#   cause, map to spec/issue, and emit a machine-readable durable queue.
#   Clusters must separate RUNNER limitations from browser failures.
#
# WHAT
#   Reads a wpt_runner.py report JSON and emits:
#     - wpt-clusters.json   (clustered failures with counts + samples)
#     - wpt-queue.json      (prioritised work items: unlock count, spec,
#                            suggested_labels, repro command)
#   Deterministic: sorted keys, stable ordering, no timestamps inside
#   clusters (timestamps live in the queue header only).
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent

# (regex on message, cluster id, spec ref, labels)
RULES = [
    (r"is not a function", "missing-js-function", "WHATWG HTML / DOM", ["P1", "core"]),
    (r"is not a constructor", "missing-js-constructor", "WHATWG HTML / DOM", ["P1", "core"]),
    (r"is not defined", "missing-js-global", "WHATWG HTML / DOM", ["P1", "core"]),
    (r"cannot read propert|reading '", "missing-js-property", "WHATWG HTML / DOM", ["P1", "core"]),
    (r"getContext is not a function|canvas", "missing-canvas2d", "WHATWG HTML §4.12.5", ["P2", "core"]),
    (r"attachShadow|shadowRoot|ShadowRoot", "missing-shadow-dom", "WHATWG DOM §shadow", ["P1", "core"]),
    (r"iframe|contentWindow|contentDocument", "missing-iframe", "WHATWG HTML §iframes", ["P1", "core"]),
    (r"Worker|dedicatedworker", "missing-worker", "WHATWG HTML §workers", ["P2", "core"]),
    (r"assert_equals:.*expected", "value-mismatch", "see failing file", ["correctness", "core"]),
    (r"assert_true|assert_false", "boolean-assertion", "see failing file", ["correctness", "core"]),
    (r"assert_throws", "expected-throw-missing", "see failing file", ["correctness", "core"]),
    (r"Test timed out|timed out", "harness-timeout", "testharness.js", ["correctness", "core"]),
]

SPEC_BY_AREA = {
    "encoding": "Encoding Standard (WHATWG)",
    "url": "URL Standard (WHATWG)",
    "html": "HTML Standard (WHATWG)",
    "dom": "DOM Standard (WHATWG)",
    "css": "CSS (W3C/WHATWG)",
}


def area_of(path: str) -> str:
    return path.split("/", 1)[0] if "/" in path else "other"


def cluster_id(msg: str | None) -> str:
    if not msg:
        return "unknown-failure"
    for pat, cid, _spec, _labels in RULES:
        if re.search(pat, msg):
            return cid
    return "other-failure"


def main() -> int:
    ap = argparse.ArgumentParser(description="Cluster WPT failures + emit dev queue")
    ap.add_argument("report", help="wpt_runner.py report JSON")
    ap.add_argument("--out-dir", default="build/wpt071", help="Output directory")
    args = ap.parse_args()

    report = json.loads(Path(args.report).read_text(encoding="utf-8"))
    clusters: dict[str, dict] = {}

    def add(cid: str, area: str, sample_file: str, sample_name: str, msg: str | None):
        c = clusters.setdefault(cid, {
            "cluster": cid, "count": 0, "areas": Counter(),
            "files": set(), "samples": [],
        })
        c["count"] += 1
        c["areas"][area] += 1
        c["files"].add(sample_file)
        if len(c["samples"]) < 8:
            c["samples"].append({"file": sample_file, "subtest": sample_name,
                                 "message": (msg or "")[:300]})

    # --- testharness subtest failures ---
    # NOTE: the runner's summarize_suite caps failure_samples at 20 per
    # suite and top_missing_apis at 12 — cluster counts from those fields
    # are lower bounds. Per-file harness statuses below are exact.
    for s in report.get("suites", []):
        # suites[] in the report carries only samples; per-file harness
        # crashes/timeouts and missing APIs are the durable signals. Full
        # per-subtest rows live in files[] summaries only by design of the
        # runner report shape; use failure_samples + missing APIs.
        for fs in s.get("failure_samples", []):
            add(cluster_id(fs.get("message")), area_of(fs.get("file", "")),
                fs.get("file", ""), fs.get("subtest", ""), fs.get("message"))
        for api, n in s.get("top_missing_apis", []):
            cid = f"missing-api:{api}"
            for _ in range(int(n)):
                add(cid, "testharness", s.get("suite", ""), api, f"{api} missing")
        for f in s.get("files", []):
            hs = f.get("hokka_harness", "")
            if hs in ("CRASH", "RUNNER_TIMEOUT", "RUNNER_ERROR"):
                add(f"harness-{hs.lower()}", area_of(f.get("file", "")),
                    f.get("file", ""), hs, f.get("hokka_message"))

    # --- reftest failures ---
    for rs in report.get("reftest_suites", []):
        for case in rs.get("cases", []):
            st = case.get("status", "")
            if st == "FAIL":
                add("reftest-pixel-mismatch", area_of(case.get("file", "")),
                    case.get("file", ""), st, f"diff_pixels={case.get('diff_pixels')}")
            elif st in ("RUNNER_ERROR", "INFRA_ERROR"):
                add("reftest-runner-error", area_of(case.get("file", "")),
                    case.get("file", ""), st, case.get("detail"))

    # --- crashtest failures ---
    for cs in report.get("crashtest_suites", []):
        for case in cs.get("cases", []):
            st = case.get("status", "")
            if st == "CRASH":
                add("crashtest-crash", area_of(case.get("file", "")),
                    case.get("file", ""), st, f"rc={case.get('rc')}")
            elif st == "FAIL":
                add("crashtest-fail", area_of(case.get("file", "")),
                    case.get("file", ""), st, f"rc={case.get('rc')}")

    cluster_list = []
    for cid, c in sorted(clusters.items(), key=lambda kv: -kv[1]["count"]):
        top_area = c["areas"].most_common(1)[0][0] if c["areas"] else "other"
        cluster_list.append({
            "cluster": cid,
            "count": c["count"],
            "areas": dict(c["areas"]),
            "files_affected": len(c["files"]),
            "spec": SPEC_BY_AREA.get(top_area, "see samples"),
            "samples": c["samples"],
        })

    queue_items = []
    for i, c in enumerate(cluster_list):
        areas = c["areas"] if isinstance(c["areas"], dict) else {}
        top_area = max(areas, key=lambda k: areas[k]) if areas else "other"
        queue_items.append({
            "rank": i + 1,
            "cluster": c["cluster"],
            "unlock_estimate": c["count"],
            "files_affected": c["files_affected"],
            "spec": c["spec"],
            "area": top_area,
            "first_sample": c["samples"][0] if c["samples"] else None,
            "repro": (f"python3 tests/web_platform/wpt_runner.py --hokka-only "
                      f"--suite <suite> --manifest tests/web_platform/wpt071_manifest.json "
                      f"# then open the file in first_sample"),
        })

    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    clusters_out = {
        "schema": "hokka.wpt-clusters/v1",
        "wpt_commit": report.get("wpt_commit_full") or report.get("wpt_commit"),
        "hokka_commit": report.get("hokka_commit"),
        "manifest_sha256": report.get("manifest_sha256"),
        "execution_summary": report.get("execution_summary"),
        "clusters": cluster_list,
    }
    queue_out = {
        "schema": "hokka.wpt-queue/v1",
        "generated_from": str(args.report),
        "wpt_commit": report.get("wpt_commit_full") or report.get("wpt_commit"),
        "hokka_commit": report.get("hokka_commit"),
        "items": queue_items,
    }
    (out_dir / "wpt-clusters.json").write_text(
        json.dumps(clusters_out, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    (out_dir / "wpt-queue.json").write_text(
        json.dumps(queue_out, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    print(f"clusters={len(cluster_list)} -> {out_dir}/wpt-clusters.json + wpt-queue.json")
    for c in cluster_list[:20]:
        print(f"  {c['count']:6d}  {c['cluster']}  files={c['files_affected']} areas={c['areas']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
