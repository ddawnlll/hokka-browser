// ============================================================================
// judges/multidoc/listener_record_route_doc_test.c — the listener
//                              records resolve in the named
//                              document (batch 53)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `Listener` records
//   themselves (core/types.goose: id, slot_id, kind, capture, once,
//   removed) still have NO read at all — in either document. The
//   only listener surfaces are the writes: `hokka_listener_add`
//   (returns the minted id) and `hokka_listener_remove` (returns a
//   bool), plus the delivery side (`hokka_dispatch_next` handing
//   ids back). Batch 47 routed the listener COUNT (doc-state op
//   43, `listeners.len`) and batch 45 the next-id counter (op 39),
//   but neither answers what a record holds: a trusted host
//   composing page+chrome under one selection therefore cannot
//   audit either document's registrations — which node a listener
//   sits on, which event kind it waits for, whether it captures,
//   whether it is once-only, or whether it is still live —
//   without switching selection and probing by dispatching (which
//   itself mutates frame state). The six record fields ride the
//   batch-16 numeric document-state multiplex as six new ops (no
//   new export, no widening of any pinned op, no signature
//   change), keyed by the record index in arg1 (the batch-16 op-28
//   script-flags precedent):
//       op 95 -> `listeners[arg1].id` (the PLAIN per-engine id,
//                untagged: chrome stores plain ids and tags only
//                on the way out — the batch-13 idiom)
//       op 96 -> `listeners[arg1].slot_id` (the generational slot
//                the listener sits on, raw: a destroyed target's
//                slot word still answers here)
//       op 97 -> `listeners[arg1].kind` (the event-kind word
//                handed to `listener_add`)
//       op 98 -> `listeners[arg1].capture` (0/1)
//       op 99 -> `listeners[arg1].once` (0/1)
//       op 100 -> `listeners[arg1].removed` (0/1; the tombstone)
//   Ops 95-100 are the next free slots after op 94 DOC_ID (batch
//   52); ops 0-94 keep their exact semantics (pinned by the
//   batch-14/16-52 judges and re-pinned here for ops 0/39/43).
//   Record 0 of each document is a setup listener registered
//   under that document's own selection before the probes; the
//   judged registrations land by handle-tag routing from the
//   other selection. An out-of-range index answers 0 for every
//   field op; an unknown doc_id answers 0 (op 95 with unknown doc
//   must answer 0, not a listener id or the NONE_U32 twin); an
//   unknown op answers 0; none of the three mutates either
//   engine (reading a record writes nothing). The trusted host
//   API only: no `__hk_*` prim exposes `hokka_doc_state_op`
//   (#19, grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn +
//   #marker; chrome: #chromebtn + #chromemarker), registers one
//   setup listener in each under its own selection, then requires,
//   from EITHER selection:
//   - ops 95-100 name each document's records: id is the plain
//     counter (the tagged chrome mint minus DOC_CHROME_TAG),
//     slot_id is the target handle's slot word, kind/capture/
//     once echo the registration; a capture+once registration on
//     the other target is record 1 in each document;
//   - routed registrations land in the handle's own document:
//     adding on the chrome target from page selection advances
//     only chrome's records (index 2 there; page still two
//     records), and adding on the page target from chrome
//     selection advances only page's (index 2 there);
//   - the tombstone is readable: after a remove, op 100 answers
//     1 for that record while id/kind/slot stand, the count
//     (op 43) stands, and a second remove still answers 0;
//   - a destroyed target keeps its raw slot word in op 96 while
//     the record's other fields stand (the batch-52 raw-residue
//     idiom; the slot word is observable nowhere else);
//   - selection-independent: the six fields read identically from
//     the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: op 43 answers 0 there and every field
//     op answers 0 (no record 0), while the other document's
//     records pin exactly; reloads re-mint ids from 1 in that
//     document only (op 39 + op 95 record 0 agree);
//   - pure-read control: repeated reads move no field, node
//     count, listener count, or accounted bytes in either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 95-100 + op 999) and mutate nothing (all records, both
//     counts and both accounted bytes pinned across the refusal);
//   - legacy pin: ops 0/39/43 stand untouched; no `__hk_*` prim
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:0.5.2§10d]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define CHROME_TAG  2147483648u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/39/43 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT     0u
#define DOC_STATE_NEXT_LIS 39u
#define DOC_STATE_LISTENERS 43u

