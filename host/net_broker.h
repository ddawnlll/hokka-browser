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
//   CLI / macOS shell / V8 fetch host ──calls──▶ host/net_broker.c (libcurl)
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

typedef enum {
    HOKKA_NET_LOCAL_ONLY = 0, // Allows file:// and http(s):// to localhost / 127.0.0.1 / [::1] only
    HOKKA_NET_PUBLIC     = 1  // Allows http(s):// to public hosts with TLS verification + file://
} HokkaNetPolicy;

typedef struct {
    int      ok;
    long     status_code;
    uint8_t *data;
    size_t   len;
    char    *final_url;
    char    *content_type;
    char     error[256];
} HokkaFetchResult;

// Fetches `url` under `policy`. If `cancel_flag` is non-NULL and becomes nonzero,
// the transfer is aborted immediately. Always call hokka_net_free(&res).
HokkaFetchResult hokka_net_fetch(const char *url, HokkaNetPolicy policy,
                                 const volatile int *cancel_flag);

// Releases all buffers owned by `res` and zeroes the struct.
void hokka_net_free(HokkaFetchResult *res);
