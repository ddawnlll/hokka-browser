// ============================================================================
// judges/multidoc/frame_record_route_doc_test.c — the dispatch frame
//                              records resolve in the named
//                              document (batch 54)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `DispatchFrame` records
//   themselves (core/types.goose: frame_id, kind, target,
//   path_start, path_len, path_idx, phase, lis_cursor, lis_limit,
//   stopped, canceled) still have NO named-document read. Batch
//   53 routed the `Listener` records (doc-state ops 95-100), but
//   the frame fields behind them were observable only through the
//   frame-tagged batch-14 multiplex (`hokka_dispatch_frame_op`
//   answers depth 0/abort 1/orphans 5/default_runs 6 and the
//   mutating stop/cancel/abort ops 2-4 — never the stored field
//   words) or by polling `hokka_dispatch_next`, which itself
//   advances `path_idx`/`phase`/`lis_cursor` and so cannot audit
//   a frame without disturbing it. Batch 47 routed the frame
//   COUNT (op 45) and batch 45 the next-frame-id counter (op 40),
//   but neither answers what a live frame holds: a trusted host
//   composing page+chrome under one selection therefore cannot
//   audit either document's in-flight dispatches — which target,
//   which position in the frozen path, which phase, where the
//   listener scan cursor stands — without switching selection and
//   polling (which mutates). The eleven record fields ride the
//   batch-16 numeric document-state multiplex as eleven new ops
//   (no new export, no widening of any pinned op, no signature
//   change), keyed by the record index in arg1 (the batch-16
//   op-28 / batch-53 precedent):
//       op 101 -> `frames[arg1].frame_id` (the PLAIN per-engine
//                 id, untagged: chrome stores plain ids and tags
//                 only on the way out — the batch-53 idiom)
//       op 102 -> `frames[arg1].kind` (the event-kind word handed
//                 to `dispatch_begin`)
//       op 103 -> `frames[arg1].target` (the target's raw slot id,
//                 the batch-52 raw-residue idiom: a destroyed
//                 target keeps its slot word here)
//       op 104 -> `frames[arg1].path_start` (start index of the
//                 frozen path slice in `dispatch_path`)
//       op 105 -> `frames[arg1].path_len` (frozen ancestor count
//                 handed to this frame)
//       op 106 -> `frames[arg1].path_idx` (live cursor into the
//                 frozen path; advanced by `dispatch_next`)
//       op 107 -> `frames[arg1].phase` (1 capture / 2 target /
//                 3 bubble; advanced by `dispatch_next`)
//       op 108 -> `frames[arg1].lis_cursor` (live listener-scan
//                 cursor; advanced by `dispatch_next`)
//       op 109 -> `frames[arg1].lis_limit` (the dispatch-wide
//                 listener snapshot recorded at `dispatch_begin`
//                 — listeners past it are never invoked in this
//                 dispatch)
//       op 110 -> `frames[arg1].stopped` (0/1; the
//                 `dispatch_stop_frame` stamp)
//       op 111 -> `frames[arg1].canceled` (0/1; the
//                 `dispatch_cancel_frame` stamp)
//   Ops 101-111 are the next free slots after op 100 REMOVED
//   (batch 53); ops 0-100 keep their exact semantics (pinned by
//   the batch-14/16-53 judges and re-pinned here for ops
//   0/40/45). Two live frames, one per document, are begun
//   (routed by target-handle tag from the other selection), then
//   ops 101-111 name each document's record 0. An out-of-range
//   index answers 0 for every field op; an unknown doc_id
//   answers 0; an unknown op answers 0; none of the three mutates
//   either engine (reading a record writes nothing — in
//   particular the reads never count as orphan polls). The
//   trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn +
//   #marker; chrome: #chromebtn + #chromemarker), registers
//   listeners so the begin-time snapshot limit is non-trivial,
//   then requires, from EITHER selection:
//   - ops 101-111 name each document's live frame: plain
//     frame_id (the tagged chrome mint minus DOC_CHROME_TAG),
//     kind echoes the begin, target is the target handle's slot
//     word, path_start/path_len freeze the begin-time slice,
//     path_idx/phase stamp the initial capture position (path_len
//     - 1 / PHASE_CAPTURE=1 for a deep target), lis_cursor 0,
//     lis_limit the listener count at begin, stopped/canceled 0;
//   - advancing `dispatch_next` moves path_idx/phase/lis_cursor
//     in the NAMED document only (its own frame walks; the other
//     document's frame pins exactly), and reading the fields
//     never moves them;
//   - the stop/cancel stamps are readable: after stop-frame and
//     cancel-frame, op 110/111 answer 1 for that record while
//     the other stamps stay 0;
//   - selection-independent: the eleven fields read identically
//     from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the frames in the
//     NAMED document only: op 45 answers 0 there and every field
//     op answers 0 (no record 0), while the other document's
//     frame pins exactly; reloads re-mint frame ids from 1 in
//     that document only (op 40 + op 101 agree);
//   - pure-read control: repeated reads move no field, node
//     count, frame count, orphan count, or accounted bytes in
//     either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 101-111 + op 999) and mutate nothing;
//   - legacy pin: ops 0/40/45 stand untouched; no `__hk_*` prim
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

