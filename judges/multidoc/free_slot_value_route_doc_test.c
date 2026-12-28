// ============================================================================
// judges/multidoc/free_slot_value_route_doc_test.c — the free-slot
//                              stack values resolve in the named
//                              document (batch 63)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the generational free-slot
//   STACK still has NO direct value read:
//       eng.free_slots  u32[>..]  (slot ids awaiting reuse, LIFO)
//   Batch 48 routed only the stack LENGTH (op 50), and batch 62
//   routed the slot RECORDS behind the ids (ops 168-170: gen /
//   dense / alive), so a host composing page+chrome under one
//   selection can count either document's free slots and inspect
//   any slot's record, yet never learn WHICH slot ids await reuse
//   in the named document, nor in which order `alloc_node` pops
//   them (the stack head is the next mint's slot). The values
//   ride the batch-16 numeric document-state multiplex as one new
//   op (no new export, no widening of any pinned op, no signature
//   change), keyed by the stack position in arg1 (the batch-16
//   op-28 / batch-53..62 precedent; position-keyed, never
//   handle-keyed — this multiplex does no handle->dense
//   resolution):
//       op 171 -> `free_slots[arg1]` (the slot id at that stack
//                 position; position 0 is the stack BOTTOM, the
//                 last position is the head `alloc_node` pops)
//   Op 171 is the next free slot after op 170 (batch 62);
//   ops 0-170 keep their exact semantics (pinned by the batch-14/
//   16-62 judges and re-pinned here for ops 0/47/50/168-170).
//   Handles bind the values independently: destroying a node
//   pushes its (bumped-gen, dead) slot id onto the named
//   document's stack (op 50 grows by 1 there only); a fresh mint
//   pops the stack head LIFO, reusing that slot at its bumped
//   generation. A second document's stack stays pinned
//   throughout. An out-of-range position answers 0 (on an empty
//   stack every position answers 0 — op 50 distinguishes that
//   from a live stack whose bottom slot id happens to be 0); an
//   unknown doc_id answers 0; an unknown op answers 0; the read
//   mutates neither engine (reading a stack word writes nothing
//   — in particular the read never pops, pushes, or mints).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
//   Lifecycle discipline (probe-verified, core/dom.goose):
//   `destroy_node` sets alive=false, dense=NONE_U32, gen+=1 and
//   PUSHES the slot id to `free_slots` (unless the gen would
//   wrap, when the slot is retired instead of freed);
//   `alloc_node` POPS the stack head (stamping dense + alive,
//   gen untouched) or mints a fresh slot when the stack is
//   empty; `compact_nodes` never touches `free_slots` (dead
//   slots keep their stack position through a compaction);
//   `dom_reset` clears `free_slots` outright (core/lifecycle.goose
//   tab discard clears it too), so a closed document answers 0
//   at every position (op 50 distinguishes that from a live
//   stack). A reload re-parses fresh slots in that document
//   only, with an empty stack. This judge pins that lifecycle
//   exactly rather than assuming a residue.
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn +
//   #marker; chrome: #chromebtn + #chromemarker), then requires,
//   from EITHER selection:
//   - op 171 names each document's free-slot stack: a freshly
//     parsed document's stack is empty (op 50 = 0, op 171 = 0 at
//     every probed position) while its slots stand alive
//     (batch-62 ops 168-170 agree);
//   - selection-independent pure read: repeated reads (and a
//     selection switch) move no stack word, stack length, slot
//     count, node count, or accounted bytes in either engine;
//   - destroying one node per document (handle-keyed
//     `hokka_dom_destroy`, routed by tag): the destroyed slot id
//     becomes the sole stack entry (op 171 at position 0), the
//     slot record reads gen+1 / NONE_U32 / 0, op 50 grows by 1
//     in that document only, and the other document's stack
//     pins exactly;
//   - LIFO order: destroying a second page node stacks its slot
//     at position 1 (the head), above the first destroy's slot
//     at position 0; every stacked id names a dead slot;
//   - reuse: fresh mints (legacy `hokka_dom_create_node` under
//     that document's selection) pop the stack head LIFO — the
//     new handle's slot id and generation word equal the popped
//     entry's slot record (bumped gen), the stack shrinks from
//     the head, and the surviving entries pin exactly; the
//     other document pins throughout;
//   - compaction (`hokka_compact` under page selection) leaves
//     the stack untouched: a dead slot planted before the
//     compaction keeps its position and pops on the next mint;
//   - `dom_reset` (routed LIFE_RESET) clears the stack in the
//     NAMED document only: op 50 answers 0 there and op 171
//     answers 0 at every probed position, while the other
//     document's stack pins exactly; a reload re-parses with an
//     empty stack there only;
//   - unknown doc_id / unknown op / out-of-range position answer
//     0 (op 171 + op 999) and mutate nothing;
//   - legacy pin: ops 0/47/50 and batch-62 ops 168-170 stand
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:0.5.2§5]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define GEN_MASK    2147483647u
#define NONE_U32    4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48/62 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 47 slots length, 50 free_slots length,
// 168 slot gen, 169 slot dense, 170 slot alive.
#define DOC_NODE_COUNT  0u
#define DOC_SLOTS_LEN   47u
#define DOC_FREE_LEN    50u
#define DOC_SLOT_GEN    168u
#define DOC_SLOT_DENSE  169u
#define DOC_SLOT_ALIVE  170u

