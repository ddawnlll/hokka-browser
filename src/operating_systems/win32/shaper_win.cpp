// ============================================================================
// src/operating_systems/win32/shaper_win.cpp — Windows DirectWrite text shaping, drawing & @font-face
// ============================================================================
//
// WHY
//   Layout measurement and GPU/CPU rasterization must resolve the exact same
//   font for every CSS font-family list and @font-face font so line wrapping
//   and glyph drawing never drift [M:0.5.2§10b]. DirectWrite is the platform
//   shaper on Windows (ladder rung 4: the OS already does this) [M:M1c].
//
// WHAT
//   - hokka_measure_text_px: advance width via IDWriteTextLayout metrics.
//   - hokka_win_draw_text: DrawTextLayout (color glyphs on) into a caller-owned D2D target.
//   - hokka_paint_text_rgb: WIC 32bppPBGRA bitmap + D2D WIC target onto rgb,
//     honoring the clip rect (headless PPM path, same contract as Linux).
//   - hokka_register_font_data: @font-face TTF/OTF/WOFF1/WOFF2 via
//     IDWriteFactory5::AnalyzeContainerType + UnpackFontFile + in-memory loader.
//   - hokka_win_shaper_reset_fonts: clears web fonts, bumps the generation.
//   - hokka_monotonic_us: QueryPerformanceCounter clock.
//
// WHERE
//   core/layout.goose ──extern fn (leaf)──▶ hokka_measure_text_px (this file)
//   win host          ──calls──▶ hokka_win_draw_text / hokka_paint_text_rgb
//   win host          ──calls──▶ hokka_register_font_data / _reset_fonts
//
// INVARIANTS
//   - Strictly leaf C functions: compute and return, never re-enter Goose [M:Y8].
//   - UTF-8 decoding is length-safe (never strlen on caller bytes) [M:Y4];
//     embedded NUL and malformed sequences become U+FFFD.
//   - Measurement and drawing share build_text_layout, so they never drift.
//   - Max 64 web fonts; format cache invalidated by g_font_gen.
//
// MONOGRAPH   [M:Y8] [M:Y4] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#include "engine/text/shaper.h"

#ifdef _WIN32

#include <windows.h>
#include <dwrite_3.h>
#include <d2d1.h>
#include <wincodec.h>
#include <vector>

#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

#define MAX_WEB_FONTS 64
#define FORMAT_CACHE_SZ 64

static IDWriteFactory5              *g_dwrite = nullptr;
static ID2D1Factory                 *g_d2d = nullptr;
static IWICImagingFactory           *g_wic = nullptr;
static IDWriteInMemoryFontFileLoader *g_loader = nullptr;
static IDWriteFontSetBuilder1       *g_builder = nullptr;
static IDWriteFontCollection1       *g_web_coll = nullptr;
static int                           g_web_font_count = 0;
static uint64_t                      g_font_gen = 1;

// @font-face alias: CSS family name -> face-internal family name in g_web_coll.
struct WebFontAlias { wchar_t css[128]; wchar_t actual[128]; };
static WebFontAlias g_web_alias[MAX_WEB_FONTS];
static int g_web_alias_count = 0;

// Cached IDWriteTextFormat, invalidated whenever g_font_gen changes.
struct FormatCacheEntry {
    uint64_t           gen;
    wchar_t            family[128];
    float              size;
    uint32_t           weight;
    uint8_t            italic, mono;
    IDWriteTextFormat *fmt;
};
static FormatCacheEntry g_fmt_cache[FORMAT_CACHE_SZ];
static int g_fmt_next = 0;

// Lazily creates COM factories. Returns false only if DirectWrite is unusable.
// Called by   every public entry point in this file.
// Cost        one-time; CoInitializeEx tolerates an existing MTA apartment.
static bool ensure_factories() {
    if (g_dwrite) return true;
    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return false; // already initialized is fine
    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                             reinterpret_cast<IUnknown **>(&g_dwrite));
    if (FAILED(hr)) { g_dwrite = nullptr; return false; }
    if (SUCCEEDED(g_dwrite->CreateInMemoryFontFileLoader(&g_loader)))
        g_dwrite->RegisterFontFileLoader(g_loader);
    g_dwrite->CreateFontSetBuilder(&g_builder);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d);
    CoCreateInstance(CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                     IID_PPV_ARGS(&g_wic));
    return true;
}

