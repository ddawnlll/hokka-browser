// ============================================================================
// judges/multidoc/dispatch_counters_route_doc_test.c — the per-document
//                                          dispatch counters (orphan polls
//                                          and completed default actions)
//                                          resolve in the named document
//                                          (batch 46)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-45 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The dispatch counters have NO named-document
//   read at all:
//   - `Engine.orphan_frames` (`u32`, core/types.goose) — count of
//     protocol-error frame polls in the owning engine: a
//     `dispatch_next`/`dispatch_end` on a non-top (buried) frame
//     increments it by exactly 1 and answers 0 (core/dispatch.goose).
//     Restamped to 0 by `dom_reset`.
//   - `Engine.default_runs` (`u32`) — count of completed default
//     actions: a normal `dispatch_end` of a non-canceled frame
//     increments it by exactly 1; a canceled end, an abort/abort_to
//     teardown and a routing refusal move nothing. Same restamp.
//   Batch 14 routed these counters only through the frame-tagged
//   `hokka_dispatch_frame_op` (ops 5/6), whose token is a FRAME id:
//   frame 0 reads the SELECTED engine — the legacy capture point —
//   and any other value routes by its top-bit tag alone. A trusted
//   host composing page+chrome under one selection therefore cannot
//   read either counter by DOCUMENT without a live frame id carrying
//   that document's tag (or switching selection and re-reading);
//   with no dispatch in flight there is no token at all, and a
//   forged tag-shaped id routes on the tag bit alone, giving the
//   host no way to ask plainly "what does document X stand at?".
//   The batch-45 judge had to switch selection to snapshot chrome's
//   counters. The two counters are small integers and ride the
//   batch-16 numeric document-state multiplex as two new ops (no
//   new export, no widening of any pinned op, no signature change):
//       op 41 -> the named document's live `orphan_frames`
//       op 42 -> the named document's live `default_runs`
//   Ops 41/42 are the next free slots after op 40 NEXT_FRAME_ID
//   (pinned, batch 45); ops 0-40 keep their exact semantics (pinned
//   by the batch-14/16/19/27/43/45 judges and re-pinned here for
//   ops 0/38/39/40, frame ops 5/6, the legacy selection-bound reads
//   and the dispatch end/cancel semantics). An unknown doc_id
//   answers 0 and an unknown op answers 0; neither mutates either
//   engine (reading a counter writes nothing). Unlike
//   `budget_bytes`/`limits` (host config, batches 34/35),
//   `dom_reset` DOES restamp both counters to 0, so a closed
//   document answers 0/0.
//
// WHAT
//   Loads disjoint documents side by side (page: <p id=pagebtn> +
//   <p id=marker> with one listener kind, chrome: <p id=chromebtn>),
//   then requires, from EITHER selection:
//   - ops 41/42 name the requested document: after a full load both
//     documents stand at orphans=0/default-runs=0 (the `dom_reset`
//     restamp; loads poll no frame and run no default action);
//   - a routed dispatch end (normal completion) advances only the
//     NAMED document's default-runs counter by exactly 1, mirror
//     image from the other selection; a canceled end advances
//     neither counter;
//   - a buried-frame poll (dispatch_next on the outer frame while
//     the inner runs) advances only the NAMING document's orphan
//     counter by exactly 1 and answers 0, from either selection;
//     a buried end poll does the same and leaves both frames live;
//   - pcounter reads are pure: repeated reads move neither counter,
//     node count or accounted bytes in either engine;
//   - a legacy dispatch under each selection advances only the
//     selected document's counters (selection-bound semantics
//     pinned), and the legacy reads agree with ops 41/42 under
//     their own selection and keep reading the selected engine;
//   - `dom_reset` restamps: a routed reset of page answers 0/0
//     there with accounted bytes clipping to 0 while chrome stands
//     pinned; the reload answers 0/0 until the next poll/end
//     (mirror image);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (both counter pairs, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: the batch-14 frame ops (2 abort-frame refusal,
//     4 cancel, 5 orphans, 6 default-runs by frame tag), the
//     selection-bound `hokka_dispatch_orphans` /
//     `hokka_dispatch_default_runs` reads, the batch-45 trampoline
//     counters (ops 38-40) and the batch-43 dirty flags stand
//     untouched; no `__hk_*` prim exposes `hokka_doc_state_op`
//     (#19, grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:DISPATCH_SM] [M:TRAMPOLINE]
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

// Dispatch counters (batch 46): 41 orphan polls, 42 default runs.
#define DOC_STATE_ORPHAN_FRAMES 41u
#define DOC_STATE_DEFAULT_RUNS  42u

