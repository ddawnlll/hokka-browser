"""Generates the issue #44 text fixtures in tests/fixtures/ (UTF-8 and legacy bytes).

WHY   The legacy fixtures must be real windows-1254 / iso-8859-9 bytes, which an
      editor easily corrupts. Generating them keeps the bytes exact and reviewable.
WHAT  text_tr_utf8.html, text_tr_windows1254.html, text_tr_iso8859_9.html,
      text_unicode_edge.html. Run: python tools/gen-text-fixtures.py
"""
import pathlib

OUT = pathlib.Path(__file__).resolve().parent.parent / "tests" / "fixtures"

PANGRAM = "Pijamalı hasta yağız şoföre çabucak güvendi."
PANGRAM_UP = "PİJAMALI HASTA YAĞIZ ŞOFÖRE ÇABUCAK GÜVENDİ."
LETTERS = "ç ğ ı i ö ş ü Ç Ğ I İ Ö Ş Ü"

STYLE = """<style>
body { font-family: sans-serif; margin: 24px; color: #111; background: #fff; }
p { margin: 6px 0; }
.serif { font-family: serif; } .mono { font-family: monospace; }
.b { font-weight: 700; } .i { font-style: italic; }
.s12 { font-size: 12px; } .s16 { font-size: 16px; } .s24 { font-size: 24px; } .s32 { font-size: 32px; }
</style>"""


def turkish_page(charset, title):
    rows = [
        ("s16", PANGRAM), ("s16", PANGRAM_UP), ("s16", LETTERS),
        ("serif s16", PANGRAM), ("mono s16", PANGRAM),
        ("b s16", PANGRAM), ("i s16", PANGRAM), ("b i s16", PANGRAM),
        ("s12", PANGRAM), ("s24", PANGRAM), ("s32", LETTERS),
    ]
    body = "\n".join('<p class="%s">%s</p>' % (c, t) for c, t in rows)
    return ('<!doctype html>\n<html lang="tr"><head><meta charset="%s">\n<title>%s</title>\n%s\n'
            '</head><body>\n<h1>Türkçe metin — %s</h1>\n%s\n</body></html>\n'
            % (charset, title, STYLE, charset, body))


def edge_page():
    rows = [
        ("Supplementary emoji", "Hokka \U0001F600 \U0001F680 \U0001F44D\U0001F3FD"),
        ("Supplementary math", "\U0001D518\U0001D52B\U0001D526\U0001D520\U0001D52C\U0001D521\U0001D522"),
        ("CJK", "漢字とかな 한국어"),
        ("Arabic", "مرحبا بالعالم"),
        ("Greek and Cyrillic", "Αθήνα Москва"),
        ("Combining", "é ä İ ş"),
        ("NUL reference", "a&#0;b"),
        ("Raw NUL", "c\x00d"),
    ]
    body = "\n".join('<p><b>%s:</b> <span>%s</span></p>' % (k, v) for k, v in rows)
    return ('<!doctype html>\n<html lang="tr"><head><meta charset="utf-8">\n'
            '<title>Unicode edge cases</title>\n%s\n</head><body>\n%s\n</body></html>\n'
            % (STYLE, body))


def main():
    (OUT / "text_tr_utf8.html").write_bytes(turkish_page("utf-8", "Türkçe UTF-8").encode("utf-8"))
    (OUT / "text_tr_windows1254.html").write_bytes(
        turkish_page("windows-1254", "Türkçe windows-1254").replace("—", "-").encode("cp1254"))
    (OUT / "text_tr_iso8859_9.html").write_bytes(
        turkish_page("iso-8859-9", "Türkçe iso-8859-9").replace("—", "-").encode("iso-8859-9"))
    (OUT / "text_unicode_edge.html").write_bytes(edge_page().encode("utf-8"))


if __name__ == "__main__":
    main()
