// ============================================================================
// judges/multidoc/tab_record_route_doc_test.c — the lifecycle tab
//                              records resolve in the named
//                              document (batch 69)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 16-68 routed named-document reads of
//   counts, lengths, scalar fields and record families across the
//   whole Engine, but the TabRecord records themselves
//   (core/types.goose: id, state, reason, pad1, gpu_bytes) still
//   have no named-document RECORD read. Batch 47 routed only the
//   tab count (doc-state op 44, `tabs.len`); the batch-16 ops
//   12/13 answer state/gpu_bytes for a tab id in the NAMED
//   document, but only by id lookup (a probe past the end answers
//   the same 4/0 fallback as an unknown tab), op 17 (text) the
//   reason STRING, and the raw `reason` code word, the stored
//   `id`, and the `pad1` word surface nowhere at all — so a host
//   composing page+chrome under one selection cannot audit either
//   document's lifecycle ledger (which tabs exist, their stored
//   ids, lifecycle states, reason codes, accounted GPU bytes)
//   record-by-record without switching selection and re-deriving
//   them from id probes that cannot distinguish "record 0" from
//   "no such tab". The five record fields ride the batch-16
//   numeric document-state multiplex as five new ops (no new
//   export, no widening of any pinned op, no signature change),
//   keyed by the record index in arg1 (the batch-53 listener-
//   record precedent):
//       op 185 -> `tabs[arg1].id` (the PLAIN per-engine dense id)
//       op 186 -> `tabs[arg1].state` (the RAW TabRecord state word:
//                0 Active / 1 KeepAlive / 2 Frozen / 3 OnDisk /
//                4 Discarded, core/lifecycle.goose)
//       op 187 -> `tabs[arg1].reason` (the RAW reason code word:
//                0 Front / 1 KeepAlive / 2 Switched / 3 Idle /
//                4 OnDisk / 5 OpenedAsleep / 6 SleepAll — never the
//                localized reason text)
//       op 188 -> `tabs[arg1].pad1` (the RAW padding word; never
//                stamped by any writer, so it answers 0 on every
//                minted record — pinned, not repaired)
//       op 189 -> `tabs[arg1].gpu_bytes` (the RAW accounted GPU
//                surface bytes; a Frozen/OnDisk/Discarded
//                transition zeroes it)
//   Ops 185-189 are the next free slots after op 184 HREF_LEN
//   (batch 66); ops 0-184 keep their exact semantics (pinned by
//   the batch-16/47 judges and re-pinned here for ops 12/13/44,
//   text op 17, and the legacy selection-bound tab reads). Tabs
//   are minted per document under its own selection (fixture
//   setup); the judged mutations land via the routed batch-16
//   ops 11/14/15 (transition / set-reason / set-gpu-bytes) from
//   either selection. An out-of-range index answers 0 for every
//   field op; an unknown doc_id answers 0 (op 185 with unknown
//   doc must answer 0, not tab id 1); an unknown op answers 0;
//   none of the three mutates either engine (reading a record
//   writes nothing). The trusted host API only: no `__hk_*` prim
//   exposes `hokka_doc_state_op` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn + text;
//   chrome: #chromebtn only — the documents stand apart through
//   their node counts and titles), mints two tabs in each under
//   its own selection, then requires, from EITHER selection:
//   - ops 185-189 name each document's records: id is the dense
//     per-engine id (record idx+1), state/reason/gpu echo the
//     mint (Active/Front/registered bytes), pad1 answers 0;
//     record 1 in each document is the second mint;
//   - cross-document absence: page record 2 and chrome record 2
//     answer 0 (only two records each), and minted-uniqueness
//     (no record of one document appears in the other);
//   - a routed transition to KeepAlive moves only the NAMED
//     document's record 0 (state 1, reason 1 — the transition
//     stamps both words, core/lifecycle.goose `tab_transition`);
//     a routed set-reason moves only the named document's record
//     1 reason word (code 3 Idle); a routed set-gpu-bytes moves
//     only the named document's record 1 gpu word — mirror image
//     on the other document, with selection independence;
//   - a routed transition to Frozen zeroes the named document's
//     gpu_bytes and stamps state 2 / reason 2 while the other
//     document pins exactly (note: Frozen also clears that
//     engine's semantic caches — the Semantic IR record count
//     op 8 is NOT part of this leg's snapshot; only the tab
//     records and the untouched document's ledger bytes pin);
//   - probes past the end of newly minted tabs answer the same
//     fallback (state 4 Discarded / gpu 0 / reason "") through
//     the legacy id reads while the record ops answer 0 at the
//     at-length index (op 44 distinguishes the two);
//   - `dom_reset` (routed LIFE_RESET) never touches tabs: the
//     closed document answers its records exactly (count, ids,
//     states, reasons, gpu words all stand — host lifecycle
//     state outlives documents, batch 47) while the other
//     document pins exactly; reloads re-mint continuing dense
//     ids in that document only (record answers the next id);
//   - pure-read control: repeated reads move no field, tab count,
//     node count, or accounted bytes in either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 185-189 + op 999) and mutate nothing (all records,
//     both counts and both accounted bytes pinned across the
//     refusal);
//   - legacy pin: ops 12/13, text op 17, op 44 and the
//     selection-bound `hokka_tab_state` / `hokka_tab_gpu_bytes`
//     / `hokka_tab_reason` stand untouched under their own
//     selection; no `__hk_*` prim exposes `hokka_doc_state_op`
//     (#19, grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:M4]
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

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-16 routed tab ops re-pinned here (legacy pin leg).
#define DOC_STATE_TAB_TRANSITION 11u
#define DOC_STATE_TAB_STATE      12u
#define DOC_STATE_TAB_GPU        13u
#define DOC_STATE_TAB_SET_REASON 14u
#define DOC_STATE_TAB_SET_GPU    15u
#define DOC_STATE_TAB_COUNT      44u