// Length-safe UTF-8 -> UTF-16. Never reads past `len`, never calls strlen.
// Embedded NUL, overlong/surrogate/out-of-range/truncated sequences -> U+FFFD.
// Supplementary planes (U+10000+) become surrogate pairs; Turkish letters pass through.
static void utf8_to_utf16(const uint8_t *s, int64_t len, std::vector<wchar_t> &out) {
    out.clear();
    out.reserve((size_t)len);
    for (int64_t i = 0; i < len; ) {
        uint32_t cp = 0xFFFD, min_cp = 0;
        uint8_t b = s[i];
        int need = 0;
        if (b == 0) { i++; }                                  // NUL: replacement
        else if (b < 0x80) { cp = b; i++; }
        else if ((b & 0xE0) == 0xC0) { cp = b & 0x1F; need = 1; min_cp = 0x80; }
        else if ((b & 0xF0) == 0xE0) { cp = b & 0x0F; need = 2; min_cp = 0x800; }
        else if ((b & 0xF8) == 0xF0) { cp = b & 0x07; need = 3; min_cp = 0x10000; }
        else { i++; }                                         // stray continuation / 5+ byte lead
        if (need) {
            bool ok = (i + need < len);
            for (int k = 1; ok && k <= need; k++) {
                uint8_t c = s[i + k];
                if ((c & 0xC0) != 0x80) { ok = false; break; }
                cp = (cp << 6) | (c & 0x3F);
            }
            if (ok && cp >= min_cp && cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                i += need + 1;
            } else { cp = 0xFFFD; i++; }                      // malformed: resync one byte
        }
        if (cp >= 0x10000) {
            out.push_back((wchar_t)(0xD800 + ((cp - 0x10000) >> 10)));
            out.push_back((wchar_t)(0xDC00 + ((cp - 0x10000) & 0x3FF)));
        } else {
            out.push_back((wchar_t)cp);
        }
    }
}

// Extracts the next comma-separated family token into `out` (trimmed, unquoted).
// Returns false when the list is exhausted. Length-safe on `list`/`len`.
static bool next_family_token(const uint8_t *list, int64_t len, int64_t &pos,
                              wchar_t out[128]) {
    while (pos < len) {
        int64_t start = pos;
        while (pos < len && list[pos] != ',') pos++;
        int64_t end = pos;
        if (pos < len) pos++;                                 // skip ','
        while (start < end && (list[start] == ' ' || list[start] == '\t')) start++;
        while (end > start && (list[end - 1] == ' ' || list[end - 1] == '\t')) end--;
        if (end > start && (list[start] == '"' || list[start] == '\'')) {
            wchar_t q = list[start];
            start++;
            if (end > start && list[end - 1] == q) end--;
        }
        if (end <= start) continue;                           // empty token
        int64_t n = end - start;
        if (n > 127) n = 127;
        for (int64_t k = 0; k < n; k++) out[k] = (wchar_t)list[start + k]; // names are ASCII/latin1
        out[n] = 0;
        return true;
    }
    return false;
}

// Maps CSS generic families to Windows defaults; other names pass through.
static void map_generic_family(wchar_t name[128], uint8_t is_mono) {
    if (_wcsicmp(name, L"serif") == 0)            wcscpy_s(name, 128, L"Times New Roman");
    else if (_wcsicmp(name, L"sans-serif") == 0 ||
             _wcsicmp(name, L"system-ui") == 0)   wcscpy_s(name, 128, L"Segoe UI");
    else if (_wcsicmp(name, L"monospace") == 0)   wcscpy_s(name, 128, L"Consolas");
    (void)is_mono;
}

