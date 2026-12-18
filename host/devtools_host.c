// ============================================================================
// devtools_host.c — shared DevTools host work (see devtools_host.h)
// ============================================================================
//
// WHY
//   One implementation of "save this file" and "which href was that" instead of
//   one per window system.
//
// WHAT
//   file:// URL → path, temp-file-then-rename save, net_broker overrides,
//   matching a fetched URL back to the page's href, and the file commands.
//
// WHERE
//   platform host ──▶ this file ──▶ devtools_core.c, net_broker.c
//
// INVARIANTS
//   - A failed save leaves the old file untouched.
//   - Page content is untrusted: a URL it names is never written or moved
//     unless it is a file inside the page's own folder.
//   - The only OS branches are file system calls (Windows needs wide paths).
//     SKIP: saving through a symlink replaces the link with a regular file.
//
// MONOGRAPH   [M:Y8]
// ============================================================================

#include "devtools_host.h"

#include "hokka_l10n.h"
#include "hokka_l10n_tables.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

#include "devtools_ui.h"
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
    // Never interpret a non-local authority as a relative directory.
    if (*r != '/') return 0;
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

// fopen for a UTF-8 path.
static FILE *open_path(const char *path, const char *mode) {
#ifdef _WIN32
    wchar_t wpath[4160], wmode[8];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 4160)) return NULL;
    if (!MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 8)) return NULL;
    return _wfopen(wpath, wmode);
#else
    return fopen(path, mode);
#endif
}

// Renames a file; with `replace` an existing target is overwritten.
static int move_path(const char *from, const char *to, int replace) {
#ifdef _WIN32
    wchar_t wfrom[4160], wto[4160];
    if (!MultiByteToWideChar(CP_UTF8, 0, from, -1, wfrom, 4160)) return 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, to, -1, wto, 4160)) return 0;
    return MoveFileExW(wfrom, wto, MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)) != 0;
#else
    struct stat st;
    if (!replace && stat(to, &st) == 0) return 0;
    return rename(from, to) == 0;
#endif
}

// Creates a directory (fine if it is already there).
static void make_dir(const char *path) {
#ifdef _WIN32
    wchar_t wpath[4160];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 4160)) CreateDirectoryW(wpath, NULL);
#else
    mkdir(path, 0755);
#endif
}

// Writes `len` bytes through a temp file, so a failed write leaves the old
// file (and its permissions) as it was.
static int write_path(const char *path, const char *data, size_t len) {
    char tmp[4160];
    if (snprintf(tmp, sizeof(tmp), "%s.hokka-tmp", path) >= (int)sizeof(tmp)) return 0;
    FILE *f = open_path(tmp, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, len, f) == len;
    ok = (fclose(f) == 0) && ok;
#ifndef _WIN32
    struct stat st;
    if (ok && stat(path, &st) == 0) ok = chmod(tmp, st.st_mode) == 0;   // keep permissions
#endif
    if (ok) ok = move_path(tmp, path, 1);
    if (!ok) {
#ifdef _WIN32
        wchar_t wtmp[4160];
        if (MultiByteToWideChar(CP_UTF8, 0, tmp, -1, wtmp, 4160)) DeleteFileW(wtmp);
#else
        remove(tmp);
#endif
    }
    return ok;
}

