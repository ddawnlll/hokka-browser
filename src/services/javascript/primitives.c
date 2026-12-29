// ============================================================================
// src/services/javascript/primitives.c — engine-neutral JS host primitives (leaf C)
// ============================================================================
//
// WHY
//   The `__hk_*` primitive bodies, CORS/origin checks and ES module-specifier
//   resolution used to live inside the Rust V8 adapter. They do not depend on
//   any engine, so they move here, once, in plain C, ready for any adapter
//   behind `hokka_js_abi.h` [M:JS_ABI]. Security logic that exists once
//   cannot drift between engines (#19).
//
// WHAT
//   Implements host/js_prims.h: Goose DOM wrappers, the fetch/CORS/module
//   policy, and the host network broker call. Behaviour is byte-identical to
//   the Rust code it replaces (host/v8-host/src/lib.rs before #147 step 1),
//   including Rust `str::trim` (Unicode White_Space) semantics.
//
// WHERE
//   host/v8-host/src/lib.rs ──calls──▶ hk_js_* (this file)
//     this file ──calls──▶ hokka_dom_* etc.   (Goose core exports)
//               ──calls──▶ ada_*              (WHATWG URL parser C API, linked via ada-url)
//               ──calls──▶ HkJsFetchFn        (host broker, leaf C)
//   Compiled by host/v8-host/build.rs into hokka_v8.lib / libhokka_v8.a, so
//   every shell that links the V8 host also links this file.
//
// INVARIANTS
//   - Leaf code: never calls a JS engine or a caller back [M:Y8].
//   - No heap allocation of our own; every ada parse is freed before return.
//   - Text inputs are UTF-8 byte slices with explicit lengths (NULL ok if 0).
//   - Text outputs follow (out, cap, *out_len): *out_len is the full length;
//     at most `cap` bytes are written; no NUL terminator is added.
//   - Only standard C headers; explicit integer widths [M:PORTABILITY].
//   - DEPENDENCY: ada (already admitted via the ada-url crate); its C API is
//     declared below rather than including its header, to keep the build
//     independent of the crate's source path [M:PORTABILITY].
//
// MONOGRAPH   [M:JS_ABI] [M:PORTABILITY] [M:Y8] [M:HANDLE] [M:M2] [M:M3]
// ============================================================================

#include "services/javascript/primitives.h"

#include <stdbool.h>
#include <stdlib.h>

// ---- external leaf functions -------------------------------------------------

// Document-encoding encode leaf (core/encoding_lexbor.c, linked into the core
// archive; never calls back [M:Y8]). Declared here, like the ada API below,
// because the crate path is build-dependent [M:PORTABILITY].
extern int64_t hokka_encoding_encode_bytes(int32_t enc, const uint32_t *cps, int64_t n,
                                           const uint8_t *repl, int64_t repl_len,
                                           uint8_t *out, int64_t cap);

// Goose byte slice as passed by value to core exports.
typedef struct {
    const uint8_t *data;
    int64_t len;
} HkSl;

extern const uint8_t *hokka_doc_title(int64_t *out_len);
extern uint32_t hokka_recompute_and_layout(float viewport_w);
extern uint64_t hokka_dom_doc_root(void);
extern uint64_t hokka_dom_create_node(uint32_t kind, HkSl name, HkSl data);
extern uint64_t hokka_dom_node_info(uint64_t h, uint32_t op);
extern uint32_t hokka_dom_tree_op(uint32_t op, uint64_t parent_h, uint64_t child_h, uint64_t ref_h);
extern uint64_t hokka_dom_find_by_id_in(uint64_t root_h, HkSl id);
extern const uint8_t *hokka_dom_get_text(uint64_t h, int64_t *out_len);
extern uint32_t hokka_dom_set_text(uint64_t h, HkSl txt);
extern const uint8_t *hokka_dom_get_attr(uint64_t h, HkSl name, int64_t *out_len);
extern uint32_t hokka_dom_set_attr(uint64_t h, HkSl name, HkSl val);
extern uint32_t hokka_dom_attr_mut(uint32_t op, uint64_t h, HkSl name);
extern const uint8_t *hokka_dom_attr_at(uint32_t op, uint64_t h, uint32_t idx, int64_t *out_len);
extern const uint8_t *hokka_dom_data_op(uint32_t op, uint64_t h, HkSl data, int64_t *out_len);
extern const uint8_t *hokka_dom_tag_name(uint64_t h, int64_t *out_len);
extern uint32_t hokka_dom_is_alive(uint64_t h);
extern uint32_t hokka_dom_destroy(uint64_t h);

