// ============================================================================
// src/operating_systems/win32/hokka_ui.cpp — Windows 11 Mica/Acrylic UI chrome (Direct2D + DWrite)
// ============================================================================
//
// WHY
//   The Hokka UI chrome document (src/browser_interface/chrome_shell.c) draws the whole window
//   [M:I9] [M:M1c]. Some chrome logic is Windows-only and is not drawing: DWM
//   Mica, frame hit-testing, the layout the shell places the page and DevTools
//   in, command-palette rows, keyboard handling and Narrator cues. They stay
//   here. The Direct2D chrome painter that lived here was removed (#148).
//
// WHAT
//   - Lifecycle, resize, DWM Mica backdrop & high-contrast handling.
//   - DIP layout of the page rect and the docked DevTools pane, and
//     WM_NCHITTEST (resize borders, memory chip, caption), in step with the
//     chrome document's sizes.
//   - Command-palette rows and page-menu icons, handed to the chrome document.
//   - Keys: Ctrl+L, Esc, F12, palette editing/clipboard/selection, menu shortcuts.
//   - UI Automation Narrator announcements (UiaRaiseNotificationEvent).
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
#include <dwrite.h>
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

// Layout constants in DIPs, kept equal to the chrome document's (src/browser_interface/chrome_shell.c).
static const float kTitlebarH    = 48.0f;
static const float kSidebarW     = 272.0f;
static const float kCaptionW     = 46.0f;
static const float kCaptionH     = 48.0f;
static const float kInfoBarH     = 56.0f;
static const float kInfoMargin   = 12.0f;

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

// Row and menu icons; public_icon() maps them to HokkaUiIcon for the chrome document.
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
    IC_COUNT,
};

struct CmdRow {
    CmdRowKind  kind;
    IconKind    icon;
    int         tab_index;
    wchar_t     title[256];
    wchar_t     sub[256];
    wchar_t     kbd[32];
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

    // Factories shared with the DevTools painter (Pencere capture).
    ID2D1Factory   *d2d_factory;
    IDWriteFactory *dw_factory;

    // Text formats that size the memory chip for WM_NCHITTEST.
    IDWriteTextFormat *fmt_12;
    IDWriteTextFormat *fmt_12_mono;

    // Optional UI Automation module & functions.
    HMODULE                       uia_mod;
    bool                          uia_probed;
    PFN_UiaClientsAreListening    pfn_uia_listening;
    PFN_UiaHostProviderFromHwnd   pfn_uia_host;
    PFN_UiaRaiseNotificationEvent pfn_uia_notify;