// HokkaDtApplyIo: writes a local file the page was loaded from.
static int save_file(void *ctx, const char *url, const char *data, size_t len) {
    (void)ctx;
    char path[4096];
    return file_url_to_path(url, path, sizeof(path)) && write_path(path, data, len);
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

// ----------------------------------------------------------------------------
// Explorer commands
// ----------------------------------------------------------------------------

enum { HOKKA_DT_FILE_MAX = 16 * 1024 * 1024 };

// Writes the status line and returns 0, so a refusal is one statement.
static int say(HokkaDevTools *dt, const char *what, const char *name) {
    snprintf(dt->edit_status, sizeof(dt->edit_status), "%s%s%s", what, name ? ": " : "", name ? name : "");
    return 0;
}

// Reads a whole file (up to HOKKA_DT_FILE_MAX). The caller frees; NULL on failure.
static char *read_path(const char *path, size_t *len) {
    FILE *f = open_path(path, "rb");
    if (!f) return NULL;
    char *data = NULL;
    size_t n = 0, cap = 0;
    for (;;) {
        if (n == cap) {
            cap = cap ? cap * 2 : 65536;
            char *grown = cap <= HOKKA_DT_FILE_MAX ? (char *)realloc(data, cap + 1) : NULL;
            if (!grown) { free(data); fclose(f); return NULL; }
            data = grown;
        }
        size_t got = fread(data + n, 1, cap - n, f);
        n += got;
        if (!got) break;
    }
    fclose(f);
    data[n] = '\0';
    *len = n;
    return data;
}

// True if `path` exists as a file.
static int path_exists(const char *path) {
    FILE *f = open_path(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

// The folder of a file:// page, with its trailing separator.
static int page_dir(const char *page_url, char *dir, size_t cap) {
    if (!file_url_to_path(page_url, dir, cap)) return 0;
    char *end = dir + strlen(dir);
    while (end > dir && end[-1] != '/' && end[-1] != '\\') end--;
    *end = '\0';
    return end > dir;
}

// True if `path` is a file below `dir` with no ".." step on the way.
static int inside_dir(const char *path, const char *dir) {
    size_t n = strlen(dir);
    if (strncmp(path, dir, n) != 0 || !path[n]) return 0;
    for (const char *p = path + n; *p; ) {
        size_t seg = strcspn(p, "/\\");
        if (seg == 2 && p[0] == '.' && p[1] == '.') return 0;
        p += seg;
        if (*p) p++;
    }
    return 1;
}

// A plain file name out of any path or URL: no folders, no characters that mean
// something in a path, a URL or an attribute, no leading dot.
static void safe_name(const char *from, char *out, size_t cap) {
    const char *base = from;
    size_t end = strcspn(from, "?#");
    for (size_t i = 0; i < end; i++) if (from[i] == '/' || from[i] == '\\') base = from + i + 1;
    size_t n = 0;
    for (const char *p = base; p < from + end && n + 1 < cap; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch == '.' && !n) continue;
        out[n++] = (ch < 32 || strchr("<>:\"|*%&'", ch)) ? '_' : (ch == ' ' ? '-' : (char)ch);
    }
    out[n] = '\0';
    if (!n) snprintf(out, cap, "dosya");
}

// dir + name, or name-2, name-3… so that nothing is overwritten.
static int free_path(const char *dir, const char *name, char *out, size_t cap) {
    const char *dot = strrchr(name, '.');
    int stem = dot ? (int)(dot - name) : (int)strlen(name);
    for (int i = 1; i < 1000; i++) {
        int w = i == 1 ? snprintf(out, cap, "%s%s", dir, name)
                       : snprintf(out, cap, "%s%.*s-%d%s", dir, stem, name, i, dot ? dot : "");
        if (w < 0 || (size_t)w >= cap) return 0;
        if (!path_exists(out)) return 1;
    }
    return 0;
}

// Moves a file of the page into <page folder>/.hokka-trash/.
static int trash_file(const char *dir, const char *path) {
    char bin[4160], name[256], dest[4160];
    if (snprintf(bin, sizeof(bin), "%s.hokka-trash/", dir) >= (int)sizeof(bin)) return 0;
    make_dir(bin);
    safe_name(path, name, sizeof(name));
    return free_path(bin, name, dest, sizeof(dest)) && move_path(path, dest, 0);
}

// The user's Downloads folder, with a trailing slash.
static int downloads_dir(char *out, size_t cap) {
#ifdef _WIN32
    wchar_t whome[1024];
    char home[3072];
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", whome, 1024);
    if (!n || n >= 1024 || !WideCharToMultiByte(CP_UTF8, 0, whome, -1, home, sizeof(home), NULL, NULL)) return 0;
#else
    const char *home = getenv("HOME");
    if (!home || !home[0]) return 0;
#endif
    int w = snprintf(out, cap, "%s/Downloads/", home);
    if (w < 0 || (size_t)w >= cap) return 0;
    make_dir(out);
    return 1;
}

// The bytes behind a URL the page names. A remote page cannot make DevTools
// read the disk, and a local page only reaches local hosts. Caller frees.
static char *fetch_url(const char *page_url, const char *href, size_t *len, HokkaDtResolve resolve) {
    char abs[4096], path[4096];
    if (!resolve || !resolve(page_url, href, abs, sizeof(abs))) return NULL;
    if (strncmp(abs, "file://", 7) == 0) {
        // Resolution can discard an invalid page filename. Validate both URLs.
        if (!file_url_to_path(page_url, path, sizeof(path)) ||
            !file_url_to_path(abs, path, sizeof(path))) {
            return NULL;
        }
        return read_path(path, len);
    }
    HokkaFetchResult res = hokka_net_fetch(abs, strncmp(page_url, "http", 4) == 0 ? HOKKA_NET_PUBLIC
                                                                                  : HOKKA_NET_LOCAL_ONLY, NULL);
    char *copy = NULL;
    if (res.ok && res.data && res.len <= HOKKA_DT_FILE_MAX && (copy = (char *)malloc(res.len + 1)) != NULL) {
        memcpy(copy, res.data, res.len);
        copy[res.len] = '\0';
        *len = res.len;
    }
    hokka_net_free(&res);
    return copy;
}

// Path of the page's own file behind a source or asset, if it has one.
static int target_path(const HokkaDevTools *dt, const char *page_url, int target, int idx, char *dir,
                       char *path, size_t cap, HokkaDtResolve resolve) {
    char abs[4096];
    const char *url = NULL;
    if (!page_dir(page_url, dir, cap)) return 0;
    if (target == HOKKA_DT_TARGET_SOURCE && (uint32_t)idx < dt->source_count) url = dt->sources[idx].res_url;
    else if (target == HOKKA_DT_TARGET_ASSET && (uint32_t)idx < dt->asset_count && resolve &&
             resolve(page_url, dt->assets[idx].url, abs, sizeof(abs))) url = abs;
    return url && file_url_to_path(url, path, cap) && inside_dir(path, dir);
}

// Export: a copy in Downloads, never over an existing file.
static int export_target(HokkaDevTools *dt, const char *page_url, int target, int idx, HokkaDtResolve resolve) {
    size_t len = 0;
    char *owned = NULL, name[256], dir[3100], path[4160];
    const char *data = NULL;
    if (target == HOKKA_DT_TARGET_SOURCE && (uint32_t)idx < dt->source_count) {
        safe_name(dt->sources[idx].name, name, sizeof(name));
        data = hokka_devtools_source_text(dt, idx, &len, NULL);
        if (!data && dt->sources[idx].url[0]) data = owned = fetch_url(page_url, dt->sources[idx].url, &len, resolve);
    } else if (target == HOKKA_DT_TARGET_ASSET && (uint32_t)idx < dt->asset_count) {
        safe_name(dt->assets[idx].url, name, sizeof(name));
        data = owned = fetch_url(page_url, dt->assets[idx].url, &len, resolve);
    }
    int ok = data && downloads_dir(dir, sizeof(dir)) && free_path(dir, name, path, sizeof(path)) &&
             write_path(path, data, len);
    free(owned);
    if (!ok) return say(dt, "Dışa aktarılamadı", NULL);
    safe_name(path, name, sizeof(name));
    say(dt, "İndirilenler'e kaydedildi", name);
    return 0;
}

// Puts `html` at the end of <head> or <body> (or of the file if neither is written).
static int doc_insert(HokkaDevTools *dt, const char *where, const char *html) {
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        if (dt->dom_nodes[i].kind != 1 || strcmp(dt->dom_nodes[i].tag, where) != 0) continue;
        if (hokka_devtools_element_edit(dt, (int)i, HOKKA_DT_ELEM_ADD_CHILD, html)) return 1;
        break;
    }
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, hokka_devtools_doc_source(dt));
    return eb && hokka_devtools_edit_replace(eb, eb->len, 0, html, strlen(html));
}

