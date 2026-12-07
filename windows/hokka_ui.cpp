// ============================================================================
// windows/hokka_ui.cpp — Windows 11 Mica/Acrylic UI chrome (Direct2D + DWrite)
// ============================================================================
//
// WHY
//   Implements Hokka's WinUI-3-look chrome (48px Mica titlebar with memory
//   chip, 272px tab sidebar, 8px rounded page card, command bar, memory /
//   context / settings flyouts, pressure InfoBar) without WinUI 3, using
//   Direct2D + DirectWrite so frame pacing stays strictly draw-on-demand
//   [M:I9] [M:M1c].
//
// WHAT
//   - Lifecycle, resize, DWM Mica backdrop & high-contrast handling.
//   - Shared DIP layout & hit-testing so rendering, mouse hover, clicks,
//     WM_NCHITTEST, canvas_rect and page_holes never drift.
//   - Vector Hokka mark from hokka-mark.svg; stroke icons parsed once from
//     the exact SVG paths of WinMain.dc.html (create_svg_path).
//   - WinUI motion: 83 ms hover fade, 167 ms flyout pop (fade + 8 px slide),
//     250 ms sidebar row moves, all cubic-decelerate. Frames run only while
//     something moves (hokka_win_ui_animating); off when Windows animation
//     effects are off, and in PNG export.
//   - UI Automation Narrator announcements (UiaRaiseNotificationEvent).
//   - Headless/windowed WIC PNG composite export.
//
// WHERE
//   windows main shell ──calls──▶ windows/hokka_ui.cpp (this file)
//                                  ├──reads──▶ windows/hokka_ui.h
//                                  └──reads──▶ windows/hokka_theme.h
//
// INVARIANTS
//   - All calls run on the main / goose_init thread [M:EXPORT_CONTRACT].
//   - Leaf C++: no callback ever re-enters Goose [M:Y8].
//   - Public coordinates and canvas_rect are PHYSICAL client pixels; internal
//     layout runs in DIPs scaled by dpi_scale.
//   - Non-high-contrast renders clear to transparent alpha so DWM Mica shows
//     through the titlebar and sidebar [SPEC.md · Erişilebilirlik].
//
// MONOGRAPH   [M:I1] [M:I2] [M:I3] [M:I9] [M:M1c] [M:Y8]
// ============================================================================

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>
#include <uiautomation.h>
#include <objbase.h>

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <psapi.h>
#include "hokka_ui.h"
#include "hokka_theme.h"
#include "devtools_win.h"

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "user32.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMSBT_MAINWINDOW
#define DWMSBT_MAINWINDOW 2
#endif

// Layout constants in DIPs matching WinMain.dc.html and SPEC.md.
static const float kTitlebarH    = 48.0f;
static const float kSidebarW     = 272.0f;
static const float kCaptionW     = 46.0f;
static const float kCaptionH     = 48.0f;
static const float kTabRowH      = 36.0f;
static const float kCardRadius   = 8.0f;
static const float kInfoBarH     = 56.0f;
static const float kInfoMargin   = 12.0f;
static const float kCmdBarMaxW   = 580.0f;
static const float kCmdBarH      = 40.0f;
static const float kCmdBarBottom = 20.0f;
static const float kMemFlyoutW   = 380.0f;
static const float kCtxMenuW     = 340.0f;
static const float kSettingsW    = 280.0f;

// Hover target categories shared between mouse-move and click dispatch.
enum UiHoverKind {
    HOV_NONE = 0,
    HOV_DEVTOOLS_BTN,
    HOV_MEM_CHIP,
    HOV_BTN_MIN,
    HOV_BTN_MAX,
    HOV_BTN_CLOSE,
    HOV_TAB,
    HOV_NEW_TAB,
    HOV_SETTINGS,
    HOV_CMD_BAR,
    HOV_INFO_MEM,
    HOV_INFO_CLOSE,
    HOV_MEM_SLEEP_ALL,
    HOV_CMD_ROW,
    HOV_CTX_ROW,
    HOV_SET_THEME,
    HOV_SET_IR,
    HOV_SET_JS,
    HOV_SET_DEVTOOLS,
};

// Command-flyout row kinds and icons.
enum CmdRowKind {
    CMD_ROW_HEADER = 0,
    CMD_ROW_WAKE_TAB,
    CMD_ROW_NAVIGATE,
    CMD_ROW_SEARCH,
    CMD_ROW_SLEEP_BG,
    CMD_ROW_AGENT,
    CMD_ROW_JS_TOGGLE,
};

// 16x16 stroke icons, one per SVG path drawn in WinMain.dc.html.
enum IconKind {
    CMD_IC_TAB = 0,
    CMD_IC_LINK,
    CMD_IC_SEARCH,
    CMD_IC_MOON,
    CMD_IC_AGENT,
    CMD_IC_CODE,
    IC_OPEN,
    IC_COPY,
    IC_TREE,
    IC_SHARE,
    IC_PLUS,
    IC_GEAR,
    IC_LOCK,
    IC_COUNT,
};

// SVG `d` strings copied verbatim from WinMain.dc.html (viewBox 0 0 16 16).
// The circle/rect primitives of gear and lock are rewritten as arcs.
static const char *const kIconPaths[IC_COUNT] = {
    "M2.5 4.5h11v8h-11zM2.5 7h11",
    "M8 2.5a5.5 5.5 0 1 0 0 11a5.5 5.5 0 0 0 0-11zM2.5 8h11M8 2.5c1.8 2 1.8 9 0 11M8 2.5c-1.8 2-1.8 9 0 11",
    "M7 3a4 4 0 1 0 0 8a4 4 0 0 0 0-8zM10 10l3.5 3.5",
    "M12.5 9.5A5 5 0 0 1 6.5 3.5a5 5 0 1 0 6 6z",
    "M3 13c0-2.5 2.2-4 5-4s5 1.5 5 4M8 3a2.5 2.5 0 1 0 0 5a2.5 2.5 0 0 0 0-5z",
    "M5.5 4.5L2.5 8l3 3.5M10.5 4.5l3 3.5-3 3.5",
    "M9 2.5h4.5V7M13.5 2.5L7 9M11.5 9.5v3.5a1 1 0 0 1-1 1h-7a1 1 0 0 1-1-1v-7a1 1 0 0 1 1-1h3.5",
    "M5.5 5.5h7v8h-7zM3.5 10.5v-8h7",
    "M3 3.5h4M3 8h10M3 12.5h7M5 3.5v9",
    "M8 2.5v8M5 5.5l3-3 3 3M3.5 9v4h9V9",
    "M8 2.5v11M2.5 8h11",
    "M5.8 8a2.2 2.2 0 1 0 4.4 0a2.2 2.2 0 1 0-4.4 0zM8 1.8v1.8M8 12.4v1.8M1.8 8h1.8M12.4 8h1.8"
    "M3.6 3.6l1.3 1.3M11.1 11.1l1.3 1.3M3.6 12.4l1.3-1.3M11.1 4.9l1.3-1.3",
    "M5 7h6a1.5 1.5 0 0 1 1.5 1.5v3.5a1.5 1.5 0 0 1-1.5 1.5h-6a1.5 1.5 0 0 1-1.5-1.5v-3.5"
    "a1.5 1.5 0 0 1 1.5-1.5zM5.5 7V5a2.5 2.5 0 0 1 5 0v2",
};

struct CmdRow {
    CmdRowKind  kind;
    IconKind    icon;
    int         tab_index;
    wchar_t     title[256];
    wchar_t     sub[256];
    wchar_t     kbd[32];
};

// Context-menu entry descriptor.
struct CtxItem {
    bool              sep;
    HokkaUiActionKind action;
    IconKind          icon;
    const wchar_t    *label;
    const wchar_t    *kbd;
};

static const CtxItem kCtxItems[] = {
    { false, HOKKA_UI_ACTION_CONTEXT_NEW_TAB,      IC_OPEN,      L"Ba\u011flant\u0131y\u0131 yeni sekmede a\u00e7", L"Ctrl+Enter" },
    { false, HOKKA_UI_ACTION_CONTEXT_SLEEPING_TAB, CMD_IC_MOON,  L"Uyuyan bir sekmede a\u00e7",                     L"Ctrl+Shift+Enter" },
    { false, HOKKA_UI_ACTION_CONTEXT_COPY_LINK,    IC_COPY,      L"Ba\u011flant\u0131y\u0131 kopyala",              L"Ctrl+C" },
    { true,  HOKKA_UI_ACTION_NONE,                 IC_COUNT,     nullptr,                                           nullptr },
    { false, HOKKA_UI_ACTION_CONTEXT_ASK_AGENT,    CMD_IC_AGENT, L"Ajana sor: bu ba\u011flant\u0131 ne?",           L"" },
    { false, HOKKA_UI_ACTION_CONTEXT_INSPECT,      CMD_IC_CODE,  L"\u00d6\u011feyi incele",                         L"F12" },
    { false, HOKKA_UI_ACTION_CONTEXT_SHOW_IR,      IC_TREE,      L"Anlam IR\u2019da g\u00f6ster",                   L"Ctrl+Shift+I" },
    { true,  HOKKA_UI_ACTION_NONE,                 IC_COUNT,     nullptr,                                           nullptr },
    { false, HOKKA_UI_ACTION_CONTEXT_SHARE,        IC_SHARE,     L"Payla\u015f",                                    L"" },
};

// UI Automation function pointers resolved dynamically from uiautomationcore.dll.
typedef BOOL    (WINAPI *PFN_UiaClientsAreListening)(void);
typedef HRESULT (WINAPI *PFN_UiaHostProviderFromHwnd)(HWND, IRawElementProviderSimple **);
typedef HRESULT (WINAPI *PFN_UiaRaiseNotificationEvent)(IRawElementProviderSimple *,
                                                         NotificationKind,
                                                         NotificationProcessing,
                                                         BSTR, BSTR);

struct HokkaWinUi {
    HWND     hwnd;
    uint32_t width_px;
    uint32_t height_px;
    float    dpi_scale;
    bool     co_inited;
    int      last_dark_attr; // -1 unset, 0 light, 1 dark
    float    sys_caption_w;  // DIP width of the DWM-drawn caption buttons; 0 = none
                             // (offscreen PNG window), then the chrome draws its own

    // Core factories and D2D window target.
    ID2D1Factory          *d2d_factory;
    IDWriteFactory        *dw_factory;
    IWICImagingFactory    *wic_factory;
    ID2D1HwndRenderTarget *hwnd_rt;

    // DirectWrite text formats (DPI-independent, shared with PNG WIC target).
    IDWriteTextFormat *fmt_12;
    IDWriteTextFormat *fmt_12_semi;
    IDWriteTextFormat *fmt_12_mono;
    IDWriteTextFormat *fmt_14;
    IDWriteTextFormat *fmt_14_semi;
    IDWriteTextFormat *fmt_14_italic;
    IDWriteTextFormat *fmt_caption;   // system caption-button icon font; NULL if absent

    // Vector Hokka mark geometries in 64x64 viewBox space.
    ID2D1PathGeometry *mark_ring;
    ID2D1PathGeometry *mark_quill;

    // Stroke icons built once from kIconPaths, drawn with round caps/joins.
    ID2D1PathGeometry *icons[IC_COUNT];
    ID2D1StrokeStyle  *round_stroke;

    // Optional UI Automation module & functions.
    HMODULE                       uia_mod;
    bool                          uia_probed;
    PFN_UiaClientsAreListening    pfn_uia_listening;
    PFN_UiaHostProviderFromHwnd   pfn_uia_host;
    PFN_UiaRaiseNotificationEvent pfn_uia_notify;

    // Transient UI interaction state (hover and keyboard cursor).
    UiHoverKind hover_kind;
    int         hover_idx;
    int         cmd_sel;
    int         ctx_sel;

    // Motion state. Times are now_ms(); a frame samples frame_ms once.
    double           frame_ms;
    bool             animating;     // set by this frame: something still moves
    bool             motion_off;    // Windows animation effects off, or force_still
    bool             force_still;   // PNG export: draw every animation at rest
    double           hover_start;   // when the hover target last changed
    double           pop_start;     // when pop_overlay last changed
    HokkaOverlayKind pop_overlay;
    struct { bool init; float from, to; double start; } rows[HOKKA_UI_MAX_TABS];

    // Native Direct2D DevTools painter & bound shell state.
    HokkaDevToolsWin *dt_win;
    HokkaDevTools    *dt;
    HokkaDevToolsUI  *dt_ui;
};

// Safely releases a COM interface pointer and nulls it out.
template <typename T>
static inline void safe_release(T **pp) {
    if (pp && *pp) {
        (*pp)->Release();
        *pp = nullptr;
    }
}

// Clamps a float into [lo, hi].
static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// WinUI motion durations [ms]: control hover, flyout open, list reposition.
static const double kHoverMs = 83.0, kPopMs = 167.0, kMoveMs = 250.0;

// Milliseconds on the monotonic performance counter.
static double now_ms() {
    static double per_ms = 0.0;
    LARGE_INTEGER c;
    if (per_ms == 0.0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        per_ms = (double)f.QuadPart / 1000.0;
    }
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / per_ms;
}

// Eased 0..1 progress of a `dur_ms` animation that began at `start`
// (cubic decelerate, WinUI's "fast out"). Marks the frame as animating
// while below 1 so the shell asks for another frame [M:I9].
static float anim_progress(HokkaWinUi *ui, double start, double dur_ms) {
    if (ui->motion_off) return 1.0f;
    double t = (ui->frame_ms - start) / dur_ms;
    if (t >= 1.0) return 1.0f;
    ui->animating = true;
    if (t <= 0.0) return 0.0f;
    float u = 1.0f - (float)t;
    return 1.0f - u * u * u;
}

// Hover fill `c` faded in over kHoverMs since the hover target changed.
static D2D1_COLOR_F hover_col(HokkaWinUi *ui, D2D1_COLOR_F c) {
    c.a *= anim_progress(ui, ui->hover_start, kHoverMs);
    return c;
}

// Returns true if (px, py) lies inside `r`.
static inline bool pt_in_rect(float px, float py, D2D1_RECT_F r) {
    return px >= r.left && px < r.right && py >= r.top && py < r.bottom;
}

// Logical DIP dimensions derived from physical pixels and dpi_scale.
static inline float dip_w(const HokkaWinUi *ui) {
    return (float)ui->width_px / ui->dpi_scale;
}
static inline float dip_h(const HokkaWinUi *ui) {
    return (float)ui->height_px / ui->dpi_scale;
}

// Initializes an empty HokkaUiAction with tab_index = -1.
static inline HokkaUiAction make_action(HokkaUiActionKind kind) {
    HokkaUiAction a;
    ZeroMemory(&a, sizeof(a));
    a.kind = kind;
    a.tab_index = -1;
    return a;
}

// Copies `src` into fixed-size wide buffer `dst` with guaranteed NUL termination.
static inline void wcs_copy(wchar_t *dst, size_t cap, const wchar_t *src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = 0; return; }
    wcsncpy_s(dst, cap, src, _TRUNCATE);
}

// Case-insensitive substring match for filtering command-bar tabs.
static bool wcs_icontains(const wchar_t *hay, const wchar_t *needle) {
    if (!needle || !needle[0]) return true;
    if (!hay || !hay[0]) return false;
    size_t nlen = wcslen(needle);
    for (size_t i = 0; hay[i]; ++i) {
        if (_wcsnicmp(hay + i, needle, nlen) == 0) return true;
    }
    return false;
}

