#!/usr/bin/env python3
# ============================================================================
# judges/tier_pixel_judge.py — TIER3/TIER2 gates: pixel equality across tiers
# ============================================================================
#
# WHY
#   The TIER3 gate (#144) passes only if the CPU framebuffer tier puts the
#   same pixels on screen as Tier 1 on the rendering fixtures, and reports
#   unsupported effects instead of approximating them [M:TIER3] [M:0.5.2§10b].
#   The TIER2 gate (#145) uses the same fixtures for the OpenGL tier [M:TIER2].
#   It is the independent judge of the gate (I10): it reads only what
#   Hokka.exe wrote and decides PASS / FAIL / BLOCKED.
#
# WHAT
#   For each fixture and tier (--tiers, default gpu gl cpu) runs
#     Hokka.exe --backend <tier> --url <fixture> --tier-bench <prefix>
#   which writes <prefix>.capture.bmp (screen under the window),
#   <prefix>.frame.bmp (CPU frame handed to the tier) and <prefix>.txt.
#   Checks, per fixture:
#     1. each run opened the tier it was asked for (else BLOCKED, not PASS);
#     2. the frame is not blank (at least 2 colours);
#     3. capture == frame on each tier (the presenter changed nothing);
#     4. every tier's capture == the first tier's capture (the gates).
#   Writes <out>/report.json and <out>/report.md; exit 0 only on PASS.
#
# WHERE
#   developer shell ──runs──▶ this judge ──starts──▶ build/Hokka.exe
#   evidence: research/backend-tiers/tier3/ (default --out)
#
# INVARIANTS
#   - Exact RGB equality; no tolerance. Alpha is not on screen and is ignored.
#   - A tier that did not open is BLOCKED; BLOCKED never turns into PASS.
#   - Needs an interactive, unlocked desktop (it captures the screen).
#
# MONOGRAPH   [M:TIER3] [M:TIER2] [M:TIER1] [M:HOKKA_BACKEND] [M:0.5.2§10b]
# ============================================================================

import argparse
import json
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent

# Fixtures that render offline. Network-only fixtures are left out on purpose.
DEFAULT_FIXTURES = [
    "welcome.html", "layout_box_model.html", "bdi_inline.html",
    "text_unicode_edge.html", "text_tr_utf8.html", "select_control.html",
    "cern_home.html", "google_search_static.html", "wikipedia_wu_wei.html",
]

# Effects Tier 3 does not reproduce, reported rather than approximated (§10b).
# Both Windows tiers present the same Direct2D CPU frame, so the presenter
# itself drops nothing; the GPU-only AR-SCC direct path is not wired into the
# Windows shell, so it cannot differ there.
UNSUPPORTED_ON_TIER3 = [
    {"effect": "AR-SCC direct GPU path (hokka_wgpu_present_ar_scc)",
     "status": "not wired in the Windows shell; both tiers use the CPU raster"},
]


# Reads a bottom-up 24-bit BMP as top-down rows of RGB bytes.
def read_bmp24(path):
    data = path.read_bytes()
    off = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    if bpp != 24 or h <= 0:
        raise ValueError(f"{path.name}: expected bottom-up 24-bit BMP")
    row = (w * 3 + 3) & ~3
    rows = [data[off + y * row: off + y * row + w * 3] for y in range(h)]
    return w, h, rows[::-1]


# Number of differing pixels between two same-size images, and the first one.
def diff_pixels(a, b):
    count, first = 0, None
    for y, (ra, rb) in enumerate(zip(a[2], b[2])):
        if ra == rb:
            continue
        for x in range(a[0]):
            if ra[x * 3: x * 3 + 3] != rb[x * 3: x * 3 + 3]:
                count += 1
                if first is None:
                    first = [x, y, ra[x * 3: x * 3 + 3][::-1].hex(), rb[x * 3: x * 3 + 3][::-1].hex()]
    return count, first


# Parses the key=value lines of a --tier-bench .txt record.
def read_record(path):
    rec = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        for part in line.split(" "):
            if "=" in part:
                k, v = part.split("=", 1)
                rec.setdefault(k, v)
        if line.startswith(("frame_ms", "raster_ms", "present_ms")):
            name = line.split(" ", 1)[0]
            rec[name] = dict(p.split("=") for p in line.split(" ")[1:])
    return rec


# Runs one fixture on one tier; returns (exit code, record or None).
def run_tier(exe, fixture, tier, prefix):
    cmd = [str(exe), "--backend", tier, "--url", str(fixture), "--tier-bench", str(prefix)]
    try:
        rc = subprocess.run(cmd, timeout=120).returncode
    except subprocess.TimeoutExpired:
        return "timeout", None
    txt = Path(str(prefix) + ".txt")
    return rc, (read_record(txt) if txt.exists() else None)


