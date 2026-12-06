// ============================================================================
// host/hokka_v8.h — C ABI for Hokka's integrated real V8 document runtime
// ============================================================================
//
// WHY
//   Integrates real V8 (rusty_v8 staticlib) directly into the Hokka CLI and
//   native macOS Hokka.app while preserving Y8 one-way flow [M:Y8] [M:M3].
//
// WHAT
//   Declares hokka_v8_init() and hokka_v8_run_document_scripts(), which creates
//   a fresh V8 Isolate/Realm for the loaded Goose document, exposes Document /
//   Element / EventTarget / Timers / Microtasks backed by Goose generational
//   handles, executes captured <script> tags with a watchdog timeout, drains
//   microtasks & timers, and triggers style/layout recomputation.
//
// WHERE
//   cli/hokka_cli.c / macos/main.m ──calls──▶ libhokka_v8.a (host/v8-host/src/lib.rs)
//                                               └──calls──▶ hokka_* (Goose core)
//
// INVARIANTS
//   - Goose never calls V8 [M:Y8].
//   - Every Element wrapper holds only a 64-bit Goose generational handle;
//     no shadow DOM exists on the V8 side [M:HANDLE].
//   - Watchdog TerminateExecution guarantees runaway scripts cannot hang host.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:0.5.2§9.2] [M:0.5.2§9.6]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initializes the global V8 platform once (idempotent).
void hokka_v8_init(void);

// Sets the current document URL (UTF-8) for window.location and document.URL,
// and advances the monotonic document navigation epoch [M:0.5.2§6.1].
void hokka_v8_set_document_url(const char *url, size_t url_len);

// Returns the current monotonic document navigation epoch.
uint64_t hokka_v8_doc_epoch(void);
uint64_t hokka_v8_bump_doc_epoch(void);

// Host-provided network fetch response for ES modules and fetch() [M:M2] [M:M3].
typedef struct {
    int32_t  ok;
    int32_t  status_code;
    uint8_t *body;
    size_t   body_len;
    char    *final_url;
    char    *content_type;
    char    *resp_headers;
    char     error[256];
} HokkaV8FetchResp;

typedef void (*HokkaV8FetchFn)(
    const char *method, const char *url,
    const char *req_headers, const uint8_t *body, size_t body_len,
    int32_t redirect_mode, HokkaV8FetchResp *out_resp);

typedef void (*HokkaV8FetchFreeFn)(HokkaV8FetchResp *resp);

// Registers the central network broker callback used by V8 ES modules and fetch().
void hokka_v8_set_fetch_callback(HokkaV8FetchFn fetch_fn, HokkaV8FetchFreeFn free_fn);

// Executes all inline and fetched external <script> tags captured in the currently
// loaded Goose document inside a fresh isolated V8 realm, drains microtasks and
// timers, fires DOMContentLoaded/load, and recomputes styles + layout for `viewport_w`.
// Returns 0 on success, nonzero on JS error or watchdog timeout (details in err_buf).
int hokka_v8_run_document_scripts(float viewport_w, uint32_t timeout_ms,
                                  char *err_buf, size_t err_cap);

// Copies the JSON payload reported by upstream testharnessreport.js (if any)
// from the most recent `hokka_v8_run_document_scripts` run into `out_buf`.
// Returns bytes written (0 if no WPT report was emitted).
size_t hokka_v8_take_wpt_report(char *out_buf, size_t out_cap);

// Resolves `rel` against optional `base` per the WHATWG URL Standard [M:Y4] [M:M2].
// Returns 0 on success (writes NUL-terminated href to out_buf), nonzero on invalid URL.
int hokka_whatwg_url_resolve(const char *base, size_t base_len,
                             const char *rel, size_t rel_len,
                             char *out_buf, size_t out_cap, size_t *out_len);

#ifdef __cplusplus
}
#endif
