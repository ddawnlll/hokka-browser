// ============================================================================
// host/net_broker.c — HTTP/HTTPS & local file network broker (libcurl / WinHTTP)
// ============================================================================
//
// WHY
//   Provides Hokka's host-side network broker using mature platform TLS and
//   HTTP (libcurl + OpenSSL on Linux, libcurl + SecureTransport on macOS,
//   WinHTTP + Schannel on Windows) with strict scheme filtering, redirect
//   limits, size caps, and cancellation. On Windows redirects are followed
//   manually so scheme/LOCAL_ONLY policy is enforced at every hop.
//
// WHAT
//   Implements hokka_net_fetch(), hokka_net_fetch_ex(), hokka_net_free(), and
//   DevTools observer/blocking/throttling hooks for http://, https://, and
//   file:// URLs under HOKKA_NET_LOCAL_ONLY or HOKKA_NET_PUBLIC policy, plus
//   up to 16 URL overrides that serve DevTools-edited bytes (GET only).
//
// WHERE
//   cli/hokka_cli.c, macos/main.m, windows/main.cpp, host/v8-host ──▶ net_broker.c
//
// INVARIANTS
//   - Rejects non-http(s)/file schemes (javascript:, ftp:, data:, etc.).
//   - LOCAL_ONLY rejects HTTP userinfo before trusting a loopback host prefix.
//   - Policy errors omit raw paths, file, content, filesystem and view-source URLs, inline documents, scripts, blob handles,
//     phone, chat, email and payment recipients, invoices, SMS/MMS bodies, geo: coordinates, overlong URLs, potential credentials,
//     SMB/CIFS/NFS/AFP and WebDAV shares, SSH/SCP/SFTP and rsync paths, repository URLs over SSH,
//     PostgreSQL, MySQL, MSSQL and SQLite URLs with or without drivers,
//     Redis and MongoDB URLs, local and IMAP mailbox paths,
//     POP3 message selectors, mail message and content IDs,
//     OTP provisioning and migration URLs, path assignments,
//     malformed UTF-8, ASCII or C1 controls, line breaks, invisible break
//     controls, wrapped private targets obscured by joiners, combining grapheme joiners, Hangul fillers, invisible operators,
//     bidi or legacy formatting controls.
//   - hokka: is never served, not even by a DevTools override: the chrome
//     document is bundled in the binary (#197) [M:I9].
//   - Wrapped private targets stay hidden after any non-scheme character,
//     even with spaces or Braille blanks inside schemes.
//   - Never open a truncated file path (encoded NUL or buffer overflow).
//   - Local bodies must match their measured size and end at clean EOF.
//   - POSIX local fetches accept only regular files and never wait for FIFO writers.
//   - Never echo decoded paths: percent escapes can introduce control bytes.
//   - Caps response body at 16 MiB and redirects at 10 hops.
//   - TLS verification is never disabled (curl VERIFYPEER/VERIFYHOST on Unix;
//     WinHTTP's default Schannel certificate validation on Windows).
//   - Observer callbacks are strictly leaf C and never call Goose [M:Y8].
//
// MONOGRAPH   [M:M2] [M:Y8] [M:0.5.2§4.1] [M:0.5.2§12.1]
// ============================================================================

#include "net_broker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
static SRWLOCK g_override_lock = SRWLOCK_INIT;
#define OVERRIDE_LOCK()   AcquireSRWLockExclusive(&g_override_lock)
#define OVERRIDE_UNLOCK() ReleaseSRWLockExclusive(&g_override_lock)
#else
#include <fcntl.h>
#include <pthread.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
static pthread_mutex_t g_override_lock = PTHREAD_MUTEX_INITIALIZER;
#define OVERRIDE_LOCK()   pthread_mutex_lock(&g_override_lock)
#define OVERRIDE_UNLOCK() pthread_mutex_unlock(&g_override_lock)
#endif

static HokkaNetObserverFn g_net_observer = NULL;
static void              *g_net_observer_ctx = NULL;
static char               g_block_pattern[512] = {0};
static uint32_t           g_added_latency_ms = 0;
static int                g_net_offline = 0;

// Registers or clears the DevTools network observer callback [M:Y8].
void hokka_net_set_observer(HokkaNetObserverFn fn, void *ctx) {
    g_net_observer = fn;
    g_net_observer_ctx = ctx;
}

// Sets a URL substring block pattern (NULL or empty string clears blocking).
void hokka_net_set_block_pattern(const char *substr_or_null) {
    if (!substr_or_null || !substr_or_null[0]) {
        g_block_pattern[0] = '\0';
        return;
    }
    snprintf(g_block_pattern, sizeof(g_block_pattern), "%s", substr_or_null);
}

// Configures synthetic added latency (ms) and offline simulation flag.
void hokka_net_set_throttle_ms(uint32_t added_latency_ms, int offline) {
    g_added_latency_ms = added_latency_ms;
    g_net_offline = offline ? 1 : 0;
}

// DevTools edit overrides: GET of exactly such a URL returns these bytes. Set
// on the UI thread, read on fetch workers, hence the lock.
#define NET_OVERRIDE_CAP 16
static struct { char *url; uint8_t *data; size_t len; } g_overrides[NET_OVERRIDE_CAP];

// Content type of an override, from the URL's extension (query ignored).
static const char *override_type(const char *url) {
    size_t n = strcspn(url, "?#");
    if (n >= 4 && strncmp(url + n - 4, ".css", 4) == 0) return "text/css; charset=utf-8";
    if (n >= 3 && strncmp(url + n - 3, ".js", 3) == 0) return "text/javascript; charset=utf-8";
    if (n >= 4 && strncmp(url + n - 4, ".mjs", 4) == 0) return "text/javascript; charset=utf-8";
    return "text/html; charset=utf-8";
}

// Match a lowercase ASCII scheme or transport prefix, independent of locale.
static int has_url_scheme(const char *url, const char *scheme) {
    for (int i = 0; scheme[i]; i++) {
        char c = url[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != scheme[i]) return 0;
    }
    return 1;
}

// Serves `url` from `data` (copied) until replaced; url == NULL clears all.
// Returns 0 if memory ran out, the table is full, or `url` is a hokka: URL.
int hokka_net_set_override(const char *url, const void *data, size_t len) {
    if (url && url[0] && has_url_scheme(url, "hokka:")) return 0;
    if (!url || !url[0]) {
        OVERRIDE_LOCK();
        for (int i = 0; i < NET_OVERRIDE_CAP; i++) {
            free(g_overrides[i].url);
            free(g_overrides[i].data);
            memset(&g_overrides[i], 0, sizeof(g_overrides[i]));
        }
        OVERRIDE_UNLOCK();
        return 1;
    }
    size_t ul = strlen(url);
    char *u = (char *)malloc(ul + 1);
    uint8_t *d = (uint8_t *)malloc(len + 1);
    if (!u || !d) { free(u); free(d); return 0; }
    memcpy(u, url, ul + 1);
    if (len) memcpy(d, data, len);
    d[len] = 0;

    int slot = -1;
    OVERRIDE_LOCK();
    for (int i = 0; i < NET_OVERRIDE_CAP; i++) {
        if (g_overrides[i].url && strcmp(g_overrides[i].url, url) == 0) { slot = i; break; }
        if (!g_overrides[i].url && slot < 0) slot = i;
    }
    if (slot >= 0) {
        free(g_overrides[slot].url);
        free(g_overrides[slot].data);
        g_overrides[slot].url = u;
        g_overrides[slot].data = d;
        g_overrides[slot].len = len;
    }
    OVERRIDE_UNLOCK();
    if (slot < 0) { free(u); free(d); }
    return slot >= 0;
}

