// ============================================================================
// src/developer_tools/core.c — Portable DevTools data model, live collector & text IR
// ============================================================================
//
// WHY
//   Implements the OS-independent DevTools collector, cross-panel reference
//   model (@n, #r, :file:line, &m, !s, @p), Bellek ledger breakdown, Denetim
//   actionable issue generator, and plain-text/JSON/agent formatters.
//
// WHAT
//   Consumes Goose exports (hokka_core.h), decoded image stats (image.h),
//   scene_painter frame-plan metrics, net_broker leaf events, and V8 JSON
//   ingest setters to populate all 9 DevTools panels. Also owns the Kod
//   editor's buffers (edit, undo/redo), keeps the external CSS/JS bytes the
//   host hands over, and on apply decides what is saved to disk and what is
//   overridden (through callbacks); the host reloads.
//
// WHERE
//   host/devtools_ui.c, cli/hokka_cli.c, windows/, macos/ ──▶ devtools_core.c
//
// INVARIANTS
//   - Pure C11, ZERO OS headers, zero VLAs, zero GNU extensions.
//   - Zero link dependency on host/v8-host; V8 telemetry arrives via setters.
//   - hokka_devtools_record_net_event() never calls Goose [M:Y8].
//   - Denetim produces actionable fixes with zero vanity scores.
//   - Edit buffers outlive source recollection; a dirty buffer is never dropped
//     except when the document URL changes.
//   - A page that is not file:// never causes a write to disk.
//
// MONOGRAPH   [M:Y8] [M:I1] [M:I3] [M:I6] [M:I9] [M:HOKKA_LEDGER] [M:0.5.2§10b] [M:0.5.2§10d]
// ============================================================================

#include "developer_tools/core.h"

#include "base/localization/localization.h"
#include "base/localization/tables.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "engine/images/decoder.h"

// Scene IR group markers (core/types.goose); they paint nothing themselves.
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5

#define DT_UNUSED(x) ((void)(x))

// ----------------------------------------------------------------------------
// Portable string & append-buffer helpers (C11, no OS/GNU extensions)
// ----------------------------------------------------------------------------

typedef struct {
    char  *buf;
    size_t len;
    size_t cap;
} DtStrBuf;

// Appends formatted text into `sb` without overflowing `sb->cap`.
static void sb_appendf(DtStrBuf *sb, const char *fmt, ...) {
    if (!sb || !sb->buf || sb->cap == 0 || sb->len >= sb->cap) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(sb->buf + sb->len, sb->cap - sb->len, fmt, ap);
    va_end(ap);
    if (n > 0) {
        size_t add = (size_t)n;
        if (sb->len + add >= sb->cap) sb->len = sb->cap - 1;
        else sb->len += add;
    }
}

// Appends `s` as a JSON-escaped quoted string into `sb`.
static void sb_append_json_esc(DtStrBuf *sb, const char *s) {
    if (!s) s = "";
    sb_appendf(sb, "\"");
    for (const char *p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') sb_appendf(sb, "\\%c", c);
        else if (c == '\n') sb_appendf(sb, "\\n");
        else if (c == '\r') sb_appendf(sb, "\\r");
        else if (c == '\t') sb_appendf(sb, "\\t");
        else if (c >= 32) sb_appendf(sb, "%c", c);
    }
    sb_appendf(sb, "\"");
}

// Copies at most `src_len` bytes into `dst` and always NUL-terminates.
static void copy_str(char *dst, size_t cap, const char *src, size_t src_len) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t n = src_len;
    if (n >= cap) n = cap - 1;
    if (n > 0) memcpy(dst, src, n);
    dst[n] = '\0';
}

// Copies a NUL-terminated string `src` into `dst` safely.
static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    snprintf(dst, cap, "%s", src);
}

// Lowercases an ASCII character without locale dependence.
static int ascii_tolower(int c) {
    return (c >= 'A' && c <= 'Z') ? (c + 32) : c;
}

// Returns 1 if ASCII case-insensitive `needle` occurs in `hay` (or `needle` is empty).
static int ascii_istr(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 1;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && ascii_tolower((unsigned char)p[i]) == ascii_tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

// Returns 1 if `a` and `b` match case-insensitively up to `n` bytes.
static int ascii_ieq_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (!a[i] || !b[i]) return a[i] == b[i];
        if (ascii_tolower((unsigned char)a[i]) != ascii_tolower((unsigned char)b[i])) return 0;
    }
    return 1;
}

// Formats a byte count into B, KB, or MB for display.
static void format_bytes(uint64_t bytes, char *out, size_t cap) {
    if (bytes >= 1024ULL * 1024ULL) {
        snprintf(out, cap, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        double kb = (double)bytes / 1024.0;
        if (kb < 10.0) snprintf(out, cap, "%.1f KB", kb);
        else snprintf(out, cap, "%.0f KB", kb);
    } else {
        snprintf(out, cap, "%llu B", (unsigned long long)bytes);
    }
}

// Extracts the last path/query segment from `url` for compact table rows.
static void extract_short_name(const char *url, char *out, size_t cap) {
    if (!url || !url[0]) { copy_cstr(out, cap, "(yok)"); return; }
    const char *q = strchr(url, '?');
    const char *end = q ? q : (url + strlen(url));
    const char *slash = NULL;
    for (const char *p = end; p > url; p--) {
        if (p[-1] == '/') { slash = p; break; }
    }
    if (slash && slash < end) {
        size_t len = (size_t)(end - slash);
        if (q && len < cap / 2) len = strlen(slash);
        copy_str(out, cap, slash, len);
        return;
    }
    const char *scheme = strstr(url, "://");
    copy_cstr(out, cap, scheme ? scheme + 3 : url);
}

// Extracts the host/origin label from `url` (or the localized
// "local file" label for file://, #238).
static void extract_origin(const char *url, char *out, size_t cap) {
    if (!url || !url[0]) { copy_cstr(out, cap, "about:blank"); return; }
    if (strncmp(url, "file://", 7) == 0) { copy_cstr(out, cap, hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_FILE)); return; }
    const char *s = strstr(url, "://");
    const char *host = s ? s + 3 : url;
    const char *slash = strchr(host, '/');
    size_t len = slash ? (size_t)(slash - host) : strlen(host);
    copy_str(out, cap, host, len);
}

// Computes WCAG 2.1 contrast ratio between two 0xAARRGGBB colors.
static double srgb_channel_lin(uint8_t v) {
    double c = (double)v / 255.0;
    return (c <= 0.03928) ? (c / 12.92) : pow((c + 0.055) / 1.055, 2.4);
}

// Computes WCAG 2.1 relative luminance for an 0xAARRGGBB color.
static double relative_luminance(uint32_t argb) {
    double r = srgb_channel_lin((uint8_t)((argb >> 16) & 0xFF));
    double g = srgb_channel_lin((uint8_t)((argb >> 8) & 0xFF));
    double b = srgb_channel_lin((uint8_t)(argb & 0xFF));
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

// Returns the WCAG 2.1 contrast ratio between `fg` and `bg` (0 if transparent).
static double compute_contrast(uint32_t fg, uint32_t bg) {
    if (((fg >> 24) & 0xFF) == 0 || ((bg >> 24) & 0xFF) == 0) return 0.0;
    double l1 = relative_luminance(fg);
    double l2 = relative_luminance(bg);
    if (l1 < l2) { double t = l1; l1 = l2; l2 = t; }
    return (l1 + 0.05) / (l2 + 0.05);
}

// ----------------------------------------------------------------------------
// Lightweight bounded JSON reader (no allocations, safe on untrusted input)
// ----------------------------------------------------------------------------

typedef struct {
    const char *p;
    const char *end;
} JsonCur;

// Advances JSON cursor past ASCII whitespace.
static void j_skip_ws(JsonCur *c) {
    while (c->p < c->end && (*c->p == ' ' || *c->p == '\t' || *c->p == '\n' || *c->p == '\r')) {
        c->p++;
    }
}

// Consumes expected token `ch` if present; returns 1 on match.
static int j_consume(JsonCur *c, char ch) {
    j_skip_ws(c);
    if (c->p < c->end && *c->p == ch) { c->p++; return 1; }
    return 0;
}

// Reads a JSON string token into `out` (unescaping basic escapes).
static int j_read_str(JsonCur *c, char *out, size_t cap) {
    j_skip_ws(c);
    if (c->p >= c->end || *c->p != '"') return 0;
    c->p++;
    size_t w = 0;
    while (c->p < c->end && *c->p != '"') {
        char ch = *c->p++;
        if (ch == '\\' && c->p < c->end) {
            char esc = *c->p++;
            if (esc == 'n') ch = '\n';
            else if (esc == 'r') ch = '\r';
            else if (esc == 't') ch = '\t';
            else ch = esc;
        }
        if (out && w + 1 < cap) out[w++] = ch;
    }
    if (c->p < c->end && *c->p == '"') c->p++;
    if (out && cap > 0) out[w] = '\0';
    return 1;
}

// Reads a non-negative integer JSON number into `out`.
static int j_read_u64(JsonCur *c, uint64_t *out) {
    j_skip_ws(c);
    if (c->p >= c->end) return 0;
    int neg = 0;
    if (*c->p == '-') { neg = 1; c->p++; }
    if (c->p >= c->end || !isdigit((unsigned char)*c->p)) return 0;
    uint64_t v = 0;
    while (c->p < c->end && isdigit((unsigned char)*c->p)) {
        v = v * 10ULL + (uint64_t)(*c->p - '0');
        c->p++;
    }
    if (c->p < c->end && (*c->p == '.' || *c->p == 'e' || *c->p == 'E')) {
        while (c->p < c->end && (isdigit((unsigned char)*c->p) || *c->p == '.' ||
               *c->p == 'e' || *c->p == 'E' || *c->p == '+' || *c->p == '-')) {
            c->p++;
        }
    }
    if (out) *out = neg ? 0 : v;
    return 1;
}

// Skips one arbitrary JSON value (string, object, array, or primitive).
static void j_skip_val(JsonCur *c) {
    j_skip_ws(c);
    if (c->p >= c->end) return;
    char ch = *c->p;
    if (ch == '"') {
        j_read_str(c, NULL, 0);
    } else if (ch == '{' || ch == '[') {
        char open = ch;
        char close = (ch == '{') ? '}' : ']';
        int depth = 0;
        while (c->p < c->end) {
            if (*c->p == '"') { j_read_str(c, NULL, 0); continue; }
            if (*c->p == open) depth++;
            else if (*c->p == close) { depth--; c->p++; if (depth <= 0) break; continue; }
            c->p++;
        }
    } else {
        while (c->p < c->end && *c->p != ',' && *c->p != '}' && *c->p != ']' &&
               !isspace((unsigned char)*c->p)) {
            c->p++;
        }
    }
}

// ----------------------------------------------------------------------------
// Dynamic array growth helpers
// ----------------------------------------------------------------------------

#define DT_ENSURE(arr, count, cap, elem_type) do {                          \
    if ((count) >= (cap)) {                                                 \
        uint32_t ncap = (cap) ? (cap) * 2u : 32u;                           \
        elem_type *nb = (elem_type *)realloc((arr), ncap * sizeof(elem_type)); \
        if (!nb) return;                                                    \
        (arr) = nb;                                                         \
        (cap) = ncap;                                                       \
    }                                                                       \
} while (0)

#define DT_ENSURE_RET(arr, count, cap, elem_type, ret) do {                 \
    if ((count) >= (cap)) {                                                 \
        uint32_t ncap = (cap) ? (cap) * 2u : 32u;                           \
        elem_type *nb = (elem_type *)realloc((arr), ncap * sizeof(elem_type)); \
        if (!nb) return (ret);                                              \
        (arr) = nb;                                                         \
        (cap) = ncap;                                                       \
    }                                                                       \
} while (0)

// Releases heap-allocated source buffers owned by `dt->sources`.
static void free_sources(HokkaDevTools *dt) {
    for (uint32_t i = 0; i < dt->source_count; i++) {
        free(dt->sources[i].code);
        dt->sources[i].code = NULL;
    }
    dt->source_count = 0;
}

// ----------------------------------------------------------------------------
// Kod editor: edit buffers, undo, and rebuilding the edited document
// ----------------------------------------------------------------------------
//
// An edit buffer is a private copy of one Kod source (the document, an inline
// <style>, an inline <script>). It lives outside dt->sources, which are
// recollected on every refresh, and is matched back to its source by name.
// Applying edits rebuilds the whole document: the document buffer (or the
// loaded bytes) with each edited inline block spliced back where its original
// text was. The host then reloads from those bytes, so scripts, CSS and
// images all go through the normal load path.

// Frees one undo record's strings.
static void edit_op_free(HokkaDtEditOp *op) {
    free(op->del);
    free(op->ins);
    memset(op, 0, sizeof(*op));
}

// Frees everything one edit buffer owns.
static void edit_buf_free(HokkaDtEditBuf *eb) {
    for (uint32_t i = 0; i < eb->op_count; i++) edit_op_free(&eb->ops[i]);
    free(eb->ops);
    free(eb->text);
    free(eb->orig);
    memset(eb, 0, sizeof(*eb));
}

// Drops every edit buffer (navigation to another document).
static void free_edits(HokkaDevTools *dt) {
    for (uint32_t i = 0; i < dt->edit_count; i++) edit_buf_free(&dt->edits[i]);
    dt->edit_count = 0;
    dt->edit_status[0] = '\0';
}

// Heap copy of [s, s + n) with a NUL; NULL on allocation failure.
static char *dup_n(const char *s, size_t n) {
    char *p = (char *)malloc(n + 1);
    if (!p) return NULL;
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

// Makes room for `need` bytes of text (+NUL) in `eb`. Returns 0 on failure.
static int edit_reserve(HokkaDtEditBuf *eb, size_t need) {
    if (need + 1 <= eb->cap) return 1;
    size_t ncap = eb->cap ? eb->cap : 256;
    while (ncap < need + 1) ncap *= 2;
    char *nb = (char *)realloc(eb->text, ncap);
    if (!nb) return 0;
    eb->text = nb;
    eb->cap = ncap;
    return 1;
}

// Replaces [pos, pos + del) with `ins` in the text, without touching undo.
static int edit_splice(HokkaDtEditBuf *eb, size_t pos, size_t del, const char *ins, size_t ins_len) {
    if (pos > eb->len) pos = eb->len;
    if (del > eb->len - pos) del = eb->len - pos;
    if (!edit_reserve(eb, eb->len - del + ins_len)) return 0;
    memmove(eb->text + pos + ins_len, eb->text + pos + del, eb->len - pos - del);
    if (ins_len) memcpy(eb->text + pos, ins, ins_len);
    eb->len = eb->len - del + ins_len;
    eb->text[eb->len] = '\0';
    return 1;
}

// Finds the edit buffer for source `name`, or NULL.
static HokkaDtEditBuf *find_edit(HokkaDevTools *dt, const char *name) {
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        if (strcmp(dt->edits[i].name, name) == 0) return &dt->edits[i];
    }
    return NULL;
}

// Resource of `href` on page `doc_url`, or NULL.
static HokkaDtResource *find_resource(HokkaDevTools *dt, const char *doc_url, const char *href) {
    for (uint32_t i = 0; i < dt->resource_count; i++) {
        HokkaDtResource *r = &dt->resources[i];
        if (strcmp(r->href, href) == 0 && strcmp(r->doc_url, doc_url) == 0) return r;
    }
    return NULL;
}

// Stores one external file; the oldest entry is dropped when the table is full.
void hokka_devtools_set_resource(HokkaDevTools *dt, const char *doc_url, const char *href,
                                 const char *url, const char *code, size_t len) {
    // An over-long URL would be cut and later written to the wrong place: skip it.
    if (!dt || !doc_url || !href || !url || !code || !len || !href[0] ||
        strlen(url) >= sizeof(dt->resources[0].url) || strlen(href) >= sizeof(dt->resources[0].href)) return;
    char *copy = dup_n(code, len);
    if (!copy) return;
    HokkaDtResource *r = find_resource(dt, doc_url, href);
    if (!r) {
        if (dt->resource_count == HOKKA_DT_RESOURCE_CAP) {
            free(dt->resources[0].code);
            memmove(&dt->resources[0], &dt->resources[1], (HOKKA_DT_RESOURCE_CAP - 1) * sizeof(HokkaDtResource));
            dt->resource_count--;
        }
        r = &dt->resources[dt->resource_count++];
        memset(r, 0, sizeof(*r));
        copy_cstr(r->doc_url, sizeof(r->doc_url), doc_url);
        copy_cstr(r->href, sizeof(r->href), href);
    }
    copy_cstr(r->url, sizeof(r->url), url);
    free(r->code);
    r->code = copy;
    r->len = len;
}

void hokka_devtools_forget_resource(HokkaDevTools *dt, const char *url) {
    for (uint32_t i = 0; dt && url && i < dt->resource_count; ) {
        if (strcmp(dt->resources[i].url, url) != 0) { i++; continue; }
        free(dt->resources[i].code);
        memmove(&dt->resources[i], &dt->resources[i + 1],
                (dt->resource_count - i - 1) * sizeof(HokkaDtResource));
        dt->resource_count--;
    }
}

// Returns the edit buffer of source `idx`, creating it from the source text.
//
// Fails  NULL when idx is out of range, the source is an external file whose
//        bytes the host did not hand over, or all buffers are dirty.
HokkaDtEditBuf *hokka_devtools_edit_open(HokkaDevTools *dt, int idx) {
    if (!dt || idx < 0 || (uint32_t)idx >= dt->source_count) return NULL;
    const HokkaDtSourceFile *sf = &dt->sources[idx];
    if (!sf->code || !(sf->is_inline || sf->is_html || sf->res_url[0])) return NULL;
    HokkaDtEditBuf *eb = find_edit(dt, sf->name);
    if (eb) return eb;
    if (dt->edit_count >= HOKKA_DT_EDIT_CAP) {
        // Reuse the oldest clean buffer; dirty ones are never dropped.
        uint32_t k = 0;
        while (k < dt->edit_count && dt->edits[k].dirty) k++;
        if (k == dt->edit_count) return NULL;
        edit_buf_free(&dt->edits[k]);
        memmove(&dt->edits[k], &dt->edits[k + 1], (dt->edit_count - k - 1) * sizeof(HokkaDtEditBuf));
        dt->edit_count--;
        memset(&dt->edits[dt->edit_count], 0, sizeof(HokkaDtEditBuf));
    }
    eb = &dt->edits[dt->edit_count];
    memset(eb, 0, sizeof(*eb));
    copy_cstr(eb->name, sizeof(eb->name), sf->name);
    eb->is_doc = sf->is_html && !sf->is_inline;
    eb->is_css = sf->is_css;
    copy_cstr(eb->res_url, sizeof(eb->res_url), sf->res_url);
    for (int k = 0; sf->is_inline && k < idx; k++) {
        const HokkaDtSourceFile *o = &dt->sources[k];
        if (o->is_inline && o->is_css == sf->is_css && o->code_len == sf->code_len && o->code &&
            memcmp(o->code, sf->code, sf->code_len) == 0) eb->twin++;
    }
    eb->orig = dup_n(sf->code, sf->code_len);
    eb->orig_len = sf->code_len;
    if (!eb->orig || !edit_reserve(eb, sf->code_len)) { edit_buf_free(eb); return NULL; }
    memcpy(eb->text, sf->code, sf->code_len);
    eb->len = sf->code_len;
    eb->text[eb->len] = '\0';
    dt->edit_count++;
    return eb;
}