// Measures single-line text width with `fmt` using DirectWrite.
static float measure_text_w(IDWriteFactory *dw, IDWriteTextFormat *fmt, const wchar_t *s) {
    if (!dw || !fmt || !s || !s[0]) return 0.0f;
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(dw->CreateTextLayout(s, (UINT32)wcslen(s), fmt, 2000.0f, 100.0f, &layout))) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS m;
    ZeroMemory(&m, sizeof(m));
    layout->GetMetrics(&m);
    layout->Release();
    return m.widthIncludingTrailingWhitespace;
}

// Applies Windows 11 Mica backdrop and immersive dark-mode attribute when supported.
// Fails silently on older Windows builds so the window always opens cleanly.
static void apply_dwm_backdrop(HokkaWinUi *ui, int theme_override) {
    if (!ui || !ui->hwnd) return;
    HokkaTheme t = hokka_theme_resolve(theme_override);

    MARGINS margins = { -1, -1, -1, -1 };
    if (!t.high_contrast) {
        DwmExtendFrameIntoClientArea(ui->hwnd, &margins);
        DWORD backdrop = DWMSBT_MAINWINDOW;
        DwmSetWindowAttribute(ui->hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    }

    int dark_val = t.dark ? 1 : 0;
    if (ui->last_dark_attr != dark_val) {
        BOOL dark_b = dark_val ? TRUE : FALSE;
        DwmSetWindowAttribute(ui->hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark_b, sizeof(dark_b));
        ui->last_dark_attr = dark_val;
    }
}

// Resolves the best available UI font family ("Segoe UI Variable Text" on Win11,
// falling back to "Segoe UI" on Win10) and builds all shared text formats.
static bool create_text_formats(HokkaWinUi *ui) {
    const wchar_t *ui_font = L"Segoe UI";
    IDWriteFontCollection *sys_fonts = nullptr;
    if (SUCCEEDED(ui->dw_factory->GetSystemFontCollection(&sys_fonts, FALSE)) && sys_fonts) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(sys_fonts->FindFamilyName(L"Segoe UI Variable Text", &idx, &exists)) && exists) {
            ui_font = L"Segoe UI Variable Text";
        }
        // Caption buttons use the same icon font Windows draws its own with:
        // Segoe Fluent Icons on Windows 11, Segoe MDL2 Assets on Windows 10.
        const wchar_t *icon_fonts[2] = { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" };
        for (int i = 0; i < 2 && !ui->fmt_caption; ++i) {
            exists = FALSE;
            if (SUCCEEDED(sys_fonts->FindFamilyName(icon_fonts[i], &idx, &exists)) && exists &&
                SUCCEEDED(ui->dw_factory->CreateTextFormat(icon_fonts[i], nullptr,
                    DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    10.0f, L"", &ui->fmt_caption))) {
                ui->fmt_caption->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                ui->fmt_caption->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }
        }
        sys_fonts->Release();
    }

    struct Spec {
        IDWriteTextFormat **out;
        const wchar_t      *family;
        DWRITE_FONT_WEIGHT  weight;
        DWRITE_FONT_STYLE   style;
        float               size;
    } specs[] = {
        { &ui->fmt_12,        ui_font,     DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_NORMAL, 12.0f },
        { &ui->fmt_12_semi,   ui_font,     DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, 12.0f },
        { &ui->fmt_12_mono,   L"Consolas", DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_NORMAL, 12.0f },
        { &ui->fmt_14,        ui_font,     DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_NORMAL, 14.0f },
        { &ui->fmt_14_semi,   ui_font,     DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, 14.0f },
        { &ui->fmt_14_italic, ui_font,     DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_ITALIC, 14.0f },
    };

    for (size_t i = 0; i < sizeof(specs) / sizeof(specs[0]); ++i) {
        HRESULT hr = ui->dw_factory->CreateTextFormat(
            specs[i].family, nullptr, specs[i].weight, specs[i].style,
            DWRITE_FONT_STRETCH_NORMAL, specs[i].size, L"", specs[i].out);
        if (FAILED(hr) || !*(specs[i].out)) return false;
        (*(specs[i].out))->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        (*(specs[i].out))->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }
    return true;
}

// Reads the next SVG path number, skipping separators. Sets *ok = false when
// no number is there, so a malformed path stops instead of looping.
static float svg_num(const char **p, bool *ok) {
    while (**p == ' ' || **p == ',') ++*p;
    char *end = nullptr;
    float v = strtof(*p, &end);
    if (end == *p) *ok = false;
    *p = end;
    return v;
}

// Builds a D2D path from an SVG `d` string: M L H V A C S Z, absolute and
// relative, with implicit repeats. `filled` figures can be filled (even-odd,
// D2D's default); stroke-only icons leave it false. SVG arcs and D2D arcs
// share the same endpoint form, so A maps 1:1 (sweep 1 = clockwise, y-down).
// Fails  returns NULL on a D2D error; a malformed tail is dropped, not fatal.
// Cost   O(len(d)), once per icon at startup.
static ID2D1PathGeometry *create_svg_path(ID2D1Factory *f, const char *d, bool filled = false) {
    ID2D1PathGeometry *geo = nullptr;
    ID2D1GeometrySink *sink = nullptr;
    if (FAILED(f->CreatePathGeometry(&geo))) return nullptr;
    if (FAILED(geo->Open(&sink))) { geo->Release(); return nullptr; }

    float x = 0, y = 0, x0 = 0, y0 = 0, c2x = 0, c2y = 0; // pen, figure start, last cubic ctrl
    bool in_fig = false, ok = true, had_cubic = false;
    char cmd = 0;
    const char *p = d;
    while (ok) {
        while (*p == ' ' || *p == ',') ++p;
        if (!*p) break;
        if (isalpha((unsigned char)*p)) cmd = *p++;
        else if (cmd == 'M') cmd = 'L';   // numbers after a moveto are linetos
        else if (cmd == 'm') cmd = 'l';
        bool rel = islower((unsigned char)cmd) != 0;
        float ox = rel ? x : 0.0f, oy = rel ? y : 0.0f;
        char k = (char)toupper((unsigned char)cmd);
        bool cubic = false;

        if (k == 'Z') {
            if (in_fig) sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            in_fig = false; x = x0; y = y0;
        } else if (k == 'M') {
            if (in_fig) sink->EndFigure(D2D1_FIGURE_END_OPEN);
            x = x0 = ox + svg_num(&p, &ok);
            y = y0 = oy + svg_num(&p, &ok);
            sink->BeginFigure(D2D1::Point2F(x, y), filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
            in_fig = true;
        } else if (!in_fig) {
            break;  // drawing before a moveto: malformed
        } else if (k == 'L' || k == 'H' || k == 'V') {
            if (k != 'V') x = ox + svg_num(&p, &ok);
            if (k != 'H') y = oy + svg_num(&p, &ok);
            sink->AddLine(D2D1::Point2F(x, y));
        } else if (k == 'A') {
            float rx = svg_num(&p, &ok), ry = svg_num(&p, &ok), rot = svg_num(&p, &ok);
            float large = svg_num(&p, &ok), sweep = svg_num(&p, &ok);
            x = ox + svg_num(&p, &ok);
            y = oy + svg_num(&p, &ok);
            sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(x, y), D2D1::SizeF(rx, ry), rot,
                sweep != 0.0f ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                large != 0.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        } else if (k == 'C' || k == 'S') {
            // S reflects the previous cubic's second control point [SVG 1.1 §8.3.6].
            float c1x = had_cubic ? 2.0f * x - c2x : x, c1y = had_cubic ? 2.0f * y - c2y : y;
            if (k == 'C') { c1x = ox + svg_num(&p, &ok); c1y = oy + svg_num(&p, &ok); }
            c2x = ox + svg_num(&p, &ok); c2y = oy + svg_num(&p, &ok);
            x = ox + svg_num(&p, &ok);   y = oy + svg_num(&p, &ok);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c1x, c1y), D2D1::Point2F(c2x, c2y),
                                                D2D1::Point2F(x, y)));
            cubic = true;
        } else {
            break;  // unsupported command: icons here never use it
        }
        had_cubic = cubic;
    }
    if (in_fig) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    HRESULT hr = sink->Close();
    sink->Release();
    if (FAILED(hr)) { geo->Release(); return nullptr; }
    return geo;
}

// The Hokka mark, path for path from hokka-site/favicon.svg (64x64 viewBox):
// an open ensō ring (the inkwell seen from above) holding a goose quill.
// Drawn at 16 DIP, so the quill is the solid one, without the shaft and barb
// cuts of hokka-mark.svg. Keep both strings in step with favicon.svg.
static const char kMarkRing[] =
    "M47.59 13.42A24.25 24.25 0 1 1 27.79 8.12A4.25 4.25 0 0 1 29.27 16.49A15.75 15.75 0 1 0 42.12 19.93A4.25 4.25 0 0 1 47.59 13.42Z";
static const char kMarkQuill[] =
    "M40.03 20.53C42.77 27.95 36.46 36.96 29.21 38.59L26.76 36.87C25.82 29.5 32.12 20.49 40.03 20.53ZM26.96 37.02L29.01 38.45L23.97 43.47Z";

// Builds the two mark geometries. Fails  returns false on a D2D error.
static bool create_mark_geometries(HokkaWinUi *ui) {
    ui->mark_ring  = create_svg_path(ui->d2d_factory, kMarkRing, true);
    ui->mark_quill = create_svg_path(ui->d2d_factory, kMarkQuill, true);
    return ui->mark_ring && ui->mark_quill;
}

// Builds every icon geometry and the shared round-cap stroke style.
static bool create_icons(HokkaWinUi *ui) {
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    if (FAILED(ui->d2d_factory->CreateStrokeStyle(sp, nullptr, 0, &ui->round_stroke))) return false;
    for (int i = 0; i < IC_COUNT; ++i) {
        ui->icons[i] = create_svg_path(ui->d2d_factory, kIconPaths[i]);
        if (!ui->icons[i]) return false;
    }
    return true;
}

// (Re)creates the ID2D1HwndRenderTarget with premultiplied alpha so DWM Mica shows through.
static bool create_hwnd_target(HokkaWinUi *ui) {
    if (!ui->hwnd) return true; // Headless mode uses WIC target on demand.
    safe_release(&ui->hwnd_rt);

    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f * ui->dpi_scale,
        96.0f * ui->dpi_scale);

    D2D1_HWND_RENDER_TARGET_PROPERTIES hrtp = D2D1::HwndRenderTargetProperties(
        ui->hwnd,
        D2D1::SizeU(ui->width_px, ui->height_px),
        D2D1_PRESENT_OPTIONS_NONE);

    HRESULT hr = ui->d2d_factory->CreateHwndRenderTarget(rtp, hrtp, &ui->hwnd_rt);
    return SUCCEEDED(hr) && ui->hwnd_rt != nullptr;
}

