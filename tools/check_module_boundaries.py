#!/usr/bin/env python3
# ============================================================================
# check_module_boundaries.py — Enforce Foundation module boundaries (#280)
# ============================================================================
#
# WHY
#   The Foundation RFC fixes ownership (base/engine/render/browser/platform/
#   services/devtools/apps) and dependency rules: the engine owns Scene IR
#   and stays independent of GPU and native windows, portable interfaces
#   carry no OS/graphics/V8 headers, and base utilities are leaves. Until
#   F6 moves the files, this checker applies the same rules to the current
#   layout so new forbidden edges are rejected as they appear.
#
# WHAT
#   Scans Goose imports, C-family #include/#import lines (with #if guards)
#   and a semantic-only target descriptor under src/. Reports each
#   forbidden edge with its offending path and, for Goose imports, the
#   import chain from src/app.goose. Known violations live in EXCEPTIONS
#   with rationale and removal condition and print as EXCEPTION lines —
#   never silently. --target-json checks link graphs recursively.
#   --self-test builds disposable fixture trees and proves rejection of
#   an engine-to-platform import, an unguarded platform include, a base
#   to engine import, a guarded include without an exception, and an
#   indirect GPU link into a semantic-only target, plus acceptance of a
#   valid platform adapter.
#
# WHERE
#   make boundaries ──runs──▶ this checker (also in `make test`)
#   reads   src/**/*.goose, src/**/*.{c,cpp,cc,h,m,mm}, optional target JSON
#   writes  nothing; exit 1 when any unexcepted violation exists
#
# INVARIANTS
#   - Update DIRECTORY_CLASSES in the same commit as any module move (F6).
#   - platform_abi.h is the one operating_systems header portable code may
#     include; it is an allowlist entry, not an exception.
#   - Guarded platform includes in engine/base code still require an
#     exception entry: conditional backends must be documented, not hidden.
#   - Unknown directories/root files are unclassified and fail closed;
#     exception matching is exact, never substring.
#
# MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b]
# ============================================================================
from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from collections import deque
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Current src/ layout mapped to Foundation ownership classes (RFC table).
# Root Goose entry files classify by name; everything else by top directory.
DIRECTORY_CLASSES = {
    "character_encoding": "base",
    "localization": "base",
    "html": "engine",
    "dom": "engine",
    "document": "engine",
    "css": "engine",
    "layout": "engine",
    "events": "engine",
    "accessibility": "engine",
    "semantics": "engine",
    "text": "engine",
    "images": "engine",
    "rasterization": "render",
    "compositing": "render",
    "gpu": "render",
    "browser_interface": "browser",
    "input": "browser",
    "operating_systems": "platform",
    "networking": "services",
    "javascript": "services",
    "developer_tools": "devtools",
}
ROOT_FILE_CLASSES = {
    "url.goose": "base",
    "limits.goose": "base",
    "app.goose": "apps",
    "cli.c": "apps",
}
PLATFORM_INTERFACE_HEADERS = {"operating_systems/platform_abi.h"}
EXTERNAL_GOOSE_MODULES = {"std", "os", "dictionary"}

