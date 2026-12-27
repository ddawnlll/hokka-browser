// ============================================================================
// judges/multidoc/dispatch_route_doc_test.c — dispatch begins, frame steps
//                                           and listener removal resolve in
//                                           the handle's document (batch 13)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 9-12 routed every handle-taking DOM export by the
//   handle's document tag, but dispatch stayed selection-bound because
//   `hokka_dispatch_begin` took its engine from `doc_cur` and frame /
//   listener ids carried no document tag: both engines mint id 1, 2, ...,
//   so a trusted host driver holding page and chrome trees at once could
//   begin a dispatch or remove a listener for the non-selected document
//   only by switching selection around the call. Batch 13 makes the ids
//   carry the document: chrome listener and frame ids are minted with
//   DOC_CHROME_TAG (the top handle bit) set, page ids stay plain, so
//   `hokka_dispatch_begin` routes by its target handle's tag and
//   `hokka_dispatch_next` / `hokka_dispatch_end` / `hokka_listener_remove`
//   route by the id's tag — each in the owning engine, from either
//   selection, exactly like the batch 9-12 families. An untagged id
//   (0, or a forged tag with no live listener/frame in that engine)
//   answers 0. The dispatch STATE MACHINE itself is unchanged: frames
//   still live in their owning engine (path, listeners, orphan and
//   default-run accounting), and begin/next/end run without any
//   selection switch, so interleaved page and chrome dispatches no
//   longer corrupt each other's frame stacks.
//
// WHAT
//   Loads page and chrome documents side by side, then requires:
//   - `hokka_dispatch_begin` on a foreign-selection target begins a
//     frame in the target's document (non-zero id, chrome ids tagged);
//   - `hokka_dispatch_next` / `hokka_dispatch_end` drive that frame to
//     its registered listener and its default action from EITHER
//     selection, without ever selecting the owning document;
//   - `hokka_listener_remove` removes a listener in its owning document
//     from either selection (proven by a later dispatch delivering
//     nothing on that kind), and a removed/unknown id answers 0;
//   - a null, stale or forged-dead target begins no frame (0), a forged
//     frame id (right tag, no live frame) answers 0 from `next`/`end`,
//     and neither document's orphan counter moves for a same-engine
//     poll (protocol errors stay in their owning engine);
//   - an interleaved pair (begin page frame + begin chrome frame, step
//     the chrome one to completion, then the page one) delivers each
//     listener in its own document — the selection-switch hazard this
//     batch removes;
//   - the pre-batch-13 contract moves with this batch: dispatching
//     under the matching selection still works, and the older judge's
//     "foreign target refused" legs are superseded (see batch12 judge
//     correction in the batch-13 commit).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Script boundary unchanged: no `__hk_*` prim exposes dispatch or
//     listener ids to page JS (`host/js_prims.c` has no such prim), so
//     routing frame steps by id tag widens only the trusted C/Rust host
//     surface, never the script surface (#19).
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
    "<input id=addr value=\"hokka://chrome\">"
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

    // Forged-dead targets / ids: right shape (gen 1, document tag, huge
    // slot or id), no live node / listener / frame in either engine.
    const uint64_t kForgedPageDead = (1ULL << 32) | 0x3fffffffULL;
    const uint64_t kForgedChromeDead = (0x80000001ULL << 32) | 0x3fffffffULL;
    const uint32_t kForgedFramePage = 0x3fffffffu;
    const uint32_t kForgedFrameChrome = DOC_CHROME_TAG | 0x3fffffffu;

    // 1. Page document: capture handles and one listener per kind.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint64_t page_marker = hokka_dom_get_by_id(slice_of("marker"));
    uint64_t page_button = hokka_dom_get_by_id(slice_of("pagebtn"));
    check(page_marker != 0 && page_button != 0, "page handles resolve");
    check(text_eq(page_marker, "page-text"), "page marker text captured");
    check(hokka_dom_node_doc_id(page_marker) == DOC_PAGE, "page marker names the page document");
    uint32_t page_listener_a = hokka_listener_add(page_marker, 9101, 0, 0);
    uint32_t page_listener_b = hokka_listener_add(page_marker, 9102, 0, 0);
    check(page_listener_a != 0 && page_listener_b != 0, "page listeners registered");
    check((page_listener_a & DOC_CHROME_TAG) == 0 && (page_listener_b & DOC_CHROME_TAG) == 0,
          "page listener ids are untagged");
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
    check(hokka_dom_node_doc_id(chrome_back) == DOC_CHROME, "chrome back names the chrome document");
    uint32_t chrome_listener_a = hokka_listener_add(chrome_back, 9103, 0, 0);
    uint32_t chrome_listener_b = hokka_listener_add(chrome_back, 9104, 0, 0);
    check(chrome_listener_a != 0 && chrome_listener_b != 0, "chrome listeners registered");
    check((chrome_listener_a & DOC_CHROME_TAG) != 0 && (chrome_listener_b & DOC_CHROME_TAG) != 0,
          "chrome listener ids carry the chrome tag");
    check(chrome_listener_a != page_listener_a && chrome_listener_b != page_listener_b,
          "chrome and page listener ids never collide");
    uint64_t chrome_stale = hokka_dom_create_element(0, 9);
    check(chrome_stale != 0, "chrome stale-source node created");
    check(hokka_dom_destroy(chrome_stale) == 1, "chrome stale-source node destroyed");

    // 3. dispatch_begin routes by the TARGET's document tag from EITHER
    //    selection; frame ids carry the target document's tag.
    //    (Chrome is selected for the page leg, page for the chrome leg.)
    uint32_t page_frame_a = hokka_dispatch_begin(page_marker, 9101);
    check(page_frame_a != 0, "page dispatch_begin from chrome selection");
    check((page_frame_a & DOC_CHROME_TAG) == 0, "page frame id is untagged");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome begin leg");
    uint32_t chrome_frame_a = hokka_dispatch_begin(chrome_back, 9103);
    check(chrome_frame_a != 0, "chrome dispatch_begin from page selection");
    check((chrome_frame_a & DOC_CHROME_TAG) != 0, "chrome frame id carries the chrome tag");
    check(chrome_frame_a != page_frame_a, "chrome and page frame ids never collide");

    // 4. next/end route by the FRAME id's tag: step the chrome frame to
    //    its listener + default action while PAGE is selected, then the
    //    page frame while CHROME is selected — never selecting the
    //    owning document around the calls.
    check(hokka_dispatch_next(chrome_frame_a) == chrome_listener_a,
          "chrome frame delivers its listener from page selection");
    check(hokka_dispatch_next(chrome_frame_a) == 0,
          "chrome frame exhausted after its listener (page selection)");
    check(hokka_dispatch_end(chrome_frame_a) == 1,
          "chrome frame default action ran (page selection)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for page frame legs");
    check(hokka_dispatch_next(page_frame_a) == page_listener_a,
          "page frame delivers its listener from chrome selection");
    check(hokka_dispatch_next(page_frame_a) == 0,
          "page frame exhausted after its listener (chrome selection)");
    check(hokka_dispatch_end(page_frame_a) == 1,
          "page frame default action ran (chrome selection)");

    // 5. Interleaved frames: begin one in each document, finish the
    //    chrome one first, then the page one — each engine's frame
    //    stack, path buffer and listener scan stay its own.
    uint32_t page_frame_b = hokka_dispatch_begin(page_marker, 9102);
    uint32_t chrome_frame_b = hokka_dispatch_begin(chrome_back, 9104);
    check(page_frame_b != 0 && chrome_frame_b != 0, "interleaved begins succeed");
    check(hokka_dispatch_next(chrome_frame_b) == chrome_listener_b,
          "interleaved chrome frame delivers from chrome selection");
    check(hokka_dispatch_next(chrome_frame_b) == 0, "interleaved chrome frame exhausted");
    check(hokka_dispatch_end(chrome_frame_b) == 1, "interleaved chrome default ran");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for interleaved finish");
    check(hokka_dispatch_next(page_frame_b) == page_listener_b,
          "interleaved page frame delivers after chrome finished");
    check(hokka_dispatch_next(page_frame_b) == 0, "interleaved page frame exhausted");
    check(hokka_dispatch_end(page_frame_b) == 1, "interleaved page default ran");

    // 6. listener_remove routes by the LISTENER id's tag from either
    //    selection; a removed listener stays removed (its kind now
    //    dispatches to nobody, default still runs), unknown ids answer 0.
    check(hokka_listener_remove(page_listener_a) == 1,
          "page listener removed from page selection");
    check(hokka_listener_remove(page_listener_a) == 0,
          "page listener re-remove answers 0");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for cross removals");
    check(hokka_listener_remove(chrome_listener_a) == 1,
          "chrome listener removed from chrome selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for cross removal of chrome listener");
    check(hokka_listener_remove(chrome_listener_b) == 1,
          "chrome listener removed from PAGE selection");
    check(hokka_listener_remove(chrome_listener_b) == 0,
          "chrome listener re-remove answers 0 (page selection)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for cross removal of page listener");
    check(hokka_listener_remove(page_listener_b) == 1,
          "page listener removed from CHROME selection");
    check(hokka_listener_remove(0) == 0, "null listener_remove answers 0");
    check(hokka_listener_remove(kForgedFramePage) == 0, "forged page listener_remove answers 0");
    check(hokka_listener_remove(kForgedFrameChrome) == 0, "forged chrome listener_remove answers 0");

    // 7. Removed listeners deliver nothing, under either selection
    //    (dispatch begins by target tag; next/end by frame tag).
    check(dispatch_once(page_marker, 9101, 1, "page kind 9101 after removal") == 0,
          "removed page listener delivers nothing");
    check(dispatch_once(chrome_back, 9103, 1, "chrome kind 9103 after removal") == 0,
          "removed chrome listener delivers nothing");
    check(dispatch_once(chrome_back, 9104, 1, "chrome kind 9104 after removal") == 0,
          "cross-removed chrome listener delivers nothing");

    // 8. Refusals: null/stale/forged targets begin nothing; forged
    //    frame ids on an empty stack answer 0 from next/end without
    //    counting an orphan (the stack-empty guard, pinned directly);
    //    and a protocol poll of a BURIED frame (outer begun, inner
    //    begun, poll the outer) is counted once in its OWNING engine
    //    while the other engine's orphan count does not move. Buried
    //    frames need a live stack: an ended frame on an empty stack
    //    takes the guard path and counts nothing — by design, pinned
    //    by the forged-id legs above.
    check(hokka_dispatch_begin(0, 9101) == 0, "null target begins no frame");
    check(hokka_dispatch_begin(kForgedPageDead, 9101) == 0, "forged-dead page target refused");
    check(hokka_dispatch_begin(kForgedChromeDead, 9101) == 0, "forged-dead chrome target refused");
    check(hokka_dispatch_begin(page_stale, 9101) == 0, "stale page target refused");
    check(hokka_dispatch_begin(chrome_stale, 9103) == 0, "stale chrome target refused");
    check(hokka_dispatch_next(0) == 0, "null frame next answers 0");
    check(hokka_dispatch_end(0) == 0, "null frame end answers 0");
    check(hokka_dispatch_next(kForgedFramePage) == 0, "forged page frame next answers 0 (empty stack)");
    check(hokka_dispatch_end(kForgedFramePage) == 0, "forged page frame end answers 0 (empty stack)");
    check(hokka_dispatch_next(kForgedFrameChrome) == 0, "forged chrome frame next answers 0 (empty stack)");
    check(hokka_dispatch_end(kForgedFrameChrome) == 0, "forged chrome frame end answers 0 (empty stack)");
    // Buried-frame protocol polls, one per engine, from the OTHER
    // selection (page engine is reached while chrome stays selected
    // and vice versa — the tag routes, selection does not). Orphan
    // COUNTERS stay selection-bound reads (no id argument), so each
    // engine's count is read under its own selection.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to read its buried counters");
    uint32_t buried_page_outer = hokka_dispatch_begin(page_marker, 9101);
    uint32_t buried_page_inner = hokka_dispatch_begin(page_marker, 9101);
    check(buried_page_outer != 0 && buried_page_inner != 0, "buried page frames begun");
    check(buried_page_outer != buried_page_inner, "buried page frame ids distinct");
    uint32_t page_orphans_before = hokka_dispatch_orphans();
    check(hokka_dispatch_next(buried_page_outer) == 0,
          "buried page frame next answers 0 (owning engine protocol error)");
    check(hokka_dispatch_orphans() == page_orphans_before + 1,
          "buried-frame poll counted once in the PAGE engine");
    check(hokka_dispatch_end(buried_page_inner) == 1, "buried page inner frame ends");
    check(hokka_dispatch_end(buried_page_outer) == 1, "buried page outer frame ends after inner");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for orphan legs");
    check(hokka_dispatch_orphans() == page_orphans_before,
          "chrome orphan count untouched by page protocol poll");
    uint32_t buried_chrome_outer = hokka_dispatch_begin(chrome_back, 9103);
    uint32_t buried_chrome_inner = hokka_dispatch_begin(chrome_back, 9103);
    check(buried_chrome_outer != 0 && buried_chrome_inner != 0, "buried chrome frames begun");
    check(buried_chrome_outer != buried_chrome_inner, "buried chrome frame ids distinct");
    uint32_t chrome_orphans_before = hokka_dispatch_orphans();
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome buried poll");
    check(hokka_dispatch_next(buried_chrome_outer) == 0,
          "buried chrome frame next answers 0 from page selection");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome to read its orphan count");
    check(hokka_dispatch_orphans() == chrome_orphans_before + 1,
          "buried-frame poll counted once in the CHROME engine");
    check(hokka_dispatch_end(buried_chrome_inner) == 1, "buried chrome inner frame ends");
    check(hokka_dispatch_end(buried_chrome_outer) == 1, "buried chrome outer frame ends after inner");

    // 9. The documents themselves survived every cross-selection call.
    check(text_eq(page_marker, "page-text"), "page marker unchanged");
    check(text_eq(chrome_back, "Back"), "chrome back unchanged");
    check(hokka_dom_is_alive(page_button) == 1 && hokka_dom_is_alive(chrome_button) == 1,
          "both buttons still alive");

    if (g_fail) return 1;
    printf("dispatch_route_doc (#206) PASS: dispatch begin/next/end and listener_remove resolve in the owning document\n");
    return 0;
}