// Lower-case extension of a file name ("" if none).
static void name_ext(const char *name, char *out, size_t cap) {
    const char *dot = strrchr(name, '.');
    size_t n = 0;
    for (const char *p = dot ? dot + 1 : ""; *p && n + 1 < cap; p++) out[n++] = (char)tolower((unsigned char)*p);
    out[n] = '\0';
}

// The tag that loads `name`, and where it belongs. Returns 0 for kinds that
// are only copied (fonts, data).
static int tag_for(const char *name, char *html, size_t cap, const char **where) {
    char ext[12], spaced[16];
    name_ext(name, ext, sizeof(ext));
    snprintf(spaced, sizeof(spaced), " %s ", ext);
    *where = "body";
    if (strcmp(ext, "css") == 0) {
        *where = "head";
        snprintf(html, cap, "<link rel=\"stylesheet\" href=\"%s\">\n", name);
    } else if (strcmp(ext, "js") == 0) snprintf(html, cap, "<script src=\"%s\"></script>\n", name);
    else if (strstr(" png jpg jpeg gif webp svg bmp ico avif ", spaced)) snprintf(html, cap, "<img src=\"%s\" alt=\"\">\n", name);
    else if (strstr(" mp4 webm mov ", spaced)) snprintf(html, cap, "<video controls src=\"%s\"></video>\n", name);
    else if (strstr(" mp3 wav ogg m4a flac ", spaced)) snprintf(html, cap, "<audio controls src=\"%s\"></audio>\n", name);
    else return 0;
    return ext[0] != '\0';
}