// Batch-63 free-slot stack value (arg1 = stack position):
// 171 free_slots[arg1] slot id.
#define DOC_FREE_SLOT_AT 171u

// Node kind for the reuse mints: see hokka_dom_create_node callers
// (the batch-62 judge mints TEXT nodes the same way).
#define NODE_KIND_TEXT 1u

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

// The plain (tag-masked) generation word of a handle.
static uint32_t handle_gen_plain(uint64_t handle) {
    return (uint32_t)((handle >> 32) & GEN_MASK);
}

// Reads the free-slot stack entry at `position` in `doc_id`.
static uint64_t free_slot_at(uint32_t doc_id, uint32_t position) {
    return hokka_doc_state_op(DOC_FREE_SLOT_AT, doc_id, position, 0, 0);
}

// Reads one slot record field through the batch-62 ops.
static uint64_t slot_gen(uint32_t doc_id, uint32_t idx) {
    return hokka_doc_state_op(DOC_SLOT_GEN, doc_id, idx, 0, 0);
}
static uint64_t slot_dense(uint32_t doc_id, uint32_t idx) {
    return hokka_doc_state_op(DOC_SLOT_DENSE, doc_id, idx, 0, 0);
}
static uint64_t slot_alive(uint32_t doc_id, uint32_t idx) {
    return hokka_doc_state_op(DOC_SLOT_ALIVE, doc_id, idx, 0, 0);
}

// True when slot `idx` of `doc_id` reads exactly (gen, dense, alive).
static int slot_is(uint32_t doc_id, uint32_t idx, uint64_t gen,
                   uint64_t dense, uint64_t alive) {
    return slot_gen(doc_id, idx) == gen && slot_dense(doc_id, idx) == dense &&
           slot_alive(doc_id, idx) == alive;
}

// True when the slot record of `doc_id` at `idx` binds to `handle`:
// alive, gen equal to the handle's plain generation word, and the
// handle still resolves (`hokka_dom_is_alive` 1).
static int slot_binds(uint32_t doc_id, uint32_t idx, uint64_t handle) {
    if (idx != handle_slot(handle)) { return 0; }
    if (slot_alive(doc_id, idx) != 1) { return 0; }
    if (slot_gen(doc_id, idx) != handle_gen_plain(handle)) { return 0; }
    if (slot_dense(doc_id, idx) == NONE_U32) { return 0; }
    return hokka_dom_is_alive(handle) == 1;
}