// Fills `r` from an edit override when `req` is a GET of its URL. Returns 1 if served.
static int net_serve_override(const HokkaFetchRequest *req, HokkaFetchResult *r) {
    if (!req || !req->url || (req->method && req->method[0] && strcmp(req->method, "GET") != 0)) return 0;
    int hit = 0;
    OVERRIDE_LOCK();
    for (int i = 0; i < NET_OVERRIDE_CAP && !hit; i++) {
        if (!g_overrides[i].url || strcmp(g_overrides[i].url, req->url) != 0) continue;
        const char *type = override_type(req->url);
        memset(r, 0, sizeof(*r));
        r->data = (uint8_t *)malloc(g_overrides[i].len + 1);
        r->final_url = (char *)malloc(strlen(req->url) + 1);
        r->content_type = (char *)malloc(strlen(type) + 1);
        if (r->data && r->final_url && r->content_type) {
            memcpy(r->data, g_overrides[i].data, g_overrides[i].len + 1);
            r->len = g_overrides[i].len;
            memcpy(r->final_url, req->url, strlen(req->url) + 1);
            memcpy(r->content_type, type, strlen(type) + 1);
            r->ok = 1;
            r->status_code = 200;
            hit = 1;
        } else {
            free(r->data); free(r->final_url); free(r->content_type);
            memset(r, 0, sizeof(*r));
            break;
        }
    }
    OVERRIDE_UNLOCK();
    return hit;
}

// Returns 1 if `url` matches the active DevTools block substring.
static int net_matches_block_pattern(const char *url) {
    if (!url || !g_block_pattern[0]) return 0;
    return strstr(url, g_block_pattern) != NULL;
}

// Notifies the registered leaf observer once a fetch finishes or is blocked [M:Y8].
static void emit_net_event(const HokkaFetchRequest *req, const HokkaFetchResult *res,
                           size_t transfer_bytes, int blocked) {
    HokkaNetObserverFn fn = g_net_observer;
    void *ctx = g_net_observer_ctx;
    if (!fn) return;
    HokkaNetEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.method = (req && req->method && req->method[0]) ? req->method : "GET";
    ev.url = (req && req->url) ? req->url : "";
    ev.content_type = (res && res->content_type) ? res->content_type : "";
    ev.resp_headers = (res && res->resp_headers) ? res->resp_headers : "";
    ev.status_code = res ? res->status_code : 0;
    ev.transfer_bytes = transfer_bytes;
    ev.decoded_bytes = res ? res->len : 0;
    ev.dns_us = res ? res->namelookup_us : 0.0;
    ev.connect_us = res ? res->connect_us : 0.0;
    ev.tls_us = res ? res->appconnect_us : 0.0;
    ev.ttfb_us = res ? res->starttransfer_us : 0.0;
    ev.total_us = res ? res->total_us : 0.0;
    ev.blocked = blocked ? 1 : 0;
    ev.ok = res ? res->ok : 0;
    ev.error = (res && res->error[0]) ? res->error : "";
    fn(&ev, ctx);
}

// Apply the same privacy policy to outer schemes and wrapped URLs.
static int has_private_scheme(const char *scheme, size_t scheme_length) {
    // Authority URLs may qualify SSH with a repository type or a database with a driver.
    if (strncmp(scheme + scheme_length, "://", 3) == 0 &&
        ((scheme_length >= sizeof("ssh+") && has_url_scheme(scheme, "ssh+")) ||
         (scheme_length >= sizeof("postgresql+") && has_url_scheme(scheme, "postgresql+")) ||
         (scheme_length >= sizeof("postgres+") && has_url_scheme(scheme, "postgres+")) ||
         (scheme_length >= sizeof("mssql+") && has_url_scheme(scheme, "mssql+")) ||
         (scheme_length >= sizeof("sqlite+") && has_url_scheme(scheme, "sqlite+")) ||
         (scheme_length >= sizeof("duckdb+") && has_url_scheme(scheme, "duckdb+")) ||
         (scheme_length >= sizeof("mysql+") && has_url_scheme(scheme, "mysql+")))) {
        return 1;
    }
    // Match the transport suffix before the colon, regardless of repository type.
    const size_t suffix_length = sizeof("+ssh") - 1;
    if (scheme_length > suffix_length &&
        has_url_scheme(scheme + scheme_length - suffix_length, "+ssh:")) {
        return 1;
    }
    return has_url_scheme(scheme, "data:") || has_url_scheme(scheme, "file:") ||
        has_url_scheme(scheme, "smb:") || has_url_scheme(scheme, "cifs:") ||
        has_url_scheme(scheme, "nfs:") || has_url_scheme(scheme, "afp:") ||
        has_url_scheme(scheme, "dav:") || has_url_scheme(scheme, "davs:") ||
        has_url_scheme(scheme, "webdav:") || has_url_scheme(scheme, "webdavs:") ||
        has_url_scheme(scheme, "ssh:") || has_url_scheme(scheme, "rsync:") ||
        has_url_scheme(scheme, "ssh+git:") ||
        has_url_scheme(scheme, "scp:") || has_url_scheme(scheme, "sftp:") ||
        has_url_scheme(scheme, "content:") || has_url_scheme(scheme, "filesystem:") ||
        has_url_scheme(scheme, "view-source:") || has_url_scheme(scheme, "jar:") ||
        has_url_scheme(scheme, "zip:") ||
        has_url_scheme(scheme, "javascript:") || has_url_scheme(scheme, "blob:") ||
        has_url_scheme(scheme, "tel:") || has_url_scheme(scheme, "callto:") ||
        has_url_scheme(scheme, "telprompt:") || has_url_scheme(scheme, "wtai:") ||
        has_url_scheme(scheme, "fax:") || has_url_scheme(scheme, "otpauth:") ||
        has_url_scheme(scheme, "otpauth-migration:") || has_url_scheme(scheme, "bitcoin:") ||
        has_url_scheme(scheme, "ethereum:") || has_url_scheme(scheme, "lightning:") ||
        has_url_scheme(scheme, "monero:") ||
        has_url_scheme(scheme, "sip:") || has_url_scheme(scheme, "sips:") ||
        has_url_scheme(scheme, "xmpp:") || has_url_scheme(scheme, "skype:") ||
        has_url_scheme(scheme, "matrix:") ||
        has_url_scheme(scheme, "irc:") || has_url_scheme(scheme, "ircs:") ||
        has_url_scheme(scheme, "im:") || has_url_scheme(scheme, "pres:") ||
        has_url_scheme(scheme, "facetime:") || has_url_scheme(scheme, "facetime-audio:") ||
        has_url_scheme(scheme, "sms:") || has_url_scheme(scheme, "smsto:") ||
        has_url_scheme(scheme, "mms:") || has_url_scheme(scheme, "mmsto:") ||
        has_url_scheme(scheme, "mid:") || has_url_scheme(scheme, "cid:") ||
        has_url_scheme(scheme, "mailbox:") ||
        has_url_scheme(scheme, "ldap:") || has_url_scheme(scheme, "ldaps:") ||
        has_url_scheme(scheme, "ldapi:") ||
        has_url_scheme(scheme, "postgresql:") || has_url_scheme(scheme, "postgres:") ||
        has_url_scheme(scheme, "mysql:") || has_url_scheme(scheme, "mysqlx:") ||
        has_url_scheme(scheme, "mssql:") || has_url_scheme(scheme, "sqlite:") ||
        has_url_scheme(scheme, "duckdb:") ||
        has_url_scheme(scheme, "redis:") || has_url_scheme(scheme, "rediss:") ||
        has_url_scheme(scheme, "mongodb:") || has_url_scheme(scheme, "mongodb+srv:") ||
        has_url_scheme(scheme, "imap:") || has_url_scheme(scheme, "imaps:") ||
        has_url_scheme(scheme, "pop3:") || has_url_scheme(scheme, "pop3s:") ||
        has_url_scheme(scheme, "smtp:") || has_url_scheme(scheme, "smtps:") ||
        has_url_scheme(scheme, "news:") || has_url_scheme(scheme, "nntp:") ||
        has_url_scheme(scheme, "nntps:") ||
        has_url_scheme(scheme, "mailto:") || has_url_scheme(scheme, "geo:");
}

