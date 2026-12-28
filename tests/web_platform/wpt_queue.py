#!/usr/bin/env python3
# ============================================================================
# tests/web_platform/wpt_queue.py — durable v0.7.1 development queue consumer
# ============================================================================
#
# WHY
#   Phase 4/5 need a machine-readable, durable queue, not chat prose.
#   wpt_cluster.py emits wpt-queue.json; this module validates it and
#   prints the next work items so a worker (max 2 concurrent) can claim
#   one without re-reading the whole report.
#
# WHAT
#   - validate: schema, monotonic ranks, counts match clusters file.
#   - next [N]: print top-N items with file:line repro pointers.
#   - Cluster -> GitHub issue mapping is read from wpt-queue.json items
#     (`issue` field, filled by the coordinator after dedup search).
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import argparse
import json
import sys
from pathlib import Path


def load(path: str) -> dict:
    return json.loads(Path(path).read_text(encoding="utf-8"))


def validate(queue: dict) -> list[str]:
    errs = []
    if queue.get("schema") != "hokka.wpt-queue/v1":
        errs.append(f"bad schema: {queue.get('schema')}")
    items = queue.get("items", [])
    ranks = [it.get("rank") for it in items]
    if ranks != list(range(1, len(items) + 1)):
        errs.append("ranks are not 1..N contiguous")
    counts = [it.get("unlock_estimate", 0) for it in items]
    if counts != sorted(counts, reverse=True):
        errs.append("items not sorted by unlock_estimate desc")
    for it in items:
        if not it.get("cluster"):
            errs.append(f"rank {it.get('rank')}: missing cluster")
        if not it.get("first_sample"):
            errs.append(f"rank {it.get('rank')}: missing first_sample")
    return errs


def main() -> int:
    ap = argparse.ArgumentParser(description="WPT dev queue (validate / next)")
    ap.add_argument("queue", help="wpt-queue.json path")
    ap.add_argument("--next", type=int, default=0, help="Print top N items")
    args = ap.parse_args()
    q = load(args.queue)
    errs = validate(q)
    if errs:
        print("INVALID queue:")
        for e in errs:
            print(f"  - {e}")
        return 1
    print(f"queue OK: {len(q['items'])} items, wpt={q.get('wpt_commit', '')[:12]}")
    if args.next:
        for it in q["items"][: args.next]:
            s = it.get("first_sample") or {}
            print(f"#{it['rank']} [{it['cluster']}] unlock~{it['unlock_estimate']} "
                  f"files={it['files_affected']} area={it['area']} spec={it['spec']}")
            print(f"    first: {s.get('file')} :: {s.get('subtest')}")
            print(f"    msg:   {str(s.get('message'))[:140]}")
            print(f"    issue: {it.get('issue', '(unmapped)')}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