// Builds a path geometry for a rectangle whose top-left corner alone is rounded by `r`.
static ID2D1PathGeometry *create_top_left_rounded_rect(ID2D1Factory *f, float x, float y,
                                                       float w, float h, float r) {
    if (!f || w <= 0.0f || h <= 0.0f) return nullptr;
    r = clampf(r, 0.0f, (w < h ? w : h) * 0.5f);
    ID2D1PathGeometry *geo = nullptr;
    ID2D1GeometrySink *sink = nullptr;
    if (FAILED(f->CreatePathGeometry(&geo))) return nullptr;
    if (FAILED(geo->Open(&sink))) { geo->Release(); return nullptr; }

    sink->BeginFigure(D2D1::Point2F(x + r, y), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(D2D1::Point2F(x + w, y));
    sink->AddLine(D2D1::Point2F(x + w, y + h));
    sink->AddLine(D2D1::Point2F(x, y + h));
    sink->AddLine(D2D1::Point2F(x, y + r));
    if (r > 0.0f) {
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(x + r, y), D2D1::SizeF(r, r),
                                      0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) { sink->Release(); geo->Release(); return nullptr; }
    sink->Release();
    return geo;
}

// Reads the bounds of the caption buttons DWM draws on our extended-glass
// frame. Windows owns those buttons (look, hover, Snap Layouts); the chrome
// only keeps clear of them. Stays 0 for a window without a caption.
static void refresh_sys_caption(HokkaWinUi *ui) {
    RECT r = {};
    ui->sys_caption_w = 0.0f;
    // High Contrast skips the glass extension, so DWM shows no buttons there.
    if (ui->hwnd && !hokka_win_is_high_contrast() &&
        (GetWindowLongW(ui->hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION &&
        SUCCEEDED(DwmGetWindowAttribute(ui->hwnd, DWMWA_CAPTION_BUTTON_BOUNDS, &r, sizeof(r))) &&
        r.right > r.left) {
        ui->sys_caption_w = (float)(r.right - r.left) / ui->dpi_scale;
    }
}

// DIP width kept free at the titlebar's right edge for the caption buttons.
static inline float caption_reserve(const HokkaWinUi *ui) {
    return ui->sys_caption_w > 0.0f ? ui->sys_caption_w : kCaptionW * 3.0f;
}

// Computes the titlebar memory chip DIP rect using actual measured text width.
static D2D1_RECT_F layout_memory_chip(const HokkaWinUi *ui, const HokkaUiState *st) {
    wchar_t mb_buf[32];
    hokka_win_format_mb(st->used_bytes, mb_buf, 32);
    float lbl_w = measure_text_w(ui->dw_factory, ui->fmt_12, L"Bellek");
    float mb_w  = measure_text_w(ui->dw_factory, ui->fmt_12_mono, mb_buf);
    // 12px pad + "Bellek" + 8px gap + 44px bar + 8px gap + mb + 12px pad.
    float chip_w = 12.0f + lbl_w + 8.0f + 44.0f + 8.0f + mb_w + 12.0f;
    float right = dip_w(ui) - caption_reserve(ui) - 8.0f;
    float left = right - chip_w;
    if (left < 110.0f) left = 110.0f;
    return D2D1::RectF(left, 9.0f, right, 39.0f);
}

// Computes the titlebar DevTools toggle button DIP rect just left of the memory chip.
static D2D1_RECT_F layout_devtools_btn(const HokkaWinUi *ui, const HokkaUiState *st) {
    D2D1_RECT_F chip = layout_memory_chip(ui, st);
    float right = chip.left - 8.0f;
    bool show_label = (right >= 250.0f);
    float w = show_label
        ? (10.0f + 14.0f + 6.0f + measure_text_w(ui->dw_factory, ui->fmt_12, L"Geli\u015ftirici") + 10.0f)
        : 32.0f;
    float left = right - w;
    if (left < 104.0f) left = 104.0f;
    return D2D1::RectF(left, 9.0f, right, 39.0f);
}

// Returns the DIP x coordinate where the docked/maximized DevTools pane starts,
// or dip_w(ui) when DevTools is closed or in detached Pencere mode.
static float devtools_dip_left(const HokkaWinUi *ui, const HokkaUiState *st) {
    float W = dip_w(ui);
    if (!st->devtools_open) return W;
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    if (st->devtools_mode == HOKKA_DT_WIN_MAX) return pageX;
    if (st->devtools_mode != HOKKA_DT_WIN_SIDE) return W;

    float avail = W - pageX;
    if (avail <= 240.0f) return W;
    float dt_w = clampf(avail * 0.64f, 440.0f, 880.0f);
    if (avail - dt_w < 360.0f && avail >= 800.0f) dt_w = avail - 360.0f;
    if (dt_w > avail - 120.0f) dt_w = avail - 120.0f;
    if (dt_w < 200.0f) dt_w = avail * 0.5f;
    return W - dt_w;
}

// Returns the DIP right edge of the WebGPU page card (shrinks in Yan mode).
static float page_right_dip(const HokkaWinUi *ui, const HokkaUiState *st) {
    if (st->devtools_open && st->devtools_mode == HOKKA_DT_WIN_SIDE) {
        return devtools_dip_left(ui, st);
    }
    return dip_w(ui);
}

// Computes our own 3 caption button DIP rects (PNG export only): 0=Min, 1=Max, 2=Close.
static D2D1_RECT_F layout_caption_btn(const HokkaWinUi *ui, int idx) {
    float W = dip_w(ui);
    float x1 = W - (2 - idx) * kCaptionW;
    return D2D1::RectF(x1 - kCaptionW, 0.0f, x1, kCaptionH);
}

// Builds the ordered list of sidebar tab indices: active awake tab first,
// then remaining awake tabs, then asleep/on-disk tabs. Returns total count.
static int build_sidebar_order(const HokkaUiState *st, int *out_indices, bool *out_asleep_hdr_before) {
    int count = st->tab_count;
    if (count < 0) count = 0;
    if (count > HOKKA_UI_MAX_TABS) count = HOKKA_UI_MAX_TABS;

    int n = 0;
    // 1. Active tab first if it is awake.
    if (st->active_tab >= 0 && st->active_tab < count &&
        st->tabs[st->active_tab].state == HOKKA_TAB_AWAKE) {
        out_asleep_hdr_before[n] = false;
        out_indices[n++] = st->active_tab;
    }
    // 2. Other awake tabs in order.
    for (int i = 0; i < count; ++i) {
        if (i == st->active_tab || st->tabs[i].state != HOKKA_TAB_AWAKE) continue;
        out_asleep_hdr_before[n] = false;
        out_indices[n++] = i;
    }
    // 3. Asleep / on-disk tabs.
    bool first_asleep = true;
    for (int i = 0; i < count; ++i) {
        if (st->tabs[i].state == HOKKA_TAB_AWAKE) continue;
        out_asleep_hdr_before[n] = first_asleep;
        first_asleep = false;
        out_indices[n++] = i;
    }
    return n;
}

// Computes DIP rects for each sidebar tab row (aligned with `build_sidebar_order`),
// plus the bottom "Yeni sekme" and "Ayarlar" button rects.
static void layout_sidebar(const HokkaWinUi *ui, const HokkaUiState *st,
                           int *out_tabs, bool *out_asleep_hdr, int *out_count,
                           D2D1_RECT_F *out_tab_rects, D2D1_RECT_F *out_new_tab,
                           D2D1_RECT_F *out_settings) {
    int n = build_sidebar_order(st, out_tabs, out_asleep_hdr);
    *out_count = n;

    float H = dip_h(ui);
    float x0 = 8.0f;
    float x1 = kSidebarW - 8.0f;

    *out_settings = D2D1::RectF(x0, H - 8.0f - kTabRowH, x1, H - 8.0f);
    *out_new_tab  = D2D1::RectF(x0, H - 8.0f - kTabRowH * 2.0f - 2.0f,
                                x1, H - 8.0f - kTabRowH - 2.0f);

    // Top padding 4px + "Uyanık" header (10 + 20 + 6 = 36px).
    float y = kTitlebarH + 4.0f + 34.0f;
    bool drew_asleep_hdr = false;
    for (int k = 0; k < n; ++k) {
        if (out_asleep_hdr[k] && !drew_asleep_hdr) {
            // If there were no awake tabs, still leave space for the "Uykuda" header.
            y += 18.0f + 20.0f + 6.0f;
            drew_asleep_hdr = true;
        }
        out_tab_rects[k] = D2D1::RectF(x0, y, x1, y + kTabRowH);
        y += kTabRowH + 2.0f;
    }
}

// Computes the pressure InfoBar DIP rect and its "Bellek paneli" & close buttons.
static void layout_infobar(const HokkaWinUi *ui, const HokkaUiState *st,
                           D2D1_RECT_F *out_bar, D2D1_RECT_F *out_mem_btn,
                           D2D1_RECT_F *out_close_btn) {
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float W = page_right_dip(ui, st);
    D2D1_RECT_F bar = D2D1::RectF(pageX + kInfoMargin, kTitlebarH + kInfoMargin,
                                  W - kInfoMargin, kTitlebarH + kInfoMargin + kInfoBarH);
    if (bar.right < bar.left + 120.0f) bar.right = bar.left + 120.0f;
    *out_bar = bar;

    float cy = (bar.top + bar.bottom) * 0.5f;
    *out_close_btn = D2D1::RectF(bar.right - 8.0f - 32.0f, cy - 16.0f,
                                 bar.right - 8.0f, cy + 16.0f);
    float btn_w = 108.0f;
    *out_mem_btn = D2D1::RectF(out_close_btn->left - 8.0f - btn_w, cy - 16.0f,
                               out_close_btn->left - 8.0f, cy + 16.0f);
}

// Computes the bottom command-bar DIP rect.
static D2D1_RECT_F layout_command_bar(const HokkaWinUi *ui, const HokkaUiState *st) {
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float pageR = page_right_dip(ui, st);
    float pageW = pageR - pageX;
    float maxAvail = pageW - 24.0f;
    if (maxAvail < 80.0f) maxAvail = (pageW > 0.0f) ? pageW : 80.0f;
    float barW = pageW - 40.0f;
    if (barW > kCmdBarMaxW) barW = kCmdBarMaxW;
    if (barW < 240.0f) barW = 240.0f;
    if (barW > maxAvail) barW = maxAvail;
    float x = pageX + (pageW - barW) * 0.5f;
    if (x < pageX + 12.0f) x = pageX + 12.0f;
    if (x + barW > pageR - 12.0f) x = pageR - 12.0f - barW;
    if (x < pageX) x = pageX;
    float H = dip_h(ui);
    return D2D1::RectF(x, H - kCmdBarBottom - kCmdBarH, x + barW, H - kCmdBarBottom);
}

// Builds the dynamic command-bar flyout rows matching `st->command_text`.
static int build_command_rows(const HokkaUiState *st, CmdRow *rows, int cap) {
    int n = 0;
    const wchar_t *q = st->command_text;
    bool has_q = (q[0] != 0);

    // 1. Query/suggestions header.
    if (n < cap) {
        CmdRow &h = rows[n++];
        ZeroMemory(&h, sizeof(h));
        h.kind = CMD_ROW_HEADER;
        wcs_copy(h.title, 256, has_q ? q : L"\u00d6NER\u0130LER");
    }

    // 2. Matching asleep / on-disk tabs to wake.
    int count = st->tab_count < HOKKA_UI_MAX_TABS ? st->tab_count : HOKKA_UI_MAX_TABS;
    int wake_shown = 0;
    for (int i = 0; i < count && n < cap; ++i) {
        if (st->tabs[i].state == HOKKA_TAB_AWAKE) continue;
        if (has_q && !wcs_icontains(st->tabs[i].title, q) &&
            !wcs_icontains(st->tabs[i].host, q)) {
            continue;
        }
        if (!has_q && wake_shown >= 2) break;
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_WAKE_TAB;
        r.icon = CMD_IC_TAB;
        r.tab_index = i;
        wcs_copy(r.title, 256, st->tabs[i].title[0] ? st->tabs[i].title : st->tabs[i].host);
        wcs_copy(r.sub, 256, st->tabs[i].state == HOKKA_TAB_ONDISK
            ? L"Diskte bir sekme \u00b7 \u21a9 ile a\u00e7"
            : L"Uykuda bir sekme \u00b7 \u21a9 ile uyand\u0131r");
        wcs_copy(r.kbd, 32, L"\u21a9");
        wake_shown++;
    }
    // No query and nothing asleep: an "ÖNERİLER" header over no rows is noise.
    if (!has_q && wake_shown == 0 && n > 0) n--;

    // 3. Direct URL navigation and DuckDuckGo search when query is non-empty.
    if (has_q && n < cap) {
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_NAVIGATE;
        r.icon = CMD_IC_LINK;
        r.tab_index = -1;
        wcs_copy(r.title, 256, q);
        wcs_copy(r.sub, 256, L"Adrese git");
    }
    if (has_q && n < cap) {
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_SEARCH;
        r.icon = CMD_IC_SEARCH;
        r.tab_index = -1;
        _snwprintf_s(r.title, 256, _TRUNCATE, L"\u201c%ls\u201d i\u00e7in ara", q);
        wcs_copy(r.sub, 256, L"DuckDuckGo arama motoru");
    }

    // 4. Static browser commands ("KOMUTLAR").
    if (n < cap) {
        CmdRow &h = rows[n++];
        ZeroMemory(&h, sizeof(h));
        h.kind = CMD_ROW_HEADER;
        wcs_copy(h.title, 256, L"KOMUTLAR");
    }
    if (n < cap) {
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_SLEEP_BG;
        r.icon = CMD_IC_MOON;
        r.tab_index = -1;
        wcs_copy(r.title, 256, L"Arka plandaki sekmeleri uyut");
        wcs_copy(r.sub, 256, L"Yaln\u0131z canl\u0131 ba\u011flant\u0131s\u0131 olanlar uyan\u0131k kal\u0131r");
        wcs_copy(r.kbd, 32, L"Ctrl+Shift+S");
    }
    if (n < cap) {
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_AGENT;
        r.icon = CMD_IC_AGENT;
        r.tab_index = -1;
        wcs_copy(r.title, 256, L"Bu sekmeyi bir ajana a\u00e7");
        wcs_copy(r.sub, 256, L"Okuma izni \u00b7 yaln\u0131z bu sekme");
    }
    if (n < cap) {
        CmdRow &r = rows[n++];
        ZeroMemory(&r, sizeof(r));
        r.kind = CMD_ROW_JS_TOGGLE;
        r.icon = CMD_IC_CODE;
        r.tab_index = -1;
        wcs_copy(r.title, 256, st->js_enabled
            ? L"Bu sitede JavaScript\u2019i kapat"
            : L"Bu sitede JavaScript\u2019i a\u00e7");
        wcs_copy(r.sub, 256, L"Sayfa sahneden \u00e7izilmeye devam eder");
    }
    return n;
}

// Computes the upward command-flyout panel rect and per-row rects.
static void layout_command_flyout(const HokkaWinUi *ui, const HokkaUiState *st,
                                  const CmdRow *rows, int row_count,
                                  D2D1_RECT_F *out_panel, D2D1_RECT_F *out_rows) {
    D2D1_RECT_F bar = layout_command_bar(ui, st);
    float total_h = 8.0f; // 4px top + 4px bottom padding
    for (int i = 0; i < row_count; ++i) {
        total_h += (rows[i].kind == CMD_ROW_HEADER) ? 28.0f : 48.0f;
    }
    float bottom = bar.top - 10.0f;
    float top = bottom - total_h;
    if (top < kTitlebarH + 8.0f) top = kTitlebarH + 8.0f;
    *out_panel = D2D1::RectF(bar.left, top, bar.right, bottom);

    float y = top + 4.0f;
    for (int i = 0; i < row_count; ++i) {
        float rh = (rows[i].kind == CMD_ROW_HEADER) ? 28.0f : 48.0f;
        out_rows[i] = D2D1::RectF(bar.left + 4.0f, y, bar.right - 4.0f, y + rh);
        y += rh;
    }
}

// Computes the Memory Flyout DIP rect, visible tab row limit, and Sleep-All button rect.
static void layout_memory_flyout(const HokkaWinUi *ui, const HokkaUiState *st,
                                 D2D1_RECT_F *out_panel, D2D1_RECT_F *out_sleep_btn,
                                 int *out_visible_tabs) {
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float W = dip_w(ui);
    float H = dip_h(ui);
    float fw = kMemFlyoutW;
    if (fw > W - pageX - 24.0f) fw = W - pageX - 24.0f;
    if (fw < 240.0f) fw = 240.0f;

    int count = st->tab_count < HOKKA_UI_MAX_TABS ? st->tab_count : HOKKA_UI_MAX_TABS;
    float row_h = 56.0f;
    float header_h = 46.0f;
    float footer_h = 42.0f;
    float pad = 32.0f;
    float max_panel_h = H - kTitlebarH - 24.0f;
    int max_rows = (int)((max_panel_h - pad - header_h - footer_h) / row_h);
    if (max_rows < 1) max_rows = 1;
    int vis = count < max_rows ? count : max_rows;
    *out_visible_tabs = vis;

    float fh = pad + header_h + (float)vis * row_h + footer_h;
    float right = W - 12.0f;
    float top = kTitlebarH + 8.0f;
    *out_panel = D2D1::RectF(right - fw, top, right, top + fh);
    *out_sleep_btn = D2D1::RectF(right - fw + 16.0f, top + fh - 16.0f - 32.0f,
                                 right - 16.0f, top + fh - 16.0f);
}

// Computes the Context Menu DIP rect and per-entry DIP rects (matching `kCtxItems`).
static void layout_context_menu(const HokkaWinUi *ui, const HokkaUiState *st,
                                D2D1_RECT_F *out_panel, D2D1_RECT_F *out_items) {
    const int n = (int)(sizeof(kCtxItems) / sizeof(kCtxItems[0]));
    float total_h = 8.0f;
    for (int i = 0; i < n; ++i) total_h += kCtxItems[i].sep ? 9.0f : 32.0f;

    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float W = dip_w(ui);
    float H = dip_h(ui);
    float mw = kCtxMenuW;
    if (mw > W - pageX - 16.0f) mw = W - pageX - 16.0f;

    float x = (float)st->context_x / ui->dpi_scale;
    float y = (float)st->context_y / ui->dpi_scale;
    if (x + mw > W - 8.0f) x = W - 8.0f - mw;
    if (x < pageX + 8.0f)  x = pageX + 8.0f;
    if (y + total_h > H - 8.0f) y = H - 8.0f - total_h;
    if (y < kTitlebarH + 8.0f)  y = kTitlebarH + 8.0f;

    *out_panel = D2D1::RectF(x, y, x + mw, y + total_h);
    float ry = y + 4.0f;
    for (int i = 0; i < n; ++i) {
        float ih = kCtxItems[i].sep ? 9.0f : 32.0f;
        out_items[i] = D2D1::RectF(x + 4.0f, ry, x + mw - 4.0f, ry + ih);
        ry += ih;
    }
}

// Computes the Settings Popover DIP rect and interactive control rects.
static void layout_settings_popover(const HokkaWinUi *ui, const HokkaUiState *st,
                                    D2D1_RECT_F *out_panel, D2D1_RECT_F out_theme[3],
                                    D2D1_RECT_F *out_ir, D2D1_RECT_F *out_js,
                                    D2D1_RECT_F *out_dt) {
    // Opens upward from the sidebar's "Ayarlar" button, like a WinUI flyout with
    // Placement=Top, so it never lands on the page's command bar.
    (void)st;
    float H = dip_h(ui);
    float x = 8.0f;
    float h = 216.0f;
    float y = H - 8.0f - kTabRowH - 4.0f - h;
    if (y < kTitlebarH + 8.0f) y = kTitlebarH + 8.0f;
    *out_panel = D2D1::RectF(x, y, x + kSettingsW, y + h);

    // 3 appearance pills in a row: Sistem (-1), Açık (0), Koyu (1).
    float inner_w = kSettingsW - 24.0f;
    float seg_w = (inner_w - 8.0f) / 3.0f;
    float sy = y + 54.0f;
    for (int i = 0; i < 3; ++i) {
        float sx = x + 12.0f + (float)i * (seg_w + 4.0f);
        out_theme[i] = D2D1::RectF(sx, sy, sx + seg_w, sy + 30.0f);
    }
    *out_ir = D2D1::RectF(x + 12.0f, y + 98.0f,  x + kSettingsW - 12.0f, y + 130.0f);
    *out_js = D2D1::RectF(x + 12.0f, y + 136.0f, x + kSettingsW - 12.0f, y + 168.0f);
    *out_dt = D2D1::RectF(x + 12.0f, y + 172.0f, x + kSettingsW - 12.0f, y + 204.0f);
}

// Fills `out` with the DIP rects where chrome floats over the page card: the
// command bar always, plus the open flyout, menu or popover. Each rect is grown
// by the reach of draw_drop_shadow (6 px sides, 12 px below). Returns the count.
static int page_hole_dips(const HokkaWinUi *ui, const HokkaUiState *st, D2D1_RECT_F out[2]) {
    int n = 0;
    if (!(st->devtools_open && st->devtools_mode == HOKKA_DT_WIN_MAX &&
          st->overlay == HOKKA_OVERLAY_NONE)) {
        out[n++] = layout_command_bar(ui, st);
    }

    D2D1_RECT_F panel, a, b[16], th[3], dt_r;
    int vis = 0;
    switch (st->overlay) {
    case HOKKA_OVERLAY_COMMAND: {
        CmdRow rows[16];
        D2D1_RECT_F rr[16];
        layout_command_flyout(ui, st, rows, build_command_rows(st, rows, 16), &panel, rr);
        out[n++] = panel;
        break;
    }
    case HOKKA_OVERLAY_MEMORY:   layout_memory_flyout(ui, st, &panel, &a, &vis);   out[n++] = panel; break;
    case HOKKA_OVERLAY_CONTEXT:  layout_context_menu(ui, st, &panel, b);           out[n++] = panel; break;
    case HOKKA_OVERLAY_SETTINGS: layout_settings_popover(ui, st, &panel, th, &a, &b[0], &dt_r); out[n++] = panel; break;
    default: break;
    }
    for (int i = 0; i < n; ++i) {
        out[i].left -= 6.0f; out[i].right += 6.0f; out[i].bottom += 12.0f;
    }
    return n;
}

// Hit-tests a DIP coordinate (dx, dy) against the active overlay and chrome.
// Returns the hover target and optional index (tab index, menu row, theme option).
static UiHoverKind hit_test_ui(const HokkaWinUi *ui, const HokkaUiState *st,
                               float dx, float dy, int *out_idx) {
    *out_idx = -1;

    // 1. Caption buttons, DevTools button & memory chip sit in the titlebar above overlays.
    //    DWM-drawn buttons never reach the client, so only ours are tested.
    for (int i = 0; i < 3 && ui->sys_caption_w <= 0.0f; ++i) {
        if (pt_in_rect(dx, dy, layout_caption_btn(ui, i))) {
            return i == 0 ? HOV_BTN_MIN : (i == 1 ? HOV_BTN_MAX : HOV_BTN_CLOSE);
        }
    }
    if (pt_in_rect(dx, dy, layout_memory_chip(ui, st))) return HOV_MEM_CHIP;
    if (pt_in_rect(dx, dy, layout_devtools_btn(ui, st))) return HOV_DEVTOOLS_BTN;

    // 2. Active modal/popover overlays intercept hits before page/sidebar.
    if (st->overlay == HOKKA_OVERLAY_MEMORY) {
        D2D1_RECT_F panel, sleep_btn;
        int vis = 0;
        layout_memory_flyout(ui, st, &panel, &sleep_btn, &vis);
        if (pt_in_rect(dx, dy, sleep_btn)) return HOV_MEM_SLEEP_ALL;
        if (pt_in_rect(dx, dy, panel)) return HOV_NONE;
    } else if (st->overlay == HOKKA_OVERLAY_CONTEXT) {
        D2D1_RECT_F panel, items[16];
        layout_context_menu(ui, st, &panel, items);
        int n = (int)(sizeof(kCtxItems) / sizeof(kCtxItems[0]));
        for (int i = 0; i < n; ++i) {
            if (!kCtxItems[i].sep && pt_in_rect(dx, dy, items[i])) {
                *out_idx = i;
                return HOV_CTX_ROW;
            }
        }
        if (pt_in_rect(dx, dy, panel)) return HOV_NONE;
    } else if (st->overlay == HOKKA_OVERLAY_SETTINGS) {
        D2D1_RECT_F panel, th[3], ir, js, dt_r;
        layout_settings_popover(ui, st, &panel, th, &ir, &js, &dt_r);
        for (int i = 0; i < 3; ++i) {
            if (pt_in_rect(dx, dy, th[i])) { *out_idx = i; return HOV_SET_THEME; }
        }
        if (pt_in_rect(dx, dy, ir))   return HOV_SET_IR;
        if (pt_in_rect(dx, dy, js))   return HOV_SET_JS;
        if (pt_in_rect(dx, dy, dt_r)) return HOV_SET_DEVTOOLS;
        if (pt_in_rect(dx, dy, panel)) return HOV_NONE;
    } else if (st->overlay == HOKKA_OVERLAY_COMMAND) {
        CmdRow rows[16];
        int rcount = build_command_rows(st, rows, 16);
        D2D1_RECT_F panel, rrects[16];
        layout_command_flyout(ui, st, rows, rcount, &panel, rrects);
        for (int i = 0; i < rcount; ++i) {
            if (rows[i].kind != CMD_ROW_HEADER && pt_in_rect(dx, dy, rrects[i])) {
                *out_idx = i;
                return HOV_CMD_ROW;
            }
        }
        if (pt_in_rect(dx, dy, panel)) return HOV_NONE;
    } else if (st->overlay == HOKKA_OVERLAY_PRESSURE) {
        D2D1_RECT_F bar, mem_btn, close_btn;
        layout_infobar(ui, st, &bar, &mem_btn, &close_btn);
        if (pt_in_rect(dx, dy, mem_btn))   return HOV_INFO_MEM;
        if (pt_in_rect(dx, dy, close_btn)) return HOV_INFO_CLOSE;
    }

    // 3. Always-present bottom command bar (hidden when DevTools is Tam ekran).
    if (!(st->devtools_open && st->devtools_mode == HOKKA_DT_WIN_MAX) &&
        pt_in_rect(dx, dy, layout_command_bar(ui, st))) {
        return HOV_CMD_BAR;
    }

    // 4. Sidebar tabs and bottom buttons.
    if (st->sidebar_visible && dx < kSidebarW && dy >= kTitlebarH) {
        int order[HOKKA_UI_MAX_TABS];
        bool asleep_hdr[HOKKA_UI_MAX_TABS];
        int count = 0;
        D2D1_RECT_F trects[HOKKA_UI_MAX_TABS], new_btn, set_btn;
        layout_sidebar(ui, st, order, asleep_hdr, &count, trects, &new_btn, &set_btn);
        if (pt_in_rect(dx, dy, new_btn)) return HOV_NEW_TAB;
        if (pt_in_rect(dx, dy, set_btn)) return HOV_SETTINGS;
        if (dy < new_btn.top - 4.0f) {
            for (int k = 0; k < count; ++k) {
                if (pt_in_rect(dx, dy, trects[k])) {
                    *out_idx = order[k];
                    return HOV_TAB;
                }
            }
        }
    }
    return HOV_NONE;
}

// Helper to draw UTF-16 text inside `r` with optional alignment and ellipsis trim.
static void draw_text_rect(ID2D1RenderTarget *rt, IDWriteFactory *dw, ID2D1SolidColorBrush *br,
                           IDWriteTextFormat *fmt, D2D1_COLOR_F col, D2D1_RECT_F r,
                           const wchar_t *s, DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
                           bool ellipsis = false) {
    if (!s || !s[0] || r.right <= r.left || r.bottom <= r.top) return;
    br->SetColor(col);
    fmt->SetTextAlignment(align);
    IDWriteTextLayout *layout = nullptr;
    if (FAILED(dw->CreateTextLayout(s, (UINT32)wcslen(s), fmt,
                                    r.right - r.left, r.bottom - r.top, &layout))) {
        return;
    }
    if (ellipsis) {
        IDWriteInlineObject *trim = nullptr;
        if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(fmt, &trim)) && trim) {
            DWRITE_TRIMMING tr = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            layout->SetTrimming(&tr, trim);
            trim->Release();
        }
    }
    rt->DrawTextLayout(D2D1::Point2F(r.left, r.top), layout, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    layout->Release();
}

// Draws a soft drop shadow under floating acrylic surfaces.
static void draw_drop_shadow(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                             D2D1_RECT_F r, float radius, bool dark) {
    float base_a = dark ? 0.34f : 0.14f;
    for (int pass = 3; pass >= 1; --pass) {
        float expand = (float)pass * 2.0f;
        float dy = (float)pass * 2.0f;
        br->SetColor(D2D1::ColorF(0, 0, 0, base_a * (0.25f / (float)pass)));
        D2D1_RECT_F sr = D2D1::RectF(r.left - expand, r.top + dy - expand * 0.5f,
                                      r.right + expand, r.bottom + dy + expand);
        rt->FillRoundedRectangle(D2D1::RoundedRect(sr, radius + expand, radius + expand), br);
    }
}

// Draws the 16x16 vector Hokka mark (favicon.svg paths) at (x, y).
static void draw_hokka_mark(HokkaWinUi *ui, ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                            const HokkaTheme &t, float x, float y) {
    D2D1_MATRIX_3X2_F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(0.25f, 0.25f) *
                     D2D1::Matrix3x2F::Translation(x, y) * prev);
    br->SetColor(t.ink);
    if (ui->mark_ring) rt->FillGeometry(ui->mark_ring, br);
    br->SetColor(t.taze);
    if (ui->mark_quill) rt->FillGeometry(ui->mark_quill, br);
    rt->SetTransform(prev);
}

// Draws the Minimize (0), Maximize/Restore (1) or Close (2) glyph centered in `box`.
// Uses the system icon font (ChromeMinimize/Maximize/Restore/Close), which is
// hinted for 10 px and stays crisp at fractional DPI; hand-drawn 1 px lines at
// 125-150% scale land on half pixels and blur. Falls back to vectors if absent.
static void draw_caption_glyph(HokkaWinUi *ui, ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                               D2D1_COLOR_F col, D2D1_RECT_F box, int kind, bool maximized) {
    br->SetColor(col);
    if (ui->fmt_caption) {
        const wchar_t glyph = kind == 0 ? L'\uE921' : kind == 2 ? L'\uE8BB'
                            : (maximized ? L'\uE923' : L'\uE922');
        rt->DrawText(&glyph, 1, ui->fmt_caption, box, br);
        return;
    }
    float cx = (box.left + box.right) * 0.5f;
    float cy = (box.top + box.bottom) * 0.5f;
    if (kind == 0) {
        rt->DrawLine(D2D1::Point2F(cx - 5.0f, cy), D2D1::Point2F(cx + 5.0f, cy), br, 1.0f);
    } else if (kind == 1) {
        if (maximized) {
            rt->DrawRectangle(D2D1::RectF(cx - 4.5f, cy - 2.5f, cx + 2.5f, cy + 4.5f), br, 1.0f);
            rt->DrawLine(D2D1::Point2F(cx - 2.5f, cy - 4.5f), D2D1::Point2F(cx + 4.5f, cy - 4.5f), br, 1.0f);
            rt->DrawLine(D2D1::Point2F(cx + 4.5f, cy - 4.5f), D2D1::Point2F(cx + 4.5f, cy + 2.5f), br, 1.0f);
        } else {
            rt->DrawRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), 1.5f, 1.5f),
                br, 1.0f);
        }
    } else {
        rt->DrawLine(D2D1::Point2F(cx - 4.5f, cy - 4.5f), D2D1::Point2F(cx + 4.5f, cy + 4.5f), br, 1.0f);
        rt->DrawLine(D2D1::Point2F(cx + 4.5f, cy - 4.5f), D2D1::Point2F(cx - 4.5f, cy + 4.5f), br, 1.0f);
    }
}

