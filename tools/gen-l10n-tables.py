# ============================================================================
# tools/gen-l10n-tables.py — JSON catalogs -> immutable C tables (#238)
# ============================================================================
# 
# WHY
#   Translations must be human-readable and diffable, but the runtime must
#   need no JSON parser, ICU, or gettext. This generator is the only bridge:
#   it validates resources/localization/catalogs/*.json and emits src/base/localization/tables.h.
# 
# WHAT
#   - Validates: identical ID sets in every locale, valid UTF-8, balanced
#     braces, identical placeholder names, identical plural categories.
#   - Emits: sorted semantic names, per-locale text arrays (English first,
#     the fallback), and HOKKA_L10N_ID_* defines in catalog order.
#   - --check mode fails when the generated header differs from disk, so a
#     catalog edit without regeneration breaks the build instead of
#     silently shipping stale strings.
# 
# WHERE
#   make l10n / make l10n-check
#   tools/gen-l10n-tables.py ──reads──▶ resources/localization/catalogs/{en-US,tr-TR,de-DE}.json
#                              ──writes──▶ src/base/localization/tables.h
# 
# INVARIANTS
#   - Deterministic: sorted names, fixed locale order en-US, tr-TR, de-DE.
#   - Generated file is committed; never edit it by hand.
# 
# MONOGRAPH   [M:PORTABILITY] [M:HOKKA_UI]
# ============================================================================
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

LOCALES = ["en-US", "tr-TR", "de-DE"]
ROOT = Path(__file__).resolve().parent.parent
CATALOG_DIR = ROOT / "resources" / "localization" / "catalogs"
OUTPUT = ROOT / "src" / "base" / "localization" / "tables.h"

PLACEHOLDER_RE = re.compile(r"\{([A-Za-z_][A-Za-z0-9_]*)")
PLURAL_RE = re.compile(r"\{\s*([A-Za-z_][A-Za-z0-9_]*)\s*,\s*plural\s*,\s*([^}]*)\}")
CATEGORIES = ("zero", "one", "two", "few", "many", "other")


def fail(message: str) -> None:
    print(f"gen-l10n-tables: {message}", file=sys.stderr)
    raise SystemExit(1)


def c_string(value: str) -> str:
    """Escapes a string as a C string literal body (UTF-8 kept, controls escaped)."""
    out = []
    for char in value:
        code = ord(char)
        if char == '"':
            out.append('\\"')
        elif char == "\\":
            out.append("\\\\")
        elif char == "\n":
            out.append("\\n")
        elif char == "\r":
            out.append("\\r")
        elif char == "\t":
            out.append("\\t")
        elif code < 32 or code == 127:
            out.append(f"\\x{code:02X}")
        else:
            out.append(char)
    return '"' + "".join(out) + '"'


def plural_categories(value: str) -> tuple:
    """Returns every plural category used, parsing arms with brace depth.

    A regex stopping at the first "}" would miss later arms entirely, so
    a catalog missing "other" (or using "few" instead) would validate.
    Walk the string tracking depth instead, and collect categories at
    the top level of each plural block.
    """
    categories = []
    i = 0
    while i < len(value):
        match = PLURAL_RE.match(value, i)
        if not match:
            i += 1
            continue
        # Scan the plural body with depth tracking to its matching close.
        depth = 1
        j = match.start() + 1
        while j < len(value) and depth > 0:
            if value[j] == "{":
                depth += 1
            elif value[j] == "}":
                depth -= 1
            j += 1
        body = value[match.start():j]
        for category in CATEGORIES:
            if re.search(rf"(?<![A-Za-z]){category}\s*\{{", body):
                categories.append(category)
        i = j
    return tuple(sorted(set(categories)))


def placeholder_signature(value: str) -> tuple:
    """Returns (placeholder names, plural categories) for validation."""
    names = tuple(sorted(set(PLACEHOLDER_RE.findall(value))))
    return names, plural_categories(value)


