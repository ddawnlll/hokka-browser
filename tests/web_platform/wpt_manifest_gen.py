#!/usr/bin/env python3
# ============================================================================
# tests/web_platform/wpt_manifest_gen.py — v0.7.1 WPT manifest generator
# ============================================================================
#
# WHY
#   v0.7.1 measures conformance against pinned upstream WPT (7901dcf).
#   The shipped tests/web_platform/wpt_manifest.json covers only 45 testharness files;
#   tests/web_platform/v062_wpt_manifest.json froze 38 suites but is unused. This
#   generator derives the v0.7.1 baseline manifest deterministically from
#   the pinned checkout so coverage is auditable, never hand-picked to
#   inflate pass rates.
#
# WHAT
#   - Full inventory of encoding/, url/, html/, dom/, css/ at the pin.
#   - Baseline selection: every testharness .html, every .any.js (window
#     global only; worker/serviceworker variants reported NOT RUN), every
#     .window.js under dom/html/url, plus reftest strata (deterministic
#     stride sample per css/* and html/rendering + html/semantics/forms)
#     and all *-crash.html under the five trees.
#   - Files the runner cannot execute are listed under `not_run` with a
#     reason instead of silently disappearing (brief requirement).
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
WPT_DIR = (ROOT / ".toolchain" / "wpt").resolve()
OUT = ROOT / "tests" / "web_platform" / "wpt071_manifest.json"

TREES = ["encoding", "url", "html", "dom", "css"]
TH_RE = re.compile(r"(?:src=[\"']?/resources/testharness\.js|resources/testharness\.js)")
REF_RE = re.compile(r"<link[^>]+rel=[\"']?(?:match|mismatch)", re.I)

# Stratum sizes for reftests (deterministic stride sample; see README in
# docs/evidence/wpt-071/). Total baseline runtime budget ~35 min.
REF_STRATA = {
    "css/css-align": 6, "css/css-backgrounds": 10, "css/css-borders": 6,
    "css/css-box": 6, "css/css-cascade": 8, "css/css-color": 8,
    "css/css-color-adjust": 6, "css/css-conditional": 8, "css/css-display": 8,
    "css/css-flexbox": 12, "css/css-fonts": 8, "css/css-grid": 8,
    "css/css-images": 6, "css/css-masking": 6, "css/css-overflow": 10,
    "css/css-position": 8, "css/css-pseudo": 6, "css/css-sizing": 10,
    "css/css-syntax": 8, "css/css-tables": 8, "css/css-text": 10,
    "css/css-ui": 8, "css/css-values": 8, "css/css-variables": 8,
    "css/css-writing-modes": 6, "css/selectors": 8,
    "css/CSS2": 12,
    "html/rendering": 10, "html/semantics/forms": 8,
}


def stride_sample(items: list[str], n: int) -> list[str]:
    """Deterministic evenly-spaced sample (sorted input)."""
    if len(items) <= n:
        return items
    step = len(items) / n
    out, used = [], set()
    for i in range(n):
        idx = int(i * step)
        while idx in used and idx < len(items) - 1:
            idx += 1
        used.add(idx)
        out.append(items[idx])
    return sorted(set(out))


def classify(p: Path, rel: str) -> str:
    name = p.name
    if name.endswith("-crash.html") or "/crashtests/" in rel:
        return "crashtest"
    if name.endswith(".any.js"):
        return "any"
    if name.endswith(".window.js"):
        return "window"
    if name.endswith(".worker.js"):
        return "worker"
    if p.suffix.lower() in (".html", ".htm", ".xhtml"):
        head = p.read_text(encoding="utf-8", errors="ignore")[:20000]
        if REF_RE.search(head):
            return "reftest"
        if TH_RE.search(head):
            return "testharness"
        return "other"
    return "other"


def any_globals(p: Path) -> list[str]:
    head = p.read_text(encoding="utf-8", errors="ignore")[:2000]
    m = re.search(r"META:\s*global=([^\s]+)", head)
    if not m:
        return ["window"]  # wptserve default variant set includes window
    return [g.strip() for g in m.group(1).split(",") if g.strip()]