// Skip spaces, joiners and variation selectors only in diagnostic prefixes.
// The label scan already rejects control characters and line separators.
static const char *skip_diagnostic_spaces(const char *text) {
    const unsigned char *cursor = (const unsigned char *)text;
    for (;;) {
        if (*cursor == ' ') {
            ++cursor;
        } else if (*cursor == 0xc2 && cursor[1] == 0xa0) {
            cursor += 2;
        } else if (*cursor == 0xf3 && cursor[1] == 0xa0 &&
                   (cursor[2] == 0x84 || cursor[2] == 0x85 || cursor[2] == 0x86 ||
                    (cursor[2] == 0x87 && cursor[3] <= 0xaf))) {
            cursor += 4; // U+E0100..U+E01EF
        } else if (*cursor == 0xe2 && cursor[1] == 0xa0 && cursor[2] == 0x80) {
            cursor += 3; // U+2800 Braille pattern blank
        } else if ((*cursor == 0xef && cursor[1] == 0xb8 && cursor[2] <= 0x8f) ||
                   (*cursor == 0xe1 && cursor[1] == 0xa0 &&
                    cursor[2] >= 0x8b && cursor[2] <= 0x8f) ||
                   (*cursor == 0xe1 && cursor[1] == 0x9a && cursor[2] == 0x80) ||
                   (*cursor == 0xe2 && cursor[1] == 0x80 &&
                    ((cursor[2] >= 0x80 && cursor[2] <= 0x8d) || cursor[2] == 0xaf)) ||
                   (*cursor == 0xe2 && cursor[1] == 0x81 &&
                    (cursor[2] == 0x9f || cursor[2] == 0xa0)) ||
                   (*cursor == 0xe3 && cursor[1] == 0x80 && cursor[2] == 0x80)) {
            cursor += 3;
        } else {
            return (const char *)cursor;
        }
    }
}

// Hide potential tokens and prevent URLs from splitting or reordering denial text.
const char *hokka_net_diagnostic_url(const char *url) {
    // Fit even the shortest denial field (DevTools) without splitting UTF-8.
    const ptrdiff_t max_label_bytes = 160;
    const unsigned char *start = (const unsigned char *)url;
    int continuations = 0;
    for (const unsigned char *cursor = start; *cursor; ++cursor) {
        if (cursor - start == max_label_bytes) {
            return "[redacted]";
        }
        unsigned char byte = *cursor;
        // Raw POSIX paths and redirect targets need not be valid UTF-8.
        if (continuations) {
            if (byte < 0x80 || byte > 0xbf) return "[redacted]";
            --continuations;
            continue;
        }
        // Escapes can hide path or credential delimiters at any nesting depth.
        // Path parameters can carry tokens even without a query string.
        if (byte < 0x20 || byte == 0x7f || byte == '@' || byte == '?' ||
            byte == '#' || byte == '%' || byte == '=') {
            return "[redacted]";
        }
        // A single backslash can start a Windows path even without a drive letter.
        if (byte == '\\') {
            return "[redacted]";
        }
        if (byte < 0x80) continue;
        // Exclude overlong sequences, surrogates and values above U+10FFFF.
        if (byte < 0xc2 || byte > 0xf4 ||
            (byte == 0xe0 && cursor[1] < 0xa0) || (byte == 0xed && cursor[1] >= 0xa0) ||
            (byte == 0xf0 && cursor[1] < 0x90) || (byte == 0xf4 && cursor[1] >= 0x90)) {
            return "[redacted]";
        }
        continuations = byte < 0xe0 ? 1 : byte < 0xf0 ? 2 : 3;
        // UTF-8 C1 controls (including NEXT LINE) and Arabic Letter Mark.
        if ((byte == 0xc2 && cursor[1] >= 0x80 && cursor[1] <= 0x9f) ||
            (byte == 0xd8 && cursor[1] == 0x9c)) {
            return "[redacted]";
        }
        // Invisible characters can make distinct targets look identical.
        if (byte == 0xc2 && cursor[1] == 0xad) {
            return "[redacted]"; // U+00AD soft hyphen
        }
        if (byte == 0xcd && cursor[1] == 0x8f) {
            return "[redacted]"; // U+034F combining grapheme joiner
        }
        // Hangul fillers: U+115F, U+1160, U+3164 and U+FFA0.
        if ((byte == 0xe1 && cursor[1] == 0x85 &&
             (cursor[2] == 0x9f || cursor[2] == 0xa0)) ||
            (byte == 0xe3 && cursor[1] == 0x85 && cursor[2] == 0xa4) ||
            (byte == 0xef && cursor[1] == 0xbe && cursor[2] == 0xa0)) {
            return "[redacted]";
        }
        if (byte == 0xe1 && cursor[1] == 0xa0 && cursor[2] == 0x8e) {
            return "[redacted]"; // U+180E Mongolian vowel separator
        }
        if (byte == 0xef && cursor[1] == 0xbb && cursor[2] == 0xbf) {
            return "[redacted]"; // U+FEFF zero width no-break space
        }
        // Interlinear annotation controls can hide or reposition text (U+FFF9..U+FFFB).
        if (byte == 0xef && cursor[1] == 0xbf && cursor[2] >= 0xb9 && cursor[2] <= 0xbb) {
            return "[redacted]";
        }
        // Invisible tags can carry hidden text (U+E0001 and U+E0020..U+E007F).
        if (byte == 0xf3 && cursor[1] == 0xa0 &&
            (cursor[2] == 0x81 ||
             (cursor[2] == 0x80 && (cursor[3] == 0x81 || cursor[3] >= 0xa0)))) {
            return "[redacted]";
        }
        if (byte == 0xe2 && cursor[1] == 0x80 &&
            (cursor[2] == 0x8b || cursor[2] == 0x8e || cursor[2] == 0x8f ||
             (cursor[2] >= 0xa8 && cursor[2] <= 0xae))) {
            return "[redacted]";
        }
        // U+2061..U+2064 invisible operators, U+2066..U+206F isolates and legacy controls.
        if (byte == 0xe2 && cursor[1] == 0x81 &&
            ((cursor[2] >= 0xa1 && cursor[2] <= 0xa4) ||
             (cursor[2] >= 0xa6 && cursor[2] <= 0xaf))) {
            return "[redacted]";
        }
    }
    if (continuations) return "[redacted]";
    // The CLI reports the original path, not its file: conversion. Treat
    // single-letter prefixes as possible Windows drives, including C:relative.
    const char *scheme = url + strspn(url, " ");
    // A colon in a filename is not enough: require an ASCII URL scheme.
    static const char scheme_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz0123456789+.-";
    size_t prefix_length = strspn(scheme, scheme_chars);
    if (prefix_length <= 1 || scheme[prefix_length] != ':' ||
        strchr("0123456789+.-", scheme[0])) {
        return "[redacted]";
    }
    // Hide absolute, dot-relative and home-relative paths but preserve ordinary //host URLs.
    // Visit every scheme boundary without matching suffixes of longer names.
    for (const char *separator = scheme + prefix_length; *separator;
         separator += 1 + strspn(separator + 1, scheme_chars)) {
        const char *payload = skip_diagnostic_spaces(separator);
        int space_separator = payload != separator;
        if (!space_separator) {
            payload = skip_diagnostic_spaces(separator + 1);
        }
        // Consume only the authority delimiter, not a path after it.
        if (*separator == ':' && strncmp(payload, "//", 2) == 0) {
            payload = skip_diagnostic_spaces(payload + 2);
        }
        // Spaces and joiners inside a nested scheme defeat literal matching.
        const char *prefix_end = payload + strspn(payload, scheme_chars);
        const char *next_part = skip_diagnostic_spaces(prefix_end);
        while (next_part != prefix_end) {
            prefix_end = next_part + strspn(next_part, scheme_chars);
            if (*prefix_end == ':') return "[redacted]";
            next_part = skip_diagnostic_spaces(prefix_end);
        }
        // A path segment, parameter or list item can wrap a private URL.
        if (*prefix_end == ':' && has_private_scheme(payload, prefix_end - payload)) {
            return "[redacted]";
        }
        // A drive-relative path can also appear in a list or path segment.
        if (((payload[0] >= 'A' && payload[0] <= 'Z') ||
             (payload[0] >= 'a' && payload[0] <= 'z')) && payload[1] == ':') {
            return "[redacted]";
        }
        // Local paths can start after whitespace or inside quoted or bracketed items.
        const unsigned char *quote = (const unsigned char *)separator;
        int delimiter = quote[0];
        // Fold fullwidth ASCII (U+FF01–FF5E) only for the path delimiter test.
        if (quote[0] == 0xef &&
            ((quote[1] == 0xbc && quote[2] >= 0x81 && quote[2] <= 0xbf) ||
             (quote[1] == 0xbd && quote[2] >= 0x80 && quote[2] <= 0x9e))) {
            delimiter = (quote[1] == 0xbc ? 0x20 : 0x60) + (quote[2] & 0x3f);
            payload = skip_diagnostic_spaces(separator + 3);
        }
        if (quote[0] == 0xc2 && (quote[1] == 0xab || quote[1] == 0xbb)) {
            payload = skip_diagnostic_spaces(separator + 2); // « or »
        } else if ((quote[0] == 0xd8 && (quote[1] == 0x8c || quote[1] == 0x9b ||
                                        quote[1] == 0x9f)) ||
                   (quote[0] == 0xdb && quote[1] == 0x94)) {
            // Arabic comma, semicolon, question mark and full stop.
            payload = skip_diagnostic_spaces(separator + 2);
        } else if (quote[0] == 0xe2 && quote[1] == 0x80 &&
                   ((quote[2] >= 0x98 && quote[2] <= 0x9f) ||
                    quote[2] == 0xb9 || quote[2] == 0xba)) {
            payload = skip_diagnostic_spaces(separator + 3); // Curly quotes, ‹ or ›
        } else if (quote[0] == 0xef && quote[1] == 0xbd &&
                   quote[2] >= 0xa1 && quote[2] <= 0xa4) {
            // Halfwidth ideographic full stop, corner brackets and comma (U+FF61–FF64).
            payload = skip_diagnostic_spaces(separator + 3);
        } else if (quote[0] == 0xe3 && quote[1] == 0x80 &&
                   (quote[2] == 0x81 || quote[2] == 0x82 ||
                    (quote[2] >= 0x88 && quote[2] <= 0x91) ||
                    (quote[2] >= 0x94 && quote[2] <= 0x9f))) {
            // Ideographic comma and full stop, CJK brackets and quotes.
            payload = skip_diagnostic_spaces(separator + 3);
        } else if (!space_separator && !strchr(":,;|&=?#!([{<>'\"`", delimiter)) {
            continue;
        }
        // Ignore the same separators between dots and before the path slash.
        if (*payload == '.') {
            const char *after_dot = skip_diagnostic_spaces(payload + 1);
            if (*after_dot == '.') after_dot = skip_diagnostic_spaces(after_dot + 1);
            if (*after_dot == '/') return "[redacted]";
        }
        if (payload[0] == '/' ||
            (payload[0] == '~' && payload[strcspn(payload, ":/")] == '/')) {
            return "[redacted]";
        }
    }
    if (has_private_scheme(scheme, prefix_length)) {
        return "[redacted]";
    }
    return url;
}

