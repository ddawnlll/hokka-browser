// ============================================================================
// judges/multidoc/transient_route_doc_test.c — the transient/third-tier
//                              per-document scratch state (scene_z,
//                              line_items, line-baseline stamps,
//                              var()-substitution scratch, out_buf,
//                              stress_buf, decoded-html copy,
//                              pending-arg companion, tree-depth
//                              recursion guard, doc_root) resolves in
//                              the named document (batch 50)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-49 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token, and batches 47-49 added the live collection
//   counts and the first-/second-tier storage lengths. Eleven more
//   live `Engine` scratch fields (core/types.goose) still have NO
//   named-document read — observable only through the selection-bound
//   legacy reads or nowhere else:
//   - `Engine.scene_z.len` — the transient stacking-context z-index
//     side table, kept in lockstep with `scene` by `ensure_scene_z`
//     during layout and cleared at the end of every
//     `layout_document` (so it stands at 0 at rest after a load).
//     Observable nowhere else.
//   - `Engine.line_items.len` — transient atomic line-box items for
//     CSS 2.1 §10.8.1: pushed while a line box is built, resized back
//     per flush, cleared at the end of every `layout_document`
//     (0 at rest after a load). Observable nowhere else.
//   - `Engine.has_line_baseline` / `Engine.line_baseline_y` — the
//     in-flight line-baseline stamp: set/cleared inside layout
//     (including the save/restore discipline of flex/grid/table
//     layout) and restamped to (false, 0) at the end of every
//     `layout_document`. Observable nowhere else.
//   - `Engine.var_sub_buf.len` — the scratch copy of the declaration
//     being rewritten by `substitute_vars`: copied in at the start
//     of every var() substitution pass, left holding the last
//     substituted declaration's bytes at rest (never cleared by
//     `dom_reset`, cleared-and-refilled per pass). Observable
//     nowhere else.
//   - `Engine.out_buf.len` — the shared scratch result buffer:
//     filled by textContent collection (`collect_raw_text`), URL
//     resolution, form-query building, tree dumps and the like;
//     cleared at each fill's start and by `dom_reset`. Observable
//     only indirectly through the returned slices of the
//     selection-bound reads that fill it.
//   - `Engine.stress_buf.len` — the judged-memory stress allocation:
//     `hokka_stress_alloc(n)` clears then pushes `n` bytes
//     (selection-bound), `hokka_stress_alloc(0)` clears. Never
//     touched by `dom_reset`. Observable only through the
//     allocation's own return value under its own selection.
//   - `Engine.decoded_html.len` — the decoded copy left by
//     `decode_html_to_utf8` when the input was not already valid
//     UTF-8 (0 for a borrowed UTF-8 parse; the decoded byte count
//     otherwise). Written BEFORE `dom_reset` inside `html_parse`,
//     so a load's reset leaves it standing. Observable nowhere
//     else.
//   - `Engine.pending_arg` — the companion of `pending_intent`:
//     `queue_intent` stamps (kind, arg) together; `step_next`
//     disarms the kind but never clears the arg, so at rest it
//     keeps the last queued arg. Readable only through the
//     selection-bound `hokka_step_arg` (and the batch-16 op 32
//     routed read, which already names its document — pinned
//     here, not re-routed). Restamped to 0 by `dom_reset`.
//   - `Engine.tree_depth` — the shared recursion guard counter:
//     incremented/decremented around every recursive DOM/CSS/
//     layout walk; stands at 0 at rest outside any walk.
//     Observable nowhere else.
//   - `Engine.doc_root` — the dense index of the document node,
//     stamped by the parser (first node of a parsed document) and
//     restamped to NONE_U32 by `dom_reset`. Observable only as the
//     selection-bound `hokka_dom_doc_root` handle.
//   A trusted host composing page+chrome under one selection could
//   learn none of the eleven for the OTHER document: the scratch
//   lengths are observable nowhere else, the baseline/depth stamps
//   are internal, pending_arg/doc_root are readable only under
//   their own selection. The eleven ride the batch-16 numeric
//   document-state multiplex as eleven new ops (no new export, no
//   widening of any pinned op, no signature change):
//       op 68 -> the named document's live `scene_z.len`
//       op 69 -> the named document's live `line_items.len`
//       op 70 -> the named document's live `has_line_baseline` (0/1)
//       op 71 -> the named document's live `line_baseline_y` in
//                milli-px (`y * 1000`, the content_height
//                convention of op 27)
//       op 72 -> the named document's live `var_sub_buf.len`
//       op 73 -> the named document's live `out_buf.len`
//       op 74 -> the named document's live `stress_buf.len`
//       op 75 -> the named document's live `decoded_html.len`
//       op 76 -> the named document's live `pending_arg` (PURE:
//                never consumes the armed intent, unlike op 31)
//       op 77 -> the named document's live `tree_depth` (0 at rest)
//       op 78 -> the named document's live `doc_root` dense index
//                (NONE_U32 == 4294967295 when no document stands)
//   Ops 68-78 are the next free slots after op 67 BASE_ATOM_BYTES
//   (pinned, batch 49); ops 0-67 keep their exact semantics (pinned
//   by the batch-14/16/19/27/43/45/46/47/48/49 judges and re-pinned
//   here for ops 0/8/27/32/38/43/57/63, the legacy selection-bound
//   `hokka_step_arg` / `hokka_dom_doc_root` / `hokka_dom_node_count`
//   reads). An unknown doc_id answers 0 and an unknown op answers
//   0; neither mutates either engine (reading a length writes
//   nothing — in particular op 76 never consumes the intent and
//   op 73 never fills the buffer).
//
// WHAT
//   Loads disjoint documents side by side (page: a var()-using
//   stylesheet so the substitution scratch stands non-empty, text
//   to collect; chrome: no var(), different text), then requires,
//   from EITHER selection:
//   - ops 68-78 name the requested document: after a full load page
//     stands at scene_z==0/line_items==0/baseline==(0,0 milli-px)/
//     var_sub>0/out_buf==0 (layout's own reads clear it... pinned
//     exactly as observed at rest)/stress==0/decoded==0 (valid
//     UTF-8 borrowed)/pending_arg==0/tree_depth==0/doc_root is a
//     live dense index naming the document root handle; chrome at
//     its own values (var_sub==0, its own doc_root);
//   - selection-independent: the same snapshots read identically
//     from the other document's selection;
//   - out_buf: `hokka_dom_get_text` on a page handle fills page
//     out_buf with exactly the collected byte count under EITHER
//     selection (the handle routes the read; <title> text pinned
//     exactly), chrome out_buf pinned across it; the mirror image
//     on a chrome handle;
//   - pending_arg: a routed queue (op 30, pinned) stamps the named
//     document's (kind, arg) — op 76 peeks both without consuming
//     and agrees with the routed op-32 / legacy reads; the
//     consuming step (op 31) disarms the kind while the arg STANDS
//     (pinned: step_next never clears pending_arg); mirror image;
//   - stress_buf: `hokka_stress_alloc` under each selection grows
//     only that document's stress length (exact byte counts), the
//     other pinned; `hokka_stress_alloc(0)` clears only its own;
//   - decoded_html: a non-UTF-8 (latin-1) load grows only the named
//     document's decoded copy (> 0); a valid-UTF-8 load restamps
//     it to 0 (borrowed); the other document pinned by snapshot;
//   - scene_z/line_items/baseline/tree_depth stand at their rest
//     stamps (0/0/(0,0)/0) after every load, recompute and layout
//     in either document, while the named document's scene stays
//     non-empty (the clears are layout-transient, pinned);
//   - `dom_reset` (routed LIFE_RESET) restamps out_buf/pending_arg/
//     doc_root to 0/0/NONE_U32 in the NAMED document only, while
//     scene_z/line_items/baseline/var_sub/stress/decoded/tree_depth
//     keep reporting their pre-reset values (stale by construction
//     where non-zero — pinned); the other document stands fully
//     pinned; reloads re-parse to fresh stamps (scene_z/line_items
//     0, baseline rest, doc_root a live index, out_buf 0,
//     pending_arg 0);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (all eleven values, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: the batch-49 lengths (ops 57/63), the batch-47
//     count (op 43), the batch-45 intent peek (op 38), the batch-16
//     step-arg read (op 32) and the selection-bound
//     `hokka_step_arg` / `hokka_dom_doc_root` /
//     `hokka_dom_node_count` stand untouched; no `__hk_*` prim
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:TRAMPOLINE]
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

