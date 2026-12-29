#!/usr/bin/env python3
"""Batch166 cmp/wpt compare: batch166 WPT url json vs batch165 (modulo timing)."""
import json, pathlib
RAW = pathlib.Path("docs/evidence/issue-206/raw")
a = json.loads((RAW / "judges-batch165-wpt.json").read_text())
b = json.loads((RAW / "judges-batch166-wpt.json").read_text())
ea, eb = a["execution_summary"], b["execution_summary"]
keys = ["selected_subtests_and_tests", "executed", "passed", "failed", "crashed", "timed_out", "unsupported", "infra_error", "not_run"]
print("batch165:", {k: ea.get(k) for k in keys})
print("batch166:", {k: eb.get(k) for k in keys})
same = all(ea.get(k) == eb.get(k) for k in keys)
print("WPT identical modulo timing:", same)
fa = sorted((s["subtest"], s["status"]) for s in a["suites"][0].get("failure_samples", []))
fb = sorted((s["subtest"], s["status"]) for s in b["suites"][0].get("failure_samples", []))
print("failure samples equal:", fa == fb)
print(fa)
pathlib.Path(str(RAW / "cmp-batch166.log")).write_text(
    f"batch165 {ea}\nbatch166 {eb}\nidentical={same} samples_equal={fa == fb}\n")
