// ============================================================================
// src/developer_tools/core.h — Portable DevTools data model, live collector & text IR
// ============================================================================
//
// WHY
//   Provides a single OS-independent C11 DevTools core shared across Windows,
//   macOS, Linux, and the headless `hokka inspect` CLI. Both the native UI
//   renderer (host/devtools_ui.c) and AI/CLI consumers read the exact same
//   data, persistent IDs (@n, #r, :file:line, &m, !s, @p), and plain-text IR.
//
// WHAT
//   - All 9 panels in 3 groups: Gözlem (Sayfa, Konsol, Ağ, Kod), Performans
//     (Zaman, Bellek, Sahne), Sorunlar (Denetim, Depo).
//   - Live collectors over Goose exports (DOM, Scene IR, Semantic IR, Ledger),
//     HokkaNetObserverFn events, HokkaFramePlanStats, and V8 JSON ingest.
//   - HokkaDevToolsOrtam environment overrides (device, throttle, CPU, scheme).
//   - Kod edit buffers, external resources and apply (save or override).
//   - Element editing on the HTML source, and the page's pictures/media/fonts.
//   - Plain-text, JSON, and agent-bundle formatters + "Sıradaki" next-action hints.
//
// WHERE
//   host/devtools_ui.c, cli/hokka_cli.c, windows/, macos/ ──calls──▶ devtools_core.c
//   host/net_broker.c ──notifies──▶ hokka_devtools_record_net_event (leaf C [M:Y8])
//
// INVARIANTS
//   - Pure C11, ZERO OS headers (<windows.h>, <Cocoa/Cocoa.h>, <unistd.h> forbidden).
//   - Zero link dependency on host/v8-host; V8 state enters via ingest setters.
//   - Never invokes Goose from a network or UI callback [M:Y8].
//   - Denetim lists actionable issues without vanity scores.
//
// MONOGRAPH   [M:Y8] [M:I1] [M:I3] [M:I6] [M:I9] [M:HOKKA_LEDGER] [M:0.5.2§10b] [M:0.5.2§10d]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "services/networking/broker.h"
#include "render/rasterization/cpu/scene_painter.h"

