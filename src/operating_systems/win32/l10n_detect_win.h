// ============================================================================
// src/operating_systems/win32/l10n_detect_win.h — Windows system-locale adapter declarations (#238)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see windows/l10n_detect_win.cpp.
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8]
// ============================================================================
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Writes the user locale tag as UTF-8; returns bytes written (excl. NUL). */
size_t hokka_l10n_detect_system_tag(char *out, size_t cap);

/* Detects the system tag and switches the core to it. */
int hokka_l10n_init_from_system(void);

/* Converts UTF-8 to the ANSI code page for legacy GDI text. */
size_t hokka_l10n_utf8_to_ansi(const char *utf8, char *out, size_t cap);

#ifdef __cplusplus
}
#endif
