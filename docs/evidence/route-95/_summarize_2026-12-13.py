#!/usr/bin/env python3
"""Summarize the 2026-12-13 Route A/B re-measurement into a JSON record.

Reads the raw 20-run files produced this session (serialized, one host):
- /tmp/anser-route/route95-hokka-20run.jsonl  (20 x --bench JSON blocks)
- /tmp/anser-route/route95-anser-20run.jsonl  (20 x anser-batch bench lines)

Writes docs/evidence/route-95/route-cpu-rss-20run-2026-12-13.json.
"""
import json
import os
import resource
import statistics
import subprocess
from pathlib import Path

HOKKA_RAW = Path("/tmp/anser-route/route95-hokka-20run.jsonl")
ANSER_RAW = Path("/tmp/anser-route/route95-anser-20run.jsonl")
OUT = Path(__file__).resolve().parent / "route-cpu-rss-20run-2026-12-13.json"


def stats(values):
    s = sorted(values)
    def pct(p):
        k = (len(s) - 1) * p
        f = int(k)
        c = min(f + 1, len(s) - 1)
        return s[f] + (s[c] - s[f]) * (k - f)
    return {
        "median": statistics.median(s),
        "p95": pct(0.95),
        "min": s[0],
        "max": s[-1],
        "n": len(s),
    }


def main():
    text = HOKKA_RAW.read_text()
    objs = []
    dec = json.JSONDecoder()
    i = 0
    while i < len(text):
        while i < len(text) and text[i] not in "{[":
            i += 1
        if i >= len(text):
            break
        obj, j = dec.raw_decode(text, i)
        objs.append(obj)
        i = j
    assert len(objs) == 20, f"hokka runs: {len(objs)}"
    pipe_us = [o["load_parse_style_layout_us"] for o in objs]
    peak_kib = [o["mem_peak_kib"] for o in objs]

    anser_lines = [ln for ln in ANSER_RAW.read_text().splitlines() if ln.strip()]
    assert len(anser_lines) == 20, f"anser runs: {len(anser_lines)}"
    anser = [json.loads(ln) for ln in anser_lines]
    per_page_ms = [a["per_page_ns"] / 1e6 for a in anser]

    def rss_kib(argv):
        # Child maxrss via wait4 rusage (no /usr/bin/time on this host).
        # Silence child stdout so the summary JSON stays clean.
        pid = os.fork()
        if pid == 0:
            devnull = os.open("/dev/null", os.O_WRONLY)
            os.dup2(devnull, 1)
            os.execv(argv[0], argv)
            os._exit(127)
        _, status, ru = os.wait4(pid, 0)
        assert os.WIFEXITED(status) and os.WEXITSTATUS(status) == 0, (argv, status)
        return ru.ru_maxrss  # KiB on Linux

    hokka_rss = rss_kib(["./build/hokka", "--bench", "fixtures/wikipedia_portal.html"])
    anser_rss = rss_kib(["/tmp/anser-route/bin/anser-batch", "bench",
                         "fixtures/wikipedia_portal.html"])

    record = {
        "fixture": "fixtures/wikipedia_portal.html",
        "runs": 20,
        "js": False,
        "measured": "2026-12-13, Linux x86_64, Goose v2026.5, serialized one-host runs",
        "hokka": {
            "load_parse_style_layout_us": stats(pipe_us),
            "load_parse_style_layout_ms_median": statistics.median(pipe_us) / 1000.0,
            "bench_mem_peak_kib": stats(peak_kib),
            "process_max_rss_kib_single_run": hokka_rss,
        },
        "anser_core": {
            "full_page_ms_per_page": stats(per_page_ms),
            "full_page_ms_median": statistics.median(per_page_ms),
            "process_max_rss_kib_single_run": anser_rss,
            "note": "9 pages per process (bench harness); Hokka figure excludes paint, Anser includes paint, so the gap is a lower bound",
        },
    }
    OUT.write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record, indent=2))


if __name__ == "__main__":
    main()
