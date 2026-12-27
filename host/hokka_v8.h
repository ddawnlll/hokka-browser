// ============================================================================
// host/hokka_v8.h — C ABI for Hokka's integrated real V8 document runtime
// ============================================================================
//
// WHY
//   Integrates real V8 (rusty_v8 staticlib) directly into the Hokka CLI and
//   native macOS Hokka.app while preserving Y8 one-way flow [M:Y8] [M:M3].
//
// WHAT
//   Declares hokka_v8_init(), hokka_v8_run_document_scripts(), URL resolution,
//   and Y8-compliant DevTools inspection/control exports (console capture with
//   null-origin tracking, live REPL eval, V8 heap stats, low-memory GC
//   notification, and DOM storage snapshot).
//
// WHERE
//   shells ──calls──▶ hokka_js_* (host/hokka_js_abi.h, host/hokka_js_v8.c)
//     ──calls──▶ libhokka_v8.a / hokka_v8.lib (host/v8-host/src/lib.rs)
//                  └──calls──▶ hokka_* (Goose core)
//
// INVARIANTS
//   - Goose never calls V8 [M:Y8].
//   - Every Element wrapper holds only a 64-bit Goose generational handle;
//     no shadow DOM exists on the V8 side [M:HANDLE].
//   - Watchdog TerminateExecution guarantees runaway scripts cannot hang host.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:0.5.2§6.3] [M:0.5.2§6.4] [M:0.5.2§9.2] [M:0.5.2§9.6] [M:JS_ABI]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

// Shared data types come from the engine-neutral ABI; shells include that
// header, not this one [M:JS_ABI].
#include "hokka_js_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// Initializes the global V8 platform once (idempotent).
void hokka_v8_init(void);

// Sets the current document URL (UTF-8) for window.location and document.URL,
// and advances the navigation epoch of the Goose-selected document
// [M:0.5.2§6.1] (#206).
void hokka_v8_set_document_url(const char *url, size_t url_len);

// Returns the current monotonic document navigation epoch of the
// Goose-selected document.
uint64_t hokka_v8_doc_epoch(void);
uint64_t hokka_v8_bump_doc_epoch(void);

// Host-provided network fetch response for ES modules and fetch() [M:M2] [M:M3].
typedef HokkaJsFetchResp   HokkaV8FetchResp;
typedef HokkaJsFetchFn     HokkaV8FetchFn;
typedef HokkaJsFetchFreeFn HokkaV8FetchFreeFn;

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
// Returns 0 for a complete NUL-terminated href, nonzero for invalid URLs or insufficient space.
int hokka_whatwg_url_resolve(const char *base, size_t base_len,
                             const char *rel, size_t rel_len,
                             char *out_buf, size_t out_cap, size_t *out_len);

// Real V8 isolate heap statistics snapshot [M:M3] [M:0.5.2§6.3] [M:0.5.2§6.4].
#define HOKKA_V8_HAS_DEVTOOLS 1

typedef HokkaJsHeapStats HokkaV8HeapStats;

// Copies the JSON array of captured console messages and uncaught exceptions
// (persisting across hokka_v8_run_document_scripts until cleared or next run)
// into `out_buf`. Returns bytes written (excluding NUL).
size_t hokka_v8_console_json(char *out_buf, size_t out_cap);

// Clears all captured V8 console messages and recorded null-origin hints.
void hokka_v8_console_clear(void);

// Evaluates a DevTools console expression against the active document realm
// (exposing $$(), $(), and rewriting @n<id> tokens to __hokka_ref_node(<id>)).
// Writes formatted output into `out_buf` and sets `*out_is_error` (0 or 1).
// Returns 0 on success, nonzero on internal error.
int hokka_v8_eval_console(const char *expr, size_t expr_len,
                          char *out_buf, size_t out_cap, int *out_is_error);

// Like hokka_v8_eval_console, but relayouts at the shell's real
// `viewport_w` afterwards (instead of the 900px console default), so a
// trusted click keeps the page geometry the user is looking at.
int hokka_v8_click_eval(const char *expr, size_t expr_len, float viewport_w,
                        char *out_buf, size_t out_cap, int *out_is_error);

// Populates `out` with real V8 get_heap_statistics() values from the active
// isolate (or the last recorded snapshot if disposed). Returns 0 on success.
int hokka_v8_heap_stats(HokkaV8HeapStats *out);

// Sends a low-memory pressure / GC notification to the active V8 isolate(s)
// and refreshes recorded heap statistics [M:0.5.2§6.4].
void hokka_v8_low_memory_notification(void);

// Copies a JSON snapshot of document.cookie, localStorage, and sessionStorage
// entries into `out_buf`. Returns bytes written (excluding NUL).
size_t hokka_v8_storage_json(char *out_buf, size_t out_cap);

#ifdef __cplusplus
}
#endif
