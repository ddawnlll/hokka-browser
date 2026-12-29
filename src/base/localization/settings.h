// ============================================================================
// src/base/localization/settings.h — Persisted language choice (#238)
// ============================================================================
//
// WHY
//   Runtime switching must survive a restart, and every shell must agree on
//   where the choice lives. One small file, written by the shared code,
//   read by every shell: "<config-dir>/hokka/language.txt" holding the
//   canonical tag ("tr-TR\n"). No XML, no registry, no JSON at runtime.
//
// WHAT
//   hokka_l10n_settings_path(buf, cap)   default path under XDG_CONFIG_HOME
//                                        or ~/.config (POSIX/BSD/macOS/Linux).
//   hokka_l10n_settings_load(path)       reads the tag and switches the core;
//                                        returns 1 when a file was applied.
//   hokka_l10n_settings_save(path)       writes the active locale's tag.
//
// WHERE
//   shells ──calls──▶ this file (host/l10n_settings.c)
//   windows/main.cpp ──calls──▶ default path (%APPDATA%\Hokka\language.txt)
//
// INVARIANTS
//   - Missing/corrupt file is not an error: load returns 0 and the caller
//     falls back to system detection, then English.
//   - Leaf file IO only; never calls Goose [M:Y8]; no heap allocation.
//
// MONOGRAPH   [M:PORTABILITY] [M:HOKKA_UI]
// ============================================================================
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Default settings path into `buf`; returns bytes written (excl. NUL). */
size_t hokka_l10n_settings_path(char *buf, size_t cap);

/* Loads the persisted tag at `path` (NULL = default path) and switches the
   core locale. Returns 1 when a tag was applied, 0 otherwise. */
int hokka_l10n_settings_load(const char *path);

/* Persists the active locale tag at `path` (NULL = default path).
   Returns 1 on success. */
int hokka_l10n_settings_save(const char *path);

#ifdef __cplusplus
}
#endif