// Text Kod should show for source `idx`: its edit buffer when one exists,
// else the collected source. `out_eb` (may be NULL) receives the buffer.
const char *hokka_devtools_source_text(const HokkaDevTools *dt, int idx, size_t *len,
                                       const HokkaDtEditBuf **out_eb) {
    if (out_eb) *out_eb = NULL;
    if (len) *len = 0;
    if (!dt || idx < 0 || (uint32_t)idx >= dt->source_count) return NULL;
    const HokkaDtSourceFile *sf = &dt->sources[idx];
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        if (strcmp(dt->edits[i].name, sf->name) == 0) {
            if (out_eb) *out_eb = &dt->edits[i];
            if (len) *len = dt->edits[i].len;
            return dt->edits[i].text;
        }
    }
    if (len) *len = sf->code_len;
    return sf->code;
}

// Appends an undo record, dropping redo history and the oldest record when full.
static HokkaDtEditOp *push_op(HokkaDtEditBuf *eb) {
    for (uint32_t i = eb->op_pos; i < eb->op_count; i++) edit_op_free(&eb->ops[i]);
    eb->op_count = eb->op_pos;
    if (eb->op_count >= HOKKA_DT_UNDO_CAP) {
        edit_op_free(&eb->ops[0]);
        memmove(&eb->ops[0], &eb->ops[1], (eb->op_count - 1) * sizeof(HokkaDtEditOp));
        eb->op_count--;
    }
    if (eb->op_count >= eb->op_cap) {
        uint32_t nc = eb->op_cap ? eb->op_cap * 2 : 16;
        HokkaDtEditOp *no = (HokkaDtEditOp *)realloc(eb->ops, nc * sizeof(HokkaDtEditOp));
        if (!no) return NULL;
        eb->ops = no;
        eb->op_cap = nc;
    }
    HokkaDtEditOp *op = &eb->ops[eb->op_count++];
    memset(op, 0, sizeof(*op));
    eb->op_pos = eb->op_count;
    return op;
}

// True if `ins` extends the last undo record as continued typing (no
// newline, contiguous, nothing deleted), so a word undoes in one step.
static int coalesce_typing(HokkaDtEditBuf *eb, size_t pos, size_t del, const char *ins, size_t ins_len) {
    if (del || ins_len != 1 || ins[0] == '\n' || eb->op_pos == 0 || eb->op_pos != eb->op_count) return 0;
    HokkaDtEditOp *op = &eb->ops[eb->op_pos - 1];
    if (op->del_len || !op->ins || op->pos + op->ins_len != pos || op->ins_len >= 64) return 0;
    if (op->ins[op->ins_len - 1] == ' ' && ins[0] != ' ') return 0;   // word boundary
    char *ni = (char *)realloc(op->ins, op->ins_len + 2);
    if (!ni) return 0;
    ni[op->ins_len] = ins[0];
    ni[op->ins_len + 1] = '\0';
    op->ins = ni;
    op->ins_len++;
    return 1;
}

// Replaces [pos, pos + del) with `ins`, records it for undo, puts the caret
// after the insertion and marks the buffer dirty.
//
// Fails  returns 0 (text unchanged) when memory runs out.
int hokka_devtools_edit_replace(HokkaDtEditBuf *eb, size_t pos, size_t del,
                                const char *ins, size_t ins_len) {
    if (!eb) return 0;
    if (pos > eb->len) pos = eb->len;
    if (del > eb->len - pos) del = eb->len - pos;
    if (!del && !ins_len) return 1;
    if (!coalesce_typing(eb, pos, del, ins, ins_len)) {
        HokkaDtEditOp *op = push_op(eb);
        if (!op) return 0;
        op->pos = pos;
        op->caret_before = eb->caret;
        op->del = dup_n(eb->text + pos, del);
        op->del_len = del;
        op->ins = dup_n(ins ? ins : "", ins_len);
        op->ins_len = ins_len;
        if (!op->del || !op->ins) { edit_op_free(op); eb->op_count--; eb->op_pos--; return 0; }
    }
    if (!edit_splice(eb, pos, del, ins, ins_len)) return 0;
    eb->caret = eb->anchor = pos + ins_len;
    eb->dirty = 1;
    return 1;
}

// Undoes (dir < 0) or redoes (dir > 0) one record. Returns 1 if it changed text.
int hokka_devtools_edit_undo(HokkaDtEditBuf *eb, int dir) {
    if (!eb) return 0;
    if (dir < 0) {
        if (eb->op_pos == 0) return 0;
        HokkaDtEditOp *op = &eb->ops[--eb->op_pos];
        if (!edit_splice(eb, op->pos, op->ins_len, op->del, op->del_len)) { eb->op_pos++; return 0; }
        eb->caret = eb->anchor = op->caret_before;
    } else {
        if (eb->op_pos >= eb->op_count) return 0;
        HokkaDtEditOp *op = &eb->ops[eb->op_pos++];
        if (!edit_splice(eb, op->pos, op->del_len, op->ins, op->ins_len)) { eb->op_pos--; return 0; }
        eb->caret = eb->anchor = op->pos + op->ins_len;
    }
    eb->dirty = (eb->len != eb->orig_len || memcmp(eb->text, eb->orig, eb->len) != 0);
    return 1;
}

// Number of edit buffers with unapplied changes.
uint32_t hokka_devtools_dirty_count(const HokkaDevTools *dt) {
    uint32_t n = 0;
    for (uint32_t i = 0; dt && i < dt->edit_count; i++) n += dt->edits[i].dirty ? 1u : 0u;
    return n;
}

// Builds the edited document into a fresh heap buffer (`*out`, free() it).
// Base: the document's edit buffer, else the loaded bytes. Each dirty inline
// block replaces the first occurrence of its original text.
//
// Returns  number of inline edits that could not be placed (0 = all applied),
//          or -1 when there is no document or memory ran out.
static const char *find_ci_tag(const char *cur, const char *end, const char *needle);

// Where eb's original text sits inside the (twin+1)-th matching <style> or
// <script> body of `doc`, or NULL.
static const char *find_inline_block(const char *doc, size_t dlen, const HokkaDtEditBuf *eb) {
    const char *p = doc, *end = doc + dlen;
    uint32_t seen = 0;
    while (eb->orig_len && p < end) {
        const char *open = find_ci_tag(p, end, eb->is_css ? "<style" : "<script");
        if (!open) break;
        const char *gt = (const char *)memchr(open, '>', (size_t)(end - open));
        if (!gt) break;
        const char *body = gt + 1;
        const char *close = find_ci_tag(body, end, eb->is_css ? "</style" : "</script");
        if (!close) break;
        const char *s = body, *e = close;                  // trimmed like the collected source
        while (s < e && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
        while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) e--;
        for (const char *k = body; k + eb->orig_len <= close && k <= s; k++) {
            if (memcmp(k, eb->orig, eb->orig_len) == 0 && k + eb->orig_len >= e) {
                if (seen++ == eb->twin) return k;
                break;
            }
        }
        p = close + 2;
    }
    return NULL;
}

int hokka_devtools_build_document(const HokkaDevTools *dt, char **out, size_t *out_len) {
    if (!dt || !out || !out_len) return -1;
    *out = NULL;
    *out_len = 0;
    const char *base = dt->doc_source_code;
    size_t blen = dt->doc_source_len;
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        if (dt->edits[i].is_doc) { base = dt->edits[i].text; blen = dt->edits[i].len; }
    }
    if (!base) return -1;
    char *doc = dup_n(base, blen);
    if (!doc) return -1;
    size_t dlen = blen;
    int missed = 0;
    // Later twins first: editing an earlier one would renumber them.
    uint32_t max_twin = 0;
    for (uint32_t i = 0; i < dt->edit_count; i++) if (dt->edits[i].twin > max_twin) max_twin = dt->edits[i].twin;
    for (uint32_t pass = max_twin + 1; pass-- > 0;)
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        const HokkaDtEditBuf *eb = &dt->edits[i];
        if (eb->is_doc || !eb->dirty || eb->res_url[0] || eb->twin != pass) continue;
        const char *at = find_inline_block(doc, dlen, eb);
        if (!at) { missed++; continue; }
        size_t off = (size_t)(at - doc);
        char *nd = (char *)malloc(dlen - eb->orig_len + eb->len + 1);
        if (!nd) { free(doc); return -1; }
        memcpy(nd, doc, off);
        memcpy(nd + off, eb->text, eb->len);
        memcpy(nd + off + eb->len, doc + off + eb->orig_len, dlen - off - eb->orig_len);
        dlen = dlen - eb->orig_len + eb->len;
        nd[dlen] = '\0';
        free(doc);
        doc = nd;
    }
    *out = doc;
    *out_len = dlen;
    return missed;
}

// True for file:// URLs.
static int is_file_url(const char *url) { return strncmp(url, "file://", 7) == 0; }

// Records that `url` is now served from an edit (for the list and its clear button).
static void note_override(HokkaDevTools *dt, const char *url) {
    for (uint32_t i = 0; i < dt->override_count; i++) if (strcmp(dt->overrides[i], url) == 0) return;
    if (dt->override_count < HOKKA_DT_OVERRIDE_CAP)
        copy_cstr(dt->overrides[dt->override_count++], sizeof(dt->overrides[0]), url);
}

// Forgets every recorded override.
void hokka_devtools_clear_overrides(HokkaDevTools *dt) {
    if (dt) dt->override_count = 0;
}

// Writes one edited text: to disk when both page and target are local files,
// else as a session override. A remote page never writes to disk.
static int apply_one(HokkaDevTools *dt, const char *page_url, const char *url,
                     const char *data, size_t len, const HokkaDtApplyIo *io, int *saved, int *overridden) {
    if (is_file_url(url)) {
        if (!is_file_url(page_url) || !io->save_file(io->ctx, url, data, len)) return 0;
        (*saved)++;
        return 1;
    }
    if (!io->set_override(io->ctx, url, data, len)) return 0;
    note_override(dt, url);
    (*overridden)++;
    return 1;
}

// Applies the document (with its inline blocks) and every edited external file.
int hokka_devtools_apply(HokkaDevTools *dt, const char *page_url, const HokkaDtApplyIo *io) {
    if (!dt || !page_url || !page_url[0] || !io) return 0;
    int saved = 0, overridden = 0, failed = 0, missed = 0, doc_dirty = 0;
    for (uint32_t i = 0; i < dt->edit_count; i++) doc_dirty |= dt->edits[i].dirty && !dt->edits[i].res_url[0];
    if (doc_dirty) {
        char *doc = NULL;
        size_t len = 0;
        missed = hokka_devtools_build_document(dt, &doc, &len);
        if (missed < 0 || !apply_one(dt, page_url, page_url, doc, len, io, &saved, &overridden)) failed++;
        free(doc);
    }
    for (uint32_t i = 0; i < dt->edit_count && !failed; i++) {
        HokkaDtEditBuf *eb = &dt->edits[i];
        if (!eb->dirty || !eb->res_url[0]) continue;
        if (!apply_one(dt, page_url, eb->res_url, eb->text, eb->len, io, &saved, &overridden)) failed++;
        for (uint32_t r = 0; r < dt->resource_count; r++) {      // the reload may reuse the cache
            HokkaDtResource *res = &dt->resources[r];
            if (strcmp(res->url, eb->res_url) != 0) continue;
            char *copy = dup_n(eb->text, eb->len);
            if (copy) { free(res->code); res->code = copy; res->len = eb->len; }
        }
    }
    if (failed) {       // buffers stay dirty, so nothing typed is lost
        copy_cstr(dt->edit_status, sizeof(dt->edit_status), "Kaydedilemedi: yazılamadı");
        return saved + overridden > 0;
    }
    if (!saved && !overridden) return 0;
    char status[160];
    if (missed > 0) snprintf(status, sizeof(status), "%d satır içi düzenleme belgede bulunamadı", missed);
    else if (!overridden) snprintf(status, sizeof(status), "Kaydedildi · %d dosya yazıldı", saved);
    else snprintf(status, sizeof(status), "Uygulandı · %d uzak dosya bu oturumda geçerli", overridden);
    hokka_devtools_edits_applied(dt, status);
    return 1;
}

// After the host applied the edits: each buffer's text becomes its new
// original (what the reloaded page now contains) and `status` is shown in Kod.
void hokka_devtools_edits_applied(HokkaDevTools *dt, const char *status) {
    if (!dt) return;
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        HokkaDtEditBuf *eb = &dt->edits[i];
        char *no = dup_n(eb->text, eb->len);
        if (!no) continue;
        free(eb->orig);
        eb->orig = no;
        eb->orig_len = eb->len;
        eb->dirty = 0;
    }
    copy_cstr(dt->edit_status, sizeof(dt->edit_status), status ? status : "");
}

// Selected text of the buffer being edited (not NUL-terminated), or NULL
// when nothing is selected.
const char *hokka_devtools_edit_selection(const HokkaDevTools *dt, size_t *len) {
    if (len) *len = 0;
    if (dt && dt->clip) {                     // something the UI asked to copy
        if (len) *len = dt->clip_len;
        return dt->clip;
    }
    if (!dt || !dt->edit_active[0]) return NULL;
    for (uint32_t i = 0; i < dt->edit_count; i++) {
        const HokkaDtEditBuf *eb = &dt->edits[i];
        if (strcmp(eb->name, dt->edit_active) != 0) continue;
        size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
        size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
        if (a == b) return NULL;
        if (len) *len = b - a;
        return eb->text + a;
    }
    return NULL;
}

// After sources were recollected: re-select the file being edited, and bring
// clean buffers up to date with what the page now holds.
static void sync_edits_with_sources(HokkaDevTools *dt) {
    for (uint32_t s = 0; s < dt->source_count; s++) {
        const HokkaDtSourceFile *sf = &dt->sources[s];
        if (dt->edit_active[0] && strcmp(sf->name, dt->edit_active) == 0) dt->selected_source_idx = (int)s;
        HokkaDtEditBuf *eb = find_edit(dt, sf->name);
        if (!eb || eb->dirty || !sf->code) continue;
        if (eb->len == sf->code_len && memcmp(eb->text, sf->code, eb->len) == 0) continue;
        char *no = dup_n(sf->code, sf->code_len);
        if (!no || !edit_reserve(eb, sf->code_len)) { free(no); continue; }
        memcpy(eb->text, sf->code, sf->code_len);
        eb->len = sf->code_len;
        eb->text[eb->len] = '\0';
        free(eb->orig);
        eb->orig = no;
        eb->orig_len = sf->code_len;
        if (eb->caret > eb->len) eb->caret = eb->len;
        if (eb->anchor > eb->len) eb->anchor = eb->len;
    }
}

// ----------------------------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------------------------

// Initializes Ortam emulation settings to desktop defaults.
static void init_default_ortam(HokkaDevToolsOrtam *o) {
    memset(o, 0, sizeof(*o));
    o->device = HOKKA_DT_DEV_DESKTOP;
    o->viewport_w = 1020;
    o->viewport_h = 800;
    o->dpr = 2.0f;
    o->net_profile = HOKKA_DT_NET_UNLIMITED;
    o->added_latency_ms = 0;
    o->offline = 0;
    o->cpu_slowdown = 1;
    o->color_scheme = HOKKA_DT_SCHEME_SYSTEM;
    o->reduced_motion = 0;
    copy_cstr(o->locale, sizeof(o->locale), "tr-TR");
    copy_cstr(o->timezone, sizeof(o->timezone), "Europe/Istanbul");
    o->memory_budget_mb = 1024;
    o->ortam_override_count = 0;
}

static void collect_sources(HokkaDevTools *dt);

// Allocates and initializes a new HokkaDevTools collector instance.
HokkaDevTools *hokka_devtools_create(void) {
    HokkaDevTools *dt = (HokkaDevTools *)calloc(1, sizeof(HokkaDevTools));
    if (!dt) return NULL;
    dt->tab_idx = 1;
    dt->selected_dom_idx = -1;
    dt->selected_net_idx = -1;
    dt->selected_source_idx = -1;
    dt->selected_frame_pos = -1;
    dt->selected_ledger_idx = 0;
    dt->selected_scene_idx = -1;
    dt->selected_issue_idx = -1;
    dt->selected_storage_idx = -1;
    dt->net_recording = 1;
    dt->tls_cert_valid = 1;
    copy_cstr(dt->tls_protocol, sizeof(dt->tls_protocol), "TLS 1.3");
    init_default_ortam(&dt->ortam);
    return dt;
}

// Frees all arrays and buffers owned by `dt`.
void hokka_devtools_destroy(HokkaDevTools *dt) {
    if (!dt) return;
    free(dt->dom_nodes);
    free(dt->logs);
    free(dt->net_reqs);
    free(dt->doc_source_code);
    free_sources(dt);
    free(dt->sources);
    free_edits(dt);
    for (uint32_t i = 0; i < dt->resource_count; i++) free(dt->resources[i].code);
    free(dt->clip);
    free(dt->scene_prims);
    free(dt->issues);
    free(dt->storage);
    free(dt);
}

// Clears per-document collections on navigation while keeping Ortam & frame ring.
void hokka_devtools_reset_document(HokkaDevTools *dt, const char *doc_url, uint32_t tab_idx) {
    if (!dt) return;
    dt->tab_idx = tab_idx ? tab_idx : 1;
    // Edits survive a reload of the same URL (that is how they are applied).
    if (strcmp(dt->doc_url, doc_url ? doc_url : "") != 0) {
        free_edits(dt);
        dt->edit_active[0] = '\0';
    }
    copy_cstr(dt->doc_url, sizeof(dt->doc_url), doc_url ? doc_url : "");
    extract_origin(dt->doc_url, dt->doc_origin, sizeof(dt->doc_origin));
    dt->dom_count = 0;
    dt->selected_dom_idx = -1;
    if (!dt->console_preserve) dt->log_count = 0;
    dt->net_count = 0;
    dt->selected_net_idx = -1;
    dt->nav_t0_us = 0.0;
    free(dt->doc_source_code);
    dt->doc_source_code = NULL;
    dt->doc_source_len = 0;
    dt->doc_source_name[0] = '\0';
    dt->doc_source_url[0] = '\0';
    free_sources(dt);
    dt->selected_source_idx = -1;
    dt->kod_paused = 0;
    dt->kod_pause_reason[0] = '\0';
    dt->scene_count = 0;
    dt->selected_scene_idx = -1;
    dt->issue_count = 0;
    dt->selected_issue_idx = -1;
    dt->storage_count = 0;
    dt->selected_storage_idx = -1;
}

// Stores the loaded HTML document bytes for Kod inspection (and <style> extraction).
void hokka_devtools_set_document_source(HokkaDevTools *dt, const char *name,
                                        const char *url, const char *code, size_t len) {
    if (!dt) return;
    free(dt->doc_source_code);
    dt->doc_source_code = NULL;
    dt->doc_source_len = 0;
    dt->doc_source_name[0] = '\0';
    dt->doc_source_url[0] = '\0';

    const char *use_url = (url && url[0]) ? url : dt->doc_url;
    copy_cstr(dt->doc_source_url, sizeof(dt->doc_source_url), use_url);
    if (name && name[0]) {
        copy_cstr(dt->doc_source_name, sizeof(dt->doc_source_name), name);
    } else if (use_url && use_url[0]) {
        extract_short_name(use_url, dt->doc_source_name, sizeof(dt->doc_source_name));
    }
    if (!dt->doc_source_name[0] || strcmp(dt->doc_source_name, "(yok)") == 0) {
        copy_cstr(dt->doc_source_name, sizeof(dt->doc_source_name), "index.html");
    }
    if (code && len > 0) {
        dt->doc_source_code = (char *)malloc(len + 1);
        if (dt->doc_source_code) {
            memcpy(dt->doc_source_code, code, len);
            dt->doc_source_code[len] = '\0';
            dt->doc_source_len = len;
        }
    }
    collect_sources(dt);
}

// ----------------------------------------------------------------------------
// Network observer (strictly leaf C — never calls Goose [M:Y8])
// ----------------------------------------------------------------------------

