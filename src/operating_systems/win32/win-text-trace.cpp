// ============================================================================
// src/operating_systems/win32/win-text-trace.cpp — issue #44 code-point trace, DOM → Scene IR → DirectWrite
// ============================================================================
//
// WHY
//   Issue #44 asks to prove that valid text (Turkish, supplementary planes,
//   embedded NUL) survives every hop of the Windows text path, and that the
//   font DirectWrite actually draws has a glyph for each character. A
//   screenshot cannot show code points; this tool prints them.
//
// WHAT
//   For each HTML fixture given on the command line:
//     1. Loads it through the real core (hokka_load_html: sniff → decode →
//        parse → style → layout), exactly as the shell does.
//     2. DOM hop: checks `--expect` strings occur in hokka_dom_dump().
//     3. Scene IR hop: decodes every SCENE_TEXT run (strict UTF-8).
//     4. Native hop: converts it with the shaper's own utf8_to_utf16 and
//        checks the UTF-16 decodes back to the same code points.
//     5. Glyph hop: builds the shaper's own IDWriteTextLayout (the one paint
//        uses) and draws it into a capturing renderer: records each run's
//        font family and counts glyph id 0 (.notdef = missing glyph).
//   Prints one JSON object per fixture on stdout.
//
// WHERE
//   Test tool only; never shipped. It #includes windows/shaper_win.cpp so it
//   runs the shipping conversion and layout code, not a copy. Built by
//   windows/win-text-trace.ps1.
//
// INVARIANTS
//   - Reads only; never writes the engine state it inspects.
//   - Leaf C++ like the shaper itself: nothing re-enters Goose [M:Y8].
//
// MONOGRAPH   [M:Y4] [M:Y8] [M:0.5.2§10b]
// ============================================================================

#include "shaper_win.cpp"        // the shipping shaper, statics included
#include "hokka_core.h"

#include <shellapi.h>
#include <stdio.h>
#include <string>

// Strict UTF-8 decode for the tool's own checks; bad bytes count as errors.
static std::vector<uint32_t> decode_utf8(const uint8_t *s, int64_t len, int *bad) {
    std::vector<uint32_t> cps;
    for (int64_t i = 0; i < len;) {
        uint8_t b = s[i];
        int need = b < 0x80 ? 0 : (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2 : (b & 0xF8) == 0xF0 ? 3 : -1;
        if (need < 0) { (*bad)++; i++; continue; }
        uint32_t cp = need == 0 ? b : (b & (0x3F >> need));
        static const uint32_t min_cp[4] = { 0, 0x80, 0x800, 0x10000 };
        bool ok = true;
        for (int k = 1; k <= need; k++) {
            if (i + k >= len || (s[i + k] & 0xC0) != 0x80) { ok = false; break; }
            cp = (cp << 6) | (s[i + k] & 0x3F);
        }
        if (!ok || cp < min_cp[need] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            (*bad)++; i++; continue;   // truncated, overlong, surrogate or out of range
        }
        cps.push_back(cp);
        i += need + 1;
    }
    return cps;
}

// Decodes UTF-16 units back to code points (pairs joined; lone surrogate = 0xFFFF).
static std::vector<uint32_t> decode_utf16(const std::vector<wchar_t> &w) {
    std::vector<uint32_t> cps;
    for (size_t i = 0; i < w.size(); i++) {
        uint32_t u = (uint16_t)w[i];
        if (u >= 0xD800 && u <= 0xDBFF && i + 1 < w.size() &&
            (uint16_t)w[i + 1] >= 0xDC00 && (uint16_t)w[i + 1] <= 0xDFFF) {
            cps.push_back(0x10000 + ((u - 0xD800) << 10) + ((uint16_t)w[++i] - 0xDC00));
        } else {
            cps.push_back(u >= 0xD800 && u <= 0xDFFF ? 0xFFFF : u);
        }
    }
    return cps;
}

// Text renderer that draws nothing: records each glyph run's font family and
// counts .notdef glyphs, so we see what DrawTextLayout would put on screen.
struct GlyphProbe : IDWriteTextRenderer {
    std::vector<std::wstring> families;
    int glyphs = 0, notdef = 0;

    // Appends `name` once to families.
    void note_family(const wchar_t *name) {
        for (auto &f : families) if (f == name) return;
        families.push_back(name);
    }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void *, FLOAT, FLOAT, DWRITE_MEASURING_MODE,
                                           const DWRITE_GLYPH_RUN *run,
                                           const DWRITE_GLYPH_RUN_DESCRIPTION *, IUnknown *) override {
        for (UINT32 g = 0; g < run->glyphCount; g++) {
            glyphs++;
            if (run->glyphIndices[g] == 0) notdef++;
        }
        IDWriteFontCollection *sys = nullptr;
        IDWriteFont *font = nullptr;
        IDWriteFontFamily *fam = nullptr;
        IDWriteLocalizedStrings *names = nullptr;
        wchar_t name[128] = L"?";
        // Map the run's face back to a family name through the system collection.
        if (SUCCEEDED(g_dwrite->GetSystemFontCollection(&sys)) &&
            SUCCEEDED(sys->GetFontFromFontFace(run->fontFace, &font)) &&
            SUCCEEDED(font->GetFontFamily(&fam)) && SUCCEEDED(fam->GetFamilyNames(&names))) {
            names->GetString(0, name, 128);
        }
        if (names) names->Release();
        if (fam) fam->Release();
        if (font) font->Release();
        if (sys) sys->Release();
        note_family(name);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void *, FLOAT, FLOAT, const DWRITE_UNDERLINE *, IUnknown *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void *, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH *, IUnknown *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void *, FLOAT, FLOAT, IDWriteInlineObject *, BOOL, BOOL, IUnknown *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void *, BOOL *v) override { *v = FALSE; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void *, DWRITE_MATRIX *m) override { *m = { 1, 0, 0, 1, 0, 0 }; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void *, FLOAT *p) override { *p = 1.0f; return S_OK; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void **o) override { *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }    // stack object
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
};

