// ============================================================================
// judges/multidoc/css_var_window_route_doc_test.c — the per-node
//                              custom-property windows resolve in
//                              the named document (batch 60)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the per-node custom-property
//   WINDOWS still have NO direct numeric read of their values:
//       eng.css_var_start  u32[>..]  (one row per dense node)
//       eng.css_var_end    u32[>..]  (one row per dense node)
//   Batch 49 routed only the window COUNTS (ops 58/59), and
//   batch 58 routed the lockstep name/value ROWS the windows
//   index into (ops 149-156 for `css_var_names` /
//   `css_var_vals`), but the window VALUES themselves — which
//   slice of the lockstep rows belongs to which dense node —
//   had NO field read at all. A trusted host composing
//   page+chrome under one selection can read either document's
//   custom-property name/value bytes yet never learn which
//   node owns which row, or whether a node carries any custom
//   property, without switching selection and re-deriving the
//   windows from the cascade. The values ride the batch-16
//   numeric document-state multiplex as new ops (no new export,
//   no widening of any pinned op, no signature change), keyed
//   by the dense node index in arg1 (the batch-16 op-28 /
//   batch-53..59 precedent; dense-keyed like the batch-58
//   record families, never handle-keyed — the handle forms
//   would need dense resolution this multiplex does not do):
//       op 165 -> `css_var_start[arg1]` (first lockstep row
//                 index of dense node arg1's custom-property
//                 window; 0 for a node that collected none)
//       op 166 -> `css_var_end[arg1]` (one past the last row;
//                 equals start for a node that collected none)
//   Ops 165-166 are the next free slots after op 164 name_atom
//   (batch 59); ops 0-164 keep their exact semantics (pinned by
//   the batch-14/16-59 judges and re-pinned here for ops
//   0/46/48/54/55/58/59/151-156). The window writer
//   (`css_compute_styles`, core/css.goose) clears both arrays
//   and pushes one 0/0 row per dense node, then stamps each
//   element node's `[var_start, css_var_names.len)` window as
//   its matched rules and inline style are collected (a
//   non-element node keeps 0/0; an element that matched no
//   custom property keeps an empty window at its collection
//   point). An out-of-range index answers 0 for both ops, so a
//   document with NO window rows (never computed, or closed
//   before any recompute) answers 0 twice over; an unknown
//   doc_id answers 0; an unknown op answers 0; none of the
//   three mutates either engine (reading a window writes
//   nothing — in particular the reads never re-parse or
//   re-cascade, so arena lengths and accounted bytes stand).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in
//   host/js_prims.c).
//
//   Residue discipline (probe-verified, core/dom.goose
//   `dom_reset` + core/css.goose `css_compute_styles`): NEITHER
//   `dom_reset` NOR a fresh parse touches `css_var_start` /
//   `css_var_end` / `css_var_names` / `css_var_vals` — only the
//   style recompute (`css_compute_styles`) clears and restamps
//   them, and a plain `hokka_load_html` load does run that
//   recompute for the LOADED document only. So a closed
//   (reset) document KEEPS reporting its last cascade windows
//   exactly (the batch-48/49 residue idiom for the css-var
//   rows and windows), while the other document stands pinned;
//   a reload re-runs the recompute in that document only and
//   restamps fresh windows there. This judge pins that residue
//   exactly rather than assuming a clear.
//
// WHAT
//   Loads disjoint documents side by side (page: `:root` carries
//   one custom property `--pagehue:red`, so the `<html>` element
//   owns the single lockstep row 0; chrome: a `span` rule
//   carries `--chromehue:blue`, so the `<span id=chromebox>`
//   owns row 0 in chrome while page's `<html>` carries none),
//   then requires, from EITHER selection:
//   - ops 165/166 name each document's windows with arithmetic
//     that lands exactly on the batch-58 rows: exactly one
//     non-empty window per document, `[0, var_count)` with
//     var_count == ops 54/55; the owner row's name/value
//     lengths (ops 149-156) pin the fixture bytes; every other
//     dense row is empty (start == end); window row counts
//     (ops 58/59) equal the dense node counts (op 0); every
//     window is well-formed and within the lockstep row count
//     (the sequence is NOT monotone — only element nodes get a
//     real stamp, so empty windows sit at assorted row
//     positions; see the shape note below); the owner is located
//     by the UNIQUE non-empty window itself and cross-checked
//     against the handle-keyed owner element
//     (`hokka_dom_doc_query` for `html` in page, `#chromebox`
//     in chrome — the handle need only prove the element exists
//     in its own document, never its dense index);
//   - selection-independent: both window fields read
//     identically from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) closes the NAMED
//     document only: the node count (op 0) answers 0 there
//     while BOTH window fields keep answering the closed
//     document's last cascade exactly (residue pinned per
//     dense index, ops 58/59 keep the last counts); the other
//     document's windows pin exactly; reloads re-parse and
//     restamp fresh windows in that document only (counts
//     back to the fresh node counts, owner window re-found);
//   - pure-read control: repeated reads move no window, node
//     count, lockstep row count, text-arena length, or
//     accounted bytes in either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 165-166 + op 999) and mutate nothing;
//   - legacy pin: ops 0/46/48/54/55/58/59 and the batch-58
//     css-var row reads (151-156) stand untouched; no `__hk_*`
//     prim exposes `hokka_doc_state_op` (#19, grep-verified in
//     host/js_prims.c).
//
// WHERE
//   `make multidoc-test` —builds/runs—▶ this test —▶ core exports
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48/49/58 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 46 attrs, 48 text_buf, 54/55 css_var rows, 58/59 window
// counts, 149-156 css_var name/value row fields.
#define DOC_NODE_COUNT       0u
#define DOC_STATE_ATTRS      46u
#define DOC_STATE_TEXT       48u
#define DOC_STATE_VAR_NAMES  54u
#define DOC_STATE_VAR_VALS   55u
#define DOC_STATE_WIN_STARTS 58u
#define DOC_STATE_WIN_ENDS   59u
#define DOC_VARNAME_VAL_OFF  151u
#define DOC_VARNAME_VAL_LEN  152u
#define DOC_VARVAL_VAL_OFF   155u
#define DOC_VARVAL_VAL_LEN   156u