// Draws icon `kind` with its top-left at (x, y), `size` DIPs square, in the
// 1.2-unit round stroke of WinMain.dc.html.
static void draw_icon(HokkaWinUi *ui, ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                      D2D1_COLOR_F col, float x, float y, IconKind kind, float size = 16.0f) {
    if (kind < 0 || kind >= IC_COUNT || !ui->icons[kind]) return;
    float s = size / 16.0f;
    D2D1_MATRIX_3X2_F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Scale(s, s) * D2D1::Matrix3x2F::Translation(x, y) * prev);
    br->SetColor(col);
    rt->DrawGeometry(ui->icons[kind], br, 1.2f, ui->round_stroke);
    rt->SetTransform(prev);
}

// Draws the 48px titlebar: Hokka mark, title, interactive memory chip, and 3 caption buttons.
static void draw_titlebar(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                          ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    // 1. Left brand mark + label.
    draw_hokka_mark(ui, rt, br, t, 16.0f, 16.0f);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.ink,
                   D2D1::RectF(44.0f, 0.0f, 140.0f, kTitlebarH), L"Hokka");

    // 2. Titlebar DevTools toggle button (left of Memory Chip).
    {
        D2D1_RECT_F db = layout_devtools_btn(ui, st);
        D2D1_COLOR_F db_bg = st->devtools_open ? t.row_on
            : (ui->hover_kind == HOV_DEVTOOLS_BTN ? hover_col(ui, t.row_hover) : t.btn);
        br->SetColor(db_bg);
        rt->FillRoundedRectangle(D2D1::RoundedRect(db, 4.0f, 4.0f), br);
        br->SetColor(st->devtools_open ? t.taze : t.line);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(db, 4.0f, 4.0f), br, 1.0f);
        draw_icon(ui, rt, br, st->devtools_open ? t.taze : t.ink,
                  db.left + 8.0f, db.top + 7.0f, CMD_IC_CODE, 15.0f);
        if (db.right - db.left > 48.0f) {
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12,
                           st->devtools_open ? t.taze : t.ink,
                           D2D1::RectF(db.left + 28.0f, db.top, db.right - 8.0f, db.bottom),
                           L"Geli\u015ftirici");
        }
    }

    // 3. Interactive Memory Chip: "Bellek" · 44x4 bar · "X MB" (Consolas).
    D2D1_RECT_F chip = layout_memory_chip(ui, st);
    D2D1_COLOR_F chip_bg = (st->overlay == HOKKA_OVERLAY_MEMORY || ui->hover_kind == HOV_MEM_CHIP)
        ? t.row_on : t.btn;
    br->SetColor(chip_bg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(chip, 4.0f, 4.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(chip, 4.0f, 4.0f), br, 1.0f);

    wchar_t mb_buf[32];
    hokka_win_format_mb(st->used_bytes, mb_buf, 32);
    float lbl_w = measure_text_w(ui->dw_factory, ui->fmt_12, L"Bellek");
    float x = chip.left + 12.0f;
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.ink,
                   D2D1::RectF(x, chip.top, x + lbl_w + 2.0f, chip.bottom), L"Bellek");
    x += lbl_w + 8.0f;

    uint64_t budget = st->budget_bytes ? st->budget_bytes : (1024ULL * 1024ULL * 1024ULL);
    float ratio = clampf((float)((double)st->used_bytes / (double)budget), 0.0f, 1.0f);
    float fill_w = ratio * 44.0f;
    if (fill_w < 2.0f) fill_w = 2.0f;
    D2D1_RECT_F track_r = D2D1::RectF(x, 22.0f, x + 44.0f, 26.0f);
    D2D1_RECT_F fill_r  = D2D1::RectF(x, 22.0f, x + fill_w, 26.0f);
    br->SetColor(t.track);
    rt->FillRoundedRectangle(D2D1::RoundedRect(track_r, 2.0f, 2.0f), br);
    br->SetColor(t.taze);
    rt->FillRoundedRectangle(D2D1::RoundedRect(fill_r, 2.0f, 2.0f), br);
    x += 44.0f + 8.0f;

    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12_mono, t.soft,
                   D2D1::RectF(x, chip.top, chip.right - 10.0f, chip.bottom), mb_buf);

    // 3. Caption buttons: Windows draws them on a live window; draw stand-ins
    //    (Close hovers #C42B1C) only where there are none, e.g. PNG export.
    if (ui->sys_caption_w > 0.0f) return;
    UiHoverKind hovs[3] = { HOV_BTN_MIN, HOV_BTN_MAX, HOV_BTN_CLOSE };
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F b = layout_caption_btn(ui, i);
        bool hovered = (ui->hover_kind == hovs[i]);
        D2D1_COLOR_F glyph_col = t.ink;
        if (hovered) {
            br->SetColor(i == 2 ? t.close_hover : t.row_hover);
            rt->FillRectangle(b, br);
            if (i == 2) glyph_col = D2D1::ColorF(1, 1, 1, 1);
        }
        draw_caption_glyph(ui, rt, br, glyph_col, b, i, st->maximized);
    }
}