// Batch-47 tab-count op (re-pinned).
#define DOC_STATE_TABS_LEN 44u

// Batch-69 tab records: 185 id, 186 state, 187 reason, 188 pad1,
// 189 gpu_bytes.
#define DOC_STATE_TAB_ID     185u
#define DOC_STATE_TAB_STATE_WORD 186u
#define DOC_STATE_TAB_REASON 187u
#define DOC_STATE_TAB_PAD1   188u
#define DOC_STATE_TAB_GPU_WORD 189u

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

// One tab record read through ops 185-189.
typedef struct {
    uint64_t id;
    uint64_t state;
    uint64_t reason;
    uint64_t pad1;
    uint64_t gpu_bytes;
} TabRecordWords;

// Reads tab record `idx` of `doc_id` through ops 185-189.
static TabRecordWords tab_of(uint32_t doc_id, uint32_t idx) {
    TabRecordWords record;
    record.id = hokka_doc_state_op(DOC_STATE_TAB_ID, doc_id, idx, 0, 0);
    record.state = hokka_doc_state_op(DOC_STATE_TAB_STATE_WORD, doc_id, idx, 0, 0);
    record.reason = hokka_doc_state_op(DOC_STATE_TAB_REASON, doc_id, idx, 0, 0);
    record.pad1 = hokka_doc_state_op(DOC_STATE_TAB_PAD1, doc_id, idx, 0, 0);
    record.gpu_bytes = hokka_doc_state_op(DOC_STATE_TAB_GPU_WORD, doc_id, idx, 0, 0);
    return record;
}

// True when two tab-record snapshots are field-equal.
static int tab_eq(TabRecordWords a, TabRecordWords b) {
    return a.id == b.id && a.state == b.state && a.reason == b.reason &&
           a.pad1 == b.pad1 && a.gpu_bytes == b.gpu_bytes;
}

