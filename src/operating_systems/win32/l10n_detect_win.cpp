// ============================================================================
// src/operating_systems/win32/l10n_detect_win.cpp — Windows system-locale adapter (#238)
// ============================================================================
//
// WHY
//   The portable core is UTF-8 C99. Modern Windows (10/11) exposes the user
//   locale through GetUserDefaultLocaleName (wide) — this adapter converts
//   tags such as L"tr-TR" / L"de-DE" to UTF-8 for the core. Windows 95 has
//   neither that API nor reliably UTF-8 fonts: its adapter uses the legacy
//   GetLocaleInfoA(LOCALE_IDEFAULTLANGUAGE) ANSI tag, and callers that must
//   draw text convert the core's UTF-8 to the ANSI code page with
//   MultiByteToWideChar(CP_ACP) at the presentation edge. The core itself
//   stays UTF-8 on every Windows version.
//
// WHAT
//   hokka_l10n_detect_system_tag(out, cap)    UTF-8 tag, "" when unknown.
//   hokka_l10n_init_from_system()             detect + switch; returns index.
//   hokka_l10n_utf8_to_ansi(utf8, out, cap)   legacy CP_ACP conversion for
//                                             GDI text; unmappable code
//                                             points become '?'. Modern wide
//                                             callers should keep UTF-8.
//
// WHERE
//   windows/main.cpp ──calls──▶ this file ──calls──▶ core/hokka_l10n.*
//
// INVARIANTS
//   - UNTESTED on a real Windows 95 guest in #238 (Linux-verified PR);
//     written against the documented Win32 surface only. Do not claim
//     Win95 support from this file alone [M:PORTABILITY].
//   - Leaf only: never calls a Goose export [M:Y8].
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8]
// ============================================================================
#include "base/localization/localization.h"

#include <windows.h>
#include <string.h>

/* Writes the user locale tag as UTF-8; returns bytes written (excl. NUL). */
extern "C" size_t hokka_l10n_detect_system_tag(char *out, size_t cap) {
    if (!out || cap == 0) return 0;
    out[0] = '\0';
#if defined(_WIN32_WINNT) && _WIN32_WINNT >= 0x0600
    wchar_t wide[64];
    int count = GetUserDefaultLocaleName(wide, 64);
    if (count > 1) {
        int written = WideCharToMultiByte(CP_UTF8, 0, wide, count - 1, out, (int)(cap - 1), NULL, NULL);
        if (written > 0) {
            out[written] = '\0';
            return (size_t)written;
        }
    }
#else
    /* Legacy path (also the Windows 95 shape): ANSI locale tag. */
    char ansi[64];
    int count = GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SNAME, ansi, 64);
    if (count > 1) {
        size_t length = (size_t)(count - 1);
        if (length >= cap) length = cap - 1;
        memcpy(out, ansi, length);
        out[length] = '\0';
        return length;
    }
#endif
    return 0;
}

/* Detects the system tag and switches the core to it. */
extern "C" int hokka_l10n_init_from_system(void) {
    char tag[64];
    if (hokka_l10n_detect_system_tag(tag, sizeof(tag)) == 0) {
        return hokka_l10n_set_locale_index(HOKKA_L10N_EN_US);
    }
    return hokka_l10n_set_locale(tag);
}

/* Converts UTF-8 to the ANSI code page for legacy GDI text. Unmappable
   characters become '?'. Returns bytes written excluding NUL. */
extern "C" size_t hokka_l10n_utf8_to_ansi(const char *utf8, char *out, size_t cap) {
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    if (!utf8 || !utf8[0]) return 0;
    wchar_t wide[512];
    int wide_count = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, 512);
    if (wide_count <= 0) return 0;
    /* Default-char substitution yields '?' through WideCharToMultiByte. */
    int written = WideCharToMultiByte(CP_ACP, 0, wide, wide_count - 1, out, (int)(cap - 1), "?", NULL);
    if (written <= 0) return 0;
    out[written] = '\0';
    return (size_t)written;
}