# (rule, source path relative to src/, target description, rationale, removal)
EXCEPTIONS = [
    (
        "G2",
        "character_encoding/decoding.goose",
        "document.types",
        "decoding resolves the document charset type",
        "move the charset type into base during the F6 engine move",
    ),
    (
        "G2",
        "localization/bridge.goose",
        "document.types",
        "the localization bridge identifies documents by engine doc types",
        "pass only opaque doc_id values once F6 lands",
    ),
    (
        "G2",
        "url.goose",
        "dom.tree",
        "URL resolution still walks document tree types",
        "split pure URL parsing (base) from tree glue (engine) in F6",
    ),
    (
        "G2",
        "url.goose",
        "document.types",
        "URL resolution still depends on document types",
        "split pure URL parsing (base) from document glue (engine) in F6",
    ),
    (
        "C1",
        "localization/settings.c",
        "windows.h",
        "settings persistence uses the Win32 registry under _WIN32 with a portable fallback",
        "move settings persistence behind the platform adapter in F6",
    ),
    (
        "C1",
        "text/shaper.c",
        "CoreGraphics/CoreGraphics.h",
        "macOS CoreText shaping backend compiled only under __APPLE__ (excluded on _WIN32); Linux uses HarfBuzz/FreeType and Windows uses shaper_win.cpp",
        "move the macOS text backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "text/shaper.c",
        "CoreText/CoreText.h",
        "macOS CoreText shaping backend compiled only under __APPLE__ (excluded on _WIN32); Linux uses HarfBuzz/FreeType and Windows uses shaper_win.cpp",
        "move the macOS text backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "text/shaper.h",
        "CoreText/CoreText.h",
        "shared macOS CoreText resolver declaration for the __APPLE__ backend",
        "move the macOS text backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "images/decoder.c",
        "CoreGraphics/CoreGraphics.h",
        "macOS ImageIO/CoreGraphics decode backend under __APPLE__; Windows uses image_win.cpp (WIC)",
        "move the OS image backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "text/shaper.c",
        "CoreFoundation/CoreFoundation.h",
        "macOS CoreFoundation is part of the __APPLE__ CoreText backend (excluded on _WIN32)",
        "move the macOS text backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "images/decoder.c",
        "Foundation/Foundation.h",
        "macOS ImageIO/CoreGraphics decode backend under __APPLE__; Windows uses image_win.cpp (WIC)",
        "move the OS image backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "images/decoder.c",
        "AppKit/AppKit.h",
        "macOS ImageIO/CoreGraphics decode backend under __APPLE__; Windows uses image_win.cpp (WIC)",
        "move the OS image backend behind the platform adapter in F6",
    ),
    (
        "C1",
        "images/decoder.c",
        "ImageIO/ImageIO.h",
        "macOS ImageIO/CoreGraphics decode backend under __APPLE__; Windows uses image_win.cpp (WIC)",
        "move the OS image backend behind the platform adapter in F6",
    ),
]

PLATFORM_INCLUDE_PATTERN = re.compile(
    r"^(windows\.h|winsock2?\.h|winsock\.h|Cocoa/|AppKit/|UIKit/|X11/|dispatch/|"
    r"CoreText/|CoreGraphics/|CoreFoundation/|ImageIO/|Foundation/|Metal/|QuartzCore/|IOKit/)"
)
GPU_INCLUDE_PATTERN = re.compile(r"(^|/)(wgpu\.h|webgpu\.h)$|^(GL/|EGL/|GLES|vulkan/)")
OPERATING_SYSTEMS_INCLUDE = "operating_systems/"
GPU_LINK_PATTERN = re.compile(r"wgpu|webgpu|vulkan|libGL|EGL|GLES", re.IGNORECASE)
SEMANTIC_CLASSES_FORBIDDEN = {"render", "platform", "browser", "devtools", "services", "apps"}

# Sources of the semantic-only closure, mirroring Makefile CORE_OBJS.
# Keep in sync with the Makefile in the same commit when CORE_OBJS changes.
SEMANTIC_SOURCES = [
    "src/text/shaper.c",
    "src/images/decoder.c",
    "src/localization/localization.c",
    "src/character_encoding/lexbor_bridge.c",
]


def class_of_relative_path(relative_path: Path) -> str:
    """Maps a src-relative path to its Foundation ownership class."""
    if len(relative_path.parts) == 1:
        return ROOT_FILE_CLASSES.get(relative_path.name, "unclassified")
    return DIRECTORY_CLASSES.get(relative_path.parts[0], "unclassified")


def class_of_dotted_module(dotted_name: str) -> str:
    """Maps a dotted Goose module name to its ownership class by first part."""
    first_component = dotted_name.split(".")[0]
    if first_component in ("url", "limits"):
        return "base"
    return DIRECTORY_CLASSES.get(first_component, "unclassified")


def resolve_dotted_module(source_root: Path, dotted_name: str) -> Path | None:
    """Resolves a dotted module name to src/<path>.goose when it exists."""
    candidate = source_root.joinpath(*dotted_name.split(".")).with_suffix(".goose")
    return candidate if candidate.is_file() else None


