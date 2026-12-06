// ============================================================================
// host/net_broker.h — Central authority network broker interface
// ============================================================================
//
// WHY
//   Monograph §4.1 and §12 (M2) place all network authority in a central host
//   broker (never inside V8 or Goose) with explicit scheme/origin policies,
//   TLS verification, redirect limits, size caps, and cancellation [M:M2].
//
// WHAT
//   Declares HokkaNetPolicy, HokkaFetchResult, hokka_net_fetch(), and
//   hokka_net_free().
//
// WHERE
//   CLI / macOS shell / V8 fetch host ──calls──▶ host/net_broker.c
//                                                (libcurl on Unix, WinHTTP on Windows)
//
// INVARIANTS
//   - Only http://, https://, and file:// (when permitted) are allowed.
//   - TLS peer and host verification are always enabled for https://.
//   - Caller owns HokkaFetchResult and must release it with hokka_net_free().
//
// MONOGRAPH   [M:M2] [M:Y8] [M:0.5.2§4.1] [M:0.5.2§12.1]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HOKKA_NET_LOCAL_ONLY = 0, // Allows file:// and http(s):// to localhost / 127.0.0.1 / [::1] only
    HOKKA_NET_PUBLIC     = 1  // Allows http(s):// to public hosts with TLS verification + file://
} HokkaNetPolicy;

typedef enum {
    HOKKA_REDIR_FOLLOW = 0,
    HOKKA_REDIR_MANUAL = 1,
    HOKKA_REDIR_ERROR  = 2
} HokkaRedirectPolicy;

typedef struct {
    const char         *url;
    const char         *method;        // NULL or empty defaults to "GET"
    const char         *req_headers;   // Optional "\r\n"-separated "Key: Value" lines
    const uint8_t      *body;
    size_t              body_len;
    HokkaNetPolicy      policy;
    HokkaRedirectPolicy redirect;
    const volatile int *cancel_flag;
} HokkaFetchRequest;

typedef struct {
    int      ok;
    long     status_code;
    uint8_t *data;
    size_t   len;
    char    *final_url;
    char    *content_type;
    char    *resp_headers;   // Captured "\n"-separated "name: value" response headers
    double   namelookup_us;  // libcurl DNS lookup duration (us)
    double   connect_us;     // libcurl TCP connect duration (us)
    double   appconnect_us;  // libcurl TLS handshake duration (us)
    double   starttransfer_us; // libcurl TTFB (us)
    double   total_us;       // libcurl total transfer duration (us)
    char     error[256];
} HokkaFetchResult;

// Fetches `url` under `policy`. If `cancel_flag` is non-NULL and becomes nonzero,
// the transfer is aborted immediately. Always call hokka_net_free(&res).
HokkaFetchResult hokka_net_fetch(const char *url, HokkaNetPolicy policy,
                                 const volatile int *cancel_flag);

// Extended HTTP/HTTPS/file fetch supporting methods, headers, request body,
// redirect policy, and captured response headers [M:M2] [M:M3].
HokkaFetchResult hokka_net_fetch_ex(const HokkaFetchRequest *req);

// Releases all buffers owned by `res` and zeroes the struct.
void hokka_net_free(HokkaFetchResult *res);

#ifdef __cplusplus
}
#endif