// A loopback name followed by ':' can be a username, not the host.
static int authority_has_userinfo(const char *authority) {
    return memchr(authority, '@', strcspn(authority, "/?#")) != NULL;
}

// Return the hexadecimal digit value, or -1 for a non-digit.
static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decode only the path. Fail before opening a prefix of the requested file.
int hokka_net_decode_file_url_path(const char *raw, char *path, size_t capacity) {
    if (!raw || !path || !capacity) return 0;
#ifdef _WIN32
    if (_strnicmp(raw, "localhost/", 10) == 0) raw += 9;
#else
    if (strncasecmp(raw, "localhost/", 10) == 0) raw += 9;
#endif
    // Never interpret a nonlocal authority as a relative directory.
    if (raw[0] != '/') {
        return 0;
    }
    size_t length = 0;
    for (size_t i = 0; raw[i] && raw[i] != '?' && raw[i] != '#'; i++) {
        if (length + 1 >= capacity) return 0;
        char byte = raw[i];
        if (byte == '%' && raw[i + 1] && raw[i + 2]) {
            int high = hex_digit(raw[i + 1]);
            int low = hex_digit(raw[i + 2]);
            if (high >= 0 && low >= 0) {
                byte = (char)((high << 4) | low);
                if (!byte) return 0;
                i += 2;
            }
        }
        path[length++] = byte;
    }
    path[length] = '\0';
    return 1;
}

// Publish only a complete body. The caller bounds length and closes the stream.
static void read_local_body(FILE *file, size_t length, HokkaFetchResult *result) {
    if (fseek(file, 0, SEEK_SET) != 0) {
        snprintf(result->error, sizeof(result->error), "seek failed");
        return;
    }
    uint8_t *body = (uint8_t *)malloc(length + 1);
    if (!body) {
        snprintf(result->error, sizeof(result->error), "out of memory");
        return;
    }
    if (fread(body, 1, length, file) != length || fgetc(file) != EOF || ferror(file)) {
        free(body);
        snprintf(result->error, sizeof(result->error), "local file read failed");
        return;
    }
    body[length] = 0;
    result->data = body;
    result->len = length;
    result->ok = 1;
}

#ifndef _WIN32 // ── Unix implementation (libcurl) ─────────────────────────────

#include <curl/curl.h>
#include <sys/select.h>

// Sleeps `ms` milliseconds on POSIX to emulate synthetic DevTools network latency.
static void net_sleep_ms(uint32_t ms) {
    if (ms == 0) return;
    struct timeval tv;
    tv.tv_sec = (long)(ms / 1000u);
    tv.tv_usec = (long)((ms % 1000u) * 1000u);
    select(0, NULL, NULL, NULL, &tv);
}

#define HOKKA_MAX_BODY_BYTES (16u * 1024u * 1024u)

typedef struct {
    uint8_t *buf;
    size_t   len;
    size_t   cap;
    int      overflow;
} MemSink;