// Opens a flyout's pop: everything drawn until pop_end() fades in and slides
// from `dy` DIPs away. Returns the layer to pass to pop_end (NULL = at rest).
static ID2D1Layer *pop_begin(HokkaWinUi *ui, ID2D1RenderTarget *rt, float dy,
                             D2D1_MATRIX_3X2_F *saved) {
    float p = anim_progress(ui, ui->pop_start, kPopMs);
    ID2D1Layer *layer = nullptr;
    if (p >= 1.0f || FAILED(rt->CreateLayer(&layer)) || !layer) return nullptr;
    rt->GetTransform(saved);
    rt->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, dy * (1.0f - p)) *
                     *D2D1::Matrix3x2F::ReinterpretBaseType(saved));
    rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr,
                                        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                        D2D1::IdentityMatrix(), p),
                  layer);
    return layer;
}

// Closes a pop_begin(): restores the transform and composites the layer.
static void pop_end(ID2D1RenderTarget *rt, ID2D1Layer *layer, const D2D1_MATRIX_3X2_F *saved) {
    if (!layer) return;
    rt->PopLayer();
    rt->SetTransform(saved);
    layer->Release();
}

// Vertical DIP offset at which tab `idx` is drawn now while its row eases
// toward `target_top` (wake / sleep reorders). Hit-testing keeps the final
// rects; only the picture glides. First sight of a row does not animate.
static float row_offset(HokkaWinUi *ui, int idx, float target_top) {
    auto &r = ui->rows[idx];
    if (!r.init || ui->motion_off) {
        r.init = true;
        r.from = r.to = target_top;
        return 0.0f;
    }
    float cur = r.from + (r.to - r.from) * anim_progress(ui, r.start, kMoveMs);
    if (target_top != r.to) {   // retarget from where the row is right now
        r.from = cur;
        r.to = target_top;
        r.start = ui->frame_ms;
        ui->animating = true;
    }
    return cur - target_top;
}

// Draws the 272px sidebar ("Uyanık", "Uykuda", tab rows, "+ Yeni sekme", "Ayarlar").
static void draw_sidebar(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                         ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    if (!st->sidebar_visible) return;

    int order[HOKKA_UI_MAX_TABS];
    bool asleep_hdr[HOKKA_UI_MAX_TABS];
    int count = 0;
    D2D1_RECT_F trects[HOKKA_UI_MAX_TABS], new_btn, set_btn;
    layout_sidebar(ui, st, order, asleep_hdr, &count, trects, &new_btn, &set_btn);

    // Clip tab rows so a long list never paints over the pinned bottom buttons.
    rt->PushAxisAlignedClip(D2D1::RectF(0.0f, kTitlebarH, kSidebarW, new_btn.top - 4.0f),
                            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // "Uyanık" group header.
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                   D2D1::RectF(20.0f, kTitlebarH + 14.0f, kSidebarW - 12.0f, kTitlebarH + 34.0f),
                   L"Uyan\u0131k");

    bool drew_asleep = false;
    for (int k = 0; k < count; ++k) {
        int idx = order[k];
        const HokkaUiTabInfo &tab = st->tabs[idx];
        D2D1_RECT_F r = trects[k];

        if (asleep_hdr[k] && !drew_asleep) {
            drew_asleep = true;
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                           D2D1::RectF(20.0f, r.top - 26.0f, kSidebarW - 12.0f, r.top - 6.0f),
                           L"Uykuda");
        }
        // The group header sits still; the row glides to its new place.
        float off = row_offset(ui, idx, r.top);
        r.top += off;
        r.bottom += off;

        bool active  = (idx == st->active_tab);
        bool hovered = (ui->hover_kind == HOV_TAB && ui->hover_idx == idx);
        if (active || hovered) {
            br->SetColor(active ? t.row_on : hover_col(ui, t.row_hover));
            rt->FillRoundedRectangle(D2D1::RoundedRect(r, 4.0f, 4.0f), br);
        }
        if (active) {
            br->SetColor(t.taze);
            rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(r.left, r.top + 10.0f, r.left + 3.0f, r.top + 26.0f),
                                  1.5f, 1.5f),
                br);
        }

        wchar_t mb_buf[32];
        if (tab.state == HOKKA_TAB_ONDISK) {
            wcs_copy(mb_buf, 32, L"diskte");
        } else {
            _snwprintf_s(mb_buf, 32, _TRUNCATE, L"%u MB", (unsigned)tab.mb);
        }
        float mb_w = measure_text_w(ui->dw_factory, ui->fmt_12, mb_buf);

        D2D1_COLOR_F title_col = active ? (t.high_contrast ? t.on_taze : t.ink)
            : (tab.state == HOKKA_TAB_AWAKE ? t.ink : t.soft);
        IDWriteTextFormat *title_fmt = (tab.state == HOKKA_TAB_ONDISK) ? ui->fmt_14_italic : ui->fmt_14;
        const wchar_t *label = tab.title[0] ? tab.title : (tab.host[0] ? tab.host : L"Yeni sekme");

        draw_text_rect(rt, ui->dw_factory, br, title_fmt, title_col,
                       D2D1::RectF(r.left + 16.0f, r.top, r.right - mb_w - 20.0f, r.bottom),
                       label, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, active && t.high_contrast ? t.on_taze : t.soft,
                       D2D1::RectF(r.right - mb_w - 14.0f, r.top, r.right - 12.0f, r.bottom),
                       mb_buf, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    rt->PopAxisAlignedClip();

    // Bottom "+ Yeni sekme" and "Ayarlar" buttons.
    if (ui->hover_kind == HOV_NEW_TAB) {
        br->SetColor(hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(new_btn, 4.0f, 4.0f), br);
    }
    draw_icon(ui, rt, br, t.ink, new_btn.left + 16.0f, new_btn.top + 10.0f, IC_PLUS);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(new_btn.left + 44.0f, new_btn.top, new_btn.right - 12.0f, new_btn.bottom),
                   L"Yeni sekme");

    if (ui->hover_kind == HOV_SETTINGS || st->overlay == HOKKA_OVERLAY_SETTINGS) {
        br->SetColor(st->overlay == HOKKA_OVERLAY_SETTINGS ? t.row_on : hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(set_btn, 4.0f, 4.0f), br);
    }
    draw_icon(ui, rt, br, t.ink, set_btn.left + 16.0f, set_btn.top + 10.0f, IC_GEAR);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(set_btn.left + 44.0f, set_btn.top, set_btn.right - 12.0f, set_btn.bottom),
                   L"Ayarlar");
}

// Draws the 8px top-left rounded border of the page card over `t.page`.
static void draw_page_card_border(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                                  ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float W = dip_w(ui), H = dip_h(ui);
    float r = kCardRadius;

    br->SetColor(t.line);
    rt->DrawLine(D2D1::Point2F(pageX + r, kTitlebarH + 0.5f),
                 D2D1::Point2F(W, kTitlebarH + 0.5f), br, 1.0f);
    rt->DrawLine(D2D1::Point2F(pageX + 0.5f, kTitlebarH + r),
                 D2D1::Point2F(pageX + 0.5f, H), br, 1.0f);

    ID2D1PathGeometry *arc = nullptr;
    ID2D1GeometrySink *sink = nullptr;
    if (SUCCEEDED(ui->d2d_factory->CreatePathGeometry(&arc)) && SUCCEEDED(arc->Open(&sink))) {
        sink->BeginFigure(D2D1::Point2F(pageX + 0.5f, kTitlebarH + r), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddArc(D2D1::ArcSegment(D2D1::Point2F(pageX + r, kTitlebarH + 0.5f),
                                      D2D1::SizeF(r - 0.5f, r - 0.5f), 0.0f,
                                      D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(sink->Close())) rt->DrawGeometry(arc, br, 1.0f);
        sink->Release();
        arc->Release();
    } else if (arc) {
        arc->Release();
    }
}

// Draws the memory-pressure Warning InfoBar at the top of the page card.
static void draw_pressure_infobar(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                                  ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    D2D1_RECT_F bar, mem_btn, close_btn;
    layout_infobar(ui, st, &bar, &mem_btn, &close_btn);

    br->SetColor(t.warn_bg);
    rt->FillRoundedRectangle(D2D1::RoundedRect(bar, 4.0f, 4.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(bar, 4.0f, 4.0f), br, 1.0f);

    float cy = (bar.top + bar.bottom) * 0.5f;
    float ix = bar.left + 16.0f + 8.0f;
    br->SetColor(t.warn_icon);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, cy), 7.5f, 7.5f), br);
    br->SetColor(D2D1::ColorF(1, 1, 1, 1));
    rt->DrawLine(D2D1::Point2F(ix, cy - 3.8f), D2D1::Point2F(ix, cy + 0.8f), br, 1.6f);
    rt->DrawLine(D2D1::Point2F(ix, cy + 2.8f), D2D1::Point2F(ix, cy + 3.7f), br, 1.6f);

    const wchar_t *head = L"Bellek b\u00fct\u00e7esinin %70\u2019i doldu.";
    float head_w = measure_text_w(ui->dw_factory, ui->fmt_14_semi, head);
    float tx = bar.left + 44.0f;
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                   D2D1::RectF(tx, bar.top, tx + head_w + 4.0f, bar.bottom), head);

    wchar_t summary[192];
    if (st->recovered_tabs > 0 || st->recovered_bytes > 0) {
        wchar_t rec_mb[32];
        hokka_win_format_mb(st->recovered_bytes, rec_mb, 32);
        _snwprintf_s(summary, 192, _TRUNCATE,
                     L"%d arka plan sekmesi uyutuldu, %ls geri kazan\u0131ld\u0131.",
                     st->recovered_tabs, rec_mb);
    } else {
        wcs_copy(summary, 192, L"Arka plan sekmeleri bellek b\u00fct\u00e7esini korumak i\u00e7in uyutuluyor.");
    }
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(tx + head_w + 12.0f, bar.top, mem_btn.left - 12.0f, bar.bottom),
                   summary, DWRITE_TEXT_ALIGNMENT_LEADING, true);

    br->SetColor(ui->hover_kind == HOV_INFO_MEM ? t.row_on : t.btn);
    rt->FillRoundedRectangle(D2D1::RoundedRect(mem_btn, 4.0f, 4.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(mem_btn, 4.0f, 4.0f), br, 1.0f);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink, mem_btn,
                   L"Bellek paneli", DWRITE_TEXT_ALIGNMENT_CENTER);

    if (ui->hover_kind == HOV_INFO_CLOSE) {
        br->SetColor(hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(close_btn, 4.0f, 4.0f), br);
    }
    draw_caption_glyph(ui, rt, br, t.ink, close_btn, 2, false);
}