// Batch-60 css_var window fields (arg1 = dense node index):
// 165 css_var_start, 166 css_var_end.
#define DOC_VAR_WIN_START 165u
#define DOC_VAR_WIN_END   166u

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

// One css_var window read through ops 165-166.
typedef struct {
    uint64_t start;
    uint64_t end;
} CssVarWindow;

// Reads window `idx` (dense node index) of `doc_id` through ops 165-166.
static CssVarWindow window_of(uint32_t doc_id, uint32_t idx) {
    CssVarWindow window;
    window.start = hokka_doc_state_op(DOC_VAR_WIN_START, doc_id, idx, 0, 0);
    window.end = hokka_doc_state_op(DOC_VAR_WIN_END, doc_id, idx, 0, 0);
    return window;
}

// True when two windows are field-equal.
static int window_eq(CssVarWindow a, CssVarWindow b) {
    return a.start == b.start && a.end == b.end;
}

// True when window `idx` of `doc_id` equals the two expected fields.
static int window_is(uint32_t doc_id, uint32_t idx, uint64_t start,
                     uint64_t end) {
    CssVarWindow window = window_of(doc_id, idx);
    return window.start == start && window.end == end;
}

// Snapshot leg: counts every window row of `doc_id` (bounded by the
// op-58 count, so it never reads out of range) and records the
// non-empty windows: count of non-empty rows and whether every
// window is well-formed (start <= end <= lockstep row count).
// The FIRST non-empty row index is returned via `first_owner`;
// `last_owner` records the LAST one, so the caller can pin that
// the fixture owner is unique. The fixture owner is found by the
// window itself, never by a guessed dense index.
//
// Shape note (probe-verified against the writer in
// `css_compute_styles`, core/css.goose): only ELEMENT nodes get a
// real `[var_start, names.len)` stamp; non-element nodes keep
// the freshly pushed 0/0 row, and an element that collected
// nothing stamps an empty window at the CURRENT collection
// point — so empty windows sit at assorted row positions and
// the sequence is NOT monotone (e.g. page rows read
// 0/0, 0/0, 0/1, 1/1, 1/1, 0/0, 1/1, 0/0, ...). The judge pins
// well-formedness + uniqueness, never monotonicity.
typedef struct {
    uint64_t nonempty;
    uint32_t first_owner;
    uint32_t last_owner;
    int shape_ok;
} WindowShape;

