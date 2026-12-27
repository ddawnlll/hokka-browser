// ============================================================================
// judges/multidoc/handle_route_doc_test.c — create/listener/semantic resolve
//                                          in the handle's document
// ============================================================================
//
// WHY
//   #206 stage 1: batches 9-11 routed the handle-taking DOM exports to the
//   engine the handle's document tag names, but three handle-taking
//   exports beside them still trust the `doc_cur` selection:
//   `hokka_dom_create_element` (a non-zero parent handle resolves only in
//   the selected engine, so a trusted host driver attaching a child to a
//   page parent while chrome is selected silently mints a detached
//   chrome node instead), `hokka_listener_add` (a listener for a page
//   node registers only when the page is selected), and
//   `hokka_semantic_resolve_ref` (a snapshot handle resolves only
//   against the selected document's epoch and tree, so an accessibility
//   bridge holding both documents' snapshots can resolve a ref only
//   from the matching selection). Handles already name their engine, so
//   these three can route exactly like the batch 9-11 families.
//
// WHAT
//   Loads page and chrome documents side by side, then requires, from
//   EITHER selection: `hokka_dom_create_element` with a live parent of
//   the other document mints in the parent's document (child reports
//   the parent's doc_id and parent pointer); `hokka_listener_add` on a
//   foreign-selection handle registers in the handle's document (proven
//   by dispatching in the owning selection and receiving that listener
//   id); and `hokka_semantic_resolve_ref` with a document's epoch +
//   focusable handle resolves in that document. Parent 0 keeps today's
//   meaning (mint in the selected document). Also pins: a null, stale
//   or forged-dead handle is refused (0, nothing minted/registered),
//   a wrong epoch resolves 0 even in the owning document, and
//   `hokka_dispatch_begin` deliberately stays selection-bound — frame
//   ids carry no document tag, so begin/next/end must run under the
//   owning selection (the trampoline contract), unlike registration.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:DISPATCH_SM]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

#define NODE_ELEMENT 1u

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

// Returns the selected document's Semantic IR `ref_epoch`, parsing the
// JSON snapshot a bridge actually consumes (0 when unparseable). The
// snapshot is copied before the next core call can overwrite it.
static uint64_t semantic_epoch_now(void) {
    int64_t len = 0;
    const uint8_t *json = hokka_semantic_json(&len);
    if (!json || len <= 0) return 0;
    char *text = (char *)malloc((size_t)len + 1);
    if (!text) return 0;
    memcpy(text, json, (size_t)len);
    text[len] = '\0';
    const char *field = strstr(text, "\"ref_epoch\": ");
    uint64_t epoch = field ? strtoull(field + strlen("\"ref_epoch\": "), NULL, 10) : 0;
    free(text);
    return epoch;
}

