// ============================================================================
// src/base/localization/localization.h — Portable C99 localization core (#238)
// ============================================================================
//
// WHY
//   Hokka's UI strings were hardcoded per shell and mostly Turkish, so the
//   language could never change at runtime. This core is the one place that
//   resolves a semantic ID to display text. It is plain C99 with fixed-width
//   types and no OS headers, so the same object serves Goose (through the
//   leaf bridge in core/hokka_l10n.c), POSIX shells, modern Windows, macOS,
//   the BSDs, and a future Windows 95 build whose adapter converts the
//   UTF-8 result to the ANSI code page. No ICU, no gettext, no runtime JSON.
//
// WHAT
//   - Locales: en-US (fallback), tr-TR, de-DE. Language tags are matched by
//     primary subtag, case-insensitively ("tr", "tr-TR", "TR_tr" all work).
//   - Lookup by the generated numeric ID is O(1); lookup by semantic name
//     is a binary search over the sorted generated name table.
//   - Ordinary lookup returns a borrowed pointer into the immutable
//     generated tables: zero heap allocations, thread-safe for concurrent
//     readers. Switching swaps one atomic-bytes locale index.
//   - Parameterized messages use {name} placeholders; plural messages use
//     {name, plural, one {...} other {...}} with # as the number. Formatting
//     writes into a caller buffer (no heap, bounded).
//   - System detection lives in the POSIX/Windows adapters
//     (host/l10n_detect_posix.c, windows/l10n_detect_win.cpp); this core
//     only parses and resolves tags.
//
// WHERE
//   host shells / Goose leaf bridge ──calls──▶ this file (core/hokka_l10n.c)
//   scripts/gen-l10n-tables.py ──generates──▶ core/hokka_l10n_tables.h
//   i18n/catalogs/*.json ──source──▶ generated tables (never parsed at runtime)
//
// INVARIANTS
//   - Generated tables are immutable UTF-8; the core never mutates them.
//   - Unknown IDs/names resolve to the English text, then to the ID name
//     itself, so a missing translation can never crash or print NULL.
//   - Switching locale never allocates and never invalidates borrowed
//     pointers (old-locale strings stay valid forever).
//   - No re-entry into Goose: every function here is a leaf [M:Y8].
//
// MONOGRAPH   [M:PORTABILITY] [M:Y8] [M:HOKKA_UI]
// ============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Locale indices. The generated table order must match these values. */
enum {
    HOKKA_L10N_EN_US = 0,
    HOKKA_L10N_TR_TR = 1,
    HOKKA_L10N_DE_DE = 2,
    HOKKA_L10N_LOCALE_COUNT = 3
};

/* Resolved language for a requested tag: a HOKKA_L10N_* index. */
int hokka_l10n_locale_for_tag(const char *tag);

/* Canonical tag for a locale index ("en-US", "tr-TR", "de-DE"), or "en-US". */
const char *hokka_l10n_tag_for_locale(int locale);

/* Short name for a locale index ("en", "tr", "de"), or "en". */
const char *hokka_l10n_short_for_locale(int locale);

/* Active locale index. Starts at HOKKA_L10N_EN_US. */
int hokka_l10n_current_locale(void);

/* Switches the active locale by tag ("tr-TR") or short name ("tr").
   Returns the resolved locale index; unknown tags fall back to English.
   Thread-safe with concurrent lookups; never allocates. */
int hokka_l10n_set_locale(const char *tag);

/* Switches by locale index; out-of-range values fall back to English. */
int hokka_l10n_set_locale_index(int locale);

/* Largest valid message ID (inclusive), or -1 when the table is empty. */
int hokka_l10n_message_count(void);

/* Borrowed UTF-8 text for message `id` in the active locale (English
   fallback, then the semantic name). Never NULL, never allocates. */
const char *hokka_l10n_text(int id);

/* Same, in an explicit locale index. */
const char *hokka_l10n_text_in(int id, int locale);

/* Semantic name ("chrome.settings") for message `id`, or "" if invalid. */
const char *hokka_l10n_name(int id);

/* Message ID for a semantic name, or -1 when unknown. Binary search. */
int hokka_l10n_id_for_name(const char *name);

/* Borrowed UTF-8 text for a semantic name in the active locale. */
const char *hokka_l10n_text_for_name(const char *name);

/* One format argument: a named string or integer value. */
typedef struct {
    const char *name;        /* placeholder name, e.g. "used" */
    const char *text_value;  /* when non-NULL, substituted for {name} */
    int64_t int_value;       /* substituted for {name} and plural selector */
} HokkaL10nArg;

/* Formats message `id` with `args` into `out` (NUL-terminated, cut at a
   UTF-8 boundary when too small). Returns bytes written excluding NUL,
   or -1 on bad arguments. Plural form is chosen by the integer argument
   of the same name (en/de: one iff == 1; tr: always "other"). */
int hokka_l10n_format(int id, const HokkaL10nArg *args, int arg_count,
                      char *out, size_t out_cap);

/* Formats a semantic name; same contract as hokka_l10n_format. */
int hokka_l10n_format_name(const char *name, const HokkaL10nArg *args, int arg_count,
                           char *out, size_t out_cap);

/* Formats a plural integer message where # is `number`. Convenience for
   the common "{count, plural, one {# tab} other {# tabs}}" shape. */
int hokka_l10n_format_count(int id, int64_t number, char *out, size_t out_cap);

/* ---- Goose leaf bridge (core/hokka_l10n.c) ------------------------------
   Goose addresses strings by (pointer, length) slices, not NUL-terminated
   C strings, so these take explicit lengths. All are leaves [M:Y8]. */

/* Copies the active-locale text for `id` into `out` (cap bytes). Returns
   the byte length (may exceed cap; then `out` holds a UTF-8-safe prefix). */
int64_t hokka_l10n_copy(int32_t id, uint8_t *out, int64_t cap);

/* Locale index for a BCP-47-ish tag slice ("tr-TR.UTF-8" works). */
int32_t hokka_l10n_locale_for_tag_bytes(const uint8_t *tag, int64_t len);

/* Sets the active locale from a tag slice; returns the resolved index. */
int32_t hokka_l10n_set_locale_bytes(const uint8_t *tag, int64_t len);

/* Active locale index (same as hokka_l10n_current_locale). */
int32_t hokka_l10n_current_locale_i32(void);

#ifdef __cplusplus
}
#endif