// Resolves a CSS family list: @font-face collection first, then system fonts.
// Writes the resolved family name into `out` and returns the collection to use
// (nullptr = system collection). Falls back to Segoe UI / Consolas.
static IDWriteFontCollection *resolve_family(const uint8_t *list, int64_t len,
                                             uint8_t is_mono, wchar_t out[128]) {
    IDWriteFontCollection *sys = nullptr;
    g_dwrite->GetSystemFontCollection(&sys, FALSE);
    wchar_t name[128];
    int64_t pos = 0;
    while (list && len > 0 && next_family_token(list, len, pos, name)) {
        map_generic_family(name, is_mono);
        UINT32 idx = 0; BOOL exists = FALSE;
        for (int a = 0; a < g_web_alias_count; a++) {          // @font-face alias first
            if (g_web_coll && _wcsicmp(name, g_web_alias[a].css) == 0) {
                wcscpy_s(out, 128, g_web_alias[a].actual);
                if (sys) sys->Release();
                return g_web_coll;
            }
        }
        if (g_web_coll && SUCCEEDED(g_web_coll->FindFamilyName(name, &idx, &exists)) && exists) {
            wcscpy_s(out, 128, name);
            if (sys) sys->Release();
            return g_web_coll;
        }
        if (sys && SUCCEEDED(sys->FindFamilyName(name, &idx, &exists)) && exists) {
            wcscpy_s(out, 128, name);
            sys->Release();
            return nullptr;
        }
    }
    wcscpy_s(out, 128, is_mono ? L"Consolas" : L"Segoe UI");
    if (sys) sys->Release();
    return nullptr;
}

// Returns a cached or freshly created IDWriteTextFormat for the resolved key.
// Caller must NOT release the returned format (cache owns it).
static IDWriteTextFormat *get_text_format(const uint8_t *ff, int64_t ff_len,
                                          float size, uint32_t weight,
                                          uint8_t italic, uint8_t mono) {
    wchar_t family[128];
    IDWriteFontCollection *coll = resolve_family(ff, ff_len, mono, family);
    for (int i = 0; i < FORMAT_CACHE_SZ; i++) {
        FormatCacheEntry &e = g_fmt_cache[i];
        if (e.fmt && e.gen == g_font_gen && e.size == size && e.weight == weight &&
            e.italic == italic && e.mono == mono && wcscmp(e.family, family) == 0)
            return e.fmt;
    }
    IDWriteTextFormat *fmt = nullptr;
    HRESULT hr = g_dwrite->CreateTextFormat(
        family, coll, (DWRITE_FONT_WEIGHT)weight,
        italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &fmt);
    if (FAILED(hr)) return nullptr;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); // host lays out lines itself
    FormatCacheEntry &slot = g_fmt_cache[g_fmt_next];
    g_fmt_next = (g_fmt_next + 1) % FORMAT_CACHE_SZ;
    if (slot.fmt) slot.fmt->Release();
    slot.gen = g_font_gen;
    wcscpy_s(slot.family, 128, family);
    slot.size = size; slot.weight = weight;
    slot.italic = italic; slot.mono = mono;
    slot.fmt = fmt;
    return fmt;
}

// Draw options shared by window and headless paint: color glyph layers
// (COLR/SVG emoji such as Segoe UI Emoji) instead of one-color outlines.
// Render targets that cannot draw color fall back to outlines (Windows 8.1+).
static const D2D1_DRAW_TEXT_OPTIONS kTextDrawOptions = D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT;

// Shared layout builder for measure / draw / paint so metrics never drift.
// Returns S_OK and a +1 layout the caller must Release; failure leaves *out null.
static HRESULT build_text_layout(const uint8_t *utf8, int64_t len, float size,
                                 uint32_t weight, uint8_t mono, uint8_t italic,
                                 const uint8_t *ff, int64_t ff_len,
                                 float max_w, float max_h,
                                 IDWriteTextLayout **out) {
    *out = nullptr;
    if (!ensure_factories()) return E_FAIL;
    if (size <= 0.0f) size = 16.0f;
    IDWriteTextFormat *fmt = get_text_format(ff, ff_len, size, weight, italic, mono);
    if (!fmt) return E_FAIL;
    std::vector<wchar_t> w;
    utf8_to_utf16(utf8, len, w);
    if (w.empty()) return E_INVALIDARG;
    return g_dwrite->CreateTextLayout(w.data(), (UINT32)w.size(), fmt,
                                      max_w, max_h, out);
}

