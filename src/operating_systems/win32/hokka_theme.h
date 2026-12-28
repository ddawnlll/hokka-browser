// ============================================================================
// src/operating_systems/win32/hokka_theme.h — Windows 11 theme tokens, memory & dark-mode helpers
// ============================================================================
//
// WHY
//   Centralizes Hokka's Windows 11 light/dark palette (Mica, page, ink, fresh
//   blue accent "taze", Acrylic, hairlines, warning wash) exactly as drawn in
//   WinMain.dc.html / SPEC.md, plus the process-memory probes the title-bar
//   memory chip needs.
//
// WHAT
//   - HokkaTheme struct of D2D1_COLOR_F tokens resolved by
//     hokka_theme_resolve(-1 auto, 0 light, 1 dark).
//   - Dark mode via AppsUseLightTheme registry value.
//   - High Contrast via SPI_GETHIGHCONTRAST; when on, all translucent Mica/
//     Acrylic washes collapse to flat opaque system colors [SPEC.md].
//   - Working-set / private-bytes probes via GetProcessMemoryInfo, and a
//     compact "412 MB"-style formatter for the memory chip.
//
// WHERE
//   windows/wgpu_renderer.cpp, windows main shell
//     ──includes──▶ windows/hokka_theme.h (this file)
//
// INVARIANTS
//   - Accent is always Hokka fresh blue #20368F / #7C92F7, never the system accent.
//   - All implementations are static inline leaf C: they never re-enter Goose [M:Y8].
//
// MONOGRAPH   [M:I1] [M:I9] [M:M1c]
// ============================================================================

#pragma once
#include <stdint.h>
#include <stddef.h>
#include <windows.h>
#include <d2d1.h>
#include <psapi.h>

struct HokkaTheme {
    bool dark;
    bool high_contrast;
    D2D1_COLOR_F mica;
    D2D1_COLOR_F page;
    D2D1_COLOR_F ink;
    D2D1_COLOR_F soft;
    D2D1_COLOR_F line;
    D2D1_COLOR_F taze;      // #20368F light / #7C92F7 dark
    D2D1_COLOR_F on_taze;   // #FFFFFF light / #15181C dark
    D2D1_COLOR_F acrylic;   // near-opaque: D2D draws no blur, so a design-alpha wash
                            // (0.90 / 0.92) would only show ghosted text underneath
    D2D1_COLOR_F row_on;
    D2D1_COLOR_F row_hover;
    D2D1_COLOR_F track;
    D2D1_COLOR_F warn_bg;   // #FFF4CE light / #433519 dark
    D2D1_COLOR_F warn_icon; // #9D5D00 light / #FCE100 dark
    D2D1_COLOR_F btn;
    D2D1_COLOR_F close_hover;
};

// Builds an sRGB D2D1_COLOR_F from 0xRRGGBB and an alpha in [0,1].
static inline D2D1_COLOR_F hokka_rgbaf(uint32_t rgb, float a) {
    D2D1_COLOR_F c;
    c.r = (float)((rgb >> 16) & 0xFF) / 255.0f;
    c.g = (float)((rgb >> 8) & 0xFF) / 255.0f;
    c.b = (float)(rgb & 0xFF) / 255.0f;
    c.a = a;
    return c;
}

// Converts a COLORREF (0x00BBGGRR) system color to a D2D1_COLOR_F.
static inline D2D1_COLOR_F hokka_syscolor(int idx) {
    DWORD c = GetSysColor(idx);
    D2D1_COLOR_F f;
    f.r = (float)(c & 0xFF) / 255.0f;
    f.g = (float)((c >> 8) & 0xFF) / 255.0f;
    f.b = (float)((c >> 16) & 0xFF) / 255.0f;
    f.a = 1.0f;
    return f;
}

