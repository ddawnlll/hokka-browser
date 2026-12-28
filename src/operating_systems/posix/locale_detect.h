// ============================================================================
// src/operating_systems/posix/locale_detect.h — POSIX system-locale detection (#238)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/l10n_detect_posix.c.
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8]
// ============================================================================
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Copies the system locale tag into `out`; returns bytes written. */
size_t hokka_l10n_detect_system_tag(char *out, size_t cap);

/* Detects the system tag and switches the core to it. */
int hokka_l10n_init_from_system(void);

#ifdef __cplusplus
}
#endif
