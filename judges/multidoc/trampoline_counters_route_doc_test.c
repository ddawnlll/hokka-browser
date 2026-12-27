// ============================================================================
// judges/multidoc/trampoline_counters_route_doc_test.c — the per-document
//                                          trampoline counters and the
//                                          armed intent peek resolve in
//                                          the named document (batch 45)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-44 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The trampoline's dispatch counters have NO
//   named-document read at all:
//   - `Engine.next_lis_id` (`u32`, core/types.goose) — the next
//     listener id the owning engine will mint (`listener_add`,
//     core/dispatch.goose; chrome ids are minted plain and OR-ed
//     with DOC_CHROME_TAG by the routed export). Restamped to 1 by
//     `dom_reset` and advanced by exactly 1 per successful
//     registration in that document only.
//   - `Engine.next_frame_id` (`u32`) — the next dispatch frame id
//     (`dispatch_begin`; same tagging). Same restamp/advance rule.
//   - `Engine.pending_intent` (`u32`) — the armed blind-trampoline
//     intent kind (ACT_IDLE=0, ACT_RUN_SCRIPT=1, ACT_MICROTASKS=2,
//     ACT_DISPATCH=3, ACT_SUBMIT_GPU=4, ACT_WAIT_OS=5). Batch 19
//     routed the WRITE (op 30 STEP_QUEUE) and the CONSUMING read
//     (op 31 STEP: `step_next` clears `pending_intent` to ACT_IDLE
//     then derives ACT_SUBMIT_GPU/ACT_WAIT_OS from the dirty flag),
//     plus the arg (op 32 STEP_ARG, which survives consumption).
//     The kind itself is observable only by consuming it — a host
//     composing page+chrome under one selection cannot tell WHAT
//     is armed in the other document, or whether anything is armed
//     at all, without stepping (and thereby disarming) it, or
//     switching selection and stepping. A clean document's
//     derivation (0 when no intent is queued, ignoring scene
//     dirtiness) is likewise invisible: op 31 answers ACT_WAIT_OS
//     (5) or ACT_SUBMIT_GPU (4), never the standing 0.
//   A trusted host driver composing both documents under one
//   selection cannot tell which listener/frame id either document
//   will mint next (e.g. to pre-validate a forged-candidate id
//   against the owning engine, or to prove a routed registration
//   landed in the named document rather than the selected one),
//   nor peek at the other document's armed intent without
//   consuming it. The three counters are small integers and ride
//   the batch-16 numeric document-state multiplex as three new
//   ops (no new export, no widening of any pinned op, no
//   signature change):
//       op 38 -> the named document's live `pending_intent`
//                (raw armed kind; 0 = nothing queued, NOT the
//                op-31 derivation — the only writer that arms a
//                non-zero value is the routed/legacy step queue,
//                `dom_reset` restamps ACT_IDLE)
//       op 39 -> the named document's live `next_lis_id`
//                (plain per-engine counter, untagged; restamped
//                to 1 by `dom_reset`)
//       op 40 -> the named document's live `next_frame_id`
//                (plain per-engine counter, untagged; restamped
//                to 1 by `dom_reset`)
//   Ops 38-40 are the next free slots after op 37 SEMANTIC_DIRTY
//   (pinned, batch 43); ops 0-37 keep their exact semantics
//   (pinned by the batch-16/19/27/43 judges and re-pinned here for
//   ops 0/30/31/32). An unknown doc_id answers 0 and an unknown op
//   answers 0; neither mutates either engine (reading a counter
//   writes nothing — op 31's consumption is NOT invoked here).
//   No new legacy read export exists for the counters or the raw
//   armed kind (only the consuming step / selection-bound orphan
//   and default-run reads, batch-14 frame ops 5/6), so nothing
//   changes semantics; the reads widen only the trusted C/Rust
//   host surface. Unlike `budget_bytes`/`limits` (host config,
//   batch 34/35), `dom_reset` DOES restamp all three, so a closed
//   document answers 0/1/1.
//
// WHAT
//   Loads disjoint documents side by side (page: <p id=pagebtn>,
//   chrome: <p id=chromebtn>), then requires, from EITHER selection:
//   - ops 38-40 name the requested document: after a full load both
//     documents stand at intent=0/next-lis=1/next-frame=1 (the
//     `dom_reset` restamp; loads arm no intent);
//   - a routed listener registration (batch-13 tagged mint) advances
//     only the NAMED document's next-lis counter by exactly 1, and
//     the minted plain id equals the counter read before the call
//     (chrome's tagged id carries the same plain value); a routed
//     dispatch begin advances only the named document's next-frame
//     counter the same way, in the mirror image from the other
//     selection;
//   - the armed intent is peekable without consuming: a routed
//     queue (op 30) on chrome alone stands chrome intent at the
//     queued kind with page pinned at 0; repeated peeks never
//     disarm (op 31 still returns the kind afterwards, and only
//     then does the peek fall to 0 while op 31 derives WAIT_OS);
//   - removal / end never rewind a counter: removing the chrome
//     listener and ending its frame leave both counters standing
//     (ids are monotonic per document between resets);
//   - a legacy registration/queue under page selection advances
//     only page (selection-bound semantics pinned), mirror for
//     chrome;
//   - `dom_reset` restamps: a routed reset of page answers
//     intent=0/next-lis=1/next-frame=1 there with accounted bytes
//     clipping to 0 while chrome stands pinned; the reload answers
//     the stamp until the next registration (mirror image);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (both counter triples, both node counts and both
//     accounted bytes pinned across the refusal; note unknown doc
//     answers 0 for every op, including the counters whose
//     closed-document stamp is 1);
//   - legacy pin: the batch-19 routed step ops (30/31/32), the
//     batch-14 frame-op counter reads (orphans op 5 /
//     default-runs op 6), the selection-bound `hokka_step` /
//     `hokka_step_arg` / `hokka_dispatch_orphans` reads and the
//     batch-43 dirty flags stand untouched.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:TRAMPOLINE] [M:DISPATCH_SM]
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