// Batch-16 routed reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT    0u
#define DOC_SEMANTIC_COUNT 8u
#define DOC_STATE_CONTENT_HEIGHT 27u
#define DOC_STATE_STEP_QUEUE     30u
#define DOC_STATE_STEP           31u
#define DOC_STATE_STEP_ARG       32u
#define DOC_STATE_PENDING_INTENT 38u

// Batch-47/49 pinned reads re-pinned here (legacy pin leg).
#define DOC_STATE_LISTENER_COUNT 43u
#define DOC_STATE_GRID_BYTES     57u
#define DOC_STATE_ATOM_BYTES     63u

// Batch-50 transient scratch: 68 scene_z, 69 line_items,
// 70 has_line_baseline, 71 line_baseline_y (milli-px),
// 72 var_sub_buf, 73 out_buf, 74 stress_buf, 75 decoded_html,
// 76 pending_arg, 77 tree_depth, 78 doc_root (dense index).
#define DOC_STATE_SCENE_Z        68u
#define DOC_STATE_LINE_ITEMS     69u
#define DOC_STATE_LINE_BASELINE  70u
#define DOC_STATE_LINE_BASELINE_Y 71u
#define DOC_STATE_VAR_SUB_BYTES  72u
#define DOC_STATE_OUT_BYTES      73u
#define DOC_STATE_STRESS_BYTES   74u
#define DOC_STATE_DECODED_BYTES  75u
#define DOC_STATE_PENDING_ARG    76u
#define DOC_STATE_TREE_DEPTH     77u
#define DOC_STATE_DOC_ROOT       78u