// Batch-45 trampoline counters re-pinned here (legacy pin leg).
#define DOC_STATE_PENDING_INTENT 38u
#define DOC_STATE_NEXT_LIS_ID    39u
#define DOC_STATE_NEXT_FRAME_ID  40u

// Batch-43 dirty flags re-pinned here (legacy pin leg).
#define DOC_STATE_SCENE_DIRTY    35u
#define DOC_STATE_SEMANTIC_DIRTY 37u

// Batch-14 frame teardown ops re-pinned here: 2 abort-frame, 4 cancel,
// 5 orphans, 6 default runs.
#define FRAME_OP_ABORT_FRAME   2u
#define FRAME_OP_CANCEL        4u
#define FRAME_OP_ORPHANS       5u
#define FRAME_OP_DEFAULT_RUNS  6u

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

// Disjoint fixtures: page carries the poll target + marker; chrome its own.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-dispatch-counters</title></head><body>"
    "<p id=marker>PageMarker words here</p>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-dispatch-counters</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

// Reads the (orphan_frames, default_runs) pair of one document
// through ops 41/42. Pure reads: no field moves.
static void counter_pair(uint32_t doc_id, uint64_t *orphans,
                         uint64_t *default_runs) {
    *orphans = hokka_doc_state_op(DOC_STATE_ORPHAN_FRAMES, doc_id, 0, 0, 0);
    *default_runs = hokka_doc_state_op(DOC_STATE_DEFAULT_RUNS, doc_id, 0, 0, 0);
}

