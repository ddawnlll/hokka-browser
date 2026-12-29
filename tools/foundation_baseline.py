#!/usr/bin/env python3
# ============================================================================
# tools/foundation_baseline.py — Foundation F1 baseline capture and comparison
# ============================================================================
#
# WHY
#   The 0.10 Foundation RFC requires migration tolerances to be frozen before
#   any source move, and issue #277 requires a repeatable comparison harness:
#   a changed exported symbol, layout, pixel or WPT result must fail the
#   comparison. This tool captures the pre-migration state of a host and
#   compares later captures against the frozen baseline.
#
# WHAT
#   capture     Records commit, toolchain pins, fixture hashes, the generated
#               Goose header (export surface + layouts) hash, object symbols
#               when a symbol tool is available, Windows smoke-check runs
#               (20-run medians for wall time and working set), Windows
#               screenshot pixels for the named fixtures, POSIX CLI outputs
#               when build/hokka exists, and the pure-Python gate results.
#               Anything a host cannot run is recorded under "blocked" with
#               a reason; capture never invents a measurement.
#   compare     Fails (exit 1) when a candidate capture breaches the frozen
#               baseline: symbol or layout drift, exact smoke-field drift,
#               screenshot pixel diffs beyond the frozen budget, POSIX
#               output-hash or per-test WPT drift, gate exit-code drift, or
#               metric medians outside the frozen relative band.
#   self-test   Proves the comparator on disposable copies: an unchanged
#               copy passes; a removed symbol, a flipped pixel block, a
#               flipped WPT status and an out-of-band metric each fail.
#
# WHERE
#   developer shell ──runs──▶ capture|compare|self-test (this file)
#   reads   build/hokka_core.h, build/hokka_core.lib, build/Hokka.exe or
#           build/hokka, tests/fixtures/*, toolchain pins, VERSION
#   writes  a baseline JSON plus modal screenshot PNGs beside it
#
# INVARIANTS
#   - Tolerances live in the baseline and are frozen at capture time; the
#     candidate's own tolerance block is ignored during comparison.
#   - Symbols, header hash, smoke exact fields, POSIX hashes and WPT
#     statuses are exact-match. Only wall-time/memory medians and screenshot
#     pixels carry a predeclared budget.
#   - A section present in the baseline but blocked or missing in the
#     candidate is a breach, never a silent skip.
#
# MONOGRAPH   [M:I10] [M:0.5.2§12.1]
# ============================================================================
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import platform
import re
import shutil
import statistics
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCHEMA = "hokka.foundation-baseline/v1"

# Frozen tolerance bands, written into every captured baseline before any
# migration code changes (#277). Screenshot bytes vary between PNG encodes
# and a small number of pixels vary between runs on the Windows host (see
# RESULTS.md in docs/evidence/issue-277), so pixels carry a budget instead
# of a byte hash; the budget still fails on a real rendering change.
METRIC_RELATIVE_BAND = 0.20
SCREENSHOT_MAX_DIFFERING_PIXEL_FRACTION = 0.001
SCREENSHOT_MAX_MEAN_ABSOLUTE_CHANNEL_DELTA = 0.1

SMOKE_FIXTURE = "tests/fixtures/welcome.html"
SCREENSHOT_FIXTURES = {
    "welcome": "tests/fixtures/welcome.html",
    "layout_box_model": "tests/fixtures/layout_box_model.html",
    "image_memory_scroll": "tests/fixtures/image_memory/scroll.html",
}
PURE_PYTHON_GATES = [
    ("citations", ["tools/check-citations.py"]),
    ("l10n-check", ["tools/gen-l10n-tables.py", "--check"]),
    ("hardcoded-strings-check", ["tools/check-hardcoded-strings.py"]),
    ("evidence-contract-self-test", ["tests/judges/evidence_contract.py", "--self-test"]),
]


