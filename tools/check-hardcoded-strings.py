# ============================================================================
# tools/check-hardcoded-strings.py — hardcoded UI string regression gate (#238)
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
#   tools/check-hardcoded-strings.py ──reads──▶ MIGRATED_FILES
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
    "src/browser_interface/chrome_shell.c",
    "src/browser_interface/chrome_document.c",
    "src/browser_interface/page_menu.c",
    "src/document/lifecycle.goose",
    "src/localization/bridge.goose",
    "src/operating_systems/linux/main.c",
    "resources/chrome/chrome.html",
]

TURKISH_CHARS = set("çÇğĞıİöÖşŞüÜ")

# Legitimate literals that match the heuristic but are not translatable UI
# text: (file, literal) -> why it is allowed.
ALLOWLIST = {
    ("src/browser_interface/chrome_shell.c", "%u MB"): "size unit, locale-invariant",
    ("src/browser_interface/chrome_document.c", "%u MB"): "size unit, locale-invariant",
    ("src/browser_interface/chrome_shell.c", "width: %.1f%%"): "CSS declaration",
    ("src/browser_interface/chrome_document.c", "width: %.1f%%"): "CSS declaration",
    ("src/browser_interface/chrome_document.c", "fill on"): "CSS class pair, not prose",
    ("src/operating_systems/linux/main.c", "xclip -selection clipboard -i >/dev/null 2>&1"): "shell command line",
    ("src/operating_systems/linux/main.c", "V8 DevTools unavailable"): "developer diagnostic, not UI text",
    ("src/operating_systems/linux/main.c", "Monospace"): "Cairo font family identifier",
    ("src/operating_systems/linux/main.c", "Sans"): "Cairo font family identifier",
    ("src/operating_systems/linux/main.c", "Hokka"): "application name, brand invariant (app.title)",
    ("src/document/lifecycle.goose", "Active"): "ledger JSON enum value, stable wire token",
    ("src/document/lifecycle.goose", "Frozen"): "ledger JSON enum value, stable wire token",
    ("src/document/lifecycle.goose", "Discarded"): "ledger JSON enum value, stable wire token",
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


TURKISH_ESCAPES = {
    "\\xC3\\x96", "\\xC3\\xBC", "\\xC3\\xA7", "\\xC3\\x87", "\\xC3\\xB6",
    "\\xC3\\x9C", "\\xC4\\xB1", "\\xC4\\x9F", "\\xC4\\x9E", "\\xC4\\xB0",
    "\\xC5\\x9E", "\\xC5\\x9F",
}


def decode_escapes(literal: str) -> str:
    """Translates \\xNN / \\uNNNN / \\n escapes, leaving other text intact.

    Only escape sequences are rewritten: running the whole literal
    through unicode_escape would mangle literal UTF-8 Turkish into
    mojibake and hide it from the Turkish check in is_offence.
    """
    def replace(match):
        escape = match.group(1)
        if escape[0] in "xu":
            return chr(int(escape[1:], 16))
        return {"n": "\n", "t": "\t", "r": "\r"}.get(escape, escape)
    return re.sub(r"\\(x[0-9A-Fa-f]{2}|u[0-9A-Fa-f]{4}|n|t|r)", replace, literal)


def is_offence(literal: str) -> bool:
    """True for a literal that looks like human UI text.

    Deliberately strict (review F11): single-word labels count, escaped
    Turkish counts, and the old "%"/";"/prefix exemptions only apply to
    literals that are pure format strings or pure log lines (no prose
    words beyond the format). Markup/CSS fragments remain exempt.
    """
    # Literal Turkish first: decode_escapes must not be trusted to keep
    # it (see R1). Escaped byte sequences are checked on the raw text.
    if any(char in TURKISH_CHARS for char in literal):
        return True
    decoded = decode_escapes(literal)
    if len(decoded.strip()) < 3:
        return False
    if any(char in TURKISH_CHARS for char in decoded):
        return True
    if any(seq in literal for seq in TURKISH_ESCAPES):
        return True
    # Font family names are platform identifiers, not prose.
    if "font-family" in literal or "Segoe" in literal or "Cascadia" in literal or "Consolas" in literal:
        return False
    # Markup/CSS fragments are code, not prose (still checked after
    # stripping tags: visible text between > and < that is prose counts).
    if "<" in literal:
        # Markup fragment: judge only visible text. Tags may be split
        # across literals ("<span>" ... label ... "</span>"), so a
        # fragment ending inside a tag is judged on its text tail only.
        # Strip complete tags and quoted attribute values first; any
        # remaining "<..." is an unterminated tag tail and is dropped
        # unless it contains prose after the last ">".
        visible = re.sub(r"<[^>]*>", " ", decoded)
        visible = re.sub(r'"[^"]*"', " ", visible)
        if "<" in visible:
            tail = visible.rsplit(">", 1)[-1]
            # Unterminated tag tail ("<div class=..."): keep only text
            # after the last "<" if it looks like prose, else drop it.
            visible = tail
            if "<" in visible:
                visible = visible.split("<", 1)[-1]
                if "=" in visible or '"' in visible:
                    visible = ""
        visible = re.sub(r"%[^ ]*", " ", visible)
        if not visible.strip():
            return False
        if any(char in TURKISH_CHARS for char in visible):
            return True
        words = [w for w in re.findall(r"[A-Za-z]+", visible) if len(w) >= 3]
        # CSS fragments ("border-radius:", "display:flex") carry colons
        # and semicolons; prose labels do not. A colon/semicolon tail is
        # a style declaration, not an offence.
        if ":" in visible or ";" in visible or "+" in visible:
            return False
        return len(words) >= 1
    if any(mark in literal for mark in (";", "{", "}", "px", "url(", ":")) and "%" not in literal:
        # CSS declarations ("width: 4px", "border:1px solid") exempt;
        # plain prose with a colon ("Save as: ...") is not.
        if MULTIWORD_RE.search(decoded) is None:
            return False
        if re.search(r"[A-Za-z]+\s*:\s*\d", decoded):
            return False
    if literal.startswith(("hokka:", "error:", "fatal:", "usage:", "smoke-check", "hokka-linux")):
        return False
    if "smoke-check" in literal or "eval failed" in literal:
        return False
    if "data-hokka-cmd" in literal or "aria-label" in literal:
        return False
    if "{" in decoded and ":" in decoded:
        return False
    if "%" in literal:
        # Pure format units ("%u MB", "%.1f%%") and CSS declarations
        # ("border-radius:%.2fpx") exempt; formats carrying prose words
        # ("%d tabs put to sleep") are offences. Strip format specs and
        # CSS property names (word followed by ":") before counting.
        cleaned = re.sub(r"%[^ ]*", " ", decoded)
        cleaned = re.sub(r"[A-Za-z-]+(?=\s*:)", " ", cleaned)
        words = re.findall(r"[A-Za-z]{3,}", cleaned)
        return len(words) >= 2
    # Any remaining alphabetic literal of 3+ letters in a migrated file
    # is suspect: commands/identifiers are single tokens without spaces
    # but UI labels like "Settings" are too. Distinguish by context:
    # literals passed to text APIs cannot be told apart here, so flag
    # multiword prose strictly and single words only when capitalized
    # like a label (first letter upper, rest lower, no underscore/digit).
    if MULTIWORD_RE.search(decoded):
        return True
    if re.fullmatch(r"[A-Z][a-z]{2,}", decoded.strip()):
        return True
    return False


def joined_literals(text: str) -> list:
    """Returns (literal, line) with adjacent literal concatenation joined.

    `"foo" "bar"` in C is one string; judging fragments separately would
    let `"Set" "tings"` slip through.
    """
    stripped = strip_comments_and_strings(text)
    found = []
    pattern = re.compile(r'"((?:[^"\\]|\\.)*)"(\s*"(?:[^"\\]|\\.)*")*')
    for match in pattern.finditer(stripped):
        joined = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', match.group(0)))
        found.append((joined, stripped.count("\n", 0, match.start()) + 1))
    return found


def main() -> int:
    offences = []
    for relative in MIGRATED_FILES:
        path = ROOT / relative
        text = path.read_text(encoding="utf-8", errors="ignore")
        for literal, line in joined_literals(text):
            if (relative, literal) in ALLOWLIST:
                continue
            if is_offence(literal):
                offences.append(f"{relative}:{line}: {literal!r}")
    if offences:
        print("check-hardcoded-strings: FAIL — migrate these literals to resources/localization/catalogs/*.json:")
        for offence in offences:
            print(f"  {offence}")
        return 1
    print(f"check-hardcoded-strings: OK ({len(MIGRATED_FILES)} migrated files clean)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
