#!/usr/bin/env python3
# ============================================================================
# portal_visual_judge.py: judge the native Wikipedia portal against Chrome
# ============================================================================
# WHY: Native rendering failures are not necessarily visible in Scene IR.
# WHAT: Compare independently captured screenshots and emit matching crops.
# WHERE: Native AppKit window + Chrome viewport → JSON and PNGs, via magick.
# INVARIANTS: Same 1020×800 pt viewport at 2x; never align or resize the page.
# MONOGRAPH: [M:I10] [M:H0] [M:0.5.2§4a]
# ============================================================================
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

SCALE = 2
NATIVE_VIEWPORT = (260, 0, 1020, 800)
DETAILS = {
    "branding": (395, 38, 230, 348),
    "languages": (235, 128, 550, 318),
    "search": (270, 457, 480, 136),
    "sister-projects": (10, 647, 970, 95),
}
# Bounds come from the reference, in page points, not from the candidate.
CASES = {
    "overall": ((0, 0, 1020, 740), .35),
    "wordmark": ((416, 47, 188, 42), .45),
    "globe": ((406, 194, 208, 191), .35),
    "search": ((280, 465, 460, 55), .47),
    "language-picker": ((350, 540, 320, 47), .48),
    "commons-logo": ((375, 670, 48, 62), .53),
    "wikivoyage-logo": ((585, 668, 55, 53), .53),
    "wiktionary-logo": ((799, 668, 50, 51), .53),
    **{
        f"language-{side}-{row + 1}": ((x - 45, 132 + row * 65, 90, 30), .56)
        for side, columns in [("left", (377, 322, 312, 322, 377)), ("right", (643, 697, 708, 697, 643))]
        for row, x in enumerate(columns)
    },
}


# Runs the already installed ImageMagick CLI and returns its bytes or fails.
def magick(*args):
    return subprocess.check_output(["magick", *map(str, args)], timeout=20)


# Returns an unscaled, 2x pixel crop corresponding to the page-points rectangle.
def crop(box):
    x, y, w, h = (v * SCALE for v in box)
    return ("-crop", f"{w}x{h}+{x}+{y}", "+repage")


# Averages pixels in ~6pt tiles to tolerate browser glyph and raster differences.
def sample(image, box):
    _, _, w, h = box
    return magick(image, *crop(box), "-background", "white", "-alpha", "remove",
                  "-colorspace", "sRGB", "-scale", f"{round(w / 6)}x{round(h / 6)}!", "-depth", 8, "rgb:-")


# Measures RGB disagreement normalized to total ink, so white area cannot hide a miss.
def ink_error(reference, candidate):
    if len(reference) != len(candidate) or not any(v < 245 for v in reference):
        raise ValueError("invalid sample or missing reference content")
    total = sum(255 - min(a, b) for a, b in zip(reference, candidate))
    return sum(abs(a - b) for a, b in zip(reference, candidate)) / total


# Validates exact backing dimensions instead of silently scaling screenshots.
def require_size(image, width, height):
    got = magick("identify", "-ping", "-format", "%w %h", image).decode()
    expected = f"{width * SCALE} {height * SCALE}"
    if got != expected:
        raise ValueError(f"{image}: got {got} pixels, expected {expected}")


# Converts macOS display colors to the standard sRGB profile used by Chrome.
def write_native_viewport(window, output):
    srgb = Path("/System/Library/ColorSync/Profiles/sRGB Profile.icc")
    magick(window, *crop(NATIVE_VIEWPORT), "-background", "white", "-alpha", "remove",
           "-profile", srgb, output)


# Scores the baseline or candidate and records enough information to replay it.
def main():
    parser = argparse.ArgumentParser(description="Judge a Hokka window against the fixed light Chrome portal viewport.")
    parser.add_argument("native_window", type=Path)
    parser.add_argument("chrome_viewport", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    require_size(args.native_window, 1280, 800)
    require_size(args.chrome_viewport, 1020, 800)
    args.output.mkdir(parents=True, exist_ok=True)
    native = args.output / "hokka-viewport.png"
    write_native_viewport(args.native_window, native)
    for name, box in DETAILS.items():
        magick(native, *crop(box), args.output / f"hokka-{name}.png")
        magick(args.chrome_viewport, *crop(box), args.output / f"chrome-{name}.png")

    results = []
    for name, (box, limit) in CASES.items():
        error = ink_error(sample(args.chrome_viewport, box), sample(native, box))
        status = "pass" if error <= limit else "fail"
        results.append(dict(id=f"PORTAL-{name}", status=status, box_points=box, ink_error=error, limit=limit))
        print(f"[{status.upper()}] PORTAL-{name}: {error:.3f} (limit {limit:.2f})")

    report = {"inputs_sha256": {
        "native_window": hashlib.sha256(args.native_window.read_bytes()).hexdigest(),
        "chrome_viewport": hashlib.sha256(args.chrome_viewport.read_bytes()).hexdigest(),
    }, "viewport_points": [1020, 800], "backing_scale": SCALE, "cases": results}
    (args.output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    return int(any(row["status"] == "fail" for row in results))


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, subprocess.SubprocessError, ValueError) as error:
        print(f"Invalid visual judge input or capture: {error}", file=sys.stderr)
        raise SystemExit(2)