// Runs one begin/next/end dispatch of `kind` on `target` under the
// current (owning) selection and requires listener `want_listener` to
// be the one delivered. Mirrors the trampoline: poll to completion,
// then end normally (default action runs, nothing canceled it).
static void check_dispatch_delivers(uint64_t target, uint32_t kind,
                                    uint32_t want_listener, const char *what) {
    char label[256];
    uint32_t frame_id = hokka_dispatch_begin(target, kind);
    snprintf(label, sizeof(label), "%s: dispatch_begin", what);
    check(frame_id != 0, label);
    if (frame_id == 0) return;
    snprintf(label, sizeof(label), "%s: dispatch_next delivers the registered listener", what);
    check(hokka_dispatch_next(frame_id) == want_listener, label);
    snprintf(label, sizeof(label), "%s: dispatch_next exhausted after the listener", what);
    check(hokka_dispatch_next(frame_id) == 0, label);
    snprintf(label, sizeof(label), "%s: dispatch_end runs the default action", what);
    check(hokka_dispatch_end(frame_id) == 1, label);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // Forged-dead handles: right shape (gen 1, document tag, huge slot),
    // no live node in either engine.
    const uint64_t kForgedPageDead = (1ULL << 32) | 0x3fffffffULL;
    const uint64_t kForgedChromeDead = (0x80000001ULL << 32) | 0x3fffffffULL;

    // 1. Page document: capture handles, epoch, and a baseline listener
    //    registered in the page's own selection.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint64_t page_marker = hokka_dom_get_by_id(slice_of("marker"));
    uint64_t page_button = hokka_dom_get_by_id(slice_of("pagebtn"));
    check(page_marker != 0 && page_button != 0, "page handles resolve");
    check(text_eq(page_marker, "page-text"), "page marker text captured");
    check(hokka_dom_node_doc_id(page_marker) == DOC_PAGE, "page marker names the page document");
    uint64_t page_epoch = semantic_epoch_now();
    check(page_epoch != 0, "page semantic epoch parses");
    check(hokka_semantic_resolve_ref(page_epoch, page_button) == page_button,
          "baseline page ref resolves in page selection");
    uint32_t page_baseline_listener = hokka_listener_add(page_marker, 9003, 0, 0);
    check(page_baseline_listener != 0, "baseline page listener_add in page selection");

    // 2. Chrome document next to it: capture handles, epoch, a baseline
    //    listener, and a stale handle (minted + destroyed in chrome).
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_back = hokka_dom_get_by_id(slice_of("back"));
    uint64_t chrome_button = hokka_dom_get_by_id(slice_of("chromebtn"));
    check(chrome_back != 0 && chrome_button != 0, "chrome handles resolve");
    check(text_eq(chrome_back, "Back"), "chrome back text captured");
    check(hokka_dom_node_doc_id(chrome_back) == DOC_CHROME, "chrome back names the chrome document");
    uint64_t chrome_epoch = semantic_epoch_now();
    check(chrome_epoch != 0, "chrome semantic epoch parses");
    check(hokka_semantic_resolve_ref(chrome_epoch, chrome_button) == chrome_button,
          "baseline chrome ref resolves in chrome selection");
    uint32_t chrome_baseline_listener = hokka_listener_add(chrome_back, 9004, 0, 0);
    check(chrome_baseline_listener != 0, "baseline chrome listener_add in chrome selection");
    uint64_t chrome_stale = hokka_dom_create_element(0, 9); // div, detached, chrome selected
    check(chrome_stale != 0, "chrome stale-source node created");
    check(hokka_dom_destroy(chrome_stale) == 1, "chrome stale-source node destroyed");
    check(hokka_dom_is_alive(chrome_stale) == 0, "stale chrome handle is dead");

    // 3. Semantic refs resolve in the handle's document from EITHER
    //    selection (chrome is selected for the page leg). A wrong epoch
    //    is refused even when routed to the owning document.
    check(hokka_semantic_resolve_ref(page_epoch, page_button) == page_button,
          "page ref resolves from chrome selection");
    check(hokka_semantic_resolve_ref(page_epoch + 1, page_button) == 0,
          "page ref with wrong epoch refused from chrome selection");
    check(hokka_semantic_resolve_ref(page_epoch, 0) == 0, "null page ref refused");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome ref legs");
    check(hokka_semantic_resolve_ref(chrome_epoch, chrome_button) == chrome_button,
          "chrome ref resolves from page selection");
    check(hokka_semantic_resolve_ref(chrome_epoch + 1, chrome_button) == 0,
          "chrome ref with wrong epoch refused from page selection");
    check(hokka_semantic_resolve_ref(chrome_epoch, 0) == 0, "null chrome ref refused");

    // 4. create_element mints in the PARENT's document (page selection
    //    is active for the chrome leg). Parent 0 keeps minting in the
    //    selected document.
    uint64_t chrome_child = hokka_dom_create_element(chrome_back, 9);
    check(chrome_child != 0, "chrome child created under chrome parent from page selection");
    check(hokka_dom_node_doc_id(chrome_child) == DOC_CHROME,
          "chrome child names the chrome document");
    check(hokka_dom_node_info(chrome_child, 1) == chrome_back,
          "chrome child's parent is the chrome parent");
    check(hokka_dom_node_info(chrome_child, 0) == NODE_ELEMENT, "chrome child is an element");
    uint64_t page_detached = hokka_dom_create_element(0, 9);
    check(page_detached != 0 && hokka_dom_node_doc_id(page_detached) == DOC_PAGE,
          "parent 0 mints in the selected (page) document");

    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for page create leg");
    uint64_t page_child = hokka_dom_create_element(page_marker, 9);
    check(page_child != 0, "page child created under page parent from chrome selection");
    check(hokka_dom_node_doc_id(page_child) == DOC_PAGE,
          "page child names the page document");
    check(hokka_dom_node_info(page_child, 1) == page_marker,
          "page child's parent is the page parent");
    check(hokka_dom_node_info(page_child, 0) == NODE_ELEMENT, "page child is an element");

    // 5. A parent that is null-of-document (stale/forged-dead) mints
    //    nothing and registers nothing; the selected document's node
    //    count is untouched. (Parent 0 itself stays a valid mint, leg 4.)
    check(hokka_dom_create_element(kForgedPageDead, 9) == 0,
          "forged-dead page parent refused from chrome selection");
    check(hokka_dom_create_element(chrome_stale, 9) == 0,
          "stale chrome parent refused from chrome selection");
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for foreign-parent legs");
    uint32_t page_nodes_before = hokka_dom_node_count();
    check(hokka_dom_create_element(kForgedChromeDead, 9) == 0,
          "forged-dead chrome parent refused from page selection");
    check(hokka_dom_create_element(chrome_stale, 9) == 0,
          "stale chrome parent refused from page selection");
    check(hokka_dom_create_element(kForgedPageDead, 9) == 0,
          "forged-dead page parent refused from page selection");
    check(hokka_dom_node_count() == page_nodes_before,
          "foreign-parent creates left the page node count untouched");

    // 6. listener_add registers in the HANDLE's document from either
    //    selection (page selection is active for the chrome leg).
    uint32_t chrome_cross_listener = hokka_listener_add(chrome_back, 9002, 0, 0);
    check(chrome_cross_listener != 0, "chrome listener_add from page selection");
    check(hokka_listener_add(0, 9002, 0, 0) == 0, "null listener_add refused (page selection)");
    check(hokka_listener_add(kForgedChromeDead, 9002, 0, 0) == 0,
          "forged-dead listener_add refused (page selection)");
    check(hokka_listener_add(chrome_stale, 9002, 0, 0) == 0,
          "stale listener_add refused (page selection)");

    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for page listener leg");
    uint32_t page_cross_listener = hokka_listener_add(page_marker, 9001, 0, 0);
    check(page_cross_listener != 0, "page listener_add from chrome selection");
    check(hokka_listener_add(0, 9001, 0, 0) == 0, "null listener_add refused (chrome selection)");
    check(hokka_listener_add(kForgedPageDead, 9001, 0, 0) == 0,
          "forged-dead listener_add refused (chrome selection)");

    // 7. Dispatch consumes the cross-registered listeners — but only
    //    under the owning selection: begin/next/end stay
    //    selection-bound (frame ids carry no document tag), so a
    //    foreign target begins no frame at all.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for page dispatch legs");
    check_dispatch_delivers(page_marker, 9003, page_baseline_listener,
                            "page baseline listener");
    check_dispatch_delivers(page_marker, 9001, page_cross_listener,
                            "page cross-registered listener");
    check(hokka_dispatch_begin(chrome_back, 9002) == 0,
          "dispatch_begin refuses a chrome target from page selection");
    check(hokka_listener_remove(page_baseline_listener) == 1,
          "page baseline listener removed in page selection");
    check(hokka_listener_remove(page_cross_listener) == 1,
          "page cross listener removed in page selection");

    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for chrome dispatch legs");
    check_dispatch_delivers(chrome_back, 9004, chrome_baseline_listener,
                            "chrome baseline listener");
    check_dispatch_delivers(chrome_back, 9002, chrome_cross_listener,
                            "chrome cross-registered listener");
    check(hokka_dispatch_begin(page_marker, 9001) == 0,
          "dispatch_begin refuses a page target from chrome selection");
    check(hokka_listener_remove(chrome_baseline_listener) == 1,
          "chrome baseline listener removed in chrome selection");
    check(hokka_listener_remove(chrome_cross_listener) == 1,
          "chrome cross listener removed in chrome selection");

    // 8. The documents themselves survived every cross-selection call.
    check(text_eq(page_marker, "page-text"), "page marker unchanged");
    check(text_eq(chrome_back, "Back"), "chrome back unchanged");
    check(hokka_dom_is_alive(page_button) == 1 && hokka_dom_is_alive(chrome_button) == 1,
          "both semantic buttons still alive");

    if (g_fail) return 1;
    printf("handle_route_doc (#206) PASS: create_element, listener_add and semantic refs resolve in the handle's document\n");
    return 0;
}
