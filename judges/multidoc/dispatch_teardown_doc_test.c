// ============================================================================
// judges/multidoc/dispatch_teardown_doc_test.c — dispatch teardown (saved
//                                                depth, abort, stop, cancel
//                                                and counters) resolves in
//                                                the frame's document (batch 14)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 13 routed dispatch begin/next/end and listener
//   removal by handle/id document tag, but the teardown half of the
//   dispatch state machine stayed selection-bound: `hokka_dispatch_abort_to`
//   tore down the SELECTED engine — so a nested dispatch in document A
//   terminated (V8 `TerminateExecution`) while document B was selected
//   leaked A's frames and orphaned its frozen path, and the saved depth
//   itself (`hokka_dispatch_depth`) was read from whichever engine was
//   selected at capture time, which for an interrupting document is the
//   WRONG stack. Batch 14 gives the teardown exports a routing token
//   without changing any existing signature (`core/hokka.goose` exports
//   are budget-capped, ~38 target): one multiplexed
//   `hokka_dispatch_frame_op(op, frame_id, arg)` routes by the frame
//   id's document tag exactly like batch-13 next/end — chrome frames
//   carry DOC_CHROME_TAG (batch 13), page frames are plain:
//   - op 0 DEPTH: read the owning engine's dispatch depth (arg ignored;
//     frame 0 reads the selected engine, the legacy capture point).
//   - op 1 ABORT_TO: tear the owning engine down to plain depth `arg`
//     (the abort_to(depth) protocol, now in the frame's document).
//   - op 2 ABORT_FRAME: tear down ABOVE `frame_id`, i.e. pop this frame
//     and anything begun inside it (arg ignored) — the frame-scoped
//     form that needs no selected-stack depth at all. A buried (not
//     top) frame refuses: inner frames unwind first, as in dispatch.
//   - op 3 STOP / op 4 CANCEL: set stopped/canceled on the named frame
//     when it is the owning engine's TOP frame (a listener runs on the
//     top frame; mutating a buried frame would corrupt the outer
//     dispatch). Buried or forged frames answer 0 and change nothing.
//   - op 5 ORPHANS / op 6 DEFAULT_RUNS: read the owning engine's
//     protocol counters (arg ignored; frame 0 reads the selected).
//   Frame 0 names no frame: STOP/CANCEL/ABORT_FRAME answer 0 and touch
//   neither engine (mirroring batch-13 next(0)/end(0)); DEPTH and the
//   counters read the selected engine (the legacy reads). The legacy
//   exports keep their exact selection-bound semantics for existing
//   callers (`host/v8-host/src/main.rs` trampoline, monograph protocol).
//
// WHAT
//   Loads page and chrome documents side by side, then requires:
//   - DEPTH reads each engine's own depth from EITHER selection, and
//     frame 0 reads the selected engine's (legacy capture semantics);
//   - STOP/CANCEL act on the named frame from either selection
//     (stopped frame delivers nothing yet still ends with its default
//     action; canceled frame ends without it and moves no default-run
//     counter), while a buried frame refuses both (outer dispatch
//     undisturbed, inner frame unaffected);
//   - ABORT_TO with a plain depth tears down the FRAME's document from
//     either selection and leaves the other document's stack, frozen
//     path and counters untouched — the batch-13 interleaving hazard,
//     closed for teardown;
//   - ABORT_FRAME on the top frame pops exactly that frame (no default
//     action), a buried frame refuses, and nested chrome frames abort
//     correctly from page selection;
//   - legacy `hokka_dispatch_abort_to` stays selection-bound (tears
//     only the selected stack) — pinned so batch 14 cannot silently
//     widen it;
//   - ORPHANS/DEFAULT_RUNS read the owning engine's counters from
//     either selection; unknown ops answer 0 and change nothing;
//   - frame 0 / forged / stale frame ids stop, cancel and abort
//     nothing (live frames keep delivering).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Script boundary unchanged: no `__hk_*` prim exposes dispatch
//     frame ids to page JS, and the one real-host cancel binding
//     (`host/v8-host/src/main.rs` `__hokka_cancel`, a judge-only
//     trampoline) keeps the selection-bound legacy export — routing
//     widens only the trusted C/Rust host surface (#19).
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:DISPATCH_SM] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define DOC_CHROME_TAG 0x80000000u