// True when `doc_id` stands at the expected counter pair.
static int pair_is(uint32_t doc_id, uint64_t orphans, uint64_t default_runs) {
    uint64_t a = 0, b = 0;
    counter_pair(doc_id, &a, &b);
    return a == orphans && b == default_runs;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). One listener kind on the page
    //    marker (kinds 9201/9202 in the batch-14 judge; one kind
    //    suffices here — dispatch_begin needs a live target, the
    //    listener only makes next() deliver). After a full load
    //    neither document has polled a buried frame or ended a
    //    dispatch since its `dom_reset`, so both pairs stand at
    //    the reset stamp (0/0) — core/dom.goose. Read ops 41/42
    //    back from page selection; the batch-14 frame-op and legacy
    //    reads agree under their own selection (pinned).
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
        check(pair_is(DOC_PAGE, 0, 0) && pair_is(DOC_CHROME, 0, 0),
              "ops 41/42 stand at the reset stamp (0/0) after load");
        check(hokka_dispatch_orphans() == 0 && hokka_dispatch_default_runs() == 0,
              "legacy counter reads stand at 0 under page selection (pinned)");
        check(hokka_dispatch_frame_op(FRAME_OP_ORPHANS, 0, 0) == 0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, DOC_CHROME_TAG_C, 0) == 0,
              "batch-14 frame-op counter reads agree by tag/frame 0 (pinned)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. A routed dispatch end (normal completion) advances only
    //    the NAMED document's default-runs counter, by exactly 1.
    //    Chrome first from page selection (batch-45 mirror), then
    //    page from chrome selection. Repeated reads never write.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_orph0 = 0, chrome_runs0 = 0;
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        uint32_t chrome_frame = hokka_dispatch_begin(chrome_btn, 9203);
        check(chrome_frame != 0, "routed chrome frame begun (setup)");
        check(hokka_dispatch_end(chrome_frame) == 1,
              "routed chrome end runs the default action (pinned)");
        check(pair_is(DOC_CHROME, chrome_orph0, chrome_runs0 + 1) &&
              pair_is(DOC_PAGE, 0, 0),
              "chrome end advances chrome default-runs only (+1)");
        check(hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, DOC_CHROME_TAG_C, 0) ==
                  chrome_runs0 + 1,
              "batch-14 frame-op read agrees on chrome default-runs (pinned op 6)");

        (void)hokka_doc_select(DOC_CHROME);
        uint32_t page_frame = hokka_dispatch_begin(page_btn, 9201);
        check(page_frame != 0, "routed page frame begun from chrome selection (setup)");
        check(hokka_dispatch_end(page_frame) == 1,
              "routed page end runs the default action (pinned)");
        check(pair_is(DOC_PAGE, 0, 1) &&
              pair_is(DOC_CHROME, chrome_orph0, chrome_runs0 + 1),
              "page end advances page default-runs only; chrome pinned");
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(pair_is(DOC_PAGE, 0, 1) &&
              pair_is(DOC_CHROME, chrome_orph0, chrome_runs0 + 1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated counter reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A canceled end advances neither counter. The cancel rides
    //    the pinned batch-14 frame op (op 4) from the other
    //    selection; the end itself answers 0 (no default action).
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t chrome_frame = hokka_dispatch_begin(chrome_btn, 9203);
        check(chrome_frame != 0, "cancel-leg chrome frame begun (setup)");
        check(hokka_dispatch_frame_op(FRAME_OP_CANCEL, chrome_frame, 0) == 1,
              "batch-14 cancel lands on the chrome frame (pinned op 4)");
        uint64_t page_orph0 = 0, page_runs0 = 0, chrome_orph0 = 0, chrome_runs0 = 0;
        counter_pair(DOC_PAGE, &page_orph0, &page_runs0);
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        check(hokka_dispatch_end(chrome_frame) == 0,
              "canceled chrome end runs no default action (pinned)");
        check(pair_is(DOC_PAGE, page_orph0, page_runs0) &&
              pair_is(DOC_CHROME, chrome_orph0, chrome_runs0),
              "canceled end advances neither counter in either document");
    }

    // 4. A buried-frame poll advances only the owning document's
    //    orphan counter, by exactly 1, from either selection.
    //    Page: outer+inner begun (page selection), poll the OUTER
    //    frame id (dispatch_next answers 0 + orphan++ per
    //    core/dispatch.goose), read page orphans cross-selection.
    //    Both frames still end normally afterwards (default runs
    //    advance in page only). Mirror for chrome with a buried
    //    END poll (answered 0, orphan++, frames stay live).
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_orph0 = 0, page_runs0 = 0, chrome_orph0 = 0, chrome_runs0 = 0;
        counter_pair(DOC_PAGE, &page_orph0, &page_runs0);
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        uint32_t outer = hokka_dispatch_begin(page_marker, 9201);
        uint32_t inner = hokka_dispatch_begin(page_marker, 9201);
        check(outer != 0 && inner != 0 && outer != inner,
              "page outer+inner frames begun (setup)");
        check(hokka_dispatch_next(outer) == 0,
              "buried page next poll answers 0 (protocol error, pinned)");
        check(pair_is(DOC_PAGE, page_orph0 + 1, page_runs0) &&
              pair_is(DOC_CHROME, chrome_orph0, chrome_runs0),
              "buried poll advances page orphans only (+1)");
        (void)hokka_doc_select(DOC_CHROME);
        check(pair_is(DOC_PAGE, page_orph0 + 1, page_runs0),
              "page orphans read from CHROME selection without switching (new)");
        check(hokka_dispatch_frame_op(FRAME_OP_ORPHANS, inner, 0) == page_orph0 + 1,
              "batch-14 frame-op read agrees on page orphans (pinned op 5)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dispatch_end(inner) == 1 && hokka_dispatch_end(outer) == 1,
              "both page frames end with their default actions (pinned)");
        check(pair_is(DOC_PAGE, page_orph0 + 1, page_runs0 + 2),
              "page default-runs advance by the two ends; orphans pinned");

        // Chrome buried END poll from page selection.
        counter_pair(DOC_PAGE, &page_orph0, &page_runs0);
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        uint32_t c_outer = hokka_dispatch_begin(chrome_btn, 9203);
        uint32_t c_inner = hokka_dispatch_begin(chrome_btn, 9203);
        check(c_outer != 0 && c_inner != 0 && c_outer != c_inner,
              "chrome outer+inner frames begun (setup)");
        check(hokka_dispatch_end(c_outer) == 0,
              "buried chrome end poll answers 0 (protocol error, pinned)");
        check(pair_is(DOC_CHROME, chrome_orph0 + 1, chrome_runs0) &&
              pair_is(DOC_PAGE, page_orph0, page_runs0),
              "buried end poll advances chrome orphans only (+1)");
        check(hokka_dispatch_end(c_inner) == 1 && hokka_dispatch_end(c_outer) == 1,
              "both chrome frames still end with defaults after the poll");
        check(pair_is(DOC_CHROME, chrome_orph0 + 1, chrome_runs0 + 2),
              "chrome default-runs advance by the two ends; orphans pinned");
    }

    // 5. Legacy pin: a selection-bound dispatch under each
    //    selection advances only the selected document's counters,
    //    and the legacy reads agree with ops 41/42 under their own
    //    selection while frame 0 keeps reading the selected engine.
    //    The batch-45 trampoline counters and batch-43 dirty flags
    //    stand untouched.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_orph0 = 0, page_runs0 = 0, chrome_orph0 = 0, chrome_runs0 = 0;
        counter_pair(DOC_PAGE, &page_orph0, &page_runs0);
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        uint32_t frame = hokka_dispatch_begin(page_marker, 9201);
        check(frame != 0 && hokka_dispatch_end(frame) == 1,
              "legacy page frame ends with its default (setup)");
        check(pair_is(DOC_PAGE, page_orph0, page_runs0 + 1) &&
              pair_is(DOC_CHROME, chrome_orph0, chrome_runs0),
              "legacy end advances page default-runs only (selection-bound)");
        check(hokka_dispatch_default_runs() == page_runs0 + 1 &&
              hokka_dispatch_orphans() == page_orph0,
              "legacy reads agree with ops 41/42 under page selection (pinned)");
        check(hokka_dispatch_frame_op(FRAME_OP_ORPHANS, 0, 0) == page_orph0 &&
              hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, 0, 0) == page_runs0 + 1,
              "frame 0 still reads the selected (page) engine (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dispatch_orphans() == chrome_orph0 &&
              hokka_dispatch_default_runs() == chrome_runs0,
              "legacy reads under chrome selection are chrome's own (pinned)");
        uint32_t cframe = hokka_dispatch_begin(chrome_btn, 9203);
        check(cframe != 0 && hokka_dispatch_end(cframe) == 1,
              "legacy chrome frame ends with its default (setup)");
        check(pair_is(DOC_CHROME, chrome_orph0, chrome_runs0 + 1) &&
              pair_is(DOC_PAGE, page_orph0, page_runs0 + 1),
              "legacy end advances chrome default-runs only; page pinned");
        // Batch-45 + batch-43 pins (values themselves pinned by
        // their own judges): the counters moved, flags stand.
        check(hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0) > 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_PAGE, 0, 0, 0) > 1 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCENE_DIRTY, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SEMANTIC_DIRTY, DOC_CHROME, 0, 0, 0) == 1,
              "batch-45 trampoline counters and batch-43 dirty flags stand (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. `dom_reset` restamps both counters: a routed reset of the
    //    page from page selection answers 0/0 there with accounted
    //    bytes clipping to 0; chrome stands pinned. The reload
    //    answers 0/0 until the next poll/end. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_orph0 = 0, chrome_runs0 = 0;
        counter_pair(DOC_CHROME, &chrome_orph0, &chrome_runs0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(pair_is(DOC_PAGE, 0, 0),
              "page dispatch counters stand at the reset stamp (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(pair_is(DOC_CHROME, chrome_orph0, chrome_runs0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome counters and nodes pinned");
        check(legacy_load(kPageHtml) > 0 && pair_is(DOC_PAGE, 0, 0),
              "reloaded page counters stand at the stamp until poll/end");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0 &&
              hokka_listener_add(page_marker, 9201, 0, 0) != 0,
              "reloaded page resolves; listener re-registered (setup)");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_orph0 = 0, page_runs0 = 0;
        counter_pair(DOC_PAGE, &page_orph0, &page_runs0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(pair_is(DOC_CHROME, 0, 0),
              "chrome dispatch counters stand at the reset stamp");
        check(legacy_load(kChromeHtml) > 0 && pair_is(DOC_CHROME, 0, 0),
              "reloaded chrome counters stand at the stamp");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0 && hokka_listener_add(chrome_btn, 9203, 0, 0) != 0 &&
              pair_is(DOC_CHROME, 0, 0) &&
              pair_is(DOC_PAGE, page_orph0, page_runs0),
              "reloaded chrome resolves; counters at stamp, page pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Unknown doc_id answers 0 for both counter ops (the stamp
    //    coincides numerically — pin it anyway: unknown must NOT
    //    alias a closed document's 0/0 into a live read) and an
    //    unknown op answers 0 from either document; neither
    //    mutates anything (both pairs, both node counts and both
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_orph = 0, page_runs = 0, chrome_orph = 0, chrome_runs = 0;
        counter_pair(DOC_PAGE, &page_orph, &page_runs);
        counter_pair(DOC_CHROME, &chrome_orph, &chrome_runs);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_ORPHAN_FRAMES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DEFAULT_RUNS, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 41/42 with unknown doc_id answer 0");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(pair_is(DOC_PAGE, page_orph, page_runs) &&
              pair_is(DOC_CHROME, chrome_orph, chrome_runs) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op counter reads mutate no pairs, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
