// ============================================================================
// host/hokka_js_abi.h — engine-neutral JavaScript ABI for every shell
// ============================================================================
//
// WHY
//   Shells must not know which JS engine runs a page [M:JS_ABI]. They call
//   this narrow surface only; the engine behind it is replaceable. Today the
//   only engine is V8 (host/hokka_js_v8.c → host/hokka_v8.h); QuickJS-ng is a
//   future, separately gated candidate and is not implemented. `--no-js` means
//   JS initialization is disabled for this process: when hokka_js_init() is never
//   called, no engine runtime is created and every other call here is an inert
//   no-op. The binary still links V8. SKIP: a genuinely V8-free build profile is
//   not provided; it is a separate build target, not this flag.
//
// WHAT
//   Init/readiness, document URL + navigation epoch, network broker callback,
//   run document scripts, WPT report, DevTools console/eval, heap statistics,
//   low-memory notification and storage snapshot.
//
// WHERE
//   windows/main.cpp, macos/main.m, linux/hokka_linux.c, cli/hokka_cli.c
//     ──calls──▶ hokka_js_* (this header)
//                  └──implemented by──▶ host/hokka_js_v8.c ──▶ hokka_v8_* (Rust V8 adapter)
//                                                                └──▶ hk_js_* (host/js_prims.c)
//
// INVARIANTS
//   - Every function runs on the goose_init thread.
//   - Before hokka_js_init(): no engine allocation; calls return the documented
//     "unavailable" value (0, empty output, nonzero status) [M:JS_ABI].
//   - The engine never calls back into a shell; Goose never calls the engine
//     [M:Y8]. Errors are status codes, never unwinding.
//   - Explicit integer widths; standard C headers only [M:PORTABILITY].
//
// MONOGRAPH   [M:JS_ABI] [M:PORTABILITY] [M:Y8] [M:M3] [M:0.5.2§6.1] [M:0.5.2§6.4]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---- lifecycle ------------------------------------------------------------

// Creates the JS engine platform once (idempotent). Shells skip it for --no-js.
// Returns 0 on success, nonzero when no engine is built in.
int hokka_js_init(void);

// 1 once hokka_js_init() succeeded, else 0 (the --no-js state).
int hokka_js_ready(void);

// Name of the active engine ("v8"), or "none" before hokka_js_init().
const char *hokka_js_engine_name(void);

// ---- document --------------------------------------------------------------

// Sets the document URL (UTF-8) for window.location / document.URL and
// advances the navigation epoch of the Goose-selected document [M:0.5.2§6.1].
// No-op before init. The other document's URL/epoch/realm are untouched (#206).
void hokka_js_set_document_url(const char *url, size_t url_len);

// Current navigation epoch of the Goose-selected document, and its advance
// on navigation/stop. Allocation-free; valid with or without an engine
// [M:0.5.2§6.1].
uint64_t hokka_js_doc_epoch(void);
uint64_t hokka_js_bump_doc_epoch(void);

// Network response the host broker fills for ES modules and fetch() [M:M2].
typedef struct {
    int32_t  ok;
    int32_t  status_code;
    uint8_t *body;
    size_t   body_len;
    char    *final_url;
    char    *content_type;
    char    *resp_headers;
    char     error[256];
} HokkaJsFetchResp;

typedef void (*HokkaJsFetchFn)(
    const char *method, const char *url,
    const char *req_headers, const uint8_t *body, size_t body_len,
    int32_t redirect_mode, HokkaJsFetchResp *out_resp);

typedef void (*HokkaJsFetchFreeFn)(HokkaJsFetchResp *resp);

// Registers the host network broker. No-op before init.
void hokka_js_set_fetch_callback(HokkaJsFetchFn fetch_fn, HokkaJsFetchFreeFn free_fn);

// Runs the loaded document's scripts in a fresh realm, drains microtasks and
// timers, fires DOMContentLoaded/load, recomputes layout for `viewport_w`.
// Returns 0 on success; nonzero on JS error, timeout, or no engine (message
// in err_buf).
int hokka_js_run_document_scripts(float viewport_w, uint32_t timeout_ms,
                                  char *err_buf, size_t err_cap);

// Copies the last testharness report JSON; returns bytes written (0 if none).
size_t hokka_js_take_wpt_report(char *out_buf, size_t out_cap);

// ---- DevTools ------------------------------------------------------------------

#define HOKKA_JS_HAS_DEVTOOLS 1

typedef struct {
    uint64_t total_heap_bytes;
    uint64_t used_heap_bytes;
    uint64_t heap_limit_bytes;
    uint64_t external_memory_bytes;
    uint64_t malloced_bytes;
    uint64_t peak_malloced_bytes;
} HokkaJsHeapStats;

// Copies captured console messages as a JSON array; returns bytes written.
size_t hokka_js_console_json(char *out_buf, size_t out_cap);

// Clears captured console messages and null-origin hints.
void hokka_js_console_clear(void);

// Evaluates a DevTools console expression in the active realm. Returns 0 on
// success; nonzero on internal error or no engine.
int hokka_js_eval_console(const char *expr, size_t expr_len,
                          char *out_buf, size_t out_cap, int *out_is_error);

// Fires a trusted MouseEvent('click') on the element owning document point
// (doc_x, doc_y) in the page document, then relayouts at viewport_w. This is
// the host side of a real pointer click [M:Y8] [M:M2]: Goose resolves the
// owner handle (core/pointer.goose), this evaluates
// __hokka_ref_node(slot & 0xffffffff).dispatchEvent(...) so capture/bubble
// and activation behavior (submit/reset/checkbox) run in the JS realm.
// Returns 1 when an event was dispatched, 0 when JS is off or nothing was hit.
int hokka_js_click_at(float doc_x, float doc_y, float viewport_w);

// Viewport-aware eval behind hokka_js_click_at (host/page_pointer.c):
// evaluates `expr` in the active realm and relayouts at `viewport_w`.
// Shells never call this directly; it shares the trusted-click path only.
int hokka_js_click_eval(const char *expr, size_t expr_len, float viewport_w,
                        char *out_buf, size_t out_cap, int *out_is_error);

// Forwards one key to the core-focused page control (core/form.goose):
// code 8=Backspace, 13/28=Enter (submit), uni=printable code point.
// Returns 1 when the core consumed the key, else 0. After an Enter submit
// the caller navigates via hokka_form_submit's sibling export below.
int hokka_js_form_key(uint32_t code, uint32_t unicode);

// Fills engine heap statistics. Returns 0 on success, nonzero with no engine.
int hokka_js_heap_stats(HokkaJsHeapStats *out);

// Low-memory pressure notification to the engine [M:0.5.2§6.4].
void hokka_js_low_memory_notification(void);

// Copies the cookie/localStorage/sessionStorage JSON snapshot; returns bytes.
size_t hokka_js_storage_json(char *out_buf, size_t out_cap);

#ifdef __cplusplus
}
#endif