static size_t write_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    MemSink *s = (MemSink *)userdata;
    size_t n = size * nmemb;
    if (s->len + n > HOKKA_MAX_BODY_BYTES) {
        s->overflow = 1;
        return 0; // Abort transfer cleanly.
    }
    if (s->len + n + 1 > s->cap) {
        size_t ncap = s->cap ? s->cap * 2 : 8192;
        while (ncap < s->len + n + 1) ncap *= 2;
        uint8_t *nb = (uint8_t *)realloc(s->buf, ncap);
        if (!nb) return 0;
        s->buf = nb;
        s->cap = ncap;
    }
    memcpy(s->buf + s->len, ptr, n);
    s->len += n;
    s->buf[s->len] = 0;
    return n;
}

static int progress_cb(void *clientp, curl_off_t dltotal, curl_off_t dlnow,
                       curl_off_t ultotal, curl_off_t ulnow) {
    (void)dltotal; (void)dlnow; (void)ultotal; (void)ulnow;
    const volatile int *cancel = (const volatile int *)clientp;
    return (cancel && *cancel) ? 1 : 0;
}

static int is_localhost_url(const char *url) {
    const char *p = strstr(url, "://");
    if (!p) return 0;
    p += 3;
    if (authority_has_userinfo(p)) return 0;
    if (strncasecmp(p, "localhost", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "127.0.0.1", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "[::1]", 5) == 0 &&
        (p[5] == ':' || p[5] == '/' || p[5] == '\0')) return 1;
    return 0;
}

static HokkaFetchResult fetch_local_file(const char *raw_path) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    char path[4096];
    if (!hokka_net_decode_file_url_path(raw_path, path, sizeof(path))) {
        snprintf(r.error, sizeof(r.error), "invalid local file path");
        return r;
    }
    // Check the opened descriptor so a path replacement cannot bypass the check.
    int descriptor = open(path, O_RDONLY | O_NONBLOCK | O_NOCTTY);
    struct stat input;
    FILE *f = NULL;
    if (descriptor >= 0 && fstat(descriptor, &input) == 0 && S_ISREG(input.st_mode)) {
        f = fdopen(descriptor, "rb");
    }
    if (!f) {
        if (descriptor >= 0) {
            close(descriptor);
        }
        snprintf(r.error, sizeof(r.error), "cannot open local file");
        return r;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); snprintf(r.error, sizeof(r.error), "seek failed"); return r; }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > HOKKA_MAX_BODY_BYTES) {
        fclose(f);
        snprintf(r.error, sizeof(r.error), "file size out of bounds");
        return r;
    }
    read_local_body(f, (size_t)sz, &r);
    fclose(f);
    if (!r.ok) return r;
    r.status_code = 200;
    r.final_url = strdup(path);
    r.content_type = strdup("text/html");
    return r;
}

static size_t header_cb(char *ptr, size_t size, size_t nmemb, void *userdata) {
    size_t n = size * nmemb;
    MemSink *s = (MemSink *)userdata;
    // Cap captured response headers at 64 KiB [M:I3].
    if (s->len + n > 65536u) return n;
    if (s->len + n + 1 > s->cap) {
        size_t ncap = s->cap ? s->cap * 2 : 1024;
        while (ncap < s->len + n + 1) ncap *= 2;
        uint8_t *nb = (uint8_t *)realloc(s->buf, ncap);
        if (!nb) return n;
        s->buf = nb;
        s->cap = ncap;
    }
    memcpy(s->buf + s->len, ptr, n);
    s->len += n;
    s->buf[s->len] = 0;
    return n;
}

// Executes one HTTP/HTTPS/file fetch on Unix via libcurl and returns transfer size/block flag.
static HokkaFetchResult net_fetch_ex_unix(const HokkaFetchRequest *req,
                                          size_t *out_transfer_bytes,
                                          int *out_blocked) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    *out_transfer_bytes = 0;
    *out_blocked = 0;
    if (!req || !req->url || !req->url[0]) {
        snprintf(r.error, sizeof(r.error), "empty URL");
        return r;
    }

    const char *url = req->url;
    HokkaNetPolicy policy = req->policy;

    if (net_matches_block_pattern(url)) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked by DevTools pattern: %.160s",
                 hokka_net_diagnostic_url(url));
        return r;
    }

    if (strncmp(url, "file://", 7) == 0) {
        if (g_added_latency_ms > 0) net_sleep_ms(g_added_latency_ms);
        r = fetch_local_file(url + 7);
        r.total_us += (double)g_added_latency_ms * 1000.0;
        *out_transfer_bytes = r.len;
        return r;
    }

    if (g_net_offline) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "network offline (DevTools)");
        return r;
    }

    int is_http = (strncasecmp(url, "http://", 7) == 0);
    int is_https = (strncasecmp(url, "https://", 8) == 0);
    if (!is_http && !is_https) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked URL scheme (only http, https, file allowed)");
        return r;
    }

    if (policy == HOKKA_NET_LOCAL_ONLY && !is_localhost_url(url)) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked by LOCAL_ONLY security policy: %.180s",
                 hokka_net_diagnostic_url(url));
        return r;
    }

    CURL *curl = curl_easy_init();
    if (!curl) {
        snprintf(r.error, sizeof(r.error), "curl_easy_init failed");
        return r;
    }

    MemSink sink = { NULL, 0, 0, 0 };
    MemSink hdr_sink = { NULL, 0, 0, 0 };
    struct curl_slist *hdr_list = NULL;

    curl_easy_setopt(curl, CURLOPT_URL, url);
    // libcurl follows redirects internally, before the effective URL check.
    if (policy == HOKKA_NET_LOCAL_ONLY) {
        curl_easy_setopt(curl, CURLOPT_DISALLOW_USERNAME_IN_URL, 1L);
    }
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "Hokka/0.6.0 (Goose; +https://github.com/ddawnlll/hokka-browser)");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, req->redirect == HOKKA_REDIR_FOLLOW ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, header_cb);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &hdr_sink);

    if (req->method && req->method[0] && strcasecmp(req->method, "GET") != 0) {
        if (strcasecmp(req->method, "HEAD") == 0) {
            curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        } else {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, req->method);
        }
    }
    if (req->body && req->body_len > 0) {
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, req->body);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)req->body_len);
    }
    if (req->req_headers && req->req_headers[0]) {
        const char *p = req->req_headers;
        while (*p) {
            const char *nl = strpbrk(p, "\r\n");
            size_t len = nl ? (size_t)(nl - p) : strlen(p);
            if (len > 0 && len < 4096) {
                char line[4096];
                memcpy(line, p, len);
                line[len] = 0;
                hdr_list = curl_slist_append(hdr_list, line);
            }
            if (!nl) break;
            p = nl;
            while (*p == '\r' || *p == '\n') p++;
        }
        if (hdr_list) curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdr_list);
    }
    if (req->cancel_flag) {
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress_cb);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, (void *)req->cancel_flag);
    }

    CURLcode code = curl_easy_perform(curl);
    if (hdr_list) curl_slist_free_all(hdr_list);
    if (code != CURLE_OK) {
        if (sink.overflow) {
            snprintf(r.error, sizeof(r.error), "response exceeded 16 MiB limit");
        } else {
            snprintf(r.error, sizeof(r.error), "network error: %s", curl_easy_strerror(code));
        }
        free(sink.buf);
        free(hdr_sink.buf);
        curl_easy_cleanup(curl);
        return r;
    }

    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    char *eff_url = NULL;
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &eff_url);
    char *ctype = NULL;
    curl_easy_getinfo(curl, CURLINFO_CONTENT_TYPE, &ctype);

    if (req->redirect == HOKKA_REDIR_ERROR && status >= 300 && status < 400) {
        snprintf(r.error, sizeof(r.error), "redirect disallowed by redirect=error policy");
        free(sink.buf);
        free(hdr_sink.buf);
        curl_easy_cleanup(curl);
        return r;
    }

    // Enforce LOCAL_ONLY even after redirects so a localhost redirect cannot escape to public net.
    if (policy == HOKKA_NET_LOCAL_ONLY && eff_url && !is_localhost_url(eff_url)) {
        snprintf(r.error, sizeof(r.error), "redirect escaped LOCAL_ONLY policy: %.180s",
                 hokka_net_diagnostic_url(eff_url));
        free(sink.buf);
        free(hdr_sink.buf);
        curl_easy_cleanup(curl);
        return r;
    }

    if (g_added_latency_ms > 0) {
        net_sleep_ms(g_added_latency_ms);
    }
    curl_off_t dl_bytes = 0;
    curl_easy_getinfo(curl, CURLINFO_SIZE_DOWNLOAD_T, &dl_bytes);
    *out_transfer_bytes = (dl_bytes > 0) ? (size_t)dl_bytes : sink.len;

    r.status_code = status;
    curl_off_t t_dns = 0, t_conn = 0, t_tls = 0, t_ttfb = 0, t_tot = 0;
    curl_easy_getinfo(curl, CURLINFO_NAMELOOKUP_TIME_T, &t_dns);
    curl_easy_getinfo(curl, CURLINFO_CONNECT_TIME_T, &t_conn);
    curl_easy_getinfo(curl, CURLINFO_APPCONNECT_TIME_T, &t_tls);
    curl_easy_getinfo(curl, CURLINFO_STARTTRANSFER_TIME_T, &t_ttfb);
    curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME_T, &t_tot);
    r.namelookup_us = (double)t_dns;
    r.connect_us = (double)t_conn;
    r.appconnect_us = (double)t_tls;
    r.starttransfer_us = (double)t_ttfb + (double)g_added_latency_ms * 1000.0;
    r.total_us = (double)t_tot + (double)g_added_latency_ms * 1000.0;
    r.final_url = eff_url ? strdup(eff_url) : strdup(url);
    r.content_type = ctype ? strdup(ctype) : strdup("application/octet-stream");
    r.resp_headers = hdr_sink.buf ? (char *)hdr_sink.buf : strdup("");
    r.data = sink.buf ? sink.buf : (uint8_t *)calloc(1, 1);
    r.len = sink.len;
    r.ok = (status >= 200 && status < 400);
    if (!r.ok) {
        snprintf(r.error, sizeof(r.error), "HTTP %ld", status);
    }
    curl_easy_cleanup(curl);
    return r;
}

