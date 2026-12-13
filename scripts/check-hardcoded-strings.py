# ============================================================================
# scripts/check-hardcoded-strings.py — hardcoded UI string regression gate (#238)
# ============================================================================
#
# WHY
#   The catalog only helps if new UI text cannot sneak back in as literals.
#   This gate fails `make test` when human-language literals (or Turkish
#   characters, the previous de-facto UI language) appear in migrated files
#   outside an explicit allowlist.
#
# WHAT
#   - Scans the migrated shared-UI files for string literals containing
#     Turkish-specific characters or multi-word English sentences.
#   - Markup/identifiers are exempt by construction: the rule needs either
#     a Turkish letter or at least two words with a lowercase letter, and
#     URLs, CSS, and data-hokka-cmd values do not match. The few legitimate
#     hits (format units like "MB", log prefixes) are allowlisted by exact
#     file+literal pair with a reason in ALLOWLIST below.
#
# WHERE
#   make hardcoded-strings-check (part of `make test`)
#   scripts/check-hardcoded-strings.py ──reads──▶ MIGRATED_FILES
#
# INVARIANTS
#   - Deterministic and offline; exit 1 lists every offending literal.
#   - Not-yet-migrated surfaces (DevTools, native panels) are listed in
#     docs/DEBT.md, not silently grandfathered here.
#
# MONOGRAPH   [M:HOKKA_UI] [M:I10]
# ============================================================================
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

MIGRATED_FILES = [
    "host/chrome_shell.c",
    "host/chrome_doc.c",
    "host/page_menu.c",
    "core/lifecycle.goose",
    "core/l10n.goose",
    "linux/hokka_linux.c",
    "ui/chrome/chrome.html",
]

TURKISH_CHARS = set("çÇğĞıİöÖşŞüÜ")

# Legitimate literals that match the heuristic but are not translatable UI
# text: (file, literal) -> why it is allowed.
ALLOWLIST = {
    ("host/chrome_shell.c", "%u MB"): "size unit, locale-invariant",
    ("host/chrome_doc.c", "%u MB"): "size unit, locale-invariant",
    ("host/chrome_shell.c", "width: %.1f%%"): "CSS declaration",
    ("host/chrome_doc.c", "width: %.1f%%"): "CSS declaration",
    ("host/chrome_doc.c", "fill on"): "CSS class pair, not prose",
    ("linux/hokka_linux.c", "xclip -selection clipboard -i >/dev/null 2>&1"): "shell command line",
    ("linux/hokka_linux.c", "V8 DevTools unavailable"): "developer diagnostic, not UI text",
}

STRING_RE = re.compile(r'"((?:[^"\\]|\\.)*)"', re.DOTALL)
MULTIWORD_RE = re.compile(r"[A-Za-z]{2,}\s+[A-Za-z]{2,}")


def strip_comments_and_strings(text: str) -> str:
    """Blanks comments, char literals and string bodies, keeping newlines.

    The gate scans what remains for literals, so prose inside comments
    (file headers quote example strings) can never false-positive, and
    escaped quotes cannot desync the literal finder.
    """
    out = []
    i = 0
    n = len(text)
    while i < n:
        pair = text[i:i + 2]
        if pair == "//":
            end = text.find("\n", i)
            if end == -1:
                break
            out.append("\n")
            i = end + 1
        elif pair == "/*":
            end = text.find("*/", i + 2)
            if end == -1:
                break
            out.append("\n" * text.count("\n", i, end))
            i = end + 2
        elif text[i] == "'":
            # Char literal (Goose/C): skip its body entirely.
            i += 1
            while i < n and text[i] != "'":
                if text[i] == "\\":
                    i += 1
                i += 1
            i += 1
            out.append("''")
        elif text[i] == '"':
            # String literal: copy verbatim (escapes kept) for the finder.
            start = i
            i += 1
            while i < n and text[i] != '"':
                if text[i] == "\\":
                    i += 1
                i += 1
            i += 1
            out.append(text[start:i])
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


def code_literals(text: str) -> list:
    """Returns (literal, line) for every string literal outside comments."""
    stripped = strip_comments_and_strings(text)
    found = []
    for match in STRING_RE.finditer(stripped):
        found.append((match.group(1), stripped.count("\n", 0, match.start()) + 1))
    return found


def is_offence(literal: str) -> bool:
    """True for a literal that looks like human UI text."""
    if len(literal) < 4:
        return False
    # Font family names are platform identifiers, not prose.
    if "font-family" in literal or "Segoe" in literal or "Cascadia" in literal or "Consolas" in literal:
        return False
    # CSS declarations and markup fragments are code, not prose.
    if any(mark in literal for mark in ("<", "=", ";", "{", "}", "px", "url(")):
        return False
    if any(char in TURKISH_CHARS for char in literal):
        return True
    # Multi-word prose without markup punctuation. Log/diagnostic lines
    # on stderr are developer text, not UI: they carry prefixes like
    # "error:", "hokka:", "fatal:" or contain "%" formats with verbs.
    # User-visible prose in migrated files must go through the catalog,
    # so remaining multiword literals are flagged except pure log lines.
    if "%" in literal:
        return False
    if literal.startswith(("hokka", "error", "fatal", "usage")):
        return False
    return MULTIWORD_RE.search(literal) is not None


def main() -> int:
    offences = []
    for relative in MIGRATED_FILES:
        path = ROOT / relative
        text = path.read_text(encoding="utf-8", errors="ignore")
        for literal, line in code_literals(text):
            if (relative, literal) in ALLOWLIST:
                continue
            if is_offence(literal):
                offences.append(f"{relative}:{line}: {literal!r}")
    if offences:
        print("check-hardcoded-strings: FAIL — migrate these literals to i18n/catalogs/*.json:")
        for offence in offences:
            print(f"  {offence}")
        return 1
    print(f"check-hardcoded-strings: OK ({len(MIGRATED_FILES)} migrated files clean)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