// Batch-19 routed step ops re-pinned here: 30 queue, 31 step
// (consuming), 32 step arg.
#define DOC_STATE_STEP_QUEUE 30u
#define DOC_STATE_STEP       31u
#define DOC_STATE_STEP_ARG   32u

// Trampoline counters (batch 45): 38 armed intent peek, 39 next
// listener id, 40 next frame id.
#define DOC_STATE_PENDING_INTENT 38u
#define DOC_STATE_NEXT_LIS_ID    39u
#define DOC_STATE_NEXT_FRAME_ID  40u

// Batch-43 dirty flags re-pinned here (legacy pin leg).
#define DOC_STATE_SCENE_DIRTY    35u
#define DOC_STATE_SEMANTIC_DIRTY 37u

// Batch-14 frame teardown ops re-pinned here: 5 orphans, 6 default runs.
#define FRAME_OP_ORPHANS      5u
#define FRAME_OP_DEFAULT_RUNS 6u

// Trampoline intent kinds (core/types.goose).
#define ACT_IDLE    0u
#define ACT_DISPATCH 3u
#define ACT_WAIT_OS 5u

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

// Disjoint fixtures: each document carries one named paragraph.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-counters</title></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-counters</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

// Reads the (armed intent, next listener id, next frame id) triple
// of one document through ops 38-40. Pure reads: no field moves.
static void counter_triple(uint32_t doc_id, uint64_t *intent,
                           uint64_t *next_lis, uint64_t *next_frame) {
    *intent = hokka_doc_state_op(DOC_STATE_PENDING_INTENT, doc_id, 0, 0, 0);
    *next_lis = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, doc_id, 0, 0, 0);
    *next_frame = hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, doc_id, 0, 0, 0);
}

