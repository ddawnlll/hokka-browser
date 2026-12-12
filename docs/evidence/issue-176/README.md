# #176 — Lexbor Encoding integration record

Linux x86_64, Goose v2026.5. Main `701492f` + PR #222 (`43c39db`).

## Provenance

| Item | Value |
|---|---|
| Donor | https://github.com/lexbor/lexbor |
| Pinned SHA | `c78ea52653240bd2ccd08c7c54b37433342ac872` (`third_party/lexbor/PIN`) |
| Licence | Apache-2.0 (upstream files unmodified; `compat/lexbor_str_compat.c` is Hokka's) |
| Scope | `source/lexbor/encoding/*` + `source/lexbor/core/shs.c` + listed headers only. No Lexbor DOM, HTML parser or CSS engine imported. |
| Bridge | `core/encoding_lexbor.c` (leaf C, no callbacks into Goose [M:Y8]); sniffing policy stays in `core/encoding.goose` (BOM → transport → meta prescan → UTF-8 default) |

## What landed

- `0688a20` (#188): hand-written transcoder replaced by the pinned Lexbor
  Encoding module behind `core/encoding_lexbor.c`; valid UTF-8 borrowed
  from input (no full-document copy), bounded 256-codepoint scratch,
  3n+4 output bound.
- `1707b22` (#189): WHATWG §13.2.3.2-shaped meta prescan (1024-byte
  window, bogus markup, pragma rules).
- Corpus pass count vs the #97 record: 14 → 49 (legacy encodings now
  decode); 32 skipped (unsupported encoding or deliberate UTF-8 default),
  0 failed.

## Verification (2026-12-13, this host)

| Check | Result |
|---|---|
| `make encoding-lexbor-test` | PASS (aliases, per-codec vectors incl. windows-1254/1251, Shift_JIS, EUC-JP, ISO-2022-JP, GBK/GB18030, Big5, EUC-KR; malformed U+FFFD; chunk boundaries past scratch; 3n+4 bound) |
| `make encoding-transport-test` | PASS (transport > meta, BOM > transport, BOM-less UTF-16LE transport) |
| `tests/encoding_entities_test.py` | PASS, 29 matrix checks; html5lib encoding corpus 49 passed / 32 skipped / 0 failed |
| `python3 judges/run_judges.py` | PASS |
| `make citations` | PASS |
| Binary size | `build/hokka` 73,608,016 bytes; `libhokka_core.a` 3,425,968 bytes |

## Platform evidence — BLOCKED (not FAIL, not PASS)

This host is Linux only. macOS, modern Windows, OpenBSD, NetBSD and
Windows 95 (native or faithful emulator) builds/runs of the isolated
encoding module were **not** performed here and remain BLOCKED per the
issue's acceptance. The module is portable C99 with no OS calls in the
encoding core (`shs.c` hash only), and the Windows app build lists the
sources (`windows/build-windows-app.ps1`), but a cross-build or a
source listing is not platform evidence and is not claimed as such.

## Limits

- JS `TextDecoder` semantics are out of scope (document decoding only);
  V8 bindings unaffected.
- Upstream Lexbor's own test suite was not vendored; coverage is
  Hokka's `tests/encoding_lexbor_test.c` + the pinned html5lib corpus.