def parse_goose_imports(goose_file: Path) -> list[str]:
    """Returns every dotted module imported by one Goose file, per line."""
    imports = []
    for line in goose_file.read_text(encoding="utf-8", errors="replace").splitlines():
        code_part = line.split("//", 1)[0]
        imports.extend(re.findall(r"import\s+([A-Za-z0-9_.]+)\s*;", code_part))
    return imports


def build_import_graph(source_root: Path) -> dict[Path, list[Path]]:
    """Builds the file-level Goose import graph under a src root."""
    graph: dict[Path, list[Path]] = {}
    for goose_file in sorted(source_root.rglob("*.goose")):
        targets = []
        for dotted_name in parse_goose_imports(goose_file):
            if dotted_name.split(".")[0] in EXTERNAL_GOOSE_MODULES:
                continue
            resolved = resolve_dotted_module(source_root, dotted_name)
            if resolved is not None:
                targets.append(resolved)
        graph[goose_file] = targets
    return graph


def find_import_chain(graph: dict[Path, list[Path]], entry: Path, target: Path) -> list[Path]:
    """Breadth-first import chain from entry to target, or [target] alone."""
    if entry == target:
        return [target]
    parents: dict[Path, Path | None] = {entry: None}
    queue = deque([entry])
    while queue:
        current = queue.popleft()
        for neighbour in graph.get(current, []):
            if neighbour in parents:
                continue
            parents[neighbour] = current
            if neighbour == target:
                chain = [neighbour]
                cursor = current
                while cursor is not None:
                    chain.append(cursor)
                    cursor = parents[cursor]
                return list(reversed(chain))
            queue.append(neighbour)
    return [target]


INCLUDE_LINE = re.compile(r'\s*#\s*(?:include|import)\s*([<"])([^>"]+)[>"]')
GUARD_OPEN = re.compile(r"\s*#\s*(if|ifdef|ifndef)\b(.*)")
GUARD_ELIF = re.compile(r"\s*#\s*elif\b(.*)")
GUARD_ELSE = re.compile(r"\s*#\s*else\b")
GUARD_CLOSE = re.compile(r"\s*#\s*endif\b")
PLATFORM_GUARD_PATTERN = re.compile(r"_WIN32|_WIN64|__APPLE__|__linux__|__unix__|__MACH__|unix")


def parse_includes(source_file: Path) -> list[tuple[str, bool]]:
    """Returns (header, guarded) pairs for every #include/#import line.

    Guarded means an enclosing #if/#ifdef/#elif frame names a platform
    macro and the line is not in that frame's #else branch.
    """
    includes = []
    guard_frames: list[dict] = []
    for line in source_file.read_text(encoding="utf-8", errors="replace").splitlines():
        guard_open = GUARD_OPEN.match(line)
        if guard_open:
            guard_frames.append({"condition": guard_open.group(2), "in_else": False})
            continue
        guard_elif = GUARD_ELIF.match(line)
        if guard_elif and guard_frames:
            guard_frames[-1] = {"condition": guard_elif.group(1), "in_else": False}
            continue
        if GUARD_ELSE.match(line) and guard_frames:
            guard_frames[-1]["in_else"] = True
            continue
        if GUARD_CLOSE.match(line):
            if guard_frames:
                guard_frames.pop()
            continue
        match = INCLUDE_LINE.match(line)
        if match:
            guarded = any(
                not frame["in_else"] and PLATFORM_GUARD_PATTERN.search(frame["condition"])
                for frame in guard_frames
            )
            includes.append((match.group(2), guarded))
    return includes


def is_platform_header(header: str) -> bool:
    """True when a header is an OS/platform header outside the allowlist."""
    if header in PLATFORM_INTERFACE_HEADERS:
        return False
    if header.startswith(OPERATING_SYSTEMS_INCLUDE):
        return True
    return bool(PLATFORM_INCLUDE_PATTERN.match(header))


def is_gpu_header(header: str) -> bool:
    """True when a header pulls in GPU APIs (wgpu/webgpu/GL/EGL/Vulkan)."""
    return bool(GPU_INCLUDE_PATTERN.search(header))


def exception_for(rule: str, relative_source: str, target_description: str):
    """Returns the documented exception matching a violation, or None."""
    for entry in EXCEPTIONS:
        entry_rule, entry_source, entry_target, _rationale, _removal = entry
        if entry_rule == rule and entry_source == relative_source:
            if entry_target == target_description:
                return entry
    return None