// New file next to a local page; stylesheets and scripts are linked into it.
static int new_file(HokkaDevTools *dt, const char *page_url, const char *typed) {
    char dir[4096], name[200], path[4160], ext[12], body[256], html[300];
    if (!page_dir(page_url, dir, sizeof(dir))) return say(dt, hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_NEW_FILE_LOCAL_ONLY), NULL);
    safe_name(typed ? typed : "", name, sizeof(name));
    name_ext(name, ext, sizeof(ext));
    if (strcmp(ext, "css") && strcmp(ext, "js") && strcmp(ext, "html") && strcmp(ext, "txt") &&
        strcmp(ext, "json") && strcmp(ext, "md") && strcmp(ext, "svg"))
        return say(dt, "Uzantı .css, .js, .html, .txt, .json, .md veya .svg olmalı", NULL);
    if (snprintf(path, sizeof(path), "%s%s", dir, name) >= (int)sizeof(path)) return 0;
    if (path_exists(path)) return say(dt, "Bu adda dosya zaten var", name);
    body[0] = '\0';
    if (strcmp(ext, "css") == 0) snprintf(body, sizeof(body), "/* %s */\n", name);
    if (strcmp(ext, "js") == 0) snprintf(body, sizeof(body), "// %s\n", name);
    if (strcmp(ext, "html") == 0) snprintf(body, sizeof(body), "<!doctype html>\n<title>%s</title>\n", name);
    if (!write_path(path, body, strlen(body))) return say(dt, "Dosya yazılamadı", name);
    const char *where;
    if ((strcmp(ext, "css") && strcmp(ext, "js")) || !tag_for(name, html, sizeof(html), &where)) {
        say(dt, "Oluşturuldu", name);
        return 0;
    }
    if (!doc_insert(dt, where, html)) return say(dt, "Oluşturuldu ama sayfaya bağlanamadı", name);
    snprintf(dt->edit_active, sizeof(dt->edit_active), "%s", name);
    return hokka_devtools_host_apply(dt, page_url);
}

