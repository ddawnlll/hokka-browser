#!/usr/bin/env python3
# ============================================================================
# cgroup_peak.py — runs one judge inside its own cgroup and reports the peak (#69)
# ============================================================================
#
# WHY
#   A judge must not exceed its memory budget, and its real peak must be
#   measured rather than assumed. A judge runs as the same user, so the peak
#   must not travel through a file the judge could write.
#
# WHAT
#   Runs the judge argv, forwards its output unchanged, then prints one final
#   line "@@HOKKA-PEAK@@ <bytes>" with the cgroup v2 memory.peak of its own
#   scope. The line is printed only when the kernel provides the value.
#
# WHERE
#   judges/coordinator.py -> systemd-run --user --scope -> this file -> judge
#
# INVARIANTS
#   - The judge's exit code is propagated unchanged.
#   - The marker is always the last output line when present. The coordinator
#     reads only the last marker, so judge output cannot forge a peak.
#   - No peak is printed when memory.peak is unavailable.
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import argparse
import subprocess
import sys
from pathlib import Path

MARK = "@@HOKKA-PEAK@@"


# Returns this process's cgroup v2 directory, or None when unavailable.
def own_cgroup() -> Path | None:
    for line in Path("/proc/self/cgroup").read_text().splitlines():
        if line.startswith("0::"):
            return Path("/sys/fs/cgroup") / line[3:].lstrip("/")
    return None


# Runs the judge argv and prints its cgroup peak as the final marker line.
def main() -> int:
    parser = argparse.ArgumentParser(description="Run a judge and report its cgroup peak")
    parser.add_argument("argv", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    argv = args.argv[1:] if args.argv[:1] == ["--"] else args.argv
    if not argv:
        parser.error("no judge command given")
    code = subprocess.run(argv).returncode
    group = own_cgroup()
    peak = group / "memory.peak" if group else None
    if peak is not None and peak.is_file():
        print(f"\n{MARK} {peak.read_text().strip()}", flush=True)
    return code


if __name__ == "__main__":
    sys.exit(main())