def check_goose_boundaries(source_root: Path, findings: list[str]) -> None:
    """Applies G1/G2 to every Goose import edge under the source root."""
    graph = build_import_graph(source_root)
    entry_file = source_root / "app.goose"
    for goose_file in sorted(graph):
        relative_source = goose_file.relative_to(source_root).as_posix()
        source_class = class_of_relative_path(goose_file.relative_to(source_root))
        if source_class == "unclassified":
            findings.append(
                f"VIOLATION [CLASS] src/{relative_source} is unclassified; "
                "add its directory to DIRECTORY_CLASSES in tools/check_module_boundaries.py"
            )
        for dotted_name in parse_goose_imports(goose_file):
            first_component = dotted_name.split(".")[0]
            if first_component in EXTERNAL_GOOSE_MODULES:
                continue
            target_class = class_of_dotted_module(dotted_name)
            rule = None
            if target_class == "platform" and source_class != "platform":
                rule = "G1"
            elif source_class == "base" and target_class != "base":
                rule = "G2"
            if rule is None:
                continue
            matched_exception = exception_for(rule, relative_source, dotted_name)
            chain = find_import_chain(graph, entry_file, goose_file) + [
                resolve_dotted_module(source_root, dotted_name)
                or goose_file
            ]
            chain_text = " -> ".join(
                ".../" + path.relative_to(source_root).as_posix()
                if path.is_relative_to(source_root)
                else str(path)
                for path in chain
            )
            if matched_exception:
                _r, _s, _t, rationale, removal = matched_exception
                findings.append(
                    f"EXCEPTION [{rule}] src/{relative_source} imports {dotted_name} "
                    f"({target_class}) — {rationale}; removal: {removal}; chain: {chain_text}"
                )
            else:
                findings.append(
                    f"VIOLATION [{rule}] src/{relative_source} ({source_class}) imports {dotted_name} "
                    f"({target_class}); chain: {chain_text}"
                )


def check_c_boundaries(source_root: Path, findings: list[str]) -> None:
    """Applies C1/C2 to every C-family include under the source root."""
    c_suffixes = ("*.c", "*.cpp", "*.cc", "*.h", "*.m", "*.mm")
    source_files = sorted(
        {path for suffix in c_suffixes for path in source_root.rglob(suffix)}
    )
    for source_file in source_files:
        relative_source = source_file.relative_to(source_root).as_posix()
        source_class = class_of_relative_path(source_file.relative_to(source_root))
        if source_class == "unclassified":
            findings.append(
                f"VIOLATION [CLASS] src/{relative_source} is unclassified; "
                "add its directory to DIRECTORY_CLASSES in tools/check_module_boundaries.py"
            )
        for header, guarded in parse_includes(source_file):
            if is_gpu_header(header) and source_class not in ("render", "platform"):
                findings.append(
                    f"VIOLATION [C2] src/{relative_source} ({source_class}) includes GPU header {header}"
                )
                continue
            if not is_platform_header(header):
                continue
            if source_class in ("engine", "base", "unclassified"):
                matched_exception = exception_for("C1", relative_source, header)
                guard_note = "guarded" if guarded else "unguarded"
                if matched_exception:
                    _r, _s, _t, rationale, removal = matched_exception
                    findings.append(
                        f"EXCEPTION [C1] src/{relative_source} ({source_class}) includes {header} ({guard_note}) "
                        f"— {rationale}; removal: {removal}"
                    )
                else:
                    findings.append(
                        f"VIOLATION [C1] src/{relative_source} ({source_class}) includes platform header "
                        f"{header} ({guard_note}); chains: src/{relative_source} -> {header}"
                    )