// Batch-14 frame op used here: stop the named top frame.
#define FRAME_OP_STOP   3u
// Batch-14 frame op used here: cancel the named top frame.
#define FRAME_OP_CANCEL 4u

// Batch-16/40/45 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT    0u
#define DOC_STATE_NEXT_FR 40u
#define DOC_STATE_FRAMES  45u

// Batch-54 frame record fields: 101 frame_id, 102 kind, 103 target,
// 104 path_start, 105 path_len, 106 path_idx, 107 phase,
// 108 lis_cursor, 109 lis_limit, 110 stopped, 111 canceled
// (arg1 = record index).
#define DOC_FR_ID        101u
#define DOC_FR_KIND      102u
#define DOC_FR_TARGET    103u
#define DOC_FR_PATHSTART 104u
#define DOC_FR_PATHLEN   105u
#define DOC_FR_PATHIDX   106u
#define DOC_FR_PHASE     107u
#define DOC_FR_LISCURSOR 108u
#define DOC_FR_LISLIMIT  109u
#define DOC_FR_STOPPED   110u
#define DOC_FR_CANCELED  111u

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

// One dispatch frame record read through ops 101-111.
typedef struct {
    uint64_t frame_id;
    uint64_t kind;
    uint64_t target;
    uint64_t path_start;
    uint64_t path_len;
    uint64_t path_idx;
    uint64_t phase;
    uint64_t lis_cursor;
    uint64_t lis_limit;
    uint64_t stopped;
    uint64_t canceled;
} FrameRecord;

// Reads record `idx` of `doc_id` through ops 101-111.
static FrameRecord fr_record(uint32_t doc_id, uint32_t idx) {
    FrameRecord rec;
    rec.frame_id = hokka_doc_state_op(DOC_FR_ID, doc_id, idx, 0, 0);
    rec.kind = hokka_doc_state_op(DOC_FR_KIND, doc_id, idx, 0, 0);
    rec.target = hokka_doc_state_op(DOC_FR_TARGET, doc_id, idx, 0, 0);
    rec.path_start = hokka_doc_state_op(DOC_FR_PATHSTART, doc_id, idx, 0, 0);
    rec.path_len = hokka_doc_state_op(DOC_FR_PATHLEN, doc_id, idx, 0, 0);
    rec.path_idx = hokka_doc_state_op(DOC_FR_PATHIDX, doc_id, idx, 0, 0);
    rec.phase = hokka_doc_state_op(DOC_FR_PHASE, doc_id, idx, 0, 0);
    rec.lis_cursor = hokka_doc_state_op(DOC_FR_LISCURSOR, doc_id, idx, 0, 0);
    rec.lis_limit = hokka_doc_state_op(DOC_FR_LISLIMIT, doc_id, idx, 0, 0);
    rec.stopped = hokka_doc_state_op(DOC_FR_STOPPED, doc_id, idx, 0, 0);
    rec.canceled = hokka_doc_state_op(DOC_FR_CANCELED, doc_id, idx, 0, 0);
    return rec;
}

// True when two frame records are field-equal.
static int fr_eq(FrameRecord a, FrameRecord b) {
    return a.frame_id == b.frame_id && a.kind == b.kind &&
           a.target == b.target && a.path_start == b.path_start &&
           a.path_len == b.path_len && a.path_idx == b.path_idx &&
           a.phase == b.phase && a.lis_cursor == b.lis_cursor &&
           a.lis_limit == b.lis_limit && a.stopped == b.stopped &&
           a.canceled == b.canceled;
}