    // Keyboard cursor of the command palette and the page menu.
    int cmd_sel;
    int ctx_sel;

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

// Builds the two memory-chip text formats in "Segoe UI Variable Text" (Win11),
// falling back to "Segoe UI" (Win10), as the chrome document measures them.
static bool create_text_formats(HokkaWinUi *ui) {
    const wchar_t *ui_font = L"Segoe UI";
    IDWriteFontCollection *sys_fonts = nullptr;
    if (SUCCEEDED(ui->dw_factory->GetSystemFontCollection(&sys_fonts, FALSE)) && sys_fonts) {
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (SUCCEEDED(sys_fonts->FindFamilyName(L"Segoe UI Variable Text", &idx, &exists)) && exists) {
            ui_font = L"Segoe UI Variable Text";
        }
        sys_fonts->Release();
    }
    if (FAILED(ui->dw_factory->CreateTextFormat(ui_font, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"", &ui->fmt_12))) return false;
    if (FAILED(ui->dw_factory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"", &ui->fmt_12_mono))) return false;
    ui->fmt_12->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    ui->fmt_12_mono->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return true;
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
    // The shared UI owns the width (it follows the user's drag of the edge).
    return W - (ui->dt_ui ? hokka_devtools_ui_side_width(ui->dt_ui, avail) : avail * 0.5f);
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

static const float kCtxRowH = 28.0f;

// Icon for a menu command; IC_COUNT draws none.
static IconKind ctx_icon(int cmd) {
    switch (cmd) {
    case HOKKA_PM_LINK_NEW_TAB:
    case HOKKA_PM_IMAGE_NEW_TAB:     return IC_OPEN;
    case HOKKA_PM_LINK_SLEEPING_TAB: return CMD_IC_MOON;
    case HOKKA_PM_LINK_COPY:
    case HOKKA_PM_IMAGE_COPY_URL:
    case HOKKA_PM_COPY_PAGE_URL:
    case HOKKA_PM_COPY:              return IC_COPY;
    case HOKKA_PM_LINK_AGENT:        return CMD_IC_AGENT;
    case HOKKA_PM_SEARCH:            return CMD_IC_SEARCH;
    case HOKKA_PM_VIEW_SOURCE:
    case HOKKA_PM_INSPECT:           return CMD_IC_CODE;
    case HOKKA_PM_SHOW_IR:           return IC_TREE;
    default:                         return IC_COUNT;
    }
}

// True if entry `i` can be chosen.
static bool ctx_active(const HokkaUiState *st, int i) {
    return i >= 0 && i < st->ctx_count && st->ctx_items[i].cmd != HOKKA_PM_SEPARATOR && st->ctx_items[i].enabled;
}

// The action for menu command `cmd`; the shell closes the menu.
static HokkaUiAction ctx_action(int cmd) {
    HokkaUiAction act = make_action(HOKKA_UI_ACTION_PAGE_MENU);
    act.value = cmd;
    return act;
}

// True if the open menu lists `cmd`.
static bool ctx_has(const HokkaUiState *st, int cmd) {
    for (int i = 0; i < st->ctx_count; ++i)
        if (st->ctx_items[i].cmd == cmd) return true;
    return false;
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

// Public icon of an internal icon kind (HokkaUiIcon order) for the Hokka UI shell.
static int public_icon(IconKind kind) {
    switch (kind) {
    case CMD_IC_TAB:    return HOKKA_UI_ICON_TAB;
    case CMD_IC_LINK:   return HOKKA_UI_ICON_LINK;
    case CMD_IC_SEARCH: return HOKKA_UI_ICON_SEARCH;
    case CMD_IC_MOON:   return HOKKA_UI_ICON_MOON;
    case CMD_IC_AGENT:  return HOKKA_UI_ICON_AGENT;
    case CMD_IC_CODE:   return HOKKA_UI_ICON_CODE;
    case IC_OPEN:       return HOKKA_UI_ICON_OPEN;
    case IC_COPY:       return HOKKA_UI_ICON_COPY;
    case IC_TREE:       return HOKKA_UI_ICON_TREE;
    case IC_SHARE:      return HOKKA_UI_ICON_SHARE;
    default:            return HOKKA_UI_ICON_NONE;
    }
}

// ============================================================================
// Public C ABI entry points (windows/hokka_ui.h)
// ============================================================================

int hokka_win_ui_command_rows(const HokkaWinUi *ui, const HokkaUiState *st,
                              HokkaUiCommandRow *out, int cap, int *selected) {
    if (selected) *selected = ui ? ui->cmd_sel : 0;
    if (!st || !out || cap <= 0) return 0;
    CmdRow rows[16];
    int n = build_command_rows(st, rows, 16);
    if (n > cap) n = cap;
    for (int i = 0; i < n; ++i) {
        out[i].header = rows[i].kind == CMD_ROW_HEADER;
        out[i].icon = out[i].header ? HOKKA_UI_ICON_NONE : public_icon(rows[i].icon);
        wcs_copy(out[i].title, 256, rows[i].title);
        wcs_copy(out[i].sub, 256, rows[i].sub);
        wcs_copy(out[i].kbd, 32, rows[i].kbd);
    }
    return n;
}

HokkaUiAction hokka_win_ui_command_row_action(const HokkaUiState *st, int index) {
    if (!st) return make_action(HOKKA_UI_ACTION_NONE);
    CmdRow rows[16];
    int n = build_command_rows(st, rows, 16);
    if (index < 0 || index >= n) return make_action(HOKKA_UI_ACTION_NONE);
    return action_from_cmd_row(st, rows[index]);
}

int hokka_win_ui_menu_selected(const HokkaWinUi *ui) {
    return ui ? ui->ctx_sel : -1;
}

int hokka_win_ui_menu_icon(int cmd) {
    return public_icon(ctx_icon(cmd));
}

// Creates the chrome state for `hwnd` (physical size, dpi_scale maps DIP -> px).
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
    ui->ctx_sel = -1;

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
    if (!create_text_formats(ui)) {
        hokka_win_ui_destroy(ui);
        return nullptr;
    }
    ui->dt_win = hokka_devtools_win_create(ui->d2d_factory, ui->dw_factory);
    apply_dwm_backdrop(ui, -1);
    refresh_sys_caption(ui);
    return ui;
}

// Releases the Direct2D / DirectWrite / UIA objects.
void hokka_win_ui_destroy(HokkaWinUi *ui) {
    if (!ui) return;
    if (ui->dt_win) { hokka_devtools_win_destroy(ui->dt_win); ui->dt_win = nullptr; }
    if (ui->uia_mod) FreeLibrary(ui->uia_mod);
    safe_release(&ui->fmt_12);
    safe_release(&ui->fmt_12_mono);
    safe_release(&ui->dw_factory);
    safe_release(&ui->d2d_factory);
    if (ui->co_inited) CoUninitialize();
    free(ui);
}

// Records the new physical client size and DPI for layout and hit tests.
void hokka_win_ui_resize(HokkaWinUi *ui, uint32_t width, uint32_t height, float dpi_scale) {
    if (!ui) return;
    ui->width_px = width > 0 ? width : 1;
    ui->height_px = height > 0 ? height : 1;
    if (dpi_scale > 0.0f) ui->dpi_scale = dpi_scale;
    refresh_sys_caption(ui);   // button width changes with DPI and maximize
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
        // System buttons were already claimed by DwmDefWindowProc in the shell.
        for (int i = 0; i < 3 && ui->sys_caption_w <= 0.0f; ++i) {
            if (pt_in_rect(dx, dy, layout_caption_btn(ui, i))) return HTCLIENT;
        }
        return HTCAPTION;
    }
    return HTCLIENT;
}