// Multiplexed dispatch frame ops (batch 14): see the header above.
#define DISPATCH_OP_DEPTH        0u
#define DISPATCH_OP_ABORT_TO     1u
#define DISPATCH_OP_ABORT_FRAME  2u
#define DISPATCH_OP_STOP         3u
#define DISPATCH_OP_CANCEL       4u
#define DISPATCH_OP_ORPHANS      5u
#define DISPATCH_OP_DEFAULT_RUNS 6u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = { (uint8_t *)text, (int64_t)strlen(text) };
    return slice;
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = { (uint8_t *)html, len };
    return hokka_load_html(text, 1024.0f);
}

static const char kPageHtml[] =
    "<!doctype html><html><body>"
    "<p id=marker>page-text</p>"
    "<button id=pagebtn>PageBtn</button>"
    "</body></html>";

static const char kChromeHtml[] =
    "<!doctype html><html><body>"
    "<button id=back>Back</button>"
    "<button id=chromebtn>ChromeBtn</button>"
    "</body></html>";

// True when handle `h`'s text equals `want` under the current selection.
static int text_eq(uint64_t h, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_get_text(h, &len);
    return slice_eq(slice, len, want);
}

// Begins, steps to exhaustion and ends one dispatch of `kind` on
// `target` under the current selection; returns the first listener id
// delivered (0 when none) and requires end to report the default
// action exactly when `want_default` says so.
static uint32_t dispatch_once(uint64_t target, uint32_t kind, int want_default,
                              const char *what) {
    char label[256];
    uint32_t frame_id = hokka_dispatch_begin(target, kind);
    snprintf(label, sizeof(label), "%s: dispatch_begin", what);
    check(frame_id != 0, label);
    if (frame_id == 0) return 0;
    uint32_t first = hokka_dispatch_next(frame_id);
    snprintf(label, sizeof(label), "%s: dispatch_next exhausted after first listener", what);
    check(hokka_dispatch_next(frame_id) == 0, label);
    snprintf(label, sizeof(label), "%s: dispatch_end default action", what);
    check((hokka_dispatch_end(frame_id) == 1) == want_default, label);
    return first;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // Forged frame ids: right shape (document tag, huge counter), no
    // live frame in either engine. Depth/counter reads route by tag
    // alone (the tag|0 sentinel shape); mutations must refuse them.
    const uint32_t kForgedFramePage = 0x3fffffffu;
    const uint32_t kForgedFrameChrome = DOC_CHROME_TAG | 0x3fffffffu;

    // 1. Page document: capture handles and one listener per kind.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint64_t page_marker = hokka_dom_get_by_id(slice_of("marker"));
    uint64_t page_button = hokka_dom_get_by_id(slice_of("pagebtn"));
    check(page_marker != 0 && page_button != 0, "page handles resolve");
    check(text_eq(page_marker, "page-text"), "page marker text captured");
    uint32_t page_listener_a = hokka_listener_add(page_marker, 9201, 0, 0);
    uint32_t page_listener_b = hokka_listener_add(page_marker, 9202, 0, 0);
    check(page_listener_a != 0 && page_listener_b != 0, "page listeners registered");
    uint64_t page_stale = hokka_dom_create_element(0, 9);
    check(page_stale != 0, "page stale-source node created");
    check(hokka_dom_destroy(page_stale) == 1, "page stale-source node destroyed");

    // 2. Chrome document next to it: handles, listeners, a stale handle.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_back = hokka_dom_get_by_id(slice_of("back"));
    uint64_t chrome_button = hokka_dom_get_by_id(slice_of("chromebtn"));
    check(chrome_back != 0 && chrome_button != 0, "chrome handles resolve");
    check(text_eq(chrome_back, "Back"), "chrome back text captured");
    uint32_t chrome_listener_a = hokka_listener_add(chrome_back, 9203, 0, 0);
    uint32_t chrome_listener_b = hokka_listener_add(chrome_back, 9204, 0, 0);
    check(chrome_listener_a != 0 && chrome_listener_b != 0, "chrome listeners registered");
    check((chrome_listener_a & DOC_CHROME_TAG) != 0 && (chrome_listener_b & DOC_CHROME_TAG) != 0,
          "chrome listener ids carry the chrome tag");
    uint64_t chrome_stale = hokka_dom_create_element(0, 9);
    check(chrome_stale != 0, "chrome stale-source node created");
    check(hokka_dom_destroy(chrome_stale) == 1, "chrome stale-source node destroyed");

    // 3. DEPTH reads the owning engine from EITHER selection; frame 0
    //    reads the selected engine (the legacy saved-depth capture).
    //    (Page is selected at entry.)
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for depth legs");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0,
          "page depth 0 before any dispatch (page selection)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, DOC_CHROME_TAG, 0) == 0,
          "chrome depth 0 before any dispatch (page selection)");
    uint32_t depth_page_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t depth_page_inner = hokka_dispatch_begin(page_marker, 9202);
    check(depth_page_outer != 0 && depth_page_inner != 0, "depth page frames begun");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, depth_page_inner, 0) == 2,
          "page depth reads 2 from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, DOC_CHROME_TAG, 0) == 0,
          "chrome depth still 0 from page selection");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for cross depth reads");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, depth_page_inner, 0) == 2,
          "page depth reads 2 from CHROME selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0,
          "frame 0 depth reads the selected (chrome) engine");
    check(hokka_dispatch_begin(page_stale, 9201) == 0, "stale page target begins nothing (depth legs)");
    check(hokka_dispatch_begin(chrome_stale, 9203) == 0, "stale chrome target begins nothing (depth legs)");
    uint32_t depth_chrome_outer = hokka_dispatch_begin(chrome_back, 9203);
    uint32_t depth_chrome_inner = hokka_dispatch_begin(chrome_back, 9204);
    check(depth_chrome_outer != 0 && depth_chrome_inner != 0, "depth chrome frames begun");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, depth_chrome_inner, 0) == 2,
          "chrome depth reads 2 from chrome selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, depth_page_inner, 0) == 2,
          "page depth unchanged by chrome begins");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to end depth frames");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, depth_chrome_inner, 0) == 2,
          "chrome depth reads 2 from PAGE selection");
    check(hokka_dispatch_end(depth_chrome_inner) == 1, "depth chrome inner ends");
    check(hokka_dispatch_end(depth_chrome_outer) == 1, "depth chrome outer ends");
    check(hokka_dispatch_end(depth_page_inner) == 1, "depth page inner ends");
    check(hokka_dispatch_end(depth_page_outer) == 1, "depth page outer ends");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0, "page depth 0 after ends");

    // 4. STOP acts on the NAMED frame from either selection: a stopped
    //    frame delivers nothing yet still ends with its default action.
    //    A buried frame refuses (it is not the running frame).
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for stop legs");
    uint32_t stop_page_frame = hokka_dispatch_begin(page_marker, 9201);
    check(stop_page_frame != 0, "stop page frame begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to stop page frame");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, stop_page_frame, 0) == 1,
          "stop page frame from CHROME selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to step stopped frame");
    check(hokka_dispatch_next(stop_page_frame) == 0,
          "stopped page frame delivers nothing");
    check(hokka_dispatch_end(stop_page_frame) == 1,
          "stopped page frame still runs its default action");
    // Buried stop refusal (page): stopping the outer frame while the
    // inner runs must not disturb either dispatch.
    uint32_t stop_buried_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t stop_buried_inner = hokka_dispatch_begin(page_marker, 9202);
    check(stop_buried_outer != 0 && stop_buried_inner != 0, "buried stop frames begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for buried stop");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, stop_buried_outer, 0) == 0,
          "buried page frame refuses stop from chrome selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page after buried stop refusal");
    check(hokka_dispatch_next(stop_buried_inner) == page_listener_b,
          "inner page frame still delivers after buried stop refusal");
    check(hokka_dispatch_next(stop_buried_inner) == 0, "inner page frame exhausted");
    check(hokka_dispatch_end(stop_buried_inner) == 1, "inner page frame ends with default");
    check(hokka_dispatch_next(stop_buried_outer) == page_listener_a,
          "outer page frame undisturbed by buried stop");
    check(hokka_dispatch_next(stop_buried_outer) == 0, "outer page frame exhausted");
    check(hokka_dispatch_end(stop_buried_outer) == 1, "outer page frame ends with default");
    // Chrome stop from page selection.
    uint32_t stop_chrome_frame = hokka_dispatch_begin(chrome_back, 9203);
    check(stop_chrome_frame != 0, "stop chrome frame begun from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, stop_chrome_frame, 0) == 1,
          "stop chrome frame from PAGE selection");
    check(hokka_dispatch_next(stop_chrome_frame) == 0,
          "stopped chrome frame delivers nothing (page selection)");
    check(hokka_dispatch_end(stop_chrome_frame) == 1,
          "stopped chrome frame still runs its default action");

    // 5. CANCEL acts on the named frame from either selection: the
    //    frame ends WITHOUT its default action and moves no
    //    default-run counter. A buried frame refuses.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for cancel legs");
    uint32_t page_runs_before = hokka_dispatch_default_runs();
    uint32_t cancel_page_frame = hokka_dispatch_begin(page_marker, 9201);
    check(cancel_page_frame != 0, "cancel page frame begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to cancel page frame");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, cancel_page_frame, 0) == 1,
          "cancel page frame from CHROME selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to end canceled frame");
    check(hokka_dispatch_end(cancel_page_frame) == 0,
          "canceled page frame runs no default action");
    check(hokka_dispatch_default_runs() == page_runs_before,
          "page default-run counter unmoved by cross-selection cancel");
    // Buried cancel refusal (page): the inner frame must still run
    // its default action, and so must the outer.
    uint32_t cancel_buried_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t cancel_buried_inner = hokka_dispatch_begin(page_marker, 9202);
    check(cancel_buried_outer != 0 && cancel_buried_inner != 0, "buried cancel frames begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for buried cancel");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, cancel_buried_outer, 0) == 0,
          "buried page frame refuses cancel from chrome selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page after buried cancel refusal");
    check(hokka_dispatch_end(cancel_buried_inner) == 1,
          "inner page frame default unaffected by buried cancel refusal");
    check(hokka_dispatch_end(cancel_buried_outer) == 1,
          "outer page frame default unaffected by buried cancel refusal");
    // Chrome cancel from page selection.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to read its default runs");
    uint32_t chrome_runs_before = hokka_dispatch_default_runs();
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome cancel leg");
    uint32_t cancel_chrome_frame = hokka_dispatch_begin(chrome_back, 9203);
    check(cancel_chrome_frame != 0, "cancel chrome frame begun from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, cancel_chrome_frame, 0) == 1,
          "cancel chrome frame from PAGE selection");
    check(hokka_dispatch_end(cancel_chrome_frame) == 0,
          "canceled chrome frame runs no default action (page selection)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to verify its counter");
    check(hokka_dispatch_default_runs() == chrome_runs_before,
          "chrome default-run counter unmoved by cross-selection cancel");

    // 6. ABORT_TO (plain depth) tears down the FRAME's document from
    //    either selection; the other document's stack is untouched.
    //    This is the batch-13 interleaving hazard closed for teardown:
    //    a termination arriving while the OTHER document is selected
    //    must still unwind its own dispatch.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for abort-to legs");
    uint32_t abort_page_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t abort_page_inner = hokka_dispatch_begin(page_marker, 9202);
    check(abort_page_outer != 0 && abort_page_inner != 0, "abort-to page frames begun");
    uint32_t abort_chrome_outer = hokka_dispatch_begin(chrome_back, 9203);
    uint32_t abort_chrome_inner = hokka_dispatch_begin(chrome_back, 9204);
    check(abort_chrome_outer != 0 && abort_chrome_inner != 0, "abort-to chrome frames begun");
    // Page is selected: abort the CHROME stack to depth 0.
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_TO, abort_chrome_inner, 0) == 1,
          "abort-to chrome stack from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, DOC_CHROME_TAG, 0) == 0,
          "chrome depth 0 after cross-selection abort-to");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, abort_page_inner, 0) == 2,
          "page stack untouched by chrome abort-to");
    check(hokka_dispatch_next(abort_chrome_inner) == 0,
          "aborted chrome frame delivers nothing (empty stack guard)");
    check(hokka_dispatch_next(abort_page_inner) == page_listener_b,
          "page inner frame still delivers after chrome abort-to");
    check(hokka_dispatch_next(abort_page_inner) == 0, "page inner frame exhausted after abort leg");
    check(hokka_dispatch_end(abort_page_inner) == 1, "page inner frame ends after abort leg");
    check(hokka_dispatch_next(abort_page_outer) == page_listener_a,
          "page outer frame still delivers after chrome abort-to");
    check(hokka_dispatch_next(abort_page_outer) == 0, "page outer frame exhausted after abort leg");
    check(hokka_dispatch_end(abort_page_outer) == 1, "page outer frame ends after abort leg");
    // Chrome is selected: abort the PAGE stack to depth 0.
    uint32_t abort2_page_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t abort2_page_inner = hokka_dispatch_begin(page_marker, 9202);
    check(abort2_page_outer != 0 && abort2_page_inner != 0, "abort-to page frames begun (round 2)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for round-2 abort-to");
    uint32_t abort2_chrome_frame = hokka_dispatch_begin(chrome_back, 9203);
    check(abort2_chrome_frame != 0, "round-2 chrome frame begun");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_TO, abort2_page_inner, 0) == 1,
          "abort-to page stack from CHROME selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, abort2_chrome_frame, 0) == 1,
          "chrome stack untouched by page abort-to");
    check(hokka_dispatch_next(abort2_chrome_frame) == chrome_listener_a,
          "chrome frame still delivers after page abort-to");
    check(hokka_dispatch_next(abort2_chrome_frame) == 0, "chrome frame exhausted after abort leg");
    check(hokka_dispatch_end(abort2_chrome_frame) == 1, "chrome frame ends after abort leg");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to verify its depth");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0,
          "page depth 0 after cross-selection abort-to (round 2)");

    // 7. ABORT_FRAME pops exactly the named TOP frame (no default
    //    action); a buried frame refuses. Nested chrome frames abort
    //    from page selection.
    uint32_t af_page_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t af_page_middle = hokka_dispatch_begin(page_marker, 9202);
    uint32_t af_page_inner = hokka_dispatch_begin(page_marker, 9201);
    check(af_page_outer != 0 && af_page_middle != 0 && af_page_inner != 0,
          "abort-frame page frames begun");
    uint32_t page_runs_before_abort = hokka_dispatch_default_runs();
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for abort-frame legs");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, af_page_middle, 0) == 0,
          "buried page frame refuses abort-frame from chrome selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, af_page_inner, 0) == 3,
          "page depth still 3 after buried abort-frame refusal");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, af_page_inner, 0) == 1,
          "top page frame aborted from CHROME selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, af_page_middle, 0) == 2,
          "page depth 2 after abort-frame pop");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to finish abort-frame stack");
    check(hokka_dispatch_default_runs() == page_runs_before_abort,
          "abort-frame ran no default action (page counter unmoved)");
    check(hokka_dispatch_next(af_page_middle) == page_listener_b,
          "middle page frame delivers after inner abort-frame");
    check(hokka_dispatch_next(af_page_middle) == 0, "middle page frame exhausted");
    check(hokka_dispatch_end(af_page_middle) == 1, "middle page frame ends with default");
    check(hokka_dispatch_next(af_page_outer) == page_listener_a,
          "outer page frame delivers after abort-frame unwind");
    check(hokka_dispatch_next(af_page_outer) == 0, "outer page frame exhausted");
    check(hokka_dispatch_end(af_page_outer) == 1, "outer page frame ends with default");
    // Chrome nested abort from page selection.
    uint32_t af_chrome_outer = hokka_dispatch_begin(chrome_back, 9203);
    uint32_t af_chrome_inner = hokka_dispatch_begin(chrome_back, 9204);
    check(af_chrome_outer != 0 && af_chrome_inner != 0, "abort-frame chrome frames begun");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, af_chrome_outer, 0) == 0,
          "buried chrome frame refuses abort-frame from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, af_chrome_inner, 0) == 1,
          "top chrome frame aborted from PAGE selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, af_chrome_outer, 0) == 1,
          "chrome depth 1 after abort-frame pop");
    check(hokka_dispatch_end(af_chrome_outer) == 1, "chrome outer frame ends after abort-frame");

    // 8. Legacy hokka_dispatch_abort_to stays selection-bound: it
    //    tears down ONLY the selected engine's stack (pinned so the
    //    batch-14 op cannot silently widen the old export's meaning
    //    for the existing Rust trampoline caller).
    uint32_t legacy_page_frame = hokka_dispatch_begin(page_marker, 9201);
    check(legacy_page_frame != 0, "legacy page frame begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for legacy abort leg");
    uint32_t legacy_chrome_frame = hokka_dispatch_begin(chrome_back, 9203);
    check(legacy_chrome_frame != 0, "legacy chrome frame begun");
    hokka_dispatch_abort_to(0);
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0,
          "legacy abort-to tore the SELECTED (chrome) stack");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, legacy_page_frame, 0) == 1,
          "legacy abort-to left the page stack alone");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to finish legacy leg");
    check(hokka_dispatch_next(legacy_page_frame) == page_listener_a,
          "page frame still delivers after legacy abort-to on chrome");
    check(hokka_dispatch_next(legacy_page_frame) == 0, "legacy page frame exhausted");
    check(hokka_dispatch_end(legacy_page_frame) == 1, "legacy page frame ends with default");
    hokka_dispatch_abort_to(0);
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, 0, 0) == 0,
          "legacy abort-to on empty stack is a no-op (page)");

    // 9. Counters route by frame tag from either selection; legacy
    //    no-id reads keep reading the selected engine. A buried-frame
    //    protocol poll is counted once in its OWNING engine.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for counter legs");
    uint32_t page_orphans_before = hokka_dispatch_orphans();
    uint32_t counter_page_outer = hokka_dispatch_begin(page_marker, 9201);
    uint32_t counter_page_inner = hokka_dispatch_begin(page_marker, 9202);
    check(counter_page_outer != 0 && counter_page_inner != 0, "counter page frames begun");
    check(hokka_dispatch_next(counter_page_outer) == 0,
          "buried page frame poll answers 0 (protocol error)");
    check(hokka_dispatch_orphans() == page_orphans_before + 1,
          "buried poll counted once in the PAGE engine (legacy read)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to read page orphans cross-wise");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ORPHANS, counter_page_inner, 0) == page_orphans_before + 1,
          "page orphans read from CHROME selection via frame op");
    check(hokka_dispatch_orphans() == 0,
          "legacy orphan read under chrome selection is chrome's own (untouched)");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to finish counter stack");
    check(hokka_dispatch_end(counter_page_inner) == 1, "counter page inner ends");
    check(hokka_dispatch_end(counter_page_outer) == 1, "counter page outer ends");
    // Chrome buried poll counted in chrome, from page selection.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to snapshot its orphans");
    uint32_t chrome_orphans_before = hokka_dispatch_orphans();
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome counter leg");
    uint32_t counter_chrome_outer = hokka_dispatch_begin(chrome_back, 9203);
    uint32_t counter_chrome_inner = hokka_dispatch_begin(chrome_back, 9204);
    check(counter_chrome_outer != 0 && counter_chrome_inner != 0, "counter chrome frames begun");
    check(hokka_dispatch_next(counter_chrome_outer) == 0,
          "buried chrome frame poll answers 0 from page selection");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ORPHANS, counter_chrome_inner, 0) == chrome_orphans_before + 1,
          "buried poll counted once in the CHROME engine (frame op from page selection)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ORPHANS, counter_page_outer, 0) == page_orphans_before + 1,
          "page orphan count untouched by chrome protocol poll");
    check(hokka_dispatch_end(counter_chrome_inner) == 1, "counter chrome inner ends");
    check(hokka_dispatch_end(counter_chrome_outer) == 1, "counter chrome outer ends");
    // Default-run counter routing with a live frame.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for default-run leg");
    uint32_t runs_page_before = hokka_dispatch_frame_op(DISPATCH_OP_DEFAULT_RUNS, 0, 0);
    check(dispatch_once(page_marker, 9201, 1, "default-run page leg") == page_listener_a,
          "default-run page leg delivered its listener");
    uint32_t runs_chrome_before = hokka_dispatch_frame_op(DISPATCH_OP_DEFAULT_RUNS, DOC_CHROME_TAG, 0);
    uint32_t runs_live_frame = hokka_dispatch_begin(page_marker, 9202);
    check(runs_live_frame != 0, "default-run live page frame begun");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to read page default runs");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEFAULT_RUNS, runs_live_frame, 0) == runs_page_before + 1,
          "page default runs read from CHROME selection via live frame");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEFAULT_RUNS, DOC_CHROME_TAG, 0) == runs_chrome_before,
          "chrome default runs untouched by page leg");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to end live frame");
    check(hokka_dispatch_end(runs_live_frame) == 1, "live page frame ends with default");

    // 10. Refusals: frame 0 / forged / unknown op mutate nothing.
    uint32_t refuse_page_frame = hokka_dispatch_begin(page_marker, 9201);
    check(refuse_page_frame != 0, "refusal page frame begun");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, 0, 0) == 0,
          "stop frame 0 answers 0 (names no frame)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, 0, 0) == 0,
          "cancel frame 0 answers 0 (names no frame)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, 0, 0) == 0,
          "abort-frame 0 answers 0 (names no frame)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, kForgedFramePage, 0) == 0,
          "forged page frame stop refuses");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, kForgedFramePage, 0) == 0,
          "forged page frame cancel refuses");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, kForgedFramePage, 0) == 0,
          "forged page frame abort-frame refuses");
    check(hokka_dispatch_frame_op(DISPATCH_OP_STOP, kForgedFrameChrome, 0) == 0,
          "forged chrome frame stop refuses");
    check(hokka_dispatch_frame_op(DISPATCH_OP_CANCEL, kForgedFrameChrome, 0) == 0,
          "forged chrome frame cancel refuses");
    check(hokka_dispatch_frame_op(DISPATCH_OP_ABORT_FRAME, kForgedFrameChrome, 0) == 0,
          "forged chrome frame abort-frame refuses");
    check(hokka_dispatch_frame_op(99u, refuse_page_frame, 0) == 0,
          "unknown op answers 0");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, refuse_page_frame, 0) == 1,
          "page frame still on top after refusal sweep");
    check(hokka_dispatch_next(refuse_page_frame) == page_listener_a,
          "page frame still delivers after refusal sweep");
    check(hokka_dispatch_next(refuse_page_frame) == 0, "refusal page frame exhausted");
    check(hokka_dispatch_end(refuse_page_frame) == 1,
          "refusal page frame ends with default (never stopped/canceled)");
    check(hokka_dispatch_frame_op(DISPATCH_OP_DEPTH, kForgedFramePage, 0) == 0,
          "forged page depth tag routes to page engine (depth 0)");

    // 11. The documents themselves survived every cross-selection call.
    check(text_eq(page_marker, "page-text"), "page marker unchanged");
    check(text_eq(chrome_back, "Back"), "chrome back unchanged");
    check(hokka_dom_is_alive(page_button) == 1 && hokka_dom_is_alive(chrome_button) == 1,
          "both buttons still alive");

    if (g_fail) return 1;
    printf("dispatch_teardown_doc (#206) PASS: dispatch teardown resolves in the frame's document\n");
    return 0;
}