// ada C API (deps/ada_c.h of ada-url 4.x).
typedef void *HkAdaUrl;
typedef struct {
    const char *data;
    size_t length;
} HkAdaStr;

extern HkAdaUrl ada_parse(const char *input, size_t length);
extern HkAdaUrl ada_parse_with_base(const char *input, size_t input_length,
                                    const char *base, size_t base_length);
extern bool ada_is_valid(HkAdaUrl url);
extern void ada_free(HkAdaUrl url);
extern HkAdaStr ada_get_href(HkAdaUrl url);
extern HkAdaStr ada_get_protocol(HkAdaUrl url);
extern HkAdaStr ada_get_host(HkAdaUrl url);
extern HkAdaStr ada_get_port(HkAdaUrl url);

// ---- byte helpers ------------------------------------------------------------

// A borrowed byte range.
typedef struct {
    const uint8_t *p;
    uint64_t n;
} HkBytes;

// Caller-owned output buffer that counts the full length even past `cap`.
typedef struct {
    uint8_t *buf;
    uint64_t cap;
    uint64_t len;
} HkOut;

static const uint8_t HK_EMPTY[1] = { 0 };

// Never hands NULL to a callee: an empty slice points at a static byte.
static const uint8_t *nn(const uint8_t *p) {
    return p ? p : HK_EMPTY;
}

// Wraps (ptr, len) as a Goose slice.
static HkSl to_sl(const uint8_t *p, uint64_t n) {
    HkSl s = { nn(p), (int64_t)n };
    return s;
}

// Wraps (ptr, len) as HkBytes.
static HkBytes bytes(const uint8_t *p, uint64_t n) {
    HkBytes b = { nn(p), n };
    return b;
}

// Wraps a NUL-terminated literal as HkBytes.
static HkBytes lit(const char *s) {
    uint64_t n = 0;
    while (s[n]) {
        n += 1;
    }
    return bytes((const uint8_t *)s, n);
}

// Wraps an ada string view as HkBytes.
static HkBytes ada_bytes(HkAdaStr s) {
    return bytes((const uint8_t *)s.data, (uint64_t)s.length);
}

// True if `b` starts with the literal `prefix`.
static bool starts_with(HkBytes b, const char *prefix) {
    HkBytes p = lit(prefix);
    if (p.n > b.n) {
        return false;
    }
    for (uint64_t i = 0; i < p.n; i++) {
        if (b.p[i] != p.p[i]) {
            return false;
        }
    }
    return true;
}

// True if `b` ends with the literal `suffix`.
static bool ends_with(HkBytes b, const char *suffix) {
    HkBytes s = lit(suffix);
    if (s.n > b.n) {
        return false;
    }
    return starts_with(bytes(b.p + (b.n - s.n), s.n), suffix);
}

// True if `a` and the literal `s` are equal, ignoring ASCII case.
static bool eq_ignore_ascii_case(HkBytes a, const char *s) {
    HkBytes b = lit(s);
    if (a.n != b.n) {
        return false;
    }
    for (uint64_t i = 0; i < a.n; i++) {
        uint8_t x = a.p[i], y = b.p[i];
        if (x >= 'A' && x <= 'Z') x = (uint8_t)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (uint8_t)(y + 32);
        if (x != y) {
            return false;
        }
    }
    return true;
}

// True if the concatenation of segments `a` equals that of `b`.
static bool segs_equal(const HkBytes *a, uint32_t na, const HkBytes *b, uint32_t nb) {
    uint64_t la = 0, lb = 0;
    for (uint32_t i = 0; i < na; i++) la += a[i].n;
    for (uint32_t i = 0; i < nb; i++) lb += b[i].n;
    if (la != lb) {
        return false;
    }
    // Two cursors walk both segment lists byte by byte; lengths match, so
    // they reach the end together.
    uint32_t ia = 0, ib = 0;
    uint64_t oa = 0, ob = 0;
    for (;;) {
        while (ia < na && oa == a[ia].n) { ia++; oa = 0; }
        while (ib < nb && ob == b[ib].n) { ib++; ob = 0; }
        if (ia == na || ib == nb) {
            return ia == na && ib == nb;
        }
        if (a[ia].p[oa] != b[ib].p[ob]) {
            return false;
        }
        oa++;
        ob++;
    }
}

