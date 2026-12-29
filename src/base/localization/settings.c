// ============================================================================
// src/base/localization/settings.c — Persisted language choice implementation (#238)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/l10n_settings.h.
//
// MONOGRAPH   [M:PORTABILITY] [M:HOKKA_UI]
// ============================================================================
#include "base/localization/settings.h"

#include "base/localization/localization.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* Appends `suffix` to `base` (with '/' or '\' as the path style needs). */
static size_t append_suffix(char *buf, size_t cap, const char *base, const char *suffix) {
    if (!buf || cap == 0 || !base) return 0;
    size_t length = strlen(base);
    if (length >= cap) length = cap - 1;
    memcpy(buf, base, length);
    size_t at = length;
    for (const char *cursor = suffix; *cursor && at + 1 < cap; cursor++) buf[at++] = *cursor;
    buf[at] = '\0';
    return at;
}

size_t hokka_l10n_settings_path(char *buf, size_t cap) {
    if (!buf || cap == 0) return 0;
    buf[0] = '\0';
#ifdef _WIN32
    const char *appdata = getenv("APPDATA");
    if (appdata && appdata[0]) {
        return append_suffix(buf, cap, appdata, "\\Hokka\\language.txt");
    }
    return 0;
#else
    const char *config_home = getenv("XDG_CONFIG_HOME");
    if (config_home && config_home[0] == '/') {
        return append_suffix(buf, cap, config_home, "/hokka/language.txt");
    }
    const char *home = getenv("HOME");
    if (home && home[0] == '/') {
        return append_suffix(buf, cap, home, "/.config/hokka/language.txt");
    }
    return 0;
#endif
}

/* Resolves `path` or the default into `resolved`; returns 1 when usable. */
static int resolve_path(const char *path, char *resolved, size_t cap) {
    if (path && path[0]) {
        size_t length = strlen(path);
        if (length >= cap) length = cap - 1;
        memcpy(resolved, path, length);
        resolved[length] = '\0';
        return 1;
    }
    return hokka_l10n_settings_path(resolved, cap) > 0;
}

int hokka_l10n_settings_load(const char *path) {
    char resolved[1024];
    if (!resolve_path(path, resolved, sizeof(resolved))) return 0;
    FILE *file = fopen(resolved, "rb");
    if (!file) return 0;
    char tag[64];
    size_t count = fread(tag, 1, sizeof(tag) - 1, file);
    fclose(file);
    if (count == 0) return 0;
    tag[count] = '\0';
    /* Keep only the first line, trimmed: "tr-TR" survives any editor junk. */
    size_t length = strcspn(tag, "\r\n \t");
    tag[length] = '\0';
    if (length == 0) return 0;
    hokka_l10n_set_locale(tag);
    return 1;
}

int hokka_l10n_settings_save(const char *path) {
    char resolved[1024];
    if (!resolve_path(path, resolved, sizeof(resolved))) return 0;
    /* Best effort: create the containing directory on POSIX/Windows. */
    char directory[1024];
    size_t length = strlen(resolved);
    const char *slash = NULL;
    for (size_t i = 0; i < length; i++) {
        if (resolved[i] == '/' || resolved[i] == '\\') slash = resolved + i;
    }
    if (slash) {
        size_t dir_length = (size_t)(slash - resolved);
        if (dir_length >= sizeof(directory)) dir_length = sizeof(directory) - 1;
        memcpy(directory, resolved, dir_length);
        directory[dir_length] = '\0';
#ifdef _WIN32
        CreateDirectoryA(directory, NULL);
#else
        /* Create each path component; EEXIST is fine and fopen reports
           any real failure below. */
        char nested[1024];
        memcpy(nested, directory, dir_length + 1);
        for (size_t i = 1; i < dir_length; i++) {
            if (nested[i] == '/') {
                nested[i] = '\0';
                (void)mkdir(nested, 0700);
                nested[i] = '/';
            }
        }
        (void)mkdir(nested, 0700);
#endif
    }
    FILE *file = fopen(resolved, "wb");
    if (!file) return 0;
    const char *tag = hokka_l10n_tag_for_locale(hokka_l10n_current_locale());
    int ok = fputs(tag, file) != EOF && fputc('\n', file) != EOF;
    if (fclose(file) != 0) ok = 0;
    return ok;
}