// Classifies a network request into doc/css/js/img/font based on MIME or URL.
static HokkaDevToolsNetKind classify_net_kind(const char *url, const char *ctype) {
    if (ctype && ctype[0]) {
        if (ascii_istr(ctype, "text/html")) return HOKKA_DT_NET_DOC;
        if (ascii_istr(ctype, "text/css")) return HOKKA_DT_NET_CSS;
        if (ascii_istr(ctype, "javascript") || ascii_istr(ctype, "ecmascript")) return HOKKA_DT_NET_JS;
        if (ascii_istr(ctype, "image/")) return HOKKA_DT_NET_IMG;
        if (ascii_istr(ctype, "font/") || ascii_istr(ctype, "woff")) return HOKKA_DT_NET_FONT;
    }
    if (url && url[0]) {
        if (ascii_istr(url, ".css")) return HOKKA_DT_NET_CSS;
        if (ascii_istr(url, ".js") || ascii_istr(url, ".mjs")) return HOKKA_DT_NET_JS;
        if (ascii_istr(url, ".png") || ascii_istr(url, ".jpg") || ascii_istr(url, ".jpeg") ||
            ascii_istr(url, ".webp") || ascii_istr(url, ".gif") || ascii_istr(url, ".svg")) {
            return HOKKA_DT_NET_IMG;
        }
        if (ascii_istr(url, ".woff2") || ascii_istr(url, ".woff") || ascii_istr(url, ".ttf") ||
            ascii_istr(url, ".otf")) {
            return HOKKA_DT_NET_FONT;
        }
    }
    return HOKKA_DT_NET_DOC;
}

// Returns Turkish display label for a network resource kind.
static const char *net_kind_label(HokkaDevToolsNetKind k) {
    switch (k) {
    case HOKKA_DT_NET_DOC:  return "belge";
    case HOKKA_DT_NET_CSS:  return "css";
    case HOKKA_DT_NET_JS:   return "js";
    case HOKKA_DT_NET_IMG:  return "img";
    case HOKKA_DT_NET_FONT: return "font";
    case HOKKA_DT_NET_PING: return "ping";
    default:                return "diğer";
    }
}

// HokkaNetObserverFn callback: appends #r1..#rN network telemetry [M:Y8].
void hokka_devtools_record_net_event(const HokkaNetEvent *ev, void *ctx) {
    HokkaDevTools *dt = (HokkaDevTools *)ctx;
    if (!dt || !ev || !dt->net_recording) return;
    DT_ENSURE(dt->net_reqs, dt->net_count, dt->net_cap, HokkaDtNetRequest);

    HokkaDtNetRequest *r = &dt->net_reqs[dt->net_count];
    memset(r, 0, sizeof(*r));
    r->id = dt->net_count + 1;
    copy_cstr(r->method, sizeof(r->method), (ev->method && ev->method[0]) ? ev->method : "GET");
    copy_cstr(r->url, sizeof(r->url), ev->url ? ev->url : "");
    extract_short_name(r->url, r->short_name, sizeof(r->short_name));
    copy_cstr(r->content_type, sizeof(r->content_type), ev->content_type ? ev->content_type : "");
    copy_cstr(r->resp_headers, sizeof(r->resp_headers), ev->resp_headers ? ev->resp_headers : "");
    r->kind = classify_net_kind(r->url, r->content_type);
    r->status_code = ev->status_code;
    r->transfer_bytes = ev->transfer_bytes;
    r->decoded_bytes = ev->decoded_bytes;
    r->dns_us = ev->dns_us;
    r->connect_us = ev->connect_us;
    r->tls_us = ev->tls_us;
    r->ttfb_us = ev->ttfb_us;
    r->total_us = ev->total_us;
    r->download_us = (ev->total_us > ev->ttfb_us) ? (ev->total_us - ev->ttfb_us) : 0.0;
    r->blocked = ev->blocked ? 1 : 0;
    r->ok = ev->ok ? 1 : 0;
    copy_cstr(r->error, sizeof(r->error), ev->error ? ev->error : "");

    // Compute waterfall offset sequentially relative to navigation start.
    double prev_end = 0.0;
    if (dt->net_count > 0) {
        const HokkaDtNetRequest *prev = &dt->net_reqs[dt->net_count - 1];
        prev_end = prev->start_offset_ms + (prev->total_us / 1000.0) * 0.25;
    }
    r->start_offset_ms = prev_end;
    dt->load_ms = r->start_offset_ms + (r->total_us / 1000.0);
    if (r->kind == HOKKA_DT_NET_DOC && dt->dom_content_loaded_ms <= 0.0) {
        dt->dom_content_loaded_ms = r->total_us / 1000.0;
    }

    dt->net_count++;
    if (dt->selected_net_idx < 0) dt->selected_net_idx = 0;
}

// ----------------------------------------------------------------------------
// Console & V8 JSON ingest
// ----------------------------------------------------------------------------

// Scores similarity between a DOM id attribute and a missing selector id (higher = closer).
static int score_id_similarity(const char *id, const char *want) {
    if (!id || !id[0] || !want || !want[0]) return 0;
    if (ascii_istr(id, want) || ascii_istr(want, id)) return 1000;
    int pref = 0;
    while (id[pref] && want[pref] &&
           ascii_tolower((unsigned char)id[pref]) == ascii_tolower((unsigned char)want[pref])) {
        pref++;
    }
    int token_hits = 0;
    const char *p = want;
    while (*p) {
        while (*p == '-' || *p == '_') p++;
        const char *q = p;
        while (*q && *q != '-' && *q != '_') q++;
        size_t tlen = (size_t)(q - p);
        if (tlen >= 2) {
            char tok[32];
            size_t copy_n = (tlen < sizeof(tok) - 1) ? tlen : (sizeof(tok) - 1);
            memcpy(tok, p, copy_n);
            tok[copy_n] = '\0';
            if (ascii_istr(id, tok)) token_hits++;
        }
        p = q;
    }
    int score = pref * 10 + token_hits * 50;
    return (pref >= 2 || token_hits > 0) ? score : 0;
}

// Populates "null nereden geldi?" origin and nearest DOM id hint on console errors.
static void detect_null_origin_hint(HokkaDevTools *dt, HokkaDtLogEntry *le) {
    if (le->null_origin_expr[0]) {
        // Check DOM for closest id match if selector mentions '#...'
        const char *hash = strchr(le->null_origin_expr, '#');
        if (hash && dt->dom_count > 0) {
            char want[64];
            size_t wi = 0;
            for (const char *p = hash + 1;
                 *p && *p != '\'' && *p != '"' && *p != ')' && *p != ' ' && *p != '.' && wi + 1 < sizeof(want);
                 p++) {
                want[wi++] = *p;
            }
            want[wi] = '\0';
            int best_score = 0;
            int best_idx = -1;
            for (uint32_t i = 0; i < dt->dom_count; i++) {
                if (!dt->dom_nodes[i].id_attr[0]) continue;
                int sc = score_id_similarity(dt->dom_nodes[i].id_attr, want);
                if (sc > best_score) {
                    best_score = sc;
                    best_idx = (int)i;
                }
            }
            if (best_idx >= 0) {
                snprintf(le->null_nearest_match, sizeof(le->null_nearest_match),
                         "#%s @n%u", dt->dom_nodes[best_idx].id_attr, dt->dom_nodes[best_idx].slot_id);
            }
        }
    } else if (ascii_istr(le->message, "null") || ascii_istr(le->message, "undefined")) {
        copy_cstr(le->null_origin_expr, sizeof(le->null_origin_expr),
                  "değer null döndü; seçici veya DOM hazırlığı eşleşmedi");
    }
}

// Re-evaluates null-origin DOM id hints once live DOM nodes have been collected.
static void refresh_null_origin_hints(HokkaDevTools *dt) {
    if (!dt) return;
    for (uint32_t i = 0; i < dt->log_count; i++) {
        if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) {
            detect_null_origin_hint(dt, &dt->logs[i]);
        }
    }
}

// Appends a console log or error entry and derives any null-origin hint.
void hokka_devtools_add_log(HokkaDevTools *dt, HokkaDevToolsLogLevel level,
                            const char *message, const char *source,
                            uint32_t line, const char *null_origin_expr) {
    if (!dt) return;
    DT_ENSURE(dt->logs, dt->log_count, dt->log_cap, HokkaDtLogEntry);
    HokkaDtLogEntry *le = &dt->logs[dt->log_count];
    memset(le, 0, sizeof(*le));
    le->id = dt->log_count + 1;
    le->level = level;
    copy_cstr(le->message, sizeof(le->message), message ? message : "");
    copy_cstr(le->source, sizeof(le->source), source ? source : "");
    le->line = line;
    if (null_origin_expr && null_origin_expr[0]) {
        copy_cstr(le->null_origin_expr, sizeof(le->null_origin_expr), null_origin_expr);
    }
    detect_null_origin_hint(dt, le);
    dt->log_count++;
}

// Clears all recorded console logs and REPL history rows.
void hokka_devtools_clear_console(HokkaDevTools *dt) {
    if (!dt) return;
    dt->log_count = 0;
    dt->repl_count = 0;
}

// Appends a REPL expression/result entry (rotating oldest when full).
void hokka_devtools_add_repl(HokkaDevTools *dt, const char *expr, const char *result, int is_error) {
    if (!dt || !expr) return;
    if (dt->repl_count >= HOKKA_DT_REPL_CAP) {
        memmove(&dt->repl[0], &dt->repl[1], (HOKKA_DT_REPL_CAP - 1) * sizeof(HokkaDtReplEntry));
        dt->repl_count = HOKKA_DT_REPL_CAP - 1;
    }
    HokkaDtReplEntry *re = &dt->repl[dt->repl_count++];
    copy_cstr(re->expr, sizeof(re->expr), expr);
    copy_cstr(re->result, sizeof(re->result), result ? result : "");
    re->is_error = is_error ? 1 : 0;
}

// Ingests JSON array emitted by hokka_js_console_json() into Konsol logs.
void hokka_devtools_ingest_v8_console_json(HokkaDevTools *dt, const char *json, size_t len) {
    if (!dt || !json || len == 0) return;
    JsonCur c = { json, json + len };
    if (!j_consume(&c, '[')) return;
    while (c.p < c.end) {
        j_skip_ws(&c);
        if (c.p < c.end && *c.p == ']') break;
        if (j_consume(&c, ',')) continue;
        if (!j_consume(&c, '{')) { j_skip_val(&c); continue; }

        char lvl[24] = "info", msg[512] = "", src[160] = "", nexpr[256] = "", stack[512] = "";
        uint64_t line = 0, col = 0;
        while (c.p < c.end) {
            j_skip_ws(&c);
            if (c.p < c.end && *c.p == '}') { c.p++; break; }
            if (j_consume(&c, ',')) continue;
            char key[64] = "";
            if (!j_read_str(&c, key, sizeof(key)) || !j_consume(&c, ':')) { j_skip_val(&c); continue; }
            if (strcmp(key, "level") == 0) j_read_str(&c, lvl, sizeof(lvl));
            else if (strcmp(key, "message") == 0) j_read_str(&c, msg, sizeof(msg));
            else if (strcmp(key, "source") == 0) j_read_str(&c, src, sizeof(src));
            else if (strcmp(key, "null_origin_expr") == 0) j_read_str(&c, nexpr, sizeof(nexpr));
            else if (strcmp(key, "stack") == 0) j_read_str(&c, stack, sizeof(stack));
            else if (strcmp(key, "line") == 0) j_read_u64(&c, &line);
            else if (strcmp(key, "col") == 0) j_read_u64(&c, &col);
            else j_skip_val(&c);
        }

        HokkaDevToolsLogLevel lv = HOKKA_DT_LOG_INFO;
        if (strcmp(lvl, "error") == 0) lv = HOKKA_DT_LOG_ERROR;
        else if (strcmp(lvl, "warn") == 0) lv = HOKKA_DT_LOG_WARN;

        hokka_devtools_add_log(dt, lv, msg, src, (uint32_t)line, nexpr);
        if (dt->log_count > 0) {
            HokkaDtLogEntry *le = &dt->logs[dt->log_count - 1];
            le->col = (uint32_t)col;
            copy_cstr(le->stack, sizeof(le->stack), stack);
        }
    }
}

// Ingests V8 isolate heap statistics from hokka_js_heap_stats().
void hokka_devtools_ingest_v8_heap_stats(HokkaDevTools *dt,
                                         uint64_t total_heap_bytes,
                                         uint64_t used_heap_bytes,
                                         uint64_t heap_limit_bytes,
                                         uint64_t external_memory_bytes,
                                         uint64_t malloced_bytes,
                                         uint64_t peak_malloced_bytes) {
    if (!dt) return;
    if (dt->v8_heap.valid) {
        dt->v8_prev_used_bytes = dt->v8_heap.used_heap_bytes;
        dt->v8_heap_delta_bytes = (int64_t)used_heap_bytes - (int64_t)dt->v8_prev_used_bytes;
    }
    dt->v8_heap.total_heap_bytes = total_heap_bytes;
    dt->v8_heap.used_heap_bytes = used_heap_bytes;
    dt->v8_heap.heap_limit_bytes = heap_limit_bytes;
    dt->v8_heap.external_memory_bytes = external_memory_bytes;
    dt->v8_heap.malloced_bytes = malloced_bytes;
    dt->v8_heap.peak_malloced_bytes = peak_malloced_bytes;
    dt->v8_heap.valid = 1;
}

// Parses one storage category array (cookies, localStorage, or sessionStorage).
static void parse_storage_array(HokkaDevTools *dt, JsonCur *c, uint8_t kind) {
    if (!j_consume(c, '[')) { j_skip_val(c); return; }
    while (c->p < c->end) {
        j_skip_ws(c);
        if (c->p < c->end && *c->p == ']') { c->p++; break; }
        if (j_consume(c, ',')) continue;
        if (!j_consume(c, '{')) { j_skip_val(c); continue; }
        DT_ENSURE(dt->storage, dt->storage_count, dt->storage_cap, HokkaDtStorageItem);
        HokkaDtStorageItem *it = &dt->storage[dt->storage_count];
        memset(it, 0, sizeof(*it));
        it->kind = kind;
        copy_cstr(it->domain, sizeof(it->domain), dt->doc_origin);
        copy_cstr(it->expires, sizeof(it->expires), "oturum");
        while (c->p < c->end) {
            j_skip_ws(c);
            if (c->p < c->end && *c->p == '}') { c->p++; break; }
            if (j_consume(c, ',')) continue;
            char key[64] = "";
            if (!j_read_str(c, key, sizeof(key)) || !j_consume(c, ':')) { j_skip_val(c); continue; }
            if (strcmp(key, "name") == 0 || strcmp(key, "key") == 0) j_read_str(c, it->key, sizeof(it->key));
            else if (strcmp(key, "value") == 0) j_read_str(c, it->value, sizeof(it->value));
            else if (strcmp(key, "domain") == 0) j_read_str(c, it->domain, sizeof(it->domain));
            else if (strcmp(key, "expires") == 0) j_read_str(c, it->expires, sizeof(it->expires));
            else if (strcmp(key, "flags") == 0) j_read_str(c, it->flags, sizeof(it->flags));
            else j_skip_val(c);
        }
        if (it->key[0]) dt->storage_count++;
    }
}

// Ingests storage JSON emitted by hokka_js_storage_json() into Depo records.
void hokka_devtools_ingest_v8_storage_json(HokkaDevTools *dt, const char *json, size_t len) {
    if (!dt || !json || len == 0) return;
    dt->storage_count = 0;
    JsonCur c = { json, json + len };
    if (!j_consume(&c, '{')) return;
    while (c.p < c.end) {
        j_skip_ws(&c);
        if (c.p < c.end && *c.p == '}') { c.p++; break; }
        if (j_consume(&c, ',')) continue;
        char key[64] = "";
        if (!j_read_str(&c, key, sizeof(key)) || !j_consume(&c, ':')) { j_skip_val(&c); continue; }
        if (strcmp(key, "cookies") == 0) parse_storage_array(dt, &c, 0);
        else if (strcmp(key, "localStorage") == 0) parse_storage_array(dt, &c, 1);
        else if (strcmp(key, "sessionStorage") == 0) parse_storage_array(dt, &c, 2);
        else j_skip_val(&c);
    }
    if (dt->storage_count > 0 && dt->depo_category >= 0 && dt->depo_category < 3) {
        int has_cur = 0;
        for (uint32_t i = 0; i < dt->storage_count; i++) {
            if (dt->storage[i].kind == (uint8_t)dt->depo_category) { has_cur = 1; break; }
        }
        if (!has_cur) {
            dt->depo_category = (int)dt->storage[0].kind;
        }
    }
}

// ----------------------------------------------------------------------------
// Frame timing & Web Vitals
// ----------------------------------------------------------------------------

// Recomputes p50, p95, and worst frame times across the Zaman ring buffer.
static void recompute_frame_percentiles(HokkaDevTools *dt) {
    if (dt->frame_count == 0) {
        dt->p50_ms = 0.0f;
        dt->p95_ms = 0.0f;
        dt->worst_ms = 0.0f;
        return;
    }
    float sorted[HOKKA_DT_FRAME_RING_CAP];
    uint32_t n = dt->frame_count;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - n + i) % HOKKA_DT_FRAME_RING_CAP;
        sorted[i] = dt->frames[idx].total_ms;
    }
    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t j = i + 1; j < n; j++) {
            if (sorted[j] < sorted[i]) { float t = sorted[i]; sorted[i] = sorted[j]; sorted[j] = t; }
        }
    }
    dt->p50_ms = sorted[n / 2];
    uint32_t p95 = (n * 95u) / 100u;
    if (p95 >= n) p95 = n - 1;
    dt->p95_ms = sorted[p95];
    dt->worst_ms = sorted[n - 1];
}

// Records one frame sample into the Zaman ring buffer and updates percentiles.
void hokka_devtools_record_frame(HokkaDevTools *dt, const HokkaDtFrameSample *sample) {
    if (!dt || !sample) return;
    dt->total_frames_recorded++;
    dt->frames[dt->frame_head] = *sample;
    if (dt->frames[dt->frame_head].frame_id == 0) {
        dt->frames[dt->frame_head].frame_id = dt->total_frames_recorded;
    }
    dt->frame_head = (dt->frame_head + 1) % HOKKA_DT_FRAME_RING_CAP;
    if (dt->frame_count < HOKKA_DT_FRAME_RING_CAP) dt->frame_count++;
    dt->selected_frame_pos = (int)dt->frame_count - 1;
    recompute_frame_percentiles(dt);
}

// Stores measured LCP, CLS, and INP Web Vitals metrics.
void hokka_devtools_set_web_vitals(HokkaDevTools *dt, float lcp_ms, float cls, float inp_ms) {
    if (!dt) return;
    dt->lcp_ms = lcp_ms;
    dt->cls = cls;
    dt->inp_ms = inp_ms;
}

// ----------------------------------------------------------------------------
// Goose core collectors (Sayfa, Sahne, Kod, Bellek)
// ----------------------------------------------------------------------------

// Unescapes JSON-escaped #text dump string and collapses whitespace; returns 0 if blank.
static size_t decode_dom_text_preview(const char *src, size_t len, char *out, size_t cap) {
    if (!src || !out || cap == 0) return 0;
    size_t w = 0;
    int prev_ws = 1; // trims leading whitespace
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)src[i];
        if (ch == '\\' && i + 1 < len) {
            char esc = src[++i];
            if (esc == 'n' || esc == 'r' || esc == 't') {
                ch = ' ';
            } else if (esc == 'u' && i + 4 < len) {
                i += 4;
                ch = ' ';
            } else {
                ch = (unsigned char)esc;
            }
        }
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
            if (!prev_ws && w + 1 < cap) {
                out[w++] = ' ';
            }
            prev_ws = 1;
        } else if (ch >= 32) {
            if (w + 1 < cap) out[w++] = (char)ch;
            prev_ws = 0;
        }
    }
    while (w > 0 && out[w - 1] == ' ') w--;
    out[w] = '\0';
    return w;
}