// Measures UTF-8 text advance width in logical pixels (leaf, [M:Y8]).
// Called by   core/layout.goose via extern fn.
// Returns     widthIncludingTrailingWhitespace; 0 on empty input or failure.
extern "C" float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                                       uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                                       const uint8_t *font_family, int64_t ff_len) {
    if (!utf8 || len <= 0) return 0.0f;
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(build_text_layout(utf8, len, font_size, font_weight, is_mono, is_italic,
                                 font_family, ff_len, 1e6f, 1e6f, &layout)))
        return 0.0f;
    DWRITE_TEXT_METRICS m;
    float w = 0.0f;
    if (SUCCEEDED(layout->GetMetrics(&m))) w = m.widthIncludingTrailingWhitespace;
    layout->Release();
    return w;
}

// Draws text into a caller-owned ID2D1RenderTarget at (x, y) (leaf, [M:Y8]).
// argb_color is 0xAARRGGBB; text_deco bit 0 = underline, bit 1 = line-through.
// Returns 0 on success, non-zero on failure.
extern "C" int hokka_win_draw_text(void *d2d_rt, float x, float y, float max_w, float max_h,
                                   uint32_t argb_color, const uint8_t *utf8, int64_t len,
                                   float font_size, uint32_t font_weight, uint8_t is_mono,
                                   uint8_t is_italic, const uint8_t *font_family, int64_t ff_len,
                                   uint8_t text_deco) {
    if (!d2d_rt || !utf8 || len <= 0) return 1;
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(build_text_layout(utf8, len, font_size, font_weight, is_mono, is_italic,
                                 font_family, ff_len,
                                 max_w > 0 ? max_w : 1e6f, max_h > 0 ? max_h : 1e6f,
                                 &layout)))
        return 2;
    DWRITE_TEXT_RANGE full_range = { 0, UINT32_MAX };
    if (text_deco & 1u) layout->SetUnderline(TRUE, full_range);
    if (text_deco & 2u) layout->SetStrikethrough(TRUE, full_range);
    ID2D1RenderTarget *rt = static_cast<ID2D1RenderTarget *>(d2d_rt);
    ID2D1SolidColorBrush *brush = nullptr;
    HRESULT hr = rt->CreateSolidColorBrush(
        D2D1::ColorF(((argb_color >> 16) & 0xFF) / 255.0f,
                     ((argb_color >> 8) & 0xFF) / 255.0f,
                     (argb_color & 0xFF) / 255.0f,
                     ((argb_color >> 24) & 0xFF) / 255.0f), &brush);
    if (SUCCEEDED(hr)) {
        rt->DrawTextLayout(D2D1::Point2F(x, y), layout, brush, kTextDrawOptions);
        brush->Release();
    }
    layout->Release();
    return SUCCEEDED(hr) ? 0 : 3;
}

