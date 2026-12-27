// ============================================================================
// judges/multidoc/secondary_lengths_route_doc_test.c — the second-tier
//                                          per-document storage lengths
//                                          (grid-text arena, custom-
//                                          property row windows, script
//                                          flags, semantic text arena,
//                                          selection rects, interned-atom
//                                          bytes + bucket table, layout
//                                          text-reclaim stamps) resolve
//                                          in the named document (batch 49)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-48 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token, and batch 48 added the eleven first-tier storage
//   lengths (attrs/slots/text/css/free/path/doctypes/layers/vars/
//   atoms). Nine more live `Engine` lengths/fields (core/types.goose)
//   still have NO named-document read — observable only through the
//   selection-bound legacy reads, fused ledger byte figures, or
//   nowhere else:
//   - `Engine.grid_text.len` — the grid track-list/area-name arena:
//     `store_grid_text` appends the trimmed value bytes of every
//     `grid-template` / `grid-template-columns` / `grid-template-rows`
//     / `grid-template-areas` / named `grid-area` declaration the
//     cascade applies. Observable only through ledger bytes (a fused
//     figure). Restamped to 0 by `dom_reset` AND re-cleared by every
//     style recompute (`css_compute_styles`), which re-stores from
//     the stylesheet arena.
//   - `Engine.css_var_start.len` / `Engine.css_var_end.len` — the
//     per-node custom-property row windows: `css_compute_styles`
//     clears both and pushes exactly one `(0, 0)` row per node, then
//     stamps each element's `[start, end)` window. So after any
//     recompute the lengths equal the node count exactly. Observable
//     nowhere else. NOT cleared by `dom_reset` (like the var rows of
//     batch 48) — a closed document keeps reporting its last
//     cascade's window count (stale by construction — pinned).
//   - `Engine.script_flags.len` — one `u8` per recorded script (the
//     `type="module"` bit), pushed in lockstep with `scripts` for
//     every script carrying a src or inline code. Observable only
//     elementwise through the selection-bound `hokka_script_is_module`
//     / batch-16 op 28. Restamped to 0 by `dom_reset`.
//   - `Engine.sem_text.len` — the Semantic IR name arena: `ensure_
//     semantic` clears it and appends every projected node's name.
//     NOTE: `hokka_load_html` does NOT build the Semantic IR — it
//     builds lazily on the first semantic consumer (op 8 or a
//     semantic-table/JSON read), so sem_text stands at 0 right
//     after a load until op 8 runs; a bare op-61 read never builds
//     it (pure). Observable only through ledger bytes (fused).
//     Restamped to 0 by `dom_reset` AND by every `ensure_semantic`
//     rebuild.
//   - `Engine.sel_rects.len` — selection highlight rectangles,
//     rebuilt by pointer selection (`rebuild_sel_rects` clears and
//     re-pushes per covered text item). Observable through the
//     selection-bound `hokka_selection_rect_count`. Restamped to 0
//     by `dom_reset` and by `selection_clear`.
//   - `Engine.atom_bytes.len` — the interned-name byte arena: the 52
//     well-known seeds' bytes plus one append per newly interned
//     name (re-interning a known name appends nothing). Observable
//     nowhere else. Restamped to 0 by `dom_reset`, then re-seeded by
//     the next parse.
//   - `Engine.atom_buckets.len` — the open-addressed atom hash table:
//     sized to a power of two (128 at seed), doubled by `intern_atom`
//     when the load factor would pass 70%. Observable nowhere else.
//     Restamped to 0 by `dom_reset`, re-seeded to 128 on next parse.
//   - `Engine.layout_text_base` / `layout_text_end` (the SCHOLAR pair
//     named in the batch-48 judge header but never given ops) — the
//     layout text-arena reclaim stamps: `layout_document` cuts the
//     arena back to `base` only when the arena still ends exactly at
//     `end`, then restamps base to the cut length and end to the new
//     tail. Neither field is touched by `dom_reset`, so a closed
//     document keeps reporting its last layout's stamps (stale by
//     construction — pinned here, not repaired).
//   A trusted host composing page+chrome under one selection could
//   learn none of the nine for the OTHER document: ledger bytes fuse
//   grid/semantic text into one figure, script flags and selection
//   rects are readable only under their own selection, and the rest
//   are observable nowhere else. The nine ride the batch-16 numeric
//   document-state multiplex as eleven new ops (no new export, no
//   widening of any pinned op, no signature change):
//       op 57 -> the named document's live `grid_text.len`
//       op 58 -> the named document's live `css_var_start.len`
//       op 59 -> the named document's live `css_var_end.len`
//       op 60 -> the named document's live `script_flags.len`
//       op 61 -> the named document's live `sem_text.len` (PURE: does
//                not call `ensure_semantic`, unlike op 8)
//       op 62 -> the named document's live `sel_rects.len`
//       op 63 -> the named document's live `atom_bytes.len`
//       op 64 -> the named document's live `atom_buckets.len`
//       op 65 -> the named document's live `layout_text_base`
//       op 66 -> the named document's live `layout_text_end`
//       op 67 -> the named document's live `base_atom_bytes` (the
//                custom-atom byte baseline stamped after seeding:
//                atoms interned later are measured from it)
//   Ops 57-67 are the next free slots after op 56 ATOM_COUNT
//   (pinned, batch 48); ops 0-56 keep their exact semantics (pinned
//   by the batch-14/16/19/27/43/45/46/47/48 judges and re-pinned here
//   for ops 0/8/43/46/48/56, the batch-16 op 28 flag read, and the
//   legacy selection-bound counts). An unknown doc_id answers 0 and
//   an unknown op answers 0; neither mutates either engine (reading
//   a length writes nothing — in particular op 61 never builds the
//   Semantic IR). Unlike the batch-48 eleven, `css_var_start/end`,
//   the layout stamps and `base_atom_bytes` are restamped by NO
//   reset, so a closed document reports them stale (pinned).
//
// WHAT
//   Loads disjoint documents side by side (page: a grid container
//   with explicit tracks + areas, a custom property, a module script
//   and a classic script, text to select; chrome: a different grid
//   template, no custom property, one classic script), then requires,
//   from EITHER selection:
//   - ops 57-67 name the requested document: after a full load page
//     stands at grid_text>0/vars_start==vars_end==nodes>0/flags==2/
//     sem_text>0 (after an op-8 build)/sel_rects==0 (nothing selected
//     yet)/atom_bytes>0/buckets==128 (52 seeds under the 70% load
//     factor)/layout_end==text_bytes (arena tail right after layout),
//     with base_atom_bytes <= atom_bytes and >= the 52-seed byte sum;
//     chrome stands at its own grid/flags==1, zero var rows but
//     windows == its node count, sel_rects==0;
//   - registering listeners/tabs (batch-47 pinned writes) moves no
//     secondary length in either document (pure-read control);
//   - a routed recompute re-stores grid text (grid_text>0 again,
//     windows==nodes) and re-collects the custom property in the
//     NAMED document only; the other document is pinned by snapshot;
//   - op 8 (semantic count) on the named document builds that
//     document's Semantic IR (count > 0) and op 61 then reports the
//     built arena (> 0); a bare op-61 read on a freshly loaded
//     document stands at 0 and builds nothing (purity pinned — the
//     load builds semantics lazily, on the first consumer);
//   - selection: `hokka_selection_all` under the page selection grows
//     only page sel_rects (>0); the routed op-62 read from chrome
//     selection still names page; `hokka_selection_clear` under the
//     page selection drops page sel_rects to 0, chrome pinned; the
//     mirror image on chrome;
//   - `dom_reset` (routed LIFE_RESET) restamps grid_text/script_flags/
//     sem_text/sel_rects/atom_bytes/atom_buckets to 0 in the NAMED
//     document only, while css_var windows, the layout stamps and
//     base_atom_bytes keep reporting their pre-reset values (stale
//     by construction — pinned); the other document stands fully
//     pinned; reloads re-parse to fresh stamps (mirror image);
//   - length reads are pure: repeated reads move no length, node
//     count or accounted bytes in either engine, and op 61 in
//     particular never rebuilds the Semantic IR (a read after a
//     reset stands at 0 until an op-8 build);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (all eleven lengths, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: the batch-48 lengths (ops 46-56), the batch-47
//     counts (ops 43/44/45), the batch-16 op 28 flag read and the
//     selection-bound `hokka_script_is_module` /
//     `hokka_selection_rect_count` stand untouched; no `__hk_*` prim
//     exposes `hokka_doc_state_op` (#19, grep-verified in
//     host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u
#define DOC_CHROME_TAG_C 2147483648u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-16 routed semantic-count read (op 8; builds the Semantic IR).
#define DOC_SEMANTIC_COUNT 8u