#ifdef __cplusplus
extern "C" {
#endif

// 9 DevTools panels grouped into 3 categories matching DevTools.dc.html.
typedef enum {
    HOKKA_DT_PANEL_SAYFA   = 0, // Gözlem: Elements, Styles, Layout, Accessibility
    HOKKA_DT_PANEL_KONSOL  = 1, // Gözlem: Console + null origin + REPL
    HOKKA_DT_PANEL_AG      = 2, // Gözlem: Network + waterfall + decoded bytes
    HOKKA_DT_PANEL_KOD     = 3, // Gözlem: Sources + Debugger + Scope
    HOKKA_DT_PANEL_ZAMAN   = 4, // Performans: Frame budget (8.3ms) + flame + Web Vitals
    HOKKA_DT_PANEL_BELLEK  = 5, // Performans: Hokka ledger (&m1..&m8) + V8 heap
    HOKKA_DT_PANEL_SAHNE   = 6, // Performans: Scene IR primitives (@p) + frame plan
    HOKKA_DT_PANEL_DENETIM = 7, // Sorunlar: Actionable issues (!s) + TLS summary
    HOKKA_DT_PANEL_DEPO    = 8, // Sorunlar: Cookies, localStorage, sessionStorage
    HOKKA_DT_PANEL_COUNT   = 9
} HokkaDevToolsPanel;

typedef enum {
    HOKKA_DT_GROUP_GOZLEM     = 0,
    HOKKA_DT_GROUP_PERFORMANS = 1,
    HOKKA_DT_GROUP_SORUNLAR   = 2
} HokkaDevToolsGroup;

typedef enum {
    HOKKA_DT_LOG_INFO  = 0,
    HOKKA_DT_LOG_WARN  = 1,
    HOKKA_DT_LOG_ERROR = 2
} HokkaDevToolsLogLevel;

typedef enum {
    HOKKA_DT_ISSUE_ERROR  = 0,
    HOKKA_DT_ISSUE_WARN   = 1,
    HOKKA_DT_ISSUE_MEMORY = 2,
    HOKKA_DT_ISSUE_ACCESS = 3
} HokkaDevToolsIssueKind;

typedef enum {
    HOKKA_DT_NET_DOC   = 0,
    HOKKA_DT_NET_CSS   = 1,
    HOKKA_DT_NET_JS    = 2,
    HOKKA_DT_NET_IMG   = 3,
    HOKKA_DT_NET_FONT  = 4,
    HOKKA_DT_NET_PING  = 5,
    HOKKA_DT_NET_OTHER = 6
} HokkaDevToolsNetKind;

typedef enum {
    HOKKA_DT_DEV_DESKTOP = 0,
    HOKKA_DT_DEV_MOBILE  = 1,
    HOKKA_DT_DEV_TABLET  = 2
} HokkaDevToolsDevicePreset;

typedef enum {
    HOKKA_DT_NET_UNLIMITED = 0,
    HOKKA_DT_NET_FAST_4G   = 1,
    HOKKA_DT_NET_SLOW_3G   = 2,
    HOKKA_DT_NET_OFFLINE   = 3
} HokkaDevToolsNetProfile;

typedef enum {
    HOKKA_DT_SCHEME_LIGHT  = 0,
    HOKKA_DT_SCHEME_DARK   = 1,
    HOKKA_DT_SCHEME_SYSTEM = 2
} HokkaDevToolsColorScheme;

enum {
    HOKKA_DT_FRAME_RING_CAP = 72,
    HOKKA_DT_LEDGER_COUNT   = 8,
    HOKKA_DT_REPL_CAP       = 32,
    HOKKA_DT_EDIT_CAP       = 8,     // open edit buffers (dirty ones are kept)
    HOKKA_DT_UNDO_CAP       = 512,   // undo records per buffer
    HOKKA_DT_RESOURCE_CAP   = 32,    // external files kept for Kod
    HOKKA_DT_OVERRIDE_CAP   = 16     // URLs served from edits
};

// Sayfa DOM node record (@n<slot_id>).
typedef struct {
    uint32_t slot_id;
    uint32_t style_idx;
    int32_t  parent_idx;
    uint16_t depth;
    uint8_t  kind;     // 0=document, 1=element, 2=text
    uint8_t  has_alt;
    uint64_t handle;
    char     tag[32];
    char     id_attr[64];
    char     class_attr[96];
    char     attr_summary[128];
    char     text_preview[128];
    char     issue_ref[16];
    float    x, y, w, h;
    uint32_t first_scene_idx;
    uint32_t scene_prim_count;
    char     a11y_role[32];
    uint8_t  a11y_level;
    char     a11y_name[128];
    char     a11y_href[192];
    char     computed_style[256];
    char     font_family[64];
    float    font_size;
    uint16_t font_weight;
    uint32_t color_argb;
    uint32_t bg_argb;
    double   contrast_ratio;
} HokkaDtDomNode;

// Konsol log or exception entry.
typedef struct {
    uint32_t              id;
    HokkaDevToolsLogLevel level;
    char                  message[512];
    char                  source[160];
    uint32_t              line;
    uint32_t              col;
    char                  issue_ref[16];
    char                  node_ref[16];
    char                  null_origin_expr[256];
    char                  null_nearest_match[128];
    char                  stack[512];
} HokkaDtLogEntry;

// Konsol REPL evaluation history row.
typedef struct {
    char expr[256];
    char result[512];
    int  is_error;
} HokkaDtReplEntry;

// Ağ network request record (#r<id>).
typedef struct {
    uint32_t             id;
    char                 method[12];
    char                 url[512];
    char                 short_name[128];
    char                 content_type[96];
    char                 resp_headers[1024];
    HokkaDevToolsNetKind kind;
    long                 status_code;
    size_t               transfer_bytes;
    size_t               decoded_bytes;
    double               start_offset_ms;
    double               dns_us;
    double               connect_us;
    double               tls_us;
    double               ttfb_us;
    double               download_us;
    double               total_us;
    int                  blocked;
    int                  ok;
    char                 error[256];
    char                 initiator_ref[32];
    char                 issue_ref[16];
} HokkaDtNetRequest;

// Kod source entry (HTML document, inline/external JS or CSS).
typedef struct {
    uint32_t id;
    int      is_css;
    int      is_html;
    int      is_inline;
    char     name[160];
    char     url[512];
    char    *code;
    size_t   code_len;
    uint32_t line_count;
    uint32_t break_line;
    uint32_t stop_line;
    char     res_url[512];   // external file with known bytes: where an edit is written
} HokkaDtSourceFile;

// Bytes of a fetched external stylesheet or script, as the host downloaded it.
typedef struct {
    char   doc_url[512];     // page that referenced it
    char   href[512];        // as written in the page
    char   url[512];         // resolved
    char  *code;
    size_t len;
} HokkaDtResource;

// How hokka_devtools_apply() writes edits; both return 1 on success.
typedef struct {
    void *ctx;
    int (*save_file)(void *ctx, const char *file_url, const char *data, size_t len);
    int (*set_override)(void *ctx, const char *url, const char *data, size_t len);
} HokkaDtApplyIo;

// One undo record: [pos, pos + ins_len) replaced `del` with `ins`.
typedef struct {
    size_t pos;
    char  *del;
    size_t del_len;
    char  *ins;
    size_t ins_len;
    size_t caret_before;
} HokkaDtEditOp;

// Kod edit buffer: a private, editable copy of one source. Survives source
// recollection (matched by name) until the document URL changes.
typedef struct {
    char           name[160];
    int            is_doc;      // the HTML document itself (else inline block)
    char          *orig;        // text the page currently holds
    size_t         orig_len;
    char          *text;        // edited text, NUL-terminated
    size_t         len;
    size_t         cap;
    size_t         caret;       // byte offsets into text
    size_t         anchor;      // selection is [min(caret,anchor), max)
    int            dirty;       // text differs from orig
    char           res_url[512]; // external file: its resolved URL (else "")
    int            is_css;
    uint32_t       twin;        // inline block: how many identical blocks precede it
    HokkaDtEditOp *ops;
    uint32_t       op_count;
    uint32_t       op_cap;
    uint32_t       op_pos;      // ops[0..op_pos) are applied; the rest redo
} HokkaDtEditBuf;

// Zaman frame timing sample (8.3ms = 120 Hz budget).
typedef struct {
    uint32_t            frame_id;
    float               total_ms;
    float               scroll_ms;
    float               layout_ms;
    float               scene_ms;
    float               frame_plan_ms;
    float               raster_ms;
    float               raster_text_ms;
    float               raster_image_ms;
    float               raster_rect_ms;
    float               upload_ms;
    float               gpu_present_ms;
    float               other_ms;
    HokkaFramePlanStats plan_stats;
} HokkaDtFrameSample;

// Bellek ledger entry (&m1..&m8).
typedef struct {
    char     ref[16];
    char     name[64];
    uint64_t bytes;
    uint64_t reclaimable_bytes;
    char     reason[128];
    uint32_t color_argb;
} HokkaDtMemoryItem;

// Sahne Scene IR primitive (@p<index>).
typedef struct {
    uint32_t index;
    uint8_t  kind;   // 1=rect, 2=text, 3=image
    uint8_t  culled;
    float    x, y, w, h;
    float    clip_x, clip_y, clip_w, clip_h;
    uint32_t color_argb;
    uint32_t border_argb;
    float    border_width;
    float    font_size;
    uint32_t dom_slot;
    uint32_t img_id;
    char     font_family[64];
    char     text_preview[96];
} HokkaDtScenePrim;

// Denetim actionable issue (!s<id>).
typedef struct {
    uint32_t               id;
    HokkaDevToolsIssueKind kind;
    char                   ref[16];
    char                   title[128];
    char                   source_ref[96];
    char                   detail[256];
    HokkaDevToolsPanel     target_panel;
} HokkaDtIssue;

// Depo storage row (cookie / localStorage / sessionStorage).
typedef struct {
    uint8_t kind; // 0=cookie, 1=localStorage, 2=sessionStorage
    char    key[128];
    char    value[256];
    char    domain[128];
    char    expires[48];
    char    flags[64];
} HokkaDtStorageItem;

// Ortam environment emulation & override settings.
typedef struct {
    HokkaDevToolsDevicePreset device;
    uint32_t                  viewport_w;
    uint32_t                  viewport_h;
    float                     dpr;
    HokkaDevToolsNetProfile   net_profile;
    uint32_t                  added_latency_ms;
    int                       offline;
    uint32_t                  cpu_slowdown; // 1, 4, or 6
    HokkaDevToolsColorScheme  color_scheme;
    int                       reduced_motion;
    char                      locale[32];
    char                      timezone[64];
    uint32_t                  memory_budget_mb;
    int                       ortam_override_count;
} HokkaDevToolsOrtam;

// V8 heap statistics cached via hokka_devtools_ingest_v8_heap_stats().
typedef struct {
    uint64_t total_heap_bytes;
    uint64_t used_heap_bytes;
    uint64_t heap_limit_bytes;
    uint64_t external_memory_bytes;
    uint64_t malloced_bytes;
    uint64_t peak_malloced_bytes;
    int      valid;
} HokkaDtV8HeapStats;

// A picture, media file or font the page refers to.
enum { HOKKA_DT_ASSET_IMAGE = 0, HOKKA_DT_ASSET_MEDIA = 1, HOKKA_DT_ASSET_FONT = 2, HOKKA_DT_ASSET_KINDS = 3 };
enum { HOKKA_DT_ASSET_CAP = 96 };
typedef struct {
    uint8_t  kind;
    char     url[256];       // as written in the page
    int      dom_idx;        // element that uses it, or -1 (stylesheet url())
    int      source_idx;     // stylesheet that names it, or -1
    uint32_t line;           // line in that stylesheet
} HokkaDtAsset;

// Byte offsets of one element in the HTML source:
// <tag …> starts at `start`, its content at `open_end`, </tag> at `close_start`.
typedef struct { size_t start, open_end, close_start, end; } HokkaDtSrcRange;

// Root DevTools collector & state container.
typedef struct {
    // Document & tab identity
    uint32_t tab_idx;
    char     doc_url[512];
    char     doc_origin[192];
    char     doc_title[192];
    uint64_t rss_bytes;
    uint64_t ledger_budget_bytes;
    uint64_t ledger_total_bytes;

    // Sayfa
    HokkaDtDomNode *dom_nodes;
    uint32_t        dom_count;
    uint32_t        dom_cap;
    int             selected_dom_idx; // -1 if none
    int             sayfa_subtab;     // 0=Ağaç, 1=Erişilebilirlik ağacı

    // Konsol
    HokkaDtLogEntry *logs;
    uint32_t         log_count;
    uint32_t         log_cap;
    int              console_filter;   // 0=Tümü, 1=Hata, 2=Uyarı, 3=Bilgi
    int              console_preserve;
    HokkaDtReplEntry repl[HOKKA_DT_REPL_CAP];
    uint32_t         repl_count;

    // Ağ
    HokkaDtNetRequest *net_reqs;
    uint32_t           net_count;
    uint32_t           net_cap;
    int                selected_net_idx;
    int                net_filter;     // 0=Tümü, 1=Belge, 2=js, 3=css, 4=img, 5=Hatalı, 6=Engellenen
    int                net_recording;
    char               net_block_pattern[256];
    double             nav_t0_us;
    double             dom_content_loaded_ms;
    double             load_ms;

    // Kod
    char               doc_source_name[160];
    char               doc_source_url[512];
    char              *doc_source_code;
    size_t             doc_source_len;
    HokkaDtSourceFile *sources;
    uint32_t           source_count;
    uint32_t           source_cap;
    int                selected_source_idx;
    uint32_t           selected_source_line;
    int                kod_paused;
    char               kod_pause_reason[128];
    HokkaDtAsset       assets[HOKKA_DT_ASSET_CAP];
    uint32_t           asset_count;
    char              *clip;               // text the UI asked the host to copy (else NULL)
    size_t             clip_len;
    HokkaDtResource    resources[HOKKA_DT_RESOURCE_CAP];
    uint32_t           resource_count;
    char               overrides[HOKKA_DT_OVERRIDE_CAP][512];  // URLs served from edits
    uint32_t           override_count;
    HokkaDtEditBuf     edits[HOKKA_DT_EDIT_CAP];
    uint32_t           edit_count;
    char               edit_active[160];   // name of the source being edited
    char               edit_status[160];   // last apply result, shown in Kod

    // Zaman
    HokkaDtFrameSample frames[HOKKA_DT_FRAME_RING_CAP];
    uint32_t           frame_head;
    uint32_t           frame_count;
    uint32_t           total_frames_recorded;
    int                selected_frame_pos; // logical index in ring, -1 = latest
    float              lcp_ms;
    float              cls;
    float              inp_ms;
    float              p50_ms;
    float              p95_ms;
    float              worst_ms;
    int                scroll_bench_running;

    // Bellek
    HokkaDtMemoryItem  ledger[HOKKA_DT_LEDGER_COUNT];
    uint64_t           total_mem_bytes;
    uint64_t           total_reclaimable_bytes;
    int                selected_ledger_idx;
    int                bellek_subtab; // 0=Defter, 1=JS yığını, 2=Zaman içinde
    HokkaDtV8HeapStats v8_heap;
    uint64_t           v8_prev_used_bytes;
    int64_t            v8_heap_delta_bytes;

    // Sahne
    HokkaDtScenePrim  *scene_prims;
    uint32_t           scene_count;
    uint32_t           scene_cap;
    uint32_t           scene_visible_count;
    uint32_t           scene_culled_count;
    uint32_t           scene_rect_count;
    uint32_t           scene_text_count;
    uint32_t           scene_border_count;
    uint32_t           scene_image_count;
    uint32_t           scene_clip_count;
    int                selected_scene_idx;
    int                sahne_overlay_mode; // 0=Çerçeveler, 1=Üst üste çizim, 2=Katmanlar

    // Denetim
    HokkaDtIssue *issues;
    uint32_t      issue_count;
    uint32_t      issue_cap;
    int           issue_filter; // 0=Tümü, 1=Hata, 2=Bellek, 3=Erişim
    int           selected_issue_idx;
    char          tls_protocol[48];
    int           tls_cert_valid;
    int           mixed_content;

    // Depo
    HokkaDtStorageItem *storage;
    uint32_t            storage_count;
    uint32_t            storage_cap;
    int                 depo_category; // 0=Çerezler, 1=Yerel depo, 2=Oturum deposu, 3=Bağlantı
    int                 depo_scope_all;
    int                 selected_storage_idx;

    // Ortam & filter query
    HokkaDevToolsOrtam ortam;
    char               query[128];
} HokkaDevTools;

// Lifecycle
HokkaDevTools *hokka_devtools_create(void);
void hokka_devtools_destroy(HokkaDevTools *dt);
void hokka_devtools_reset_document(HokkaDevTools *dt, const char *doc_url, uint32_t tab_idx);

// Stores the loaded HTML document bytes for Kod inspection (and <style> extraction).
void hokka_devtools_set_document_source(HokkaDevTools *dt, const char *name,
                                        const char *url, const char *code, size_t len);

// Refreshes DOM, Scene IR, Semantic IR, Kod sources, Bellek ledger, and Denetim issues
// from Goose core on the goose_init thread [M:EXPORT_CONTRACT].
void hokka_devtools_refresh_from_core(HokkaDevTools *dt, const char *doc_url,
                                      uint32_t tab_idx, uint64_t rss_bytes);

// HokkaNetObserverFn-compatible callback: records #r1..#rN in pure leaf C [M:Y8].
void hokka_devtools_record_net_event(const HokkaNetEvent *ev, void *ctx);

// V8 JSON / heap ingest setters (decouples devtools_core from host/v8-host).
void hokka_devtools_ingest_v8_console_json(HokkaDevTools *dt, const char *json, size_t len);
void hokka_devtools_ingest_v8_heap_stats(HokkaDevTools *dt,
                                         uint64_t total_heap_bytes,
                                         uint64_t used_heap_bytes,
                                         uint64_t heap_limit_bytes,
                                         uint64_t external_memory_bytes,
                                         uint64_t malloced_bytes,
                                         uint64_t peak_malloced_bytes);
void hokka_devtools_ingest_v8_storage_json(HokkaDevTools *dt, const char *json, size_t len);

// Remembers an external file's bytes so Kod can show and edit it (copied).
void hokka_devtools_set_resource(HokkaDevTools *dt, const char *doc_url, const char *href,
                                 const char *url, const char *code, size_t len);
// Ctrl+S: saves local files, overrides remote URLs, and sets edit_status.
// Returns 1 when something changed and the page should reload.
int  hokka_devtools_apply(HokkaDevTools *dt, const char *page_url, const HokkaDtApplyIo *io);
// Forgets the override list (the host has already cleared the network side).
void hokka_devtools_clear_overrides(HokkaDevTools *dt);

// Kod editor. Edit buffers belong to dt; the host only applies the result.
HokkaDtEditBuf *hokka_devtools_edit_open(HokkaDevTools *dt, int source_idx);
const char     *hokka_devtools_source_text(const HokkaDevTools *dt, int source_idx, size_t *len,
                                           const HokkaDtEditBuf **out_eb);
int             hokka_devtools_edit_replace(HokkaDtEditBuf *eb, size_t pos, size_t del,
                                            const char *ins, size_t ins_len);
int             hokka_devtools_edit_undo(HokkaDtEditBuf *eb, int dir);
uint32_t        hokka_devtools_dirty_count(const HokkaDevTools *dt);
int             hokka_devtools_build_document(const HokkaDevTools *dt, char **out, size_t *out_len);
void            hokka_devtools_edits_applied(HokkaDevTools *dt, const char *status);
const char     *hokka_devtools_edit_selection(const HokkaDevTools *dt, size_t *len);

// Console & REPL helpers.
void hokka_devtools_add_log(HokkaDevTools *dt, HokkaDevToolsLogLevel level,
                            const char *message, const char *source,
                            uint32_t line, const char *null_origin_expr);
void hokka_devtools_clear_console(HokkaDevTools *dt);
void hokka_devtools_add_repl(HokkaDevTools *dt, const char *expr, const char *result, int is_error);

// Performance frame timing & Web Vitals ingestion.
void hokka_devtools_record_frame(HokkaDevTools *dt, const HokkaDtFrameSample *sample);
void hokka_devtools_set_web_vitals(HokkaDevTools *dt, float lcp_ms, float cls, float inp_ms);

// Environment overrides & issue recomputation.
void hokka_devtools_apply_ortam(HokkaDevTools *dt, const HokkaDevToolsOrtam *ortam);
int  hokka_devtools_recompute_ortam_overrides(HokkaDevTools *dt);
void hokka_devtools_rebuild_issues(HokkaDevTools *dt);

// Element inspection. All indices are dt->dom_nodes indices, -1 = none.
// Box (x, y, w, h in document coordinates) around what the node and its
// descendants paint; returns 0 if they paint nothing.
int hokka_devtools_node_box(const HokkaDevTools *dt, int idx, float box[4]);
// The element that paints topmost at a document point.
int hokka_devtools_node_at(const HokkaDevTools *dt, float x, float y);
// The element written at byte `off` of the HTML source `html`.
int hokka_devtools_node_for_source(const HokkaDevTools *dt, const char *html, size_t len, size_t off);

// Element editing, always on the HTML source (the host then applies it).
enum {
    HOKKA_DT_ELEM_SET_TAG,      // replace the start tag: `text` is "<name …>"
    HOKKA_DT_ELEM_SET_TEXT,     // replace the text of an element without child elements ("<" is escaped)
    HOKKA_DT_ELEM_DELETE,
    HOKKA_DT_ELEM_DUPLICATE,
    HOKKA_DT_ELEM_ADD_CHILD,    // `text` is HTML, put before the closing tag
    HOKKA_DT_ELEM_INSERT_AFTER  // `text` is HTML
};
int hokka_devtools_doc_source(const HokkaDevTools *dt);          // sources[] index of the page, -1
int hokka_devtools_source_range(const HokkaDevTools *dt, const char *html, size_t len, int idx,
                                HokkaDtSrcRange *out);
// Returns 1 if the HTML buffer changed; else dt->edit_status says why not.
int hokka_devtools_element_edit(HokkaDevTools *dt, int idx, int op, const char *text);
// Drops the kept bytes of a file that no longer exists.
void hokka_devtools_forget_resource(HokkaDevTools *dt, const char *url);
// Rebuilds dt->assets from the DOM and the stylesheets.
void hokka_devtools_collect_assets(HokkaDevTools *dt);
// Makes `text` what the next HOKKA_DT_ACT_COPY_SELECTION copies (NULL clears).
void hokka_devtools_set_clip(HokkaDevTools *dt, const char *text, size_t len);

// Cross-panel persistent ID navigation (@n, #r, :file:line, &m, !s, @p).
// Returns the panel navigated to, or HOKKA_DT_PANEL_SAYFA if unrecognized.
HokkaDevToolsPanel hokka_devtools_select_ref(HokkaDevTools *dt, const char *ref_str);

// Metadata & formatting helpers.
const char         *hokka_devtools_panel_name(HokkaDevToolsPanel panel);
const char         *hokka_devtools_panel_id(HokkaDevToolsPanel panel);
const char         *hokka_devtools_panel_en(HokkaDevToolsPanel panel);
HokkaDevToolsGroup  hokka_devtools_panel_group(HokkaDevToolsPanel panel);
const char         *hokka_devtools_group_name(HokkaDevToolsGroup group);
size_t hokka_devtools_next_hint(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);
size_t hokka_devtools_status_sel(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);
size_t hokka_devtools_status_cmd(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);
size_t hokka_devtools_format_panel_text(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);
size_t hokka_devtools_format_agent_bundle(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);
size_t hokka_devtools_format_panel_json(const HokkaDevTools *dt, HokkaDevToolsPanel panel, char *out, size_t cap);

#ifdef __cplusplus
}
#endif