// Parses hokka_dom_dump() lines into dt->dom_nodes, skipping whitespace-only #text [M:I6].
static void collect_dom_from_dump(HokkaDevTools *dt) {
    dt->dom_count = 0;
    int64_t len = 0;
    const uint8_t *dump = hokka_dom_dump(&len);
    if (!dump || len <= 0) return;

    const char *p = (const char *)dump;
    const char *end = p + len;
    int depth_stack[256];
    for (int di = 0; di < 256; di++) depth_stack[di] = -1;
    while (p < end) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *lend = nl ? nl : end;
        size_t lsz = (size_t)(lend - p);
        while (lsz > 0 && p[lsz - 1] == '\r') lsz--;
        if (lsz > 0) {
            size_t spaces = 0;
            while (spaces < lsz && p[spaces] == ' ') spaces++;
            const char *s = p + spaces;
            size_t rem = lsz - spaces;

            if (rem >= 5 && strncmp(s, "#text", 5) == 0) {
                char preview[128] = "";
                const char *q = (const char *)memchr(s, '"', rem);
                if (q && q + 1 < p + lsz) {
                    size_t plen = (size_t)((p + lsz) - (q + 1));
                    if (plen > 0 && (q + 1)[plen - 1] == '"') plen--;
                    decode_dom_text_preview(q + 1, plen, preview, sizeof(preview));
                }
                if (!preview[0] || (spaces == 2 && dt->dom_count == 1 && strcmp(preview, "html") == 0)) {
                    p = nl ? (nl + 1) : end;
                    continue; // skip whitespace-only #text node and leading DOCTYPE text
                }
                DT_ENSURE(dt->dom_nodes, dt->dom_count, dt->dom_cap, HokkaDtDomNode);
                HokkaDtDomNode *dn = &dt->dom_nodes[dt->dom_count];
                memset(dn, 0, sizeof(*dn));
                dn->depth = (uint16_t)(spaces / 2);
                dn->parent_idx = (dn->depth > 0 && dn->depth < 256) ? depth_stack[dn->depth - 1] : -1;
                depth_stack[dn->depth < 256 ? dn->depth : 255] = (int)dt->dom_count;
                dn->first_scene_idx = UINT32_MAX;
                dn->font_size = 16.0f;
                dn->font_weight = 400;
                dn->color_argb = 0xFF000000u;
                dn->kind = 2;
                copy_cstr(dn->tag, sizeof(dn->tag), "#text");
                copy_cstr(dn->text_preview, sizeof(dn->text_preview), preview);
                // Attach short preview inline onto nearest enclosing element if not style/script.
                for (int k = (int)dt->dom_count - 1; k >= 0; k--) {
                    HokkaDtDomNode *par = &dt->dom_nodes[k];
                    if (par->depth < dn->depth) {
                        if (par->kind == 1 && !par->text_preview[0] &&
                            strcmp(par->tag, "style") != 0 && strcmp(par->tag, "script") != 0) {
                            copy_cstr(par->text_preview, sizeof(par->text_preview), preview);
                        }
                        break;
                    }
                }
                dt->dom_count++;
            } else {
                DT_ENSURE(dt->dom_nodes, dt->dom_count, dt->dom_cap, HokkaDtDomNode);
                HokkaDtDomNode *dn = &dt->dom_nodes[dt->dom_count];
                memset(dn, 0, sizeof(*dn));
                dn->depth = (uint16_t)(spaces / 2);
                dn->parent_idx = (dn->depth > 0 && dn->depth < 256) ? depth_stack[dn->depth - 1] : -1;
                depth_stack[dn->depth < 256 ? dn->depth : 255] = (int)dt->dom_count;
                dn->first_scene_idx = UINT32_MAX;
                dn->font_size = 16.0f;
                dn->font_weight = 400;
                dn->color_argb = 0xFF000000u;

                if (rem >= 9 && strncmp(s, "#document", 9) == 0) {
                    dn->kind = 0;
                    copy_cstr(dn->tag, sizeof(dn->tag), "#document");
                    dt->dom_count++;
                } else if (s[0] == '<') {
                    dn->kind = 1;
                    const char *gt = (const char *)memchr(s + 1, '>', rem - 1);
                    if (gt) {
                        copy_str(dn->tag, sizeof(dn->tag), s + 1, (size_t)(gt - (s + 1)));
                        const char *slot_p = strstr(gt, "[slot=");
                        if (slot_p && slot_p < p + lsz) {
                            dn->slot_id = (uint32_t)strtoul(slot_p + 6, NULL, 10);
                        }
                        const char *st_p = strstr(gt, "style=");
                        if (st_p && st_p < p + lsz) {
                            dn->style_idx = (uint32_t)strtoul(st_p + 6, NULL, 10);
                        }
                    }
                    dt->dom_count++;
                }
            }
        }
        p = nl ? (nl + 1) : end;
    }
}

// Walks live Goose DOM handles to attach id/class/alt/src attributes and computed style.
static void enrich_dom_node_walk(HokkaDevTools *dt, uint64_t h, int depth) {
    if (h == 0 || depth > 256) return;
    uint32_t slot_id = (uint32_t)(h & 0xFFFFFFFFULL);
    HokkaDtDomNode *target = NULL;
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        if (dt->dom_nodes[i].kind == 1 && dt->dom_nodes[i].slot_id == slot_id) {
            target = &dt->dom_nodes[i];
            break;
        }
    }
    if (target) {
        target->handle = h;
        // The dump writes "elem" for tags the engine has no id for (video, label …).
        int64_t tlen = 0;
        const uint8_t *tname = strcmp(target->tag, "elem") == 0 ? hokka_dom_tag_name(h, &tlen) : NULL;
        if (tname && tlen > 0 && tlen < (int64_t)sizeof(target->tag)) {
            for (int64_t k = 0; k < tlen; k++) target->tag[k] = (char)tolower(tname[k]);
            target->tag[tlen] = '\0';
        }
        uint64_t ac = hokka_dom_node_info(h, 6);
        DtStrBuf abuf = { target->attr_summary, 0, sizeof(target->attr_summary) };
        for (uint32_t a = 0; a < (uint32_t)ac && a < 16; a++) {
            int64_t nlen = 0, vlen = 0;
            const uint8_t *an = hokka_dom_attr_at(0, h, a, &nlen);
            const uint8_t *av = hokka_dom_attr_at(1, h, a, &vlen);
            if (!an || nlen <= 0) continue;
            char k[48], v[96];
            copy_str(k, sizeof(k), (const char *)an, (size_t)nlen);
            copy_str(v, sizeof(v), av ? (const char *)av : "", (size_t)vlen);
            if (ascii_ieq_n(k, "id", 2) && k[2] == '\0') copy_cstr(target->id_attr, sizeof(target->id_attr), v);
            else if (ascii_ieq_n(k, "class", 5) && k[5] == '\0') copy_cstr(target->class_attr, sizeof(target->class_attr), v);
            else if (ascii_ieq_n(k, "alt", 3) && k[3] == '\0') target->has_alt = 1;
            if (abuf.len < abuf.cap - 8) {
                if (abuf.len > 0) sb_appendf(&abuf, " ");
                sb_appendf(&abuf, "%s=\"%s\"", k, v);
            }
        }
        sl_u8 empty = { NULL, 0 };
        int64_t slen = 0;
        const uint8_t *cs = hokka_dom_data_op(3, h, empty, &slen);
        if (cs && slen > 0) {
            copy_str(target->computed_style, sizeof(target->computed_style), (const char *)cs, (size_t)slen);
        }
    }

    uint64_t ch = hokka_dom_node_info(h, 2);
    uint32_t target_idx = target ? (uint32_t)(target - dt->dom_nodes) : UINT32_MAX;
    uint32_t scan_start = (target_idx != UINT32_MAX) ? (target_idx + 1) : 0;
    while (ch != 0) {
        if (target && hokka_dom_node_info(ch, 0) != 1) {
            uint32_t tslot = (uint32_t)(ch & 0xFFFFFFFFULL);
            for (uint32_t k = scan_start; k < dt->dom_count; k++) {
                if (dt->dom_nodes[k].kind == 2 &&
                    dt->dom_nodes[k].parent_idx == (int)target_idx &&
                    dt->dom_nodes[k].slot_id == 0) {
                    dt->dom_nodes[k].slot_id = tslot;
                    scan_start = k + 1;
                    break;
                }
            }
        }
        enrich_dom_node_walk(dt, ch, depth + 1);
        ch = hokka_dom_node_info(ch, 5);
    }
}

// Parses hokka_semantic_json() and attaches accessibility role/name/href to DOM nodes.
static void enrich_dom_from_semantic(HokkaDevTools *dt) {
    int64_t len = 0;
    const uint8_t *js = hokka_semantic_json(&len);
    if (!js || len <= 0) return;

    JsonCur c = { (const char *)js, (const char *)js + len };
    if (!j_consume(&c, '{')) return;
    while (c.p < c.end) {
        j_skip_ws(&c);
        if (c.p < c.end && *c.p == '}') { c.p++; break; }
        if (j_consume(&c, ',')) continue;
        char key[64] = "";
        if (!j_read_str(&c, key, sizeof(key)) || !j_consume(&c, ':')) { j_skip_val(&c); continue; }
        if (strcmp(key, "nodes") == 0 && j_consume(&c, '[')) {
            while (c.p < c.end) {
                j_skip_ws(&c);
                if (c.p < c.end && *c.p == ']') { c.p++; break; }
                if (j_consume(&c, ',')) continue;
                if (!j_consume(&c, '{')) { j_skip_val(&c); continue; }
                char role[32] = "", name[128] = "", href[192] = "";
                uint64_t level = 0, dom_slot = 0;
                while (c.p < c.end) {
                    j_skip_ws(&c);
                    if (c.p < c.end && *c.p == '}') { c.p++; break; }
                    if (j_consume(&c, ',')) continue;
                    char nk[48] = "";
                    if (!j_read_str(&c, nk, sizeof(nk)) || !j_consume(&c, ':')) { j_skip_val(&c); continue; }
                    if (strcmp(nk, "role") == 0) j_read_str(&c, role, sizeof(role));
                    else if (strcmp(nk, "name") == 0) j_read_str(&c, name, sizeof(name));
                    else if (strcmp(nk, "href") == 0) j_read_str(&c, href, sizeof(href));
                    else if (strcmp(nk, "level") == 0) j_read_u64(&c, &level);
                    else if (strcmp(nk, "dom_slot") == 0) j_read_u64(&c, &dom_slot);
                    else j_skip_val(&c);
                }
                for (uint32_t i = 0; i < dt->dom_count; i++) {
                    if (dt->dom_nodes[i].slot_id == (uint32_t)dom_slot) {
                        copy_cstr(dt->dom_nodes[i].a11y_role, sizeof(dt->dom_nodes[i].a11y_role), role);
                        dt->dom_nodes[i].a11y_level = (uint8_t)level;
                        copy_cstr(dt->dom_nodes[i].a11y_name, sizeof(dt->dom_nodes[i].a11y_name), name);
                        copy_cstr(dt->dom_nodes[i].a11y_href, sizeof(dt->dom_nodes[i].a11y_href), href);
                        break;
                    }
                }
            }
        } else {
            j_skip_val(&c);
        }
    }
}

// Collects Scene IR primitives (@p0..@pN), counts, and binds boxes/styles to DOM nodes.
static void collect_scene_ir(HokkaDevTools *dt) {
    dt->scene_count = 0;
    dt->scene_visible_count = 0;
    dt->scene_culled_count = 0;
    dt->scene_rect_count = 0;
    dt->scene_text_count = 0;
    dt->scene_border_count = 0;
    dt->scene_image_count = 0;
    dt->scene_clip_count = 0;

    uint32_t count = hokka_scene_count();
    float vw = (float)(dt->ortam.viewport_w ? dt->ortam.viewport_w : 1020);
    float vh = (float)(dt->ortam.viewport_h ? dt->ortam.viewport_h : 800);
    HokkaFramePlanStats stats;
    hokka_paint_visible_scene_ex(NULL, vw, vh, 0.0f, &stats);
    dt->scene_visible_count = stats.drawn_items;
    dt->scene_culled_count = stats.culled_items;
    dt->scene_rect_count = stats.rect_items;
    dt->scene_text_count = stats.text_items;
    dt->scene_border_count = stats.border_items;
    dt->scene_image_count = stats.image_items;
    dt->scene_clip_count = stats.clip_items;

    uint32_t canvas_bg = hokka_canvas_bg_color();
    if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;

    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        DT_ENSURE(dt->scene_prims, dt->scene_count, dt->scene_cap, HokkaDtScenePrim);
        HokkaDtScenePrim *sp = &dt->scene_prims[dt->scene_count++];
        memset(sp, 0, sizeof(*sp));
        sp->index = i;
        sp->kind = it.kind_g;
        sp->x = it.x_g; sp->y = it.y_g; sp->w = it.w_g; sp->h = it.h_g;
        sp->clip_x = it.clip_x_g; sp->clip_y = it.clip_y_g;
        sp->clip_w = it.clip_w_g; sp->clip_h = it.clip_h_g;
        sp->color_argb = it.color_g;
        sp->border_argb = it.border_color_g;
        sp->border_width = it.border_width_g;
        sp->font_size = it.font_size_g;
        sp->dom_slot = it.dom_slot_g;
        sp->img_id = it.img_id_g;
        if ((it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) ||
            (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f) ||
            it.y_g + it.h_g < -4.0f || it.y_g > vh + 4.0f) {
            sp->culled = 1;
        }
        int64_t fflen = 0;
        const uint8_t *ff = hokka_scene_font_family(i, &fflen);
        if (ff && fflen > 0) copy_str(sp->font_family, sizeof(sp->font_family), (const char *)ff, (size_t)fflen);
        if (it.kind_g == 2) {
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
            if (txt && tlen > 0) copy_str(sp->text_preview, sizeof(sp->text_preview), (const char *)txt, (size_t)tlen);
        }

        // Bind bounding rect, @p ref, and contrast onto matching DOM node.
        for (uint32_t d = 0; d < dt->dom_count; d++) {
            HokkaDtDomNode *dn = &dt->dom_nodes[d];
            if (dn->slot_id != it.dom_slot_g) continue;
            if (dn->first_scene_idx == UINT32_MAX) {
                dn->first_scene_idx = i;
                dn->x = it.x_g; dn->y = it.y_g; dn->w = it.w_g; dn->h = it.h_g;
            }
            dn->scene_prim_count++;
            if (it.kind_g == 1 && ((it.color_g >> 24) & 0xFF) > 0) dn->bg_argb = it.color_g;
            if (it.kind_g == 2) {
                dn->color_argb = it.color_g;
                dn->font_size = it.font_size_g;
                dn->font_weight = it.font_weight_g;
                if (sp->font_family[0]) copy_cstr(dn->font_family, sizeof(dn->font_family), sp->font_family);
                uint32_t bg = ((dn->bg_argb >> 24) & 0xFF) ? dn->bg_argb : canvas_bg;
                dn->contrast_ratio = compute_contrast(it.color_g, bg);
                if (!dn->text_preview[0] && sp->text_preview[0]) {
                    copy_cstr(dn->text_preview, sizeof(dn->text_preview), sp->text_preview);
                }
            }
            break;
        }
    }

    // Propagate child boxes bottom-up to container/inline elements without own rect primitives.
    for (int d = (int)dt->dom_count - 1; d >= 0; d--) {
        HokkaDtDomNode *dn = &dt->dom_nodes[d];
        if (dn->w <= 0.0f || dn->h <= 0.0f || dn->parent_idx < 0) continue;
        HokkaDtDomNode *par = &dt->dom_nodes[dn->parent_idx];
        if (par->kind != 1) continue;
        if (par->scene_prim_count == 0) {
            if (par->w <= 0.0f || par->h <= 0.0f) {
                par->x = dn->x; par->y = dn->y; par->w = dn->w; par->h = dn->h;
            } else {
                float x0 = fminf(par->x, dn->x);
                float y0 = fminf(par->y, dn->y);
                float x1 = fmaxf(par->x + par->w, dn->x + dn->w);
                float y1 = fmaxf(par->y + par->h, dn->y + dn->h);
                par->x = x0; par->y = y0; par->w = x1 - x0; par->h = y1 - y0;
            }
        }
        if (par->first_scene_idx == UINT32_MAX && dn->first_scene_idx != UINT32_MAX) {
            par->first_scene_idx = dn->first_scene_idx;
        }
        if (par->contrast_ratio == 0.0f && dn->contrast_ratio > 0.0f) {
            par->contrast_ratio = dn->contrast_ratio;
            par->color_argb = dn->color_argb;
            par->font_size = dn->font_size;
            par->font_weight = dn->font_weight;
            if (!par->font_family[0] && dn->font_family[0]) {
                copy_cstr(par->font_family, sizeof(par->font_family), dn->font_family);
            }
        }
    }

    if (dt->scene_count > 0 && (dt->selected_scene_idx < 0 || (uint32_t)dt->selected_scene_idx >= dt->scene_count)) {
        dt->selected_scene_idx = 0;
    }
    if (dt->dom_count > 0 &&
        (dt->selected_dom_idx < 0 ||
         (uint32_t)dt->selected_dom_idx >= dt->dom_count ||
         dt->dom_nodes[dt->selected_dom_idx].kind != 1)) {
        int best = -1;
        const char *prefs[4] = { "h1", "header", "main", "body" };
        for (int p = 0; p < 4 && best < 0; p++) {
            for (uint32_t i = 0; i < dt->dom_count; i++) {
                if (dt->dom_nodes[i].kind == 1 && strcmp(dt->dom_nodes[i].tag, prefs[p]) == 0) {
                    best = (int)i;
                    break;
                }
            }
        }
        if (best < 0) {
            for (uint32_t i = 0; i < dt->dom_count; i++) {
                if (dt->dom_nodes[i].kind == 1 && dt->dom_nodes[i].w > 0.0f && dt->dom_nodes[i].h > 0.0f) {
                    best = (int)i;
                    break;
                }
            }
        }
        if (best < 0) {
            for (uint32_t i = 0; i < dt->dom_count; i++) {
                if (dt->dom_nodes[i].kind == 1) { best = (int)i; break; }
            }
        }
        dt->selected_dom_idx = (best >= 0) ? best : 0;
    }
}

// Counts newline-delimited lines in a source buffer.
static uint32_t count_lines(const char *s, size_t len) {
    if (!s || len == 0) return 0;
    uint32_t lines = 1;
    for (size_t i = 0; i < len; i++) {
        if (s[i] == '\n') lines++;
    }
    return lines;
}

// Appends an HTML, JS, or CSS source entry into `dt->sources` for the Kod panel.
static void add_source_file(HokkaDevTools *dt, int is_css, int is_html, int is_inline,
                            const char *name, const char *url,
                            const char *code, size_t code_len) {
    DT_ENSURE(dt->sources, dt->source_count, dt->source_cap, HokkaDtSourceFile);
    HokkaDtSourceFile *sf = &dt->sources[dt->source_count];
    memset(sf, 0, sizeof(*sf));
    sf->id = dt->source_count + 1;
    sf->is_css = is_css;
    sf->is_html = is_html;
    sf->is_inline = is_inline;
    copy_cstr(sf->name, sizeof(sf->name), name);
    copy_cstr(sf->url, sizeof(sf->url), url ? url : "");
    if (code && code_len > 0) {
        sf->code = (char *)malloc(code_len + 1);
        if (sf->code) {
            memcpy(sf->code, code, code_len);
            sf->code[code_len] = '\0';
            sf->code_len = code_len;
            sf->line_count = count_lines(sf->code, code_len);
        }
    }
    dt->source_count++;
}

