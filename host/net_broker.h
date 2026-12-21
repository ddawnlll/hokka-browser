// ============================================================================
// host/net_broker.h — Central authority network broker interface
// ============================================================================
//
// WHY
//   Monograph §4.1 and §12 (M2) place all network authority in a central host
//   broker (never inside V8 or Goose) with explicit scheme/origin policies,
//   TLS verification, redirect limits, size caps, cancellation, and DevTools
//   network observation/throttling [M:M2] [M:Y8].
//
// WHAT
//   Declares HokkaNetPolicy, HokkaFetchResult, HokkaNetEvent,
//   hokka_net_fetch(), hokka_net_fetch_ex(), hokka_net_free(), and the
//   DevTools observer/block/throttle hooks and diagnostic URL redaction.
//
// WHERE
//   CLI / macOS / Windows shell / V8 fetch host ──calls──▶ host/net_broker.c
//                                                          (libcurl / WinHTTP)
//   host/net_broker.c ──notifies──▶ HokkaNetObserverFn (leaf callback; no Goose)
//
// INVARIANTS
//   - Only http://, https://, and file:// (when permitted) are allowed.
//   - TLS peer and host verification are always enabled for https://.
//   - Caller owns HokkaFetchResult and must release it with hokka_net_free().
//   - Observer callbacks are strictly leaf C and never call Goose [M:Y8].
//
// MONOGRAPH   [M:M2] [M:Y8] [M:0.5.2§4.1] [M:0.5.2§12.1]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Returns a borrowed label, hiding raw paths, drive prefixes and these schemes even when nested:
// filesystem:, file:, content:, view-source:, jar:, zip:, data:, javascript:, blob:, tel:,
// sip:, sips:, xmpp:, skype:, facetime:, facetime-audio:, sms:, smsto:, mms:, mmsto:, mailto:, geo: and
// otpauth: URLs, URLs over 160 bytes and those with percent signs, potential credentials,
// malformed UTF-8, ASCII and C1 controls,
// line breaks, invisible break controls, invisible operators, bidi or legacy controls.
const char *hokka_net_diagnostic_url(const char *url);

// Decode bytes after file:// for fetch and CLI output collision checks.
// Requires an empty or localhost authority and a slash before the path.
// Returns zero on invalid input or insufficient space; discard partial output.
int hokka_net_decode_file_url_path(const char *raw, char *path, size_t capacity);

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

// Leaf telemetry event delivered to the registered DevTools observer on every
// fetch completion (including blocked, offline, and error paths) [M:Y8].
typedef struct {
    const char *method;
    const char *url;
    const char *content_type;
    const char *resp_headers;
    long        status_code;
    size_t      transfer_bytes;
    size_t      decoded_bytes;
    double      dns_us, connect_us, tls_us, ttfb_us, total_us;
    int         blocked;
    int         ok;
    const char *error;
} HokkaNetEvent;

// Observer callback type; must be strictly leaf C (never calls Goose) [M:Y8].
typedef void (*HokkaNetObserverFn)(const HokkaNetEvent *ev, void *ctx);

// Registers or clears (fn == NULL) the global DevTools network observer.
void hokka_net_set_observer(HokkaNetObserverFn fn, void *ctx);

// Sets a URL substring block pattern (NULL or "" clears blocking).
void hokka_net_set_block_pattern(const char *substr_or_null);

// Configures synthetic latency (added_latency_ms) and offline mode (offline != 0).
void hokka_net_set_throttle_ms(uint32_t added_latency_ms, int offline);

// Serves GET `url` from a copy of `data` until replaced; url NULL clears every
// override. How DevTools applies edits to remote files for this session.
// Returns 0 if memory ran out or 16 URLs are already overridden.
int hokka_net_set_override(const char *url, const void *data, size_t len);

#ifdef __cplusplus
}
#endif
