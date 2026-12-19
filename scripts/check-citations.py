#!/usr/bin/env python3
# ============================================================================
# scripts/check-citations.py — Verify [M:...] monograph citations in source
# ============================================================================
#
# WHY
#   AGENTS.md §6 and Monograph Appendix A require every [M:...] citation in
#   source code to resolve against docs/monograph.md; broken citations break CI.
#
# WHAT
#   Scans tracked source files for [M:<tag>] references and checks each tag
#   against the stable tag table, versioned section headings, and references
#   in docs/monograph.md.
#
# MONOGRAPH   [M:0.5.2§12.2] [M:I10]
# ============================================================================
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MONOGRAPH = ROOT / "docs" / "monograph.md"

STABLE_TAGS = {
    # Locked principles & direction rules
    *[f"I{i}" for i in range(1, 11)],
    *[f"Y{i}" for i in range(1, 9)],
    # Experiments (E24 from 0.8.0, E25–E33 from 0.9.0)
    *[f"E{i}" for i in range(1, 34)],
    # Gates & lanes
    "H0", "V0", "LANG_GATE", "M1c", *[f"M{i}" for i in range(2, 8)],
    *[f"K{i}" for i in range(1, 9)],
    # 0.9.0 waves (§12.1d); named W so they never collide with milestone tags
    *[f"W{i}" for i in range(1, 7)],
    # Research records (R11–R15 from 0.9.0)
    *[f"R{i}" for i in range(1, 16)],
    # Algebraic rendering rule registry (distinct from research records)
    *[f"ARSC-R{i}" for i in range(1, 11)],
    # Evidence labels
    "LITERATURE", "DESIGN_INFERENCE", "PROVISIONAL", "LOCKED",
    "OPEN_QUESTION", "REJECTED", "UNVERIFIED", "REPO_EVIDENCE",
    "EXPERIMENT_REPORT", "ARCH_DECISION", "V0_EVIDENCE", "BENCH_EVIDENCE",
    # Named contracts
    "EXPORT_CONTRACT", "EXPORT_BUDGET", "TRAMPOLINE", "DISPATCH_SM",
    "HANDLE", "HOKKA_LEDGER",
    "PORTABILITY", "DEPENDENCY_CONTRACT", "ENCODING_GATE",
    # 0.7.0 architecture (§12.1b)
    "HOKKA_BACKEND", "TIER1", "TIER2", "TIER3", "JS_ABI", "SHELL_CONTRACT", "HOKKA_UI",
    # 0.8.0 architecture (§10h, §12.1c)
    "TEXT_GEOMETRY", "PAINT_TRACE",
    # 0.9.0 architecture (§6.3, §10b, §10d, §10i)
    "CPU_RENDERER", "GPU_HOST", "IMAGE_DIET", "MEMORY_GOVERNOR",
    "SEMANTIC_PROTOCOL", "AGENT_MODE", "BOT_IDENTITY", "DENSITY_BENCH",
}

SCAN_DIRS = ["core", "host", "cli", "macos", "windows", "judges", "scripts"]
SCAN_EXTS = {".goose", ".c", ".cpp", ".h", ".rs", ".m", ".mm", ".swift", ".py", ".sh", ".ps1"}
CITE_RE = re.compile(r"\[M:([^\]]+)\]")
SEC_RE = re.compile(r"^(?:0\.5\.[0-2]|0\.7\.0|0\.8\.0|0\.9\.0)§(\d+[a-z]?(?:\.\d+[a-z]?)?)$")
REF_RE = re.compile(r"^ref(\d+)$")
REF_MAX = 80  # numbered references in docs/monograph.md (64–80 added in 0.9.0)


def load_monograph_sections(text: str) -> set[str]:
    sections = set()
    for line in text.splitlines():
        m = re.match(r"^#{2,4}\s+(\d+[a-z]?(?:\.\d+[a-z]?)?)\.?\s+", line)
        if m:
            sections.add(m.group(1))
    return sections


def main() -> int:
    if not MONOGRAPH.exists():
        print(f"error: monograph not found at {MONOGRAPH}", file=sys.stderr)
        return 1

    text = MONOGRAPH.read_text(encoding="utf-8")
    sections = load_monograph_sections(text)

    errors = []
    checked = 0

    for d in SCAN_DIRS:
        base = ROOT / d
        if not base.exists():
            continue
        for path in sorted(base.rglob("*")):
            if not path.is_file() or path.suffix not in SCAN_EXTS:
                continue
            if path.resolve() == Path(__file__).resolve():
                continue
            if "target" in path.parts or ".toolchain" in path.parts or "build" in path.parts:
                continue
            content = path.read_text(encoding="utf-8", errors="replace")
            for lineno, line in enumerate(content.splitlines(), 1):
                for m in CITE_RE.finditer(line):
                    tag = m.group(1).strip()
                    if tag == "...":
                        continue
                    checked += 1
                    if tag in STABLE_TAGS:
                        continue
                    sm = SEC_RE.match(tag)
                    if sm and sm.group(1) in sections:
                        continue
                    rm = REF_RE.match(tag)
                    if rm and 1 <= int(rm.group(1)) <= REF_MAX:
                        continue
                    rel = path.relative_to(ROOT)
                    errors.append(f"{rel}:{lineno}: unresolved monograph citation [M:{tag}]")

    if errors:
        for e in errors:
            print(e, file=sys.stderr)
        print(f"citation check failed: {len(errors)} unresolved out of {checked}", file=sys.stderr)
        return 1

    print(f"citation check passed: {checked} citations verified against docs/monograph.md")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