def load_evidence_png_reader():
    """Imports read_png from tests/judges/evidence_contract.py by path.

    The validator's PNG reader is the single in-repo implementation; this
    harness reuses it instead of growing a second unfiltering code path.
    """
    module_path = ROOT / "tests" / "judges" / "evidence_contract.py"
    spec = importlib.util.spec_from_file_location("evidence_contract", module_path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module.read_png


READ_PNG = None


def sha256_of_bytes(data: bytes) -> str:
    """Returns the lowercase hex SHA-256 of an in-memory byte string."""
    return hashlib.sha256(data).hexdigest()


def sha256_of_file(path: Path) -> str:
    """Returns the lowercase hex SHA-256 of a file's bytes."""
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run_capture(command: list[str], timeout_seconds: int = 300) -> dict:
    """Runs one external command and records exit code, output and wall time.

    Returns a dictionary with the exact argv, exit code, combined wall-clock
    milliseconds and the SHA-256 of stdout+stderr. Raises OSError to the
    caller when the executable itself cannot be started.
    """
    started = time.perf_counter()
    completed = subprocess.run(
        command, cwd=ROOT, capture_output=True, timeout=timeout_seconds
    )
    wall_milliseconds = (time.perf_counter() - started) * 1000.0
    return {
        "command": command,
        "exit_code": completed.returncode,
        "wall_ms": wall_milliseconds,
        "stdout": completed.stdout.decode("utf-8", errors="replace"),
        "stderr": completed.stderr.decode("utf-8", errors="replace"),
    }


def median_of(values: list[float]) -> float:
    """Returns the median of a non-empty numeric list."""
    return float(statistics.median(values))


def read_text_if_present(path: Path) -> str:
    """Returns a file's text with surrounding whitespace removed, or ''."""
    if not path.is_file():
        return ""
    return path.read_text(encoding="utf-8").strip()


def find_goose_binary() -> Path | None:
    """Locates the pinned Goose binary under .toolchain, or returns None."""
    toolchain_directory = ROOT / ".toolchain"
    if not toolchain_directory.is_dir():
        return None
    candidates = sorted(toolchain_directory.rglob("goose.exe")) + sorted(
        toolchain_directory.rglob("goose")
    )
    # Skip documentation files that happen to share the name prefix.
    executables = [
        candidate
        for candidate in candidates
        if candidate.is_file() and candidate.suffix in ("", ".exe")
        and candidate.name in ("goose", "goose.exe")
    ]
    return executables[0] if executables else None


def goose_version_line(binary_path: Path) -> str:
    """Returns the first line of `goose --version` for a pinned binary."""
    completed = subprocess.run(
        [str(binary_path), "--version"], capture_output=True, text=True, timeout=60
    )
    lines = (completed.stdout + completed.stderr).splitlines()
    return lines[0].strip() if lines else ""


def collect_environment() -> dict:
    """Records host, commit, toolchain pins and the VERSION file content."""
    commit = subprocess.run(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True, timeout=60
    ).stdout.strip()
    branch = subprocess.run(
        ["git", "branch", "--show-current"], cwd=ROOT, capture_output=True, text=True, timeout=60
    ).stdout.strip()
    goose_binary_path = find_goose_binary()
    processor_name = platform.processor()
    if sys.platform.startswith("win") and hasattr(platform, "win32_ver"):
        try:
            import winreg

            with winreg.OpenKey(
                winreg.HKEY_LOCAL_MACHINE,
                r"HARDWARE\DESCRIPTION\System\CentralProcessor\0",
            ) as key:
                processor_name = winreg.QueryValueEx(key, "ProcessorNameString")[0]
        except OSError:
            pass
    return {
        "commit": commit,
        "branch": branch,
        "captured_at_utc": datetime.now(timezone.utc).isoformat(),
        "platform": {
            "os": platform.system() + " " + platform.release(),
            "build": platform.version(),
            "arch": platform.machine(),
            "processor": processor_name.strip(),
            "python": sys.version.split()[0],
        },
        "toolchain": {
            "goose_pin": read_text_if_present(ROOT / "toolchain/goose-version.txt"),
            "goose_binary": str(goose_binary_path.relative_to(ROOT))
            if goose_binary_path
            else None,
            "goose_version": goose_version_line(goose_binary_path)
            if goose_binary_path
            else None,
            "v8_pin": read_text_if_present(ROOT / "toolchain/v8-version.txt"),
            "version_file": read_text_if_present(ROOT / "VERSION"),
        },
    }


def collect_fixture_hashes() -> dict:
    """Hashes every input fixture the baseline freezes, keyed by repo path."""
    fixture_paths = [
        "tests/fixtures/welcome.html",
        "tests/fixtures/layout_box_model.html",
        "tests/fixtures/image_memory/scroll.html",
        "tests/fixtures/image_memory/manifest.json",
    ]
    hashes = {}
    for relative_path in fixture_paths:
        absolute_path = ROOT / relative_path
        if absolute_path.is_file():
            hashes[relative_path] = {
                "sha256": sha256_of_file(absolute_path),
                "bytes": absolute_path.stat().st_size,
            }
    return hashes


def collect_header_surface(header_path: Path) -> dict:
    """Extracts exported function names and hashes the generated header.

    The generated hokka_core.h declares every Goose export and every struct
    layout, so its hash plus the declaration list freeze the ABI surface
    and data layouts without needing a platform symbol tool.
    """
    header_text = header_path.read_text(encoding="utf-8", errors="replace")
    symbols = sorted(set(re.findall(r"\b(hokka_[a-z0-9_]+)\s*\(", header_text)))
    return {
        "header_path": str(header_path.relative_to(ROOT)),
        "header_sha256": sha256_of_file(header_path),
        "header_bytes": header_path.stat().st_size,
        "header_symbols": symbols,
    }


def collect_object_symbols(library_path: Path) -> tuple[list[str] | None, str | None]:
    """Lists defined hokka_* text symbols of a static library via llvm-nm.

    Returns (symbols, tool_path) on success or (None, reason) when no
    symbol tool is available on this host.
    """
    tool_path = shutil.which("llvm-nm")
    if tool_path is None:
        known_location = Path(
            "C:/Users/lgtm/AppData/Local/RosBE/pkgs/20261015/llvm-mingw/bin/llvm-nm.exe"
        )
        if known_location.is_file():
            tool_path = str(known_location)
    if tool_path is None:
        return None, "llvm-nm not found on PATH"
    completed = subprocess.run(
        [tool_path, str(library_path)], capture_output=True, text=True, timeout=300
    )
    if completed.returncode != 0:
        return None, f"llvm-nm exited {completed.returncode}"
    symbols = sorted(
        {
            match.group(1)
            for match in re.finditer(r"\sT\s+(hokka_[a-z0-9_]+)\s*$", completed.stdout, re.M)
        }
    )
    return symbols, tool_path


SMOKE_LINE = re.compile(
    r'title="(?P<title>.*?)" nodes=(?P<nodes>\d+) scene=(?P<scene>\d+) '
    r"semantic=(?P<semantic>\d+) content_h=(?P<content_h>[0-9.]+)"
)
WORKING_SET_LINE = re.compile(r"working_set_kib=(\d+)")


def measure_smoke_runs(executable_path: Path, extra_flags: list[str], runs: int) -> dict:
    """Runs the Windows --smoke-check mode repeatedly and summarises it.

    Records the exact-match fields (title, node/scene/semantic counts and
    content height) from the first run plus per-run wall times and working
    set values with their medians.
    """
    wall_values = []
    working_set_values = []
    exact_fields = None
    for _run_index in range(runs):
        command = [str(executable_path), *extra_flags, "--smoke-check", SMOKE_FIXTURE]
        started = time.perf_counter()
        completed = subprocess.run(
            command, cwd=ROOT, capture_output=True, text=True, timeout=300
        )
        wall_values.append((time.perf_counter() - started) * 1000.0)
        if completed.returncode != 0:
            raise RuntimeError(
                f"smoke-check failed ({' '.join(extra_flags)}): {completed.stderr.strip()}"
            )
        match = SMOKE_LINE.search(completed.stdout)
        if match is None:
            raise RuntimeError(f"smoke-check output unparseable: {completed.stdout!r}")
        if exact_fields is None:
            exact_fields = {
                "title": match.group("title"),
                "nodes": int(match.group("nodes")),
                "scene": int(match.group("scene")),
                "semantic": int(match.group("semantic")),
                "content_h": match.group("content_h"),
            }
        working_match = WORKING_SET_LINE.search(completed.stdout)
        if working_match:
            working_set_values.append(int(working_match.group(1)))
    return {
        "runs": runs,
        "exact": exact_fields,
        "wall_ms_values": [round(value, 3) for value in wall_values],
        "wall_ms_median": round(median_of(wall_values), 3),
        "working_set_kib_values": working_set_values,
        "working_set_kib_median": median_of(working_set_values)
        if working_set_values
        else None,
    }


def pixel_difference(first_pixels: bytes, second_pixels: bytes, channels: int) -> dict:
    """Counts differing pixels and channel deltas between two RGBA buffers."""
    differing_pixels = 0
    total_absolute_delta = 0
    max_channel_delta = 0
    for index in range(0, len(first_pixels), channels):
        delta_sum = 0
        for channel in range(channels):
            delta = abs(first_pixels[index + channel] - second_pixels[index + channel])
            delta_sum += delta
            if delta > max_channel_delta:
                max_channel_delta = delta
        if delta_sum:
            differing_pixels += 1
            total_absolute_delta += delta_sum
    mean_delta = (
        total_absolute_delta / (len(first_pixels)) if first_pixels else 0.0
    )
    return {
        "differing_pixels": differing_pixels,
        "max_channel_delta": max_channel_delta,
        "mean_absolute_channel_delta": mean_delta,
    }


def capture_screenshot_fixture(
    executable_path: Path, fixture_path: str, shots: int, output_directory: Path
) -> dict:
    """Captures repeated Windows screenshots and freezes the modal pixels.

    PNG file bytes vary between encodes, so the freeze is the decoded pixel
    buffer: the most frequent exact pixel hash across the shots wins, the
    winning shot is copied to the reference file, and every other shot's
    pixel difference against the reference is recorded as observed variance.
    """
    global READ_PNG
    if READ_PNG is None:
        READ_PNG = load_evidence_png_reader()
    decoded_shots = []
    for shot_index in range(shots):
        shot_name = f"shot-{shot_index + 1}.png"
        shot_path = output_directory / shot_name
        completed = subprocess.run(
            [str(executable_path), "--screenshot", str(shot_path), "--url", fixture_path],
            cwd=ROOT,
            capture_output=True,
            text=True,
            timeout=300,
        )
        if completed.returncode != 0 or not shot_path.is_file():
            raise RuntimeError(
                f"screenshot failed for {fixture_path}: {completed.stderr.strip()}"
            )
        image = READ_PNG(shot_path)
        pixel_bytes = bytes(image["pixels"])
        decoded_shots.append(
            {
                "path": shot_path,
                "pixels": pixel_bytes,
                "pixel_sha256": sha256_of_bytes(pixel_bytes),
                "width": image["width"],
                "height": image["height"],
                "channels": image["channels"],
            }
        )
    hashes = [shot["pixel_sha256"] for shot in decoded_shots]
    modal_hash = max(set(hashes), key=hashes.count)
    modal_shot = next(shot for shot in decoded_shots if shot["pixel_sha256"] == modal_hash)
    reference_path = output_directory / "reference.png"
    shutil.copyfile(modal_shot["path"], reference_path)
    variant_differences = []
    for shot in decoded_shots:
        if shot["pixel_sha256"] != modal_hash:
            variant_differences.append(
                pixel_difference(modal_shot["pixels"], shot["pixels"], shot["channels"])
            )
    return {
        "fixture": fixture_path,
        "reference_file": str(reference_path.relative_to(output_directory.parent.parent)),
        "reference_pixel_sha256": modal_hash,
        "width": modal_shot["width"],
        "height": modal_shot["height"],
        "channels": modal_shot["channels"],
        "shots": shots,
        "modal_count": hashes.count(modal_hash),
        "variant_differences": variant_differences,
    }


def collect_windows_section(shots: int, runs: int, output_directory: Path, blocked: list) -> dict | None:
    """Captures the Windows sections when build/Hokka.exe exists."""
    executable_path = ROOT / "build" / "Hokka.exe"
    if not executable_path.is_file():
        blocked.append(
            {
                "area": "windows_smoke_and_screenshots",
                "reason": "build/Hokka.exe absent; run src/operating_systems/win32/build-windows-app.ps1 first",
            }
        )
        return None
    screenshots = {}
    for fixture_key, fixture_path in SCREENSHOT_FIXTURES.items():
        fixture_directory = output_directory / fixture_key
        fixture_directory.mkdir(parents=True, exist_ok=True)
        screenshots[fixture_key] = capture_screenshot_fixture(
            executable_path, fixture_path, shots, fixture_directory
        )
    probe_path = output_directory / "probe-backend.txt"
    subprocess.run(
        [str(executable_path), "--probe-backend", str(probe_path)],
        cwd=ROOT,
        capture_output=True,
        text=True,
        timeout=300,
    )
    probe_text = probe_path.read_text(encoding="utf-8").strip() if probe_path.is_file() else ""
    return {
        "executable": "build/Hokka.exe",
        "executable_sha256": sha256_of_file(executable_path),
        "smoke_js": measure_smoke_runs(executable_path, [], runs),
        "smoke_no_js": measure_smoke_runs(executable_path, ["--no-js"], runs),
        "probe_backend": probe_text,
        "screenshots": screenshots,
    }


def collect_posix_section(blocked: list) -> dict | None:
    """Captures POSIX CLI sections when build/hokka exists, else blocked.

    Freezes --semantic/--scene stdout hashes and --render-ppm hashes for the
    named fixtures, the deterministic --bench counts, and per-test WPT smoke
    statuses when the pinned WPT checkout is present.
    """
    executable_path = ROOT / "build" / "hokka"
    if not executable_path.is_file():
        blocked.append(
            {
                "area": "posix_cli",
                "reason": "build/hokka absent; the POSIX CLI needs make with pkg-config harfbuzz/freetype2 (no such host available here)",
            }
        )
        blocked.append(
            {
                "area": "wpt071",
                "reason": "wpt071 smoke needs build/hokka and a .toolchain/wpt checkout; unavailable on this host",
            }
        )
        return None
    section = {"executable": "build/hokka", "semantic_sha256": {}, "scene_sha256": {}, "render_ppm_sha256": {}}
    for fixture_key, fixture_path in SCREENSHOT_FIXTURES.items():
        semantic = run_capture([str(executable_path), "--semantic", fixture_path])
        section["semantic_sha256"][fixture_key] = sha256_of_bytes(
            semantic["stdout"].encode("utf-8")
        )
        scene = run_capture([str(executable_path), "--scene", fixture_path])
        section["scene_sha256"][fixture_key] = sha256_of_bytes(scene["stdout"].encode("utf-8"))
        ppm_path = ROOT / "build" / "foundation-baseline-frame.ppm"
        completed = subprocess.run(
            [str(executable_path), "--render-ppm", fixture_path, str(ppm_path)],
            cwd=ROOT,
            capture_output=True,
            timeout=300,
        )
        if completed.returncode == 0 and ppm_path.is_file():
            section["render_ppm_sha256"][fixture_key] = sha256_of_file(ppm_path)
    bench = run_capture([str(executable_path), "--bench", SMOKE_FIXTURE])
    try:
        bench_json = json.loads(bench["stdout"])
        section["bench_counts"] = {
            key: bench_json.get(key)
            for key in (
                "dom_nodes",
                "shared_styles",
                "css_rules",
                "scene_items",
                "semantic_nodes",
                "content_height_px",
            )
        }
    except json.JSONDecodeError:
        section["bench_counts"] = None
    wpt_output = ROOT / "build" / "wpt071-smoke.json"
    wpt_checkout = ROOT / ".toolchain" / "wpt"
    if wpt_checkout.is_dir() and wpt_output.is_file():
        try:
            report = json.loads(wpt_output.read_text(encoding="utf-8"))
            statuses = {}
            for suite in report.get("suites", []):
                for test in suite.get("tests", []):
                    statuses[test.get("file", "?")] = test.get("hokka_statuses")
            section["wpt_smoke_statuses"] = statuses
        except (OSError, json.JSONDecodeError):
            section["wpt_smoke_statuses"] = None
    else:
        blocked.append(
            {
                "area": "wpt071",
                "reason": "no .toolchain/wpt checkout or build/wpt071-smoke.json on this host",
            }
        )
        section["wpt_smoke_statuses"] = None
    return section


def collect_pure_python_gates() -> list:
    """Runs the host-independent Python gates from `make test` components."""
    gates = []
    for gate_name, gate_arguments in PURE_PYTHON_GATES:
        command = [sys.executable, *gate_arguments]
        try:
            result = run_capture(command, timeout_seconds=600)
            gates.append(
                {
                    "name": gate_name,
                    "command": " ".join(command),
                    "exit_code": result["exit_code"],
                    "output_sha256": sha256_of_bytes(
                        (result["stdout"] + result["stderr"]).encode("utf-8")
                    ),
                }
            )
        except (OSError, subprocess.TimeoutExpired) as failure:
            gates.append(
                {
                    "name": gate_name,
                    "command": " ".join(command),
                    "exit_code": None,
                    "output_sha256": None,
                    "error": str(failure),
                }
            )
    return gates


def build_baseline(shots: int, runs: int, output_path: Path) -> dict:
    """Assembles one host baseline document and writes it to output_path.

    Screenshot PNGs land in a shots/ directory beside the JSON; the JSON
    records only hashes and references so later captures compare cleanly.
    """
    output_directory = output_path.parent / "shots"
    output_directory.mkdir(parents=True, exist_ok=True)
    blocked = [
        {
            "area": "fonts",
            "reason": "system fonts are not pinned files on this host; screenshot pixel budget absorbs raster variance (recorded limitation)",
        }
    ]
    environment = collect_environment()
    header_surface = collect_header_surface(ROOT / "build" / "hokka_core.h")
    library_path = ROOT / "build" / "hokka_core.lib"
    posix_library_path = ROOT / "build" / "libhokka_core.a"
    object_symbols = None
    object_tool = None
    object_reason = None
    if library_path.is_file():
        object_symbols, object_tool = collect_object_symbols(library_path)
        if object_symbols is None:
            object_reason = object_tool
            object_tool = None
    elif posix_library_path.is_file():
        object_symbols, object_tool = collect_object_symbols(posix_library_path)
        if object_symbols is None:
            object_reason = object_tool
            object_tool = None
    else:
        object_reason = "neither build/hokka_core.lib nor build/libhokka_core.a present"
    if object_reason:
        blocked.append({"area": "object_symbols", "reason": object_reason})
    baseline = {
        "schema": SCHEMA,
        **environment,
        "fixtures": collect_fixture_hashes(),
        "abi": {
            **header_surface,
            "object_library": "build/hokka_core.lib"
            if library_path.is_file()
            else "build/libhokka_core.a",
            "object_symbols": object_symbols,
            "object_symbols_tool": object_tool,
        },
        "windows": collect_windows_section(shots, runs, output_directory, blocked)
        if sys.platform.startswith("win")
        else None,
        "posix": collect_posix_section(blocked),
        "gates": collect_pure_python_gates(),
        "blocked": blocked,
        "tolerances": {
            "metric_relative_band": METRIC_RELATIVE_BAND,
            "screenshot_max_differing_pixel_fraction": SCREENSHOT_MAX_DIFFERING_PIXEL_FRACTION,
            "screenshot_max_mean_absolute_channel_delta": SCREENSHOT_MAX_MEAN_ABSOLUTE_CHANNEL_DELTA,
        },
        "metrics": {},
    }
    if baseline["windows"]:
        baseline["metrics"] = {
            "smoke_js_wall_ms": baseline["windows"]["smoke_js"]["wall_ms_median"],
            "smoke_js_working_set_kib": baseline["windows"]["smoke_js"]["working_set_kib_median"],
            "smoke_no_js_wall_ms": baseline["windows"]["smoke_no_js"]["wall_ms_median"],
            "smoke_no_js_working_set_kib": baseline["windows"]["smoke_no_js"][
                "working_set_kib_median"
            ],
        }
    output_path.write_text(
        json.dumps(baseline, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    return baseline


def compare_metric_values(name: str, baseline_value, candidate_value, band: float, breaches: list) -> None:
    """Flags a metric whose candidate median leaves the frozen ±band."""
    if baseline_value is None or candidate_value is None:
        breaches.append(f"metric {name}: missing value (baseline={baseline_value}, candidate={candidate_value})")
        return
    if baseline_value == 0:
        if candidate_value != 0:
            breaches.append(f"metric {name}: baseline 0, candidate {candidate_value}")
        return
    relative_drift = abs(candidate_value - baseline_value) / abs(baseline_value)
    if relative_drift > band:
        breaches.append(
            f"metric {name}: baseline={baseline_value} candidate={candidate_value} "
            f"drift={relative_drift:.3f} exceeds band={band}"
        )


def compare_fixture_hashes(baseline: dict, candidate: dict, breaches: list) -> None:
    """Flags any frozen input fixture whose bytes changed."""
    for relative_path, record in baseline.get("fixtures", {}).items():
        candidate_record = candidate.get("fixtures", {}).get(relative_path)
        if candidate_record is None:
            breaches.append(f"fixture {relative_path}: missing in candidate")
        elif candidate_record.get("sha256") != record.get("sha256"):
            breaches.append(f"fixture {relative_path}: hash changed (input drift)")


def compare_abi_surface(baseline: dict, candidate: dict, breaches: list) -> None:
    """Flags exported-symbol drift and any change to the generated header."""
    baseline_abi = baseline.get("abi", {})
    candidate_abi = candidate.get("abi", {})
    if candidate_abi.get("header_sha256") != baseline_abi.get("header_sha256"):
        breaches.append("abi: generated hokka_core.h hash changed")
    baseline_symbols = set(baseline_abi.get("header_symbols") or [])
    candidate_symbols = set(candidate_abi.get("header_symbols") or [])
    for symbol in sorted(baseline_symbols - candidate_symbols):
        breaches.append(f"abi: exported symbol removed: {symbol}")
    for symbol in sorted(candidate_symbols - baseline_symbols):
        breaches.append(f"abi: exported symbol added: {symbol}")
    if baseline_abi.get("object_symbols") is not None:
        baseline_objects = set(baseline_abi["object_symbols"])
        candidate_objects = set(candidate_abi.get("object_symbols") or [])
        for symbol in sorted(baseline_objects - candidate_objects):
            breaches.append(f"abi: object symbol removed: {symbol}")
        for symbol in sorted(candidate_objects - baseline_objects):
            breaches.append(f"abi: object symbol added: {symbol}")


def compare_smoke_section(baseline: dict, candidate: dict, breaches: list) -> None:
    """Flags exact smoke-field drift between baseline and candidate."""
    for mode_name in ("smoke_js", "smoke_no_js"):
        baseline_mode = (baseline.get("windows") or {}).get(mode_name)
        if baseline_mode is None:
            continue
        candidate_mode = (candidate.get("windows") or {}).get(mode_name)
        if candidate_mode is None:
            breaches.append(f"windows.{mode_name}: missing in candidate")
            continue
        if candidate_mode.get("exact") != baseline_mode.get("exact"):
            breaches.append(
                f"windows.{mode_name}.exact: baseline={baseline_mode.get('exact')} "
                f"candidate={candidate_mode.get('exact')}"
            )


def compare_screenshots(
    baseline: dict, candidate: dict, baseline_path: Path, candidate_path: Path, breaches: list
) -> None:
    """Pixel-compares candidate screenshot references against the baseline.

    The baseline reference PNG and the candidate reference PNG are decoded
    and diffed; the frozen budget is a maximum differing-pixel fraction and
    a maximum mean absolute channel delta.
    """
    global READ_PNG
    if READ_PNG is None:
        READ_PNG = load_evidence_png_reader()
    tolerances = baseline.get("tolerances", {})
    max_fraction = tolerances.get(
        "screenshot_max_differing_pixel_fraction", SCREENSHOT_MAX_DIFFERING_PIXEL_FRACTION
    )
    max_mean_delta = tolerances.get(
        "screenshot_max_mean_absolute_channel_delta", SCREENSHOT_MAX_MEAN_ABSOLUTE_CHANNEL_DELTA
    )
    baseline_shots = (baseline.get("windows") or {}).get("screenshots", {})
    candidate_shots = (candidate.get("windows") or {}).get("screenshots", {})
    for fixture_key, baseline_shot in baseline_shots.items():
        candidate_shot = candidate_shots.get(fixture_key)
        if candidate_shot is None:
            breaches.append(f"screenshot {fixture_key}: missing in candidate")
            continue
        baseline_png = baseline_path.parent / baseline_shot["reference_file"]
        candidate_png = candidate_path.parent / candidate_shot["reference_file"]
        if not baseline_png.is_file() or not candidate_png.is_file():
            breaches.append(f"screenshot {fixture_key}: reference PNG missing on disk")
            continue
        baseline_image = READ_PNG(baseline_png)
        candidate_image = READ_PNG(candidate_png)
        if (candidate_image["width"], candidate_image["height"]) != (
            baseline_image["width"],
            baseline_image["height"],
        ):
            breaches.append(f"screenshot {fixture_key}: dimensions changed")
            continue
        difference = pixel_difference(
            bytes(baseline_image["pixels"]),
            bytes(candidate_image["pixels"]),
            baseline_image["channels"],
        )
        total_pixels = baseline_image["width"] * baseline_image["height"]
        differing_fraction = difference["differing_pixels"] / total_pixels
        if differing_fraction > max_fraction:
            breaches.append(
                f"screenshot {fixture_key}: {difference['differing_pixels']} differing pixels "
                f"(fraction {differing_fraction:.6f} exceeds {max_fraction})"
            )
        if difference["mean_absolute_channel_delta"] > max_mean_delta:
            breaches.append(
                f"screenshot {fixture_key}: mean channel delta "
                f"{difference['mean_absolute_channel_delta']:.4f} exceeds {max_mean_delta}"
            )


def compare_posix_section(baseline: dict, candidate: dict, breaches: list) -> None:
    """Flags POSIX output-hash, bench-count and WPT-status drift."""
    baseline_posix = baseline.get("posix")
    if baseline_posix is None:
        return
    candidate_posix = candidate.get("posix")
    if candidate_posix is None:
        breaches.append("posix: section present in baseline but missing in candidate")
        return
    for hash_field in ("semantic_sha256", "scene_sha256", "render_ppm_sha256"):
        for fixture_key, expected_hash in (baseline_posix.get(hash_field) or {}).items():
            if candidate_posix.get(hash_field, {}).get(fixture_key) != expected_hash:
                breaches.append(f"posix.{hash_field}.{fixture_key}: hash changed")
    if candidate_posix.get("bench_counts") != baseline_posix.get("bench_counts"):
        breaches.append(
            f"posix.bench_counts: baseline={baseline_posix.get('bench_counts')} "
            f"candidate={candidate_posix.get('bench_counts')}"
        )
    baseline_statuses = baseline_posix.get("wpt_smoke_statuses")
    if baseline_statuses:
        candidate_statuses = candidate_posix.get("wpt_smoke_statuses") or {}
        for test_file, expected_status in baseline_statuses.items():
            if candidate_statuses.get(test_file) != expected_status:
                breaches.append(f"posix.wpt_smoke_statuses.{test_file}: status changed")


def compare_gates(baseline: dict, candidate: dict, breaches: list) -> None:
    """Flags any pure-Python gate whose exit code drifted from the baseline."""
    candidate_gates = {gate["name"]: gate for gate in candidate.get("gates", [])}
    for baseline_gate in baseline.get("gates", []):
        candidate_gate = candidate_gates.get(baseline_gate["name"])
        if candidate_gate is None:
            breaches.append(f"gate {baseline_gate['name']}: missing in candidate")
        elif candidate_gate.get("exit_code") != baseline_gate.get("exit_code"):
            breaches.append(
                f"gate {baseline_gate['name']}: exit {baseline_gate.get('exit_code')} -> "
                f"{candidate_gate.get('exit_code')}"
            )


def compare_baselines(baseline: dict, candidate: dict, baseline_path: Path, candidate_path: Path) -> list[str]:
    """Returns every breach of the frozen baseline found in the candidate."""
    breaches: list[str] = []
    # The baseline's own tolerances must equal the frozen constants; a
    # loosened tolerance block in the JSON is itself a breach (#277 W1).
    expected_tolerances = {
        "metric_relative_band": METRIC_RELATIVE_BAND,
        "screenshot_max_differing_pixel_fraction": SCREENSHOT_MAX_DIFFERING_PIXEL_FRACTION,
        "screenshot_max_mean_absolute_channel_delta": SCREENSHOT_MAX_MEAN_ABSOLUTE_CHANNEL_DELTA,
    }
    if baseline.get("tolerances") != expected_tolerances:
        breaches.append(
            f"tolerances: baseline block {baseline.get('tolerances')} "
            f"differs from frozen constants {expected_tolerances}"
        )
    compare_fixture_hashes(baseline, candidate, breaches)
    compare_abi_surface(baseline, candidate, breaches)
    compare_smoke_section(baseline, candidate, breaches)
    compare_screenshots(baseline, candidate, baseline_path, candidate_path, breaches)
    compare_posix_section(baseline, candidate, breaches)
    compare_gates(baseline, candidate, breaches)
    band = baseline.get("tolerances", {}).get("metric_relative_band", METRIC_RELATIVE_BAND)
    for metric_name, baseline_value in (baseline.get("metrics") or {}).items():
        compare_metric_values(
            metric_name,
            baseline_value,
            (candidate.get("metrics") or {}).get(metric_name),
            band,
            breaches,
        )
    return breaches


def write_rgba_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    """Writes an RGBA PNG with filter-none rows (self-test mutations only)."""
    stride = width * 4
    raw_rows = bytearray()
    for row in range(height):
        raw_rows.append(0)
        raw_rows += pixels[row * stride:(row + 1) * stride]

    def chunk(kind: bytes, data: bytes) -> bytes:
        return (
            struct.pack(">I", len(data))
            + kind
            + data
            + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
        )

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png_bytes = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(bytes(raw_rows), 9))
        + chunk(b"IEND", b"")
    )
    path.write_bytes(png_bytes)


def copy_baseline_tree(baseline: dict, baseline_path: Path, destination_directory: Path) -> Path:
    """Copies a baseline JSON and its shots/ tree into a disposable directory."""
    destination_directory.mkdir(parents=True, exist_ok=True)
    shots_source = baseline_path.parent / "shots"
    if shots_source.is_dir():
        shutil.copytree(shots_source, destination_directory / "shots")
    destination_path = destination_directory / baseline_path.name
    destination_path.write_text(json.dumps(baseline, indent=2, sort_keys=True) + "\n")
    return destination_path


def run_self_test(baseline_path: Path) -> int:
    """Proves comparator sensitivity on disposable mutated candidate copies.

    Cases: unchanged copy passes; removed symbol fails; flipped pixels fail;
    flipped WPT status fails (synthetic statuses injected into both copies,
    labelled as such); out-of-band metric fails. Exit 1 if any expectation
    is violated.
    """
    global READ_PNG
    if READ_PNG is None:
        READ_PNG = load_evidence_png_reader()
    baseline = json.loads(baseline_path.read_text(encoding="utf-8"))
    expectations = []

    def check_case(label: str, mutated_baseline_path: Path, expect_breach: bool) -> None:
        candidate = json.loads(mutated_baseline_path.read_text(encoding="utf-8"))
        breaches = compare_baselines(
            baseline, candidate, baseline_path, mutated_baseline_path
        )
        passed = (len(breaches) > 0) == expect_breach
        expectations.append((label, passed, breaches))

    with tempfile.TemporaryDirectory() as temporary_root:
        temporary = Path(temporary_root)

        unchanged_path = copy_baseline_tree(baseline, baseline_path, temporary / "unchanged")
        check_case("unchanged copy passes", unchanged_path, expect_breach=False)

        symbol_mutated = json.loads(json.dumps(baseline))
        removed_symbol = symbol_mutated["abi"]["header_symbols"][0]
        symbol_mutated["abi"]["header_symbols"] = symbol_mutated["abi"]["header_symbols"][1:]
        symbol_path = copy_baseline_tree(symbol_mutated, baseline_path, temporary / "symbol")
        check_case(f"removed symbol {removed_symbol} fails", symbol_path, expect_breach=True)

        pixel_mutated = json.loads(json.dumps(baseline))
        pixel_baseline_path = copy_baseline_tree(pixel_mutated, baseline_path, temporary / "pixel")
        first_fixture = next(iter(pixel_mutated["windows"]["screenshots"].values()))
        reference_png = pixel_baseline_path.parent / first_fixture["reference_file"]
        image = READ_PNG(reference_png)
        pixels = bytearray(image["pixels"])
        channels = image["channels"]
        for y in range(20, 52):
            for x in range(20, 68):
                offset = (y * image["width"] + x) * channels
                for channel in range(channels):
                    pixels[offset + channel] = (pixels[offset + channel] + 128) % 256
        write_rgba_png(reference_png, image["width"], image["height"], bytes(pixels))
        check_case("flipped pixel block fails", pixel_baseline_path, expect_breach=True)

        synthetic_baseline = json.loads(json.dumps(baseline))
        synthetic_baseline["posix"] = {
            "executable": "synthetic",
            "semantic_sha256": {},
            "scene_sha256": {},
            "render_ppm_sha256": {},
            "bench_counts": None,
            "wpt_smoke_statuses": {"synthetic/test.html": ["PASS"]},
        }
        synthetic_path = copy_baseline_tree(synthetic_baseline, baseline_path, temporary / "wpt-base")
        flipped = json.loads(json.dumps(synthetic_baseline))
        flipped["posix"]["wpt_smoke_statuses"]["synthetic/test.html"] = ["FAIL"]
        flipped_path = copy_baseline_tree(flipped, baseline_path, temporary / "wpt-flipped")
        candidate = json.loads(flipped_path.read_text(encoding="utf-8"))
        breaches = compare_baselines(
            synthetic_baseline, candidate, synthetic_path, flipped_path
        )
        expectations.append(
            ("flipped WPT status fails (synthetic)", len(breaches) > 0, breaches)
        )

        metric_mutated = json.loads(json.dumps(baseline))
        first_metric = next(iter(metric_mutated["metrics"]))
        metric_mutated["metrics"][first_metric] = metric_mutated["metrics"][first_metric] * 1.5
        metric_path = copy_baseline_tree(metric_mutated, baseline_path, temporary / "metric")
        check_case(f"out-of-band metric {first_metric} fails", metric_path, expect_breach=True)

    failures = 0
    for label, passed, breaches in expectations:
        print(f"[{'PASS' if passed else 'FAIL'}] self-test: {label}")
        if not passed:
            failures += 1
            for breach in breaches:
                print(f"    breach: {breach}")
    if failures:
        print(f"[FAIL] FOUNDATION-BASELINE SELF-TEST: {failures} expectation(s) violated")
        return 1
    print(f"[PASS] FOUNDATION-BASELINE SELF-TEST: {len(expectations)} expectations enforced")
    return 0


def main() -> int:
    """Dispatches capture, compare and self-test modes."""
    parser = argparse.ArgumentParser(description="Foundation F1 baseline harness (#277)")
    subparsers = parser.add_subparsers(dest="mode", required=True)

    capture_parser = subparsers.add_parser("capture", help="capture a host baseline")
    capture_parser.add_argument("--out", required=True, help="baseline JSON output path")
    capture_parser.add_argument("--runs", type=int, default=20, help="smoke runs per mode")
    capture_parser.add_argument("--shots", type=int, default=5, help="screenshots per fixture")

    compare_parser = subparsers.add_parser("compare", help="compare candidate against baseline")
    compare_parser.add_argument("baseline", help="frozen baseline JSON")
    compare_parser.add_argument("candidate", help="candidate capture JSON")

    self_test_parser = subparsers.add_parser("self-test", help="mutation proof on copies")
    self_test_parser.add_argument("baseline", help="frozen baseline JSON")

    arguments = parser.parse_args()
    if arguments.mode == "capture":
        output_path = Path(arguments.out)
        if not output_path.is_absolute():
            output_path = ROOT / output_path
        baseline = build_baseline(arguments.shots, arguments.runs, output_path)
        print(f"captured baseline -> {output_path} (commit {baseline['commit'][:12]})")
        for entry in baseline["blocked"]:
            print(f"BLOCKED {entry['area']}: {entry['reason']}")
        return 0
    if arguments.mode == "compare":
        baseline_path = Path(arguments.baseline)
        candidate_path = Path(arguments.candidate)
        baseline = json.loads(baseline_path.read_text(encoding="utf-8"))
        candidate = json.loads(candidate_path.read_text(encoding="utf-8"))
        breaches = compare_baselines(baseline, candidate, baseline_path, candidate_path)
        for breach in breaches:
            print(f"[BREACH] {breach}")
        if breaches:
            print(f"[FAIL] FOUNDATION COMPARE: {len(breaches)} breach(es)")
            return 1
        print("[PASS] FOUNDATION COMPARE: candidate within frozen baseline")
        return 0
    if arguments.mode == "self-test":
        return run_self_test(Path(arguments.baseline))
    return 2


if __name__ == "__main__":
    sys.exit(main())