// Batch-53 listener record fields: 95 id, 96 slot_id, 97 kind,
// 98 capture, 99 once, 100 removed (arg1 = record index).
#define DOC_LIS_ID       95u
#define DOC_LIS_SLOT     96u
#define DOC_LIS_KIND     97u
#define DOC_LIS_CAPTURE  98u
#define DOC_LIS_ONCE     99u
#define DOC_LIS_REMOVED  100u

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

// The slot id (low word) of a generational handle.
static uint32_t handle_slot(uint64_t handle) {
    return (uint32_t)(handle & 4294967295ull);
}

// One listener record read through ops 95-100.
typedef struct {
    uint64_t id;
    uint64_t slot;
    uint64_t kind;
    uint64_t capture;
    uint64_t once;
    uint64_t removed;
} ListenerRecord;

// Reads record `idx` of `doc_id` through ops 95-100.
static ListenerRecord lis_record(uint32_t doc_id, uint32_t idx) {
    ListenerRecord rec;
    rec.id = hokka_doc_state_op(DOC_LIS_ID, doc_id, idx, 0, 0);
    rec.slot = hokka_doc_state_op(DOC_LIS_SLOT, doc_id, idx, 0, 0);
    rec.kind = hokka_doc_state_op(DOC_LIS_KIND, doc_id, idx, 0, 0);
    rec.capture = hokka_doc_state_op(DOC_LIS_CAPTURE, doc_id, idx, 0, 0);
    rec.once = hokka_doc_state_op(DOC_LIS_ONCE, doc_id, idx, 0, 0);
    rec.removed = hokka_doc_state_op(DOC_LIS_REMOVED, doc_id, idx, 0, 0);
    return rec;
}

// True when two listener records are field-equal.
static int lis_eq(ListenerRecord a, ListenerRecord b) {
    return a.id == b.id && a.slot == b.slot && a.kind == b.kind &&
           a.capture == b.capture && a.once == b.once && a.removed == b.removed;
}

// True when record `idx` of `doc_id` equals the six expected fields.
static int lis_is(uint32_t doc_id, uint32_t idx, uint64_t id, uint64_t slot,
                  uint64_t kind, uint64_t capture, uint64_t once, uint64_t removed) {
    ListenerRecord rec = lis_record(doc_id, idx);
    return rec.id == id && rec.slot == slot && rec.kind == kind &&
           rec.capture == capture && rec.once == once && rec.removed == removed;
}