// True when the user picked the dark app theme (AppsUseLightTheme == 0).
// Returns false on any registry failure: legacy systems default to light.
static inline bool hokka_win_detect_dark_mode(void) {
    DWORD light = 1;
    DWORD size = sizeof(DWORD);
    LSTATUS st = RegGetValueW(HKEY_CURRENT_USER,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                              L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    if (st != ERROR_SUCCESS) return false;
    return light == 0;
}

// True when a High Contrast system theme is active.
static inline bool hokka_win_is_high_contrast(void) {
    HIGHCONTRASTW hc;
    ZeroMemory(&hc, sizeof(hc));
    hc.cbSize = sizeof(hc);
    if (!SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) return false;
    return (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

// Resolves the full HokkaTheme palette.
//   appearance_override: -1 = follow system, 0 = force light, 1 = force dark.
// High Contrast replaces every translucent Mica/Acrylic wash with flat,
// opaque system colors [SPEC.md · Erişilebilirlik].
static inline HokkaTheme hokka_theme_resolve(int appearance_override) {
    HokkaTheme t;
    ZeroMemory(&t, sizeof(t));
    t.dark = (appearance_override == 1) ||
             (appearance_override < 0 && hokka_win_detect_dark_mode());
    t.high_contrast = hokka_win_is_high_contrast();

    if (t.dark) {
        // Dark palette from WinMain.dc.html (`dark: true`).
        t.mica       = hokka_rgbaf(0x202124, 1.00f);
        t.page       = hokka_rgbaf(0x1F1F1F, 1.00f);
        t.ink        = hokka_rgbaf(0xFFFFFF, 1.00f);
        t.soft       = hokka_rgbaf(0xC5C5C5, 1.00f);
        t.line       = hokka_rgbaf(0xFFFFFF, 0.08f);
        t.taze       = hokka_rgbaf(0x7C92F7, 1.00f);
        t.on_taze    = hokka_rgbaf(0x15181C, 1.00f);
        t.acrylic    = hokka_rgbaf(0x2C2C2C, 0.98f);
        t.row_on     = hokka_rgbaf(0xFFFFFF, 0.06f);
        t.row_hover  = hokka_rgbaf(0xFFFFFF, 0.04f);
        t.track      = hokka_rgbaf(0xFFFFFF, 0.12f);
        t.warn_bg    = hokka_rgbaf(0x433519, 1.00f);
        t.warn_icon  = hokka_rgbaf(0xFCE100, 1.00f);
        t.btn        = hokka_rgbaf(0xFFFFFF, 0.06f);
    } else {
        // Light palette from WinMain.dc.html (`dark: false`).
        t.mica       = hokka_rgbaf(0xEEF1F5, 1.00f);
        t.page       = hokka_rgbaf(0xFFFFFF, 1.00f);
        t.ink        = hokka_rgbaf(0x1A1A1A, 1.00f);
        t.soft       = hokka_rgbaf(0x5C5C5C, 1.00f);
        t.line       = hokka_rgbaf(0x000000, 0.08f);
        t.taze       = hokka_rgbaf(0x20368F, 1.00f);
        t.on_taze    = hokka_rgbaf(0xFFFFFF, 1.00f);
        t.acrylic    = hokka_rgbaf(0xF9F9F9, 0.98f);
        t.row_on     = hokka_rgbaf(0x000000, 0.055f);
        t.row_hover  = hokka_rgbaf(0x000000, 0.035f);
        t.track      = hokka_rgbaf(0x000000, 0.10f);
        t.warn_bg    = hokka_rgbaf(0xFFF4CE, 1.00f);
        t.warn_icon  = hokka_rgbaf(0x9D5D00, 1.00f);
        t.btn        = hokka_rgbaf(0xFFFFFF, 0.80f);
    }
    t.close_hover = hokka_rgbaf(0xC42B1C, 1.00f);

    if (t.high_contrast) {
        // High Contrast: flat opaque system colors, no Mica/Acrylic washes.
        t.mica       = hokka_syscolor(COLOR_WINDOW);
        t.page       = hokka_syscolor(COLOR_WINDOW);
        t.acrylic    = hokka_syscolor(COLOR_WINDOW);
        t.btn        = hokka_syscolor(COLOR_3DFACE);
        t.ink        = hokka_syscolor(COLOR_WINDOWTEXT);
        t.soft       = hokka_syscolor(COLOR_WINDOWTEXT);
        t.line       = hokka_syscolor(COLOR_WINDOWTEXT);
        t.taze       = hokka_syscolor(COLOR_HIGHLIGHT);
        t.on_taze    = hokka_syscolor(COLOR_HIGHLIGHTTEXT);
        // Selection is fully opaque; hover keeps the same wash because High
        // Contrast identifies rows by the ink color, not the background.
        t.row_on     = hokka_syscolor(COLOR_HIGHLIGHT);
        t.row_hover  = hokka_syscolor(COLOR_HIGHLIGHT);
        t.track      = hokka_syscolor(COLOR_SCROLLBAR);
    }
    return t;
}

// Reads this process's working set and private commit into the out params.
// On failure both out params are set to 0.
static inline void hokka_win_process_memory(uint64_t *working_set_bytes, uint64_t *private_bytes) {
    PROCESS_MEMORY_COUNTERS_EX pm;
    ZeroMemory(&pm, sizeof(pm));
    pm.cb = sizeof(pm);
    if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pm, sizeof(pm))) {
        if (working_set_bytes) *working_set_bytes = (uint64_t)pm.WorkingSetSize;
        if (private_bytes)      *private_bytes     = (uint64_t)pm.PrivateUsage;
    } else {
        if (working_set_bytes) *working_set_bytes = 0;
        if (private_bytes)      *private_bytes     = 0;
    }
}

// Formats a byte count for the title-bar memory chip ("412 MB", "4.4 MB", "96 KB").
// Matches the macOS HKFormatBytes thresholds so both shells show equal labels.
static inline void hokka_win_format_mb(uint64_t bytes, wchar_t *buf, size_t cap) {
    if (!buf || cap == 0) return;
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 10.0)      swprintf(buf, cap, L"%.0f MB", mb);
    else if (mb >= 0.1)  swprintf(buf, cap, L"%.1f MB", mb);
    else if (bytes >= 1024) swprintf(buf, cap, L"%.0f KB", (double)bytes / 1024.0);
    else                 swprintf(buf, cap, L"0 MB");
}
