#!/usr/bin/env python3
# ============================================================================
# tools/gen_version.py — Generate version consumers from the VERSION file
# ============================================================================
#
# WHY
#   VERSION said 0.10.0-dev while Windows packaging said 0.7.3, the macOS ZIP
#   said 0.7.0, Info.plist said 0.4.0 and network tokens said 0.6.0 (#278).
#   Every consumer must derive from the single VERSION line so a version
#   edit refreshes CLI output, product tokens and package metadata together.
#
# WHAT
#   Validates VERSION (one line, numeric core, optional prerelease suffix),
#   derives the numeric core and a separate build number (git rev-list count
#   unless overridden), optionally checks a release tag matches "v"+VERSION,
#   and writes build/hokka_version.h (write-if-changed) with string macros
#   for human-readable output and numeric macros for Windows VERSIONINFO.
#   --print-vars emits shell/PowerShell friendly key=value lines.
#   --self-test exercises valid, malformed, missing and tag-mismatch inputs.
#
# WHERE
#   Makefile / build-windows-app.ps1 / build-macos-app.sh ──run──▶ this tool
#   reads   VERSION (repo root), git history for the build number
#   writes  build/hokka_version.h (consumed by broker.c, cli.c, main.cpp,
#           hokka_version.rc)
#
# INVARIANTS
#   - Malformed, empty, missing or multi-line VERSION input fails closed.
#   - Numeric components fit the Windows VERSIONINFO quad (0..65535).
#   - A mismatched release tag fails before any packaging output is used.
#   - The generated header is rewritten only when its content changes, so
#     builds that re-run this tool do not spuriously rebuild consumers.
#
# MONOGRAPH   [M:I9] [M:0.5.2§10b]
# ============================================================================
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION_PATTERN = re.compile(
    r"^([0-9]+)\.([0-9]+)\.([0-9]+)(?:-([0-9A-Za-z][0-9A-Za-z.-]*))?$"
)


class VersionError(Exception):
    """One invalid version input, rendered as a single error line."""


def parse_version_text(content: str, source_name: str) -> dict:
    """Validates VERSION content and derives core, suffix and quad parts.

    Accepts exactly one non-empty line of the form MAJOR.MINOR.PATCH with an
    optional -suffix. Rejects leading zero components (except "0" itself),
    empty suffixes, trailing dots in the suffix, and components above 65535.
    """
    lines = [line for line in content.splitlines() if line.strip()]
    if not lines:
        raise VersionError(f"{source_name}: VERSION is empty")
    if len(lines) > 1:
        raise VersionError(f"{source_name}: VERSION must contain exactly one line")
    version_string = lines[0].strip()
    match = VERSION_PATTERN.match(version_string)
    if match is None:
        raise VersionError(
            f"{source_name}: malformed version {version_string!r}; "
            "expected MAJOR.MINOR.PATCH[-suffix]"
        )
    major_text, minor_text, patch_text, suffix = match.groups()
    components = []
    for component_text in (major_text, minor_text, patch_text):
        if len(component_text) > 1 and component_text.startswith("0"):
            raise VersionError(
                f"{source_name}: version component {component_text!r} has a leading zero"
            )
        component = int(component_text)
        if component > 65535:
            raise VersionError(
                f"{source_name}: version component {component} exceeds the 65535 quad limit"
            )
        components.append(component)
    if suffix is not None and suffix.endswith("."):
        raise VersionError(f"{source_name}: prerelease suffix {suffix!r} ends with a dot")
    core_string = f"{components[0]}.{components[1]}.{components[2]}"
    return {
        "full": version_string,
        "core": core_string,
        "major": components[0],
        "minor": components[1],
        "patch": components[2],
        "suffix": f"-{suffix}" if suffix else "",
    }


def load_version_file(version_path: Path) -> dict:
    """Reads and validates a VERSION file, failing closed when it is missing."""
    if not version_path.is_file():
        raise VersionError(f"missing VERSION file: {version_path}")
    return parse_version_text(
        version_path.read_text(encoding="utf-8"), str(version_path)
    )


def git_commit_count(repository_root: Path) -> int:
    """Returns the HEAD commit count used as the separate build number."""
    completed = subprocess.run(
        ["git", "rev-list", "--count", "HEAD"],
        cwd=repository_root,
        capture_output=True,
        text=True,
        timeout=60,
    )
    if completed.returncode != 0:
        raise VersionError(f"git rev-list --count HEAD failed: {completed.stderr.strip()}")
    return int(completed.stdout.strip())


def check_release_tag(expected_tag: str, actual_tag: str | None) -> None:
    """Rejects a release tag that does not match "v" plus the VERSION line."""
    if actual_tag is None or actual_tag == "":
        return
    if actual_tag != expected_tag:
        raise VersionError(
            f"release tag {actual_tag!r} does not match VERSION (expected {expected_tag!r})"
        )