// Public extended fetch entry point; delegates to Unix impl and notifies leaf observer [M:Y8].
HokkaFetchResult hokka_net_fetch_ex(const HokkaFetchRequest *req) {
    size_t xfer = 0;
    int blocked = 0;
    HokkaFetchResult r;
    if (net_serve_override(req, &r)) {           // DevTools edit, served as if fetched
        emit_net_event(req, &r, r.len, 0);
        return r;
    }
    r = net_fetch_ex_unix(req, &xfer, &blocked);
    emit_net_event(req, &r, xfer, blocked);
    return r;
}

HokkaFetchResult hokka_net_fetch(const char *url, HokkaNetPolicy policy,
                                 const volatile int *cancel_flag) {
    HokkaFetchRequest req;
    memset(&req, 0, sizeof(req));
    req.url = url;
    req.method = "GET";
    req.policy = policy;
    req.redirect = HOKKA_REDIR_FOLLOW;
    req.cancel_flag = cancel_flag;
    return hokka_net_fetch_ex(&req);
}

void hokka_net_free(HokkaFetchResult *res) {
    if (!res) return;
    free(res->data);
    free(res->final_url);
    free(res->content_type);
    free(res->resp_headers);
    memset(res, 0, sizeof(*res));
}

#else // _WIN32 ── Windows implementation (WinHTTP + Schannel) ────────────────

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "winhttp.lib")

#define HOKKA_MAX_BODY_BYTES (16u * 1024u * 1024u)

typedef struct {
    uint8_t *buf;
    size_t   len;
    size_t   cap;
    int      overflow;
} MemSink;

// Appends `n` bytes to `s` (NUL-terminated), enforcing `limit`. 0 on failure.
static int sink_append(MemSink *s, const void *ptr, size_t n, size_t limit) {
    if (s->len + n > limit) { s->overflow = 1; return 0; }
    if (s->len + n + 1 > s->cap) {
        size_t ncap = s->cap ? s->cap * 2 : 8192;
        while (ncap < s->len + n + 1) ncap *= 2;
        uint8_t *nb = (uint8_t *)realloc(s->buf, ncap);
        if (!nb) return 0;
        s->buf = nb;
        s->cap = ncap;
    }
    memcpy(s->buf + s->len, ptr, n);
    s->len += n;
    s->buf[s->len] = 0;
    return 1;
}

// Monotonic microseconds from the performance counter (timings only).
static double qpc_now_us(void) {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e6 / (double)f.QuadPart;
}

// malloc'd UTF-16 copy of a UTF-8 string, or NULL on failure.
static wchar_t *utf8_to_wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

// malloc'd UTF-8 copy of a UTF-16 string, or NULL on failure.
static char *wide_to_utf8(const wchar_t *w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) return NULL;
    char *s = (char *)malloc((size_t)n);
    if (s) WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

static int is_localhost_url(const char *url) {
    const char *p = strstr(url, "://");
    if (!p) return 0;
    p += 3;
    if (authority_has_userinfo(p)) return 0;
    if (_strnicmp(p, "localhost", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "127.0.0.1", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "[::1]", 5) == 0 &&
        (p[5] == ':' || p[5] == '/' || p[5] == '\0')) return 1;
    return 0;
}

// Reads a local file:// path: "/C:/foo" -> "C:\foo", opened via _wfopen.
static HokkaFetchResult fetch_local_file(const char *raw_path) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    char path[4096];
    if (!hokka_net_decode_file_url_path(raw_path, path, sizeof(path))) {
        snprintf(r.error, sizeof(r.error), "invalid local file path");
        return r;
    }
    char *p = path;
    // Strip the leading '/' before a drive letter: "/C:/foo" -> "C:/foo".
    if (p[0] == '/' && ((p[1] >= 'A' && p[1] <= 'Z') || (p[1] >= 'a' && p[1] <= 'z')) && p[2] == ':') p++;
    for (char *q = p; *q; q++) if (*q == '/') *q = '\\';
    wchar_t *wpath = utf8_to_wide(p);
    FILE *f = wpath ? _wfopen(wpath, L"rb") : NULL;
    free(wpath);
    if (!f) {
        snprintf(r.error, sizeof(r.error), "cannot open local file");
        return r;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); snprintf(r.error, sizeof(r.error), "seek failed"); return r; }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > HOKKA_MAX_BODY_BYTES) {
        fclose(f);
        snprintf(r.error, sizeof(r.error), "file size out of bounds");
        return r;
    }
    read_local_body(f, (size_t)sz, &r);
    fclose(f);
    if (!r.ok) return r;
    r.status_code = 200;
    r.final_url = _strdup(p);
    r.content_type = _strdup("text/html");
    return r;
}

typedef struct {
    int           https;
    INTERNET_PORT port;
    wchar_t       host[256];
    wchar_t       path[4096]; // path + query/fragment
} WinUrl;