// Draws the bottom-center 580x40 Acrylic command bar and (if open) upward results flyout.
static void draw_command_overlay(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                                 ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    bool open = (st->overlay == HOKKA_OVERLAY_COMMAND);

    if (open) {
        CmdRow rows[16];
        int rcount = build_command_rows(st, rows, 16);
        D2D1_RECT_F panel, rrects[16];
        layout_command_flyout(ui, st, rows, rcount, &panel, rrects);

        D2D1_MATRIX_3X2_F saved;
        ID2D1Layer *pop = pop_begin(ui, rt, 8.0f, &saved);   // rises from the bar
        draw_drop_shadow(rt, br, panel, 8.0f, t.dark);
        br->SetColor(t.acrylic);
        rt->FillRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br);
        br->SetColor(t.line);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br, 1.0f);

        // Hover wins over the keyboard cursor so only one row is ever highlighted.
        bool hovering = (ui->hover_kind == HOV_CMD_ROW);
        int sel_ordinal = 0;
        for (int i = 0; i < rcount; ++i) {
            D2D1_RECT_F rr = rrects[i];
            if (rows[i].kind == CMD_ROW_HEADER) {
                draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12_semi, t.soft,
                               D2D1::RectF(rr.left + 12.0f, rr.top + 4.0f, rr.right - 12.0f, rr.bottom),
                               rows[i].title);
                continue;
            }
            bool selected = hovering ? (ui->hover_idx == i) : (sel_ordinal == ui->cmd_sel);
            sel_ordinal++;

            if (selected) {
                br->SetColor(t.row_on);
                rt->FillRoundedRectangle(D2D1::RoundedRect(rr, 4.0f, 4.0f), br);
                br->SetColor(t.taze);
                float mid = (rr.top + rr.bottom) * 0.5f;
                rt->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(rr.left, mid - 8.0f, rr.left + 3.0f, mid + 8.0f),
                                      1.5f, 1.5f),
                    br);
            }
            draw_icon(ui, rt, br, selected ? t.taze : t.soft,
                            rr.left + 16.0f, (rr.top + rr.bottom) * 0.5f - 8.0f, rows[i].icon);

            float kbd_w = rows[i].kbd[0] ? measure_text_w(ui->dw_factory, ui->fmt_12, rows[i].kbd) + 12.0f : 0.0f;
            float text_x = rr.left + 44.0f;
            float text_r = rr.right - 12.0f - kbd_w;
            D2D1_COLOR_F fg = selected && t.high_contrast ? t.on_taze : t.ink;
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, fg,
                           D2D1::RectF(text_x, rr.top + 4.0f, text_r, rr.top + 24.0f),
                           rows[i].title, DWRITE_TEXT_ALIGNMENT_LEADING, true);
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                           D2D1::RectF(text_x, rr.top + 24.0f, text_r, rr.bottom - 4.0f),
                           rows[i].sub, DWRITE_TEXT_ALIGNMENT_LEADING, true);
            if (rows[i].kbd[0]) {
                draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                               D2D1::RectF(text_r, rr.top, rr.right - 12.0f, rr.bottom),
                               rows[i].kbd, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
        }
        pop_end(rt, pop, &saved);
    }

    // Bottom command bar itself.
    D2D1_RECT_F bar = layout_command_bar(ui, st);
    draw_drop_shadow(rt, br, bar, 6.0f, t.dark);
    br->SetColor(t.acrylic);
    rt->FillRoundedRectangle(D2D1::RoundedRect(bar, 6.0f, 6.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(bar, 6.0f, 6.0f), br, 1.0f);
    if (open) {
        br->SetColor(t.taze);
        rt->DrawLine(D2D1::Point2F(bar.left + 3.0f, bar.bottom - 1.0f),
                     D2D1::Point2F(bar.right - 3.0f, bar.bottom - 1.0f), br, 2.0f);
    }

    draw_icon(ui, rt, br, t.soft, bar.left + 12.0f, bar.top + 13.0f, IC_LOCK, 14.0f);

    float kbd_w = measure_text_w(ui->dw_factory, ui->fmt_12, L"Ctrl+L") + 14.0f;
    D2D1_RECT_F kbd_r = D2D1::RectF(bar.right - 12.0f - kbd_w, bar.top + 9.0f,
                                    bar.right - 12.0f, bar.bottom - 9.0f);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(kbd_r, 4.0f, 4.0f), br, 1.0f);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft, kbd_r,
                   L"Ctrl+L", DWRITE_TEXT_ALIGNMENT_CENTER);

    float tx = bar.left + 36.0f;
    float tr = kbd_r.left - 10.0f;
    if (open) {
        if (st->command_text[0]) {
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                           D2D1::RectF(tx, bar.top, tr, bar.bottom), st->command_text,
                           DWRITE_TEXT_ALIGNMENT_LEADING, true);
            float tw = measure_text_w(ui->dw_factory, ui->fmt_14, st->command_text);
            float cx = tx + tw + 1.0f;
            if (cx > tr - 2.0f) cx = tr - 2.0f;
            br->SetColor(t.taze);
            rt->DrawLine(D2D1::Point2F(cx, bar.top + 10.0f), D2D1::Point2F(cx, bar.bottom - 10.0f), br, 1.5f);
        } else {
            br->SetColor(t.taze);
            rt->DrawLine(D2D1::Point2F(tx, bar.top + 10.0f), D2D1::Point2F(tx, bar.bottom - 10.0f), br, 1.5f);
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.soft,
                           D2D1::RectF(tx + 4.0f, bar.top, tr, bar.bottom),
                           L"Adres yaz\u0131n veya aray\u0131n...");
        }
    } else if (st->active_tab >= 0 && st->active_tab < st->tab_count) {
        const HokkaUiTabInfo &cur = st->tabs[st->active_tab];
        float hw = measure_text_w(ui->dw_factory, ui->fmt_14_semi, cur.host);
        if (hw > (tr - tx) * 0.6f) hw = (tr - tx) * 0.6f;
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                       D2D1::RectF(tx, bar.top, tx + hw + 4.0f, bar.bottom), cur.host,
                       DWRITE_TEXT_ALIGNMENT_LEADING, true);
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.soft,
                       D2D1::RectF(tx + hw + 6.0f, bar.top, tr, bar.bottom), cur.path,
                       DWRITE_TEXT_ALIGNMENT_LEADING, true);
    }
}

// Draws the 380px top-right Memory Flyout with per-tab bars and "Sleep background" button.
static void draw_memory_flyout(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                               ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    D2D1_RECT_F panel, sleep_btn;
    int vis = 0;
    layout_memory_flyout(ui, st, &panel, &sleep_btn, &vis);

    draw_drop_shadow(rt, br, panel, 8.0f, t.dark);
    br->SetColor(t.acrylic);
    rt->FillRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br, 1.0f);

    float x0 = panel.left + 16.0f;
    float x1 = panel.right - 16.0f;
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                   D2D1::RectF(x0, panel.top + 14.0f, x1, panel.top + 34.0f), L"Bellek");

    uint64_t budget = st->budget_bytes ? st->budget_bytes : (1024ULL * 1024ULL * 1024ULL);
    wchar_t used_s[32], bud_s[32], sub_s[96];
    hokka_win_format_mb(st->used_bytes, used_s, 32);
    hokka_win_format_mb(budget, bud_s, 32);
    _snwprintf_s(sub_s, 96, _TRUNCATE, L"%ls kullan\u0131l\u0131yor \u00b7 b\u00fct\u00e7e %ls", used_s, bud_s);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                   D2D1::RectF(x0, panel.top + 34.0f, x1, panel.top + 52.0f), sub_s);

    uint32_t max_mb = 160;
    for (int i = 0; i < vis; ++i) {
        if (st->tabs[i].mb > max_mb) max_mb = st->tabs[i].mb;
    }

    float y = panel.top + 62.0f;
    for (int i = 0; i < vis; ++i) {
        const HokkaUiTabInfo &tab = st->tabs[i];
        br->SetColor(t.line);
        rt->DrawLine(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y), br, 1.0f);

        wchar_t mb_buf[32];
        if (tab.state == HOKKA_TAB_ONDISK) wcs_copy(mb_buf, 32, L"diskte");
        else _snwprintf_s(mb_buf, 32, _TRUNCATE, L"%u MB", (unsigned)tab.mb);
        float mb_w = measure_text_w(ui->dw_factory, ui->fmt_12, mb_buf);

        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                       D2D1::RectF(x0, y + 6.0f, x1 - mb_w - 10.0f, y + 26.0f),
                       tab.title[0] ? tab.title : tab.host, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                       D2D1::RectF(x1 - mb_w - 6.0f, y + 6.0f, x1, y + 26.0f),
                       mb_buf, DWRITE_TEXT_ALIGNMENT_TRAILING);

        float pct = clampf((float)tab.mb / (float)max_mb, 0.0f, 1.0f);
        D2D1_RECT_F tr = D2D1::RectF(x0, y + 28.0f, x1, y + 32.0f);
        br->SetColor(t.track);
        rt->FillRoundedRectangle(D2D1::RoundedRect(tr, 2.0f, 2.0f), br);
        if (tab.state != HOKKA_TAB_ONDISK && pct > 0.0f) {
            float fw = (x1 - x0) * pct;
            if (fw < 3.0f) fw = 3.0f;
            br->SetColor(i == st->active_tab ? t.taze : t.ink);
            rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0, tr.top, x0 + fw, tr.bottom), 2.0f, 2.0f), br);
        }

        const wchar_t *why = nullptr;
        if (i == st->active_tab)              why = L"\u00d6n\u00fcnde \u00b7 uyan\u0131k";
        else if (tab.state == HOKKA_TAB_AWAKE) why = tab.live ? L"Canl\u0131 ba\u011flant\u0131 \u00b7 uyan\u0131k tutuluyor" : L"Uyan\u0131k";
        else if (tab.reason[0])                why = tab.reason;
        else if (tab.state == HOKKA_TAB_ASLEEP) why = L"Uyutuldu \u00b7 ba\u015fka sekmeye ge\u00e7tin";
        else                                   why = L"Diske al\u0131nd\u0131 \u00b7 uzun s\u00fcredir bak\u0131lmad\u0131";

        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                       D2D1::RectF(x0, y + 36.0f, x1, y + 52.0f), why, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        y += 56.0f;
    }

    br->SetColor(t.taze);
    rt->FillRoundedRectangle(D2D1::RoundedRect(sleep_btn, 4.0f, 4.0f), br);
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.on_taze, sleep_btn,
                   L"Arka plandakileri \u015fimdi uyut", DWRITE_TEXT_ALIGNMENT_CENTER);
}

// Draws the 340px Windows 11 MenuFlyout context menu.
static void draw_context_menu(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                              ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    D2D1_RECT_F panel, items[16];
    layout_context_menu(ui, st, &panel, items);

    draw_drop_shadow(rt, br, panel, 8.0f, t.dark);
    br->SetColor(t.acrylic);
    rt->FillRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br, 1.0f);

    const int n = (int)(sizeof(kCtxItems) / sizeof(kCtxItems[0]));
    for (int i = 0; i < n; ++i) {
        D2D1_RECT_F rr = items[i];
        if (kCtxItems[i].sep) {
            float mid = (rr.top + rr.bottom) * 0.5f;
            br->SetColor(t.line);
            rt->DrawLine(D2D1::Point2F(panel.left + 4.0f, mid), D2D1::Point2F(panel.right - 4.0f, mid), br, 1.0f);
            continue;
        }
        bool on = (ui->hover_kind == HOV_CTX_ROW && ui->hover_idx == i) ||
                  (ui->hover_kind != HOV_CTX_ROW && ui->ctx_sel == i);
        if (on) {
            br->SetColor(t.row_on);
            rt->FillRoundedRectangle(D2D1::RoundedRect(rr, 4.0f, 4.0f), br);
            br->SetColor(t.taze);
            rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rr.left, rr.top + 8.0f, rr.left + 3.0f, rr.top + 24.0f),
                                  1.5f, 1.5f),
                br);
        }
        draw_icon(ui, rt, br, on && t.high_contrast ? t.on_taze : t.ink,
                  rr.left + 12.0f, rr.top + 8.0f, kCtxItems[i].icon);
        float kbd_w = kCtxItems[i].kbd[0] ? measure_text_w(ui->dw_factory, ui->fmt_12, kCtxItems[i].kbd) + 12.0f : 0.0f;
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, on && t.high_contrast ? t.on_taze : t.ink,
                       D2D1::RectF(rr.left + 40.0f, rr.top, rr.right - 12.0f - kbd_w, rr.bottom),
                       kCtxItems[i].label, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        if (kCtxItems[i].kbd[0]) {
            draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                           D2D1::RectF(rr.right - 12.0f - kbd_w, rr.top, rr.right - 12.0f, rr.bottom),
                           kCtxItems[i].kbd, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
    }
}

// Draws the compact Settings popover (Light / Dark / System + Semantic IR + JS + DevTools).
static void draw_settings_popover(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                                  ID2D1SolidColorBrush *br, const HokkaTheme &t) {
    D2D1_RECT_F panel, th[3], ir, js, dt_r;
    layout_settings_popover(ui, st, &panel, th, &ir, &js, &dt_r);

    draw_drop_shadow(rt, br, panel, 8.0f, t.dark);
    br->SetColor(t.acrylic);
    rt->FillRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br);
    br->SetColor(t.line);
    rt->DrawRoundedRectangle(D2D1::RoundedRect(panel, 8.0f, 8.0f), br, 1.0f);

    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14_semi, t.ink,
                   D2D1::RectF(panel.left + 12.0f, panel.top + 10.0f, panel.right - 12.0f, panel.top + 30.0f),
                   L"Ayarlar");
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                   D2D1::RectF(panel.left + 12.0f, panel.top + 34.0f, panel.right - 12.0f, panel.top + 50.0f),
                   L"G\u00f6r\u00fcn\u00fcm");

    const wchar_t *labels[3] = { L"Sistem", L"A\u00e7\u0131k", L"Koyu" };
    int vals[3] = { -1, 0, 1 };
    for (int i = 0; i < 3; ++i) {
        bool on = (st->theme == vals[i]);
        bool hov = (ui->hover_kind == HOV_SET_THEME && ui->hover_idx == i);
        br->SetColor(on ? t.taze : (hov ? hover_col(ui, t.row_hover) : t.btn));
        rt->FillRoundedRectangle(D2D1::RoundedRect(th[i], 4.0f, 4.0f), br);
        br->SetColor(t.line);
        rt->DrawRoundedRectangle(D2D1::RoundedRect(th[i], 4.0f, 4.0f), br, 1.0f);
        draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12_semi, on ? t.on_taze : t.ink,
                       th[i], labels[i], DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    br->SetColor(t.line);
    rt->DrawLine(D2D1::Point2F(panel.left + 12.0f, panel.top + 91.0f),
                 D2D1::Point2F(panel.right - 12.0f, panel.top + 91.0f), br, 1.0f);

    if (ui->hover_kind == HOV_SET_IR) {
        br->SetColor(hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(ir, 4.0f, 4.0f), br);
    }
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(ir.left + 8.0f, ir.top, ir.right - 8.0f, ir.bottom),
                   L"Anlam IR\u2019\u0131 g\u00f6ster");

    if (ui->hover_kind == HOV_SET_JS) {
        br->SetColor(hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(js, 4.0f, 4.0f), br);
    }
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(js.left + 8.0f, js.top, js.right - 64.0f, js.bottom),
                   L"JavaScript");
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12_semi, st->js_enabled ? t.taze : t.soft,
                   D2D1::RectF(js.right - 64.0f, js.top, js.right - 8.0f, js.bottom),
                   st->js_enabled ? L"A\u00e7\u0131k" : L"Kapal\u0131", DWRITE_TEXT_ALIGNMENT_TRAILING);

    if (ui->hover_kind == HOV_SET_DEVTOOLS) {
        br->SetColor(hover_col(ui, t.row_hover));
        rt->FillRoundedRectangle(D2D1::RoundedRect(dt_r, 4.0f, 4.0f), br);
    }
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_14, t.ink,
                   D2D1::RectF(dt_r.left + 8.0f, dt_r.top, dt_r.right - 44.0f, dt_r.bottom),
                   L"Geli\u015ftirici Ara\u00e7lar\u0131");
    draw_text_rect(rt, ui->dw_factory, br, ui->fmt_12, t.soft,
                   D2D1::RectF(dt_r.right - 44.0f, dt_r.top, dt_r.right - 8.0f, dt_r.bottom),
                   L"F12", DWRITE_TEXT_ALIGNMENT_TRAILING);
}