// Adds an external file with its bytes. Edit buffers are matched by name, so
// a second "style.css" from another folder gets " (2)".
static void add_external(HokkaDevTools *dt, int is_css, const char *name, const char *url,
                         const HokkaDtResource *res) {
    char unique[160];
    copy_cstr(unique, sizeof(unique), name);
    for (uint32_t n = 2, i = 0; i < dt->source_count; i++) {
        if (strcmp(dt->sources[i].name, unique) != 0) continue;
        snprintf(unique, sizeof(unique), "%.150s (%u)", name, n++);
        i = (uint32_t)-1;                                    // recheck the new name from the start
    }
    uint32_t before = dt->source_count;
    add_source_file(dt, is_css, 0, 0, unique, url, res->code, res->len);
    if (dt->source_count > before) copy_cstr(dt->sources[before].res_url, sizeof(dt->sources[before].res_url), res->url);
}

// Finds case-insensitive ASCII tag substring inside [cur, end).
static const char *find_ci_tag(const char *cur, const char *end, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0 || !cur || cur >= end) return NULL;
    for (const char *p = cur; p + nlen <= end; p++) {
        size_t i = 0;
        while (i < nlen && ascii_tolower((unsigned char)p[i]) == ascii_tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == nlen) return p;
    }
    return NULL;
}

// Collects loaded HTML document, inline <style> blocks, <script>, and external CSS entries for Kod panel.
static void collect_sources(HokkaDevTools *dt) {
    free_sources(dt);
    dt->selected_source_idx = -1;

    if (dt->doc_source_code && dt->doc_source_len > 0) {
        const char *dname = dt->doc_source_name[0] ? dt->doc_source_name : "index.html";
        const char *durl = dt->doc_source_url[0] ? dt->doc_source_url : dt->doc_url;
        add_source_file(dt, 0, 1, 0, dname, durl, dt->doc_source_code, dt->doc_source_len);

        const char *p = dt->doc_source_code;
        const char *end = p + dt->doc_source_len;
        uint32_t style_idx = 0;
        while (p < end) {
            const char *open = find_ci_tag(p, end, "<style");
            if (!open) break;
            const char *gt = (const char *)memchr(open, '>', (size_t)(end - open));
            if (!gt) break;
            const char *body = gt + 1;
            const char *close = find_ci_tag(body, end, "</style");
            if (!close) break;
            const char *s = body;
            const char *e = close;
            while (s < e && (*s == '\r' || *s == '\n')) s++;
            while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) e--;
            if (e > s) {
                style_idx++;
                char sname[64];
                if (style_idx == 1) snprintf(sname, sizeof(sname), "inline-style.css");
                else snprintf(sname, sizeof(sname), "inline-style-%u.css", style_idx);
                add_source_file(dt, 1, 0, 1, sname, durl, s, (size_t)(e - s));
            }
            p = close + 7;
        }
    }

    uint32_t sc = hokka_script_count();
    for (uint32_t i = 0; i < sc; i++) {
        int64_t slen = 0, clen = 0;
        const uint8_t *ssrc = hokka_script_src(i, &slen);
        const uint8_t *scode = hokka_script_code(i, &clen);
        char url[512] = "", name[160] = "";
        if (ssrc && slen > 0) {
            copy_str(url, sizeof(url), (const char *)ssrc, (size_t)slen);
            extract_short_name(url, name, sizeof(name));
        } else {
            snprintf(name, sizeof(name), "inline-%u.js", i + 1);
        }
        const HokkaDtResource *res = url[0] ? find_resource(dt, dt->doc_url, url) : NULL;
        if (res) add_external(dt, 0, name, url, res);
        else add_source_file(dt, 0, 0, (slen == 0), name, url, (const char *)scode, (size_t)(clen > 0 ? clen : 0));
    }
    uint32_t cc = hokka_ext_css_count();
    for (uint32_t i = 0; i < cc; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        char url[512] = "", name[160] = "";
        if (href && hlen > 0) {
            copy_str(url, sizeof(url), (const char *)href, (size_t)hlen);
            extract_short_name(url, name, sizeof(name));
        } else {
            snprintf(name, sizeof(name), "style-%u.css", i + 1);
        }
        const HokkaDtResource *res = url[0] ? find_resource(dt, dt->doc_url, url) : NULL;
        if (res) add_external(dt, 1, name, url, res);
        else add_source_file(dt, 1, 0, 0, name, url, NULL, 0);
    }

    // Highlight source file + line if a JS exception was logged.
    for (uint32_t i = 0; i < dt->log_count; i++) {
        const HokkaDtLogEntry *le = &dt->logs[i];
        if (le->level != HOKKA_DT_LOG_ERROR || le->line == 0) continue;
        for (uint32_t s = 0; s < dt->source_count; s++) {
            if (!dt->sources[s].is_css && !dt->sources[s].is_html &&
                (!le->source[0] || ascii_istr(le->source, dt->sources[s].name) ||
                 ascii_istr(dt->sources[s].url, le->source))) {
                dt->sources[s].stop_line = le->line;
                dt->sources[s].break_line = le->line;
                dt->selected_source_idx = (int)s;
                dt->selected_source_line = le->line;
                dt->kod_paused = 1;
                copy_cstr(dt->kod_pause_reason, sizeof(dt->kod_pause_reason),
                          "Duraklatıldı · yakalanmayan istisna");
                break;
            }
        }
    }
    sync_edits_with_sources(dt);
    if (dt->source_count > 0 && dt->selected_source_idx < 0) {
        dt->selected_source_idx = 0;
        dt->selected_source_line = 1;
    }
}

// Populates &m1..&m8 memory ledger from hokka_ledger_json() + image/V8/net stats [M:HOKKA_LEDGER].
static void collect_memory_ledger(HokkaDevTools *dt) {
    uint64_t core_dom = 0, core_txt = 0, core_ir = 0, ledger_img = 0, gpu_surf = 0;
    uint64_t budget = 0, total_acc = 0;
    int64_t llen = 0;
    const uint8_t *ljson = hokka_ledger_json(&llen);
    if (ljson && llen > 0) {
        JsonCur c = { (const char *)ljson, (const char *)ljson + llen };
        if (j_consume(&c, '{')) {
            while (c.p < c.end) {
                j_skip_ws(&c);
                if (c.p < c.end && *c.p == '}') { c.p++; break; }
                if (j_consume(&c, ',')) continue;
                char key[64] = "";
                if (!j_read_str(&c, key, sizeof(key)) || !j_consume(&c, ':')) { j_skip_val(&c); continue; }
                if (strcmp(key, "budget_bytes") == 0) j_read_u64(&c, &budget);
                else if (strcmp(key, "total_accounted_bytes") == 0) j_read_u64(&c, &total_acc);
                else if (strcmp(key, "core_dom_bytes") == 0) j_read_u64(&c, &core_dom);
                else if (strcmp(key, "core_text_css_bytes") == 0) j_read_u64(&c, &core_txt);
                else if (strcmp(key, "core_ir_bytes") == 0) j_read_u64(&c, &core_ir);
                else if (strcmp(key, "image_bytes") == 0) j_read_u64(&c, &ledger_img);
                else if (strcmp(key, "gpu_surface_bytes") == 0) j_read_u64(&c, &gpu_surf);
                else j_skip_val(&c);
            }
        }
    }
    dt->ledger_budget_bytes = budget;
    dt->ledger_total_bytes = total_acc;

    uint64_t img_bytes = (uint64_t)hokka_image_total_bytes();
    if (ledger_img > img_bytes) img_bytes = ledger_img;
    uint64_t js_bytes = dt->v8_heap.valid ? dt->v8_heap.used_heap_bytes : 0;
    uint64_t font_bytes = (uint64_t)hokka_font_face_count() * 65536ULL;
    uint64_t net_cache = 0;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        net_cache += dt->net_reqs[i].decoded_bytes;
    }
    uint64_t dom_bytes = core_dom + core_txt;
    uint64_t accounted = img_bytes + js_bytes + gpu_surf + core_ir + font_bytes + dom_bytes + net_cache;
    if (dt->rss_bytes > 0 && accounted > dt->rss_bytes) {
        uint64_t excess = accounted - dt->rss_bytes;
        if (net_cache >= excess) { net_cache -= excess; excess = 0; }
        else { excess -= net_cache; net_cache = 0; }
        if (excess > 0) {
            if (gpu_surf >= excess) { gpu_surf -= excess; excess = 0; }
            else { excess -= gpu_surf; gpu_surf = 0; }
        }
        if (excess > 0) {
            if (font_bytes >= excess) { font_bytes -= excess; excess = 0; }
            else { excess -= font_bytes; font_bytes = 0; }
        }
        accounted = img_bytes + js_bytes + gpu_surf + core_ir + font_bytes + dom_bytes + net_cache;
    }
    uint64_t other_bytes = (dt->rss_bytes > accounted) ? (dt->rss_bytes - accounted)
                         : ((dt->rss_bytes == 0 && dt->v8_heap.valid) ? dt->v8_heap.malloced_bytes : 0);

    HokkaDtMemoryItem *m = dt->ledger;
    copy_cstr(m[0].ref, 16, "&m2"); copy_cstr(m[0].name, 64, "Görüntüler, açılmış");
    m[0].bytes = img_bytes; m[0].reclaimable_bytes = (img_bytes * 2u) / 3u;
    snprintf(m[0].reason, 128, "%u görüntü önbellekte", hokka_image_count());
    m[0].color_argb = 0xFF20368Fu;

    copy_cstr(m[1].ref, 16, "&m1"); copy_cstr(m[1].name, 64, "JS yığını");
    m[1].bytes = js_bytes; m[1].reclaimable_bytes = 0;
    snprintf(m[1].reason, 128, dt->v8_heap.valid ? "canlı V8 nesneleri" : "V8 pasif");
    m[1].color_argb = 0xFF5C76E6u;

    copy_cstr(m[2].ref, 16, "&m3"); copy_cstr(m[2].name, 64, "Raster önbelleği");
    m[2].bytes = gpu_surf; m[2].reclaimable_bytes = gpu_surf;
    copy_cstr(m[2].reason, 128, "GPU yüzeyi, yeniden çizilebilir");
    m[2].color_argb = 0xFF9AACF0u;

    copy_cstr(m[3].ref, 16, "&m4"); copy_cstr(m[3].name, 64, "Sahne IR");
    m[3].bytes = core_ir; m[3].reclaimable_bytes = 0;
    snprintf(m[3].reason, 128, "%u ilkel · sekme yaşadıkça kalır", dt->scene_count);
    m[3].color_argb = 0xFF2E9E8Fu;

    copy_cstr(m[4].ref, 16, "&m5"); copy_cstr(m[4].name, 64, "Diğer");
    m[4].bytes = other_bytes; m[4].reclaimable_bytes = 0;
    copy_cstr(m[4].reason, 128, "süreç yığını ve çalışma zamanı");
    m[4].color_argb = 0xFF8A9099u;

    copy_cstr(m[5].ref, 16, "&m6"); copy_cstr(m[5].name, 64, "Fontlar");
    m[5].bytes = font_bytes; m[5].reclaimable_bytes = font_bytes;
    snprintf(m[5].reason, 128, "%u @font-face tanımı", hokka_font_face_count());
    m[5].color_argb = 0xFFB48A2Cu;

    copy_cstr(m[6].ref, 16, "&m7"); copy_cstr(m[6].name, 64, "DOM");
    m[6].bytes = dom_bytes; m[6].reclaimable_bytes = 0;
    snprintf(m[6].reason, 128, "%u düğüm", hokka_dom_node_count());
    m[6].color_argb = 0xFF8E6CD8u;

    copy_cstr(m[7].ref, 16, "&m8"); copy_cstr(m[7].name, 64, "Ağ önbelleği");
    m[7].bytes = net_cache; m[7].reclaimable_bytes = net_cache;
    snprintf(m[7].reason, 128, "%u yanıt bellekte", dt->net_count);
    m[7].color_argb = 0xFFC9CDD2u;

    dt->total_mem_bytes = 0;
    dt->total_reclaimable_bytes = 0;
    for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
        dt->total_mem_bytes += m[i].bytes;
        dt->total_reclaimable_bytes += m[i].reclaimable_bytes;
    }
}

// ----------------------------------------------------------------------------
// Denetim actionable issue generator (NO vanity score!)
// ----------------------------------------------------------------------------

// Appends one actionable issue (`!s<id>`) into `dt->issues`.
static void push_issue(HokkaDevTools *dt, HokkaDevToolsIssueKind kind,
                       const char *title, const char *source_ref,
                       const char *detail, HokkaDevToolsPanel target_panel) {
    DT_ENSURE(dt->issues, dt->issue_count, dt->issue_cap, HokkaDtIssue);
    HokkaDtIssue *iss = &dt->issues[dt->issue_count];
    memset(iss, 0, sizeof(*iss));
    iss->id = dt->issue_count + 1;
    iss->kind = kind;
    snprintf(iss->ref, sizeof(iss->ref), "!s%u", iss->id);
    copy_cstr(iss->title, sizeof(iss->title), title);
    copy_cstr(iss->source_ref, sizeof(iss->source_ref), source_ref);
    copy_cstr(iss->detail, sizeof(iss->detail), detail);
    iss->target_panel = target_panel;
    dt->issue_count++;
}

// Rebuilds actionable Denetim issues (!s1..N) from logs, network, images, and DOM.
void hokka_devtools_rebuild_issues(HokkaDevTools *dt) {
    if (!dt) return;
    dt->issue_count = 0;

    // 1. JS exceptions & console errors
    for (uint32_t i = 0; i < dt->log_count; i++) {
        HokkaDtLogEntry *le = &dt->logs[i];
        if (le->level == HOKKA_DT_LOG_ERROR) {
            char src_ref[96];
            if (le->source[0] && le->line > 0) snprintf(src_ref, sizeof(src_ref), ":%s:%u", le->source, le->line);
            else if (le->source[0]) copy_cstr(src_ref, sizeof(src_ref), le->source);
            else copy_cstr(src_ref, sizeof(src_ref), "konsol");
            const char *det = le->null_origin_expr[0] ? le->null_origin_expr : le->message;
            push_issue(dt, HOKKA_DT_ISSUE_ERROR, le->message, src_ref, det,
                       le->line > 0 ? HOKKA_DT_PANEL_KOD : HOKKA_DT_PANEL_KONSOL);
            copy_cstr(le->issue_ref, sizeof(le->issue_ref), dt->issues[dt->issue_count - 1].ref);
        }
    }

    // 2. Network 4xx / 5xx / failed / blocked requests
    for (uint32_t i = 0; i < dt->net_count; i++) {
        HokkaDtNetRequest *nr = &dt->net_reqs[i];
        if (!nr->ok && !nr->blocked) {
            char sref[96], title[128], det[256];
            snprintf(sref, sizeof(sref), "#r%u %s", nr->id, nr->short_name);
            snprintf(title, sizeof(title), "İstek başarısız (%ld)", nr->status_code);
            snprintf(det, sizeof(det), "%s · %s", nr->error[0] ? nr->error : "Ağ hatası", nr->url);
            push_issue(dt, HOKKA_DT_ISSUE_ERROR, title, sref, det, HOKKA_DT_PANEL_AG);
            copy_cstr(nr->issue_ref, sizeof(nr->issue_ref), dt->issues[dt->issue_count - 1].ref);
        }
    }

    // 3. Console warnings
    for (uint32_t i = 0; i < dt->log_count; i++) {
        HokkaDtLogEntry *le = &dt->logs[i];
        if (le->level == HOKKA_DT_LOG_WARN) {
            push_issue(dt, HOKKA_DT_ISSUE_WARN, le->message,
                       le->source[0] ? le->source : "konsol", le->message, HOKKA_DT_PANEL_KONSOL);
            copy_cstr(le->issue_ref, sizeof(le->issue_ref), dt->issues[dt->issue_count - 1].ref);
        }
    }

    // 4. Oversized decoded images (decoded > 512 KiB while rendered box < 25% of natural pixels)
    for (uint32_t i = 0; i < dt->scene_count; i++) {
        const HokkaDtScenePrim *sp = &dt->scene_prims[i];
        if (sp->kind != 3 || sp->img_id == 0) continue;
        uint32_t iw = 0, ih = 0;
        (void)hokka_image_pixels(sp->img_id, &iw, &ih);
        uint64_t dec_bytes = (uint64_t)iw * (uint64_t)ih * 4ULL;
        double nat_area = (double)iw * (double)ih;
        double draw_area = (double)sp->w * (double)sp->h;
        if (dec_bytes > 512ULL * 1024ULL && nat_area > 0.0 && draw_area > 0.0 && draw_area < nat_area * 0.25) {
            char sref[96], det[256];
            snprintf(sref, sizeof(sref), "@p%u @n%u", sp->index, sp->dom_slot);
            snprintf(det, sizeof(det), "Bellekte %.1f MB açılıyor ama %.0f × %.0f çiziliyor.",
                     (double)dec_bytes / (1024.0 * 1024.0), sp->w, sp->h);
            push_issue(dt, HOKKA_DT_ISSUE_MEMORY, "Büyük görüntü küçük gösteriliyor",
                       sref, det, HOKKA_DT_PANEL_BELLEK);
        }
    }

    // 5. Accessibility: low contrast text & missing alt / heading checks
    int has_h1 = 0;
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind == 1 && strcmp(dn->tag, "h1") == 0) has_h1 = 1;
        if (dn->contrast_ratio > 0.0 && dn->contrast_ratio < 4.5) {
            char sref[96], det[256];
            snprintf(sref, sizeof(sref), "@n%u %s", dn->slot_id, dn->tag);
            snprintf(det, sizeof(det), "Kontrast %.1f : 1; metin için en az 4.5 : 1 gerekir.", dn->contrast_ratio);
            push_issue(dt, HOKKA_DT_ISSUE_ACCESS, "Düşük kontrast", sref, det, HOKKA_DT_PANEL_SAYFA);
            copy_cstr(dn->issue_ref, sizeof(dn->issue_ref), dt->issues[dt->issue_count - 1].ref);
        }
        if (dn->kind == 1 && strcmp(dn->tag, "img") == 0 && !dn->has_alt) {
            char sref[96];
            snprintf(sref, sizeof(sref), "@n%u img", dn->slot_id);
            push_issue(dt, HOKKA_DT_ISSUE_ACCESS, "Eksik alt metni", sref,
                       "<img> öğesinde ekran okuyucu için alt niteliği yok.", HOKKA_DT_PANEL_SAYFA);
            copy_cstr(dn->issue_ref, sizeof(dn->issue_ref), dt->issues[dt->issue_count - 1].ref);
        }
    }
    if (dt->dom_count > 4 && !has_h1) {
        push_issue(dt, HOKKA_DT_ISSUE_ACCESS, "Sayfada <h1> başlığı yok", "@n1 html",
                   "Ana sayfa başlığı için en az bir <h1> öğesi önerilir.", HOKKA_DT_PANEL_SAYFA);
    }

    if (dt->issue_count > 0 && (dt->selected_issue_idx < 0 || (uint32_t)dt->selected_issue_idx >= dt->issue_count)) {
        dt->selected_issue_idx = 0;
    }
}