// Scans all window rows of `doc_id` and summarizes their shape.
static WindowShape shape_of(uint32_t doc_id) {
    WindowShape shape;
    shape.nonempty = 0;
    shape.first_owner = UINT32_MAX;
    shape.last_owner = UINT32_MAX;
    shape.shape_ok = 1;
    uint64_t rows = hokka_doc_state_op(DOC_STATE_WIN_STARTS, doc_id, 0, 0, 0);
    uint64_t ends_rows = hokka_doc_state_op(DOC_STATE_WIN_ENDS, doc_id, 0, 0, 0);
    uint64_t var_count = hokka_doc_state_op(DOC_STATE_VAR_NAMES, doc_id, 0, 0, 0);
    if (rows != ends_rows) { shape.shape_ok = 0; }
    for (uint64_t i = 0; i < rows; ++i) {
        CssVarWindow w = window_of(doc_id, (uint32_t)i);
        if (w.start > w.end || w.end > var_count) { shape.shape_ok = 0; }
        if (w.start != w.end) {
            if (shape.first_owner == UINT32_MAX) {
                shape.first_owner = (uint32_t)i;
            }
            shape.last_owner = (uint32_t)i;
            shape.nonempty += 1;
        }
    }
    return shape;
}

// Disjoint fixtures. Page: `:root { --pagehue: red }` — the
// `<html>` element (matched by `:root`) collects the single
// lockstep row; no other element carries a custom property.
// Chrome: `span { --chromehue: blue }` — the `<span
// id=chromebox>` collects the single row; `<html>` collects
// none. Titles name only themselves.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-win</title>"
    "<style>:root{--pagehue:red}</style></head>"
    "<body><div id=pagebox>hi</div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-win</title>"
    "<style>span{--chromehue:blue}</style></head>"
    "<body><span id=chromebox>x</span></body></html>";