// Disjoint fixtures (the documents stand apart through titles and
// node counts; tabs are minted under each selection).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-tab</title></head><body>"
    "<p id=pagebtn>PageTab words here</p><p id=marker>PageMarker</p>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-tab</title></head><body>"
    "<p id=chromebtn>ChromeTab words here</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_tid1 = 0, page_tid2 = 0, chrome_tid1 = 0, chrome_tid2 = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Two tabs minted in each under
    //    its own selection (registered bytes 4096/8192 page,
    //    2048/1024 chrome). Ops 185-189 name each document's
    //    records from either selection: id is the dense per-engine
    //    id, state Active (0), reason Front (0), pad1 0, gpu the
    //    registered bytes. Record 2 (at-length) answers 0 in both.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_tid1 = hokka_tab_register(4096);
        page_tid2 = hokka_tab_register(8192);
        check(page_tid1 == 1 && page_tid2 == 2, "page tab mints are dense 1/2 (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_tid1 = hokka_tab_register(2048);
        chrome_tid2 = hokka_tab_register(1024);
        check(chrome_tid1 == 1 && chrome_tid2 == 2, "chrome tab mints are dense 1/2 (setup)");

        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        TabRecordWords page1 = tab_of(DOC_PAGE, 1);
        check(page0.id == 1 && page0.state == 0 && page0.reason == 0 &&
              page0.pad1 == 0 && page0.gpu_bytes == 4096 &&
              page1.id == 2 && page1.state == 0 && page1.reason == 0 &&
              page1.pad1 == 0 && page1.gpu_bytes == 8192,
              "page tab records 0/1 name id/state/reason/pad/gpu exactly");
        TabRecordWords chrome0 = tab_of(DOC_CHROME, 0);
        TabRecordWords chrome1 = tab_of(DOC_CHROME, 1);
        check(chrome0.id == 1 && chrome0.state == 0 && chrome0.reason == 0 &&
              chrome0.pad1 == 0 && chrome0.gpu_bytes == 2048 &&
              chrome1.id == 2 && chrome1.state == 0 && chrome1.reason == 0 &&
              chrome1.pad1 == 0 && chrome1.gpu_bytes == 1024,
              "chrome tab records 0/1 name id/state/reason/pad/gpu exactly");

        (void)hokka_doc_select(DOC_PAGE);
        TabRecordWords page_at = tab_of(DOC_PAGE, 2);
        TabRecordWords chrome_at = tab_of(DOC_CHROME, 2);
        check(page_at.id == 0 && page_at.state == 0 && page_at.reason == 0 &&
              page_at.pad1 == 0 && page_at.gpu_bytes == 0 &&
              chrome_at.id == 0 && chrome_at.state == 0 && chrome_at.reason == 0 &&
              chrome_at.pad1 == 0 && chrome_at.gpu_bytes == 0 &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_CHROME, 0, 0, 0) == 2,
              "at-length tab index answers 0 five times over in both docs (op 44 distinguishes)");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_CHROME, 0), chrome0),
              "tab records read identically from page selection (selection-independent)");
        (void)hokka_doc_select(DOC_CHROME);
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1),
              "tab records read identically from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 2. Routed mutations land in the NAMED document only, from
    //    either selection. KeepAlive transition on page record 0
    //    (state 1, reason 1 per tab_transition); set-reason Idle
    //    (code 3) on page record 1; set-gpu 16384 on page record 1.
    //    Chrome pins exactly throughout. Mirror image on chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TabRecordWords chrome0 = tab_of(DOC_CHROME, 0);
        TabRecordWords chrome1 = tab_of(DOC_CHROME, 1);
        check(hokka_doc_state_op(DOC_STATE_TAB_TRANSITION, DOC_PAGE, 1, 1, 0) == 1,
              "routed page tab 1 -> KeepAlive returns 1 (setup)");
        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        check(page0.id == 1 && page0.state == 1 && page0.reason == 1 &&
              page0.pad1 == 0 && page0.gpu_bytes == 4096,
              "page record 0 KeepAlive: state 1, reason 1, gpu stands");
        check(tab_eq(tab_of(DOC_CHROME, 0), chrome0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1),
              "page transition leaves chrome tab records pinned");

        check(hokka_doc_state_op(DOC_STATE_TAB_SET_REASON, DOC_PAGE, 2, 3, 0) == 1,
              "routed page tab 2 set-reason Idle returns 1 (setup)");
        TabRecordWords page1 = tab_of(DOC_PAGE, 1);
        check(page1.id == 2 && page1.state == 0 && page1.reason == 3 &&
              page1.pad1 == 0 && page1.gpu_bytes == 8192,
              "page record 1 reason word 3 (Idle), rest pinned");
        check(tab_eq(tab_of(DOC_CHROME, 0), chrome0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1),
              "page set-reason leaves chrome tab records pinned");

        check(hokka_doc_state_op(DOC_STATE_TAB_SET_GPU, DOC_PAGE, 2, 0, 16384) == 1,
              "routed page tab 2 set-gpu returns 1 (setup)");
        TabRecordWords page1b = tab_of(DOC_PAGE, 1);
        check(page1b.id == 2 && page1b.gpu_bytes == 16384 && page1b.reason == 3 &&
              page1b.state == 0 && page1b.pad1 == 0,
              "page record 1 gpu 16384, reason/state pinned");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) &&
              tab_eq(tab_of(DOC_CHROME, 0), chrome0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1),
              "page set-gpu leaves page record 0 and chrome records pinned");

        // Mirror image: mutations on chrome from page selection.
        check(hokka_doc_state_op(DOC_STATE_TAB_TRANSITION, DOC_CHROME, 2, 1, 0) == 1,
              "routed chrome tab 2 -> KeepAlive returns 1 (setup)");
        TabRecordWords chrome1b = tab_of(DOC_CHROME, 1);
        check(chrome1b.id == 2 && chrome1b.state == 1 && chrome1b.reason == 1 &&
              chrome1b.pad1 == 0 && chrome1b.gpu_bytes == 1024,
              "chrome record 1 KeepAlive: state 1, reason 1, gpu stands");
        check(hokka_doc_state_op(DOC_STATE_TAB_SET_GPU, DOC_CHROME, 1, 0, 32768) == 1 &&
              hokka_doc_state_op(DOC_STATE_TAB_SET_REASON, DOC_CHROME, 1, 5, 0) == 1,
              "routed chrome tab 1 set-gpu/set-reason return 1 (setup)");
        TabRecordWords chrome0b = tab_of(DOC_CHROME, 0);
        check(chrome0b.id == 1 && chrome0b.state == 0 && chrome0b.reason == 5 &&
              chrome0b.pad1 == 0 && chrome0b.gpu_bytes == 32768,
              "chrome record 0 reason 5 (OpenedAsleep), gpu 32768");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_PAGE, 1), page1b),
              "chrome mutations leave page tab records pinned");
    }

    // 3. Frozen transition zeroes gpu_bytes and stamps state 2 /
    //    reason 2 in the NAMED document only; the other document
    //    pins exactly (records and accounted bytes). A probe past
    //    the end through the legacy id reads answers the same
    //    fallback (state 4 / gpu 0) while record ops answer 0 at
    //    the at-length index.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        TabRecordWords page1 = tab_of(DOC_PAGE, 1);
        TabRecordWords chrome_pre1 = tab_of(DOC_CHROME, 1);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_TAB_TRANSITION, DOC_PAGE, 2, 2, 0) == 1,
              "routed page tab 2 -> Frozen returns 1 (setup)");
        TabRecordWords page1_frozen = tab_of(DOC_PAGE, 1);
        check(page1_frozen.id == 2 && page1_frozen.state == 2 && page1_frozen.reason == 2 &&
              page1_frozen.pad1 == 0 && page1_frozen.gpu_bytes == 0,
              "page record 1 Frozen: state 2, reason 2, gpu zeroed");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) &&
              tab_eq(tab_of(DOC_CHROME, 1), chrome_pre1) &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "page freeze leaves page record 0 and chrome records/bytes pinned");
        check(hokka_doc_state_op(DOC_STATE_TAB_STATE, DOC_PAGE, 99, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_STATE_TAB_GPU, DOC_PAGE, 99, 0, 0) == 0 &&
              tab_of(DOC_PAGE, 99).id == 0 && tab_of(DOC_PAGE, 99).state == 0,
              "probe past end: id-read fallback 4/0 vs record ops 0 (op 44 distinguishes)");
        (void)page1;
    }

    // 4. Pure-read control: repeated reads move no field, tab
    //    count, node count, or accounted bytes in either engine.
    {
        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        TabRecordWords page1 = tab_of(DOC_PAGE, 1);
        TabRecordWords chrome0 = tab_of(DOC_CHROME, 0);
        TabRecordWords chrome1 = tab_of(DOC_CHROME, 1);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)tab_of(DOC_PAGE, 0);
        (void)tab_of(DOC_PAGE, 1);
        (void)tab_of(DOC_CHROME, 0);
        (void)tab_of(DOC_CHROME, 1);
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_PAGE, 1), page1) &&
              tab_eq(tab_of(DOC_CHROME, 0), chrome0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated tab-record reads never mutate fields, counts, nodes or bytes");
    }

    // 5. `dom_reset` (routed LIFE_RESET) never touches tabs: the
    //    closed document answers its records exactly (count, ids,
    //    states, reasons, gpu words all stand) while the other
    //    document pins exactly. Reloads re-mint continuing dense
    //    ids in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        TabRecordWords page1 = tab_of(DOC_PAGE, 1);
        TabRecordWords chrome0 = tab_of(DOC_CHROME, 0);
        TabRecordWords chrome1 = tab_of(DOC_CHROME, 1);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              page_nodes0 > 0,
              "page closed: node count 0 after reset (setup control)");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_PAGE, 1), page1) &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_PAGE, 0, 0, 0) == 2,
              "closed page still answers its tab records exactly (tabs outlive documents)");
        check(tab_eq(tab_of(DOC_CHROME, 0), chrome0) && tab_eq(tab_of(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "page reset leaves chrome tab records pinned and chrome open");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        TabRecordWords page_re0 = tab_of(DOC_PAGE, 0);
        check(tab_eq(page_re0, page0) &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_PAGE, 0, 0, 0) == 2,
              "reloaded page tab records stand unchanged");
        uint64_t page_tid3 = hokka_tab_register(512);
        TabRecordWords page2 = tab_of(DOC_PAGE, 2);
        check(page_tid3 == 3 && page2.id == 3 && page2.state == 0 && page2.reason == 0 &&
              page2.pad1 == 0 && page2.gpu_bytes == 512 &&
              tab_eq(tab_of(DOC_PAGE, 0), page0),
              "re-minted page tab continues dense ids (record 2 = id 3 Active/Front/512)");

        (void)hokka_doc_select(DOC_CHROME);
        TabRecordWords chrome_pre0 = tab_of(DOC_CHROME, 0);
        TabRecordWords chrome_pre1 = tab_of(DOC_CHROME, 1);
        uint64_t w2 = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w2 == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "chrome closed: node count 0 after reset (setup control)");
        check(tab_eq(tab_of(DOC_CHROME, 0), chrome_pre0) && tab_eq(tab_of(DOC_CHROME, 1), chrome_pre1) &&
              hokka_doc_state_op(DOC_STATE_TABS_LEN, DOC_CHROME, 0, 0, 0) == 2,
              "closed chrome still answers its tab records exactly");
        check(tab_eq(tab_of(DOC_PAGE, 0), page0) && tab_eq(tab_of(DOC_PAGE, 2), page2),
              "chrome reset leaves page tab records pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        uint64_t chrome_tid3 = hokka_tab_register(256);
        TabRecordWords chrome2 = tab_of(DOC_CHROME, 2);
        check(chrome_tid3 == 3 && chrome2.id == 3 && chrome2.state == 0 && chrome2.reason == 0 &&
              chrome2.pad1 == 0 && chrome2.gpu_bytes == 256 &&
              tab_eq(tab_of(DOC_PAGE, 0), page0),
              "re-minted chrome tab continues dense ids; page pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin: ops 12/13, text op 17 and the selection-bound
    //    `hokka_tab_state` / `hokka_tab_gpu_bytes` reads agree
    //    under their own selection; unknown doc_id answers 0 for
    //    all five record ops and an unknown op answers 0 from
    //    either document (op 999); out-of-range index answers 0;
    //    none of the refusals mutates anything (all records, both
    //    counts and both accounted bytes pinned across them).
    {
        (void)hokka_doc_select(DOC_PAGE);
        TabRecordWords page0 = tab_of(DOC_PAGE, 0);
        int64_t reason_len = -1;
        const uint8_t *reason_slice = hokka_doc_state_op_text(
            17, DOC_PAGE, 1, slice_of(""), &reason_len);
        check(hokka_doc_state_op(DOC_STATE_TAB_STATE, DOC_PAGE, 1, 0, 0) == page0.state &&
              hokka_doc_state_op(DOC_STATE_TAB_GPU, DOC_PAGE, 1, 0, 0) == page0.gpu_bytes &&
              hokka_tab_state(1) == (uint8_t)page0.state &&
              hokka_tab_gpu_bytes(1) == page0.gpu_bytes &&
              reason_slice != NULL && reason_len >= 0,
              "batch-16 tab id reads, text op 17 and legacy tab reads agree (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        TabRecordWords chrome0 = tab_of(DOC_CHROME, 0);
        check(hokka_tab_state(1) == (uint8_t)chrome0.state &&
              hokka_tab_gpu_bytes(1) == chrome0.gpu_bytes,
              "legacy chrome tab reads agree under chrome selection (pinned)");
        (void)hokka_doc_select(DOC_PAGE);

        TabRecordWords snap_page0 = tab_of(DOC_PAGE, 0);
        TabRecordWords snap_page1 = tab_of(DOC_PAGE, 1);
        TabRecordWords snap_page2 = tab_of(DOC_PAGE, 2);
        TabRecordWords snap_chrome0 = tab_of(DOC_CHROME, 0);
        TabRecordWords snap_chrome1 = tab_of(DOC_CHROME, 1);
        TabRecordWords snap_chrome2 = tab_of(DOC_CHROME, 2);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_TAB_ID, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_STATE_WORD, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_REASON, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_PAD1, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TAB_GPU_WORD, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 185-189 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0 &&
              tab_of(DOC_PAGE, 4242).id == 0 && tab_of(DOC_PAGE, 4242).state == 0 &&
              tab_of(DOC_PAGE, 4242).reason == 0 && tab_of(DOC_PAGE, 4242).pad1 == 0 &&
              tab_of(DOC_PAGE, 4242).gpu_bytes == 0,
              "unknown op and far-out-of-range index answer 0");
        check(tab_eq(tab_of(DOC_PAGE, 0), snap_page0) && tab_eq(tab_of(DOC_PAGE, 1), snap_page1) &&
              tab_eq(tab_of(DOC_PAGE, 2), snap_page2) && tab_eq(tab_of(DOC_CHROME, 0), snap_chrome0) &&
              tab_eq(tab_of(DOC_CHROME, 1), snap_chrome1) && tab_eq(tab_of(DOC_CHROME, 2), snap_chrome2) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index tab reads mutate no records, nodes or bytes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