// Batch-16 routed script-flags read (op 28; arg1 = script index).
#define DOC_STATE_SCRIPT_FLAG 28u

// Batch-47 collection counts re-pinned here (legacy pin leg).
#define DOC_STATE_LISTENER_COUNT 43u
#define DOC_STATE_TAB_COUNT      44u
#define DOC_STATE_FRAME_COUNT    45u

// Batch-48 storage lengths re-pinned here (legacy pin leg).
#define DOC_STATE_ATTR_COUNT  46u
#define DOC_STATE_TEXT_BYTES  48u
#define DOC_STATE_ATOM_COUNT  56u

// Batch-49 secondary lengths: 57 grid_text, 58 css_var_start,
// 59 css_var_end, 60 script_flags, 61 sem_text, 62 sel_rects,
// 63 atom_bytes, 64 atom_buckets, 65 layout_text_base,
// 66 layout_text_end, 67 base_atom_bytes.
#define DOC_STATE_GRID_BYTES         57u
#define DOC_STATE_CSS_VAR_STARTS     58u
#define DOC_STATE_CSS_VAR_ENDS       59u
#define DOC_STATE_SCRIPT_FLAG_COUNT  60u
#define DOC_STATE_SEM_TEXT_BYTES     61u
#define DOC_STATE_SEL_RECT_COUNT     62u
#define DOC_STATE_ATOM_BYTES         63u
#define DOC_STATE_ATOM_BUCKETS       64u
#define DOC_STATE_LAYOUT_TEXT_BASE   65u
#define DOC_STATE_LAYOUT_TEXT_END    66u
#define DOC_STATE_BASE_ATOM_BYTES    67u

