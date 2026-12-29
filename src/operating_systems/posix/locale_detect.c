// ============================================================================
// src/operating_systems/posix/locale_detect.c — POSIX system-locale detection adapter (#238)
// ============================================================================
//
// WHY
//   The portable core (core/hokka_l10n.{h,c}) is OS-free C99. Each family
//   supplies only the system tag: POSIX (Linux, macOS, OpenBSD, NetBSD,
//   FreeBSD) reads LANGUAGE, then LC_ALL, LC_MESSAGES, LANG, in that order.
//   Nothing here touches Goose [M:Y8]; shells call it once at startup.
//
// WHAT
//   hokka_l10n_detect_system_tag(out, cap): first non-empty variable value,
//   cut at the first ':' (LANGUAGE is a priority list) and returned as-is.
//   The core resolves the tag (en fallback included), so "tr_TR.UTF-8",
//   "de_DE@euro", "C", and "" all behave sensibly.
//
// WHERE
//   src/operating_systems/linux/main.c, src/operating_systems/cocoa/main.m ──calls──▶ this file
//   windows/l10n_detect_win.cpp ──same role for modern Windows / Win95──▶
//
// INVARIANTS
//   - Leaf only, no allocation, no locale.setlocale side effects.
//   - Returns the byte count written (excluding NUL); 0 when no variable
//     is set (caller keeps the English fallback).
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8]
// ============================================================================
#include "base/localization/localization.h"

#include <stdlib.h>
#include <string.h>

/* Copies the system locale tag into `out`; returns bytes written. */
size_t hokka_l10n_detect_system_tag(char *out, size_t cap) {
    static const char *const k_variables[] = {
        "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG",
    };
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    for (size_t i = 0; i < sizeof(k_variables) / sizeof(k_variables[0]); i++) {
        const char *value = getenv(k_variables[i]);
        if (!value || !value[0]) continue;
        size_t length = strcspn(value, ":");
        if (length == 0) continue;
        if (length >= cap) length = cap - 1;
        memcpy(out, value, length);
        out[length] = '\0';
        return length;
    }
    return 0;
}

/* Detects the system tag and switches the core to it. Returns the
   resolved locale index (English when nothing is set). */
int hokka_l10n_init_from_system(void) {
    char tag[64];
    if (hokka_l10n_detect_system_tag(tag, sizeof(tag)) == 0) {
        return hokka_l10n_set_locale_index(HOKKA_L10N_EN_US);
    }
    return hokka_l10n_set_locale(tag);
}
