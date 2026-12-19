#!/usr/bin/env python3
"""Verify #111 through the existing --semantic JSON export."""

import json
from pathlib import Path
import subprocess
import sys


def main():
    """Compare visible ARIA roles, names, levels and refs with fixture expectations."""
    fixture = Path(__file__).with_suffix(".html")
    binary = sys.argv[1] if len(sys.argv) > 1 else "build/hokka"
    snapshot = json.loads(subprocess.check_output([binary, "--semantic", fixture]))
    nodes = snapshot["nodes"]
    actual = [(node.get("aria_role", node["role"]), node["name"]) for node in nodes]
    expected = [
        ("document", "Accessible names"),
        ("button", "Override"),
        ("heading", "Third level"),
        ("button", "First Second"),
        ("searchbox", "Search terms"),
        ("checkbox", "Receive mail"),
        ("button", "Fallback label"),
        ("button", "Self reference"),
        ("button", ""),
        ("link", "Meaningful child"),
        ("group", ""),
        ("button", "In legend"),
        ("button", "In disabled fieldset"),
    ]
    assert actual == expected, actual
    assert nodes[2]["level"] == 3
    link = next(node for node in nodes if "href" in node)
    assert link["href"] == "#target"
    assert snapshot["ref_epoch"] > 0
    # The disabled fieldset suppresses only the outside control's ref; the
    # first legend keeps its button actionable.
    refs = [node["ref"] for node in nodes if "ref" in node]
    assert len(set(refs)) == len(refs) == 9
    assert all(ref.startswith("e") and ref[1:].isdigit() for ref in refs)
    print("PASS Semantic IR roles, names, hidden subtrees and refs")


if __name__ == "__main__":
    main()