// Cracks an absolute URL; returns 0 for any non-http(s) scheme or overflow.
static int crack_win_url(const char *url, WinUrl *out) {
    wchar_t *wurl = utf8_to_wide(url);
    if (!wurl) return 0;
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = out->host;
    uc.dwHostNameLength = 256;
    uc.dwUrlPathLength = (DWORD)-1;  // point into wurl instead of copying
    uc.dwExtraInfoLength = (DWORD)-1;
    int ok = WinHttpCrackUrl(wurl, 0, 0, &uc) &&
             (uc.nScheme == INTERNET_SCHEME_HTTP ||
              uc.nScheme == INTERNET_SCHEME_HTTPS);
    if (ok) {
        out->https = (uc.nScheme == INTERNET_SCHEME_HTTPS);
        out->port = uc.nPort;
        const wchar_t *p = uc.lpszUrlPath;
        size_t plen = uc.dwUrlPathLength;
        if (plen == 0) { p = L"/"; plen = 1; }
        size_t elen = uc.dwExtraInfoLength;
        if (plen + elen < 4096) {
            memcpy(out->path, p, plen * sizeof(wchar_t));
            if (elen) memcpy(out->path + plen, uc.lpszExtraInfo, elen * sizeof(wchar_t));
            out->path[plen + elen] = 0;
        } else {
            ok = 0;
        }
    }
    free(wurl);
    return ok;
}

// Resolves a Location value (absolute, scheme-relative, or path) against base.
// Returns a malloc'd URL; scheme/policy validation happens before it is used.
static char *resolve_redirect(const char *base, const char *loc) {
    size_t n = strlen(base) + strlen(loc) + 8;
    char *out = (char *)malloc(n);
    if (!out) return NULL;
    if (strstr(loc, "://")) { snprintf(out, n, "%s", loc); return out; }
    const char *auth = strstr(base, "://");
    auth = auth ? auth + 3 : base;
    if (loc[0] == '/' && loc[1] == '/') {          // "//host/path": keep scheme
        snprintf(out, n, "%.*s:%s", (int)(auth - base), base, loc);
    } else if (loc[0] == '/') {                    // absolute path: keep authority
        const char *slash = strchr(auth, '/');
        size_t keep = slash ? (size_t)(slash - base) : strlen(base);
        snprintf(out, n, "%.*s%s", (int)keep, base, loc);
    } else if (loc[0] == '?') {                    // query-only: replace query
        snprintf(out, n, "%.*s%s", (int)strcspn(base, "?#"), base, loc);
    } else {                                       // relative path segment
        const char *slash = strrchr(auth, '/');
        if (slash) snprintf(out, n, "%.*s%s", (int)(slash - base) + 1, base, loc);
        else       snprintf(out, n, "%s/%s", base, loc);
    }
    return out;
}

// Reads one response header as malloc'd UTF-8, or NULL when absent.
static char *win_query_header(HINTERNET hreq, DWORD info) {
    DWORD len = 0;
    WinHttpQueryHeaders(hreq, info, WINHTTP_HEADER_NAME_BY_INDEX,
                        NULL, &len, WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || len == 0) return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)len + sizeof(wchar_t));
    if (!w) return NULL;
    if (!WinHttpQueryHeaders(hreq, info, WINHTTP_HEADER_NAME_BY_INDEX,
                             w, &len, WINHTTP_NO_HEADER_INDEX)) {
        free(w);
        return NULL;
    }
    char *u = wide_to_utf8(w);
    free(w);
    return u;
}

// Reads the body into `sink`, honoring cancel flag, 15 s total deadline, 16 MiB cap.
// Returns 1 on success; on failure writes `err` and returns 0.
static int win_read_body(HINTERNET hreq, MemSink *sink, const volatile int *cancel,
                         double t0, char *err, size_t err_sz) {
    for (;;) {
        if (cancel && *cancel) { snprintf(err, err_sz, "cancelled"); return 0; }
        if (qpc_now_us() - t0 > 15e6) { snprintf(err, err_sz, "network error: total timeout (15 s)"); return 0; }
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hreq, &avail)) {
            snprintf(err, err_sz, "network error: WinHTTP %lu", GetLastError());
            return 0;
        }
        if (avail == 0) return 1;
        char tmp[8192];
        DWORD chunk = avail > sizeof(tmp) ? (DWORD)sizeof(tmp) : avail;
        DWORD got = 0;
        if (!WinHttpReadData(hreq, tmp, chunk, &got)) {
            snprintf(err, err_sz, "network error: WinHTTP %lu", GetLastError());
            return 0;
        }
        if (got == 0) return 1;
        if (!sink_append(sink, tmp, got, HOKKA_MAX_BODY_BYTES)) {
            snprintf(err, err_sz, sink->overflow ? "response exceeded 16 MiB limit" : "out of memory");
            return 0;
        }
    }
}

// Sleeps `ms` milliseconds on Windows to emulate synthetic DevTools network latency.
static void net_sleep_ms(uint32_t ms) {
    if (ms > 0) Sleep((DWORD)ms);
}