def main() -> int:
    wpt_commit = subprocess.check_output(
        ["git", "-C", str(WPT_DIR), "rev-parse", "HEAD"], text=True).strip()
    inventory: dict[str, dict] = {}
    suites: dict[str, dict] = {}
    reftests: dict[str, dict] = {}
    not_run: list[dict] = []

    for tree in TREES:
        base = WPT_DIR / tree
        files = sorted(p for p in base.rglob("*") if p.is_file())
        counts = {"testharness_html": 0, "any_js": 0, "window_js": 0,
                  "worker_js": 0, "reftest_html": 0, "crash_html": 0,
                  "other_html": 0}
        th_list, crash_list = [], []
        ref_by_area: dict[str, list[str]] = {}
        for p in files:
            rel = p.relative_to(WPT_DIR).as_posix()
            kind = classify(p, rel)
            if kind == "testharness":
                counts["testharness_html"] += 1
                th_list.append(rel)
            elif kind == "any":
                counts["any_js"] += 1
                globals_ = any_globals(p)
                if "window" in globals_:
                    # .any.js -> served variant is <name>.any.html
                    # (wptserve convention: strip only the trailing .js).
                    th_list.append(rel[:-len(".js")] + ".html")
                else:
                    not_run.append({"file": rel, "reason":
                                    f"no window variant (globals={','.join(globals_)})"})
                for g in globals_:
                    if g != "window":
                        not_run.append({"file": f"{rel}#{g}", "reason":
                                        f"worker/serviceworker variant not supported by runner"})
            elif kind == "window":
                counts["window_js"] += 1
                if tree in ("dom", "html", "url"):
                    th_list.append(rel[:-len(".js")] + ".html")
            elif kind == "worker":
                counts["worker_js"] += 1
                not_run.append({"file": rel, "reason": "worker variant not supported by runner"})
            elif kind == "reftest":
                counts["reftest_html"] += 1
                area = "/".join(rel.split("/")[:2]) if tree == "css" else (
                    "html/rendering" if rel.startswith("html/rendering/")
                    else "html/semantics/forms" if rel.startswith("html/semantics/forms/")
                    else "other")
                if area in REF_STRATA:
                    ref_by_area.setdefault(area, []).append(rel)
                else:
                    not_run.append({"file": rel, "reason": "reftest outside baseline strata"})
            elif kind == "crashtest":
                counts["crash_html"] += 1
                crash_list.append(rel)
            elif kind == "other" and p.suffix.lower() in (".html", ".htm", ".xhtml"):
                counts["other_html"] += 1
        inventory[tree] = counts
        suites[f"{tree}_testharness"] = {
            "label": f"WPT {tree}/ (testharness, v0.7.1 baseline)",
            "files": sorted(th_list),
        }
        if crash_list:
            (suites if tree == "css" else suites).setdefault(
                f"{tree}_crashtests", {})  # placeholder replaced below
            suites[f"{tree}_crashtests"] = {
                "label": f"WPT {tree}/ (crashtests, v0.7.1 baseline)",
                "files": sorted(crash_list),
                "kind": "crashtest",
            }
        for area, items in sorted(ref_by_area.items()):
            key = "reftest_" + area.replace("/", "_").replace("-", "_").lower()
            reftests[key] = {
                "label": f"WPT {area}/ (reftests, v0.7.1 baseline)",
                "files": stride_sample(sorted(items), REF_STRATA[area]),
                "stratum_size": REF_STRATA[area],
                "stratum_total": len(items),
            }

    manifest = {
        "schema": "hokka.wpt-manifest/v2",
        "wpt_commit": wpt_commit,
        "version": "v0.7.1-baseline",
        "description": (
            "Deterministic v0.7.1 baseline derived from pinned WPT "
            f"{wpt_commit}: all testharness .html + window-variant .any.js "
            "+ .window.js under encoding/url/html/dom/css, stride-sampled "
            "reftest strata, all *-crash.html. Generated by "
            "tests/web_platform/wpt_manifest_gen.py; do not hand-edit."),
        "generator": "tests/web_platform/wpt_manifest_gen.py",
        "suites": suites,
        "reftests": reftests,
        "inventory": inventory,
        "not_run": sorted(not_run, key=lambda x: x["file"]),
    }
    payload = json.dumps(manifest, indent=1, sort_keys=True) + "\n"
    manifest["manifest_sha256"] = hashlib.sha256(payload.encode()).hexdigest()
    OUT.write_text(json.dumps(manifest, indent=1, sort_keys=True) + "\n", encoding="utf-8")
    total_th = sum(len(s["files"]) for s in suites.values() if s.get("kind") != "crashtest")
    total_ref = sum(len(s["files"]) for s in reftests.values())
    total_crash = sum(len(s["files"]) for s in suites.values() if s.get("kind") == "crashtest")
    print(f"wrote {OUT}")
    print(f"testharness files={total_th} reftests={total_ref} crashtests={total_crash} "
          f"not_run_entries={len(manifest['not_run'])}")
    for t, c in inventory.items():
        print(f"  {t}: {c}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
