// ============================================================================
// judges/multidoc/collection_counts_route_doc_test.c — the per-document
//                                          live collection counts (registered
//                                          listeners, lifecycle tabs and
//                                          in-flight dispatch frames)
//                                          resolve in the named document
//                                          (batch 47)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-46 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. Three live collection lengths on `Engine` have
//   NO named-document read at all — only the selection-bound legacy
//   fragments (tabs: none; listeners: none; frames: hokka_dispatch_depth
//   and batch-14 frame-op 0, both selection-/frame-token-bound):
//   - `Engine.listeners.len` (`u32`, core/types.goose) — listeners EVER
//     registered in the owning engine: `listener_add`
//     (core/dispatch.goose) pushes one record per successful add;
//     `listener_remove` only tombstones (`removed = true`), so the
//     length is monotonic between `dom_reset`s and COUNTS tombstones.
//     Restamped to 0 (array cleared) by `dom_reset`.
//   - `Engine.tabs.len` — lifecycle tabs registered in the owning
//     engine: `tab_register` (core/lifecycle.goose) pushes one
//     `TabRecord` per mint and returns the 1-based id; tab ids are
//     therefore dense (id n exists iff n <= count). NOTHING clears
//     the array — `dom_reset` never touches it (host lifecycle state
//     outlives documents), so the count stands across a routed
//     reset and a reload, and a closed document still reports it.
//   - `Engine.frames.len` — live dispatch depth: `dispatch_begin`
//     pushes one `DispatchFrame` per begin in the TARGET's engine;
//     ends, aborts and `abort_to` pop them. It is the one count of
//     the three that RETURNS to 0 at rest (no dispatch in flight),
//     and a buried-frame protocol error moves it not at all.
//   A trusted host composing page+chrome under one selection could
//   learn none of the three for the OTHER document: registers are
//   observable only through the minted ids themselves (listener ids
//   are routed/tagged, tab ids are per-engine dense), probes like
//   tab-state(n) answer the same fallback (4 Discarded) for "past the
//   end" and "unknown tab", and switching selection to read
//   `hokka_dispatch_depth` disturbs the very composition it polls.
//   The three lengths are small integers and ride the batch-16
//   numeric document-state multiplex as three new ops (no new
//   export, no widening of any pinned op, no signature change):
//       op 43 -> the named document's live `listeners.len`
//       op 44 -> the named document's live `tabs.len`
//       op 45 -> the named document's live `frames.len`
//   Ops 43-45 are the next free slots after op 42 DEFAULT_RUNS
//   (pinned, batch 46); ops 0-42 keep their exact semantics (pinned
//   by the batch-14/16/19/27/43/45/46 judges and re-pinned here for
//   ops 0/10/38-42, frame op 0, the legacy selection-bound depth
//   read and the listener-remove tombstone semantics). An unknown
//   doc_id answers 0 and an unknown op answers 0; neither mutates
//   either engine (reading a length writes nothing). Unlike
//   `budget_bytes`/`limits` (host config, batches 34/35) and the
//   batch-45/46 counters, these are LENGTHS of live records, so
//   `dom_reset` restamps listeners/frames to 0 (the arrays it clears)
//   but leaves tabs standing: a closed page document answers
//   listeners=0/frames=0 with tabs still at its registered count.
//
// WHAT
//   Loads disjoint documents side by side (page: <p id=pagebtn> +
//   <p id=marker>, chrome: <p id=chromebtn>), then requires, from
//   EITHER selection:
//   - ops 43/44/45 name the requested document: after a full load
//     both documents stand at listeners=1 (one setup listener each),
//     tabs=0 in a fresh engine, frames=0 (no dispatch in flight —
//     load itself begins none);
//   - registering listeners advances only the NAMED document's
//     listener count by exactly 1 per add (routed adds ride the
//     handle tag from either selection; the `next_lis_id` batch-45
//     read agrees); removing a listener (its tagged lid) leaves the
//     count standing — tombstones count — and a second remove of the
//     same lid answers 0;
//   - registering tabs advances only the NAMED document's tab count
//     by exactly 1 per mint (dense ids: the mint returns count+1);
//     a tab transition moves no count;
//   - dispatch depth: begin on a chrome target from page selection
//     raises chrome frames to 1 while page stands 0 (mirror image
//     from chrome selection); a second nested begin raises the same
//     document to 2; ends pop back to 0; a buried next/end poll
//     moves no depth; `abort_to(0)` restores 0; the legacy readings
//     agree under their own selection — `hokka_dispatch_depth` and
//     batch-14 frame op 0 (frame 0 = selected engine, tag-only id =
//     its document) stay pinned untouched;
//   - count reads are pure: repeated reads move no count, node
//     count or accounted bytes in either engine;
//   - a legacy listener add / tab register under each selection
//     advances only the selected document's count (selection-bound
//     semantics pinned);
//   - `dom_reset` restamps listeners/frames (0/0) but NOT tabs: a
//     routed reset of page answers listeners/frames 0 there with
//     tabs standing at their registered count and chrome untouched
//     (counts and nodes pinned); the reload re-registers from the
//     fresh stamp while tabs keep accumulating (mirror image);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (all three counts, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: the batch-46 dispatch counters (ops 41/42), the
//     batch-45 trampoline counters (ops 38-40), the batch-14 frame
//     op 0 depth read and the selection-bound
//     `hokka_dispatch_depth` stand untouched; no `__hk_*` prim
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:DISPATCH_SM]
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

