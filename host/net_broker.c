// ============================================================================
// host/net_broker.c — libcurl HTTP/HTTPS & local file network broker
// ============================================================================
//
// WHY
//   Provides Hokka's host-side network broker using mature platform TLS and
//   HTTP (libcurl + OpenSSL on Linux, libcurl + SecureTransport on macOS)
//   with strict scheme filtering, redirect limits, size caps, and cancellation.
//
// WHAT
//   Implements hokka_net_fetch() and hokka_net_free() for http://, https://,
//   and file:// URLs under HOKKA_NET_LOCAL_ONLY or HOKKA_NET_PUBLIC policy.
//
// WHERE
//   cli/hokka_cli.c, macos/main.m, host/v8-host ──calls──▶ host/net_broker.c
//
// INVARIANTS
//   - Rejects non-http(s)/file schemes (javascript:, ftp:, data:, etc.).
//   - Caps response body at 16 MiB and redirects at 10 hops.
//   - TLS verification (SSL_VERIFYPEER=1, SSL_VERIFYHOST=2) is never disabled.
//
// MONOGRAPH   [M:M2] [M:0.5.2§4.1] [M:0.5.2§12.1]
// ============================================================================

#include "net_broker.h"

#include <curl/curl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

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
    if (strncasecmp(p, "localhost", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "127.0.0.1", 9) == 0 &&
        (p[9] == ':' || p[9] == '/' || p[9] == '\0')) return 1;
    if (strncmp(p, "[::1]", 5) == 0 &&
        (p[5] == ':' || p[5] == '/' || p[5] == '\0')) return 1;
    return 0;
}

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decodes a file:// path component: strips optional "localhost" authority,
// strips ?query / #fragment, and percent-decodes %XX sequences.
static void decode_file_url_path(const char *raw, char *out, size_t out_sz) {
    if (strncasecmp(raw, "localhost/", 10) == 0) raw += 9; // keep leading '/'
    size_t j = 0;
    for (size_t i = 0; raw[i] && raw[i] != '?' && raw[i] != '#' && j + 1 < out_sz; i++) {
        if (raw[i] == '%' && raw[i + 1] && raw[i + 2]) {
            int hi = hex_digit(raw[i + 1]);
            int lo = hex_digit(raw[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out[j++] = (char)((hi << 4) | lo);
                i += 2;
                continue;
            }
        }
        out[j++] = raw[i];
    }
    out[j] = '\0';
}

static HokkaFetchResult fetch_local_file(const char *raw_path) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    char path[4096];
    decode_file_url_path(raw_path, path, sizeof(path));
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(r.error, sizeof(r.error), "cannot open local file: %.180s (%s)", path, strerror(errno));
        return r;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); snprintf(r.error, sizeof(r.error), "seek failed"); return r; }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > HOKKA_MAX_BODY_BYTES) {
        fclose(f);
        snprintf(r.error, sizeof(r.error), "file size out of bounds");
        return r;
    }
    rewind(f);
    r.data = (uint8_t *)malloc((size_t)sz + 1);
    if (!r.data) { fclose(f); snprintf(r.error, sizeof(r.error), "out of memory"); return r; }
    r.len = fread(r.data, 1, (size_t)sz, f);
    r.data[r.len] = 0;
    fclose(f);
    r.ok = 1;
    r.status_code = 200;
    r.final_url = strdup(path);
    r.content_type = strdup("text/html; charset=utf-8");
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

HokkaFetchResult hokka_net_fetch_ex(const HokkaFetchRequest *req) {
    HokkaFetchResult r;
    memset(&r, 0, sizeof(r));
    if (!req || !req->url || !req->url[0]) {
        snprintf(r.error, sizeof(r.error), "empty URL");
        return r;
    }

    const char *url = req->url;
    HokkaNetPolicy policy = req->policy;

    if (strncmp(url, "file://", 7) == 0) {
        return fetch_local_file(url + 7);
    }

    int is_http = (strncasecmp(url, "http://", 7) == 0);
    int is_https = (strncasecmp(url, "https://", 8) == 0);
    if (!is_http && !is_https) {
        snprintf(r.error, sizeof(r.error), "blocked URL scheme (only http, https, file allowed)");
        return r;
    }

    if (policy == HOKKA_NET_LOCAL_ONLY && !is_localhost_url(url)) {
        snprintf(r.error, sizeof(r.error), "blocked by LOCAL_ONLY security policy: %.180s", url);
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
        snprintf(r.error, sizeof(r.error), "redirect escaped LOCAL_ONLY policy: %.180s", eff_url);
        free(sink.buf);
        free(hdr_sink.buf);
        curl_easy_cleanup(curl);
        return r;
    }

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
    r.starttransfer_us = (double)t_ttfb;
    r.total_us = (double)t_tot;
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