// Refreshes DOM, Semantic IR, Scene IR, Kod sources, Bellek ledger, and Denetim issues [M:EXPORT_CONTRACT].
void hokka_devtools_refresh_from_core(HokkaDevTools *dt, const char *doc_url,
                                      uint32_t tab_idx, uint64_t rss_bytes) {
    if (!dt) return;
    dt->tab_idx = tab_idx ? tab_idx : 1;
    if (doc_url && doc_url[0]) {
        copy_cstr(dt->doc_url, sizeof(dt->doc_url), doc_url);
        extract_origin(dt->doc_url, dt->doc_origin, sizeof(dt->doc_origin));
    }
    if (rss_bytes > 0) dt->rss_bytes = rss_bytes;

    int64_t tlen = 0;
    const uint8_t *tptr = hokka_doc_title(&tlen);
    if (tptr && tlen > 0) copy_str(dt->doc_title, sizeof(dt->doc_title), (const char *)tptr, (size_t)tlen);

    if (strncmp(dt->doc_url, "https://", 8) == 0) {
        copy_cstr(dt->tls_protocol, sizeof(dt->tls_protocol), "TLS 1.3");
        dt->tls_cert_valid = 1;
    } else if (strncmp(dt->doc_url, "http://", 7) == 0) {
        copy_cstr(dt->tls_protocol, sizeof(dt->tls_protocol), "HTTP/1.1 (şifresiz)");
        dt->tls_cert_valid = 0;
    } else {
        copy_cstr(dt->tls_protocol, sizeof(dt->tls_protocol), hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_FILE));
        dt->tls_cert_valid = 1;
    }

    collect_dom_from_dump(dt);
    uint64_t root_h = hokka_dom_doc_root();
    if (root_h != 0) enrich_dom_node_walk(dt, root_h, 0);
    enrich_dom_from_semantic(dt);
    collect_scene_ir(dt);
    refresh_null_origin_hints(dt);
    collect_sources(dt);
    hokka_devtools_collect_assets(dt);
    collect_memory_ledger(dt);
    hokka_devtools_rebuild_issues(dt);
}

// ----------------------------------------------------------------------------
// Ortam & Cross-panel persistent reference selection
// ----------------------------------------------------------------------------

// Counts active non-default Ortam overrides so top bar shows active badge.
int hokka_devtools_recompute_ortam_overrides(HokkaDevTools *dt) {
    if (!dt) return 0;
    const HokkaDevToolsOrtam *o = &dt->ortam;
    int cnt = 0;
    if (o->device != HOKKA_DT_DEV_DESKTOP) cnt++;
    if (o->net_profile != HOKKA_DT_NET_UNLIMITED || o->added_latency_ms > 0 || o->offline) cnt++;
    if (o->cpu_slowdown > 1) cnt++;
    if (o->color_scheme != HOKKA_DT_SCHEME_SYSTEM) cnt++;
    if (o->reduced_motion) cnt++;
    if (o->memory_budget_mb != 1024) cnt++;
    dt->ortam.ortam_override_count = cnt;
    return cnt;
}

// Applies `ortam` emulation settings and updates net_broker throttle/offline state.
void hokka_devtools_apply_ortam(HokkaDevTools *dt, const HokkaDevToolsOrtam *ortam) {
    if (!dt || !ortam) return;
    dt->ortam = *ortam;
    hokka_devtools_recompute_ortam_overrides(dt);
    hokka_net_set_throttle_ms(dt->ortam.added_latency_ms, dt->ortam.offline);
}

// Selects a persistent ref (@n, #r, :file:line, &m, !s, @p) and returns its panel.
HokkaDevToolsPanel hokka_devtools_select_ref(HokkaDevTools *dt, const char *ref_str) {
    if (!dt || !ref_str || !ref_str[0]) return HOKKA_DT_PANEL_SAYFA;
    if (strncmp(ref_str, "@n", 2) == 0) {
        uint32_t sid = (uint32_t)strtoul(ref_str + 2, NULL, 10);
        for (uint32_t i = 0; i < dt->dom_count; i++) {
            if (dt->dom_nodes[i].slot_id == sid) { dt->selected_dom_idx = (int)i; break; }
        }
        return HOKKA_DT_PANEL_SAYFA;
    }
    if (strncmp(ref_str, "#r", 2) == 0) {
        uint32_t rid = (uint32_t)strtoul(ref_str + 2, NULL, 10);
        for (uint32_t i = 0; i < dt->net_count; i++) {
            if (dt->net_reqs[i].id == rid) { dt->selected_net_idx = (int)i; break; }
        }
        return HOKKA_DT_PANEL_AG;
    }
    if (ref_str[0] == ':') {
        const char *colon2 = strrchr(ref_str + 1, ':');
        char fname[128] = "";
        uint32_t line = 1;
        if (colon2) {
            copy_str(fname, sizeof(fname), ref_str + 1, (size_t)(colon2 - (ref_str + 1)));
            line = (uint32_t)strtoul(colon2 + 1, NULL, 10);
        } else {
            copy_cstr(fname, sizeof(fname), ref_str + 1);
        }
        for (uint32_t i = 0; i < dt->source_count; i++) {
            if (ascii_istr(dt->sources[i].name, fname) || ascii_istr(dt->sources[i].url, fname)) {
                dt->selected_source_idx = (int)i;
                dt->selected_source_line = line ? line : 1;
                break;
            }
        }
        return HOKKA_DT_PANEL_KOD;
    }
    if (strncmp(ref_str, "&m", 2) == 0) {
        for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
            if (strcmp(dt->ledger[i].ref, ref_str) == 0) { dt->selected_ledger_idx = i; break; }
        }
        return HOKKA_DT_PANEL_BELLEK;
    }
    if (strncmp(ref_str, "!s", 2) == 0) {
        uint32_t iid = (uint32_t)strtoul(ref_str + 2, NULL, 10);
        for (uint32_t i = 0; i < dt->issue_count; i++) {
            if (dt->issues[i].id == iid) { dt->selected_issue_idx = (int)i; break; }
        }
        return HOKKA_DT_PANEL_DENETIM;
    }
    if (strncmp(ref_str, "@p", 2) == 0) {
        uint32_t pid = (uint32_t)strtoul(ref_str + 2, NULL, 10);
        if (pid < dt->scene_count) dt->selected_scene_idx = (int)pid;
        return HOKKA_DT_PANEL_SAHNE;
    }
    return HOKKA_DT_PANEL_SAYFA;
}

// ----------------------------------------------------------------------------
// Panel metadata & status formatters
// ----------------------------------------------------------------------------

// Returns the Turkish display name of `panel`.
const char *hokka_devtools_panel_name(HokkaDevToolsPanel panel) {
    static const char *names[HOKKA_DT_PANEL_COUNT] = {
        "Sayfa", "Konsol", "Ağ", "Kod", "Zaman", "Bellek", "Sahne", "Denetim", "Depo"
    };
    return ((unsigned)panel < HOKKA_DT_PANEL_COUNT) ? names[panel] : "Sayfa";
}

// Returns the stable lowercase id of `panel` used by the CLI and JSON output.
const char *hokka_devtools_panel_id(HokkaDevToolsPanel panel) {
    static const char *ids[HOKKA_DT_PANEL_COUNT] = {
        "sayfa", "konsol", "ag", "kod", "zaman", "bellek", "sahne", "denetim", "depo"
    };
    return ((unsigned)panel < HOKKA_DT_PANEL_COUNT) ? ids[panel] : "sayfa";
}

// Returns the English subtitle string of `panel`.
const char *hokka_devtools_panel_en(HokkaDevToolsPanel panel) {
    static const char *subs[HOKKA_DT_PANEL_COUNT] = {
        "Elements · Styles · Layout · Accessibility",
        "Console",
        "Network",
        "Sources · Debugger · Overrides",
        "Performance · Recorder · Web Vitals",
        "Memory · Heap snapshots · Hokka ledger",
        "Hokka · Scene IR · frame plan · Layers",
        "Issues · Security",
        "Application · Storage · Security"
    };
    return ((unsigned)panel < HOKKA_DT_PANEL_COUNT) ? subs[panel] : "";
}

// Returns the group (Gözlem, Performans, Sorunlar) owning `panel`.
HokkaDevToolsGroup hokka_devtools_panel_group(HokkaDevToolsPanel panel) {
    if (panel <= HOKKA_DT_PANEL_KOD) return HOKKA_DT_GROUP_GOZLEM;
    if (panel <= HOKKA_DT_PANEL_SAHNE) return HOKKA_DT_GROUP_PERFORMANS;
    return HOKKA_DT_GROUP_SORUNLAR;
}

// Returns the Turkish display name of `group`.
const char *hokka_devtools_group_name(HokkaDevToolsGroup group) {
    if (group == HOKKA_DT_GROUP_GOZLEM) return "Gözlem";
    if (group == HOKKA_DT_GROUP_PERFORMANS) return "Performans";
    return "Sorunlar";
}

// Formats the "Şimdi" next-action guidance line for `panel`.
size_t hokka_devtools_next_hint(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    DtStrBuf sb = { out, 0, cap };
    switch (panel) {
    case HOKKA_DT_PANEL_SAYFA:
        if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
            const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];
            if (dn->issue_ref[0]) {
                sb_appendf(&sb, "@n%u <%s> üzerinde %s sorunu var; ayrıntı için Denetim'e geç.",
                           dn->slot_id, dn->tag, dn->issue_ref);
            } else {
                sb_appendf(&sb, "@n%u <%s> seçili (%.0f × %.0f). Stiller, kutu ve sahne öğesi sağda.",
                           dn->slot_id, dn->tag, dn->w, dn->h);
            }
        } else {
            sb_appendf(&sb, "Ağaçtan bir öğe seç (@n) veya Denetim ile sorunları tara.");
        }
        break;
    case HOKKA_DT_PANEL_KONSOL: {
        uint32_t errs = 0;
        const HokkaDtLogEntry *first_err = NULL;
        for (uint32_t i = 0; i < dt->log_count; i++) {
            if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) {
                if (!first_err) first_err = &dt->logs[i];
                errs++;
            }
        }
        if (errs > 0 && first_err) {
            sb_appendf(&sb, "%u hata var. Önce %s (%s) kaydını incele.",
                       errs, first_err->issue_ref[0] ? first_err->issue_ref : "hatayı",
                       first_err->source[0] ? first_err->source : "konsol");
        } else {
            sb_appendf(&sb, "Konsolda hata yok (%u mesaj). İfade denemek için aşağıya yaz.", dt->log_count);
        }
        break;
    }
    case HOKKA_DT_PANEL_AG: {
        const HokkaDtNetRequest *bad = NULL;
        for (uint32_t i = 0; i < dt->net_count; i++) {
            if (!dt->net_reqs[i].ok && !dt->net_reqs[i].blocked) { bad = &dt->net_reqs[i]; break; }
        }
        if (bad) {
            sb_appendf(&sb, "#r%u (%s) %ld döndü. Adresi düzelt ya da öğeyi kaldır.",
                       bad->id, bad->short_name, bad->status_code);
        } else {
            sb_appendf(&sb, "%u istek tamamlandı; başarısız istek yok.", dt->net_count);
        }
        break;
    }
    case HOKKA_DT_PANEL_KOD:
        if (dt->kod_paused && dt->selected_source_idx >= 0 && (uint32_t)dt->selected_source_idx < dt->source_count) {
            sb_appendf(&sb, "Kesme noktası :%s:%u üzerinde. Kapsam ve çağrı yığınını kontrol et.",
                       dt->sources[dt->selected_source_idx].name, dt->selected_source_line);
        } else {
            sb_appendf(&sb, "%u kaynak dosyası yüklü. İncelemek için soldan bir dosya seç.", dt->source_count);
        }
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        if (dt->worst_ms > 8.3f) {
            sb_appendf(&sb, "En kötü kare %.1f ms (8.3 ms bütçesini aşıyor). CPU raster ve düzen payını incele.",
                       dt->worst_ms);
        } else if (dt->frame_count > 0) {
            sb_appendf(&sb, "Tüm kareler 8.3 ms (120 Hz) bütçesi içinde (p95 %.1f ms).", dt->p95_ms);
        } else {
            sb_appendf(&sb, "Henüz kare kaydedilmedi. Kaydırma testi ile kare zamanlarını ölç.");
        }
        break;
    case HOKKA_DT_PANEL_BELLEK: {
        char rbuf[32];
        format_bytes(dt->total_reclaimable_bytes, rbuf, sizeof(rbuf));
        sb_appendf(&sb, "%s bırakılabilir. En büyük bırakılabilir kalemler görüntü ve raster önbelleği.", rbuf);
        break;
    }
    case HOKKA_DT_PANEL_SAHNE:
        sb_appendf(&sb, "%u örtülü/dışı ilkel atlanıyor, %u görünür ilkel çiziliyor.",
                   dt->scene_culled_count, dt->scene_visible_count);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        if (dt->issue_count > 0) {
            sb_appendf(&sb, "%u sorun var. Önce %s (%s) kaydını düzelt.",
                       dt->issue_count, dt->issues[0].ref, dt->issues[0].title);
        } else {
            sb_appendf(&sb, "Aktif sorun bulunmadı. Bağlantı ve erişilebilirlik temiz.");
        }
        break;
    case HOKKA_DT_PANEL_DEPO: {
        uint32_t ck = 0;
        for (uint32_t i = 0; i < dt->storage_count; i++) if (dt->storage[i].kind == 0) ck++;
        sb_appendf(&sb, "%u çerez ve %u depolama kaydı var. %s.",
                   ck, dt->storage_count - ck, dt->tls_protocol);
        break;
    }
    default: break;
    }
    return sb.len;
}

// Formats the left status-bar selection summary for `panel`.
size_t hokka_devtools_status_sel(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    DtStrBuf sb = { out, 0, cap };
    switch (panel) {
    case HOKKA_DT_PANEL_SAYFA:
        if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
            const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];
            sb_appendf(&sb, "Seçili @n%u · <%s>", dn->slot_id, dn->tag);
        } else {
            sb_appendf(&sb, "%u düğüm", dt->dom_count);
        }
        break;
    case HOKKA_DT_PANEL_KONSOL: {
        uint32_t errs = 0;
        for (uint32_t i = 0; i < dt->log_count; i++) if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) errs++;
        sb_appendf(&sb, "%u mesaj · %u hata", dt->log_count, errs);
        break;
    }
    case HOKKA_DT_PANEL_AG:
        if (dt->selected_net_idx >= 0 && (uint32_t)dt->selected_net_idx < dt->net_count) {
            const HokkaDtNetRequest *nr = &dt->net_reqs[dt->selected_net_idx];
            sb_appendf(&sb, "Seçili #r%u · %ld %s", nr->id, nr->status_code, nr->short_name);
        } else {
            sb_appendf(&sb, "%u istek", dt->net_count);
        }
        break;
    case HOKKA_DT_PANEL_KOD:
        if (dt->selected_source_idx >= 0 && (uint32_t)dt->selected_source_idx < dt->source_count) {
            sb_appendf(&sb, "%s · :%s:%u", dt->kod_paused ? "Duraklatıldı" : "Hazır",
                       dt->sources[dt->selected_source_idx].name, dt->selected_source_line);
        } else {
            sb_appendf(&sb, "%u kaynak", dt->source_count);
        }
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        if (dt->frame_count > 0 && dt->selected_frame_pos >= 0) {
            uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - dt->frame_count +
                            (uint32_t)dt->selected_frame_pos) % HOKKA_DT_FRAME_RING_CAP;
            const HokkaDtFrameSample *fs = &dt->frames[idx];
            sb_appendf(&sb, "Kare #%u · %.1f ms", fs->frame_id, fs->total_ms);
        } else {
            sb_appendf(&sb, "0 kare · bütçe 8.3 ms");
        }
        break;
    case HOKKA_DT_PANEL_BELLEK: {
        char tbuf[32], rbuf[32];
        format_bytes(dt->total_mem_bytes, tbuf, sizeof(tbuf));
        format_bytes(dt->total_reclaimable_bytes, rbuf, sizeof(rbuf));
        sb_appendf(&sb, "%s · %s bırakılabilir", tbuf, rbuf);
        break;
    }
    case HOKKA_DT_PANEL_SAHNE:
        if (dt->selected_scene_idx >= 0 && (uint32_t)dt->selected_scene_idx < dt->scene_count) {
            const HokkaDtScenePrim *sp = &dt->scene_prims[dt->selected_scene_idx];
            const char *kn = (sp->kind == 2) ? "metin dizisi" : (sp->kind == 3) ? "görüntü" : "dikdörtgen";
            sb_appendf(&sb, "Seçili @p%u · %s", sp->index, kn);
        } else {
            sb_appendf(&sb, "%u ilkel", dt->scene_count);
        }
        break;
    case HOKKA_DT_PANEL_DENETIM: {
        uint32_t errs = 0;
        for (uint32_t i = 0; i < dt->issue_count; i++) if (dt->issues[i].kind == HOKKA_DT_ISSUE_ERROR) errs++;
        sb_appendf(&sb, "%u sorun · %u hata", dt->issue_count, errs);
        break;
    }
    case HOKKA_DT_PANEL_DEPO:
        sb_appendf(&sb, "%s · %u kayıt", dt->doc_origin[0] ? dt->doc_origin : hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL), dt->storage_count);
        break;
    default: break;
    }
    return sb.len;
}

// Formats the equivalent `hokka inspect ...` CLI command for `panel`.
size_t hokka_devtools_status_cmd(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    const char *target = dt->doc_url[0] ? dt->doc_url : "<url>";
    DtStrBuf sb = { out, 0, cap };
    switch (panel) {
    case HOKKA_DT_PANEL_SAYFA:
        if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count)
            sb_appendf(&sb, "hokka inspect sayfa %s --seç @n%u", target, dt->dom_nodes[dt->selected_dom_idx].slot_id);
        else
            sb_appendf(&sb, "hokka inspect sayfa %s", target);
        break;
    case HOKKA_DT_PANEL_KONSOL:
        sb_appendf(&sb, "hokka inspect konsol %s --düzey hata", target);
        break;
    case HOKKA_DT_PANEL_AG:
        if (dt->selected_net_idx >= 0 && (uint32_t)dt->selected_net_idx < dt->net_count)
            sb_appendf(&sb, "hokka inspect ağ %s --seç #r%u", target, dt->net_reqs[dt->selected_net_idx].id);
        else
            sb_appendf(&sb, "hokka inspect ağ %s", target);
        break;
    case HOKKA_DT_PANEL_KOD:
        sb_appendf(&sb, "hokka inspect kod %s", target);
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        sb_appendf(&sb, "hokka inspect zaman %s", target);
        break;
    case HOKKA_DT_PANEL_BELLEK:
        sb_appendf(&sb, "hokka inspect bellek %s", target);
        break;
    case HOKKA_DT_PANEL_SAHNE:
        if (dt->selected_scene_idx >= 0 && (uint32_t)dt->selected_scene_idx < dt->scene_count)
            sb_appendf(&sb, "hokka inspect sahne %s --seç @p%u", target, dt->scene_prims[dt->selected_scene_idx].index);
        else
            sb_appendf(&sb, "hokka inspect sahne %s", target);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        sb_appendf(&sb, "hokka inspect denetim %s", target);
        break;
    case HOKKA_DT_PANEL_DEPO:
        sb_appendf(&sb, "hokka inspect depo %s", target);
        break;
    default: break;
    }
    return sb.len;
}

// ----------------------------------------------------------------------------
// Plain-text panel formatter (matches devtools.py *_txt layouts)
// ----------------------------------------------------------------------------

