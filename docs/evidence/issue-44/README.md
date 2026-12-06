# Issue #44 — Windows native text backend: evidence

Native Windows evidence for ddawnlll/hokka-browser#44 ("Windows build corrupts
Turkish text"). Everything here was produced on a real Windows machine, not
headless Linux.

## Environment and build

| Item | Value |
|---|---|
| Base commit | `ae22546` on `feat/windows-gui`, plus the two fixes below |
| OS | Windows 11 IoT Enterprise LTSC 2024, 10.0.26100.9457 |
| Display | 132 % scaling (per-monitor DPI) for the live check; captures use DPI 1.0 |
| Toolchain | Goose v2026.5, MSVC 14.44.35207 (VS 2022 Build Tools), wgpu-native v29.0.1.1 (DX12) |
| C/C++ flags | core and shell: `cl /O2 /MT`; C++ files also `/EHsc /std:c++17` (see `windows/build-windows-app.ps1`) |
| Build | `powershell -ExecutionPolicy Bypass -File windows\build-windows-app.ps1` |
| Reference browser | Brave 1.100.62 (Chromium), headless, 1008×752, DPR 1 |

## The text path on Windows

```
HTTP bytes ─▶ core/encoding.goose  (BOM → transport charset → <meta> → UTF-8)
           ─▶ DOM / layout (UTF-8)  ─▶ Scene IR SCENE_TEXT runs (UTF-8)
           ─▶ windows/shaper_win.cpp   utf8_to_utf16 → IDWriteTextLayout
                 measure: hokka_measure_text_px   (layout, extern leaf [M:Y8])
                 paint:   hokka_win_draw_text      (windows/wgpu_renderer.cpp)
```

The backend is DirectWrite, with Direct2D drawing into a WIC bitmap that the
DX12 renderer uploads. It is not GDI, and there is no WebView2. Measuring and
painting go through the same `build_text_layout`, so they use the same font and
metrics.

## Findings

### 1. Root cause of the reported corruption: transport charset dropped (fixed)

Hokka asks for `https://www.google.com.tr/?hl=tr` through WinHTTP and gets
back `Content-Type: text/html; charset=ISO-8859-9`. The page has no `<meta charset>`,
so only that header says what the bytes are. `windows/main.cpp` never called
`hokka_set_doc_charset`, so the core decoded the bytes as UTF-8. Each Turkish
letter then became U+FFFD: "G�rseller", "a��n", "��letme ��z�mleri".
The CLI host already passed the header; the Windows shell did not.

Here is what Hokka's own broker received (byte probe against
`build/net_broker.obj`):

```
ok=1 status=200 ct=text/html; charset=ISO-8859-9 len=89615
... 47 f6 72 73 65 6c 6c 65 72      "G\xf6rseller"
```

**Fix:** `set_transport_charset()` in `windows/main.cpp` hands the
Content-Type to the core before each fetched page is parsed. That covers
navigation, `--smoke-check` and `--screenshot`.

| Before | After vs Brave |
|---|---|
| ![](crops/site_google-before.png) | ![](sxs/site_google.png) |

### 2. Emoji drawn as one-color outlines (fixed)

`DrawTextLayout` ran with `D2D1_DRAW_TEXT_OPTIONS_NONE`, so Segoe UI Emoji's
color layers were dropped and skin-tone modifiers had no visible effect.
**Fix:** both draw sites now pass `D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT`.

| Before | After | Brave |
|---|---|---|
| ![](crops/edge-emoji-before.png) | ![](crops/edge-emoji-after.png) | (bottom row of `crops/edge-emoji-before.png`) |

### 3. Code points survive every hop (verified)

`windows/win-text-trace.ps1` builds `windows/win-text-trace.cpp`. The tool
`#include`s the shipping `windows/shaper_win.cpp` and links the real core. For
every fixture it checks four hops:
- **DOM:** the expected strings are present.
- **Scene IR:** each text run is strict, valid UTF-8.
- **Native:** the shaper's `utf8_to_utf16` output decodes back to the same
  code points.
- **Glyphs:** the shaper's own `IDWriteTextLayout` is drawn into a capturing
  renderer, which counts `.notdef` (missing) glyphs and records the font
  DirectWrite chose.

Full output: [`trace.jsonl`](trace.jsonl).

| Fixture | Runs | Missing in DOM | Bad UTF-8 | UTF-16 round-trip fails | `.notdef` | U+FFFD |
|---|---|---|---|---|---|---|
| `text_tr_utf8.html` | 12 | 0 | 0 | 0 | 0 | 0 |
| `text_tr_windows1254.html` | 12 | 0 | 0 | 0 | 0 | 0 |
| `text_tr_iso8859_9.html` | 12 | 0 | 0 | 0 | 0 | 0 |
| `text_unicode_edge.html` | 24 | 0 | 0 | 1 (raw NUL, see 4) | 0 | 1 (`&#0;`, correct) |