# Judges one fixture; returns its verdict dict.
def judge_fixture(exe, out, name, tiers):
    fixture = ROOT / "tests" / "fixtures" / name
    stem = Path(name).stem
    v = {"fixture": name, "verdict": "PASS", "notes": []}
    imgs = {}
    for tier in tiers:
        prefix = out / f"{stem}-{tier}"
        rc, rec = run_tier(exe, fixture, tier, prefix)
        v[tier] = {"exit": rc, "record": rec}
        if rc != 0 or not rec or rec.get("tier") != tier:
            v["verdict"] = "BLOCKED"
            v["notes"].append(f"{tier}: tier did not open (exit {rc}, "
                              f"tier {rec.get('tier') if rec else None})")
            continue
        imgs[tier] = (read_bmp24(Path(str(prefix) + ".capture.bmp")),
                      read_bmp24(Path(str(prefix) + ".frame.bmp")))
    if v["verdict"] == "BLOCKED":
        return v

    # 2. Non-blank guard: equal blank images must not pass.
    ref = imgs[tiers[0]][1]
    first_row = ref[2][0]
    blank = all(row == first_row for row in ref[2]) and \
        len({first_row[i:i + 3] for i in range(0, len(first_row), 3)}) < 2
    if blank:
        v["verdict"] = "FAIL"
        v["notes"].append("frame is blank")
    # 3. Each presenter shows exactly the frame it was handed.
    for tier in tiers:
        n, first = diff_pixels(imgs[tier][0], imgs[tier][1])
        v[f"{tier}_capture_vs_frame"] = {"diff_px": n, "first": first}
        if n:
            v["verdict"] = "FAIL"
    # 4. The gates: every tier puts the first tier's pixels on screen.
    for tier in tiers[1:]:
        n, first = diff_pixels(imgs[tiers[0]][0], imgs[tier][0])
        v[f"{tiers[0]}_vs_{tier}_capture"] = {"diff_px": n, "first": first}
        if n:
            v["verdict"] = "FAIL"
            # Name the cause; a raster difference still fails the gate.
            nf, _ = diff_pixels(imgs[tiers[0]][1], imgs[tier][1])
            v["notes"].append(f"{tier}: the CPU frames handed to the tiers already "
                              f"differ ({nf} px): raster nondeterminism, not the presenter"
                              if nf == n else f"{tier}: presenter changed pixels")
    # Images are kept only as failure evidence (2.3 MB each).
    if v["verdict"] == "PASS":
        for p in out.glob(f"{stem}-*.bmp"):
            p.unlink()
    return v


# Runs the judge over the fixtures and writes the reports.
def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--exe", default=str(ROOT / "build" / "Hokka.exe"))
    ap.add_argument("--out", default=str(ROOT / "research" / "backend-tiers" / "tier3"))
    ap.add_argument("--fixtures", nargs="*", default=DEFAULT_FIXTURES)
    ap.add_argument("--tiers", nargs="+", default=["gpu", "gl", "cpu"])
    args = ap.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    tiers = args.tiers
    results = [judge_fixture(Path(args.exe), out, f, tiers) for f in args.fixtures]
    verdicts = {r["verdict"] for r in results}
    overall = "FAIL" if "FAIL" in verdicts else "BLOCKED" if "BLOCKED" in verdicts else "PASS"
    report = {"gates": "TIER3 (#144), TIER2 (#145)", "platform": "windows", "tiers": tiers,
              "overall": overall, "unsupported_on_tier3": UNSUPPORTED_ON_TIER3,
              "fixtures": results}
    (out / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

    # Returns `key` of the record of `tier` in fixture result `r`, or "-".
    def rec(r, tier, key, sub=None):
        val = ((r.get(tier) or {}).get("record") or {}).get(key, "-")
        return val.get(sub, "-") if sub and isinstance(val, dict) else val

    slash = "/".join(tiers)
    lines = [f"# Tier pixel judge — windows — tiers {slash} — {overall}", "",
             "| fixture | verdict | cap≠frame " + slash + " | " +
             " | ".join(f"{tiers[0]}≠{t}" for t in tiers[1:]) +
             f" | frame ms p50 {slash} | idle WS KiB {slash} | peak WS KiB {slash} |",
             "|---|---|---|" + "---:|" * (len(tiers) - 1) + "---|---|---|"]
    for r in results:
        cells = [r["fixture"], r["verdict"],
                 "/".join(str(r.get(f"{t}_capture_vs_frame", {}).get("diff_px", "-")) for t in tiers)]
        cells += [str(r.get(f"{tiers[0]}_vs_{t}_capture", {}).get("diff_px", "-")) for t in tiers[1:]]
        cells += ["/".join(str(rec(r, t, "frame_ms", "p50")) for t in tiers),
                  "/".join(str(rec(r, t, "idle_ws_kib")) for t in tiers),
                  "/".join(str(rec(r, t, "peak_ws_kib")) for t in tiers)]
        lines.append("| " + " | ".join(cells) + " |")
    lines += ["", "Unsupported on Tier 3 (reported, never approximated):"]
    lines += [f"- {u['effect']}: {u['status']}" for u in UNSUPPORTED_ON_TIER3]
    (out / "report.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))
    print(f"\nTier pixel judge: {overall}")
    return 0 if overall == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