// Appends `b` to `o`, writing only what fits but counting all of it.
static void out_put(HkOut *o, HkBytes b) {
    for (uint64_t i = 0; i < b.n; i++) {
        if (o->len + i < o->cap) {
            o->buf[o->len + i] = b.p[i];
        }
    }
    o->len += b.n;
}

// Stores the final length of `o` in *out_len (if given).
static void out_done(const HkOut *o, uint64_t *out_len) {
    if (out_len) {
        *out_len = o->len;
    }
}

// Decodes one UTF-8 scalar at p[0..n); returns its length, or 0 if invalid.
static uint32_t utf8_decode(const uint8_t *p, uint64_t n, uint32_t *cp) {
    uint8_t c = p[0];
    uint32_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (len == 0 || len > n) {
        return 0;
    }
    uint32_t v = len == 1 ? c : (uint32_t)(c & (0x7F >> len));
    for (uint32_t i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            return 0;
        }
        v = (v << 6) | (uint32_t)(p[i] & 0x3F);
    }
    *cp = v;
    return len;
}

// Unicode White_Space, as Rust's char::is_whitespace.
static bool is_unicode_space(uint32_t c) {
    return (c >= 0x09 && c <= 0x0D) || c == 0x20 || c == 0x85 || c == 0xA0 ||
           c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 ||
           c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

// Trims Unicode White_Space from both ends, as Rust's str::trim.
static HkBytes trim(HkBytes b) {
    // 1. Leading whitespace, one scalar at a time.
    while (b.n > 0) {
        uint32_t cp = 0;
        uint32_t len = utf8_decode(b.p, b.n, &cp);
        if (len == 0 || !is_unicode_space(cp)) {
            break;
        }
        b.p += len;
        b.n -= len;
    }
    // 2. Trailing whitespace: step back over continuation bytes to a scalar start.
    while (b.n > 0) {
        uint64_t start = b.n - 1;
        while (start > 0 && b.n - start < 4 && (b.p[start] & 0xC0) == 0x80) {
            start -= 1;
        }
        uint32_t cp = 0;
        uint32_t len = utf8_decode(b.p + start, b.n - start, &cp);
        if (len != b.n - start || !is_unicode_space(cp)) {
            break;
        }
        b.n = start;
    }
    return b;
}

// True if `b` contains a NUL byte.
static bool has_nul(HkBytes b) {
    for (uint64_t i = 0; i < b.n; i++) {
        if (b.p[i] == 0) {
            return true;
        }
    }
    return false;
}

// True for a document URL served over http(s).
static bool is_remote(HkBytes url) {
    return starts_with(url, "http://") || starts_with(url, "https://");
}

// Parses `input` (against `base` when has_base); returns NULL if invalid.
static HkAdaUrl url_parse(HkBytes input, bool has_base, HkBytes base) {
    HkAdaUrl u = has_base
        ? ada_parse_with_base((const char *)input.p, (size_t)input.n,
                              (const char *)base.p, (size_t)base.n)
        : ada_parse((const char *)input.p, (size_t)input.n);
    if (!u) {
        return 0;
    }
    if (!ada_is_valid(u)) {
        ada_free(u);
        return 0;
    }
    return u;
}

// ---- status text ---------------------------------------------------------------

// Fixed message for a status without a formatted message.
const char *hk_js_status_text(int32_t status) {
    switch (status) {
    case HK_JS_E_SCHEME_BLOCKED: return "blocked cross-scheme fetch to file://";
    case HK_JS_E_NO_BROKER:      return "network broker not registered";
    case HK_JS_E_URL_NUL:        return "invalid URL containing NUL byte";
    default:                     return "";
    }
}

// ---- DOM primitives --------------------------------------------------------------

// Normalises a Goose text result: NULL and len 0 for empty/absent.
static const uint8_t *goose_text(const uint8_t *p, int64_t len, uint64_t *out_len) {
    if (!p || len <= 0) {
        *out_len = 0;
        return 0;
    }
    *out_len = (uint64_t)len;
    return p;
}

// Handle of the document root node.
uint64_t hk_js_doc_root(void) {
    return hokka_dom_doc_root();
}

// Creates a detached node of `kind` with tag `name` and character `data`.
uint64_t hk_js_create_node(uint32_t kind, const uint8_t *name, uint64_t name_len,
                           const uint8_t *data, uint64_t data_len) {
    return hokka_dom_create_node(kind, to_sl(name, name_len), to_sl(data, data_len));
}

// Reads node property `op` (parent, siblings, kind, …) of `h`.
uint64_t hk_js_node_info(uint64_t h, uint32_t op) {
    return hokka_dom_node_info(h, op);
}

// Applies tree mutation `op` (append, insert, remove, …).
uint32_t hk_js_tree_op(uint32_t op, uint64_t parent_h, uint64_t child_h, uint64_t ref_h) {
    return hokka_dom_tree_op(op, parent_h, child_h, ref_h);
}

// Finds the element with `id` under `root_h`; 0 if none.
uint64_t hk_js_find_by_id_in(uint64_t root_h, const uint8_t *id, uint64_t id_len) {
    return hokka_dom_find_by_id_in(root_h, to_sl(id, id_len));
}

// Document title text.
const uint8_t *hk_js_doc_title(uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_doc_title(&len);
    return goose_text(p, len, out_len);
}

// Tag name of element `h`.
const uint8_t *hk_js_tag_name(uint64_t h, uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_dom_tag_name(h, &len);
    return goose_text(p, len, out_len);
}

// Text content of `h`.
const uint8_t *hk_js_get_text(uint64_t h, uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_dom_get_text(h, &len);
    return goose_text(p, len, out_len);
}

// Replaces the text content of `h`.
uint32_t hk_js_set_text(uint64_t h, const uint8_t *txt, uint64_t txt_len) {
    return hokka_dom_set_text(h, to_sl(txt, txt_len));
}

// Value of attribute `name` on `h`.
const uint8_t *hk_js_get_attr(uint64_t h, const uint8_t *name, uint64_t name_len,
                              uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_dom_get_attr(h, to_sl(name, name_len), &len);
    return goose_text(p, len, out_len);
}

// Sets attribute `name` on `h` to `val`.
uint32_t hk_js_set_attr(uint64_t h, const uint8_t *name, uint64_t name_len,
                        const uint8_t *val, uint64_t val_len) {
    return hokka_dom_set_attr(h, to_sl(name, name_len), to_sl(val, val_len));
}

// Attribute mutation/query `op` (remove, has, toggle, …) for `name`.
uint32_t hk_js_attr_mut(uint32_t op, uint64_t h, const uint8_t *name, uint64_t name_len) {
    return hokka_dom_attr_mut(op, h, to_sl(name, name_len));
}

// Name or value (per `op`) of the attribute at `idx` on `h`.
const uint8_t *hk_js_attr_at(uint32_t op, uint64_t h, uint32_t idx, uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_dom_attr_at(op, h, idx, &len);
    return goose_text(p, len, out_len);
}

// Character-data operation `op` on `h` with argument `data`.
const uint8_t *hk_js_data_op(uint32_t op, uint64_t h, const uint8_t *data, uint64_t data_len,
                             uint64_t *out_len) {
    int64_t len = 0;
    const uint8_t *p = hokka_dom_data_op(op, h, to_sl(data, data_len), &len);
    return goose_text(p, len, out_len);
}

// 1 if `h` names a live node.
uint32_t hk_js_is_alive(uint64_t h) {
    return hokka_dom_is_alive(h);
}

// Destroys detached node `h`.
uint32_t hk_js_destroy_node(uint64_t h) {
    return hokka_dom_destroy(h);
}

// Recomputes style and layout for `viewport_w`.
uint32_t hk_js_recompute_layout(float viewport_w) {
    return hokka_recompute_and_layout(viewport_w);
}

// ---- small rules -------------------------------------------------------------------

// Admits a timer if the queue has room; 1 with *out_id set, else 0.
uint32_t hk_js_timer_admit(uint64_t queued, uint32_t *next_id, uint32_t *out_id) {
    if (queued >= HK_JS_MAX_TIMERS) {
        return 0;
    }
    *out_id = *next_id;
    *next_id = *out_id + 1;
    return 1;
}

// Console level name → HK_JS_LEVEL_*.
uint32_t hk_js_console_level(const uint8_t *raw, uint64_t raw_len) {
    HkBytes b = bytes(raw, raw_len);
    HkBytes warn = lit("warn"), err = lit("error");
    if (segs_equal(&b, 1, &warn, 1)) {
        return HK_JS_LEVEL_WARN;
    }
    if (segs_equal(&b, 1, &err, 1)) {
        return HK_JS_LEVEL_ERROR;
    }
    return HK_JS_LEVEL_INFO;
}

// 1 when a realm's fetch belongs to an older navigation [M:0.5.2§6.1].
uint32_t hk_js_epoch_stale(uint64_t realm_epoch, uint64_t current_epoch) {
    return realm_epoch != 0 && current_epoch != realm_epoch;
}

// ---- URL and security policy (#19) -------------------------------------------

// Writes `raw` resolved against the document URL, or `raw` itself.
int32_t hk_js_resolve_fetch_url(const uint8_t *raw, uint64_t raw_len,
                                const uint8_t *doc_url, uint64_t doc_len,
                                uint8_t *out, uint64_t cap, uint64_t *out_len) {
    HkOut o = { out, cap, 0 };
    HkBytes r = bytes(raw, raw_len);
    HkAdaUrl u = doc_len > 0 ? url_parse(r, true, bytes(doc_url, doc_len)) : 0;
    if (u) {
        out_put(&o, ada_bytes(ada_get_href(u)));
        ada_free(u);
    } else {
        out_put(&o, r);
    }
    out_done(&o, out_len);
    return HK_JS_OK;
}

// Resolves a relative or absolute module specifier; bare ones are errors.
int32_t hk_js_resolve_module_specifier(const uint8_t *spec, uint64_t spec_len,
                                       const uint8_t *referrer, uint64_t ref_len,
                                       uint8_t *out, uint64_t cap, uint64_t *out_len) {
    HkOut o = { out, cap, 0 };
    HkBytes s = bytes(spec, spec_len);
    bool url_like = starts_with(s, "./") || starts_with(s, "../") || starts_with(s, "/") ||
                    starts_with(s, "http://") || starts_with(s, "https://") ||
                    starts_with(s, "file://");
    if (!url_like) {
        out_put(&o, lit("bare module specifier '"));
        out_put(&o, s);
        out_put(&o, lit("' requires relative or URL path"));
        out_done(&o, out_len);
        return HK_JS_E_SPECIFIER;
    }
    HkAdaUrl u = url_parse(s, ref_len > 0, bytes(referrer, ref_len));
    if (!u) {
        out_put(&o, lit("invalid module specifier: "));
        out_put(&o, s);
        out_done(&o, out_len);
        return HK_JS_E_SPECIFIER;
    }
    out_put(&o, ada_bytes(ada_get_href(u)));
    ada_free(u);
    out_done(&o, out_len);
    return HK_JS_OK;
}

// Serialised origin of a URL as segments; `some` is false for opaque/invalid.
// Note: ada's host already includes the port; the extra ":port" matches the
// former Rust serialisation exactly (byte-identical requirement of #147).
typedef struct {
    HkAdaUrl url;
    HkBytes seg[5];
    uint32_t count;
    bool some;
} HkOrigin;

// Computes the origin of `url`; release with origin_close().
static HkOrigin origin_open(HkBytes url) {
    HkOrigin o = { 0 };
    o.url = url_parse(url, false, bytes(0, 0));
    if (!o.url) {
        return o;
    }
    HkBytes proto = ada_bytes(ada_get_protocol(o.url));
    HkBytes http = lit("http:"), https = lit("https:"), file = lit("file:");
    if (segs_equal(&proto, 1, &http, 1) || segs_equal(&proto, 1, &https, 1)) {
        HkBytes port = ada_bytes(ada_get_port(o.url));
        o.seg[o.count++] = proto;
        o.seg[o.count++] = lit("//");
        o.seg[o.count++] = ada_bytes(ada_get_host(o.url));
        if (port.n > 0) {
            o.seg[o.count++] = lit(":");
            o.seg[o.count++] = port;
        }
        o.some = true;
    } else if (segs_equal(&proto, 1, &file, 1)) {
        o.seg[o.count++] = lit("file://");
        o.some = true;
    }
    return o;
}

// Frees the parse behind an origin.
static void origin_close(HkOrigin *o) {
    if (o->url) {
        ada_free(o->url);
        o->url = 0;
    }
}

// Value of the first header line whose name equals `name` (ASCII case-insensitive).
static bool header_value(HkBytes raw, const char *name, HkBytes *value) {
    uint64_t i = 0;
    while (i < raw.n) {
        // 1. Cut one line at '\n' (a trailing '\r' is trimmed with the value).
        uint64_t end = i;
        while (end < raw.n && raw.p[end] != '\n') {
            end += 1;
        }
        HkBytes line = bytes(raw.p + i, end - i);
        i = end + 1;
        // 2. Split at the first ':'; lines without one are skipped.
        uint64_t colon = 0;
        while (colon < line.n && line.p[colon] != ':') {
            colon += 1;
        }
        if (colon == line.n) {
            continue;
        }
        if (eq_ignore_ascii_case(trim(bytes(line.p, colon)), name)) {
            *value = trim(bytes(line.p + colon + 1, line.n - colon - 1));
            return true;
        }
    }
    return false;
}

// Checks same-origin / CORS and blocks remote http(s) → file:// [M:M2] [M:M3].
int32_t hk_js_check_cors(const uint8_t *doc_url, uint64_t doc_len,
                         const uint8_t *req_url, uint64_t req_len,
                         const uint8_t *resp_headers, uint64_t hdr_len,
                         uint8_t *out, uint64_t cap, uint64_t *out_len) {
    HkOut o = { out, cap, 0 };
    HkBytes doc = bytes(doc_url, doc_len), req = bytes(req_url, req_len);

    // 1. A remote document never reaches the local file system.
    if (is_remote(doc) && starts_with(req, "file://")) {
        out_put(&o, lit("blocked cross-scheme fetch from remote origin to file://"));
        out_done(&o, out_len);
        return HK_JS_E_CORS;
    }

    // 2. Same origin passes; otherwise Access-Control-Allow-Origin must be
    //    '*' or the document origin.
    HkOrigin d = origin_open(doc), r = origin_open(req);
    bool ok = d.some && r.some && segs_equal(d.seg, d.count, r.seg, r.count);
    HkBytes acao;
    if (!ok && header_value(bytes(resp_headers, hdr_len), "access-control-allow-origin", &acao)) {
        HkBytes star = lit("*");
        ok = segs_equal(&acao, 1, &star, 1) || (d.some && segs_equal(d.seg, d.count, &acao, 1));
    }
    origin_close(&d);
    origin_close(&r);

    // 3. A document without a URL (local judge runs) is not restricted.
    if (ok || doc_len == 0) {
        out_done(&o, out_len);
        return HK_JS_OK;
    }
    out_put(&o, lit("CORS blocked cross-origin request to "));
    out_put(&o, req);
    out_done(&o, out_len);
    return HK_JS_E_CORS;
}

// JavaScript MIME check for module/script responses.
uint32_t hk_js_is_js_mime(const uint8_t *content_type, uint64_t ct_len,
                          const uint8_t *url, uint64_t url_len) {
    // 1. Essence: up to the first ';', trimmed, compared case-insensitively.
    HkBytes ct = bytes(content_type, ct_len);
    uint64_t semi = 0;
    while (semi < ct.n && ct.p[semi] != ';') {
        semi += 1;
    }
    ct = trim(bytes(ct.p, semi));
    static const char *const js_types[] = {
        "text/javascript", "application/javascript", "text/ecmascript",
        "application/ecmascript", "application/x-javascript",
    };
    for (uint32_t i = 0; i < sizeof js_types / sizeof js_types[0]; i++) {
        if (eq_ignore_ascii_case(ct, js_types[i])) {
            return 1;
        }
    }
    // 2. The local file:// broker reports text/html; trust .js/.mjs there.
    HkBytes u = bytes(url, url_len);
    return starts_with(u, "file://") && (ends_with(u, ".js") || ends_with(u, ".mjs"));
}

// ---- document-encoding query serialiser (#243) --------------------------------

// True when `b` must be percent-escaped in a URL query (WHATWG URL §5.5:
// the query percent-encode set is the C0 control percent-encode set plus
// space, '"', '#', '<', '>'; the C0 set is every byte outside 0x20-0x7E).
// Bytes >= 0x80 -- the raw bytes of a legacy encoding -- are therefore
// escaped too, which is exactly how Big5 A1 40 serialises as "%A1@".
// The encode-then-escape order is the spec's. ('&' and ';' stay literal here;
// they are escaped only inside an unmappable replacement, below.)
static bool query_byte_is_escaped(uint8_t b) {
    return b < 0x20 || b > 0x7E || b == '"' || b == '#' || b == '<' || b == '>';
}

// Appends one byte %-escaped if needed, counting the full length.
static void out_put_query_byte(HkOut *o, uint8_t b) {
    static const char hex[] = "0123456789ABCDEF";
    if (query_byte_is_escaped(b)) {
        uint8_t esc[3] = { (uint8_t)'%', (uint8_t)hex[b >> 4], (uint8_t)hex[b & 0xF] };
        out_put(o, bytes(esc, 3));
    } else {
        out_put(o, bytes(&b, 1));
    }
}

// Appends "&", "#" or ";" of a numeric-character-reference replacement.
// These three are escaped in the replacement even though a literal '&' or
// ';' from the input stays raw in the query (WHATWG URL §5.5: the
// replacement is produced by the encode error handler, then percent-encoded).
static void out_put_replacement_byte(HkOut *o, uint8_t b) {
    static const char hex[] = "0123456789ABCDEF";
    if (b == '&' || b == '#' || b == ';') {
        uint8_t esc[3] = { (uint8_t)'%', (uint8_t)hex[b >> 4], (uint8_t)hex[b & 0xF] };
        out_put(o, bytes(esc, 3));
    } else {
        out_put(o, bytes(&b, 1));
    }
}

// Serialises `input` (UTF-8) in encoding `enc` as a URL query (#243).
// The input is decoded to codepoints (invalid sequences become U+FFFD, one
// per WHATWG maximal subpart), encoded with Lexbor, then percent-escaped.
// Unmappable codepoints become the ASCII text "&#NNNN;" before encoding, so
// stateful encoders (ISO-2022-JP) keep their escape state across the whole
// run, exactly as the WHATWG encode loop does. When the buffer is too small
// the full length is still reported and the caller retries (pure function).
int32_t hk_js_encode_query(const uint8_t *input, uint64_t input_len, int32_t enc,
                           uint8_t *out, uint64_t cap, uint64_t *out_len) {
    HkOut o = { out, cap, 0 };
    HkBytes in = bytes(input, input_len);

    // 1. Decode UTF-8 to codepoints. One codepoint per input byte is the
    //    proven upper bound (multi-byte sequences only shrink the count).
    uint64_t cap_cps = in.n ? in.n : 1;
    uint32_t *cps = (uint32_t *)malloc((size_t)cap_cps * sizeof(uint32_t));
    if (!cps) {
        out_put(&o, lit("encode_query: out of memory"));
        out_done(&o, out_len);
        return HK_JS_E_CORS;
    }
    int64_t n_cps = 0;
    for (uint64_t i = 0; i < in.n;) {
        uint32_t cp = 0;
        uint32_t adv = utf8_decode(in.p + i, in.n - i, &cp);
        if (adv == 0) {  // invalid byte: one U+FFFD, advance one byte [M:0.5.2§10d]
            cps[n_cps++] = 0xFFFD;
            i += 1;
        } else {
            cps[n_cps++] = cp;
            i += adv;
        }
    }

    // 2. Encode run by run: mappable codepoints go through one whole-array
    //    encode (stateful encoders keep their escape state); each unmappable
    //    codepoint interrupts the run and emits its "&#NNNN;" replacement,
    //    percent-escaped, exactly as the WHATWG encode error handler does.
    //    One codepoint encodes to at most 4 bytes in every WHATWG encoding
    //    and "&#1114111;" is 10 bytes, so 16 per codepoint plus slack bounds
    //    every run.
    int64_t encoded_cap = n_cps * 16 + 16;
    uint8_t *encoded = (uint8_t *)malloc((size_t)encoded_cap);
    if (!encoded) {
        free(cps);
        out_put(&o, lit("encode_query: out of memory"));
        out_done(&o, out_len);
        return HK_JS_E_CORS;
    }
    uint8_t probe[16];
    int64_t run_start = 0;
    int64_t i = 0;
    while (i < n_cps) {
        uint32_t cp = cps[i];
        bool unmappable = hokka_encoding_encode_bytes(enc, &cp, 1, NULL, 0, probe, (int64_t)sizeof probe) < 0;
        if (unmappable) {
            if (i > run_start) {
                int64_t produced = hokka_encoding_encode_bytes(
                    enc, cps + run_start, i - run_start, NULL, 0, encoded, encoded_cap);
                if (produced < 0) {
                    free(encoded);
                    free(cps);
                    out_put(&o, lit("encode_query: encoding failed"));
                    out_done(&o, out_len);
                    return HK_JS_E_CORS;
                }
                for (int64_t k = 0; k < produced; k++) {
                    out_put_query_byte(&o, encoded[k]);
                }
            }
            out_put_replacement_byte(&o, '&');
            out_put_replacement_byte(&o, '#');
            if (cp == 0) {
                out_put(&o, lit("0"));
            } else {
                uint32_t digits[8];
                int nd = 0;
                uint32_t v = cp;
                while (v > 0) { digits[nd++] = v % 10; v /= 10; }
                for (int k = nd - 1; k >= 0; k--) {
                    uint8_t d = (uint8_t)('0' + digits[k]);
                    out_put(&o, bytes(&d, 1));
                }
            }
            out_put_replacement_byte(&o, ';');
            i += 1;
            run_start = i;
        } else {
            i += 1;
        }
    }
    if (n_cps > run_start) {
        int64_t produced = hokka_encoding_encode_bytes(
            enc, cps + run_start, n_cps - run_start, NULL, 0, encoded, encoded_cap);
        if (produced < 0) {
            free(encoded);
            free(cps);
            out_put(&o, lit("encode_query: encoding failed"));
            out_done(&o, out_len);
            return HK_JS_E_CORS;
        }
        for (int64_t k = 0; k < produced; k++) {
            out_put_query_byte(&o, encoded[k]);
        }
    }
    free(encoded);
    free(cps);
    out_done(&o, out_len);
    return HK_JS_OK;
}

// ---- network broker call -------------------------------------------------------

// Calls the host broker with the V8 adapter's former argument rules.
int32_t hk_js_broker_fetch(HkJsFetchFn fetch_fn,
                           const uint8_t *doc_url, uint64_t doc_len,
                           const uint8_t *method, uint64_t method_len,
                           const uint8_t *url, uint64_t url_len,
                           const uint8_t *req_headers, uint64_t hdr_len,
                           const uint8_t *body, uint64_t body_len,
                           int32_t redirect_mode, HkJsFetchResp *out) {
    HkJsFetchResp zero = { 0 };
    *out = zero;

    // 1. Policy before any I/O: remote documents never read file:// (#19).
    if (is_remote(bytes(doc_url, doc_len)) && starts_with(bytes(url, url_len), "file://")) {
        return HK_JS_E_SCHEME_BLOCKED;
    }
    if (!fetch_fn) {
        return HK_JS_E_NO_BROKER;
    }
    // 2. The broker takes C strings: NUL inside a field is not representable.
    if (has_nul(bytes(url, url_len))) {
        return HK_JS_E_URL_NUL;
    }
    const char *m = has_nul(bytes(method, method_len)) ? "GET" : (const char *)nn(method);
    const char *h = has_nul(bytes(req_headers, hdr_len)) ? "" : (const char *)nn(req_headers);

    // 3. The broker fills `out`; the caller copies and releases it.
    fetch_fn(m, (const char *)nn(url), h, body_len ? body : 0, (size_t)body_len,
             redirect_mode, out);
    return HK_JS_OK;
}