How the edge cases came out:
- **Supplementary planes:** emoji such as U+1F600 and math Fraktur from
  U+1D518 become valid surrogate pairs. DirectWrite falls back to Segoe UI
  Emoji and Segoe UI Symbol for them.
- **CJK:** falls back to Yu Gothic UI and Malgun Gothic.
- **Arabic:** laid out right to left, matching Brave
  ([crop](crops/edge-arabic.png)).
- **Combining marks** (é ä İ ş): render correctly.
- **`&#0;`:** becomes U+FFFD, as the HTML spec requires.

### 4. Raw NUL byte kept in the DOM (open, parser, not DirectWrite)

A literal 0x00 byte in body text reaches the DOM and Scene IR as U+0000. The
shaper then turns it into U+FFFD, so Hokka shows "c�d" where Brave shows
"cd". WHATWG "in body" says to ignore a U+0000 character token.

This belongs to the tokenizer and tree builder (see the v0.7.0 Graft tokenizer
work, #98/#99), not to the text backend. The shaper's own contract (NUL →
U+FFFD, never truncate) holds. Crop: [`crops/edge-nul.png`](crops/edge-nul.png).

## Side by side, Hokka (left) vs Brave (right)

- Turkish UTF-8: [`sxs/text_tr_utf8.png`](sxs/text_tr_utf8.png)
- windows-1254: [`sxs/text_tr_windows1254.png`](sxs/text_tr_windows1254.png)
- iso-8859-9: [`sxs/text_tr_iso8859_9.png`](sxs/text_tr_iso8859_9.png)
- Unicode edge cases: [`sxs/text_unicode_edge.png`](sxs/text_unicode_edge.png)
- Google TR: [`sxs/site_google.png`](sxs/site_google.png)
- Turkish Wikipedia, article "Türkçe": [`sxs/site_trwiki.png`](sxs/site_trwiki.png)

Text checks across these captures:
- All letters are correct in every style: sans, serif, monospace, bold,
  italic, bold italic, and 12–32 px.
- Dotted and dotless I are distinct (İ/i, I/ı).
- The Turkish Wikipedia text is correct.
- Real-site results are integration evidence only.

The Wikipedia and Google pages also show overlapping boxes. That is layout
(open in #105/#106), not text: every glyph in those overlaps is right.

**DPI:** the live window at 132 % scaling draws text sharp, laid out by
DirectWrite at device DPI, not a scaled bitmap
([`crops/live-dpi132-tr.jpg`](crops/live-dpi132-tr.jpg)).

## Memory

Live window, one tab, after load (Task Manager counters via .NET `Process`):

| Page | Working set | Private bytes | Peak WS |
|---|---|---|---|
| `text_tr_utf8.html` | 199.9 MB | 445.9 MB | 209.3 MB |
| `text_unicode_edge.html` (emoji + CJK + Arabic fallback fonts) | 203.3 MB | 465.5 MB | 209.7 MB |

Most of this is V8 and the DX12 device, not text. The two fixes allocate
nothing new: one flag, and one call per page load. With color glyphs on and
three fallback families loaded, the emoji page costs about 3 MB more working
set.

## Not done, and why

- **Upstream WPT (`css/css-fonts`, `css/css-text`, `encoding/`) was not run.**
  The tests are listed in `judges/v062_wpt_manifest.json`, but
  `judges/wpt_runner.py` drives the POSIX CLI (`build/hokka --wpt`). The
  Windows shell has no `--wpt` mode, and there is no WPT checkout in
  `.toolchain/`. A Windows WPT runner is separate work.
- **Generic family mapping differs from Chromium.** Hokka maps `sans-serif` to
  Segoe UI; Chromium uses Arial. This is visible as slightly taller lines, not
  as wrong glyphs. Left as is; it is a product choice.
- **The DirectWrite locale is fixed at `en-us`.** `lang="tr"` is not passed
  down. Text is unaffected, but Turkish `locl` font features (e.g. no `fi`
  ligature before dotted i) are not applied.
- **No independent judge review yet.** Per #70 a separate reviewer should check
  these images and crops.

## Reproduce

```powershell
powershell -ExecutionPolicy Bypass -File windows\build-windows-app.ps1
pwsh -File windows\win-text-trace.ps1        # writes trace.jsonl; exit 1 = finding 4
python scripts\gen-text-fixtures.py           # fixtures only
build\Hokka.exe --appearance light --url <file-or-https-url> --screenshot out.png
```