// Paints text into a packed 24-bit RGB buffer via WIC + a D2D WIC render target,
// honoring the clip rect (clip_w/clip_h < 0 = unclipped), matching Linux (#47, #52).
// (x, y) is the top-left of the line box, as on the FreeType path. Leaf [M:Y8].
extern "C" void hokka_paint_text_rgb(uint8_t *rgb, int W, int H, int x, int y,
                                     int clip_x, int clip_y, int clip_w, int clip_h,
                                     uint32_t argb_color, const uint8_t *utf8, int64_t len,
                                     float font_size, uint32_t font_weight, uint8_t is_mono,
                                     uint8_t is_italic, const uint8_t *font_family, int64_t ff_len) {
    if (!rgb || !utf8 || len <= 0 || W <= 0 || H <= 0) return;
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(build_text_layout(utf8, len, font_size, font_weight, is_mono, is_italic,
                                 font_family, ff_len, 1e6f, 1e6f, &layout)))
        return;
    if (!g_wic || !g_d2d) { layout->Release(); return; }

    // 1. WIC surface seeded with the existing pixels (alpha 255 => premultiplied == straight).
    IWICBitmap *bmp = nullptr;
    if (FAILED(g_wic->CreateBitmap((UINT)W, (UINT)H, GUID_WICPixelFormat32bppPBGRA,
                                   WICBitmapCacheOnDemand, &bmp))) {
        layout->Release();
        return;
    }
    WICRect full = { 0, 0, W, H };
    {
        IWICBitmapLock *lock = nullptr;
        if (SUCCEEDED(bmp->Lock(&full, WICBitmapLockWrite, &lock))) {
            UINT sz = 0; BYTE *px = nullptr;
            if (SUCCEEDED(lock->GetDataPointer(&sz, &px)) && sz >= (UINT)(W * H * 4)) {
                for (int i = 0; i < W * H; i++) {
                    px[i * 4 + 0] = rgb[i * 3 + 2];
                    px[i * 4 + 1] = rgb[i * 3 + 1];
                    px[i * 4 + 2] = rgb[i * 3 + 0];
                    px[i * 4 + 3] = 255;
                }
            }
            lock->Release();
        }
    }

    // 2. D2D render target over the WIC bitmap; clip to the requested rect.
    ID2D1RenderTarget *rt = nullptr;
    HRESULT hr = g_d2d->CreateWicBitmapRenderTarget(
        bmp, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
             D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
             96.0f, 96.0f), &rt);
    if (SUCCEEDED(hr)) {
        ID2D1SolidColorBrush *brush = nullptr;
        hr = rt->CreateSolidColorBrush(
            D2D1::ColorF(((argb_color >> 16) & 0xFF) / 255.0f,
                         ((argb_color >> 8) & 0xFF) / 255.0f,
                         (argb_color & 0xFF) / 255.0f,
                         ((argb_color >> 24) & 0xFF) / 255.0f), &brush);
        if (SUCCEEDED(hr)) {
            rt->BeginDraw();
            bool clipped = clip_w >= 0 && clip_h >= 0;
            if (clipped)
                rt->PushAxisAlignedClip(D2D1::RectF((float)clip_x, (float)clip_y,
                                        (float)(clip_x + clip_w), (float)(clip_y + clip_h)),
                                        D2D1_ANTIALIAS_MODE_ALIASED);
            rt->DrawTextLayout(D2D1::Point2F((float)x, (float)y), layout, brush,
                               kTextDrawOptions);
            if (clipped) rt->PopAxisAlignedClip();
            rt->EndDraw();
            brush->Release();
        }
        rt->Release();
    }

    // 3. Copy the composited pixels back into the packed RGB buffer.
    if (SUCCEEDED(hr)) {
        std::vector<uint8_t> row((size_t)W * 4);
        for (int py = 0; py < H; py++) {
            WICRect r = { 0, py, W, 1 };
            if (FAILED(bmp->CopyPixels(&r, (UINT)(W * 4), (UINT)row.size(), row.data()))) break;
            uint8_t *dst = rgb + (size_t)py * W * 3;
            for (int px = 0; px < W; px++) {
                dst[px * 3 + 0] = row[px * 4 + 2];
                dst[px * 3 + 1] = row[px * 4 + 1];
                dst[px * 3 + 2] = row[px * 4 + 0];
            }
        }
    }
    bmp->Release();
    layout->Release();
}