// Draws the entire chrome onto `rt`. If `composite_page_bmp` is non-NULL (PNG path),
// composites it into the rounded page card before drawing the border and overlays.
static void render_chrome(HokkaWinUi *ui, const HokkaUiState *st, ID2D1RenderTarget *rt,
                          bool opaque_mica, ID2D1Bitmap *composite_page_bmp) {
    HokkaTheme t = hokka_theme_resolve(st->theme);
    ID2D1SolidColorBrush *br = nullptr;
    if (FAILED(rt->CreateSolidColorBrush(t.ink, &br)) || !br) return;

    // The card shows the page's own canvas color, not the theme's: a light page in
    // dark mode must not get a dark rim or dark rectangles under floating chrome.
    uint32_t bg = st->page_bg_argb;

    // Motion clock: one timestamp per frame; restart the pop on overlay change.
    BOOL anim_on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &anim_on, 0);
    ui->frame_ms = now_ms();
    ui->animating = false;
    ui->motion_off = !anim_on || ui->force_still;
    if (st->overlay != ui->pop_overlay) {
        ui->pop_overlay = st->overlay;
        ui->pop_start = ui->frame_ms;
    }
    D2D1_COLOR_F page_col = (bg >> 24) ? hokka_rgbaf(bg & 0xFFFFFFu, (float)(bg >> 24) / 255.0f) : t.page;

    rt->BeginDraw();

    // 1. Clear to transparent so DWM Mica shows through, or flat mica in HC / PNG mode.
    if (t.high_contrast || opaque_mica) rt->Clear(t.mica);
    else                                rt->Clear(D2D1::ColorF(0, 0, 0, 0));

    // 2. Page card background (8px top-left rounded corner) + optional page bitmap.
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float pageR = page_right_dip(ui, st);
    float W = dip_w(ui), H = dip_h(ui);
    ID2D1PathGeometry *card_geo = create_top_left_rounded_rect(
        ui->d2d_factory, pageX, kTitlebarH, pageR - pageX, H - kTitlebarH, kCardRadius);
    if (card_geo) {
        br->SetColor(page_col);
        rt->FillGeometry(card_geo, br);
        if (composite_page_bmp) {
            RECT cr;
            hokka_win_ui_canvas_rect(ui, st, &cr);
            D2D1_RECT_F dst = D2D1::RectF(
                (float)cr.left / ui->dpi_scale, (float)cr.top / ui->dpi_scale,
                (float)cr.right / ui->dpi_scale, (float)cr.bottom / ui->dpi_scale);
            ID2D1Layer *layer = nullptr;
            if (SUCCEEDED(rt->CreateLayer(&layer)) && layer) {
                rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), card_geo), layer);
                rt->DrawBitmap(composite_page_bmp, &dst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                rt->PopLayer();
                layer->Release();
            } else {
                rt->DrawBitmap(composite_page_bmp, &dst, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            }
            // Live, the page HWND has these holes cut out (hokka_win_ui_page_holes);
            // paint them the same way so the PNG shows what the window shows.
            D2D1_RECT_F holes[2];
            int nh = page_hole_dips(ui, st, holes);
            br->SetColor(page_col);
            for (int i = 0; i < nh; ++i) {
                // Holes only cut the page HWND, so clip them to the card.
                D2D1_RECT_F h = holes[i];
                h.left = fmaxf(h.left, dst.left);  h.top = fmaxf(h.top, dst.top);
                h.right = fminf(h.right, dst.right); h.bottom = fminf(h.bottom, dst.bottom);
                if (h.right > h.left && h.bottom > h.top) rt->FillRectangle(h, br);
            }
        }
        card_geo->Release();
    }

    // 3. Page card hairline border, titlebar, sidebar, docked/max DevTools, and command bar.
    draw_page_card_border(ui, st, rt, br, t);
    draw_titlebar(ui, st, rt, br, t);
    draw_sidebar(ui, st, rt, br, t);

    if (st->devtools_open &&
        (st->devtools_mode == HOKKA_DT_WIN_SIDE || st->devtools_mode == HOKKA_DT_WIN_MAX) &&
        ui->dt && ui->dt_ui && ui->dt_win) {
        float top_dip = kTitlebarH + ((st->overlay == HOKKA_OVERLAY_PRESSURE) ? (kInfoMargin + kInfoBarH) : 0.0f);
        float dt_left = devtools_dip_left(ui, st);
        if (st->devtools_mode == HOKKA_DT_WIN_SIDE) {
            br->SetColor(t.line);
            rt->DrawLine(D2D1::Point2F(dt_left + 0.5f, top_dip),
                         D2D1::Point2F(dt_left + 0.5f, H), br, 1.0f);
        }
        float dt_x = dt_left + 1.0f;
        float dt_y = top_dip + 1.0f;
        if (W > dt_x + 4.0f && H > dt_y + 4.0f) {
            hokka_devtools_win_render(ui->dt_win, ui->dt_ui, ui->dt, rt,
                                      dt_x, dt_y, W - dt_x, H - dt_y, t.dark ? 1 : 0);
        }
    }

    D2D1_MATRIX_3X2_F saved;
    if (st->overlay == HOKKA_OVERLAY_PRESSURE) {
        ID2D1Layer *pop = pop_begin(ui, rt, -8.0f, &saved);
        draw_pressure_infobar(ui, st, rt, br, t);
        pop_end(rt, pop, &saved);
    }

    if (!(st->devtools_open && st->devtools_mode == HOKKA_DT_WIN_MAX &&
          st->overlay != HOKKA_OVERLAY_COMMAND)) {
        draw_command_overlay(ui, st, rt, br, t);
    }

    // 4. Floating acrylic overlays on top; each pops away from its anchor
    //    (down from the titlebar chip / cursor, up from the settings button).
    if (st->overlay == HOKKA_OVERLAY_MEMORY || st->overlay == HOKKA_OVERLAY_CONTEXT ||
        st->overlay == HOKKA_OVERLAY_SETTINGS) {
        ID2D1Layer *pop = pop_begin(ui, rt, st->overlay == HOKKA_OVERLAY_SETTINGS ? 8.0f : -8.0f, &saved);
        if (st->overlay == HOKKA_OVERLAY_MEMORY)       draw_memory_flyout(ui, st, rt, br, t);
        else if (st->overlay == HOKKA_OVERLAY_CONTEXT) draw_context_menu(ui, st, rt, br, t);
        else                                           draw_settings_popover(ui, st, rt, br, t);
        pop_end(rt, pop, &saved);
    }

    HRESULT hr = rt->EndDraw();
    br->Release();

    // Recreate device-dependent HWND render target if the GPU was reset.
    if (hr == D2DERR_RECREATE_TARGET && rt == ui->hwnd_rt) {
        create_hwnd_target(ui);
    }
}

// Converts a command-flyout row into the corresponding HokkaUiAction.
static HokkaUiAction action_from_cmd_row(const HokkaUiState *st, const CmdRow &r) {
    HokkaUiAction a = make_action(HOKKA_UI_ACTION_NONE);
    switch (r.kind) {
    case CMD_ROW_WAKE_TAB:
        a.kind = HOKKA_UI_ACTION_WAKE_TAB;
        a.tab_index = r.tab_index;
        break;
    case CMD_ROW_NAVIGATE:
        a.kind = HOKKA_UI_ACTION_NAVIGATE;
        wcs_copy(a.text, 512, st->command_text);
        break;
    case CMD_ROW_SEARCH:
        a.kind = HOKKA_UI_ACTION_SEARCH;
        wcs_copy(a.text, 512, st->command_text);
        break;
    case CMD_ROW_SLEEP_BG:
        a.kind = HOKKA_UI_ACTION_SLEEP_BACKGROUND;
        break;
    case CMD_ROW_AGENT:
        a.kind = HOKKA_UI_ACTION_AGENT_OPEN;
        break;
    case CMD_ROW_JS_TOGGLE:
        a.kind = HOKKA_UI_ACTION_JS_TOGGLE;
        break;
    default:
        break;
    }
    return a;
}

// ============================================================================
// Public C ABI entry points (windows/hokka_ui.h)
// ============================================================================

// Creates the chrome for `hwnd` (physical size, dpi_scale maps DIP -> px).
// Enables DWM Mica (full-client sheet of glass) when the OS supports it.
// Returns NULL on failure.
HokkaWinUi *hokka_win_ui_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale) {
    HokkaWinUi *ui = (HokkaWinUi *)calloc(1, sizeof(HokkaWinUi));
    if (!ui) return nullptr;

    ui->hwnd = hwnd;
    ui->width_px = width > 0 ? width : 1;
    ui->height_px = height > 0 ? height : 1;
    ui->dpi_scale = dpi_scale > 0.0f ? dpi_scale : 1.0f;
    ui->last_dark_attr = -1;
    ui->ctx_sel = 1; // Matches WinMain.dc.html default hover highlight.

    HRESULT hr_co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (hr_co == S_OK || hr_co == S_FALSE) ui->co_inited = true;

    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &ui->d2d_factory)) || !ui->d2d_factory) {
        hokka_win_ui_destroy(ui);
        return nullptr;
    }
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   (IUnknown **)&ui->dw_factory)) || !ui->dw_factory) {
        hokka_win_ui_destroy(ui);
        return nullptr;
    }
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&ui->wic_factory))) || !ui->wic_factory) {
        hokka_win_ui_destroy(ui);
        return nullptr;
    }
    if (!create_text_formats(ui) || !create_mark_geometries(ui) || !create_icons(ui) ||
        !create_hwnd_target(ui)) {
        hokka_win_ui_destroy(ui);
        return nullptr;
    }
    ui->dt_win = hokka_devtools_win_create(ui->d2d_factory, ui->dw_factory);
    apply_dwm_backdrop(ui, -1);
    refresh_sys_caption(ui);
    return ui;
}

// Releases all Direct2D / DirectWrite / WIC / UIA objects.
void hokka_win_ui_destroy(HokkaWinUi *ui) {
    if (!ui) return;
    if (ui->dt_win) { hokka_devtools_win_destroy(ui->dt_win); ui->dt_win = nullptr; }
    if (ui->uia_mod) FreeLibrary(ui->uia_mod);
    safe_release(&ui->mark_ring);
    safe_release(&ui->mark_quill);
    for (int i = 0; i < IC_COUNT; ++i) safe_release(&ui->icons[i]);
    safe_release(&ui->round_stroke);
    safe_release(&ui->fmt_12);
    safe_release(&ui->fmt_12_semi);
    safe_release(&ui->fmt_12_mono);
    safe_release(&ui->fmt_14);
    safe_release(&ui->fmt_14_semi);
    safe_release(&ui->fmt_14_italic);
    safe_release(&ui->fmt_caption);
    safe_release(&ui->hwnd_rt);
    safe_release(&ui->wic_factory);
    safe_release(&ui->dw_factory);
    safe_release(&ui->d2d_factory);
    if (ui->co_inited) CoUninitialize();
    free(ui);
}

// Resizes the render target to the new physical client size.
void hokka_win_ui_resize(HokkaWinUi *ui, uint32_t width, uint32_t height, float dpi_scale) {
    if (!ui) return;
    ui->width_px = width > 0 ? width : 1;
    ui->height_px = height > 0 ? height : 1;
    if (dpi_scale > 0.0f) ui->dpi_scale = dpi_scale;
    refresh_sys_caption(ui);   // button width changes with DPI and maximize

    if (ui->hwnd_rt) {
        ui->hwnd_rt->SetDpi(96.0f * ui->dpi_scale, 96.0f * ui->dpi_scale);
        if (FAILED(ui->hwnd_rt->Resize(D2D1::SizeU(ui->width_px, ui->height_px)))) {
            create_hwnd_target(ui);
        }
    }
}

// Outputs the page card interior in PHYSICAL pixels: where the shell places
// the page renderer. Rounded top-left corner is drawn by the chrome.
void hokka_win_ui_canvas_rect(const HokkaWinUi *ui, const HokkaUiState *st, RECT *out) {
    if (!ui || !st || !out) return;
    float pageX = st->sidebar_visible ? kSidebarW : 0.0f;
    float top = kTitlebarH;
    if (st->overlay == HOKKA_OVERLAY_PRESSURE) {
        top += kInfoMargin + kInfoBarH;
    }
    LONG l = lroundf((pageX + 1.0f) * ui->dpi_scale);
    LONG t = lroundf((top + 1.0f) * ui->dpi_scale);
    LONG r = lroundf(page_right_dip(ui, st) * ui->dpi_scale);
    LONG b = (LONG)ui->height_px;
    if (r <= l) r = l + 1;
    if (b <= t) b = t + 1;
    out->left = l;
    out->top = t;
    out->right = r;
    out->bottom = b;
}

void hokka_win_ui_set_devtools(HokkaWinUi *ui, HokkaDevTools *dt, HokkaDevToolsUI *dt_ui) {
    if (!ui) return;
    ui->dt = dt;
    ui->dt_ui = dt_ui;
}

bool hokka_win_ui_devtools_rect(const HokkaWinUi *ui, const HokkaUiState *st, RECT *out) {
    if (!ui || !st || !out || !st->devtools_open) return false;
    if (st->devtools_mode != HOKKA_DT_WIN_SIDE && st->devtools_mode != HOKKA_DT_WIN_MAX) return false;
    float top = kTitlebarH + ((st->overlay == HOKKA_OVERLAY_PRESSURE) ? (kInfoMargin + kInfoBarH) : 0.0f);
    float left = devtools_dip_left(ui, st);
    LONG l = lroundf((left + 1.0f) * ui->dpi_scale);
    LONG t = lroundf((top + 1.0f) * ui->dpi_scale);
    LONG r = (LONG)ui->width_px;
    LONG b = (LONG)ui->height_px;
    if (r <= l || b <= t) return false;
    out->left = l;
    out->top = t;
    out->right = r;
    out->bottom = b;
    return true;
}

void hokka_win_ui_get_devtools_ctx(HokkaWinUi *ui, ID2D1Factory **out_d2d,
                                   IDWriteFactory **out_dw, HokkaDevToolsWin **out_painter) {
    if (out_d2d)     *out_d2d = ui ? ui->d2d_factory : nullptr;
    if (out_dw)      *out_dw  = ui ? ui->dw_factory  : nullptr;
    if (out_painter) *out_painter = ui ? ui->dt_win : nullptr;
}

// Outputs the PHYSICAL client rects the shell must cut out of the page HWND.
int hokka_win_ui_page_holes(const HokkaWinUi *ui, const HokkaUiState *st, RECT *out, int cap) {
    if (!ui || !st || !out || cap <= 0) return 0;
    D2D1_RECT_F holes[2];
    int n = page_hole_dips(ui, st, holes);
    if (n > cap) n = cap;
    for (int i = 0; i < n; ++i) {
        out[i].left   = (LONG)floorf(holes[i].left * ui->dpi_scale);
        out[i].top    = (LONG)floorf(holes[i].top * ui->dpi_scale);
        out[i].right  = (LONG)ceilf(holes[i].right * ui->dpi_scale);
        out[i].bottom = (LONG)ceilf(holes[i].bottom * ui->dpi_scale);
    }
    return n;
}

// Draws the whole chrome in one on-demand pass. Non-high-contrast frames
// clear to transparent alpha so DWM Mica shows through [SPEC.md].
// True while the last rendered frame was mid-animation: the shell should
// request another frame. False when idle, so no frame is drawn [M:I9].
bool hokka_win_ui_animating(const HokkaWinUi *ui) {
    return ui && ui->animating;
}

void hokka_win_ui_render(HokkaWinUi *ui, const HokkaUiState *st) {
    if (!ui || !st || !ui->hwnd_rt) return;
    apply_dwm_backdrop(ui, st->theme);
    render_chrome(ui, st, ui->hwnd_rt, false, nullptr);
}

// WM_NCHITTEST handler: HTCLIENT on the memory chip, caption buttons and all
// chrome; HTCAPTION on empty titlebar; resize borders when not maximized.
LRESULT hokka_win_ui_nchittest(HokkaWinUi *ui, const HokkaUiState *st, int x, int y) {
    if (!ui || !st) return HTCLIENT;

    if (!st->maximized) {
        int bw = (int)lroundf(5.0f * ui->dpi_scale);
        if (bw < 4) bw = 4;
        int w = (int)ui->width_px;
        int h = (int)ui->height_px;
        bool on_l = x < bw;
        bool on_r = x >= w - bw;
        bool on_t = y < bw;
        bool on_b = y >= h - bw;
        if (on_t && on_l) return HTTOPLEFT;
        if (on_t && on_r) return HTTOPRIGHT;
        if (on_b && on_l) return HTBOTTOMLEFT;
        if (on_b && on_r) return HTBOTTOMRIGHT;
        if (on_t) return HTTOP;
        if (on_b) return HTBOTTOM;
        if (on_l) return HTLEFT;
        if (on_r) return HTRIGHT;
    }

    float dx = (float)x / ui->dpi_scale;
    float dy = (float)y / ui->dpi_scale;
    if (dy < kTitlebarH) {
        if (pt_in_rect(dx, dy, layout_memory_chip(ui, st))) return HTCLIENT;
        if (pt_in_rect(dx, dy, layout_devtools_btn(ui, st))) return HTCLIENT;
        // System buttons were already claimed by DwmDefWindowProc in the shell.
        for (int i = 0; i < 3 && ui->sys_caption_w <= 0.0f; ++i) {
            if (pt_in_rect(dx, dy, layout_caption_btn(ui, i))) return HTCLIENT;
        }
        return HTCAPTION;
    }
    return HTCLIENT;
}