// Prints `s` as a JSON string body (UTF-8 passes through; controls escaped).
static void json_str(const uint8_t *s, int64_t n) {
    putchar('"');
    for (int64_t i = 0; i < n; i++) {
        uint8_t c = s[i];
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c < 0x20) printf("\\u%04x", c);
        else putchar(c);
    }
    putchar('"');
}

// Reads a whole file; empty on failure.
static std::string read_file(const char *path) {
    std::string out;
    FILE *f = fopen(path, "rb");
    if (!f) return out;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

// Traces one fixture and prints its JSON line. Returns false if any hop failed.
static bool trace_fixture(const char *path, const std::vector<std::string> &expect) {
    std::string html = read_file(path);
    if (html.empty()) { fprintf(stderr, "cannot read %s\n", path); return false; }
    uint32_t scene_n = hokka_load_html(sl_u8{ (uint8_t *)html.data(), (int64_t)html.size() }, 900.0f);

    // 1. DOM hop: every expected string must be in the DOM text.
    int64_t dlen = 0;
    const uint8_t *dump = hokka_dom_dump(&dlen);
    std::string dom((const char *)dump, (size_t)dlen);
    int dom_missing = 0;
    printf("{\"fixture\":"); json_str((const uint8_t *)path, (int64_t)strlen(path));
    printf(",\"scene_items\":%u,\"dom_expect\":[", scene_n);
    for (size_t e = 0; e < expect.size(); e++) {
        bool found = dom.find(expect[e]) != std::string::npos;
        dom_missing += !found;
        printf("%s{\"text\":", e ? "," : "");
        json_str((const uint8_t *)expect[e].data(), (int64_t)expect[e].size());
        printf(",\"in_dom\":%s}", found ? "true" : "false");
    }
    printf("],\"runs\":[");

    // 2-4. Scene IR, native UTF-16 and glyph hops, one text run at a time.
    int runs = 0, bad_total = 0, mismatch_total = 0, notdef_total = 0, fffd_total = 0;
    for (uint32_t i = 0; i < scene_n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g != 2) continue;   // SCENE_TEXT
        int64_t tlen = 0, flen = 0;
        const uint8_t *txt = hokka_scene_text(i, &tlen);
        const uint8_t *ff = hokka_scene_font_family(i, &flen);
        int bad = 0;
        std::vector<uint32_t> cps = decode_utf8(txt, tlen, &bad);
        std::vector<wchar_t> w;
        utf8_to_utf16(txt, tlen, w);
        bool same = decode_utf16(w) == cps;
        int fffd = 0, nonascii = 0, supp = 0;
        for (uint32_t c : cps) { fffd += c == 0xFFFD; nonascii += c > 0x7F; supp += c > 0xFFFF; }

        GlyphProbe probe;
        IDWriteTextLayout *layout = nullptr;
        if (SUCCEEDED(build_text_layout(txt, tlen, it.font_size_g, it.font_weight_g, it.is_monospace_g,
                                        it.is_italic_g, ff, flen, 1e6f, 1e6f, &layout))) {
            layout->Draw(nullptr, &probe, 0, 0);
            layout->Release();
        }
        float w_px = hokka_measure_text_px(txt, tlen, it.font_size_g, it.font_weight_g,
                                           it.is_monospace_g, it.is_italic_g, ff, flen);

        printf("%s\n {\"text\":", runs ? "," : "");
        json_str(txt, tlen);
        printf(",\"family_css\":"); json_str(ff, flen);
        printf(",\"size\":%.1f,\"weight\":%u,\"italic\":%u,\"mono\":%u,\"cps\":%zu,\"non_ascii\":%d,"
               "\"supplementary\":%d,\"utf16_units\":%zu,\"fffd\":%d,\"bad_utf8\":%d,\"roundtrip\":%s,"
               "\"glyphs\":%d,\"notdef\":%d,\"width_px\":%.2f,\"dwrite_fonts\":[",
               it.font_size_g, it.font_weight_g, it.is_italic_g, it.is_monospace_g, cps.size(), nonascii,
               supp, w.size(), fffd, bad, same ? "true" : "false", probe.glyphs, probe.notdef, w_px);
        for (size_t f = 0; f < probe.families.size(); f++) {
            char name[256];
            WideCharToMultiByte(CP_UTF8, 0, probe.families[f].c_str(), -1, name, sizeof name, nullptr, nullptr);
            printf("%s", f ? "," : "");
            json_str((const uint8_t *)name, (int64_t)strlen(name));
        }
        printf("]}");
        runs++;
        bad_total += bad; mismatch_total += !same; notdef_total += probe.notdef; fffd_total += fffd;
    }
    printf("\n],\"summary\":{\"runs\":%d,\"dom_missing\":%d,\"bad_utf8\":%d,\"roundtrip_fail\":%d,"
           "\"notdef\":%d,\"fffd\":%d}}\n",
           runs, dom_missing, bad_total, mismatch_total, notdef_total, fffd_total);
    return dom_missing == 0 && bad_total == 0 && mismatch_total == 0 && notdef_total == 0;
}

// Usage: win-text-trace <fixture.html> [--expect <utf8 text>]... [<fixture> ...]
// Exit code 0 when every hop of every fixture passed.
// Arguments are re-read as UTF-16 and converted, so Turkish --expect text is
// not squeezed through the ANSI code page.
int main(int argc, char **argv) {
    goose_init(argc, argv);
    SetConsoleOutputCP(CP_UTF8);
    int wargc = 0;
    wchar_t **wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    std::vector<std::string> args;
    for (int a = 0; wargv && a < wargc; a++) {
        char buf[4096];
        WideCharToMultiByte(CP_UTF8, 0, wargv[a], -1, buf, sizeof buf, nullptr, nullptr);
        args.push_back(buf);
    }
    LocalFree(wargv);
    bool ok = true;
    for (size_t a = 1; a < args.size();) {
        std::string path = args[a++];
        std::vector<std::string> expect;
        while (a + 1 < args.size() && args[a] == "--expect") { expect.push_back(args[a + 1]); a += 2; }
        ok = trace_fixture(path.c_str(), expect) && ok;
    }
    return ok ? 0 : 1;
}