// Batch-16 routed recompute-and-layout (op 29; arg1 = width milli-px).
#define DOC_STATE_RECOMPUTE 29u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// The eleven secondary lengths of one document, read through ops 57-67.
typedef struct {
    uint64_t grid_bytes;
    uint64_t css_var_starts;
    uint64_t css_var_ends;
    uint64_t script_flags;
    uint64_t sem_text_bytes;
    uint64_t sel_rects;
    uint64_t atom_bytes;
    uint64_t atom_buckets;
    uint64_t layout_base;
    uint64_t layout_end;
    uint64_t base_atom_bytes;
} SecondaryLengths;

// Reads all eleven secondary lengths of `doc_id` through ops 57-67.
static SecondaryLengths lengths_of(uint32_t doc_id) {
    SecondaryLengths lengths;
    lengths.grid_bytes = hokka_doc_state_op(DOC_STATE_GRID_BYTES, doc_id, 0, 0, 0);
    lengths.css_var_starts = hokka_doc_state_op(DOC_STATE_CSS_VAR_STARTS, doc_id, 0, 0, 0);
    lengths.css_var_ends = hokka_doc_state_op(DOC_STATE_CSS_VAR_ENDS, doc_id, 0, 0, 0);
    lengths.script_flags = hokka_doc_state_op(DOC_STATE_SCRIPT_FLAG_COUNT, doc_id, 0, 0, 0);
    lengths.sem_text_bytes = hokka_doc_state_op(DOC_STATE_SEM_TEXT_BYTES, doc_id, 0, 0, 0);
    lengths.sel_rects = hokka_doc_state_op(DOC_STATE_SEL_RECT_COUNT, doc_id, 0, 0, 0);
    lengths.atom_bytes = hokka_doc_state_op(DOC_STATE_ATOM_BYTES, doc_id, 0, 0, 0);
    lengths.atom_buckets = hokka_doc_state_op(DOC_STATE_ATOM_BUCKETS, doc_id, 0, 0, 0);
    lengths.layout_base = hokka_doc_state_op(DOC_STATE_LAYOUT_TEXT_BASE, doc_id, 0, 0, 0);
    lengths.layout_end = hokka_doc_state_op(DOC_STATE_LAYOUT_TEXT_END, doc_id, 0, 0, 0);
    lengths.base_atom_bytes = hokka_doc_state_op(DOC_STATE_BASE_ATOM_BYTES, doc_id, 0, 0, 0);
    return lengths;
}