// Copies `text` to the Windows clipboard as CF_UNICODETEXT.
// Returns true on success; empty text leaves the clipboard unchanged.
static bool copy_wide_to_clipboard(HWND owner, const wchar_t *text) {
    if (!text || !text[0]) return false;
    size_t units = wcslen(text);
    if (!OpenClipboard(owner)) return false;
    bool copied = false;
    if (EmptyClipboard()) {
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (units + 1) * sizeof(wchar_t));
        if (memory) {
            void *destination = GlobalLock(memory);
            if (destination) {
                memcpy(destination, text, (units + 1) * sizeof(wchar_t));
                GlobalUnlock(memory);
                if (SetClipboardData(CF_UNICODETEXT, memory)) copied = true;
                else GlobalFree(memory);
            } else {
                GlobalFree(memory);
            }
        }
    }
    CloseClipboard();
    return copied;
}

// Reads CF_UNICODETEXT into a single-line `out` buffer, dropping CR/LF and
// other control characters (tabs become spaces). Returns characters written.
static size_t read_clipboard_line(HWND owner, wchar_t *out, size_t cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    if (!OpenClipboard(owner)) return 0;
    size_t written = 0;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data) {
        const wchar_t *source = static_cast<const wchar_t *>(GlobalLock(data));
        if (source) {
            for (const wchar_t *cursor = source; *cursor && written + 1 < cap; ++cursor) {
                wchar_t ch = *cursor;
                if (ch == L'\r' || ch == L'\n') continue;
                if (ch == L'\t') ch = L' ';
                if (ch < 0x20 || ch == 0x7F) continue;
                out[written++] = ch;
            }
            // Do not leave an unpaired high surrogate at the capacity edge.
            if (written > 0 && out[written - 1] >= 0xD800 && out[written - 1] <= 0xDBFF) written--;
            out[written] = 0;
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    return written;
}

// Key input (WM_KEYDOWN). May mutate st->overlay / st->command_text /
// st->command_all_selected. Handles Ctrl+L, Esc, command-bar editing,
// clipboard shortcuts (Ctrl+C/V/X/A) and menu shortcuts. `ctrl` is false for
// AltGr chords, which Windows reports as Ctrl+Alt (#157).
HokkaUiAction hokka_win_ui_on_key(HokkaWinUi *ui, HokkaUiState *st, WPARAM vk, bool ctrl, bool shift) {
    if (!ui || !st) return make_action(HOKKA_UI_ACTION_NONE);

    // Global shortcuts.
    if (ctrl && !shift && vk == 'L') {
        if (st->overlay == HOKKA_OVERLAY_COMMAND) {
            st->overlay = HOKKA_OVERLAY_NONE;
            st->command_all_selected = false;
            return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
        }
        st->overlay = HOKKA_OVERLAY_COMMAND;
        st->command_text[0] = 0;
        st->command_all_selected = false;
        ui->cmd_sel = 0;
        // State is already open; a TOGGLE action here would close it again.
        return make_action(HOKKA_UI_ACTION_NONE);
    }
    if (ctrl && shift && vk == 'S') return make_action(HOKKA_UI_ACTION_SLEEP_BACKGROUND);
    if (vk == VK_F12) return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    if (ctrl && shift && vk == 'I') {
        if (st->overlay == HOKKA_OVERLAY_CONTEXT) return ctx_action(HOKKA_PM_INSPECT);
        return make_action(HOKKA_UI_ACTION_DEVTOOLS_TOGGLE);
    }
    if (vk == VK_ESCAPE && st->overlay != HOKKA_OVERLAY_NONE) {
        st->overlay = HOKKA_OVERLAY_NONE;
        st->command_all_selected = false;
        return make_action(HOKKA_UI_ACTION_OVERLAY_CLOSE);
    }

    // Context menu keyboard shortcuts and navigation.
    if (st->overlay == HOKKA_OVERLAY_CONTEXT) {
        const int n = st->ctx_count;
        if (ctrl && vk == VK_RETURN && ctx_has(st, HOKKA_PM_LINK_NEW_TAB))
            return ctx_action(shift ? HOKKA_PM_LINK_SLEEPING_TAB : HOKKA_PM_LINK_NEW_TAB);
        if (ctrl && !shift && vk == 'C') {
            if (ctx_has(st, HOKKA_PM_COPY)) return ctx_action(HOKKA_PM_COPY);
            if (ctx_has(st, HOKKA_PM_LINK_COPY)) return ctx_action(HOKKA_PM_LINK_COPY);
        }
        if ((vk == VK_DOWN || vk == VK_UP) && n > 0) {
            int step = (vk == VK_DOWN) ? 1 : -1;
            int cur = ctx_active(st, ui->ctx_sel) ? ui->ctx_sel : (step > 0 ? -1 : n);
            for (int tries = 0; tries < n; ++tries) {
                cur = (cur + step + n) % n;
                if (ctx_active(st, cur)) { ui->ctx_sel = cur; break; }
            }
            return make_action(HOKKA_UI_ACTION_NONE);
        }
        if (vk == VK_RETURN && ctx_active(st, ui->ctx_sel)) return ctx_action(st->ctx_items[ui->ctx_sel].cmd);
        return make_action(HOKKA_UI_ACTION_NONE);
    }

    // Command bar editing, selection, clipboard, and execution.
    if (st->overlay == HOKKA_OVERLAY_COMMAND) {
        // Clipboard shortcuts use the command bar's whole-text model (#157).
        if (ctrl && !shift) {
            if (vk == 'A') {
                st->command_all_selected = true;
                return make_action(HOKKA_UI_ACTION_CONSUMED);
            }
            if (vk == 'C') {
                copy_wide_to_clipboard(ui->hwnd, st->command_text);
                return make_action(HOKKA_UI_ACTION_CONSUMED);
            }
            if (vk == 'X') {
                copy_wide_to_clipboard(ui->hwnd, st->command_text);
                st->command_text[0] = 0;
                st->command_all_selected = false;
                ui->cmd_sel = 0;
                return make_action(HOKKA_UI_ACTION_CONSUMED);
            }
            if (vk == 'V') {
                wchar_t clipboard_line[256];
                size_t clipboard_length = read_clipboard_line(ui->hwnd, clipboard_line, 256);
                if (clipboard_length > 0) {
                    if (st->command_all_selected) st->command_text[0] = 0;
                    size_t len = wcslen(st->command_text);
                    if (len + clipboard_length > 255) clipboard_length = 255 - len;
                    // Keep a surrogate pair whole at the capacity edge.
                    if (clipboard_length > 0 &&
                        clipboard_line[clipboard_length - 1] >= 0xD800 &&
                        clipboard_line[clipboard_length - 1] <= 0xDBFF) {
                        clipboard_length--;
                    }
                    if (clipboard_length > 0) {
                        wmemcpy(st->command_text + len, clipboard_line, clipboard_length);
                        st->command_text[len + clipboard_length] = 0;
                        st->command_all_selected = false;
                        ui->cmd_sel = 0;
                    }
                }
                return make_action(HOKKA_UI_ACTION_CONSUMED);
            }
        }

        CmdRow rows[16];
        int rcount = build_command_rows(st, rows, 16);
        int actionable = 0;
        for (int i = 0; i < rcount; ++i) {
            if (rows[i].kind != CMD_ROW_HEADER) actionable++;
        }

        if (vk == VK_BACK) {
            if (st->command_all_selected) {
                st->command_text[0] = 0;
                st->command_all_selected = false;
            } else {
                size_t len = wcslen(st->command_text);
                if (len > 0) st->command_text[len - 1] = 0;
            }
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
                    st->command_all_selected = false;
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
    if (st->command_all_selected) {
        st->command_text[0] = 0;
        st->command_all_selected = false;
    }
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