// Batch-47 collection counts: 43 listeners, 44 tabs, 45 frames.
#define DOC_STATE_LISTENER_COUNT 43u
#define DOC_STATE_TAB_COUNT      44u
#define DOC_STATE_FRAME_COUNT    45u

// Batch-46 dispatch counters re-pinned here (legacy pin leg).
#define DOC_STATE_ORPHAN_FRAMES 41u
#define DOC_STATE_DEFAULT_RUNS  42u

// Batch-45 trampoline counters re-pinned here (legacy pin leg).
#define DOC_STATE_PENDING_INTENT 38u
#define DOC_STATE_NEXT_LIS_ID    39u
#define DOC_STATE_NEXT_FRAME_ID  40u

// Batch-14 frame op re-pinned here: 0 depth.
#define FRAME_OP_DEPTH 0u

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

// Disjoint fixtures: page carries the dispatch target + marker; chrome its own.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-collection-counts</title></head><body>"
    "<p id=marker>PageMarker words here</p>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-collection-counts</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

// Reads the (listeners, tabs, frames) triple of one document through
// ops 43/44/45. Pure reads: no field moves.
static void count_triple(uint32_t doc_id, uint64_t *listeners,
                         uint64_t *tabs, uint64_t *frames) {
    *listeners = hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, doc_id, 0, 0, 0);
    *tabs = hokka_doc_state_op(DOC_STATE_TAB_COUNT, doc_id, 0, 0, 0);
    *frames = hokka_doc_state_op(DOC_STATE_FRAME_COUNT, doc_id, 0, 0, 0);
}