def load_catalogs() -> dict:
    """Loads and validates every catalog; returns {locale: {id: text}}."""
    catalogs = {}
    for locale in LOCALES:
        path = CATALOG_DIR / f"{locale}.json"
        if not path.exists():
            fail(f"missing catalog {path}")
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError, json.JSONDecodeError) as error:
            fail(f"{path}: {error}")
        if not isinstance(data, dict) or not data:
            fail(f"{path}: catalog must be a non-empty object")
        for message_id, text in data.items():
            if not isinstance(text, str) or not text:
                fail(f"{path}: {message_id!r} must be a non-empty string")
            if text.count("{") != text.count("}"):
                fail(f"{path}: {message_id!r} has unbalanced braces: {text!r}")
            # Catalog text is inserted into aria-label="..." attributes by
            # the chrome shell; a straight quote or angle bracket would
            # break the attribute. Curly quotes are safe and preferred.
            if '"' in text or "<" in text or "&" in text:
                fail(f"{path}: {message_id!r} contains a straight quote or markup char; use curly punctuation")
            try:
                text.encode("utf-8")
            except UnicodeEncodeError:
                fail(f"{path}: {message_id!r} is not valid UTF-8 text")
        catalogs[locale] = data

    reference = catalogs[LOCALES[0]]
    for locale in LOCALES[1:]:
        missing = sorted(set(reference) - set(catalogs[locale]))
        extra = sorted(set(catalogs[locale]) - set(reference))
        if missing:
            fail(f"{locale}: missing IDs {missing}")
        if extra:
            fail(f"{locale}: unknown IDs {extra}")
        for message_id, english_text in reference.items():
            english = placeholder_signature(english_text)
            local = placeholder_signature(catalogs[locale][message_id])
            if english != local:
                fail(
                    f"{locale}: {message_id!r} placeholders differ from en-US: "
                    f"en={english} local={local}"
                )
    return catalogs


def render(catalogs: dict) -> str:
    """Renders the generated header text deterministically."""
    names = sorted(catalogs[LOCALES[0]])
    lines = []
    lines.append("/* Generated by tools/gen-l10n-tables.py from the i18n JSON catalogs.")
    lines.append("   Do not edit by hand; run: python3 tools/gen-l10n-tables.py */")
    lines.append("#pragma once")
    lines.append("")
    lines.append("/* Semantic message IDs in sorted-name order (array index == ID). */")
    for index, name in enumerate(names):
        define = "HOKKA_L10N_ID_" + name.upper().replace(".", "_").replace("-", "_")
        lines.append(f"#define {define} {index}")
    lines.append(f"#define HOKKA_L10N_MESSAGE_COUNT {len(names)}")
    lines.append("")
    lines.append("static const char *const hokka_l10n_names[HOKKA_L10N_MESSAGE_COUNT] = {")
    for name in names:
        lines.append(f"    {c_string(name)},")
    lines.append("};")
    lines.append("")
    for locale in LOCALES:
        suffix = locale.replace("-", "_")
        lines.append(
            f"static const char *const hokka_l10n_text_{suffix}[HOKKA_L10N_MESSAGE_COUNT] = {{"
        )
        for name in names:
            lines.append(f"    {c_string(catalogs[locale][name])},")
        lines.append("};")
        lines.append("")
    lines.append(
        "static const char *const *const hokka_l10n_text_by_locale[HOKKA_L10N_LOCALE_COUNT] = {"
    )
    for locale in LOCALES:
        lines.append(f"    hokka_l10n_text_{locale.replace('-', '_')},")
    lines.append("};")
    lines.append("")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the generated header is stale")
    args = parser.parse_args()

    catalogs = load_catalogs()
    generated = render(catalogs)
    if args.check:
        current = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if current != generated:
            fail(f"{OUTPUT} is stale; run: python3 tools/gen-l10n-tables.py")
        print(f"gen-l10n-tables: OK ({len(catalogs[LOCALES[0]])} messages x {len(LOCALES)} locales)")
        return 0

    OUTPUT.write_text(generated, encoding="utf-8", newline="\n")
    print(f"gen-l10n-tables: wrote {OUTPUT} ({len(catalogs[LOCALES[0]])} messages)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
