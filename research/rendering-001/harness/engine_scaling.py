#!/usr/bin/env python3
"""Engine-level scaling benchmark using build/hokka CLI (explicitly separated from GUI browsers)."""
import csv
import json
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CLI = ROOT / "build" / "hokka"
FIX_DIR = ROOT / "research" / "rendering-001" / "fixtures"
RAW_DIR = ROOT / "docs" / "research" / "rendering-001" / "raw"
RAW_DIR.mkdir(parents=True, exist_ok=True)

CASES = [
    ("R01", "r01_empty.html", False),
    ("R02_1k", "r02_typo_1k.html", False),
    ("R02_10k", "r02_typo_10k.html", False),
    ("R02_100k", "r02_typo_100k.html", False),
    ("R03_1k", "r03_long_1k.html", False),
    ("R03_10k", "r03_long_10k.html", False),
    ("R03_50k", "r03_long_50k.html", False),
    ("R04_100", "r04_geom_100.html", False),
    ("R04_1k", "r04_geom_1k.html", False),
    ("R04_10k", "r04_geom_10k.html", False),
    ("R04_100k", "r04_geom_100k.html", False),
    ("R05_text", "r05_scroll_text.html", False),
    ("R05_mixed", "r05_scroll_mixed.html", False),
    ("R06", "r06_small_invalidation.html", False),
    ("R08", "r08_transforms.html", False),
    ("R09", "r09_layer_explosion.html", False),
    ("R10", "r10_images.html", False),
    ("R11", "r11_svg.html", False),
    ("R14", "r14_external_surfaces.html", True),
]


def run_bench(path: Path) -> dict:
    out = subprocess.check_output(
        [str(CLI), "--bench", str(path), "--width", "1280"],
        text=True,
        timeout=60,
    )
    return json.loads(out)


def main() -> None:
    results = []
    for cid, fname, _ in CASES:
        p = FIX_DIR / fname
        t0 = time.perf_counter()
        data = run_bench(p)
        dt_ms = (time.perf_counter() - t0) * 1000.0
        scene_items = data.get("scene_items", 0)
        # Actual SceneItem_g is 104 bytes (hokka_core.h); core/lifecycle.goose counts 76 bytes/item.
        data["case_id"] = cid
        data["wall_ms"] = round(dt_ms, 2)
        data["scene_ir_actual_bytes"] = scene_items * 104
        data["scene_ir_ledger_bytes"] = scene_items * 76
        data["scene_ir_undercount_bytes"] = scene_items * 28
        results.append(data)
        print(
            f"{cid:10s} nodes={data['dom_nodes']:7d} scene={scene_items:7d} "
            f"actual_ir={data['scene_ir_actual_bytes']/1024:8.1f}KiB "
            f"layout={data['load_parse_style_layout_us']/1000:7.2f}ms "
            f"peak={data['mem_peak_kib']/1024:6.2f}MiB"
        )

    (RAW_DIR / "engine_scaling.json").write_text(json.dumps(results, indent=2) + "\n")
    fields = [
        "case_id", "file", "bytes", "dom_nodes", "shared_styles", "css_rules",
        "scene_items", "semantic_nodes", "content_height_px",
        "load_parse_style_layout_us", "semantic_build_us",
        "mem_cold_kib", "mem_peak_kib", "mem_after_reset_trim_kib",
        "scene_ir_actual_bytes", "scene_ir_ledger_bytes", "scene_ir_undercount_bytes", "wall_ms",
    ]
    with (RAW_DIR / "engine_scaling.csv").open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(results)


if __name__ == "__main__":
    main()