// Disjoint fixtures: page carries #pagebtn + #marker; chrome the
// mirror shapes under distinct ids (the batch-46 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-lis</title></head><body>"
    "<button id=pagebtn>PageLis</button><p id=marker>PageMarker</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-lis</title></head><body>"
    "<button id=chromebtn>ChromeLis</button><p id=chromemarker>ChromeMarker</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0, chrome_marker = 0;
    uint32_t page_setup_lid = 0, chrome_setup_lid = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). One setup listener each
    //    (page: marker, kind 9201, bubble; chrome: #chromebtn,
    //    kind 9203, bubble). Then, from page selection, require
    //    ops 95-100 to name record 0 of each document: plain ids
    //    (1 = the pre-tag counter both mints start from), the
    //    targets' slot words, the registered kinds, capture=0,
    //    once=0, removed=0.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");
        page_setup_lid = hokka_listener_add(page_marker, 9201, 0, 0);
        check(page_setup_lid == 1, "page setup listener mints plain id 1 (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        check(chrome_btn != 0 && chrome_marker != 0, "chrome targets resolve (setup)");
        chrome_setup_lid = hokka_listener_add(chrome_btn, 9203, 0, 0);
        check(chrome_setup_lid == (CHROME_TAG | 1u),
              "chrome setup listener mints tagged id (setup, pinned batch 13)");

        (void)hokka_doc_select(DOC_PAGE);
        check(lis_is(DOC_PAGE, 0, 1, handle_slot(page_marker), 9201, 0, 0, 0) &&
              lis_is(DOC_CHROME, 0, 1, handle_slot(chrome_btn), 9203, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 1 &&
              page_btn != 0 && chrome_marker != 0,
              "ops 95-100 name record 0 of each document (plain id, slot, kind, bubble, live)");
    }

    // 2. A capture+once registration on the other target is
    //    record 1 in each document, routed by handle tag from
    //    the opposite selection. Op 96 cross-checks against the
    //    target handle's slot word; op 95 answers the PLAIN id
    //    (chrome's tagged mint minus the tag).
    {
        uint32_t page_lid = hokka_listener_add(page_btn, 9301, 1, 1);
        check(page_lid == 2, "page capture+once listener mints id 2 (setup)");
        check(lis_is(DOC_PAGE, 1, 2, handle_slot(page_btn), 9301, 1, 1, 0) &&
              lis_is(DOC_PAGE, 0, 1, handle_slot(page_marker), 9201, 0, 0, 0),
              "page record 1 is capture+once on #pagebtn; record 0 pinned");

        (void)hokka_doc_select(DOC_CHROME);
        uint32_t chrome_lid = hokka_listener_add(chrome_marker, 9303, 1, 1);
        check(chrome_lid == (CHROME_TAG | 2u),
              "routed chrome capture+once listener mints tagged 2 (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(lis_is(DOC_CHROME, 1, 2, handle_slot(chrome_marker), 9303, 1, 1, 0) &&
              lis_is(DOC_CHROME, 0, 1, handle_slot(chrome_btn), 9203, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 2,
              "chrome record 1 is capture+once on #chromemarker with PLAIN id 2; record 0 pinned");
    }

    // 3. Selection-independent: the same records read identically
    //    from either selection.
    {
        ListenerRecord page0 = lis_record(DOC_PAGE, 0);
        ListenerRecord page1 = lis_record(DOC_PAGE, 1);
        ListenerRecord chrome0 = lis_record(DOC_CHROME, 0);
        ListenerRecord chrome1 = lis_record(DOC_CHROME, 1);
        (void)hokka_doc_select(DOC_CHROME);
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              lis_eq(lis_record(DOC_PAGE, 1), page1) &&
              lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              lis_eq(lis_record(DOC_CHROME, 1), chrome1),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              lis_eq(lis_record(DOC_PAGE, 1), page1) &&
              lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              lis_eq(lis_record(DOC_CHROME, 1), chrome1),
              "records identical from page selection (selection-independent)");
    }

    // 4. Routed registrations land in the handle's own document:
    //    a chrome-target add from page selection is chrome
    //    record 2 (page keeps two records); a page-target add
    //    from chrome selection is page record 2 (chrome pinned).
    uint32_t routed_chrome_lid = 0, routed_page_lid = 0;
    {
        routed_chrome_lid = hokka_listener_add(chrome_btn, 9403, 0, 0);
        check(routed_chrome_lid == (CHROME_TAG | 3u),
              "routed chrome add from page selection mints tagged 3 (setup)");
        check(lis_is(DOC_CHROME, 2, 3, handle_slot(chrome_btn), 9403, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 3,
              "chrome record 2 lands in chrome only; page keeps two records");

        (void)hokka_doc_select(DOC_CHROME);
        routed_page_lid = hokka_listener_add(page_marker, 9401, 0, 0);
        check(routed_page_lid == 3,
              "routed page add from chrome selection mints plain 3 (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(lis_is(DOC_PAGE, 2, 3, handle_slot(page_marker), 9401, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 3,
              "page record 2 lands in page only; chrome pinned at three");
    }

    // 5. The tombstone is readable: removing the routed chrome
    //    listener sets op 100 on chrome record 2 while id, slot
    //    and kind stand; the count (op 43) stands; a second
    //    remove answers 0; page records pin throughout.
    {
        ListenerRecord page2 = lis_record(DOC_PAGE, 2);
        check(hokka_listener_remove(routed_chrome_lid) == 1,
              "tagged chrome listener removes (setup, pinned)");
        check(lis_is(DOC_CHROME, 2, 3, handle_slot(chrome_btn), 9403, 0, 0, 1) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_listener_remove(routed_chrome_lid) == 0,
              "remove tombstones chrome record 2 (op 100=1); count stands, re-remove 0");
        check(lis_eq(lis_record(DOC_PAGE, 2), page2) &&
              lis_is(DOC_CHROME, 0, 1, handle_slot(chrome_btn), 9203, 0, 0, 0) &&
              lis_is(DOC_CHROME, 1, 2, handle_slot(chrome_marker), 9303, 1, 1, 0),
              "chrome remove leaves page record 2 and chrome records 0/1 pinned");
    }

    // 6. A destroyed target keeps its raw slot word in op 96
    //    while the record's other fields stand (the batch-52
    //    raw-residue idiom). Page record 1 sits on #pagebtn:
    //    destroy it under page selection, then read from chrome
    //    selection too.
    {
        uint64_t page_btn_slot = handle_slot(page_btn);
        check(hokka_dom_destroy(page_btn) == 1, "trusted destroy of #pagebtn returns 1 (setup)");
        check(lis_is(DOC_PAGE, 1, 2, page_btn_slot, 9301, 1, 1, 0),
              "destroyed target: page record 1 keeps raw slot word and fields");
        (void)hokka_doc_select(DOC_CHROME);
        check(lis_is(DOC_PAGE, 1, 2, page_btn_slot, 9301, 1, 1, 0) &&
              lis_is(DOC_CHROME, 2, 3, handle_slot(chrome_btn), 9403, 0, 0, 1),
              "destroyed-target record reads identically from chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Pure-read control: repeated reads move no field, node
    //    count, listener count, or accounted bytes in either
    //    engine.
    {
        ListenerRecord page0 = lis_record(DOC_PAGE, 0);
        ListenerRecord page1 = lis_record(DOC_PAGE, 1);
        ListenerRecord page2 = lis_record(DOC_PAGE, 2);
        ListenerRecord chrome0 = lis_record(DOC_CHROME, 0);
        ListenerRecord chrome1 = lis_record(DOC_CHROME, 1);
        ListenerRecord chrome2 = lis_record(DOC_CHROME, 2);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)lis_record(DOC_PAGE, 0);
        (void)lis_record(DOC_CHROME, 0);
        (void)lis_record(DOC_PAGE, 1);
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              lis_eq(lis_record(DOC_PAGE, 1), page1) &&
              lis_eq(lis_record(DOC_PAGE, 2), page2) &&
              lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              lis_eq(lis_record(DOC_CHROME, 1), chrome1) &&
              lis_eq(lis_record(DOC_CHROME, 2), chrome2) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 3,
              "repeated record reads never mutate fields, nodes, counts or bytes");
    }

    // 8. `dom_reset` (routed LIFE_RESET) clears the records in
    //    the NAMED document only: op 43 answers 0 there and
    //    every field op answers 0 (no record 0), while the other
    //    document's records pin exactly; a reload re-mints ids
    //    from 1 in that document only (op 39 + op 95 agree).
    {
        (void)hokka_doc_select(DOC_PAGE);
        ListenerRecord chrome0 = lis_record(DOC_CHROME, 0);
        ListenerRecord chrome1 = lis_record(DOC_CHROME, 1);
        ListenerRecord chrome2 = lis_record(DOC_CHROME, 2);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 0 &&
              lis_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_PAGE, 0, 0, 0) == 1,
              "page reset: no records (all field ops 0); next id restamps to 1");
        check(lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              lis_eq(lis_record(DOC_CHROME, 1), chrome1) &&
              lis_eq(lis_record(DOC_CHROME, 2), chrome2) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 3,
              "page reset leaves chrome records fully pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        uint32_t lid = hokka_listener_add(page_marker, 9201, 0, 0);
        check(lid == 1 &&
              lis_is(DOC_PAGE, 0, 1, handle_slot(page_marker), 9201, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_PAGE, 0, 0, 0) == 2,
              "reloaded page re-mints listener id 1; op 39 + op 95 agree");
        check(lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              lis_eq(lis_record(DOC_CHROME, 1), chrome1) &&
              lis_eq(lis_record(DOC_CHROME, 2), chrome2),
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        ListenerRecord page0 = lis_record(DOC_PAGE, 0);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 0 &&
              lis_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_CHROME, 0, 0, 0) == 1,
              "chrome reset: no records (all field ops 0); next id restamps to 1");
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reset leaves page record pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        lid = hokka_listener_add(chrome_btn, 9203, 0, 0);
        check(lid == (CHROME_TAG | 1u) &&
              lis_is(DOC_CHROME, 0, 1, handle_slot(chrome_btn), 9203, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_CHROME, 0, 0, 0) == 2,
              "reloaded chrome re-mints plain id 1 (tagged on the way out); op 39 + op 95 agree");
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reload leaves page record pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 9. Legacy pin: ops 0/39/43 stand untouched. Unknown
    //    doc_id answers 0 for all six field ops, an unknown op
    //    answers 0 from either document, and an out-of-range
    //    record index answers 0 for every field; none of the
    //    three mutates anything (all records, both counts and
    //    both accounted bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_NEXT_LIS, DOC_CHROME, 0, 0, 0) == 2,
              "batch-16/39/43 pinned reads stand (node counts, listener counts, next ids)");

        ListenerRecord page0 = lis_record(DOC_PAGE, 0);
        ListenerRecord chrome0 = lis_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_LIS_ID, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LIS_SLOT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LIS_KIND, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LIS_CAPTURE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LIS_ONCE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LIS_REMOVED, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 95-100 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(lis_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0) &&
              lis_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0) &&
              lis_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(lis_eq(lis_record(DOC_PAGE, 0), page0) &&
              lis_eq(lis_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STATE_LISTENERS, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    (void)page_setup_lid;
    (void)chrome_setup_lid;
    (void)routed_page_lid;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}