def check_semantic_descriptor(descriptor: dict, findings: list[str], prefix: str = "") -> None:
    """Applies L1 recursively to a semantic-only target descriptor.

    The descriptor is {"name": ..., "objects": [repo-relative paths],
    "links": [names or nested descriptors]}. GPU-pattern link names and
    objects from forbidden classes breach, with the link chain reported.
    """
    name = descriptor.get("name", "semantic-target")
    chain = f"{prefix}{name}"
    for object_path in descriptor.get("objects", []):
        relative = Path(object_path)
        parts = relative.parts
        source_relative = Path(*parts[1:]) if parts and parts[0] == "src" else relative
        object_class = class_of_relative_path(source_relative)
        if object_class in SEMANTIC_CLASSES_FORBIDDEN:
            findings.append(
                f"VIOLATION [L1] semantic target pulls {object_class} object {object_path}; chain: {chain}"
            )
    for link in descriptor.get("links", []):
        if isinstance(link, dict):
            check_semantic_descriptor(link, findings, prefix=chain + " -> ")
        elif GPU_LINK_PATTERN.search(str(link)):
            findings.append(
                f"VIOLATION [L1] semantic target links GPU library {link}; chain: {chain} -> {link}"
            )


def check_builtin_semantic_descriptor(repository_root: Path, findings: list[str]) -> None:
    """Checks the built-in semantic closure mirrored from Makefile CORE_OBJS."""
    descriptor = {
        "name": "libhokka_core-semantic",
        "objects": SEMANTIC_SOURCES,
        "links": [],
    }
    # Generated Goose core is engine-class by construction (app.goose entry).
    check_semantic_descriptor(descriptor, findings)
    for relative_source in SEMANTIC_SOURCES:
        source_file = repository_root / relative_source
        if not source_file.is_file():
            findings.append(f"VIOLATION [L1] semantic source missing: {relative_source}")
    # Fail closed when the descriptor drifts from the Makefile CORE_OBJS rules.
    makefile_path = repository_root / "Makefile"
    if makefile_path.is_file():
        makefile_text = makefile_path.read_text(encoding="utf-8", errors="replace")
        for relative_source in SEMANTIC_SOURCES:
            if relative_source not in makefile_text:
                findings.append(
                    f"VIOLATION [L1] semantic source {relative_source} not found in Makefile; "
                    "sync SEMANTIC_SOURCES with CORE_OBJS"
                )


def run_checks(repository_root: Path, target_descriptors: list[dict], include_builtin_semantic: bool = True) -> list[str]:
    """Runs every boundary rule and returns violation/exception lines."""
    findings: list[str] = []
    source_root = repository_root / "src"
    check_goose_boundaries(source_root, findings)
    check_c_boundaries(source_root, findings)
    if include_builtin_semantic:
        check_builtin_semantic_descriptor(repository_root, findings)
    for descriptor in target_descriptors:
        check_semantic_descriptor(descriptor, findings)
    return findings


def write_fixture_tree(root: Path, files: dict[str, str]) -> Path:
    """Writes a disposable src tree for self-test fixtures."""
    for relative_name, content in files.items():
        destination = root / relative_name
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(content, encoding="utf-8")
    return root