// True when `doc_id` stands at the expected count triple.
static int triple_is(uint32_t doc_id, uint64_t listeners,
                     uint64_t tabs, uint64_t frames) {
    uint64_t a = 0, b = 0, c = 0;
    count_triple(doc_id, &a, &b, &c);
    return a == listeners && b == tabs && c == frames;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). One setup listener each
    //    (kinds 9201/9203 as in the batch-46 judge). After a full
    //    load neither engine has registered a tab or begun a
    //    dispatch since its `dom_reset`, so both triples stand at
    //    listeners=1/tabs=0/frames=0 — read ops 43-45 back from
    //    page selection; the legacy depth reads agree under their
    //    own selection (pinned).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");
        check(hokka_listener_add(page_marker, 9201, 0, 0) != 0,
              "page marker listener registered (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        check(hokka_listener_add(chrome_btn, 9203, 0, 0) != 0,
              "chrome listener registered (setup)");
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(triple_is(DOC_PAGE, 1, 0, 0) && triple_is(DOC_CHROME, 1, 0, 0),
              "ops 43-45 stand at listeners=1/tabs=0/frames=0 after load");
        check(hokka_dispatch_depth() == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, 0, 0) == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, DOC_CHROME_TAG_C, 0) == 0,
              "legacy depth reads stand at 0 by selection and by tag (pinned)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. Listener registrations advance only the NAMED document's
    //    count, by exactly 1 per add, routed by the handle tag from
    //    either selection. A remove tombstones: the count stands
    //    (the record stays); a second remove answers 0.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t lid = hokka_listener_add(chrome_btn, 9203, 0, 0);
        check(lid != 0, "routed chrome listener registered from page selection (setup)");
        check(triple_is(DOC_CHROME, 2, 0, 0) && triple_is(DOC_PAGE, 1, 0, 0),
              "chrome add advances chrome listeners only (+1)");
        check(hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0) == 3,
              "batch-45 next_lis_id agrees with chrome count+1 (pinned op 39)");

        check(hokka_listener_remove(lid) == 1,
              "tagged chrome listener removes (pinned)");
        check(triple_is(DOC_CHROME, 2, 0, 0) && triple_is(DOC_PAGE, 1, 0, 0),
              "remove tombstones: chrome listener count still stands at 2");
        check(hokka_listener_remove(lid) == 0,
              "second remove of the same lid answers 0 (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        uint32_t plid = hokka_listener_add(page_marker, 9201, 0, 0);
        check(plid != 0, "routed page listener registered from chrome selection (setup)");
        check(triple_is(DOC_PAGE, 2, 0, 0) && triple_is(DOC_CHROME, 2, 0, 0),
              "page add advances page listeners only; chrome pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Tab registrations (batch-16 op 10, pinned write) advance
    //    only the NAMED document's tab count, by exactly 1 per mint;
    //    ids are dense (mint returns the new count). A transition
    //    (op 11) moves no count.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_tabs0 = 0, dummy = 0;
        count_triple(DOC_CHROME, &dummy, &chrome_tabs0, &dummy);
        check(hokka_doc_state_op(10, DOC_PAGE, 0, 0, 4096) == 1 &&
              triple_is(DOC_PAGE, 2, 1, 0) && triple_is(DOC_CHROME, 2, chrome_tabs0, 0),
              "first page tab mints id 1; page tabs only (+1)");
        check(hokka_doc_state_op(10, DOC_PAGE, 0, 0, 8192) == 2 &&
              triple_is(DOC_PAGE, 2, 2, 0),
              "second page tab mints id 2; page tabs advance (+1)");
        check(hokka_doc_state_op(11, DOC_PAGE, 1, 2, 0) == 1 &&
              triple_is(DOC_PAGE, 2, 2, 0) && triple_is(DOC_CHROME, 2, chrome_tabs0, 0),
              "tab transition moves no count in either document (pinned op 11)");

        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(10, DOC_CHROME, 0, 0, 777) == 1 &&
              triple_is(DOC_CHROME, 2, 1, 0) && triple_is(DOC_PAGE, 2, 2, 0),
              "routed chrome tab mints id 1 in chrome only");
    }

    // 4. Dispatch depth: a routed begin raises only the TARGET's
    //    engine frames count; nesting stacks; ends pop; a buried
    //    poll moves nothing; abort_to(0) unwinds to rest. Legacy
    //    depth reads agree under their own selection throughout.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t c_outer = hokka_dispatch_begin(chrome_btn, 9203);
        check(c_outer != 0, "routed chrome frame begun from page selection (setup)");
        check(triple_is(DOC_CHROME, 2, 1, 1) && triple_is(DOC_PAGE, 2, 2, 0),
              "chrome begin raises chrome frames only (+1)");
        check(hokka_dispatch_depth() == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, 0, 0) == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEPTH, c_outer, 0) == 1,
              "legacy depth reads: selection=page 0, frame tag=chrome 1 (pinned)");
        uint32_t c_inner = hokka_dispatch_begin(chrome_btn, 9203);
        check(c_inner != 0 && c_inner != c_outer &&
              triple_is(DOC_CHROME, 2, 1, 2),
              "nested chrome begin stacks chrome frames to 2");
        check(hokka_dispatch_next(c_outer) == 0 &&
              triple_is(DOC_CHROME, 2, 1, 2),
              "buried next poll moves no depth (pinned protocol error)");
        check(hokka_dispatch_end(c_inner) == 1 && hokka_dispatch_end(c_outer) == 1 &&
              triple_is(DOC_CHROME, 2, 1, 0),
              "both chrome frames end; chrome frames back to 0 (rest)");

        (void)hokka_doc_select(DOC_CHROME);
        uint32_t p_frame = hokka_dispatch_begin(page_btn, 9201);
        check(p_frame != 0 &&
              triple_is(DOC_PAGE, 2, 2, 1) && triple_is(DOC_CHROME, 2, 1, 0),
              "routed page begin from chrome selection raises page frames only");
        check(hokka_dispatch_depth() == 0,
              "legacy depth under chrome selection reads chrome frames (pinned)");
        hokka_dispatch_abort_to(0);
        check(triple_is(DOC_PAGE, 2, 2, 1),
              "abort_to(0) under chrome selection unwinds chrome only; page frame live");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dispatch_depth() == 1,
              "legacy depth under page selection reads the live page frame (pinned)");
        hokka_dispatch_abort_to(0);
        check(triple_is(DOC_PAGE, 2, 2, 0) && triple_is(DOC_CHROME, 2, 1, 0),
              "page abort_to(0) unwinds the page frame; both at rest");
    }

    // 5. Count reads are pure, and legacy selection-bound writes
    //    advance only the selected document's count.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t p_lis = 0, p_tabs = 0, p_fr = 0, c_lis = 0, c_tabs = 0, c_fr = 0;
        count_triple(DOC_PAGE, &p_lis, &p_tabs, &p_fr);
        count_triple(DOC_CHROME, &c_lis, &c_tabs, &c_fr);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(triple_is(DOC_PAGE, p_lis, p_tabs, p_fr) &&
              triple_is(DOC_CHROME, c_lis, c_tabs, c_fr) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated count reads never mutate either engine");

        check(hokka_listener_add(page_marker, 9201, 0, 0) != 0 &&
              triple_is(DOC_PAGE, p_lis + 1, p_tabs, p_fr) &&
              triple_is(DOC_CHROME, c_lis, c_tabs, c_fr),
              "legacy page listener add advances page listeners only (selection-bound)");
        check(hokka_tab_register(1024) == p_tabs + 1 &&
              triple_is(DOC_PAGE, p_lis + 1, p_tabs + 1, p_fr) &&
              triple_is(DOC_CHROME, c_lis, c_tabs, c_fr),
              "legacy page tab register advances page tabs only (selection-bound)");

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_listener_add(chrome_btn, 9203, 0, 0) != 0 &&
              triple_is(DOC_CHROME, c_lis + 1, c_tabs, c_fr) &&
              triple_is(DOC_PAGE, p_lis + 1, p_tabs + 1, p_fr),
              "legacy chrome listener add advances chrome listeners only");
        check(hokka_tab_register(2048) == c_tabs + 1 &&
              triple_is(DOC_CHROME, c_lis + 1, c_tabs + 1, c_fr) &&
              triple_is(DOC_PAGE, p_lis + 1, p_tabs + 1, p_fr),
              "legacy chrome tab register advances chrome tabs only");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. `dom_reset` restamps listeners/frames to 0 but NOT tabs:
    //    a routed reset of the page from page selection answers
    //    listeners/frames 0 there with page tabs standing at their
    //    registered count and accounted bytes clipping to 0, while
    //    chrome stands pinned (counts and nodes). The reload
    //    re-registers listeners from the fresh stamp; tabs keep
    //    accumulating across the reload. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t c_lis = 0, c_tabs = 0, c_fr = 0;
        count_triple(DOC_CHROME, &c_lis, &c_tabs, &c_fr);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t p_lis = 0, p_tabs = 0, p_fr = 0;
        count_triple(DOC_PAGE, &p_lis, &p_tabs, &p_fr);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(triple_is(DOC_PAGE, 0, p_tabs, 0),
              "page reset restamps listeners/frames to 0; page tabs stand (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(triple_is(DOC_CHROME, c_lis, c_tabs, c_fr) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome counts and nodes pinned");
        check(legacy_load(kPageHtml) > 0 && triple_is(DOC_PAGE, 0, p_tabs, 0),
              "reloaded page stands at listeners=0/frames=0 until re-registered; tabs stand");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0 &&
              hokka_listener_add(page_marker, 9201, 0, 0) != 0 &&
              triple_is(DOC_PAGE, 1, p_tabs, 0),
              "reloaded page re-registers from the fresh stamp; tabs accumulated");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t p_lis = 0, p_tabs = 0, p_fr = 0;
        count_triple(DOC_PAGE, &p_lis, &p_tabs, &p_fr);
        uint64_t c_lis = 0, c_tabs = 0, c_fr = 0;
        count_triple(DOC_CHROME, &c_lis, &c_tabs, &c_fr);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(triple_is(DOC_CHROME, 0, c_tabs, 0),
              "chrome reset restamps listeners/frames to 0; chrome tabs stand");
        check(legacy_load(kChromeHtml) > 0 && triple_is(DOC_CHROME, 0, c_tabs, 0),
              "reloaded chrome stands at listeners=0/frames=0; tabs stand");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0 && hokka_listener_add(chrome_btn, 9203, 0, 0) != 0 &&
              triple_is(DOC_CHROME, 1, c_tabs, 0) &&
              triple_is(DOC_PAGE, p_lis, p_tabs, p_fr),
              "reloaded chrome re-registers; page triples pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin: the batch-46 dispatch counters (ops 41/42),
    //    the batch-45 trampoline counters (ops 38-40) and the
    //    batch-14 frame op 0 depth read stand untouched. Unknown
    //    doc_id answers 0 for all three count ops and an unknown op
    //    answers 0 from either document; neither mutates anything
    //    (all triples, both node counts and both accounted bytes
    //    pinned across the refusal).
    {
        uint64_t page_orph0 = hokka_doc_state_op(DOC_STATE_ORPHAN_FRAMES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_runs0 = hokka_doc_state_op(DOC_STATE_DEFAULT_RUNS, DOC_CHROME, 0, 0, 0);
        uint64_t page_nextlis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ORPHAN_FRAMES, DOC_PAGE, 0, 0, 0) == page_orph0 &&
              hokka_doc_state_op(DOC_STATE_DEFAULT_RUNS, DOC_CHROME, 0, 0, 0) == chrome_runs0 &&
              page_nextlis0 == hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, DOC_PAGE, 0, 0, 0) + 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_PAGE, 0, 0, 0) >= 1 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == 0,
              "batch-45/46 counters and frame depth stand after reloads (pinned)");
        check(hokka_dispatch_frame_op(FRAME_OP_DEPTH, 0, 0) == 0 &&
              hokka_dispatch_depth() == 0,
              "batch-14 frame op 0 and legacy depth stand at rest (pinned)");

        uint64_t p_lis = 0, p_tabs = 0, p_fr = 0, c_lis = 0, c_tabs = 0, c_fr = 0;
        count_triple(DOC_PAGE, &p_lis, &p_tabs, &p_fr);
        count_triple(DOC_CHROME, &c_lis, &c_tabs, &c_fr);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_LISTENER_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FRAME_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 43-45 with unknown doc_id answer 0");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(triple_is(DOC_PAGE, p_lis, p_tabs, p_fr) &&
              triple_is(DOC_CHROME, c_lis, c_tabs, c_fr) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op count reads mutate no triples, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
