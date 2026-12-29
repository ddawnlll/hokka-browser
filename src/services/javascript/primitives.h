// ============================================================================
// src/services/javascript/primitives.h — engine-neutral JS host primitives (C ABI)
// ============================================================================
//
// WHY
//   Hokka's JS engine is replaceable [M:JS_ABI]. The `__hk_*` primitive
//   bodies, the CORS/origin checks and the ES module-specifier resolution are
//   engine-neutral, so they live once, in C, instead of inside the V8 adapter.
//   Security logic that exists once cannot drift between engines (#19).
//
// WHAT
//   - DOM primitives: thin wrappers over the Goose `hokka_dom_*` exports with
//     plain C types (u64 handles, byte slices with lengths, float).
//   - Policy: CORS/origin check, remote→file:// block, JS MIME check, module
//     specifier resolution, fetch URL resolution, timer admission, console
//     level normalisation, navigation-epoch staleness.
//   - Broker call: invokes the host network broker callback with the same
//     argument rules the V8 adapter used.
//
// WHERE
//   host/v8-host/src/lib.rs (V8 adapter: value conversion only)
//     ──calls──▶ hk_js_*  (this header, host/js_prims.c)
//                  ├──calls──▶ hokka_dom_* / hokka_doc_title / hokka_recompute_and_layout (Goose core)
//                  ├──calls──▶ ada_* (WHATWG URL parser, already linked via ada-url)
//                  └──calls──▶ host network broker callback (leaf C, net_broker.c)
//
// INVARIANTS
//   - Leaf code: nothing here calls into a JS engine or back into a caller [M:Y8].
//   - Caller-owned buffers only. Text results use (out, cap, *out_len):
//     *out_len is the full length needed; at most `cap` bytes are written.
//     Functions are pure, so a caller may grow the buffer and call again.
//   - No heap allocation in js_prims.c; ada's parse objects are freed before
//     each function returns [M:PORTABILITY].
//   - Explicit integer widths; only standard C headers [M:PORTABILITY].
//
// MONOGRAPH   [M:JS_ABI] [M:PORTABILITY] [M:Y8] [M:HANDLE] [M:M2] [M:M3]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "services/javascript/js_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- status codes ----------------------------------------------------------

#define HK_JS_OK               0  // success
#define HK_JS_E_SCHEME_BLOCKED 1  // remote document fetching file://
#define HK_JS_E_NO_BROKER      2  // no network broker registered
#define HK_JS_E_URL_NUL        3  // URL contains a NUL byte
#define HK_JS_E_CORS           4  // CORS/origin check failed (message in out)
#define HK_JS_E_SPECIFIER      5  // invalid or bare module specifier (message in out)

// Returns the fixed message for a status without a formatted message
// (SCHEME_BLOCKED, NO_BROKER, URL_NUL); "" for any other status.
const char *hk_js_status_text(int32_t status);

// ---- DOM primitives (one-way calls into Goose [M:Y8] [M:HANDLE]) -----------
// Text getters return a pointer into Goose-owned memory valid until the next
// DOM call, or NULL with *out_len == 0 for an empty/absent result.

uint64_t hk_js_doc_root(void);
uint64_t hk_js_create_node(uint32_t kind, const uint8_t *name, uint64_t name_len,
                           const uint8_t *data, uint64_t data_len);
uint64_t hk_js_node_info(uint64_t h, uint32_t op);
uint32_t hk_js_tree_op(uint32_t op, uint64_t parent_h, uint64_t child_h, uint64_t ref_h);
uint64_t hk_js_find_by_id_in(uint64_t root_h, const uint8_t *id, uint64_t id_len);
const uint8_t *hk_js_doc_title(uint64_t *out_len);
const uint8_t *hk_js_tag_name(uint64_t h, uint64_t *out_len);
const uint8_t *hk_js_get_text(uint64_t h, uint64_t *out_len);
uint32_t hk_js_set_text(uint64_t h, const uint8_t *txt, uint64_t txt_len);
const uint8_t *hk_js_get_attr(uint64_t h, const uint8_t *name, uint64_t name_len,
                              uint64_t *out_len);
uint32_t hk_js_set_attr(uint64_t h, const uint8_t *name, uint64_t name_len,
                        const uint8_t *val, uint64_t val_len);
uint32_t hk_js_attr_mut(uint32_t op, uint64_t h, const uint8_t *name, uint64_t name_len);
const uint8_t *hk_js_attr_at(uint32_t op, uint64_t h, uint32_t idx, uint64_t *out_len);
const uint8_t *hk_js_data_op(uint32_t op, uint64_t h, const uint8_t *data, uint64_t data_len,
                             uint64_t *out_len);