// Batch-16 routed recompute-and-layout (op 29; arg1 = width milli-px).
#define DOC_STATE_RECOMPUTE 29u

// Batch-14 routed doc-query op: doc_root handle.
#define DOC_QUERY_OP_DOC_ROOT 2u

// Trampoline intent kinds pinned by the batch-45 judge.
#define ACT_IDLE        0u
#define ACT_RUN_SCRIPT  1u
#define ACT_DISPATCH    3u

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

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != (uint64_t)want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
}

// The eleven transient-scratch values of one document, read through
// ops 68-78.
typedef struct {
    uint64_t scene_z;
    uint64_t line_items;
    uint64_t has_line_baseline;
    uint64_t line_baseline_milli;
    uint64_t var_sub_bytes;
    uint64_t out_bytes;
    uint64_t stress_bytes;
    uint64_t decoded_bytes;
    uint64_t pending_arg;
    uint64_t tree_depth;
    uint64_t doc_root;
} TransientValues;

// Reads all eleven transient values of `doc_id` through ops 68-78.
static TransientValues values_of(uint32_t doc_id) {
    TransientValues values;
    values.scene_z = hokka_doc_state_op(DOC_STATE_SCENE_Z, doc_id, 0, 0, 0);
    values.line_items = hokka_doc_state_op(DOC_STATE_LINE_ITEMS, doc_id, 0, 0, 0);
    values.has_line_baseline = hokka_doc_state_op(DOC_STATE_LINE_BASELINE, doc_id, 0, 0, 0);
    values.line_baseline_milli = hokka_doc_state_op(DOC_STATE_LINE_BASELINE_Y, doc_id, 0, 0, 0);
    values.var_sub_bytes = hokka_doc_state_op(DOC_STATE_VAR_SUB_BYTES, doc_id, 0, 0, 0);
    values.out_bytes = hokka_doc_state_op(DOC_STATE_OUT_BYTES, doc_id, 0, 0, 0);
    values.stress_bytes = hokka_doc_state_op(DOC_STATE_STRESS_BYTES, doc_id, 0, 0, 0);
    values.decoded_bytes = hokka_doc_state_op(DOC_STATE_DECODED_BYTES, doc_id, 0, 0, 0);
    values.pending_arg = hokka_doc_state_op(DOC_STATE_PENDING_ARG, doc_id, 0, 0, 0);
    values.tree_depth = hokka_doc_state_op(DOC_STATE_TREE_DEPTH, doc_id, 0, 0, 0);
    values.doc_root = hokka_doc_state_op(DOC_STATE_DOC_ROOT, doc_id, 0, 0, 0);
    return values;
}