def run_self_test() -> int:
    """Proves rejection and acceptance on disposable fixture trees."""
    expectations = []

    def violations_in(fixture_files: dict[str, str], descriptors: list[dict]) -> list[str]:
        with tempfile.TemporaryDirectory() as temporary_root:
            fixture_root = Path(temporary_root)
            write_fixture_tree(fixture_root, fixture_files)
            findings = run_checks(fixture_root, descriptors, include_builtin_semantic=False)
            return [line for line in findings if line.startswith("VIOLATION")]

    def expect(label: str, fixture_files: dict[str, str], descriptors: list[dict], *, rejected: bool):
        violations = violations_in(fixture_files, descriptors)
        expectations.append((label, bool(violations) == rejected, violations))

    expect(
        "engine Goose importing platform module rejected",
        {
            "src/app.goose": "import html.evil;\n",
            "src/html/evil.goose": "import operating_systems.win32.evil;\n",
            "src/operating_systems/win32/evil.goose": "// platform fixture\n",
        },
        [],
        rejected=True,
    )
    expect(
        "engine C including windows.h unguarded rejected",
        {
            "src/app.goose": "// entry fixture\n",
            "src/layout/evil.c": "#include <windows.h>\nint evil_anchor;\n",
        },
        [],
        rejected=True,
    )
    expect(
        "guarded engine platform include without exception rejected",
        {
            "src/app.goose": "// entry fixture\n",
            "src/layout/evil.c": "#ifdef _WIN32\n#include <windows.h>\n#endif\nint evil_anchor;\n",
        },
        [],
        rejected=True,
    )
    expect(
        "base Goose importing engine module rejected",
        {
            "src/app.goose": "import character_encoding.bad;\n",
            "src/character_encoding/bad.goose": "import document.types;\n",
            "src/document/types.goose": "// engine fixture\n",
        },
        [],
        rejected=True,
    )
    expect(
        "indirect GPU link into semantic target rejected",
        {"src/app.goose": "// entry fixture\n"},
        [
            {
                "name": "semantic-fixture",
                "objects": [],
                "links": [{"name": "hokka_v8", "objects": [], "links": ["wgpu_native"]}],
            }
        ],
        rejected=True,
    )
    expect(
        "valid platform adapter accepted",
        {
            "src/app.goose": "// entry fixture\n",
            "src/operating_systems/win32/adapter.cpp": "#include <windows.h>\nint adapter_anchor;\n",
            "src/input/shell_input.h": '#include "operating_systems/platform_abi.h"\n',
        },
        [],
        rejected=False,
    )

    expect(
        "engine C importing windows.h via #import rejected",
        {
            "src/app.goose": "// entry fixture\n",
            "src/layout/evil.c": "#import <windows.h>\nint evil_anchor;\n",
        },
        [],
        rejected=True,
    )
    expect(
        "exception lookalike module document.types_evil rejected",
        {
            "src/app.goose": "import character_encoding.bad;\n",
            "src/character_encoding/bad.goose": "import document.types_evil;\n",
            "src/document/types_evil.goose": "// engine fixture\n",
        },
        [],
        rejected=True,
    )
    expect(
        "second same-line Goose platform import rejected",
        {
            "src/app.goose": "import html.evil;\n",
            "src/html/evil.goose": "import html.other; import operating_systems.win32.evil;\n",
            "src/html/other.goose": "// engine fixture\n",
            "src/operating_systems/win32/evil.goose": "// platform fixture\n",
        },
        [],
        rejected=True,
    )
    expect(
        "unclassified new directory rejected",
        {
            "src/app.goose": "// entry fixture\n",
            "src/mysterydir/thing.goose": "// unclassified fixture\n",
        },
        [],
        rejected=True,
    )

    failures = 0
    for label, passed, violations in expectations:
        print(f"[{'PASS' if passed else 'FAIL'}] boundaries self-test: {label}")
        if not passed:
            failures += 1
            for violation in violations:
                print(f"    {violation}")
    if failures:
        print(f"[FAIL] BOUNDARIES SELF-TEST: {failures} expectation(s) violated")
        return 1
    print(f"[PASS] BOUNDARIES SELF-TEST: {len(expectations)} expectations enforced")
    return 0


def main() -> int:
    """Dispatches tree checks, target-descriptor checks and the self-test."""
    parser = argparse.ArgumentParser(description="Foundation module-boundary checker (#280)")
    parser.add_argument("--root", default=str(ROOT), help="repository root to scan")
    parser.add_argument("--target-json", action="append", default=[],
                        help="semantic target descriptor JSON (repeatable)")
    parser.add_argument("--self-test", action="store_true")
    arguments = parser.parse_args()

    if arguments.self_test:
        return run_self_test()

    repository_root = Path(arguments.root)
    descriptors = []
    for descriptor_path in arguments.target_json:
        descriptors.append(json.loads(Path(descriptor_path).read_text(encoding="utf-8")))
    findings = run_checks(repository_root, descriptors)
    violations = [line for line in findings if line.startswith("VIOLATION")]
    exceptions = [line for line in findings if line.startswith("EXCEPTION")]
    for line in findings:
        print(line)
    print(
        f"BOUNDARIES: {len(exceptions)} documented exception(s), "
        f"{len(violations)} violation(s)"
    )
    if violations:
        print("[FAIL] MODULE BOUNDARIES: forbidden edges found")
        return 1
    print("[PASS] MODULE BOUNDARIES: no unexcepted forbidden edges")
    return 0


if __name__ == "__main__":
    sys.exit(main())