// Formats plain-text IR for the Sayfa panel.
static void format_sayfa_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    sb_appendf(sb, "sayfa · sekme %u \"%s\" · %u düğüm\n",
               dt->tab_idx, dt->doc_title[0] ? dt->doc_title : dt->doc_url, dt->dom_count);
    uint32_t limit = dt->dom_count < 60 ? dt->dom_count : 60;
    for (uint32_t i = 0; i < limit; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        char ref[16];
        if (dn->kind == 1) snprintf(ref, sizeof(ref), "@n%u", dn->slot_id);
        else copy_cstr(ref, sizeof(ref), "");
        sb_appendf(sb, "%-6s", ref);
        for (uint16_t d = 0; d < dn->depth && d < 16; d++) sb_appendf(sb, "  ");
        if (dn->kind == 1) {
            sb_appendf(sb, "<%s%s%s%s%s>", dn->tag,
                       dn->id_attr[0] ? "#" : "", dn->id_attr,
                       dn->class_attr[0] ? "." : "", dn->class_attr);
            if (dn->text_preview[0]) sb_appendf(sb, " %.40s", dn->text_preview);
        } else if (dn->kind == 2) {
            sb_appendf(sb, "#text \"%.48s\"", dn->text_preview);
        } else {
            sb_appendf(sb, "%s", dn->tag);
        }
        if (dn->issue_ref[0]) sb_appendf(sb, "  %s", dn->issue_ref);
        if ((int)i == dt->selected_dom_idx) sb_appendf(sb, "  ← seçili");
        sb_appendf(sb, "\n");
    }
    if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];
        sb_appendf(sb, "\nseçili @n%u <%s>\n", dn->slot_id, dn->tag);
        sb_appendf(sb, "  kutu        %.0f × %.0f · konum %.0f, %.0f\n", dn->w, dn->h, dn->x, dn->y);
        if (dn->computed_style[0]) sb_appendf(sb, "  stil        %s\n", dn->computed_style);
        if (dn->a11y_role[0]) {
            sb_appendf(sb, "  erişim      rol %s (seviye %u) · ad \"%s\"",
                       dn->a11y_role, dn->a11y_level, dn->a11y_name);
            if (dn->contrast_ratio > 0.0) {
                sb_appendf(sb, " · kontrast %.1f:1 %s", dn->contrast_ratio,
                           dn->contrast_ratio >= 4.5 ? "yeterli" : "düşük");
            }
            sb_appendf(sb, "\n");
        }
        if (dn->first_scene_idx != UINT32_MAX) {
            sb_appendf(sb, "  sahne       @p%u · %u ilkel\n", dn->first_scene_idx, dn->scene_prim_count);
        }
    }
}

// Formats plain-text IR for the Konsol panel.
static void format_konsol_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    uint32_t errs = 0, warns = 0, infos = 0;
    for (uint32_t i = 0; i < dt->log_count; i++) {
        if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) errs++;
        else if (dt->logs[i].level == HOKKA_DT_LOG_WARN) warns++;
        else infos++;
    }
    sb_appendf(sb, "konsol · sekme %u · %u mesaj (hata %u · uyarı %u · bilgi %u)\n",
               dt->tab_idx, dt->log_count, errs, warns, infos);
    for (uint32_t i = 0; i < dt->log_count; i++) {
        const HokkaDtLogEntry *le = &dt->logs[i];
        if (dt->console_filter == 1 && le->level != HOKKA_DT_LOG_ERROR) continue;
        if (dt->console_filter == 2 && le->level != HOKKA_DT_LOG_WARN) continue;
        if (dt->console_filter == 3 && le->level != HOKKA_DT_LOG_INFO) continue;
        const char *lv = (le->level == HOKKA_DT_LOG_ERROR) ? "hata"
                       : (le->level == HOKKA_DT_LOG_WARN) ? "uyarı" : "bilgi";
        sb_appendf(sb, "%-6s %-52s %3s  %s%s%u\n", lv, le->message, le->issue_ref,
                   le->source, le->line ? ":" : "", le->line);
        if (le->level == HOKKA_DT_LOG_ERROR && le->null_origin_expr[0]) {
            sb_appendf(sb, "         null kaynağı  %s\n", le->null_origin_expr);
            if (le->null_nearest_match[0]) {
                sb_appendf(sb, "         en yakın eşleşme %s\n", le->null_nearest_match);
            }
        }
    }
    for (uint32_t i = 0; i < dt->repl_count; i++) {
        sb_appendf(sb, "\n› %-24s %s", dt->repl[i].expr, dt->repl[i].result);
    }
    if (dt->repl_count > 0) sb_appendf(sb, "\n");
}

// Formats plain-text IR for the Ağ panel.
static void format_ag_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    uint64_t tot_xfer = 0, tot_dec = 0;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        tot_xfer += dt->net_reqs[i].transfer_bytes;
        tot_dec += dt->net_reqs[i].decoded_bytes;
    }
    char xb[32], db[32];
    format_bytes(tot_xfer, xb, sizeof(xb));
    format_bytes(tot_dec, db, sizeof(db));
    sb_appendf(sb, "ağ · sekme %u \"%s\" · %u istek · %s aktarıldı · %s bellekte · yük %.0f ms\n",
               dt->tab_idx, dt->doc_title[0] ? dt->doc_title : dt->doc_origin,
               dt->net_count, xb, db, dt->load_ms);
    sb_appendf(sb, "ref   durum  yöntem  tür     aktarım   bellekte  süre     adres\n");
    for (uint32_t i = 0; i < dt->net_count; i++) {
        const HokkaDtNetRequest *nr = &dt->net_reqs[i];
        char rx[24], rd[24], st[16];
        if (nr->blocked) {
            copy_cstr(st, sizeof(st), "engel");
            copy_cstr(rx, sizeof(rx), "—");
            copy_cstr(rd, sizeof(rd), "—");
        } else {
            snprintf(st, sizeof(st), "%ld", nr->status_code);
            format_bytes(nr->transfer_bytes, rx, sizeof(rx));
            format_bytes(nr->decoded_bytes, rd, sizeof(rd));
        }
        sb_appendf(sb, "#r%-3u %-6s %-7s %-6s %8s %9s %6.0f ms  %s%s%s\n",
                   nr->id, st, nr->method, net_kind_label(nr->kind),
                   rx, rd, nr->total_us / 1000.0, nr->short_name,
                   nr->issue_ref[0] ? "  " : "", nr->issue_ref);
    }
    if (dt->selected_net_idx >= 0 && (uint32_t)dt->selected_net_idx < dt->net_count) {
        const HokkaDtNetRequest *nr = &dt->net_reqs[dt->selected_net_idx];
        sb_appendf(sb, "\nseçili #r%u %s\n", nr->id, nr->url);
        sb_appendf(sb, "  zamanlama    dns %.1f · bağlantı %.1f · tls %.1f · bekleme %.1f · indirme %.1f = %.1f ms\n",
                   nr->dns_us / 1000.0, nr->connect_us / 1000.0, nr->tls_us / 1000.0,
                   nr->ttfb_us / 1000.0, nr->download_us / 1000.0, nr->total_us / 1000.0);
        if (nr->resp_headers[0]) {
            sb_appendf(sb, "  başlıklar    %.140s\n", nr->resp_headers);
        }
    }
}

// Formats plain-text IR for the Kod panel.
static void format_kod_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    sb_appendf(sb, "kod · %s · %u dosya\n",
               dt->kod_paused ? dt->kod_pause_reason : "hazır", dt->source_count);
    if (dt->selected_source_idx >= 0 && (uint32_t)dt->selected_source_idx < dt->source_count) {
        const HokkaDtSourceFile *sf = &dt->sources[dt->selected_source_idx];
        sb_appendf(sb, "dosya :%s (%u satır)\n", sf->name, sf->line_count);
        if (sf->code && sf->code_len > 0) {
            const char *p = sf->code;
            uint32_t line = 1;
            uint32_t start = (dt->selected_source_line > 5) ? dt->selected_source_line - 5 : 1;
            uint32_t stop = start + 24;
            while (*p && line <= stop) {
                const char *nl = strchr(p, '\n');
                size_t lsz = nl ? (size_t)(nl - p) : strlen(p);
                while (lsz > 0 && p[lsz - 1] == '\r') lsz--;
                if (line >= start) {
                    const char *mark = (line == sf->stop_line) ? "▶" : " ";
                    sb_appendf(sb, "%s %4u  %.*s\n", mark, line, (int)(lsz > 120 ? 120 : lsz), p);
                }
                if (!nl) break;
                p = nl + 1;
                line++;
            }
        }
    }
}

// Formats plain-text IR for the Zaman panel.
static void format_zaman_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    sb_appendf(sb, "zaman · %u kare · p50 %.1f ms · p95 %.1f ms · en kötü %.1f ms · bütçe 8.3 ms (120 Hz)\n",
               dt->frame_count, dt->p50_ms, dt->p95_ms, dt->worst_ms);
    sb_appendf(sb, "web vitals  LCP %.2f sn · CLS %.2f · INP %.0f ms\n",
               dt->lcp_ms / 1000.0f, dt->cls, dt->inp_ms);
    if (dt->frame_count > 0 && dt->selected_frame_pos >= 0) {
        uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - dt->frame_count +
                        (uint32_t)dt->selected_frame_pos) % HOKKA_DT_FRAME_RING_CAP;
        const HokkaDtFrameSample *fs = &dt->frames[idx];
        sb_appendf(sb, "\nseçili kare #%u  %.1f ms\n", fs->frame_id, fs->total_ms);
        sb_appendf(sb, "  kaydırma      %.1f ms\n", fs->scroll_ms);
        sb_appendf(sb, "  düzen         %.1f ms\n", fs->layout_ms);
        sb_appendf(sb, "  sahne         %.1f ms\n", fs->scene_ms);
        sb_appendf(sb, "  kare planı    %.1f ms   %u ilkel · %u çizildi · %u atlandı\n",
                   fs->frame_plan_ms, fs->plan_stats.total_items,
                   fs->plan_stats.drawn_items, fs->plan_stats.culled_items);
        sb_appendf(sb, "  cpu raster    %.1f ms   metin %.1f · görüntü %.1f · dikdörtgen %.1f\n",
                   fs->raster_ms, fs->raster_text_ms, fs->raster_image_ms, fs->raster_rect_ms);
        sb_appendf(sb, "  yükleme       %.1f ms\n", fs->upload_ms);
        sb_appendf(sb, "  gpu sun       %.1f ms\n", fs->gpu_present_ms);
    }
}

// Formats plain-text IR for the Bellek panel.
static void format_bellek_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    char tot[32], rec[32];
    format_bytes(dt->total_mem_bytes, tot, sizeof(tot));
    format_bytes(dt->total_reclaimable_bytes, rec, sizeof(rec));
    sb_appendf(sb, "bellek · sekme %u \"%s\" · %s · bırakılabilir %s\n",
               dt->tab_idx, dt->doc_title[0] ? dt->doc_title : dt->doc_origin, tot, rec);
    sb_appendf(sb, "ref  ne                     boyut     bırakılabilir  neden tutuluyor\n");
    for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
        const HokkaDtMemoryItem *m = &dt->ledger[i];
        char sz[24], rb[24];
        format_bytes(m->bytes, sz, sizeof(sz));
        if (m->reclaimable_bytes > 0) format_bytes(m->reclaimable_bytes, rb, sizeof(rb));
        else copy_cstr(rb, sizeof(rb), "—");
        sb_appendf(sb, "%-4s %-22s %8s %13s  %s\n", m->ref, m->name, sz, rb, m->reason);
    }
    sb_appendf(sb, "toplam bırakılabilir %s\n", rec);
    if (!dt->v8_heap.valid || dt->v8_heap.total_heap_bytes == 0) {
        sb_appendf(sb, "js yığını   JS kapalı veya betik çalışmadı (V8 yığını 0 B)\n");
    } else {
        char vu[32], vt[32], vl[32];
        format_bytes(dt->v8_heap.used_heap_bytes, vu, sizeof(vu));
        format_bytes(dt->v8_heap.total_heap_bytes, vt, sizeof(vt));
        format_bytes(dt->v8_heap.heap_limit_bytes, vl, sizeof(vl));
        sb_appendf(sb, "js yığını   kullanılan %s · ayrılan %s · sınır %s\n", vu, vt, vl);
    }
}

// Formats plain-text IR for the Sahne panel.
static void format_sahne_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    sb_appendf(sb, "sahne · sekme %u · %u ilkel · %u görünür, %u atlandı\n",
               dt->tab_idx, dt->scene_count, dt->scene_visible_count, dt->scene_culled_count);
    sb_appendf(sb, "metin dizisi %u · dikdörtgen %u · kenarlık %u · kırpma %u · görüntü %u\n",
               dt->scene_text_count, dt->scene_rect_count, dt->scene_border_count,
               dt->scene_clip_count, dt->scene_image_count);
    if (dt->selected_scene_idx >= 0 && (uint32_t)dt->selected_scene_idx < dt->scene_count) {
        const HokkaDtScenePrim *sp = &dt->scene_prims[dt->selected_scene_idx];
        const char *kn = (sp->kind == 2) ? "metin dizisi" : (sp->kind == 3) ? "görüntü" : "dikdörtgen";
        sb_appendf(sb, "\nseçili @p%u %s \"%s\"  ← @n%u\n",
                   sp->index, kn, sp->text_preview, sp->dom_slot);
        sb_appendf(sb, "  sınır      %.0f, %.0f · %.0f × %.0f\n", sp->x, sp->y, sp->w, sp->h);
        if (sp->font_family[0]) sb_appendf(sb, "  font       %s %.1fpx\n", sp->font_family, sp->font_size);
        sb_appendf(sb, "  renk       #%06X\n", sp->color_argb & 0xFFFFFFu);
    }
}

// Formats plain-text IR for the Denetim panel.
static void format_denetim_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    uint32_t err = 0, warn = 0, sug = 0;
    for (uint32_t i = 0; i < dt->issue_count; i++) {
        if (dt->issues[i].kind == HOKKA_DT_ISSUE_ERROR) err++;
        else if (dt->issues[i].kind == HOKKA_DT_ISSUE_WARN) warn++;
        else sug++;
    }
    sb_appendf(sb, "denetim · sekme %u · hata %u · uyarı %u · öneri %u\n",
               dt->tab_idx, err, warn, sug);
    for (uint32_t i = 0; i < dt->issue_count; i++) {
        const HokkaDtIssue *iss = &dt->issues[i];
        const char *lv = (iss->kind == HOKKA_DT_ISSUE_ERROR) ? "hata"
                       : (iss->kind == HOKKA_DT_ISSUE_WARN) ? "uyarı"
                       : (iss->kind == HOKKA_DT_ISSUE_MEMORY) ? "bellek" : "erişim";
        sb_appendf(sb, "%-4s %-7s %-40s %s\n", iss->ref, lv, iss->title, iss->source_ref);
        sb_appendf(sb, "             %s\n", iss->detail);
    }
    sb_appendf(sb, "bağlantı     %s · sertifika %s · karışık içerik %s\n",
               dt->tls_protocol, dt->tls_cert_valid ? "geçerli" : "yok",
               dt->mixed_content ? "var" : "yok");
}

// Formats plain-text IR for the Depo panel.
static void format_depo_txt(const HokkaDevTools *dt, DtStrBuf *sb) {
    uint32_t ck = 0, ls = 0, ss = 0;
    for (uint32_t i = 0; i < dt->storage_count; i++) {
        if (dt->storage[i].kind == 0) ck++;
        else if (dt->storage[i].kind == 1) ls++;
        else ss++;
    }
    sb_appendf(sb, "depo · %s\n", dt->doc_origin[0] ? dt->doc_origin : hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL));
    sb_appendf(sb, "çerezler %u · %s %u · oturum deposu %u · bağlantı %s\n\n",
               ck, hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_STORAGE), ls, ss, dt->tls_protocol);
    sb_appendf(sb, "ad                 değer         alan                süre     bayraklar\n");
    for (uint32_t i = 0; i < dt->storage_count; i++) {
        const HokkaDtStorageItem *it = &dt->storage[i];
        sb_appendf(sb, "%-18s %-13s %-19s %-8s %s\n",
                   it->key, it->value, it->domain, it->expires, it->flags);
    }
}

// Formats the plain-text Metin representation for `panel` into `out`.
size_t hokka_devtools_format_panel_text(const HokkaDevTools *dt, HokkaDevToolsPanel panel,
                                        char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    out[0] = '\0';
    DtStrBuf sb = { out, 0, cap };
    switch (panel) {
    case HOKKA_DT_PANEL_SAYFA:   format_sayfa_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_KONSOL:  format_konsol_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_AG:      format_ag_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_KOD:     format_kod_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_ZAMAN:   format_zaman_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_BELLEK:  format_bellek_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_SAHNE:   format_sahne_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_DENETIM: format_denetim_txt(dt, &sb); break;
    case HOKKA_DT_PANEL_DEPO:    format_depo_txt(dt, &sb); break;
    default: break;
    }
    return sb.len;
}

// Formats the "Ajan için kopyala" bundle (command, next hint, and panel text).
size_t hokka_devtools_format_agent_bundle(const HokkaDevTools *dt, HokkaDevToolsPanel panel,
                                          char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    DtStrBuf sb = { out, 0, cap };
    char hint[256], cmd[256];
    hokka_devtools_next_hint(dt, panel, hint, sizeof(hint));
    hokka_devtools_status_cmd(dt, panel, cmd, sizeof(cmd));
    sb_appendf(&sb, "# %s\n# komut: %s\n# şimdi: %s\n\n",
               hokka_devtools_panel_name(panel), cmd, hint);
    size_t rem = (sb.len < cap) ? (cap - sb.len) : 0;
    if (rem > 1) {
        size_t n = hokka_devtools_format_panel_text(dt, panel, out + sb.len, rem);
        sb.len += n;
    }
    return sb.len;
}

// Formats structured JSON output for `hokka inspect ... --json`.
size_t hokka_devtools_format_panel_json(const HokkaDevTools *dt, HokkaDevToolsPanel panel,
                                        char *out, size_t cap) {
    if (!dt || !out || cap == 0) return 0;
    DtStrBuf sb = { out, 0, cap };
    char hint[256], cmd[256], sel[128];
    hokka_devtools_next_hint(dt, panel, hint, sizeof(hint));
    hokka_devtools_status_cmd(dt, panel, cmd, sizeof(cmd));
    hokka_devtools_status_sel(dt, panel, sel, sizeof(sel));

    sb_appendf(&sb, "{\n  \"panel\": ");
    sb_append_json_esc(&sb, hokka_devtools_panel_id(panel));
    sb_appendf(&sb, ",\n  \"doc_url\": ");
    sb_append_json_esc(&sb, dt->doc_url);
    sb_appendf(&sb, ",\n  \"status\": ");
    sb_append_json_esc(&sb, sel);
    sb_appendf(&sb, ",\n  \"command\": ");
    sb_append_json_esc(&sb, cmd);
    sb_appendf(&sb, ",\n  \"next\": ");
    sb_append_json_esc(&sb, hint);
    sb_appendf(&sb, ",\n  \"counts\": {\"dom\": %u, \"logs\": %u, \"net\": %u, \"sources\": %u, "
                    "\"frames\": %u, \"scene\": %u, \"issues\": %u, \"storage\": %u, "
                    "\"mem_bytes\": %llu, \"reclaimable_bytes\": %llu}",
               dt->dom_count, dt->log_count, dt->net_count, dt->source_count,
               dt->frame_count, dt->scene_count, dt->issue_count, dt->storage_count,
               (unsigned long long)dt->total_mem_bytes,
               (unsigned long long)dt->total_reclaimable_bytes);

    if (panel == HOKKA_DT_PANEL_DENETIM) {
        sb_appendf(&sb, ",\n  \"issues\": [");
        for (uint32_t i = 0; i < dt->issue_count; i++) {
            const HokkaDtIssue *iss = &dt->issues[i];
            sb_appendf(&sb, "%s{\"ref\": ", i ? ", " : "");
            sb_append_json_esc(&sb, iss->ref);
            sb_appendf(&sb, ", \"title\": ");
            sb_append_json_esc(&sb, iss->title);
            sb_appendf(&sb, ", \"source\": ");
            sb_append_json_esc(&sb, iss->source_ref);
            sb_appendf(&sb, ", \"detail\": ");
            sb_append_json_esc(&sb, iss->detail);
            sb_appendf(&sb, "}");
        }
        sb_appendf(&sb, "]");
    } else if (panel == HOKKA_DT_PANEL_AG) {
        sb_appendf(&sb, ",\n  \"requests\": [");
        for (uint32_t i = 0; i < dt->net_count; i++) {
            const HokkaDtNetRequest *nr = &dt->net_reqs[i];
            sb_appendf(&sb, "%s{\"id\": %u, \"status\": %ld, \"method\": ", i ? ", " : "", nr->id, nr->status_code);
            sb_append_json_esc(&sb, nr->method);
            sb_appendf(&sb, ", \"url\": ");
            sb_append_json_esc(&sb, nr->url);
            sb_appendf(&sb, ", \"transfer_bytes\": %zu, \"decoded_bytes\": %zu, \"total_ms\": %.2f, \"blocked\": %s}",
                       nr->transfer_bytes, nr->decoded_bytes, nr->total_us / 1000.0,
                       nr->blocked ? "true" : "false");
        }
        sb_appendf(&sb, "]");
    } else if (panel == HOKKA_DT_PANEL_BELLEK) {
        sb_appendf(&sb, ",\n  \"ledger\": [");
        for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
            const HokkaDtMemoryItem *m = &dt->ledger[i];
            sb_appendf(&sb, "%s{\"ref\": ", i ? ", " : "");
            sb_append_json_esc(&sb, m->ref);
            sb_appendf(&sb, ", \"name\": ");
            sb_append_json_esc(&sb, m->name);
            sb_appendf(&sb, ", \"bytes\": %llu, \"reclaimable_bytes\": %llu}",
                       (unsigned long long)m->bytes, (unsigned long long)m->reclaimable_bytes);
        }
        sb_appendf(&sb, "]");
    }

    char txt[8192];
    hokka_devtools_format_panel_text(dt, panel, txt, sizeof(txt));
    sb_appendf(&sb, ",\n  \"text\": ");
    sb_append_json_esc(&sb, txt);
    sb_appendf(&sb, "\n}\n");
    return sb.len;
}