// True when two length snapshots are field-equal.
static int lengths_eq(SecondaryLengths a, SecondaryLengths b) {
    return a.grid_bytes == b.grid_bytes && a.css_var_starts == b.css_var_starts &&
           a.css_var_ends == b.css_var_ends && a.script_flags == b.script_flags &&
           a.sem_text_bytes == b.sem_text_bytes && a.sel_rects == b.sel_rects &&
           a.atom_bytes == b.atom_bytes && a.atom_buckets == b.atom_buckets &&
           a.layout_base == b.layout_base && a.layout_end == b.layout_end &&
           a.base_atom_bytes == b.base_atom_bytes;
}

// Disjoint fixtures: page carries an explicit grid template + areas, one
// custom property, a module script and a classic script, and selectable
// text; chrome carries a different grid template, no custom property, one
// classic script.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-secondary</title><style>"
    ":root{--accent:rgb(1,2,3)}"
    ".grid{display:grid;grid-template-columns:100px 200px;"
    "grid-template-rows:50px 50px;grid-template-areas:\"a b\" \"c d\"}"
    "</style></head><body>"
    "<div class=grid><p id=pagebtn>PageBtn words here</p>"
    "<p id=marker>PageMarker words here</p></div>"
    "<script type=\"module\">var pageModule = 1;</script>"
    "<script>var pageClassic = 2;</script>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-secondary</title><style>"
    ".grid{display:grid;grid-template-columns:1fr 2fr}"
    "</style></head><body>"
    "<div class=grid><p id=chromebtn>ChromeBtn words here</p></div>"
    "<script>var chromeClassic = 3;</script>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). `hokka_load_html` builds the
    //    Semantic IR lazily, so page_fresh sem stands at 0 until the
    //    op-8 read below builds it (the op-61 purity point: the bare
    //    read does not build). After a full load + op-8 build page
    //    stands at grid>0/windows==nodes/flags==2/sem>0/sel==0/
    //    atom_bytes>0/buckets==128/layout_end==text_bytes (arena tail
    //    right after layout), with base == atom_bytes (52 seeds,
    //    nothing interned after seeding on these fixtures); chrome
    //    at its own grid/flags==1/windows==nodes/sel==0. Reads come
    //    from page selection for page and chrome selection for
    //    chrome (the legacy flag/rect reads are selection-bound, so
    //    each is checked under its own document's selection); leg 2
    //    then re-reads both from the other selection.
    SecondaryLengths page_fresh;
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page #pagebtn resolves (setup)");
        page_fresh = lengths_of(DOC_PAGE);
        check(page_fresh.sem_text_bytes == 0,
              "fresh page sem_text stands at 0 before any semantic build (the bare read builds nothing — purity)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_sem = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0);
        check(page_sem > 0, "routed page semantic build runs (setup)");
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t page_text = hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_PAGE, 0, 0, 0);
        SecondaryLengths page = lengths_of(DOC_PAGE);
        check(page.grid_bytes > 0 && page.css_var_starts == page_nodes &&
              page.css_var_ends == page_nodes && page.script_flags == 2 &&
              page.sem_text_bytes > 0 && page.sel_rects == 0 &&
              page.atom_bytes > 0 && page.atom_buckets == 128 &&
              page.layout_end == page_text && page.layout_base <= page.layout_end &&
              page.base_atom_bytes > 0 && page.base_atom_bytes <= page.atom_bytes &&
              hokka_doc_state_op(DOC_STATE_SCRIPT_FLAG, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPT_FLAG, DOC_PAGE, 1, 0, 0) == 0,
              "page secondary stands at grid>0/windows==nodes/flags=2(module,classic)/sem>0/sel=0/buckets=128/layout_end==text after load+build");
        check(hokka_script_is_module(0) == 1 && hokka_script_is_module(1) == 0 &&
              hokka_selection_rect_count() == 0,
              "legacy page flag/count reads agree (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        uint64_t chrome_sem = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0);
        check(chrome_sem > 0, "routed chrome semantic build runs (setup)");
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_text = hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_CHROME, 0, 0, 0);
        SecondaryLengths chrome = lengths_of(DOC_CHROME);
        check(chrome.grid_bytes > 0 && chrome.css_var_starts == chrome_nodes &&
              chrome.css_var_ends == chrome_nodes && chrome.script_flags == 1 &&
              chrome.sem_text_bytes > 0 && chrome.sel_rects == 0 &&
              chrome.atom_bytes > 0 && chrome.atom_buckets == 128 &&
              chrome.layout_end == chrome_text &&
              chrome.base_atom_bytes > 0 && chrome.base_atom_bytes <= chrome.atom_bytes &&
              hokka_doc_state_op(DOC_STATE_SCRIPT_FLAG, DOC_CHROME, 0, 0, 0) == 0,
              "chrome secondary stands at grid>0/windows==nodes/flags=1(classic)/sem>0/sel=0/buckets=128/layout_end==text after load+build");
        check(hokka_script_is_module(0) == 0 && hokka_selection_rect_count() == 0,
              "legacy chrome flag/count reads agree (pinned)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. Pure-read control: registering listeners/tabs (batch-47
    //    pinned writes) moves NO secondary length in either document.
    //    The same lengths read back from the OTHER selection agree
    //    (named-document reads are selection-independent).
    {
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        check(hokka_listener_add(chrome_btn, 9204, 0, 0) != 0,
              "routed chrome listener registered from page selection (setup)");
        check(hokka_doc_state_op(10, DOC_PAGE, 0, 0, 0) == 1,
              "routed page tab minted from page selection (setup)");
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "listener/tab pins move no secondary length in either document");
        (void)hokka_doc_select(DOC_CHROME);
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "secondary lengths read identically from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Routed recompute re-stores grid text and re-stamps the var
    //    windows to the node count in the NAMED document only; the
    //    other document stands pinned by snapshot. Grid bytes after
    //    a recompute need not equal the pre-recompute figure (the
    //    cascade re-stores), so only >0 + windows==nodes are pinned
    //    for the recomputed document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 800000, 0, 0);
        SecondaryLengths chrome1 = lengths_of(DOC_CHROME);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(chrome1.grid_bytes > 0 && chrome1.css_var_starts == chrome_nodes &&
              chrome1.css_var_ends == chrome_nodes && chrome1.script_flags == chrome0.script_flags &&
              chrome1.atom_bytes == chrome0.atom_bytes && chrome1.atom_buckets == chrome0.atom_buckets,
              "routed chrome recompute: grid re-stored, windows==nodes, flags/atoms pinned");
        check(lengths_eq(lengths_of(DOC_PAGE), page0),
              "routed chrome recompute leaves page secondary lengths pinned");
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths chrome20 = lengths_of(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 800000, 0, 0);
        SecondaryLengths page2 = lengths_of(DOC_PAGE);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        check(page2.grid_bytes > 0 && page2.css_var_starts == page_nodes &&
              page2.css_var_ends == page_nodes && page2.script_flags == page0.script_flags &&
              page2.atom_bytes == page0.atom_bytes && page2.atom_buckets == page0.atom_buckets,
              "routed page recompute: grid re-stored, windows==nodes, flags/atoms pinned");
        check(lengths_eq(lengths_of(DOC_CHROME), chrome20),
              "routed page recompute leaves chrome secondary lengths pinned");
        (void)chrome0;
    }

    // 4. Selection rects: `hokka_selection_all` under the page
    //    selection grows only page sel_rects; the routed read from
    //    chrome selection still names page; clear under page drops
    //    it to 0 with chrome pinned. Mirror image on chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        check(page0.sel_rects == 0 && chrome0.sel_rects == 0,
              "no selection rects at rest in either document (setup)");
        check(hokka_selection_all() == 1, "page selection_all runs (setup)");
        SecondaryLengths page1 = lengths_of(DOC_PAGE);
        check(page1.sel_rects > 0 && hokka_selection_rect_count() == page1.sel_rects &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "page selection_all: page sel_rects > 0 (legacy count agrees); chrome pinned");
        (void)hokka_doc_select(DOC_CHROME);
        check(lengths_of(DOC_PAGE).sel_rects == page1.sel_rects && lengths_of(DOC_CHROME).sel_rects == 0,
              "page sel_rects readable from chrome selection; chrome still 0");
        (void)hokka_doc_select(DOC_PAGE);
        hokka_selection_clear();
        SecondaryLengths page2 = lengths_of(DOC_PAGE);
        check(page2.sel_rects == 0 && hokka_selection_rect_count() == 0 &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "page selection_clear: page sel_rects back to 0; chrome pinned");

        (void)hokka_doc_select(DOC_CHROME);
        SecondaryLengths chrome10 = lengths_of(DOC_CHROME);
        SecondaryLengths page10 = lengths_of(DOC_PAGE);
        check(hokka_selection_all() == 1, "chrome selection_all runs (setup)");
        SecondaryLengths chrome11 = lengths_of(DOC_CHROME);
        check(chrome11.sel_rects > 0 && hokka_selection_rect_count() == chrome11.sel_rects &&
              lengths_eq(lengths_of(DOC_PAGE), page10),
              "chrome selection_all: chrome sel_rects > 0 (legacy count agrees); page pinned");
        (void)hokka_doc_select(DOC_PAGE);
        check(lengths_of(DOC_CHROME).sel_rects == chrome11.sel_rects && lengths_of(DOC_PAGE).sel_rects == 0,
              "chrome sel_rects readable from page selection; page still 0");
        (void)hokka_doc_select(DOC_CHROME);
        hokka_selection_clear();
        check(lengths_of(DOC_CHROME).sel_rects == 0 && lengths_eq(lengths_of(DOC_PAGE), page10),
              "chrome selection_clear: chrome sel_rects back to 0; page pinned");
        (void)hokka_doc_select(DOC_PAGE);
        (void)chrome10;
    }

    // 5. Length reads are pure: repeated reads (including op 61)
    //    move no length, node count or accounted bytes in either
    //    engine.
    {
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)lengths_of(DOC_PAGE);
        (void)lengths_of(DOC_CHROME);
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated secondary reads never mutate lengths, nodes or bytes");
    }

    // 6. `dom_reset` restamps grid_text/script_flags/sem_text/
    //    sel_rects/atom_bytes/atom_buckets to 0 in the NAMED document
    //    only, while the css-var windows, the layout stamps and
    //    base_atom_bytes keep reporting their pre-reset values
    //    (stale by construction — pinned). Reloads re-parse to fresh
    //    stamps. Mirror image on the other document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        SecondaryLengths page_pre = lengths_of(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        SecondaryLengths page_post = lengths_of(DOC_PAGE);
        check(page_post.grid_bytes == 0 && page_post.script_flags == 0 &&
              page_post.sem_text_bytes == 0 && page_post.sel_rects == 0 &&
              page_post.atom_bytes == 0 && page_post.atom_buckets == 0,
              "page reset restamps 6 secondary lengths to 0 (grid/flags/sem/sel/atom_bytes/buckets)");
        check(page_post.css_var_starts == page_pre.css_var_starts &&
              page_post.css_var_ends == page_pre.css_var_ends &&
              page_post.layout_base == page_pre.layout_base &&
              page_post.layout_end == page_pre.layout_end &&
              page_post.base_atom_bytes == page_pre.base_atom_bytes &&
              page_post.base_atom_bytes > 0,
              "page reset leaves windows/layout stamps/base_atom_bytes standing (stale by construction, pinned)");
        check(lengths_eq(lengths_of(DOC_CHROME), chrome0),
              "page reset leaves chrome secondary lengths fully pinned");
        check(lengths_of(DOC_PAGE).sem_text_bytes == 0,
              "bare op-61 read after reset stands at 0 until an op-8 build (purity, pinned)");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page target re-resolves after reload (setup)");
        SecondaryLengths page_re = lengths_of(DOC_PAGE);
        check(page_re.grid_bytes > 0 && page_re.script_flags == 2 &&
              page_re.atom_bytes > 0 && page_re.atom_buckets == 128 &&
              page_re.css_var_starts == hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0),
              "reloaded page re-parses to fresh secondary stamps");
        (void)hokka_doc_select(DOC_PAGE);
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome_pre = lengths_of(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        SecondaryLengths chrome_post = lengths_of(DOC_CHROME);
        check(chrome_post.grid_bytes == 0 && chrome_post.script_flags == 0 &&
              chrome_post.sem_text_bytes == 0 && chrome_post.sel_rects == 0 &&
              chrome_post.atom_bytes == 0 && chrome_post.atom_buckets == 0,
              "chrome reset restamps 6 secondary lengths to 0 (grid/flags/sem/sel/atom_bytes/buckets)");
        check(chrome_post.css_var_starts == chrome_pre.css_var_starts &&
              chrome_post.css_var_ends == chrome_pre.css_var_ends &&
              chrome_post.layout_base == chrome_pre.layout_base &&
              chrome_post.layout_end == chrome_pre.layout_end &&
              chrome_post.base_atom_bytes == chrome_pre.base_atom_bytes &&
              chrome_post.base_atom_bytes > 0,
              "chrome reset leaves windows/layout stamps/base_atom_bytes standing (stale by construction, pinned)");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome target re-resolves after reload (setup)");
        SecondaryLengths chrome_re = lengths_of(DOC_CHROME);
        check(chrome_re.grid_bytes > 0 && chrome_re.script_flags == 1 &&
              chrome_re.atom_bytes > 0 && chrome_re.atom_buckets == 128 &&
              chrome_re.css_var_starts == hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0),
              "reloaded chrome re-parses to fresh secondary stamps");
        check(lengths_eq(lengths_of(DOC_PAGE), page0),
              "chrome reset/reload leaves page secondary lengths fully pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin: the batch-48 lengths (ops 46/48/56), the
    //    batch-47 counts (ops 43/44/45) and the batch-14 frame depth
    //    read stand untouched. Unknown doc_id answers 0 for all
    //    eleven secondary ops and an unknown op answers 0 from
    //    either document; neither mutates anything (all eleven
    //    lengths, both node counts and both accounted bytes pinned
    //    across the refusal).
    {
        check(hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_dispatch_frame_op(0, 0, 0) == 0 &&
              hokka_dispatch_depth() == 0 &&
              hokka_doc_state_op(DOC_STATE_ATTR_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATOM_COUNT, DOC_PAGE, 0, 0, 0) >= 52,
              "batch-47/48 counts and batch-14 frame depth stand (pinned)");

        SecondaryLengths page0 = lengths_of(DOC_PAGE);
        SecondaryLengths chrome0 = lengths_of(DOC_CHROME);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_GRID_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_VAR_STARTS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_VAR_ENDS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCRIPT_FLAG_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SEM_TEXT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SEL_RECT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOM_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOM_BUCKETS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LAYOUT_TEXT_BASE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LAYOUT_TEXT_END, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_BASE_ATOM_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 57-67 with unknown doc_id answer 0");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(lengths_eq(lengths_of(DOC_PAGE), page0) &&
              lengths_eq(lengths_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op secondary reads mutate no lengths, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