// True when record `idx` of `doc_id` equals the eleven expected fields.
static int fr_is(uint32_t doc_id, uint32_t idx, uint64_t frame_id, uint64_t kind,
                 uint64_t target, uint64_t path_start, uint64_t path_len,
                 uint64_t path_idx, uint64_t phase, uint64_t lis_cursor,
                 uint64_t lis_limit, uint64_t stopped, uint64_t canceled) {
    FrameRecord rec = fr_record(doc_id, idx);
    return rec.frame_id == frame_id && rec.kind == kind &&
           rec.target == target && rec.path_start == path_start &&
           rec.path_len == path_len && rec.path_idx == path_idx &&
           rec.phase == phase && rec.lis_cursor == lis_cursor &&
           rec.lis_limit == lis_limit && rec.stopped == stopped &&
           rec.canceled == canceled;
}

// Disjoint fixtures: page carries #pagebtn + #marker; chrome the
// mirror shapes under distinct ids (the batch-53 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-frame</title></head><body>"
    "<button id=pagebtn>PageFrame</button><p id=marker>PageMarker</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-frame</title></head><body>"
    "<button id=chromebtn>ChromeFrame</button><p id=chromemarker>ChromeMarker</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0, chrome_marker = 0;
    uint32_t page_frame = 0, chrome_frame = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). One listener each so the
    //    begin-time snapshot limit is 1. Then, from page
    //    selection, begin a deep-target dispatch in each document
    //    (routed by handle tag): page on #marker, chrome on
    //    #chromemarker. Require ops 101-111 to name record 0 of
    //    each document: plain frame_id 1, the begun kinds,
    //    targets' slot words, path_start 0, path_len >= 2,
    //    path_idx == path_len - 1 (initial capture position),
    //    phase 1 (CAPTURE), lis_cursor 0, lis_limit 1, stamps 0.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");
        check(hokka_listener_add(page_marker, 9501, 0, 0) == 1,
              "page setup listener mints plain id 1 (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        check(chrome_btn != 0 && chrome_marker != 0, "chrome targets resolve (setup)");
        check(hokka_listener_add(chrome_marker, 9503, 0, 0) == (CHROME_TAG | 1u),
              "chrome setup listener mints tagged id (setup, pinned batch 13)");

        (void)hokka_doc_select(DOC_PAGE);
        page_frame = hokka_dispatch_begin(page_marker, 9601);
        check(page_frame == 1, "page frame mints plain id 1 (setup)");
        chrome_frame = hokka_dispatch_begin(chrome_marker, 9603);
        check(chrome_frame == (CHROME_TAG | 1u),
              "routed chrome frame mints tagged 1 (setup)");

        FrameRecord pr = fr_record(DOC_PAGE, 0);
        FrameRecord cr = fr_record(DOC_CHROME, 0);
        check(pr.frame_id == 1 && pr.kind == 9601 &&
              pr.target == handle_slot(page_marker) && pr.path_start == 0 &&
              pr.path_len >= 2 && pr.path_idx == pr.path_len - 1 &&
              pr.phase == 1 && pr.lis_cursor == 0 && pr.lis_limit == 1 &&
              pr.stopped == 0 && pr.canceled == 0,
              "ops 101-111 name page frame 0 (plain id, kind, target slot, frozen slice, capture start)");
        check(cr.frame_id == 1 && cr.kind == 9603 &&
              cr.target == handle_slot(chrome_marker) && cr.path_start == 0 &&
              cr.path_len >= 2 && cr.path_idx == cr.path_len - 1 &&
              cr.phase == 1 && cr.lis_cursor == 0 && cr.lis_limit == 1 &&
              cr.stopped == 0 && cr.canceled == 0,
              "ops 101-111 name chrome frame 0 with PLAIN id 1 (tag rides the mint only)");
        check(hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1,
              "op 45 counts one live frame in each document (setup pin)");
    }

    // 2. Advancing dispatch_next moves path_idx/phase/lis_cursor
    //    in the NAMED document only (its own frame walks; the
    //    other document's frame pins exactly), and reading the
    //    fields never moves them. The probe-pinned walk on this
    //    machine: the listener sits on the deep #marker target,
    //    but the begin lands in CAPTURE at the path top and the
    //    walk never delivers it before exhausting (the committed
    //    dispatch_state_machine behaviour, pinned here only as
    //    the cursor movement — delivery itself is pinned by
    //    dispatch_route_doc). One next() therefore moves
    //    lis_cursor 0->1 and phase into a later phase; the
    //    frozen fields pin.
    {
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        FrameRecord page0 = fr_record(DOC_PAGE, 0);
        (void)hokka_dispatch_next(page_frame);
        FrameRecord advanced = fr_record(DOC_PAGE, 0);
        check(advanced.frame_id == page0.frame_id && advanced.kind == page0.kind &&
              advanced.target == page0.target &&
              advanced.path_start == page0.path_start &&
              advanced.path_len == page0.path_len &&
              advanced.lis_limit == page0.lis_limit &&
              advanced.stopped == 0 && advanced.canceled == 0 &&
              (advanced.path_idx != page0.path_idx || advanced.phase != page0.phase ||
               advanced.lis_cursor != page0.lis_cursor),
              "page next moves the live cursor fields; frozen fields pin");
        check(fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "page advance leaves chrome frame 0 pinned");
        FrameRecord again = fr_record(DOC_PAGE, 0);
        check(fr_eq(again, advanced), "repeated field reads never move the frame (pure)");
    }

    // 3. Selection-independent: the same records read identically
    //    from either selection.
    {
        FrameRecord page0 = fr_record(DOC_PAGE, 0);
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "records identical from page selection (selection-independent)");
    }

    // 4. The stop/cancel stamps are readable: stop-frame on the
    //    page frame sets op 110 there; cancel-frame on the chrome
    //    frame sets op 111 there; the other stamps stay 0 and the
    //    other document's frame pins.
    {
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        check(hokka_dispatch_frame_op(FRAME_OP_STOP, page_frame, 0) == 1,
              "page stop-frame lands (setup, pinned batch 14)");
        FrameRecord pr = fr_record(DOC_PAGE, 0);
        check(pr.stopped == 1 && pr.canceled == 0 && pr.frame_id == 1 && pr.kind == 9601,
              "op 110 reads the page stop stamp; cancel stays 0");
        check(fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "page stop leaves chrome frame 0 pinned");

        FrameRecord page1 = fr_record(DOC_PAGE, 0);
        check(hokka_dispatch_frame_op(FRAME_OP_CANCEL, chrome_frame, 0) == 1,
              "chrome cancel-frame lands (setup, pinned batch 14)");
        FrameRecord cr = fr_record(DOC_CHROME, 0);
        check(cr.canceled == 1 && cr.stopped == 0 && cr.frame_id == 1 && cr.kind == 9603,
              "op 111 reads the chrome cancel stamp; stop stays 0");
        check(fr_eq(fr_record(DOC_PAGE, 0), page1),
              "chrome cancel leaves page frame 0 pinned");
    }

    // 5. A second frame begins as record 1 in its own document
    //    only (nested begin above the live frame): page record 1
    //    gets plain frame_id 2 with path_start past record 0's
    //    frozen slice; chrome keeps one frame.
    {
        uint32_t inner = hokka_dispatch_begin(page_btn, 9701);
        check(inner == 2, "nested page frame mints plain id 2 (setup)");
        FrameRecord rec1 = fr_record(DOC_PAGE, 1);
        FrameRecord rec0 = fr_record(DOC_PAGE, 0);
        check(rec1.frame_id == 2 && rec1.kind == 9701 &&
              rec1.target == handle_slot(page_btn) &&
              rec1.path_start == rec0.path_len &&
              rec1.lis_limit == 1 && rec1.lis_cursor == 0 &&
              rec1.stopped == 0 && rec1.canceled == 0,
              "page record 1 is the nested frame with path_start past record 0's slice");
        check(fr_eq(fr_record(DOC_PAGE, 0), rec0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1,
              "nested begin pins record 0; counts 2/1");
        check(hokka_dispatch_end(inner) == 1, "nested page frame ends (setup)");
        check(fr_eq(fr_record(DOC_PAGE, 0), rec0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1,
              "nested end pops record 1; record 0 pinned");
    }

    // 6. Frames end cleanly from either selection (pinned
    //    semantics): page (stopped, not canceled) ends 1; chrome
    //    (canceled) ends 0; each document's count returns to 0
    //    and the other frame pins across the first end.
    {
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        check(hokka_dispatch_end(page_frame) == 1,
              "page frame end runs the default (setup, pinned)");
        check(hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 0 &&
              fr_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
              "ended page frame: count 0, every field op 0");
        check(fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "page end leaves chrome frame 0 pinned");
        check(hokka_dispatch_end(chrome_frame) == 0,
              "canceled chrome frame end answers 0 (setup, pinned)");
        check(hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 0 &&
              fr_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
              "ended chrome frame: count 0, every field op 0");
    }

    // 7. Pure-read control: begin one frame per document, then
    //    repeated reads move no field, node count, frame count,
    //    orphan count, or accounted bytes in either engine.
    //    (Reading a record must never count as an orphan poll.)
    uint32_t page_frame2 = 0, chrome_frame2 = 0;
    {
        page_frame2 = hokka_dispatch_begin(page_marker, 9801);
        check(page_frame2 == 3, "page frame re-mints id 3 (setup; counter monotonic)");
        (void)hokka_doc_select(DOC_CHROME);
        chrome_frame2 = hokka_dispatch_begin(chrome_marker, 9803);
        check(chrome_frame2 == (CHROME_TAG | 2u),
              "chrome frame re-mints tagged 2 (setup)");
        (void)hokka_doc_select(DOC_PAGE);

        FrameRecord page0 = fr_record(DOC_PAGE, 0);
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_orphans0 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t chrome_orphans0 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)fr_record(DOC_PAGE, 0);
        (void)fr_record(DOC_CHROME, 0);
        (void)fr_record(DOC_PAGE, 0);
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t chrome_orphans1 = hokka_dispatch_orphans();
        (void)hokka_doc_select(DOC_PAGE);
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              fr_eq(fr_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_dispatch_orphans() == page_orphans0 &&
              chrome_orphans1 == chrome_orphans0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1,
              "repeated record reads never mutate fields, nodes, counts, orphans or bytes");
        check(page0.frame_id == 3 && page0.kind == 9801 &&
              chrome0.frame_id == 2 && chrome0.kind == 9803,
              "second-generation frames carry plain ids 3/2 (counters monotonic across ends)");
    }

    // 8. `dom_reset` (routed LIFE_RESET) clears the frames in the
    //    NAMED document only: op 45 answers 0 there and every
    //    field op answers 0 (no record 0), while the other
    //    document's frame pins exactly; a reload re-mints frame
    //    ids from 1 in that document only (op 40 + op 101 agree).
    {
        (void)hokka_doc_select(DOC_PAGE);
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 0 &&
              fr_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_PAGE, 0, 0, 0) == 1,
              "page reset: no frames (all field ops 0); next id restamps to 1");
        check(fr_eq(fr_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1,
              "page reset leaves chrome frame pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(hokka_listener_add(page_marker, 9501, 0, 0) == 1,
              "reloaded page listener re-mints id 1 (setup)");
        page_frame2 = hokka_dispatch_begin(page_marker, 9601);
        check(page_frame2 == 1 &&
              hokka_doc_state_op(DOC_FR_ID, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_PAGE, 0, 0, 0) == 2,
              "reloaded page re-mints frame id 1; op 40 + op 101 agree");
        check(fr_eq(fr_record(DOC_CHROME, 0), chrome0),
              "page reload leaves chrome frame pinned");

        (void)hokka_doc_select(DOC_CHROME);
        FrameRecord page0 = fr_record(DOC_PAGE, 0);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 0 &&
              fr_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_CHROME, 0, 0, 0) == 1,
              "chrome reset: no frames (all field ops 0); next id restamps to 1");
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reset leaves page frame pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        check(hokka_listener_add(chrome_marker, 9503, 0, 0) == (CHROME_TAG | 1u),
              "reloaded chrome listener re-mints tagged 1 (setup)");
        chrome_frame2 = hokka_dispatch_begin(chrome_marker, 9603);
        check(chrome_frame2 == (CHROME_TAG | 1u) &&
              hokka_doc_state_op(DOC_FR_ID, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_CHROME, 0, 0, 0) == 2,
              "reloaded chrome re-mints plain frame id 1 (tagged on the way out); op 40 + op 101 agree");
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reload leaves page frame pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 9. Legacy pin: ops 0/40/45 stand untouched. Unknown doc_id
    //    answers 0 for all eleven field ops, an unknown op
    //    answers 0 from either document, and an out-of-range
    //    record index answers 0 for every field; none of the
    //    three mutates anything (all records, both counts and
    //    both accounted bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_NEXT_FR, DOC_CHROME, 0, 0, 0) == 2,
              "batch-16/40/45 pinned reads stand (node counts, frame counts, next ids)");

        FrameRecord page0 = fr_record(DOC_PAGE, 0);
        FrameRecord chrome0 = fr_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_FR_ID, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_KIND, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_TARGET, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_PATHSTART, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_PATHLEN, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_PATHIDX, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_PHASE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_LISCURSOR, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_LISLIMIT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_STOPPED, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FR_CANCELED, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 101-111 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(fr_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              fr_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              fr_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(fr_eq(fr_record(DOC_PAGE, 0), page0) &&
              fr_eq(fr_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STATE_FRAMES, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    (void)page_frame2;
    (void)chrome_frame2;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