// ----------------------------------------------------------------------------
// Element inspection: node <-> painted box <-> source position
// ----------------------------------------------------------------------------

int hokka_devtools_node_box(const HokkaDevTools *dt, int idx, float box[4]) {
    if (!dt || idx < 0 || (uint32_t)idx >= dt->dom_count) return 0;
    uint32_t end = (uint32_t)idx + 1, max_slot = dt->dom_nodes[idx].slot_id;
    for (; end < dt->dom_count && dt->dom_nodes[end].depth > dt->dom_nodes[idx].depth; end++)
        if (dt->dom_nodes[end].slot_id > max_slot) max_slot = dt->dom_nodes[end].slot_id;
    if (max_slot > (1u << 24)) return 0;
    uint8_t *in = (uint8_t *)calloc((size_t)max_slot + 1, 1);   // slot is in the subtree
    if (!in) return 0;
    for (uint32_t i = (uint32_t)idx; i < end; i++)
        if (dt->dom_nodes[i].slot_id) in[dt->dom_nodes[i].slot_id] = 1;

    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int found = 0;
    uint32_t n = hokka_scene_count();
    for (uint32_t i = 0; i < n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == SCENE_GROUP_BEGIN || it.kind_g == SCENE_GROUP_END) continue;
        if (it.dom_slot_g > max_slot || !in[it.dom_slot_g] || it.w_g <= 0.0f || it.h_g <= 0.0f) continue;
        if (!found || it.x_g < x0) x0 = it.x_g;
        if (!found || it.y_g < y0) y0 = it.y_g;
        if (!found || it.x_g + it.w_g > x1) x1 = it.x_g + it.w_g;
        if (!found || it.y_g + it.h_g > y1) y1 = it.y_g + it.h_g;
        found = 1;
    }
    free(in);
    if (found && box) { box[0] = x0; box[1] = y0; box[2] = x1 - x0; box[3] = y1 - y0; }
    return found;
}

int hokka_devtools_node_at(const HokkaDevTools *dt, float x, float y) {
    if (!dt) return -1;
    for (uint32_t i = hokka_scene_count(); i-- > 0;) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == SCENE_GROUP_BEGIN || it.kind_g == SCENE_GROUP_END || !it.dom_slot_g) continue;
        if (x < it.x_g || y < it.y_g || x >= it.x_g + it.w_g || y >= it.y_g + it.h_g) continue;
        if (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f &&
            (x < it.clip_x_g || y < it.clip_y_g || x >= it.clip_x_g + it.clip_w_g ||
             y >= it.clip_y_g + it.clip_h_g)) continue;
        for (uint32_t d = 0; d < dt->dom_count; d++) {
            if (dt->dom_nodes[d].slot_id != it.dom_slot_g) continue;
            return dt->dom_nodes[d].kind == 2 ? dt->dom_nodes[d].parent_idx : (int)d;
        }
    }
    return -1;
}

// One start tag seen while scanning the source.
typedef struct {
    char     name[24];
    char     id[64];
    uint32_t nth;        // how many same-named start tags came before it
} DtSrcTag;

// The dom_nodes index a source tag stands for: by id, else by position among
// same-named elements.
// SKIP: elements that scripts insert before it shift the position.
static int node_for_tag(const HokkaDevTools *dt, const DtSrcTag *t) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind != 1 || strcmp(dn->tag, t->name) != 0) continue;
        if (t->id[0] ? strcmp(dn->id_attr, t->id) == 0 : seen++ == t->nth) return (int)i;
    }
    return -1;
}

// Position of `needle` (ASCII, lower case) at or after p, ignoring case; len if none.
static size_t src_find(const char *s, size_t len, size_t p, const char *needle) {
    size_t n = strlen(needle);
    for (; p + n <= len; p++) {
        size_t k = 0;
        while (k < n && (char)tolower((unsigned char)s[p + k]) == needle[k]) k++;
        if (k == n) return p;
    }
    return len;
}

// One walk over the source. With want < 0 it returns the element written at
// `off`; with want >= 0 it fills `r` with that element's offsets and returns 0
// (-1 if the source has no such element).
static int src_scan(const HokkaDevTools *dt, const char *html, size_t len, size_t off, int want,
                    HokkaDtSrcRange *r) {
    int open_depth = -1;                 // stack depth of the wanted element, once seen
    enum { DEPTH = 96, NAMES = 64 };
    DtSrcTag stack[DEPTH];
    struct { char name[24]; uint32_t count; } seen[NAMES];
    int depth = 0, names = 0;
    size_t p = 0;
    while (p < len) {
        if (html[p] != '<') {
            if (want < 0 && p >= off) break;
            p++;
            continue;
        }
        if (want < 0 && p > off) break;
        if (p + 4 <= len && memcmp(html + p, "<!--", 4) == 0) {
            p = src_find(html, len, p + 4, "-->") + 3;
            continue;
        }
        int closing = p + 1 < len && html[p + 1] == '/';
        size_t q = p + 1 + (size_t)closing;
        DtSrcTag t;
        memset(&t, 0, sizeof(t));
        size_t n = 0;
        while (q < len && (isalnum((unsigned char)html[q]) || html[q] == '-')) {
            if (n + 1 < sizeof(t.name)) t.name[n++] = (char)tolower((unsigned char)html[q]);
            q++;
        }
        // Walk to the closing '>', noting an id="…" on the way.
        char quote = 0;
        while (q < len && (quote || html[q] != '>')) {
            if (quote) {
                if (html[q] == quote) quote = 0;
            } else if (html[q] == '"' || html[q] == '\'') {
                quote = html[q];
            } else if (isspace((unsigned char)html[q]) && q + 4 < len && tolower((unsigned char)html[q + 1]) == 'i' &&
                       tolower((unsigned char)html[q + 2]) == 'd' && html[q + 3] == '=') {
                size_t v = q + 4, k = 0;
                char end = (html[v] == '"' || html[v] == '\'') ? html[v++] : ' ';
                while (v < len && html[v] != end && html[v] != '>' && k + 1 < sizeof(t.id)) t.id[k++] = html[v++];
            }
            q++;
        }
        size_t next = q < len ? q + 1 : len;
        if (!n) { p = next; continue; }                       // doctype and other non-tags

        if (closing) {
            int k = depth - 1;
            while (k >= 0 && strcmp(stack[k].name, t.name) != 0) k--;
            if (want < 0 && off < next) return k >= 0 ? node_for_tag(dt, &stack[k]) : -1;
            if (open_depth >= 0 && k >= 0 && k <= open_depth) {   // it (or an ancestor) closes here
                r->close_start = p;
                r->end = k == open_depth ? next : p;
                return 0;
            }
            if (k >= 0) depth = k;
            p = next;
            continue;
        }
        int s = 0;
        while (s < names && strcmp(seen[s].name, t.name) != 0) s++;
        if (s == names && names < NAMES) { copy_cstr(seen[names].name, sizeof(seen[0].name), t.name); seen[names++].count = 0; }
        if (s < names) t.nth = seen[s].count++;
        if (want < 0 && off < next) return node_for_tag(dt, &t);

        static const char *const voids[] = { "area", "base", "br", "col", "embed", "hr", "img", "input",
                                             "link", "meta", "source", "track", "wbr" };
        int is_void = q > p && html[q - 1] == '/';
        for (size_t v = 0; v < sizeof(voids) / sizeof(voids[0]); v++) is_void |= strcmp(t.name, voids[v]) == 0;
        if (want >= 0 && open_depth < 0 && node_for_tag(dt, &t) == want) {
            r->start = p;
            r->open_end = r->close_start = r->end = next;
            if (is_void) return 0;
            open_depth = depth;
            r->close_start = r->end = len;
        }
        if (!is_void && depth < DEPTH) stack[depth++] = t;
        // Raw text: '<' inside these is not a tag.
        if (strcmp(t.name, "script") == 0 || strcmp(t.name, "style") == 0 ||
            strcmp(t.name, "textarea") == 0 || strcmp(t.name, "title") == 0) {
            char close[32];
            snprintf(close, sizeof(close), "</%s", t.name);
            size_t e = src_find(html, len, next, close);
            if (want < 0 && off >= next && off < e) return node_for_tag(dt, &t);
            next = e;
        }
        p = next;
    }
    if (want >= 0) return open_depth >= 0 ? 0 : -1;
    return depth > 0 ? node_for_tag(dt, &stack[depth - 1]) : -1;
}

int hokka_devtools_node_for_source(const HokkaDevTools *dt, const char *html, size_t len, size_t off) {
    if (!dt || !html || off >= len) return -1;
    return src_scan(dt, html, len, off, -1, NULL);
}

int hokka_devtools_doc_source(const HokkaDevTools *dt) {
    for (uint32_t i = 0; dt && i < dt->source_count; i++)
        if (dt->sources[i].is_html && !dt->sources[i].is_inline) return (int)i;
    return -1;
}

int hokka_devtools_source_range(const HokkaDevTools *dt, const char *html, size_t len, int idx,
                                HokkaDtSrcRange *out) {
    if (!dt || !html || !out || idx < 0 || (uint32_t)idx >= dt->dom_count || dt->dom_nodes[idx].kind != 1) return 0;
    if (src_scan(dt, html, len, 0, idx, out) != 0) return 0;
    // A script-built page can shift positions: refuse a tag whose class differs.
    const char *cls = dt->dom_nodes[idx].class_attr;
    if (cls[0] && strlen(cls) + 1 < sizeof(dt->dom_nodes[idx].class_attr)) {
        size_t n = strlen(cls), p = out->start;
        while (p + n <= out->open_end && memcmp(html + p, cls, n) != 0) p++;
        if (p + n > out->open_end) return 0;
    }
    return 1;
}

// Replaces [a, b) of `eb` with `text`, escaping "<" when asked.
static int splice_source(HokkaDtEditBuf *eb, size_t a, size_t b, const char *text, int escape) {
    size_t n = strlen(text), o = 0;
    char *tmp = (char *)malloc(n * 5 + 1);
    if (!tmp) return 0;
    for (size_t i = 0; i < n; i++) {
        const char *esc = escape && text[i] == '<' ? "&lt;" : NULL;     // entities the user wrote stay
        if (esc) { memcpy(tmp + o, esc, strlen(esc)); o += strlen(esc); }
        else tmp[o++] = text[i];
    }
    int ok = hokka_devtools_edit_replace(eb, a, b - a, tmp, o);
    free(tmp);
    return ok;
}

int hokka_devtools_element_edit(HokkaDevTools *dt, int idx, int op, const char *text) {
    if (!dt || idx < 0 || (uint32_t)idx >= dt->dom_count) return 0;
    if (dt->dom_nodes[idx].kind == 2) idx = dt->dom_nodes[idx].parent_idx;      // text: its element
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, hokka_devtools_doc_source(dt));
    HokkaDtSrcRange r;
    const char *why = NULL;
    if (!eb) why = "Sayfa kaynağı düzenlenemiyor";
    else if (eb->dirty) why = "Önce Ctrl+S: kaynakta kaydedilmemiş değişiklik var";
    else if (!hokka_devtools_source_range(dt, eb->text, eb->len, idx, &r))
        why = "Bu öğe HTML kaynağında yok (betikle eklenmiş olabilir)";
    else if (op == HOKKA_DT_ELEM_SET_TEXT && memchr(eb->text + r.open_end, '<', r.close_start - r.open_end))
        why = "İçinde başka öğeler var: HTML olarak düzenle";
    else if (op == HOKKA_DT_ELEM_ADD_CHILD && r.close_start == r.end)
        why = "Bu öğe içerik alamaz";
    else if (op == HOKKA_DT_ELEM_SET_TAG && (!text || text[0] != '<' || text[strlen(text) - 1] != '>'))
        why = "Etiket <ad …> biçiminde olmalı";
    if (why) {
        copy_cstr(dt->edit_status, sizeof(dt->edit_status), why);
        return 0;
    }
    switch (op) {
    case HOKKA_DT_ELEM_SET_TAG: {
        // Renaming the element renames its closing tag too (end first: offsets stay valid).
        char name[32] = "";
        for (size_t i = 1, n = 0; text[i] && (isalnum((unsigned char)text[i]) || text[i] == '-') && n + 1 < sizeof(name); i++)
            name[n++] = text[i];
        if (!name[0]) return 0;
        if (r.end > r.close_start) {
            char close[40];
            snprintf(close, sizeof(close), "</%s>", name);
            if (!splice_source(eb, r.close_start, r.end, close, 0)) return 0;
        }
        return splice_source(eb, r.start, r.open_end, text, 0);
    }
    case HOKKA_DT_ELEM_SET_TEXT:
        if (r.close_start == r.end) return 0;
        return splice_source(eb, r.open_end, r.close_start, text ? text : "", 1);
    case HOKKA_DT_ELEM_DELETE:
        return splice_source(eb, r.start, r.end, "", 0);
    case HOKKA_DT_ELEM_DUPLICATE: {
        char *copy = dup_n(eb->text + r.start, r.end - r.start);
        int ok = copy && splice_source(eb, r.end, r.end, copy, 0);
        free(copy);
        return ok;
    }
    case HOKKA_DT_ELEM_ADD_CHILD:
        return splice_source(eb, r.close_start, r.close_start, text ? text : "", 0);
    case HOKKA_DT_ELEM_INSERT_AFTER:
        return splice_source(eb, r.end, r.end, text ? text : "", 0);
    default:
        return 0;
    }
}

void hokka_devtools_set_clip(HokkaDevTools *dt, const char *text, size_t len) {
    if (!dt) return;
    free(dt->clip);
    dt->clip = (text && len) ? dup_n(text, len) : NULL;
    dt->clip_len = dt->clip ? len : 0;
}

// Asset kind from the URL's extension, or -1.
static int asset_kind_of(const char *url) {
    static const char *const ext[HOKKA_DT_ASSET_KINDS] = {
        " png jpg jpeg gif webp svg bmp ico avif ", " mp4 webm ogg mp3 wav m4a mov flac ", " woff woff2 ttf otf " };
    size_t n = strcspn(url, "?#"), d = n;
    while (d > 0 && url[d - 1] != '.' && url[d - 1] != '/') d--;
    if (!d || url[d - 1] != '.' || n - d > 6 || n == d) return -1;
    char want[10] = " ";
    size_t w = 1;
    for (size_t i = d; i < n; i++) want[w++] = (char)tolower((unsigned char)url[i]);
    want[w++] = ' ';
    want[w] = '\0';
    for (int k = 0; k < HOKKA_DT_ASSET_KINDS; k++) if (strstr(ext[k], want)) return k;
    return -1;
}

// Adds one asset unless that URL is already listed.
static void add_asset(HokkaDevTools *dt, int kind, const char *url, size_t len, int dom_idx, int source_idx,
                      uint32_t line) {
    if (kind < 0 || !len || len >= sizeof(dt->assets[0].url) || dt->asset_count >= HOKKA_DT_ASSET_CAP) return;
    if (len >= 5 && memcmp(url, "data:", 5) == 0) return;           // no file behind it
    for (uint32_t i = 0; i < dt->asset_count; i++)
        if (strlen(dt->assets[i].url) == len && memcmp(dt->assets[i].url, url, len) == 0) return;
    HokkaDtAsset *a = &dt->assets[dt->asset_count++];
    memset(a, 0, sizeof(*a));
    a->kind = (uint8_t)kind;
    memcpy(a->url, url, len);
    a->dom_idx = dom_idx;
    a->source_idx = source_idx;
    a->line = line;
}

void hokka_devtools_collect_assets(HokkaDevTools *dt) {
    if (!dt) return;
    dt->asset_count = 0;
    // 1. Elements that load a file.
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind != 1 || !dn->handle) continue;
        int is_img = strcmp(dn->tag, "img") == 0, is_link = strcmp(dn->tag, "link") == 0;
        int is_media = strcmp(dn->tag, "video") == 0 || strcmp(dn->tag, "audio") == 0 || strcmp(dn->tag, "source") == 0;
        if (!is_img && !is_link && !is_media) continue;
        uint32_t ac = (uint32_t)hokka_dom_node_info(dn->handle, 6);
        for (uint32_t k = 0; k < ac && k < 32; k++) {
            int64_t nlen = 0, vlen = 0;
            const uint8_t *an = hokka_dom_attr_at(0, dn->handle, k, &nlen);
            char name[16] = "";
            if (an && nlen > 0 && nlen < (int64_t)sizeof(name)) memcpy(name, an, (size_t)nlen);
            int poster = strcmp(name, "poster") == 0;
            if (strcmp(name, is_link ? "href" : "src") != 0 && !poster) continue;
            const uint8_t *av = hokka_dom_attr_at(1, dn->handle, k, &vlen);
            char url[256];
            if (!av || vlen <= 0 || vlen >= (int64_t)sizeof(url)) continue;
            memcpy(url, av, (size_t)vlen);
            url[vlen] = '\0';
            int kind = asset_kind_of(url);
            if (is_img || poster) kind = HOKKA_DT_ASSET_IMAGE;
            else if (is_media && kind != HOKKA_DT_ASSET_IMAGE) kind = HOKKA_DT_ASSET_MEDIA;
            add_asset(dt, kind, url, (size_t)vlen, (int)i, -1, 0);
        }
    }
    // 2. url(…) in stylesheets: background pictures and fonts.
    for (uint32_t s = 0; s < dt->source_count; s++) {
        const HokkaDtSourceFile *sf = &dt->sources[s];
        if (!sf->is_css || !sf->code) continue;
        uint32_t line = 1;
        for (size_t p = 0; p + 4 <= sf->code_len; p++) {
            if (sf->code[p] == '\n') line++;
            if (memcmp(sf->code + p, "url(", 4) != 0) continue;
            size_t a = p + 4;
            while (a < sf->code_len && (sf->code[a] == ' ' || sf->code[a] == '"' || sf->code[a] == '\'')) a++;
            size_t b = a;
            while (b < sf->code_len && sf->code[b] != ')' && sf->code[b] != '"' && sf->code[b] != '\'') b++;
            char url[256];
            if (b - a == 0 || b - a >= sizeof(url)) continue;
            memcpy(url, sf->code + a, b - a);
            url[b - a] = '\0';
            add_asset(dt, asset_kind_of(url), url, b - a, -1, (int)s, line);
        }
    }
}
