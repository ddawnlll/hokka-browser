#!/usr/bin/env python3
# ============================================================================
# select_control_judge.py — <select> is a control and <bdi> stays inline (#99 regression)
# ============================================================================
#
# WHY
#   The HTML tree builder (#99) gave elements a known HTML tag and stopped
#   storing their name as text. Layout and default-style code that matched
#   on the stored text then silently dropped the <select> control box, the
#   selected option, and inline defaults for <bdi>.
#
# WHAT
#   Renders tests/fixtures/select_control.html with the scene dump and checks that
#   the selected option is the only visible option text and that the control
#   box is drawn at its UA size, and that <bdi> text shares its line.
#
# WHERE
#   make test -> tests/judges/select_control_judge.py -> build/hokka --scene
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


# Dumps the scene for a fixture; fails loudly if the renderer crashes.
def scene(name: str) -> list[dict]:
    got = subprocess.run([str(ROOT / "build/hokka"), "--scene",
                          str(ROOT / "tests" / "fixtures" / name)],
                         capture_output=True, text=True, timeout=60)
    if got.returncode != 0:
        raise SystemExit(f"[FAIL] scene dump failed for {name}: {got.stderr.strip()}")
    return json.loads(got.stdout)["items"]


# Checks the select box and option text; returns the list of failures.
def check_select(items: list[dict]) -> list[str]:
    problems = []
    texts = [i["text"] for i in items if i["kind"] == "text"]
    if texts != ["English"]:
        problems.append(f"select shows {texts!r}, expected only the selected option 'English'")
    boxes = [i for i in items if i["kind"] == "rect" and (i["w"], i["h"]) == (174, 38)]
    if not boxes:
        problems.append("select control box (174x38) is not drawn")
    return problems


# Checks that <bdi> text and its following text share a baseline row.
def check_bdi(items: list[dict]) -> list[str]:
    rows = {i["text"]: i["y"] for i in items if i["kind"] == "text"}
    if "X" not in rows or " after" not in rows:
        return ["<bdi> fixture text missing from scene"]
    return [] if rows["X"] == rows[" after"] else ["<bdi> text left its line"]


def main() -> int:
    problems = check_select(scene("select_control.html"))
    problems += check_bdi(scene("bdi_inline.html"))
    if problems:
        for p in problems:
            print(f"[FAIL] {p}")
        return 1
    print("[PASS] select control and <bdi> inline defaults")
    return 0


if __name__ == "__main__":
    sys.exit(main())