uint32_t hk_js_is_alive(uint64_t h);
uint32_t hk_js_destroy_node(uint64_t h);
uint32_t hk_js_recompute_layout(float viewport_w);

// ---- small engine-neutral rules -----------------------------------------

#define HK_JS_MAX_TIMERS 4096u

// Admits a new timer when fewer than HK_JS_MAX_TIMERS are queued: writes
// *next_id to *out_id, advances *next_id and returns 1; returns 0 when full.
uint32_t hk_js_timer_admit(uint64_t queued, uint32_t *next_id, uint32_t *out_id);

#define HK_JS_LEVEL_INFO  0u
#define HK_JS_LEVEL_WARN  1u
#define HK_JS_LEVEL_ERROR 2u

// Maps a console level name to HK_JS_LEVEL_*; anything unknown is info.
uint32_t hk_js_console_level(const uint8_t *raw, uint64_t raw_len);

// True (1) when a realm created at `realm_epoch` must not start a fetch now
// that the document epoch is `current_epoch` [M:0.5.2§6.1].
uint32_t hk_js_epoch_stale(uint64_t realm_epoch, uint64_t current_epoch);

// ---- URL and security policy (#19) -------------------------------------

// Resolves a fetch() URL against the document URL. Writes `raw` unchanged
// when the document URL is empty or the parse fails. Always HK_JS_OK.
int32_t hk_js_resolve_fetch_url(const uint8_t *raw, uint64_t raw_len,
                                const uint8_t *doc_url, uint64_t doc_len,
                                uint8_t *out, uint64_t cap, uint64_t *out_len);

// Resolves an ES module specifier against its referrer (no base when the
// referrer is empty). HK_JS_OK writes the href; HK_JS_E_SPECIFIER writes the
// error message. Bare specifiers are rejected.
int32_t hk_js_resolve_module_specifier(const uint8_t *spec, uint64_t spec_len,
                                       const uint8_t *referrer, uint64_t ref_len,
                                       uint8_t *out, uint64_t cap, uint64_t *out_len);

// Same-origin / CORS check of a response, and the remote→file:// block
// [M:M2] [M:M3]. HK_JS_OK writes nothing; HK_JS_E_CORS writes the message.
int32_t hk_js_check_cors(const uint8_t *doc_url, uint64_t doc_len,
                         const uint8_t *req_url, uint64_t req_len,
                         const uint8_t *resp_headers, uint64_t hdr_len,
                         uint8_t *out, uint64_t cap, uint64_t *out_len);

// True (1) when `content_type` is a JavaScript MIME type, or `url` is a
// file:// .js/.mjs URL (the local broker reports text/html for those).
uint32_t hk_js_is_js_mime(const uint8_t *content_type, uint64_t ct_len,
                          const uint8_t *url, uint64_t url_len);

// Serialises a URL query string in the document encoding (#243).
// `input` is a UTF-8 string (the raw query, without the leading '?').
// Encodes `input` to `enc` bytes (a Lexbor encoding id from
// hokka_encoding_lookup / hokka_doc_encoding; 0x1b = UTF-8), percent-escapes
// every byte outside the URL query percent-encode set, and writes the result
// (without '?') with the (out, cap, *out_len) convention. Unmappable
// codepoints become "&#NNNN;" (then percent-escaped) per WHATWG URL §5.5.
// HK_JS_OK on success; HK_JS_E_CORS (message in out) on bad arguments.
int32_t hk_js_encode_query(const uint8_t *input, uint64_t input_len, int32_t enc,
                           uint8_t *out, uint64_t cap, uint64_t *out_len);

// ---- network broker call ------------------------------------------------

// Response filled by the host broker (one definition, in hokka_js_abi.h).
typedef HokkaJsFetchResp HkJsFetchResp;
typedef HokkaJsFetchFn   HkJsFetchFn;

// Calls the broker for one request. `method`, `url` and `req_headers` are
// byte slices that the caller NUL-terminates (byte [len] == 0); a method
// containing NUL becomes "GET", headers containing NUL become "".
// HK_JS_OK means `out` was filled by the broker and the caller must release it
// with the broker's free function. Any other status leaves `out` zeroed and
// names a fixed message (hk_js_status_text). `fetch_fn` may be NULL.
int32_t hk_js_broker_fetch(HkJsFetchFn fetch_fn,
                           const uint8_t *doc_url, uint64_t doc_len,
                           const uint8_t *method, uint64_t method_len,
                           const uint8_t *url, uint64_t url_len,
                           const uint8_t *req_headers, uint64_t hdr_len,
                           const uint8_t *body, uint64_t body_len,
                           int32_t redirect_mode, HkJsFetchResp *out);

#ifdef __cplusplus
}
#endif