def render_header(version: dict, build_number: int) -> str:
    """Renders build/hokka_version.h content for the validated version."""
    user_agent_token = (
        f"Hokka/{version['full']} (Goose; +https://github.com/ddawnlll/hokka-browser)"
    )
    lines = [
        "/* Generated by tools/gen_version.py from VERSION. Do not edit. */",
        "#ifndef HOKKA_VERSION_H",
        "#define HOKKA_VERSION_H",
        "",
        f'#define HOKKA_VERSION_STRING "{version["full"]}"',
        f'#define HOKKA_VERSION_CORE_STRING "{version["core"]}"',
        f"#define HOKKA_VERSION_BUILD_NUMBER {build_number}",
        f"#define HOKKA_VERSION_MAJOR {version['major']}",
        f"#define HOKKA_VERSION_MINOR {version['minor']}",
        f"#define HOKKA_VERSION_PATCH {version['patch']}",
        "",
        f'#define HOKKA_USER_AGENT_TOKEN "{user_agent_token}"',
        f'#define HOKKA_USER_AGENT_TOKEN_WIDE L"{user_agent_token}"',
        "",
        "#endif /* HOKKA_VERSION_H */",
        "",
    ]
    return "\n".join(lines)


def write_if_changed(output_path: Path, content: str) -> bool:
    """Writes content only when it differs; returns True when written."""
    if output_path.is_file() and output_path.read_text(encoding="utf-8") == content:
        return False
    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(content, encoding="utf-8")
    return True


def run_self_test() -> int:
    """Exercises valid and invalid VERSION inputs in a disposable directory."""
    expectations = []

    def expect(label: str, content: str | None, *, valid: bool, tag: str | None = None, override_content: str | None = None):
        with tempfile.TemporaryDirectory() as temporary_root:
            version_path = Path(temporary_root) / "VERSION"
            if content is not None:
                version_path.write_text(content, encoding="utf-8")
            try:
                version = load_version_file(version_path)
                build_number = 4321
                if tag is not None:
                    check_release_tag("v" + version["full"], tag)
                rendered = render_header(version, build_number)
                assert 'HOKKA_VERSION_STRING "' in rendered
                accepted = True
            except (VersionError, AssertionError):
                accepted = False
            expectations.append((label, accepted == valid))

    expect("plain release version accepted", "1.2.3\n", valid=True)
    expect("development suffix accepted", "0.10.0-dev\n", valid=True)
    expect("dotted suffix accepted", "0.10.0-rc.1\n", valid=True)
    expect("matching release tag accepted", "1.2.3\n", valid=True, tag="v1.2.3")
    expect("mismatched release tag rejected", "1.2.3\n", valid=False, tag="v1.2.4")
    expect("tag without v prefix rejected", "1.2.3\n", valid=False, tag="1.2.3")
    expect("missing file rejected", None, valid=False)
    expect("empty file rejected", "", valid=False)
    expect("blank lines only rejected", "\n\n", valid=False)
    expect("two version lines rejected", "1.2.3\n1.2.4\n", valid=False)
    expect("two-component version rejected", "1.2\n", valid=False)
    expect("four-component version rejected", "1.2.3.4\n", valid=False)
    expect("leading zero component rejected", "01.2.3\n", valid=False)
    expect("oversize component rejected", "70000.2.3\n", valid=False)
    expect("empty suffix rejected", "1.2.3-\n", valid=False)
    expect("trailing dot suffix rejected", "1.2.3-rc.\n", valid=False)
    expect("non-numeric version rejected", "v1.2.3\n", valid=False)
    expect("surrounding whitespace tolerated", "  1.2.3  \n", valid=True)

    failures = 0
    for label, passed in expectations:
        print(f"[{'PASS' if passed else 'FAIL'}] gen-version self-test: {label}")
        if not passed:
            failures += 1
    if failures:
        print(f"[FAIL] GEN-VERSION SELF-TEST: {failures} expectation(s) violated")
        return 1
    print(f"[PASS] GEN-VERSION SELF-TEST: {len(expectations)} expectations enforced")
    return 0


def main() -> int:
    """Dispatches generation, variable printing and the self-test."""
    parser = argparse.ArgumentParser(description="Generate version consumers from VERSION")
    parser.add_argument("--version-file", default=str(ROOT / "VERSION"))
    parser.add_argument("--out", default=str(ROOT / "build" / "hokka_version.h"))
    parser.add_argument("--build-number", type=int, default=None,
                        help="override the git commit-count build number")
    parser.add_argument("--tag", default=None,
                        help="release tag to check against v+VERSION")
    parser.add_argument("--print-vars", action="store_true",
                        help="print KEY=value lines for build scripts")
    parser.add_argument("--self-test", action="store_true")
    arguments = parser.parse_args()

    if arguments.self_test:
        return run_self_test()

    try:
        version = load_version_file(Path(arguments.version_file))
        tag_value = arguments.tag or os.environ.get("HOKKA_RELEASE_TAG") or None
        check_release_tag("v" + version["full"], tag_value)
        if arguments.build_number is not None:
            build_number = arguments.build_number
        elif os.environ.get("HOKKA_BUILD_NUMBER"):
            build_number = int(os.environ["HOKKA_BUILD_NUMBER"])
        else:
            build_number = git_commit_count(ROOT)
        if not (1 <= build_number <= 65535):
            raise VersionError(f"build number {build_number} outside 1..65535")
    except (VersionError, ValueError) as failure:
        print(f"error: {failure}", file=sys.stderr)
        return 1

    header_content = render_header(version, build_number)
    write_if_changed(Path(arguments.out), header_content)
    if arguments.print_vars:
        print(f"HOKKA_VERSION_FULL={version['full']}")
        print(f"HOKKA_VERSION_CORE={version['core']}")
        print(f"HOKKA_VERSION_BUILD={build_number}")
        print(f"HOKKA_VERSION_MAJOR={version['major']}")
        print(f"HOKKA_VERSION_MINOR={version['minor']}")
        print(f"HOKKA_VERSION_PATCH={version['patch']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
