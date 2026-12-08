#!/usr/bin/env python3

# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 The Anser Contributors

"""html5lib-tests tokenizer and WPT tree-construction runner for anser."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

SKIP_TOKENIZER_FILES = {"xmlViolation.test"}
SKIP_TREE_PREFIXES = ("scripted_",)
STATE_MAP = {
    "Data state": "data",
    "RCDATA state": "rcdata",
    "RAWTEXT state": "rawtext",
    "Script data state": "script",
    "PLAINTEXT state": "plaintext",
    "CDATA section state": "cdata",
}


def has_lone_surrogate(text: str) -> bool:
    return any(0xD800 <= ord(ch) <= 0xDFFF for ch in text)


def decode_double_escaped(obj: object) -> object:
    if isinstance(obj, str):
        return obj.encode("utf-8").decode("unicode_escape")
    if isinstance(obj, list):
        return [decode_double_escaped(x) for x in obj]
    if isinstance(obj, dict):
        return {decode_double_escaped(k): decode_double_escaped(v) for k, v in obj.items()}
    return obj


def contains_surrogate_deep(obj: object) -> bool:
    if isinstance(obj, str):
        return has_lone_surrogate(obj)
    if isinstance(obj, list):
        return any(contains_surrogate_deep(x) for x in obj)
    if isinstance(obj, dict):
        return any(
            contains_surrogate_deep(k) or contains_surrogate_deep(v) for k, v in obj.items()
        )
    return False


def normalize_expected_tokens(tokens: list[object]) -> list[object]:
    """Coalesce adjacent Character tokens to match html5lib-tests comparison rules."""
    out: list[object] = []
    for tok in tokens:
        if (
            isinstance(tok, list)
            and len(tok) == 2
            and tok[0] == "Character"
            and out
            and isinstance(out[-1], list)
            and len(out[-1]) == 2
            and out[-1][0] == "Character"
        ):
            out[-1] = ["Character", out[-1][1] + tok[1]]
        else:
            out.append(tok)
    return out


def parse_dat_file(path: Path) -> list[dict[str, object]]:
    raw = path.read_bytes().decode("utf-8", errors="surrogateescape")
    tests: list[dict[str, object]] = []
    cur: dict[str, object] | None = None
    section: str | None = None
    buf: list[str] = []

    def finish_section() -> None:
        nonlocal cur, section, buf
        if cur is None or section is None:
            return
        text = "\n".join(buf)
        if section == "data":
            cur["data"] = text
        elif section == "document":
            lines = list(buf)
            while lines and lines[-1] == "":
                lines.pop()
            cur["document"] = "\n".join(lines) + ("\n" if lines else "")
        elif section == "document-fragment":
            cur["fragment"] = text
        elif section == "script-on":
            cur["script"] = "on"
        elif section == "script-off":
            cur["script"] = "off"
        buf = []

    for line in raw.split("\n"):
        if line == "#data":
            finish_section()
            if cur is not None:
                tests.append(cur)
            cur = {"data": "", "document": "", "fragment": None, "script": None}
            section = "data"
            buf = []
        elif line in (
            "#errors",
            "#new-errors",
            "#document",
            "#document-fragment",
            "#script-on",
            "#script-off",
        ):
            finish_section()
            section = line[1:]
            buf = []
            if section == "script-on" and cur is not None:
                cur["script"] = "on"
            elif section == "script-off" and cur is not None:
                cur["script"] = "off"
        else:
            if section is not None:
                buf.append(line)
    finish_section()
    if cur is not None:
        tests.append(cur)
    return tests


def run_batch(bin_path: Path, batch_bytes: bytes) -> list[dict[str, object]]:
    with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as tf:
        tf.write(batch_bytes)
        tmp_path = Path(tf.name)
    try:
        proc = subprocess.run(
            [str(bin_path), "batch", str(tmp_path)],
            capture_output=True,
            check=False,
        )
        if proc.returncode != 0:
            err_txt = proc.stderr.decode("utf-8", errors="replace")
            raise RuntimeError(f"anser batch failed (rc={proc.returncode}): {err_txt}")
        lines = proc.stdout.decode("utf-8", errors="replace").split("\n")
        return [json.loads(line) for line in lines if line.strip()]
    finally:
        tmp_path.unlink(missing_ok=True)


def run_tokenizer_suite(bin_path: Path, tok_dir: Path, show_failures: int) -> tuple[int, int, int]:
    batch = bytearray()
    cases: list[tuple[str, str, str, list[object]]] = []
    skipped = 0

    for path in sorted(tok_dir.glob("*.test")):
        if path.name in SKIP_TOKENIZER_FILES:
            data = json.loads(path.read_text(encoding="utf-8"))
            skipped += len(data.get("tests", []))
            continue
        data = json.loads(path.read_text(encoding="utf-8"))
        for tc in data.get("tests", []):
            is_dbl = bool(tc.get("doubleEscaped", False))
            inp = tc.get("input", "")
            exp = tc.get("output", [])
            if is_dbl:
                inp = decode_double_escaped(inp)
                exp = decode_double_escaped(exp)
            if not isinstance(inp, str) or has_lone_surrogate(inp) or contains_surrogate_deep(exp):
                skipped += 1
                continue
            states = tc.get("initialStates") or ["Data state"]
            last_tag = tc.get("lastStartTag", "")
            raw_in = inp.encode("utf-8")
            norm_exp = normalize_expected_tokens(exp)
            for st in states:
                st_key = STATE_MAP.get(st)
                if not st_key:
                    skipped += 1
                    continue
                hdr = f"T|{st_key}|{last_tag}|{len(raw_in)}\n".encode("ascii")
                batch.extend(hdr)
                batch.extend(raw_in)
                cases.append((path.name, tc.get("description", ""), inp, norm_exp))

    results = run_batch(bin_path, bytes(batch))
    assert len(results) == len(cases), f"batch mismatch: {len(results)} vs {len(cases)}"

    passed = 0
    failed = 0
    per_file: dict[str, Counter[str]] = {}
    shown = 0
    for (fname, desc, inp, exp), res in zip(cases, results, strict=True):
        c = per_file.setdefault(fname, Counter())
        if res.get("ok") and res.get("out") == exp:
            passed += 1
            c["pass"] += 1
        else:
            failed += 1
            c["fail"] += 1
            if shown < show_failures:
                shown += 1
                print(f"  [TOK FAIL] {fname}: {desc}")
                print(f"    in : {inp!r}")
                print(f"    exp: {exp!r}")
                print(f"    got: {res.get('out') if res.get('ok') else res.get('err')!r}")

    print("=== TOKENIZER (html5lib-tests) ===")
    for fname, c in sorted(per_file.items()):
        tot = c["pass"] + c["fail"]
        pct = c["pass"] * 100.0 / max(tot, 1)
        print(f"  {fname:30s}: {c['pass']:4d}/{tot:4d} ({pct:5.1f}%)")
    tot_exec = passed + failed
    print(
        f"  TOTAL: {passed}/{tot_exec} ({passed * 100.0 / max(tot_exec, 1):.2f}%)"
        f" | skipped={skipped}\n"
    )
    return passed, failed, skipped


def run_tree_suite(bin_path: Path, tree_dir: Path, show_failures: int) -> tuple[int, int, int]:
    batch = bytearray()
    cases: list[tuple[str, int, str, str, str]] = []
    skipped = 0

    for path in sorted(tree_dir.glob("*.dat")):
        parsed = parse_dat_file(path)
        if path.name.startswith(SKIP_TREE_PREFIXES):
            skipped += len(parsed)
            continue
        for idx, tc in enumerate(parsed):
            if tc.get("fragment") is not None:
                skipped += 1
                continue
            inp = str(tc["data"])
            exp = str(tc["document"])
            if has_lone_surrogate(inp) or has_lone_surrogate(exp):
                skipped += 1
                continue
            try:
                raw_in = inp.encode("utf-8")
            except UnicodeEncodeError:
                skipped += 1
                continue
            sc = "1" if tc.get("script") == "on" else "0"
            hdr = f"D|{sc}|{len(raw_in)}\n".encode("ascii")
            batch.extend(hdr)
            batch.extend(raw_in)
            cases.append((path.name, idx, sc, inp, exp))

    results = run_batch(bin_path, bytes(batch))
    assert len(results) == len(cases), f"batch mismatch: {len(results)} vs {len(cases)}"

    passed = 0
    failed = 0
    per_file: dict[str, Counter[str]] = {}
    shown = 0
    for (fname, idx, sc, inp, exp), res in zip(cases, results, strict=True):
        c = per_file.setdefault(fname, Counter())
        if res.get("ok") and res.get("out") == exp:
            passed += 1
            c["pass"] += 1
        else:
            failed += 1
            c["fail"] += 1
            if shown < show_failures:
                shown += 1
                print(f"  [TREE FAIL] {fname}#{idx} (script={sc}): in={inp!r}")
                print(f"    exp:\n{exp}    got:\n{res.get('out') if res.get('ok') else res.get('err')}")

    print("=== TREE CONSTRUCTION (WPT html5lib *.dat) ===")
    for fname, c in sorted(per_file.items()):
        tot = c["pass"] + c["fail"]
        pct = c["pass"] * 100.0 / max(tot, 1)
        if c["fail"] > 0 or show_failures > 0:
            print(f"  {fname:30s}: {c['pass']:4d}/{tot:4d} ({pct:5.1f}%)")
    tot_exec = passed + failed
    print(
        f"  TOTAL: {passed}/{tot_exec} ({passed * 100.0 / max(tot_exec, 1):.2f}%)"
        f" | skipped={skipped}\n"
    )
    return passed, failed, skipped


def main() -> int:
    repo = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=str(repo / "bin" / "anser.exe"))
    ap.add_argument("--tests-dir", default=str(repo / "vendor" / "html5lib-tests"))
    ap.add_argument("--suite", choices=["all", "tokenizer", "tree"], default="all")
    ap.add_argument("--show-failures", type=int, default=0)
    args = ap.parse_args()

    bin_path = Path(args.bin)
    tests_dir = Path(args.tests_dir)
    if not bin_path.is_file():
        print(f"Binary not found: {bin_path} (run `just build-cli` first)", file=sys.stderr)
        return 2

    if args.suite in ("all", "tokenizer"):
        tok_dir = tests_dir / "tokenizer"
        if tok_dir.is_dir():
            run_tokenizer_suite(bin_path, tok_dir, args.show_failures)
    if args.suite in ("all", "tree"):
        tree_dir = tests_dir / "tree-construction"
        if tree_dir.is_dir():
            run_tree_suite(bin_path, tree_dir, args.show_failures)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