// Import: a local page gets a copy of the file and a tag that loads it; HTML
// is pasted into the page. A remote page can only take text, for the session.
static int import_file(HokkaDevTools *dt, const char *page_url, const char *from) {
    size_t len = 0;
    char name[200], ext[12], dir[4096], path[4160], html[300];
    char *data = read_path(from, &len);
    if (!data) return say(dt, "Dosya okunamadı (en fazla 16 MB)", from);
    safe_name(from, name, sizeof(name));
    name_ext(name, ext, sizeof(ext));
    int is_html = strcmp(ext, "html") == 0 || strcmp(ext, "htm") == 0;
    int local = page_dir(page_url, dir, sizeof(dir));
    const char *where = "body";
    int ok = 0;
    if (is_html) {
        ok = doc_insert(dt, "body", data);
    } else if (local) {
        int has_tag = tag_for(name, html, sizeof(html), &where);
        ok = free_path(dir, name, path, sizeof(path)) && write_path(path, data, len);
        if (ok) safe_name(path, name, sizeof(name));        // the copy may have been renamed
        if (ok && !has_tag) { free(data); say(dt, "Sayfanın klasörüne kopyalandı", name); return 0; }
        ok = ok && tag_for(name, html, sizeof(html), &where) && doc_insert(dt, where, html);
    } else if (strcmp(ext, "css") == 0 || strcmp(ext, "js") == 0) {
        const char *tag = ext[0] == 'c' ? "style" : "script";
        char *wrapped = (char *)malloc(len + 32);
        if (wrapped) {
            snprintf(wrapped, len + 32, "<%s>\n%s\n</%s>\n", tag, data, tag);
            ok = doc_insert(dt, ext[0] == 'c' ? "head" : "body", wrapped);
            free(wrapped);
        }
    } else {
        free(data);
        return say(dt, "Uzak sayfaya yalnız HTML, CSS ve JS eklenebilir", NULL);
    }
    free(data);
    if (!ok) return say(dt, "Sayfaya eklenemedi", name);
    return hokka_devtools_host_apply(dt, page_url);
}

// Replace: the chosen file's content becomes the target's.
static int replace_target(HokkaDevTools *dt, const char *page_url, int target, int idx, const char *from,
                          HokkaDtResolve resolve) {
    size_t len = 0;
    char *data = read_path(from, &len), dir[4096], path[4096];
    if (!data) return say(dt, "Dosya okunamadı (en fazla 16 MB)", from);
    int result = 0;
    if (target == HOKKA_DT_TARGET_SOURCE) {
        HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, idx);
        if (!eb || memchr(data, '\0', len) || !hokka_devtools_edit_replace(eb, 0, eb->len, data, len))
            say(dt, "Bu kaynak değiştirilemiyor", NULL);
        else result = hokka_devtools_host_apply(dt, page_url);
    } else if (target_path(dt, page_url, target, idx, dir, path, sizeof(path), resolve)) {
        // The old file goes to the trash first, so a replace can be taken back.
        if (path_exists(path) && !trash_file(dir, path)) say(dt, "Eski dosya taşınamadı", NULL);
        else if (!write_path(path, data, len)) say(dt, "Dosya yazılamadı", NULL);
        else { say(dt, "Değiştirildi (eskisi .hokka-trash içinde)", NULL); result = 1; }
    } else {
        say(dt, "Yalnız sayfanın klasöründeki dosyalar değiştirilebilir", NULL);
    }
    free(data);
    return result;
}

// Removes the <style>/<script> element whose body is the inline source `idx`.
static int delete_inline(HokkaDevTools *dt, const char *page_url, int idx) {
    const HokkaDtSourceFile *sf = &dt->sources[idx];
    const char *tag = sf->is_css ? "style" : "script";
    size_t len = 0;
    const char *html = hokka_devtools_source_text(dt, hokka_devtools_doc_source(dt), &len, NULL);
    for (uint32_t i = 0; html && sf->code && i < dt->dom_count; i++) {
        HokkaDtSrcRange r;
        if (dt->dom_nodes[i].kind != 1 || strcmp(dt->dom_nodes[i].tag, tag) != 0) continue;
        if (!hokka_devtools_source_range(dt, html, len, (int)i, &r)) continue;
        size_t a = r.open_end, b = r.close_start;
        while (a < b && isspace((unsigned char)html[a])) a++;
        while (b > a && isspace((unsigned char)html[b - 1])) b--;
        const char *code = sf->code;
        size_t c = 0, n = sf->code_len;
        while (c < n && isspace((unsigned char)code[c])) c++;
        while (n > c && isspace((unsigned char)code[n - 1])) n--;
        if (b - a != n - c || memcmp(html + a, code + c, b - a) != 0) continue;
        if (!hokka_devtools_element_edit(dt, (int)i, HOKKA_DT_ELEM_DELETE, NULL)) return 0;
        return hokka_devtools_host_apply(dt, page_url);
    }
    return say(dt, "Blok HTML içinde bulunamadı", NULL);
}

