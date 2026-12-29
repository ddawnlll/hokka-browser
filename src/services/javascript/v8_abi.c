// ============================================================================
// src/services/javascript/v8_abi.c — hokka_js_abi.h implemented by the V8 engine
// ============================================================================
//
// WHY
//   Shells talk to one engine-neutral ABI [M:JS_ABI]. V8 is the only
//   engine today, so this file maps hokka_js_* onto hokka_v8_*, and owns the
//   `--no-js` guarantee: until hokka_js_init() runs, nothing reaches V8, so no
//   isolate, platform or heap is ever created.
//
// WHAT
//   One readiness flag and thin forwarders. Each forwarder returns the
//   documented "unavailable" value while the engine is not initialised.
//
// WHERE
//   shells ──calls──▶ hokka_js_* (this file) ──calls──▶ hokka_v8_* (host/v8-host/src/lib.rs)
//   Compiled by host/v8-host/build.rs into hokka_v8.lib / libhokka_v8.a.
//
// INVARIANTS
//   - Leaf forwarding: never calls back into a shell [M:Y8].
//   - Single thread (the goose_init thread); the flag needs no atomics.
//   - Epoch functions forward unconditionally: they only touch an atomic
//     counter and never start V8.
//
// MONOGRAPH   [M:JS_ABI] [M:PORTABILITY] [M:Y8] [M:M3]
// ============================================================================

#include "services/javascript/js_abi.h"
#include "services/javascript/v8_runtime.h"

// Set once hokka_v8_init() has run; 0 means the --no-js state.
static int g_js_ready = 0;

// Writes a NUL-terminated message into a caller buffer (truncating).
static void put_err(char *buf, size_t cap, const char *msg) {
    if (!buf || cap == 0) {
        return;
    }
    size_t i = 0;
    for (; msg[i] && i + 1 < cap; i++) {
        buf[i] = msg[i];
    }
    buf[i] = 0;
}

// Starts the V8 platform once.
int hokka_js_init(void) {
    hokka_v8_init();
    g_js_ready = 1;
    return 0;
}

// 1 after hokka_js_init().
int hokka_js_ready(void) {
    return g_js_ready;
}

// "v8" once initialised, else "none".
const char *hokka_js_engine_name(void) {
    return g_js_ready ? "v8" : "none";
}

// Document URL for the next realm; ignored without an engine.
void hokka_js_set_document_url(const char *url, size_t url_len) {
    if (g_js_ready) {
        hokka_v8_set_document_url(url, url_len);
    }
}

// Current navigation epoch (engine-independent counter).
uint64_t hokka_js_doc_epoch(void) {
    return hokka_v8_doc_epoch();
}

// Advances the navigation epoch and drops any idle realm.
uint64_t hokka_js_bump_doc_epoch(void) {
    return hokka_v8_bump_doc_epoch();
}

// Registers the host broker with the engine; ignored without an engine.
void hokka_js_set_fetch_callback(HokkaJsFetchFn fetch_fn, HokkaJsFetchFreeFn free_fn) {
    if (g_js_ready) {
        hokka_v8_set_fetch_callback(fetch_fn, free_fn);
    }
}

// Runs document scripts; fails with a message when JS is off (--no-js).
int hokka_js_run_document_scripts(float viewport_w, uint32_t timeout_ms,
                                  char *err_buf, size_t err_cap) {
    if (!g_js_ready) {
        put_err(err_buf, err_cap, "JavaScript disabled (--no-js)");
        return 1;
    }
    return hokka_v8_run_document_scripts(viewport_w, timeout_ms, err_buf, err_cap);
}

// Last WPT report; empty without an engine.
size_t hokka_js_take_wpt_report(char *out_buf, size_t out_cap) {
    if (!g_js_ready) {
        put_err(out_buf, out_cap, "");
        return 0;
    }
    return hokka_v8_take_wpt_report(out_buf, out_cap);
}

// Console JSON; empty without an engine.
size_t hokka_js_console_json(char *out_buf, size_t out_cap) {
    if (!g_js_ready) {
        put_err(out_buf, out_cap, "");
        return 0;
    }
    return hokka_v8_console_json(out_buf, out_cap);
}

// Clears captured console state; nothing to clear without an engine.
void hokka_js_console_clear(void) {
    if (g_js_ready) {
        hokka_v8_console_clear();
    }
}

// DevTools eval; fails with an empty result without an engine.
int hokka_js_eval_console(const char *expr, size_t expr_len,
                          char *out_buf, size_t out_cap, int *out_is_error) {
    if (!g_js_ready) {
        put_err(out_buf, out_cap, "");
        if (out_is_error) {
            *out_is_error = 1;
        }
        return 1;
    }
    return hokka_v8_eval_console(expr, expr_len, out_buf, out_cap, out_is_error);
}

// Trusted-click eval at the shell viewport; empty result without an engine.
int hokka_js_click_eval(const char *expr, size_t expr_len, float viewport_w,
                        char *out_buf, size_t out_cap, int *out_is_error) {
    if (!g_js_ready) {
        put_err(out_buf, out_cap, "");
        if (out_is_error) *out_is_error = 1;
        return 1;
    }
    return hokka_v8_click_eval(expr, expr_len, viewport_w, out_buf, out_cap, out_is_error);
}

// Heap statistics; unavailable without an engine.
int hokka_js_heap_stats(HokkaJsHeapStats *out) {
    if (!g_js_ready) {
        return 1;
    }
    return hokka_v8_heap_stats(out);
}

// Memory-pressure GC hint; nothing to collect without an engine.
void hokka_js_low_memory_notification(void) {
    if (g_js_ready) {
        hokka_v8_low_memory_notification();
    }
}

// Storage snapshot; empty without an engine.
size_t hokka_js_storage_json(char *out_buf, size_t out_cap) {
    if (!g_js_ready) {
        put_err(out_buf, out_cap, "");
        return 0;
    }
    return hokka_v8_storage_json(out_buf, out_cap);
}