// Disjoint fixtures: page carries #pagebtn + #marker; chrome the
// mirror shapes under distinct ids (the batch-54/62 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-free</title></head><body>"
    "<button id=pagebtn>PageFree</button><p id=marker>PageMarker</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-free</title></head><body>"
    "<button id=chromebtn>ChromeFree</button><p id=chromemarker>ChromeMarker</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0, chrome_marker = 0;
    uint64_t page_reused_first = 0, chrome_reused = 0;
    uint32_t page_btn_slot = 0, page_marker_slot = 0, chrome_btn_slot = 0;
    uint64_t page_btn_gen = 0, page_marker_gen = 0, chrome_btn_gen = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). A freshly parsed document's
    //    free-slot stack is empty: op 50 answers 0 and op 171
    //    answers 0 at every probed position, while the target
    //    slots stand alive (batch-62 records agree).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_btn != 0 && page_marker != 0, "page targets resolve (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        chrome_marker = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromemarker"), 0);
        check(chrome_btn != 0 && chrome_marker != 0, "chrome targets resolve (setup)");

        page_btn_slot = handle_slot(page_btn);
        page_marker_slot = handle_slot(page_marker);
        chrome_btn_slot = handle_slot(chrome_btn);
        page_btn_gen = slot_gen(DOC_PAGE, page_btn_slot);
        page_marker_gen = slot_gen(DOC_PAGE, page_marker_slot);
        chrome_btn_gen = slot_gen(DOC_CHROME, chrome_btn_slot);

        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              free_slot_at(DOC_PAGE, 0) == 0 && free_slot_at(DOC_PAGE, 3) == 0 &&
              free_slot_at(DOC_CHROME, 0) == 0 && free_slot_at(DOC_CHROME, 3) == 0,
              "freshly parsed stacks are empty (op 50 = 0, op 171 = 0)");
        check(slot_binds(DOC_PAGE, page_marker_slot, page_marker) &&
              slot_binds(DOC_PAGE, page_btn_slot, page_btn) &&
              slot_binds(DOC_CHROME, handle_slot(chrome_marker), chrome_marker) &&
              slot_binds(DOC_CHROME, chrome_btn_slot, chrome_btn),
              "target slots stand alive on a fresh parse (setup pin)");
    }

    // 2. Pure-read control + selection independence: repeated
    //    reads (and a selection switch) move no stack word, stack
    //    length, slot count, node count, or accounted bytes.
    {
        uint64_t p_len0 = hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_len0 = hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0);
        uint64_t p_slots0 = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_slots0 = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0);
        uint64_t p_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t c_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);

        (void)hokka_doc_select(DOC_CHROME);
        int same_from_chrome =
            free_slot_at(DOC_PAGE, 0) == 0 &&
            hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == p_len0 &&
            free_slot_at(DOC_CHROME, 0) == 0 &&
            hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == c_len0;
        (void)hokka_doc_select(DOC_PAGE);

        check(same_from_chrome, "stack reads identical from either selection");
        check(hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0) == p_slots0 &&
              hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0) == c_slots0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == p_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == c_bytes0,
              "repeated reads never mutate counts or bytes");
    }

    // 3. Destroy one node per document (handle-keyed routed
    //    destroy): the destroyed slot id becomes the sole stack
    //    entry in that document only; the slot record reads
    //    gen+1 / NONE_U32 / 0; the other document's (empty) stack
    //    and target slot pin exactly.
    {
        check(hokka_dom_destroy(page_btn) == 1, "page button destroys (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 1 &&
              free_slot_at(DOC_PAGE, 0) == page_btn_slot &&
              free_slot_at(DOC_PAGE, 1) == 0 &&
              slot_is(DOC_PAGE, page_btn_slot, page_btn_gen + 1, NONE_U32, 0),
              "page destroy stacks its slot at position 0 (gen+1, dead)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              free_slot_at(DOC_CHROME, 0) == 0 &&
              slot_binds(DOC_CHROME, chrome_btn_slot, chrome_btn),
              "page destroy leaves chrome stack empty and chrome button alive");

        check(hokka_dom_destroy(chrome_btn) == 1, "chrome button destroys (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1 &&
              free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              slot_is(DOC_CHROME, chrome_btn_slot, chrome_btn_gen + 1, NONE_U32, 0),
              "chrome destroy stacks its slot at position 0 (gen+1, dead)");
        check(free_slot_at(DOC_PAGE, 0) == page_btn_slot &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 1 &&
              slot_binds(DOC_PAGE, page_marker_slot, page_marker),
              "chrome destroy leaves page stack and marker pinned");
    }

    // 4. LIFO order: destroying the page marker pushes its slot
    //    as the new head (position 1), above the button slot
    //    (position 0); every stacked id names a dead slot; the
    //    chrome stack pins.
    {
        check(hokka_dom_destroy(page_marker) == 1, "page marker destroys (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 2 &&
              free_slot_at(DOC_PAGE, 0) == page_btn_slot &&
              free_slot_at(DOC_PAGE, 1) == page_marker_slot &&
              free_slot_at(DOC_PAGE, 2) == 0,
              "second page destroy stacks at the head (LIFO order)");
        check(slot_is(DOC_PAGE, page_btn_slot, page_btn_gen + 1, NONE_U32, 0) &&
              slot_is(DOC_PAGE, page_marker_slot, page_marker_gen + 1, NONE_U32, 0) &&
              free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1,
              "stacked ids name dead slots at bumped gens; chrome pins");
    }

    // 5. Reuse pops the head LIFO: the first page mint reuses the
    //    marker slot (bumped gen, live dense), the second pops
    //    the button slot; the stack empties from the head and
    //    the surviving bottom entry pins between the two pops.
    //    Chrome pins throughout, then its own mint pops its head.
    {
        uint64_t marker_bumped = page_marker_gen + 1;
        uint64_t btn_bumped = page_btn_gen + 1;

        (void)hokka_doc_select(DOC_PAGE);
        page_reused_first = hokka_dom_create_node(NODE_KIND_TEXT, slice_of(""),
                                                  slice_of("reuse-page"));
        check(page_reused_first != 0 &&
              handle_slot(page_reused_first) == page_marker_slot &&
              handle_gen_plain(page_reused_first) == marker_bumped,
              "first page mint pops the marker slot LIFO (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 1 &&
              free_slot_at(DOC_PAGE, 0) == page_btn_slot &&
              slot_alive(DOC_PAGE, page_marker_slot) == 1 &&
              slot_gen(DOC_PAGE, page_marker_slot) == marker_bumped &&
              slot_dense(DOC_PAGE, page_marker_slot) != NONE_U32 &&
              slot_binds(DOC_PAGE, page_marker_slot, page_reused_first),
              "reused marker slot stands live at bumped gen; bottom entry pins");
        check(free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1,
              "page reuse leaves chrome stack pinned");

        uint64_t page_reused_second = hokka_dom_create_node(
            NODE_KIND_TEXT, slice_of(""), slice_of("reuse-page-2"));
        check(page_reused_second != 0 &&
              handle_slot(page_reused_second) == page_btn_slot &&
              handle_gen_plain(page_reused_second) == btn_bumped &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              free_slot_at(DOC_PAGE, 0) == 0 &&
              slot_binds(DOC_PAGE, page_btn_slot, page_reused_second),
              "second page mint pops the button slot; page stack empty");

        (void)hokka_doc_select(DOC_CHROME);
        chrome_reused = hokka_dom_create_node(NODE_KIND_TEXT, slice_of(""),
                                              slice_of("reuse-chrome"));
        (void)hokka_doc_select(DOC_PAGE);
        check(chrome_reused != 0 &&
              handle_slot(chrome_reused) == chrome_btn_slot &&
              handle_gen_plain(chrome_reused) == chrome_btn_gen + 1 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              slot_binds(DOC_CHROME, chrome_btn_slot, chrome_reused),
              "chrome mint pops its head at the bumped gen");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              slot_binds(DOC_PAGE, page_btn_slot, page_reused_second),
              "chrome reuse leaves page stack pinned");
    }

    // 6. Compaction never touches the stack: plant a dead slot
    //    (destroy the reused page node), compact under page
    //    selection, and the entry keeps its position with the
    //    dead/bumped record; the next mint still pops it. The
    //    chrome records pin through the page compaction.
    {
        uint64_t marker_gen_now = slot_gen(DOC_PAGE, page_marker_slot);
        check(hokka_dom_destroy(page_reused_first) == 1,
              "reused page node destroys again (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 1 &&
              free_slot_at(DOC_PAGE, 0) == page_marker_slot &&
              slot_is(DOC_PAGE, page_marker_slot, marker_gen_now + 1, NONE_U32, 0),
              "second destroy re-stacks the marker slot (setup pin)");

        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_compact();
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 1 &&
              free_slot_at(DOC_PAGE, 0) == page_marker_slot &&
              slot_is(DOC_PAGE, page_marker_slot, marker_gen_now + 1, NONE_U32, 0),
              "page compact leaves the free stack untouched");
        check(slot_binds(DOC_CHROME, chrome_btn_slot, chrome_reused) &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "page compact leaves chrome stack and records pinned");

        uint64_t after_compact = hokka_dom_create_node(
            NODE_KIND_TEXT, slice_of(""), slice_of("after-compact"));
        check(after_compact != 0 &&
              handle_slot(after_compact) == page_marker_slot &&
              handle_gen_plain(after_compact) == marker_gen_now + 1 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0,
              "post-compact mint still pops the stacked slot");
    }

    // 7. Plant a chrome free entry (destroy the reused chrome
    //    node), then `dom_reset` (routed LIFE_RESET) clears the
    //    stack in the NAMED page document only: op 50 and the
    //    slot pool answer 0 there and op 171 answers 0 at every
    //    probed position, while the chrome stack and its dead
    //    slot record pin exactly; a reload re-parses with an
    //    empty stack there only.
    {
        uint64_t chrome_gen_now = slot_gen(DOC_CHROME, chrome_btn_slot);
        check(hokka_dom_destroy(chrome_reused) == 1,
              "reused chrome node destroys (setup)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1 &&
              free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              slot_is(DOC_CHROME, chrome_btn_slot, chrome_gen_now + 1, NONE_U32, 0),
              "chrome re-destroy stacks its slot again (setup pin)");

        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        int all_zero = 1;
        for (uint32_t pos = 0; pos < 4; pos++) {
            if (free_slot_at(DOC_PAGE, pos) != 0) { all_zero = 0; }
        }
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              all_zero,
              "page reset: free stack cleared (length 0, words 0)");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1 &&
              free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              slot_is(DOC_CHROME, chrome_btn_slot, chrome_gen_now + 1, NONE_U32, 0),
              "page reset leaves chrome stack and dead record pinned");

        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_marker != 0 &&
              slot_gen(DOC_PAGE, handle_slot(page_marker)) == 1 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              free_slot_at(DOC_PAGE, 0) == 0,
              "reloaded page re-parses with an empty stack, fresh gen-1 slots");
        check(free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == 1 &&
              slot_binds(DOC_CHROME, handle_slot(chrome_marker), chrome_marker),
              "page reload leaves chrome stack pinned");
    }

    // 8. Legacy pin: ops 0/47/50 and batch-62 ops 168-170 stand
    //    untouched. Unknown doc_id answers 0, an unknown op
    //    answers 0 from either document, and out-of-range /
    //    at-length positions answer 0; none mutates anything.
    //    (Chrome's stack stands at length 1, so its at-length
    //    position is a live-pool out-of-range read, not an
    //    empty-stack read.)
    {
        uint64_t c_len = hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0) >= 2 &&
              c_len == 1 &&
              slot_gen(DOC_PAGE, handle_slot(page_marker)) == 1 &&
              slot_alive(DOC_PAGE, handle_slot(page_marker)) == 1,
              "batch-16/48/62 pinned reads stand (nodes, slots, records)");

        uint64_t p_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t c_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(free_slot_at(DOC_UNKNOWN, 0) == 0 && free_slot_at(DOC_UNKNOWN, 3) == 0,
              "op 171 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(free_slot_at(DOC_PAGE, 999) == 0 &&
              free_slot_at(DOC_CHROME, (uint32_t)c_len) == 0 &&
              free_slot_at(DOC_CHROME, 999) == 0,
              "at-length and far positions answer 0 for op 171");
        check(free_slot_at(DOC_CHROME, 0) == chrome_btn_slot &&
              hokka_ledger_doc_bytes(DOC_PAGE) == p_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == c_bytes,
              "unknown-doc/op/position reads mutate no words or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