// Takes the <link>/<script> that loaded source `idx` out of the HTML.
static int remove_loader(HokkaDevTools *dt, const char *page_url, int idx) {
    const HokkaDtSourceFile *sf = &dt->sources[idx];
    char want[560];
    snprintf(want, sizeof(want), "%s=\"%s\"", sf->is_css ? "href" : "src", sf->url);
    for (uint32_t i = 0; sf->url[0] && i < dt->dom_count; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind != 1 || strcmp(dn->tag, sf->is_css ? "link" : "script") != 0 || !strstr(dn->attr_summary, want))
            continue;
        return hokka_devtools_element_edit(dt, (int)i, HOKKA_DT_ELEM_DELETE, NULL) &&
               hokka_devtools_host_apply(dt, page_url);
    }
    return 0;
}

// Delete: an inline block leaves the HTML; a file moves to .hokka-trash, and a
// stylesheet or script takes its tag with it.
static int delete_target(HokkaDevTools *dt, const char *page_url, int target, int idx, HokkaDtResolve resolve) {
    char dir[4096], path[4096], name[200];
    if (target == HOKKA_DT_TARGET_SOURCE && (uint32_t)idx < dt->source_count) {
        const HokkaDtSourceFile *sf = &dt->sources[idx];
        if (sf->is_inline) return delete_inline(dt, page_url, idx);
        if (sf->is_html) return say(dt, "Açık sayfanın kendisi silinmez", NULL);
    }
    if (!target_path(dt, page_url, target, idx, dir, path, sizeof(path), resolve) || !trash_file(dir, path))
        return say(dt, "Yalnız sayfanın klasöründeki dosyalar silinebilir", NULL);
    if (target == HOKKA_DT_TARGET_SOURCE) {
        hokka_devtools_forget_resource(dt, dt->sources[idx].res_url);
        (void)remove_loader(dt, page_url, idx);
    }
    safe_name(path, name, sizeof(name));
    say(dt, "Silindi (.hokka-trash içinde)", name);
    return 1;
}

int hokka_devtools_host_file(HokkaDevTools *dt, const char *page_url, int cmd, int target, int idx,
                             const char *text, HokkaDtResolve resolve) {
    if (!dt || !page_url || idx < 0) return 0;
    if (cmd == HOKKA_DT_FILE_EXPORT) return export_target(dt, page_url, target, idx, resolve);
    // Everything else rewrites and reloads the page: unsaved typing comes first.
    if (hokka_devtools_dirty_count(dt)) return say(dt, "Önce Ctrl+S: kaydedilmemiş değişiklik var", NULL);
    char from[1024] = "";
    if (text) {                                           // a pasted path may be quoted
        size_t n = strlen(text);
        if (n >= 2 && text[0] == '"' && text[n - 1] == '"') { text++; n -= 2; }
        if (n >= sizeof(from)) return say(dt, "Yol çok uzun", NULL);
        memcpy(from, text, n);
        from[n] = '\0';
    }
    switch (cmd) {
    case HOKKA_DT_FILE_NEW:     return new_file(dt, page_url, from);
    case HOKKA_DT_FILE_IMPORT:  return from[0] ? import_file(dt, page_url, from) : 0;
    case HOKKA_DT_FILE_REPLACE: return from[0] ? replace_target(dt, page_url, target, idx, from, resolve) : 0;
    case HOKKA_DT_FILE_DELETE:  return delete_target(dt, page_url, target, idx, resolve);
    default:                    return 0;
    }
}