// True when `doc_id` stands at the expected counter triple.
static int triple_is(uint32_t doc_id, uint64_t intent, uint64_t next_lis,
                     uint64_t next_frame) {
    uint64_t a = 0, b = 0, c = 0;
    counter_triple(doc_id, &a, &b, &c);
    return a == intent && b == next_lis && c == next_frame;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). After a full load neither
    //    document has armed an intent or minted a listener/frame id
    //    since its `dom_reset`, so both triples stand at the reset
    //    stamp (intent 0, next-lis 1, next-frame 1) — core/dom.goose.
    //    Read ops 38-40 back from page selection. Note the raw
    //    intent stands 0 while the consuming op 31 derives
    //    WAIT_OS (5) on a clean document (pinned): only the peek
    //    distinguishes "nothing queued" from "queued kind 5".
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page #pagebtn resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome button handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(triple_is(DOC_PAGE, 0, 1, 1) && triple_is(DOC_CHROME, 0, 1, 1),
              "ops 38-40 stand at the reset stamp (0/1/1) after load");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == ACT_WAIT_OS &&
              triple_is(DOC_PAGE, 0, 1, 1),
              "consuming step derives WAIT_OS; peek still stands 0 (pinned op 31)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. A routed listener registration advances only the NAMED
    //    document's next-lis counter, by exactly 1, and the minted
    //    plain id equals the counter read before the call. Chrome
    //    mints tagged: the plain value under the tag matches the
    //    pre-read. Mirror from chrome selection; repeated reads
    //    never write either engine.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0);
        uint32_t chrome_lis = hokka_listener_add(chrome_btn, 1, 0, 0);
        check(chrome_lis != 0 && (chrome_lis & ~DOC_CHROME_TAG_C) == chrome_lis0 &&
              (chrome_lis & DOC_CHROME_TAG_C) != 0,
              "routed listener_add(chrome) mints the pre-read plain id (tagged)");
        check(triple_is(DOC_CHROME, 0, chrome_lis0 + 1, 1) &&
              triple_is(DOC_PAGE, 0, page_lis0, 1),
              "chrome registration advances chrome next-lis only (+1)");
        check(hokka_listener_add(chrome_btn, 1, 0, 0) == (chrome_lis0 + 1) + DOC_CHROME_TAG_C,
              "second chrome registration mints the next id (pinned tagging)");

        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_lis1 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0);
        uint32_t page_lis = hokka_listener_add(page_btn, 1, 0, 0);
        check(page_lis == page_lis1 && page_lis != 0,
              "routed listener_add(page) mints the pre-read plain id from chrome selection");
        check(triple_is(DOC_PAGE, 0, page_lis1 + 1, 1) &&
              triple_is(DOC_CHROME, 0, chrome_lis0 + 2, 1),
              "page registration advances page next-lis only; chrome pinned");
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(triple_is(DOC_PAGE, 0, page_lis1 + 1, 1) &&
              triple_is(DOC_CHROME, 0, chrome_lis0 + 2, 1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated counter reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed dispatch begin advances only the named document's
    //    next-frame counter, by exactly 1, minting the pre-read
    //    plain id (tagged for chrome) — from either selection. The
    //    frame ends normally (default action runs, batch-14 op 6
    //    counter advances in that document only) and removal/end
    //    never rewind either counter.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_frame0 = hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_runs0 = hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        chrome_runs0 = hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, DOC_CHROME_TAG_C, 0);
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t chrome_frame = hokka_dispatch_begin(chrome_btn, 1);
        check(chrome_frame != 0 && (chrome_frame & ~DOC_CHROME_TAG_C) == chrome_frame0 &&
              (chrome_frame & DOC_CHROME_TAG_C) != 0,
              "routed dispatch_begin(chrome) mints the pre-read plain frame id (tagged)");
        check(hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_CHROME, 0, 0, 0) == chrome_frame0 + 1 &&
              triple_is(DOC_PAGE, 0, 2, 1),
              "chrome begin advances chrome next-frame only (+1); page pinned");
        check(hokka_dispatch_end(chrome_frame) == 1,
              "dispatch_end(chrome frame) runs the default action (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dispatch_frame_op(FRAME_OP_DEFAULT_RUNS, DOC_CHROME_TAG_C, 0) == chrome_runs0 + 1,
              "chrome default-runs advances with the ended frame (pinned op 6)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_CHROME, 0, 0, 0) == chrome_frame0 + 1,
              "ending the frame never rewinds next-frame (monotonic)");

        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_frame0 = hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_PAGE, 0, 0, 0);
        uint32_t page_frame = hokka_dispatch_begin(page_btn, 1);
        check(page_frame == page_frame0 && page_frame != 0,
              "routed dispatch_begin(page) mints the pre-read plain frame id from chrome selection");
        check(hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_PAGE, 0, 0, 0) == page_frame0 + 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_CHROME, 0, 0, 0) == chrome_frame0 + 1,
              "page begin advances page next-frame only; chrome pinned");
        check(hokka_dispatch_end(page_frame) == 1,
              "dispatch_end(page frame) runs the default action (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. The armed intent peeks without consuming. A routed queue
    //    (op 30, pinned) on chrome alone arms chrome; repeated
    //    peeks (op 38) never disarm; only the consuming step
    //    (op 31, pinned) disarms, after which the peek falls to 0
    //    while the step derives WAIT_OS. Mirror image for page.
    //    The peek also agrees with the routed step arg (op 32).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_CHROME, ACT_DISPATCH, 0, 777) == 0,
              "routed step_queue(chrome, DISPATCH, 777) returns 0 (pinned op 30)");
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_IDLE,
              "peek names chrome armed intent only (page still idle)");
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_CHROME, 0, 0, 0) == 777,
              "repeated peeks never disarm; arg agrees (pinned op 32)");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_CHROME, 0, 0, 0) == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_IDLE,
              "consuming step returns the kind; peek then falls to idle (pinned op 31)");

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_PAGE, 2, 0, 31337) == 0,
              "routed step_queue(page, MICROTASKS, 31337) returns 0 (pinned op 30)");
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_IDLE,
              "peek names page armed intent from chrome selection; chrome idle");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_IDLE,
              "page consuming step disarms the peek (pinned op 31)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin: selection-bound registration/queue/step advance
    //    only the selected document's counters (exact legacy
    //    semantics), and the batch-43 dirty flags + batch-14
    //    orphan read stand untouched.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0);
        check(hokka_listener_add(page_btn, 7, 0, 0) == page_lis0,
              "legacy listener_add under page selection mints its pre-read id");
        check(hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0) == page_lis0 + 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0) == chrome_lis0,
              "legacy registration advances page counter only (selection-bound)");
        hokka_step_queue(ACT_DISPATCH, 4242);
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_IDLE &&
              hokka_step_arg() == 4242,
              "legacy queue arms page intent only; legacy arg agrees (pinned)");
        check(hokka_step() == ACT_DISPATCH &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_IDLE,
              "legacy step consumes page intent; peek falls to idle (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        uint64_t orphans0 = hokka_dispatch_orphans();
        check(orphans0 == hokka_dispatch_frame_op(FRAME_OP_ORPHANS, DOC_CHROME_TAG_C, 0) &&
              hokka_doc_state_op(DOC_STATE_SCENE_DIRTY, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SEMANTIC_DIRTY, DOC_CHROME, 0, 0, 0) == 1,
              "legacy orphans read and batch-43 dirty flags stand (pinned)");
        hokka_step_queue(1, 999);
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_PAGE, 0, 0, 0) == ACT_IDLE,
              "legacy queue under chrome selection arms chrome only");
        check(hokka_step() == 1 &&
              hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_CHROME, 0, 0, 0) == ACT_IDLE,
              "legacy step under chrome selection consumes chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. `dom_reset` restamps all three counters: a routed reset of
    //    the page from page selection answers 0/1/1 there with
    //    accounted bytes clipping to 0; chrome stands pinned. The
    //    reload answers the stamp until the next registration.
    //    Mirror image for chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_frame0 = hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(triple_is(DOC_PAGE, 0, 1, 1),
              "page counters stand at the reset stamp (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(triple_is(DOC_CHROME, 0, chrome_lis0, chrome_frame0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome counters and nodes pinned");
        check(legacy_load(kPageHtml) > 0 && triple_is(DOC_PAGE, 0, 1, 1),
              "reloaded page counters stand at the stamp until registration");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0 && hokka_listener_add(page_btn, 1, 0, 0) == 1 &&
              triple_is(DOC_PAGE, 0, 2, 1),
              "reloaded page resolves; first registration mints 1, counter to 2");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_lis0 = hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_PAGE, 0, 0, 0);
        uint64_t page_frame0 = hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_PAGE, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(triple_is(DOC_CHROME, 0, 1, 1),
              "chrome counters stand at the reset stamp");
        check(legacy_load(kChromeHtml) > 0 && triple_is(DOC_CHROME, 0, 1, 1),
              "reloaded chrome counters stand at the stamp");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0 && hokka_listener_add(chrome_btn, 1, 0, 0) == DOC_CHROME_TAG_C + 1 &&
              triple_is(DOC_CHROME, 0, 2, 1) &&
              triple_is(DOC_PAGE, 0, page_lis0, page_frame0),
              "reloaded chrome mints tagged 1; page counters pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Unknown doc_id answers 0 for every counter op (NOT the
    //    closed-document stamp, whose next-id counters read 1) and
    //    an unknown op answers 0 from either document; neither
    //    mutates anything (both triples, both node counts and both
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_intent = 0, page_lis = 0, page_frame = 0;
        uint64_t chrome_intent = 0, chrome_lis = 0, chrome_frame = 0;
        counter_triple(DOC_PAGE, &page_intent, &page_lis, &page_frame);
        counter_triple(DOC_CHROME, &chrome_intent, &chrome_lis, &chrome_frame);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_PENDING_INTENT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS_ID, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FRAME_ID, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 38-40 with unknown doc_id answer 0 (not the 0/1/1 stamp)");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(triple_is(DOC_PAGE, page_intent, page_lis, page_frame) &&
              triple_is(DOC_CHROME, chrome_intent, chrome_lis, chrome_frame) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op counter reads mutate no triples, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