// Left click at PHYSICAL client (x, y). Returns the action to execute.
HokkaUiAction hokka_win_ui_on_click(HokkaWinUi *ui, const HokkaUiState *st, int x, int y) {
    if (!ui || !st) return make_action(HOKKA_UI_ACTION_NONE);

    float dx = (float)x / ui->dpi_scale;
    float dy = (float)y / ui->dpi_scale;
    int idx = -1;
    UiHoverKind hit = hit_test_ui(ui, st, dx, dy, &idx);

    switch (hit) {
    case HOV_DEVTOOLS_BTN:  return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    case HOV_MEM_CHIP:      return make_action(HOKKA_UI_ACTION_MEMORY_TOGGLE);
    case HOV_BTN_MIN:       return make_action(HOKKA_UI_ACTION_MINIMIZE);
    case HOV_BTN_MAX:       return make_action(HOKKA_UI_ACTION_MAXIMIZE);
    case HOV_BTN_CLOSE:     return make_action(HOKKA_UI_ACTION_CLOSE_WINDOW);
    case HOV_NEW_TAB:       return make_action(HOKKA_UI_ACTION_NEW_TAB);
    case HOV_SETTINGS:      return make_action(HOKKA_UI_ACTION_SETTINGS_TOGGLE);
    case HOV_CMD_BAR:       ui->cmd_sel = 0; return make_action(HOKKA_UI_ACTION_COMMAND_TOGGLE);
    case HOV_INFO_MEM:      return make_action(HOKKA_UI_ACTION_MEMORY_TOGGLE);
    case HOV_INFO_CLOSE:    return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
    case HOV_MEM_SLEEP_ALL: return make_action(HOKKA_UI_ACTION_SLEEP_BACKGROUND);
    case HOV_SET_IR:        return make_action(HOKKA_UI_ACTION_SHOW_IR);
    case HOV_SET_JS:        return make_action(HOKKA_UI_ACTION_JS_TOGGLE);
    case HOV_SET_DEVTOOLS:  return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    case HOV_TAB: {
        HokkaUiAction a = make_action(HOKKA_UI_ACTION_SELECT_TAB);
        a.tab_index = idx;
        return a;
    }
    case HOV_SET_THEME: {
        static const int vals[3] = { -1, 0, 1 };
        HokkaUiAction a = make_action(HOKKA_UI_ACTION_THEME_SET);
        a.value = (idx >= 0 && idx < 3) ? vals[idx] : -1;
        return a;
    }
    case HOV_CMD_ROW: {
        CmdRow rows[16];
        int rcount = build_command_rows(st, rows, 16);
        if (idx >= 0 && idx < rcount) return action_from_cmd_row(st, rows[idx]);
        return make_action(HOKKA_UI_ACTION_NONE);
    }
    case HOV_CTX_ROW: {
        const int n = (int)(sizeof(kCtxItems) / sizeof(kCtxItems[0]));
        if (idx >= 0 && idx < n && !kCtxItems[idx].sep) {
            return make_action(kCtxItems[idx].action);
        }
        return make_action(HOKKA_UI_ACTION_NONE);
    }
    default:
        // Clicking outside an open modal overlay dismisses it cleanly.
        if (st->overlay == HOKKA_OVERLAY_COMMAND || st->overlay == HOKKA_OVERLAY_MEMORY ||
            st->overlay == HOKKA_OVERLAY_CONTEXT || st->overlay == HOKKA_OVERLAY_SETTINGS) {
            return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
        }
        return make_action(HOKKA_UI_ACTION_NONE);
    }
}

// Mouse move at PHYSICAL client (x, y): updates hover highlight only.
// The shell should invalidate the window when this returns true (hover changed).
bool hokka_win_ui_on_mouse_move(HokkaWinUi *ui, const HokkaUiState *st, int x, int y) {
    if (!ui || !st) return false;
    float dx = (float)x / ui->dpi_scale;
    float dy = (float)y / ui->dpi_scale;
    int new_idx = -1;
    UiHoverKind new_kind = hit_test_ui(ui, st, dx, dy, &new_idx);
    if (new_kind == ui->hover_kind && new_idx == ui->hover_idx) return false;
    ui->hover_kind = new_kind;
    ui->hover_idx = new_idx;
    ui->hover_start = now_ms();   // restart the hover fade
    return true;
}

// Key input (WM_KEYDOWN). May mutate st->overlay / st->command_text.
// Handles Ctrl+L, Esc, command-bar editing/selection and menu shortcuts.
HokkaUiAction hokka_win_ui_on_key(HokkaWinUi *ui, HokkaUiState *st, WPARAM vk, bool ctrl, bool shift) {
    if (!ui || !st) return make_action(HOKKA_UI_ACTION_NONE);

    // Global shortcuts.
    if (ctrl && !shift && vk == 'L') {
        if (st->overlay == HOKKA_OVERLAY_COMMAND) {
            st->overlay = HOKKA_OVERLAY_NONE;
            return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
        }
        st->overlay = HOKKA_OVERLAY_COMMAND;
        st->command_text[0] = 0;
        ui->cmd_sel = 0;
        // State is already open; a TOGGLE action here would close it again.
        return make_action(HOKKA_UI_ACTION_NONE);
    }
    if (ctrl && shift && vk == 'S') return make_action(HOKKA_UI_ACTION_SLEEP_BACKGROUND);
    if (vk == VK_F12) return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    if (ctrl && shift && vk == 'I') {
        if (st->overlay == HOKKA_OVERLAY_CONTEXT) {
            st->overlay = HOKKA_OVERLAY_NONE;
            return make_action(HOKKA_UI_ACTION_CONTEXT_INSPECT);
        }
        return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    }
    if (vk == VK_ESCAPE && st->overlay != HOKKA_OVERLAY_NONE) {
        st->overlay = HOKKA_OVERLAY_NONE;
        return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
    }

    // Context menu keyboard shortcuts and navigation.
    if (st->overlay == HOKKA_OVERLAY_CONTEXT) {
        const int n = (int)(sizeof(kCtxItems) / sizeof(kCtxItems[0]));
        if (ctrl && vk == VK_RETURN) {
            st->overlay = HOKKA_OVERLAY_NONE;
            return make_action(shift ? HOKKA_UI_ACTION_CONTEXT_SLEEPING_TAB
                                     : HOKKA_UI_ACTION_CONTEXT_NEW_TAB);
        }
        if (ctrl && !shift && vk == 'C') {
            st->overlay = HOKKA_OVERLAY_NONE;
            return make_action(HOKKA_UI_ACTION_CONTEXT_COPY_LINK);
        }
        if (vk == VK_DOWN || vk == VK_UP) {
            int step = (vk == VK_DOWN) ? 1 : -1;
            int cur = ui->ctx_sel;
            for (int tries = 0; tries < n; ++tries) {
                cur = (cur + step + n) % n;
                if (!kCtxItems[cur].sep) { ui->ctx_sel = cur; break; }
            }
            return make_action(HOKKA_UI_ACTION_NONE);
        }
        if (vk == VK_RETURN && ui->ctx_sel >= 0 && ui->ctx_sel < n && !kCtxItems[ui->ctx_sel].sep) {
            st->overlay = HOKKA_OVERLAY_NONE;
            return make_action(kCtxItems[ui->ctx_sel].action);
        }
        return make_action(HOKKA_UI_ACTION_NONE);
    }

    // Command bar editing, selection, and execution.
    if (st->overlay == HOKKA_OVERLAY_COMMAND) {
        CmdRow rows[16];
        int rcount = build_command_rows(st, rows, 16);
        int actionable = 0;
        for (int i = 0; i < rcount; ++i) {
            if (rows[i].kind != CMD_ROW_HEADER) actionable++;
        }

        if (vk == VK_BACK) {
            size_t len = wcslen(st->command_text);
            if (len > 0) st->command_text[len - 1] = 0;
            ui->cmd_sel = 0;
            return make_action(HOKKA_UI_ACTION_NONE);
        }
        if (vk == VK_DOWN && actionable > 0) {
            ui->cmd_sel = (ui->cmd_sel + 1) % actionable;
            return make_action(HOKKA_UI_ACTION_NONE);
        }
        if (vk == VK_UP && actionable > 0) {
            ui->cmd_sel = (ui->cmd_sel + actionable - 1) % actionable;
            return make_action(HOKKA_UI_ACTION_NONE);
        }
        if (vk == VK_RETURN && actionable > 0) {
            int ord = 0;
            int target = ui->cmd_sel < actionable ? ui->cmd_sel : 0;
            for (int i = 0; i < rcount; ++i) {
                if (rows[i].kind == CMD_ROW_HEADER) continue;
                if (ord == target) {
                    st->overlay = HOKKA_OVERLAY_NONE;
                    return action_from_cmd_row(st, rows[i]);
                }
                ord++;
            }
        }
    }
    return make_action(HOKKA_UI_ACTION_NONE);
}

// Character input (WM_CHAR) while the command overlay is open.
HokkaUiAction hokka_win_ui_on_char(HokkaWinUi *ui, HokkaUiState *st, wchar_t ch) {
    if (!ui || !st || st->overlay != HOKKA_OVERLAY_COMMAND) {
        return make_action(HOKKA_UI_ACTION_NONE);
    }
    if (ch < 0x20 || ch == 0x7F) return make_action(HOKKA_UI_ACTION_NONE);
    size_t len = wcslen(st->command_text);
    if (len + 1 < 256) {
        st->command_text[len] = ch;
        st->command_text[len + 1] = 0;
        ui->cmd_sel = 0;
    }
    return make_action(HOKKA_UI_ACTION_NONE);
}

// Raises a Narrator notification (UiaRaiseNotificationEvent). Best effort:
// silently does nothing when UI Automation is unavailable [SPEC.md · Geri bildirim].
void hokka_win_ui_announce(HokkaWinUi *ui, const wchar_t *message) {
    if (!ui || !ui->hwnd || !message || !message[0]) return;

    if (!ui->uia_probed) {
        ui->uia_probed = true;
        ui->uia_mod = LoadLibraryW(L"uiautomationcore.dll");
        if (ui->uia_mod) {
            ui->pfn_uia_listening = (PFN_UiaClientsAreListening)GetProcAddress(
                ui->uia_mod, "UiaClientsAreListening");
            ui->pfn_uia_host = (PFN_UiaHostProviderFromHwnd)GetProcAddress(
                ui->uia_mod, "UiaHostProviderFromHwnd");
            ui->pfn_uia_notify = (PFN_UiaRaiseNotificationEvent)GetProcAddress(
                ui->uia_mod, "UiaRaiseNotificationEvent");
        }
    }
    if (!ui->pfn_uia_listening || !ui->pfn_uia_host || !ui->pfn_uia_notify) return;
    if (!ui->pfn_uia_listening()) return;

    IRawElementProviderSimple *prov = nullptr;
    if (FAILED(ui->pfn_uia_host(ui->hwnd, &prov)) || !prov) return;

    BSTR text = SysAllocString(message);
    BSTR act  = SysAllocString(L"HokkaStatus");
    if (text && act) {
        ui->pfn_uia_notify(prov, NotificationKind_ActionCompleted,
                           NotificationProcessing_MostRecent, text, act);
    }
    if (text) SysFreeString(text);
    if (act)  SysFreeString(act);
    prov->Release();
}

// Loads a PNG file into a Direct2D bitmap usable on `rt`. Returns NULL on failure.
static ID2D1Bitmap *load_png_to_d2d(IWICImagingFactory *wic, ID2D1RenderTarget *rt,
                                    const wchar_t *path) {
    if (!wic || !rt || !path) return nullptr;
    IWICBitmapDecoder *dec = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *conv = nullptr;
    ID2D1Bitmap *bmp = nullptr;

    if (SUCCEEDED(wic->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                 WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame)) &&
        SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
        SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                                   WICBitmapDitherTypeNone, nullptr, 0.0,
                                   WICBitmapPaletteTypeCustom))) {
        rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
    }
    safe_release(&conv);
    safe_release(&frame);
    safe_release(&dec);
    return bmp;
}

// Renders the chrome onto a WIC bitmap and encodes PNG at `png_path`.
// When `page_png_path` is non-NULL, that pre-rendered page PNG is composited
// into the page card first. Mica falls back to the flat theme color in PNGs.
// Returns 0 on success. Deliberately decoupled from wgpu_renderer.h.
int hokka_win_ui_save_composite_png(HokkaWinUi *ui, const HokkaUiState *st,
                                    const wchar_t *png_path, const wchar_t *page_png_path) {
    if (!ui || !st || !png_path || !ui->wic_factory || !ui->d2d_factory) return 1;

    IWICBitmap *wic_bmp = nullptr;
    ID2D1RenderTarget *wic_rt = nullptr;
    ID2D1Bitmap *page_bmp = nullptr;
    IWICStream *stream = nullptr;
    IWICBitmapEncoder *enc = nullptr;
    IWICBitmapFrameEncode *frame = nullptr;
    IPropertyBag2 *props = nullptr;
    int rc = 1;

    if (FAILED(ui->wic_factory->CreateBitmap(ui->width_px, ui->height_px,
                                             GUID_WICPixelFormat32bppPBGRA,
                                             WICBitmapCacheOnLoad, &wic_bmp)) || !wic_bmp) {
        goto done;
    }

    {
        D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f * ui->dpi_scale,
            96.0f * ui->dpi_scale);
        if (FAILED(ui->d2d_factory->CreateWicBitmapRenderTarget(wic_bmp, rtp, &wic_rt)) || !wic_rt) {
            goto done;
        }
    }

    if (page_png_path) page_bmp = load_png_to_d2d(ui->wic_factory, wic_rt, page_png_path);
    ui->force_still = true;   // a capture shows every animation at rest
    render_chrome(ui, st, wic_rt, true, page_bmp);
    ui->force_still = false;

    if (FAILED(ui->wic_factory->CreateStream(&stream))) goto done;
    if (FAILED(stream->InitializeFromFilename(png_path, GENERIC_WRITE))) goto done;
    if (FAILED(ui->wic_factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc))) goto done;
    if (FAILED(enc->Initialize(stream, WICBitmapEncoderNoCache))) goto done;
    if (FAILED(enc->CreateNewFrame(&frame, &props))) goto done;
    if (FAILED(frame->Initialize(props))) goto done;
    if (FAILED(frame->SetSize((UINT)ui->width_px, (UINT)ui->height_px))) goto done;
    if (SUCCEEDED(frame->WriteSource(wic_bmp, nullptr)) &&
        SUCCEEDED(frame->Commit()) &&
        SUCCEEDED(enc->Commit())) {
        rc = 0;
    }

done:
    safe_release(&frame);
    safe_release(&props);
    safe_release(&enc);
    safe_release(&stream);
    safe_release(&page_bmp);
    safe_release(&wic_rt);
    safe_release(&wic_bmp);
    return rc;
}
