// ============================================================================
// devtools_host.c — shared DevTools host work (see devtools_host.h)
// ============================================================================
//
// WHY
//   One implementation of "save this file" and "which href was that" instead of
//   one per window system.
//
// WHAT
//   file:// URL → path, temp-file-then-rename save, net_broker overrides, and
//   matching a fetched URL back to the page's href.
//
// WHERE
//   platform host ──▶ this file ──▶ devtools_core.c, net_broker.c
//
// INVARIANTS
//   - A failed save leaves the old file untouched.
//   - The only OS branch is the file system call (Windows needs wide paths).
//     SKIP: saving through a symlink replaces the link with a regular file.
//
// MONOGRAPH   [M:Y8]
// ============================================================================

#include "devtools_host.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "hokka_core.h"
#include "net_broker.h"

// Value of one hex digit, or -1.
static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decodes a file:// URL (query and fragment dropped) into a UTF-8 path.
// Returns 0 if it is not a local file URL or does not fit.
static int file_url_to_path(const char *url, char *out, size_t cap) {
    if (strncmp(url, "file://", 7) != 0) return 0;
    const char *r = url + 7;
    if (strncmp(r, "localhost/", 10) == 0) r += 9;
#ifdef _WIN32
    if (r[0] == '/' && r[1] && r[2] == ':') r++;                  // "/C:/x" → "C:/x"
#endif
    size_t n = 0;
    for (; *r && *r != '?' && *r != '#'; r++) {
        char c = *r;
        if (c == '%' && hex_value(r[1]) >= 0 && hex_value(r[2]) >= 0) {
            c = (char)(hex_value(r[1]) * 16 + hex_value(r[2]));
            r += 2;
            if (!c) return 0;                                     // %00 would cut the path
        }
        if (n + 1 >= cap) return 0;
        out[n++] = c;
    }
    out[n] = '\0';
    return n > 0;
}

// HokkaDtApplyIo: writes a local file the page was loaded from, through a temp
// file so a failed write never leaves half a page on disk.
static int save_file(void *ctx, const char *url, const char *data, size_t len) {
    (void)ctx;
    char path[4096], tmp[4112];
    if (!file_url_to_path(url, path, sizeof(path))) return 0;
    snprintf(tmp, sizeof(tmp), "%s.hokka-tmp", path);
#ifdef _WIN32
    wchar_t wpath[4096], wtmp[4112];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 4096)) return 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, tmp, -1, wtmp, 4112)) return 0;
    FILE *f = _wfopen(wtmp, L"wb");
#else
    FILE *f = fopen(tmp, "wb");
#endif
    if (!f) return 0;
    int ok = fwrite(data, 1, len, f) == len;
    ok = (fclose(f) == 0) && ok;
#ifdef _WIN32
    if (ok) ok = MoveFileExW(wtmp, wpath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(wtmp);
#else
    struct stat st;
    if (ok && stat(path, &st) == 0) ok = chmod(tmp, st.st_mode) == 0;   // keep permissions
    if (ok) ok = rename(tmp, path) == 0;
    if (!ok) remove(tmp);
#endif
    return ok;
}

// HokkaDtApplyIo: serves a remote URL from the edit for this session.
static int set_override(void *ctx, const char *url, const char *data, size_t len) {
    (void)ctx;
    return hokka_net_set_override(url, data, len);
}

int hokka_devtools_host_apply(HokkaDevTools *dt, const char *page_url) {
    HokkaDtApplyIo io = { NULL, save_file, set_override };
    return hokka_devtools_apply(dt, page_url ? page_url : "", &io);
}

void hokka_devtools_host_clear_overrides(HokkaDevTools *dt) {
    hokka_net_set_override(NULL, NULL, 0);
    hokka_devtools_clear_overrides(dt);
}

void hokka_devtools_host_note_resource(HokkaDevTools *dt, const char *page_url, int css,
                                       const char *url, const void *data, size_t len,
                                       HokkaDtResolve resolve) {
    if (!dt || !page_url || !url || !data || !len || !resolve) return;
    uint32_t n = css ? hokka_ext_css_count() : hokka_script_count();
    for (uint32_t i = 0; i < n; i++) {
        int64_t hlen = 0;
        const uint8_t *href = css ? hokka_ext_css_href(i, &hlen) : hokka_script_src(i, &hlen);
        char raw[2048], abs[4096];
        if (!href || hlen <= 0 || (size_t)hlen >= sizeof(raw)) continue;
        memcpy(raw, href, (size_t)hlen);
        raw[hlen] = '\0';
        if (!resolve(page_url, raw, abs, sizeof(abs)) || strcmp(abs, url) != 0) continue;
        hokka_devtools_set_resource(dt, page_url, raw, url, (const char *)data, len);
    }
}