// Executes one HTTP/HTTPS/file fetch on Windows via WinHTTP and returns transfer size/block flag.
static HokkaFetchResult net_fetch_ex_win(const HokkaFetchRequest *req,
                                         size_t *out_transfer_bytes,
                                         int *out_blocked) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    *out_transfer_bytes = 0;
    *out_blocked = 0;
    if (!req || !req->url || !req->url[0]) {
        snprintf(r.error, sizeof(r.error), "empty URL");
        return r;
    }
    const char *url = req->url;
    if (net_matches_block_pattern(url)) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked by DevTools pattern: %.160s",
                 hokka_net_diagnostic_url(url));
        return r;
    }
    if (_strnicmp(url, "file://", 7) == 0) {
        if (g_added_latency_ms > 0) net_sleep_ms(g_added_latency_ms);
        r = fetch_local_file(url + 7);
        r.total_us += (double)g_added_latency_ms * 1000.0;
        *out_transfer_bytes = r.len;
        return r;
    }
    if (g_net_offline) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "network offline (DevTools)");
        return r;
    }
    if (_strnicmp(url, "http://", 7) != 0 && _strnicmp(url, "https://", 8) != 0) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked URL scheme (only http, https, file allowed)");
        return r;
    }
    if (req->policy == HOKKA_NET_LOCAL_ONLY && !is_localhost_url(url)) {
        *out_blocked = 1;
        snprintf(r.error, sizeof(r.error), "blocked by LOCAL_ONLY security policy: %.180s",
                 hokka_net_diagnostic_url(url));
        return r;
    }

    double t0 = qpc_now_us();
    HINTERNET session = WinHttpOpen(
        L"Hokka/0.6.0 (Goose; +https://github.com/ddawnlll/hokka-browser)",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        snprintf(r.error, sizeof(r.error), "WinHttpOpen failed (%lu)", GetLastError());
        return r;
    }
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 15000); // resolve/connect 10 s, send/receive 15 s

    char *cur = _strdup(url);
    const char *method = (req->method && req->method[0]) ? req->method : "GET";
    int send_body = (req->body && req->body_len > 0);
    MemSink sink = { NULL, 0, 0, 0 };
    int failed = 0;

    // Manual redirect loop: re-check scheme + LOCAL_ONLY at EVERY hop [M:M2].
    for (int hop = 0; cur && !failed; hop++) {
        WinUrl wu;
        if (!crack_win_url(cur, &wu)) {
            snprintf(r.error, sizeof(r.error), "blocked URL scheme (only http, https allowed): %.180s",
                     hokka_net_diagnostic_url(cur));
            failed = 1;
            break;
        }
        if (req->policy == HOKKA_NET_LOCAL_ONLY && !is_localhost_url(cur)) {
            snprintf(r.error, sizeof(r.error), hop == 0
                     ? "blocked by LOCAL_ONLY security policy: %.180s"
                     : "redirect escaped LOCAL_ONLY policy: %.180s", hokka_net_diagnostic_url(cur));
            failed = 1;
            break;
        }
        if (req->cancel_flag && *req->cancel_flag) {
            snprintf(r.error, sizeof(r.error), "cancelled");
            failed = 1;
            break;
        }

        wchar_t *wmethod = utf8_to_wide(method);
        HINTERNET conn = WinHttpConnect(session, wu.host, wu.port, 0);
        // TLS: WinHTTP's default Schannel certificate validation stays enabled.
        HINTERNET hreq = conn ? WinHttpOpenRequest(conn, wmethod ? wmethod : L"GET", wu.path,
                                                   NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                   wu.https ? WINHTTP_FLAG_SECURE : 0) : NULL;
        free(wmethod);
        if (!hreq) {
            snprintf(r.error, sizeof(r.error), "network error: WinHTTP %lu", GetLastError());
            if (conn) WinHttpCloseHandle(conn);
            failed = 1;
            break;
        }
        DWORD disable = WINHTTP_DISABLE_REDIRECTS; // we follow redirects ourselves, per-hop policy
        WinHttpSetOption(hreq, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable));

        wchar_t *whdrs = (req->req_headers && req->req_headers[0]) ? utf8_to_wide(req->req_headers) : NULL;
        BOOL ok = WinHttpSendRequest(hreq,
                                     whdrs ? whdrs : WINHTTP_NO_ADDITIONAL_HEADERS,
                                     whdrs ? (DWORD)-1 : 0,
                                     send_body ? (LPVOID)req->body : WINHTTP_NO_REQUEST_DATA,
                                     send_body ? (DWORD)req->body_len : 0,
                                     send_body ? (DWORD)req->body_len : 0, 0);
        free(whdrs);
        double t_send = qpc_now_us();
        ok = ok && WinHttpReceiveResponse(hreq, NULL);
        if (!ok) {
            if (req->cancel_flag && *req->cancel_flag)
                snprintf(r.error, sizeof(r.error), "cancelled");
            else
                snprintf(r.error, sizeof(r.error), "network error: WinHTTP %lu", GetLastError());
            WinHttpCloseHandle(hreq);
            WinHttpCloseHandle(conn);
            failed = 1;
            break;
        }
        // SKIP: WinHTTP exposes no per-phase DNS/TLS timings; send/receive marks approximate them.
        r.namelookup_us = t_send - t0;
        r.connect_us = t_send - t0;
        r.appconnect_us = wu.https ? t_send - t0 : 0.0;
        r.starttransfer_us = qpc_now_us() - t0;

        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(hreq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);

        char *location = (status >= 300 && status < 400)
                         ? win_query_header(hreq, WINHTTP_QUERY_LOCATION) : NULL;
        if (location && req->redirect == HOKKA_REDIR_ERROR) {
            snprintf(r.error, sizeof(r.error), "redirect disallowed by redirect=error policy");
            free(location);
            WinHttpCloseHandle(hreq);
            WinHttpCloseHandle(conn);
            failed = 1;
            break;
        }
        if (location && req->redirect == HOKKA_REDIR_FOLLOW) {
            if (hop >= 10) {
                snprintf(r.error, sizeof(r.error), "too many redirects (max 10)");
                free(location);
                WinHttpCloseHandle(hreq);
                WinHttpCloseHandle(conn);
                failed = 1;
                break;
            }
            char *next = resolve_redirect(cur, location);
            free(location);
            if (!next) {
                snprintf(r.error, sizeof(r.error), "out of memory");
                WinHttpCloseHandle(hreq);
                WinHttpCloseHandle(conn);
                failed = 1;
                break;
            }
            // 303, and 301/302 on non-GET/HEAD, rewrite the method to GET and drop the body.
            if (status == 303 || ((status == 301 || status == 302) &&
                                  _stricmp(method, "GET") != 0 && _stricmp(method, "HEAD") != 0)) {
                method = "GET";
                send_body = 0;
            }
            free(cur);
            cur = next; // validated at the top of the next iteration, BEFORE any request
            WinHttpCloseHandle(hreq);
            WinHttpCloseHandle(conn);
            continue;
        }
        free(location); // MANUAL (or 3xx without Location): return the redirect response itself

        // Capture headers of the final response: "\n"-separated, capped at 64 KiB [M:I3].
        char *raw = win_query_header(hreq, WINHTTP_QUERY_RAW_HEADERS_CRLF);
        if (raw) {
            char *w = raw;
            for (const char *q = raw; *q; q++) if (*q != '\r') *w++ = *q;
            *w = 0;
            if (strlen(raw) > 65536u) raw[65536u] = 0;
        }
        char *ctype = win_query_header(hreq, WINHTTP_QUERY_CONTENT_TYPE);

        int body_ok = win_read_body(hreq, &sink, req->cancel_flag, t0, r.error, sizeof(r.error));
        WinHttpCloseHandle(hreq);
        WinHttpCloseHandle(conn);
        if (!body_ok) {
            free(raw);
            free(ctype);
            failed = 1;
            break;
        }

        if (g_added_latency_ms > 0) net_sleep_ms(g_added_latency_ms);
        r.status_code = (long)status;
        r.final_url = _strdup(cur);
        r.content_type = ctype ? ctype : _strdup("application/octet-stream");
        r.resp_headers = raw ? raw : _strdup("");
        r.data = sink.buf ? sink.buf : (uint8_t *)calloc(1, 1);
        r.len = sink.len;
        *out_transfer_bytes = sink.len;
        r.starttransfer_us += (double)g_added_latency_ms * 1000.0;
        r.total_us = qpc_now_us() - t0;
        r.ok = (status >= 200 && status < 400);
        if (!r.ok) snprintf(r.error, sizeof(r.error), "HTTP %ld", r.status_code);
        break;
    }
    if (!cur && !failed) snprintf(r.error, sizeof(r.error), "out of memory");
    if (failed) {
        free(sink.buf);
        // Zero every field before `error` (its last member); keep the error text.
        memset(&r, 0, offsetof(HokkaFetchResult, error));
    }
    free(cur);
    WinHttpCloseHandle(session);
    return r;
}

// Public extended fetch entry point; delegates to WinHTTP impl and notifies leaf observer [M:Y8].
HokkaFetchResult hokka_net_fetch_ex(const HokkaFetchRequest *req) {
    size_t xfer = 0;
    int blocked = 0;
    HokkaFetchResult r;
    if (net_serve_override(req, &r)) {           // DevTools edit, served as if fetched
        emit_net_event(req, &r, r.len, 0);
        return r;
    }
    r = net_fetch_ex_win(req, &xfer, &blocked);
    emit_net_event(req, &r, xfer, blocked);
    return r;
}

HokkaFetchResult hokka_net_fetch(const char *url, HokkaNetPolicy policy,
                                 const volatile int *cancel_flag) {
    HokkaFetchRequest req;
    memset(&req, 0, sizeof(req));
    req.url = url;
    req.method = "GET";
    req.policy = policy;
    req.redirect = HOKKA_REDIR_FOLLOW;
    req.cancel_flag = cancel_flag;
    return hokka_net_fetch_ex(&req);
}

void hokka_net_free(HokkaFetchResult *res) {
    if (!res) return;
    free(res->data);
    free(res->final_url);
    free(res->content_type);
    free(res->resp_headers);
    memset(res, 0, sizeof(*res));
}

#endif // _WIN32