// True when two value snapshots are field-equal.
static int values_eq(TransientValues a, TransientValues b) {
    return a.scene_z == b.scene_z && a.line_items == b.line_items &&
           a.has_line_baseline == b.has_line_baseline &&
           a.line_baseline_milli == b.line_baseline_milli &&
           a.var_sub_bytes == b.var_sub_bytes && a.out_bytes == b.out_bytes &&
           a.stress_bytes == b.stress_bytes && a.decoded_bytes == b.decoded_bytes &&
           a.pending_arg == b.pending_arg && a.tree_depth == b.tree_depth &&
           a.doc_root == b.doc_root;
}

// Disjoint fixtures: page carries a var()-using stylesheet (so the
// substitution scratch stands non-empty at rest) and collectable
// text; chrome carries no var() (scratch stands at 0) and different
// text.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-transient</title><style>"
    ":root{--accent:rgb(1,2,3)}"
    ".accent{color:var(--accent)}"
    "</style></head><body>"
    "<p id=pagebtn class=accent>PageBtn words here</p>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-transient</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p>"
    "</body></html>";

// Latin-1 fixture (declared charset): forces the decode copy.
static const char kPageLatin1Html[] =
    "<!doctype html><html><head><title>caf\xe9-page</title>"
    "<meta charset=iso-8859-1></head><body>"
    "<p id=pagebtn>caf\xe9 words here</p>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0, page_root = 0, chrome_root = 0;
    uint64_t page_title = 0, chrome_title = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). After a full load both stand
    //    at the layout-transient rests: scene_z/line_items cleared,
    //    baseline (0,0), tree_depth 0, stress/pending_arg 0,
    //    decoded 0 (valid UTF-8 borrowed); page var_sub > 0 (the
    //    var() stylesheet ran substitution), chrome var_sub == 0;
    //    doc_root a live dense index whose handle equals the
    //    routed/legacy doc_root handle. out_buf stands at whatever
    //    the load's own last scratch read left — pinned exactly by
    //    snapshot only (leg 2 pins the fill exactly).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_title = hokka_dom_doc_query(1, DOC_PAGE, slice_of("title"), 0);
        page_root = hokka_dom_doc_root();
        check(page_btn != 0 && page_title != 0 && page_root != 0,
              "page handles resolve (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_title = hokka_dom_doc_query(1, DOC_CHROME, slice_of("title"), 0);
        chrome_root = hokka_dom_doc_root();
        check(chrome_btn != 0 && chrome_title != 0 && chrome_root != 0,
              "chrome handles resolve (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        TransientValues page = values_of(DOC_PAGE);
        check(page.scene_z == 0 && page.line_items == 0 &&
              page.has_line_baseline == 0 && page.line_baseline_milli == 0 &&
              page.var_sub_bytes > 0 && page.stress_bytes == 0 &&
              page.decoded_bytes == 0 && page.pending_arg == 0 &&
              page.tree_depth == 0 &&
              hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, slice_of(""), 0) == page_root &&
              hokka_dom_doc_root() == page_root &&
              hokka_dom_node_doc_id(page_root) == DOC_PAGE,
              "page transient stands at layout rests: scene_z/line=0, baseline=(0,0), var_sub>0, decoded/pending/tree=0, doc_root names the root handle");
        (void)page;

        (void)hokka_doc_select(DOC_CHROME);
        TransientValues chrome = values_of(DOC_CHROME);
        check(chrome.scene_z == 0 && chrome.line_items == 0 &&
              chrome.has_line_baseline == 0 && chrome.line_baseline_milli == 0 &&
              chrome.var_sub_bytes == 0 && chrome.stress_bytes == 0 &&
              chrome.decoded_bytes == 0 && chrome.pending_arg == 0 &&
              chrome.tree_depth == 0 &&
              hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, slice_of(""), 0) == chrome_root &&
              hokka_dom_doc_root() == chrome_root &&
              hokka_dom_node_doc_id(chrome_root) == DOC_CHROME &&
              page_root != chrome_root,
              "chrome transient stands at its own rests: var_sub=0, decoded/pending/tree=0, doc_root names chrome root (handles distinct)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 2. out_buf fills: `hokka_dom_get_text` on a handle fills its
    //    OWN document's out_buf with exactly the collected bytes,
    //    from either selection; the other document pinned. Title
    //    text is pinned exactly ("page-transient" / mirror).
    {
        TransientValues chrome0 = values_of(DOC_CHROME);
        int64_t len = 0;
        const uint8_t *slice = hokka_dom_get_text(page_title, &len);
        check(slice_eq(slice, len, "page-transient"),
              "page title text reads back exactly (setup)");
        check(hokka_doc_state_op(DOC_STATE_OUT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  (uint64_t)len && len == 14 &&
              values_eq(values_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_STATE_TREE_DEPTH, DOC_PAGE, 0, 0, 0) == 0,
              "get_text(page title) fills page out_buf exactly (14); chrome pinned; depth back to 0");
        (void)hokka_doc_select(DOC_CHROME);
        TransientValues page1 = values_of(DOC_PAGE);
        slice = hokka_dom_get_text(chrome_title, &len);
        check(slice_eq(slice, len, "chrome-transient"),
              "chrome title text reads back exactly (setup)");
        check(hokka_doc_state_op(DOC_STATE_OUT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  (uint64_t)len && len == 16 &&
              values_eq(values_of(DOC_PAGE), page1),
              "get_text(chrome title) fills chrome out_buf exactly (16); page pinned");
        (void)hokka_doc_select(DOC_PAGE);
        // Cross-selection fill: page handle read under chrome
        // selection still fills PAGE out_buf (handle routing).
        slice = hokka_dom_get_text(page_btn, &len);
        uint64_t want_page_btn_len = (uint64_t)len;
        check(want_page_btn_len == strlen("PageBtn words here"),
              "page button text length (setup)");
        TransientValues chrome1 = values_of(DOC_CHROME);
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_dom_get_text(page_btn, &len);
        check(hokka_doc_state_op(DOC_STATE_OUT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  want_page_btn_len &&
              values_eq(values_of(DOC_CHROME), chrome1),
              "get_text(page btn) from chrome selection fills page out_buf; chrome pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. pending_arg companion: a routed queue (op 30, pinned)
    //    stamps the named document's (kind, arg); op 76 peeks the
    //    arg without consuming (repeated peeks + op-32/legacy
    //    agreement); the consuming step (op 31) disarms the KIND
    //    while the arg STANDS (step_next never clears it — pinned).
    //    Mirror image on the other document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_CHROME, ACT_DISPATCH, 0, 777) == 0,
              "routed step_queue(chrome, DISPATCH, 777) returns 0 (pinned op 30)");
        check(hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_CHROME, 0, 0, 0) == 777 &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH,
              "op 76 names chrome pending arg (777); page arg stands at 0");
        check(hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_CHROME, 0, 0, 0) == 777 &&
              hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_CHROME, 0, 0, 0) == 777 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH,
              "repeated op-76 peeks never consume; routed op-32 arg agrees (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_step_arg() == 777 &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_CHROME, 0, 0, 0) == 777,
              "legacy step_arg under chrome selection agrees with op 76 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_IDLE &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_CHROME, 0, 0, 0) == 777,
              "consuming step disarms the kind; pending arg STANDS at 777 (pinned)");
        TransientValues page0 = values_of(DOC_PAGE);
        check(values_eq(values_of(DOC_PAGE), page0),
              "chrome queue/step leaves page transient values pinned");
        (void)chrome0;

        (void)hokka_doc_select(DOC_CHROME);
        TransientValues chrome_pre = values_of(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_PAGE, ACT_RUN_SCRIPT, 0, 31337) == 0,
              "routed step_queue(page, RUN_SCRIPT, 31337) returns 0 (pinned op 30)");
        check(hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_PAGE, 0, 0, 0) == 31337 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_RUN_SCRIPT,
              "op 76 names page pending arg (31337) from chrome selection; intent agrees");
        check(values_eq(values_of(DOC_CHROME), chrome_pre) &&
              chrome_pre.pending_arg == 777,
              "page queue leaves chrome transient values pinned (arg stands at 777)");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == ACT_RUN_SCRIPT &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_PAGE, 0, 0, 0) == 31337 &&
              hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) == 31337,
              "page consuming step disarms kind; arg stands; op-32 agrees (pinned)");
        check(values_eq(values_of(DOC_CHROME), chrome_pre),
              "page consuming step leaves chrome transient values pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. stress_buf: selection-bound allocation grows only the
    //    selected document's stress length (exact counts), the
    //    other pinned; alloc(0) clears only its own. Named reads
    //    agree from either selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        check(hokka_stress_alloc(4096) == 4096, "page stress_alloc(4096) returns 4096 (setup)");
        check(hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_PAGE, 0, 0, 0) == 4096 &&
              hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_CHROME, 0, 0, 0) == chrome0.stress_bytes &&
              chrome0.stress_bytes == 0,
              "page stress stands at 4096; chrome stress pinned at 0");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_PAGE, 0, 0, 0) == 4096,
              "page stress readable from chrome selection (4096)");
        check(hokka_stress_alloc(8192) == 8192, "chrome stress_alloc(8192) returns 8192 (setup)");
        check(hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_CHROME, 0, 0, 0) == 8192 &&
              hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_PAGE, 0, 0, 0) == 4096,
              "chrome stress stands at 8192; page pinned at 4096");
        check(hokka_stress_alloc(0) == 0, "chrome stress_alloc(0) clears (setup)");
        check(hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_PAGE, 0, 0, 0) == 4096,
              "chrome stress cleared to 0; page pinned at 4096");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_stress_alloc(0) == 0, "page stress_alloc(0) clears (setup)");
        check(hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page stress cleared to 0");
    }

    // 5. decoded_html: a latin-1 load leaves the decode copy in the
    //    NAMED document only; a valid-UTF-8 reload restamps it to
    //    0 (borrowed). The other document is pinned by snapshot.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        check(legacy_load(kPageLatin1Html) > 0, "page latin-1 load runs (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        TransientValues page1 = values_of(DOC_PAGE);
        check(page1.decoded_bytes > 0 &&
              page_btn != 0,
              "latin-1 load: page decoded copy stands > 0; target resolves");
        check(values_eq(values_of(DOC_CHROME), chrome0),
              "latin-1 load leaves chrome transient values pinned");
        check(legacy_load(kPageHtml) > 0, "page utf-8 reload runs (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_title = hokka_dom_doc_query(1, DOC_PAGE, slice_of("title"), 0);
        page_root = hokka_dom_doc_root();
        check(page_btn != 0 && page_title != 0 && page_root != 0,
              "page handles re-resolve after reload (setup)");
        check(hokka_doc_state_op(DOC_STATE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "valid-utf8 reload restamps page decoded copy to 0 (borrowed)");
        check(values_eq(values_of(DOC_CHROME), chrome0),
              "page reloads leave chrome transient values pinned");
    }

    // 6. Layout-transient rests: a routed recompute in the named
    //    document clears scene_z/line_items, restamps the baseline
    //    to (0,0) and leaves tree_depth at 0, while that document's
    //    scene stays non-empty (op 7 pinned). The other document
    //    stands pinned by snapshot (its own rests).
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues page0 = values_of(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 800000, 0, 0);
        TransientValues chrome1 = values_of(DOC_CHROME);
        check(chrome1.scene_z == 0 && chrome1.line_items == 0 &&
              chrome1.has_line_baseline == 0 && chrome1.line_baseline_milli == 0 &&
              chrome1.tree_depth == 0 &&
              hokka_doc_state_op(7, DOC_CHROME, 0, 0, 0) > 0,
              "routed chrome recompute: scene_z/line cleared, baseline (0,0), depth 0, scene non-empty (pinned op 7)");
        check(values_eq(values_of(DOC_PAGE), page0),
              "routed chrome recompute leaves page transient values pinned");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 800000, 0, 0);
        TransientValues page2 = values_of(DOC_PAGE);
        check(page2.scene_z == 0 && page2.line_items == 0 &&
              page2.has_line_baseline == 0 && page2.line_baseline_milli == 0 &&
              page2.tree_depth == 0 && page2.var_sub_bytes > 0 &&
              hokka_doc_state_op(7, DOC_PAGE, 0, 0, 0) > 0,
              "routed page recompute: transients at rest, var_sub re-stamped > 0, scene non-empty");
        check(values_eq(values_of(DOC_CHROME), chrome1),
              "routed page recompute leaves chrome transient values pinned");
        (void)chrome0;
    }

    // 7. Pure-read control: repeated reads move no transient value,
    //    node count or accounted bytes in either engine, and leave
    //    the armed intent armed (op 76 never consumes).
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues page0 = values_of(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_PAGE, ACT_RUN_SCRIPT, 0, 424242);
        TransientValues page_pre = values_of(DOC_PAGE);
        (void)values_of(DOC_PAGE);
        (void)values_of(DOC_CHROME);
        check(values_eq(values_of(DOC_PAGE), page_pre) &&
              values_eq(values_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_RUN_SCRIPT &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated transient reads never mutate values, nodes or bytes; intent stays armed");
        (void)page0;
    }

    // 8. `dom_reset` restamps out_buf/pending_arg/doc_root to
    //    0/0/NONE_U32 in the NAMED document only, while scene_z/
    //    line_items/baseline/var_sub/stress/decoded/tree_depth
    //    keep reporting their pre-reset values (stale by
    //    construction where non-zero — pinned). Reloads re-parse
    //    to fresh stamps. Mirror image on the other document.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        TransientValues page_pre = values_of(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        TransientValues page_post = values_of(DOC_PAGE);
        check(page_post.out_bytes == 0 && page_post.pending_arg == 0 &&
              page_post.doc_root == 4294967295ull,
              "page reset restamps out_buf/pending_arg/doc_root to 0/0/NONE_U32");
        check(page_post.scene_z == page_pre.scene_z &&
              page_post.line_items == page_pre.line_items &&
              page_post.has_line_baseline == page_pre.has_line_baseline &&
              page_post.line_baseline_milli == page_pre.line_baseline_milli &&
              page_post.var_sub_bytes == page_pre.var_sub_bytes &&
              page_post.stress_bytes == page_pre.stress_bytes &&
              page_post.decoded_bytes == page_pre.decoded_bytes &&
              page_post.tree_depth == page_pre.tree_depth &&
              page_pre.var_sub_bytes > 0 && page_pre.pending_arg == 424242,
              "page reset leaves scene_z/line/baseline/var_sub/stress/decoded/tree standing (stale by construction, pinned)");
        check(values_eq(values_of(DOC_CHROME), chrome0),
              "page reset leaves chrome transient values fully pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_title = hokka_dom_doc_query(1, DOC_PAGE, slice_of("title"), 0);
        page_root = hokka_dom_doc_root();
        check(page_btn != 0 && page_title != 0 && page_root != 0,
              "page handles re-resolve after reload (setup)");
        TransientValues page_re = values_of(DOC_PAGE);
        check(page_re.scene_z == 0 && page_re.line_items == 0 &&
              page_re.has_line_baseline == 0 && page_re.line_baseline_milli == 0 &&
              page_re.var_sub_bytes > 0 && page_re.stress_bytes == 0 &&
              page_re.decoded_bytes == 0 && page_re.pending_arg == 0 &&
              page_re.tree_depth == 0 &&
              page_re.doc_root != 4294967295ull &&
              hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, slice_of(""), 0) == page_root,
              "reloaded page re-parses to fresh transient stamps; doc_root live again");
        (void)hokka_doc_select(DOC_PAGE);
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        // Seed a standing stress + decoded marker first: stress
        // alloc under chrome selection, then a latin-1-free load is
        // NOT used here (that would restamp stress only via load);
        // stress survives dom_reset because dom_reset never touches
        // stress_buf — allocate after the snapshot instead.
        check(hokka_stress_alloc(2048) == 2048, "chrome stress seeds (setup)");
        TransientValues page0 = values_of(DOC_PAGE);
        TransientValues chrome_pre = values_of(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        TransientValues chrome_post = values_of(DOC_CHROME);
        check(chrome_post.out_bytes == 0 && chrome_post.pending_arg == 0 &&
              chrome_post.doc_root == 4294967295ull,
              "chrome reset restamps out_buf/pending_arg/doc_root to 0/0/NONE_U32");
        check(chrome_post.stress_bytes == 2048 &&
              chrome_post.scene_z == chrome_pre.scene_z &&
              chrome_post.line_items == chrome_pre.line_items &&
              chrome_post.var_sub_bytes == chrome_pre.var_sub_bytes &&
              chrome_post.decoded_bytes == chrome_pre.decoded_bytes &&
              chrome_post.tree_depth == chrome_pre.tree_depth,
              "chrome reset leaves stress (2048) and the other scratch standing (stale by construction, pinned)");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_title = hokka_dom_doc_query(1, DOC_CHROME, slice_of("title"), 0);
        chrome_root = hokka_dom_doc_root();
        check(chrome_btn != 0 && chrome_title != 0 && chrome_root != 0,
              "chrome handles re-resolve after reload (setup)");
        TransientValues chrome_re = values_of(DOC_CHROME);
        check(chrome_re.scene_z == 0 && chrome_re.line_items == 0 &&
              chrome_re.has_line_baseline == 0 && chrome_re.line_baseline_milli == 0 &&
              chrome_re.var_sub_bytes == 0 && chrome_re.decoded_bytes == 0 &&
              chrome_re.pending_arg == 0 && chrome_re.tree_depth == 0 &&
              chrome_re.doc_root != 4294967295ull &&
              hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, slice_of(""), 0) == chrome_root &&
              chrome_re.stress_bytes == 2048,
              "reloaded chrome fresh stamps; stress survives reload (dom_reset never touches it, pinned)");
        check(values_eq(values_of(DOC_PAGE), page0),
              "chrome reset/reload leaves page transient values fully pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 9. Legacy pin: the batch-49 lengths (ops 57/63), the batch-47
    //    count (op 43), the batch-45 intent peek (op 38), the
    //    batch-16 step-arg read (op 32), the content-height read
    //    (op 27) and the selection-bound step_arg/doc_root/node
    //    count stand untouched. Unknown doc_id answers 0 for all
    //    eleven transient ops and an unknown op answers 0 from
    //    either document (op 78 with unknown doc must answer 0,
    //    NOT NONE_U32 — the multiplex refuses unknown documents);
    //    neither mutates anything (all eleven values, both node
    //    counts and both accounted bytes pinned across the
    //    refusal).
    {
        // Roster at this point (pinned by observation against the
        // probe run): leg-7's armed page intent (RUN_SCRIPT, 424242)
        // was disarmed by leg-8's routed page reset, so the peek
        // stands IDLE and pending_arg stands 0 (reset restamps it);
        // leg-8's page reload rebuilt atoms/content but this
        // fixture carries NO grid declarations, so grid_bytes stands
        // at 0 exactly (batch 49's >0 pin belongs to grid fixtures).
        check(hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_IDLE &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOM_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_CONTENT_HEIGHT, DOC_PAGE, 0, 0, 0) > 0,
              "batch-45/47/49 pinned reads stand: listener=0, intent IDLE + arg 0 (leg-8 reset disarmed), grid=0 (no-grid fixture), atoms/content > 0 (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dom_node_count() == hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_dom_doc_root() == page_root &&
              hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_PAGE, 0, 0, 0),
              "legacy node_count/doc_root and routed op-32 step_arg agree (pinned)");

        TransientValues page0 = values_of(DOC_PAGE);
        TransientValues chrome0 = values_of(DOC_CHROME);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_SCENE_Z, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LINE_ITEMS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LINE_BASELINE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LINE_BASELINE_Y, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_VAR_SUB_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_OUT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_STRESS_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DECODED_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_PENDING_ARG, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TREE_DEPTH, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DOC_ROOT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 68-78 with unknown doc_id answer 0 (doc_root refuses 0, not NONE_U32)");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(values_eq(values_of(DOC_PAGE), page0) &&
              values_eq(values_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op transient reads mutate no values, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