// Registers @font-face bytes (TTF, OTF, WOFF1, WOFF2) bound to `css_family`.
// DirectWrite unpacks containers natively — no zlib/brotli needed here.
// Returns 1 on success, 0 on failure. Leaf [M:Y8].
extern "C" int hokka_register_font_data(const uint8_t *data, size_t len, const char *css_family) {
    if (!data || len == 0 || !css_family || !css_family[0]) return 0;
    if (g_web_font_count >= MAX_WEB_FONTS) return 0;
    if (!ensure_factories() || !g_loader || !g_builder) return 0;

    // 1. Unpack WOFF/WOFF2 containers; raw SFNT passes through untouched.
    DWRITE_CONTAINER_TYPE ct = g_dwrite->AnalyzeContainerType(data, (UINT32)len);
    IDWriteFontFile *file = nullptr;
    HRESULT hr;
    if (ct == DWRITE_CONTAINER_TYPE_UNKNOWN) {
        hr = g_loader->CreateInMemoryFontFileReference(g_dwrite, data, (UINT32)len, NULL, &file);
    } else {
        IDWriteFontFileStream *stream = nullptr;
        hr = g_dwrite->UnpackFontFile(ct, data, (UINT32)len, &stream);
        if (SUCCEEDED(hr) && stream) {
            UINT64 fsz = 0;
            hr = stream->GetFileSize(&fsz);
            if (SUCCEEDED(hr) && fsz > 0 && fsz <= 32ULL * 1024ULL * 1024ULL) {
                const void *frag = nullptr;
                void *ctx = nullptr;
                hr = stream->ReadFileFragment(&frag, 0, fsz, &ctx);
                if (SUCCEEDED(hr) && frag) {
                    hr = g_loader->CreateInMemoryFontFileReference(
                        g_dwrite, frag, (UINT32)fsz, nullptr, &file);
                    stream->ReleaseFileFragment(ctx);
                }
            }
            stream->Release();
        }
    }
    if (FAILED(hr)) return 0;

    // 2. Rebuild the web-font set and collection (cheap: <= 64 fonts).
    hr = g_builder->AddFontFile(file);
    file->Release();
    if (FAILED(hr)) return 0;
    IDWriteFontSet *set = nullptr;
    hr = g_builder->CreateFontSet(&set);
    if (FAILED(hr)) return 0;
    IDWriteFontCollection1 *coll = nullptr;
    hr = g_dwrite->CreateFontCollectionFromFontSet(set, &coll);
    set->Release();
    if (FAILED(hr)) return 0;
    if (g_web_coll) g_web_coll->Release();
    g_web_coll = coll;

    // 3. Bind the CSS name to the face-internal family name (may differ).
    UINT32 fam_count = coll->GetFontFamilyCount();
    if (fam_count > 0 && g_web_alias_count < MAX_WEB_FONTS) {
        IDWriteFontFamily *fam = nullptr;
        if (SUCCEEDED(coll->GetFontFamily(fam_count - 1, &fam))) {
            IDWriteLocalizedStrings *names = nullptr;
            if (SUCCEEDED(fam->GetFamilyNames(&names)) && names->GetCount() > 0) {
                WebFontAlias &al = g_web_alias[g_web_alias_count];
                names->GetString(0, al.actual, 128);
                size_t ci = 0;
                for (; css_family[ci] && ci < 127; ci++) al.css[ci] = (wchar_t)(unsigned char)css_family[ci];
                al.css[ci] = 0;
                g_web_alias_count++;
                names->Release();
            }
            fam->Release();
        }
    }
    g_web_font_count++;
    g_font_gen++; // invalidate cached formats built against the old collection
    return 1;
}

// Drops all registered @font-face fonts and invalidates the format cache.
// Called by the host on document teardown. Leaf [M:Y8].
extern "C" void hokka_win_shaper_reset_fonts(void) {
    for (int i = 0; i < FORMAT_CACHE_SZ; i++) {
        if (g_fmt_cache[i].fmt) { g_fmt_cache[i].fmt->Release(); g_fmt_cache[i].fmt = nullptr; }
    }
    if (g_web_coll) { g_web_coll->Release(); g_web_coll = nullptr; }
    if (g_builder) { g_builder->Release(); g_builder = nullptr; }
    if (g_dwrite) g_dwrite->CreateFontSetBuilder(&g_builder);
    g_web_font_count = 0;
    g_web_alias_count = 0;
    g_font_gen++;
}

// Monotonic clock in microseconds via QueryPerformanceCounter (leaf, [M:Y8]).
extern "C" double hokka_monotonic_us(void) {
    static LARGE_INTEGER freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1e6 / (double)freq.QuadPart;
}

#endif // _WIN32