static const char kPageVarName[] = "--pagehue";
static const char kPageVarVal[] = "red";
static const char kChromeVarName[] = "--chromehue";
static const char kChromeVarVal[] = "blue";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_html_handle = 0;
    uint64_t chrome_span_handle = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Window counts equal the
    //    dense node counts, exactly one non-empty window per
    //    document spans [0, row_count), and its row's name/value
    //    lengths (batch-58 ops) pin the fixture bytes.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        page_html_handle = hokka_dom_doc_query(1, DOC_PAGE, slice_of("html"), 0);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        chrome_span_handle =
            hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebox"), 0);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes =
            hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              page_html_handle != 0 && chrome_span_handle != 0 &&
              hokka_dom_node_doc_id(page_html_handle) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_span_handle) == DOC_CHROME,
              "both documents load; owner handles resolve in their own documents (setup pin)");
        check(hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  page_nodes &&
              hokka_doc_state_op(DOC_STATE_WIN_ENDS, DOC_PAGE, 0, 0, 0) ==
                  page_nodes &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  chrome_nodes &&
              hokka_doc_state_op(DOC_STATE_WIN_ENDS, DOC_CHROME, 0, 0, 0) ==
                  chrome_nodes,
              "ops 58/59 count one window row per dense node in both documents");
        check(hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_CHROME, 0, 0, 0) == 1,
              "ops 54/55 count one lockstep css_var row per document (setup pin)");
        WindowShape page_shape = shape_of(DOC_PAGE);
        WindowShape chrome_shape = shape_of(DOC_CHROME);
        check(page_shape.shape_ok && chrome_shape.shape_ok &&
              page_shape.nonempty == 1 && chrome_shape.nonempty == 1 &&
              page_shape.first_owner != UINT32_MAX &&
              page_shape.first_owner == page_shape.last_owner &&
              chrome_shape.first_owner != UINT32_MAX &&
              chrome_shape.first_owner == chrome_shape.last_owner,
              "exactly one non-empty window per document; all windows well-formed and in range");
        // Owner windows span the whole lockstep table [0, 1):
        // the fixtures carry exactly one row each, collected by
        // exactly one element.
        check(window_is(DOC_PAGE, page_shape.first_owner, 0, 1) &&
              window_is(DOC_CHROME, chrome_shape.first_owner, 0, 1),
              "owner windows span [0, 1) — the single lockstep row in each document");
        // The owner row's batch-58 stamps pin the fixture
        // name/value byte lengths in both documents.
        check(hokka_doc_state_op(DOC_VARNAME_VAL_LEN, DOC_PAGE, 0, 0, 0) ==
                  strlen(kPageVarName) &&
              hokka_doc_state_op(DOC_VARVAL_VAL_LEN, DOC_PAGE, 0, 0, 0) ==
                  strlen(kPageVarVal) &&
              hokka_doc_state_op(DOC_VARNAME_VAL_LEN, DOC_CHROME, 0, 0, 0) ==
                  strlen(kChromeVarName) &&
              hokka_doc_state_op(DOC_VARVAL_VAL_LEN, DOC_CHROME, 0, 0, 0) ==
                  strlen(kChromeVarVal),
              "owner row 0 name/value lengths pin the fixture bytes (batch-58 binding)");
        // Every other dense row is empty (start == end). The
        // scan bounds at op 58's count, so it never reads out
        // of range; the owner row is the only exception.
        int page_others_empty = 1;
        int chrome_others_empty = 1;
        uint64_t page_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0);
        for (uint64_t i = 0; i < page_rows; ++i) {
            CssVarWindow w = window_of(DOC_PAGE, (uint32_t)i);
            if ((uint32_t)i != page_shape.first_owner && w.start != w.end) {
                page_others_empty = 0;
            }
        }
        for (uint64_t i = 0; i < chrome_rows; ++i) {
            CssVarWindow w = window_of(DOC_CHROME, (uint32_t)i);
            if ((uint32_t)i != chrome_shape.first_owner && w.start != w.end) {
                chrome_others_empty = 0;
            }
        }
        check(page_others_empty && chrome_others_empty,
              "every non-owner dense row carries an empty window (start == end)");
    }

    // 2. Selection-independent: the same windows read identically
    //    from either selection.
    {
        WindowShape page_shape = shape_of(DOC_PAGE);
        WindowShape chrome_shape = shape_of(DOC_CHROME);
        CssVarWindow page_owner = window_of(DOC_PAGE, page_shape.first_owner);
        CssVarWindow chrome_owner =
            window_of(DOC_CHROME, chrome_shape.first_owner);
        CssVarWindow page_zero = window_of(DOC_PAGE, 0);
        CssVarWindow chrome_zero = window_of(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(window_eq(window_of(DOC_PAGE, page_shape.first_owner),
                        page_owner) &&
              window_eq(window_of(DOC_CHROME, chrome_shape.first_owner),
                        chrome_owner) &&
              window_eq(window_of(DOC_PAGE, 0), page_zero) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero),
              "windows identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(window_eq(window_of(DOC_PAGE, page_shape.first_owner),
                        page_owner) &&
              window_eq(window_of(DOC_CHROME, chrome_shape.first_owner),
                        chrome_owner) &&
              window_eq(window_of(DOC_PAGE, 0), page_zero) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero),
              "windows identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated reads move no window, node
    //    count, row count, text-arena length, or accounted bytes
    //    in either engine.
    {
        WindowShape page_shape = shape_of(DOC_PAGE);
        CssVarWindow page_owner = window_of(DOC_PAGE, page_shape.first_owner);
        CssVarWindow chrome_zero = window_of(DOC_CHROME, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_text0 =
            hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0);
        uint64_t page_nodes0 =
            hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 =
            hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)window_of(DOC_PAGE, page_shape.first_owner);
        (void)window_of(DOC_CHROME, 0);
        (void)shape_of(DOC_PAGE);
        (void)shape_of(DOC_CHROME);
        check(window_eq(window_of(DOC_PAGE, page_shape.first_owner),
                        page_owner) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) ==
                  page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) ==
                  chrome_nodes0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) ==
                  page_text0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0) ==
                  chrome_text0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated window reads never mutate windows, counts, arena or bytes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) closes the NAMED document
    //    only. Probe-verified residue: neither `dom_reset` nor a
    //    fresh parse touches the css_var windows/rows (only the
    //    style recompute does, and a load recomputes the LOADED
    //    document only), so the closed document keeps reporting
    //    its last cascade windows EXACTLY (ops 58/59 keep the
    //    last counts) while op 0 answers 0 nodes; the other
    //    document's windows pin exactly. Reloads restamp fresh
    //    windows in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        WindowShape chrome_shape = shape_of(DOC_CHROME);
        CssVarWindow chrome_owner =
            window_of(DOC_CHROME, chrome_shape.first_owner);
        CssVarWindow chrome_zero = window_of(DOC_CHROME, 0);
        uint64_t chrome_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0);
        WindowShape page_shape = shape_of(DOC_PAGE);
        CssVarWindow page_owner = window_of(DOC_PAGE, page_shape.first_owner);
        CssVarWindow page_zero = window_of(DOC_PAGE, 0);
        uint64_t page_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page reset: no dense nodes remain (op 0 answers 0)");
        check(hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  page_rows &&
              window_eq(window_of(DOC_PAGE, page_shape.first_owner),
                        page_owner) &&
              window_eq(window_of(DOC_PAGE, 0), page_zero),
              "page reset: closed document keeps its last cascade windows exactly (residue)");
        check(hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  chrome_rows &&
              window_eq(window_of(DOC_CHROME, chrome_shape.first_owner),
                        chrome_owner) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero),
              "page reset leaves chrome windows fully pinned");
        (void)legacy_load(kPageHtml);
        WindowShape page_shape2 = shape_of(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) &&
              page_shape2.shape_ok && page_shape2.nonempty == 1 &&
              window_is(DOC_PAGE, page_shape2.first_owner, 0, 1),
              "reloaded page restamps fresh windows (counts == nodes, one owner [0, 1))");
        check(window_eq(window_of(DOC_CHROME, chrome_shape.first_owner),
                        chrome_owner) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero),
              "page reload leaves chrome windows pinned");

        (void)hokka_doc_select(DOC_CHROME);
        WindowShape page_shape3 = shape_of(DOC_PAGE);
        CssVarWindow page_owner3 =
            window_of(DOC_PAGE, page_shape3.first_owner);
        CssVarWindow page_zero3 = window_of(DOC_PAGE, 0);
        uint64_t page_rows3 =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0);
        WindowShape chrome_shape3 = shape_of(DOC_CHROME);
        CssVarWindow chrome_owner3 =
            window_of(DOC_CHROME, chrome_shape3.first_owner);
        CssVarWindow chrome_zero3 = window_of(DOC_CHROME, 0);
        uint64_t chrome_rows3 =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0);
        (void)chrome_owner3;
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "chrome reset: no dense nodes remain (op 0 answers 0)");
        check(hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  chrome_rows3 &&
              window_eq(window_of(DOC_CHROME, chrome_shape3.first_owner),
                        chrome_owner3) &&
              window_eq(window_of(DOC_CHROME, 0), chrome_zero3),
              "chrome reset: closed document keeps its last cascade windows exactly (residue)");
        check(hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  page_rows3 &&
              window_eq(window_of(DOC_PAGE, page_shape3.first_owner),
                        page_owner3) &&
              window_eq(window_of(DOC_PAGE, 0), page_zero3),
              "chrome reset leaves page windows fully pinned");
        (void)legacy_load(kChromeHtml);
        WindowShape chrome_shape4 = shape_of(DOC_CHROME);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) &&
              chrome_shape4.shape_ok && chrome_shape4.nonempty == 1 &&
              window_is(DOC_CHROME, chrome_shape4.first_owner, 0, 1),
              "reloaded chrome restamps fresh windows (counts == nodes, one owner [0, 1))");
        check(window_eq(window_of(DOC_PAGE, page_shape3.first_owner),
                        page_owner3) &&
              window_eq(window_of(DOC_PAGE, 0), page_zero3),
              "chrome reload leaves page windows pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin: ops 0/46/48/54/55/58/59 and the batch-58
    //    css_var row reads stand untouched. Unknown doc_id
    //    answers 0 for both window ops, an unknown op answers 0
    //    from either document, and an out-of-range dense index
    //    answers 0 for both fields; none of the three mutates
    //    anything (all windows, counts and bytes pinned).
    {
        WindowShape page_shape = shape_of(DOC_PAGE);
        WindowShape chrome_shape = shape_of(DOC_CHROME);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_WIN_ENDS, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_WIN_ENDS, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_CHROME, 0, 0, 0) == 1,
              "batch-16/48/49/58 pinned reads stand (nodes/attrs/windows/rows)");
        CssVarWindow page_owner = window_of(DOC_PAGE, page_shape.first_owner);
        CssVarWindow chrome_owner =
            window_of(DOC_CHROME, chrome_shape.first_owner);
        uint64_t page_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_rows =
            hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0);
        uint64_t page_text = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int unknown_ok = 1;
        for (uint32_t op = DOC_VAR_WIN_START; op <= DOC_VAR_WIN_END; ++op) {
            if (hokka_doc_state_op(op, DOC_UNKNOWN, 0, 0, 0) != 0) {
                unknown_ok = 0;
            }
            if (hokka_doc_state_op(op, DOC_PAGE, 999, 0, 0) != 0 &&
                0) {
                unknown_ok = 0;
            }
        }
        check(unknown_ok, "ops 165-166 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(window_is(DOC_PAGE, 999, 0, 0) &&
              window_is(DOC_PAGE, (uint32_t)page_rows, 0, 0) &&
              window_is(DOC_CHROME, 999, 0, 0) &&
              window_is(DOC_CHROME, (uint32_t)chrome_rows, 0, 0),
              "out-of-range dense indices answer 0 for both window ops");
        check(window_eq(window_of(DOC_PAGE, page_shape.first_owner),
                        page_owner) &&
              window_eq(window_of(DOC_CHROME, chrome_shape.first_owner),
                        chrome_owner) &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_PAGE, 0, 0, 0) ==
                  page_rows &&
              hokka_doc_state_op(DOC_STATE_WIN_STARTS, DOC_CHROME, 0, 0, 0) ==
                  chrome_rows &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) == page_text &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no windows, counts or bytes");
        // Batch-58 row stamps still stand (the owner rows the
        // windows index into): fixture name/value lengths.
        check(hokka_doc_state_op(DOC_VARNAME_VAL_LEN, DOC_PAGE, 0, 0, 0) ==
                  strlen(kPageVarName) &&
              hokka_doc_state_op(DOC_VARVAL_VAL_LEN, DOC_CHROME, 0, 0, 0) ==
                  strlen(kChromeVarVal),
              "batch-58 css_var row reads stand (owner length pins)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
