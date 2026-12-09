#!/usr/bin/env python3
# ============================================================================
# cgroup_peak.py — runs one judge inside its own cgroup and records the peak (#69)
# WHY: A judge must not exceed its memory budget, and its real peak must be
#   measured rather than assumed.
# WHAT: Runs the given argv, forwards its output, then writes the cgroup v2
#   memory.peak of its own scope (which contains the child) to --peak-file.
# WHERE: judges/coordinator.py -> systemd-run --user --scope -> this file -> judge
# INVARIANTS: Child exit code is propagated. Missing memory.peak writes nothing,
#   so the caller records no peak and cannot report a fake value.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import argparse
import subprocess
import sys
from pathlib import Path


# Returns this process's cgroup v2 directory, or None when unavailable.
def own_cgroup() -> Path | None:
    for line in Path("/proc/self/cgroup").read_text().splitlines():
        if line.startswith("0::"):
            return Path("/sys/fs/cgroup") / line[3:].lstrip("/")
    return None


# Runs the judge argv and records the cgroup peak in bytes when the kernel exposes it.
def main() -> int:
    parser = argparse.ArgumentParser(description="Run a judge and record its cgroup peak")
    parser.add_argument("--peak-file", type=Path, required=True)
    parser.add_argument("argv", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    argv = args.argv[1:] if args.argv[:1] == ["--"] else args.argv
    if not argv:
        parser.error("no judge command given")
    code = subprocess.run(argv).returncode
    group = own_cgroup()
    peak = group / "memory.peak" if group else None
    if peak is not None and peak.is_file():
        try:
            args.peak_file.write_text(peak.read_text().strip() + "\n")
        except OSError:
            pass  # no peak recorded; the judge's own exit code still decides
    return code


if __name__ == "__main__":
    sys.exit(main())
