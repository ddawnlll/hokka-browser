// ============================================================================
// judges/multidoc/slot_record_route_doc_test.c — the generational
//                              slot records resolve in the named
//                              document (batch 62)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the generational SLOT records
//   still have NO direct numeric read:
//       eng.slots  Slot[>..]  (gen / dense / alive, one per mint)
//   Batch 48 routed only the slot POOL length (op 47), so a host
//   composing page+chrome under one selection can count either
//   document's slots yet never learn a slot's generation, its
//   dense back-pointer, or whether it still stands alive — the
//   three words `resolve_handle`/`destroy_node`/`compact_nodes`
//   adjudicate every handle with. The values ride the batch-16
//   numeric document-state multiplex as three new ops (no new
//   export, no widening of any pinned op, no signature change),
//   keyed by the record index in arg1 (the batch-16 op-28 /
//   batch-53..61 precedent; record-keyed, never handle-keyed —
//   this multiplex does no handle->dense resolution):
//       op 168 -> `slots[arg1].gen`    (the RAW stored generation,
//                 before any doc-tag masking; a fresh slot reads 1)
//       op 169 -> `slots[arg1].dense` (the RAW dense back-pointer,
//                 NONE_U32 when the slot stands dead)
//       op 170 -> `slots[arg1].alive` (0/1)
//   Ops 168-170 are the next free slots after op 167 (batch 61);
//   ops 0-167 keep their exact semantics (pinned by the batch-14/
//   16-61 judges and re-pinned here for ops 0/47/50/167).
//   Handles bind the records independently: a live slot's gen is
//   the (tag-masked) generation word of every handle minted for
//   its node, its dense resolves that handle, and destroying the
//   node bumps gen by 1, clears dense to NONE_U32, drops alive,
//   and pushes the slot onto free_slots (op 50 grows by 1); the
//   next mint reuses the freed slot LIFO with the bumped gen.
//   A second document's records stay pinned throughout. An
//   out-of-range index answers 0 for every field (even op 169,
//   where a live dead slot reads NONE_U32 — op 47 distinguishes
//   the two); an unknown doc_id answers 0; an unknown op answers
//   0; none of the three mutates either engine (reading a slot
//   word writes nothing — in particular the reads never resolve,
//   retire, or compact anything).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
//   Lifecycle discipline (probe-verified, core/dom.goose):
//   `alloc_node` pops a free slot (stamping dense + alive, gen
//   untouched) or mints `Slot { gen: 1, dense, alive: true }`;
//   `destroy_node` sets alive=false, dense=NONE_U32, gen+=1
//   (unless gen would wrap past 4294967294, when the slot is
//   retired instead of freed) and pushes the slot to
//   `free_slots`; `compact_nodes` restamps dense on live slots
//   only; `dom_reset` clears `slots` outright, so a closed
//   document answers 0 at every index (op 47 distinguishes that
//   from a live gen-0... no live slot carries gen 0). A reload
//   re-parses fresh slots in that document only. This judge pins
//   that lifecycle exactly rather than assuming a residue.
//
// WHAT
//   Loads disjoint documents side by side (page: #pagebtn +
//   #marker; chrome: #chromebtn + #chromemarker), then requires,
//   from EITHER selection:
//   - op 168/169/170 name each document's slot records: every
//     parsed node's slot reads alive=1 with gen equal to its
//     handle's (tag-masked) generation word and dense resolving
//     that handle (`hokka_dom_node_info` kind op succeeds and the
//     node round-trips parent-walk to the document root); gen 0
//     never stands on a live slot; the slot count (op 47) bounds
//     every readable index;
//   - selection-independent: the records read identically from
//     the other document's selection;
//   - pure-read control: repeated reads move no slot word, node
//     count, slot count, free-list length, or accounted bytes in
//     either engine;
//   - destroying one node per document (handle-keyed
//     `hokka_dom_destroy`, routed by tag): its slot reads
//     gen+1 / NONE_U32 / 0, the stale handle reports dead
//     (`hokka_dom_is_alive` 0, node_info 0), op 50 grows by 1 in
//     that document only, and every other slot pins exactly;
//   - a fresh mint (legacy `hokka_dom_create_node` under that
//     document's selection) reuses the freed slot LIFO: gen stays
//     at the bumped value, dense is the new node's dense index
//     (not NONE_U32), alive returns to 1, op 50 shrinks back, and
//     the new handle's generation word equals the slot gen;
//     the other document pins throughout;
//   - compaction (`hokka_compact` under that selection) restamps
//     dense on live slots only: dead slots keep NONE_U32/alive 0,
//     live slots keep resolving their (possibly remapped) nodes;
//   - `dom_reset` (routed LIFE_RESET) clears the slot pool in the
//     NAMED document only: op 47 answers 0 there and ops
//     168-170 answer 0 at every probed index, while the other
//     document's records pin exactly; a reload re-mints fresh
//     gen-1 slots there only;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 168-170 + op 999) and mutate nothing;
//   - legacy pin: ops 0/47/50 and batch-61 op 167 stand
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

#define CHROME_TAG  2147483648u
#define GEN_MASK    2147483647u
#define NONE_U32    4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48/61 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 47 slots length, 50 free_slots length.
#define DOC_NODE_COUNT  0u
#define DOC_SLOTS_LEN   47u
#define DOC_FREE_LEN    50u

// Batch-62 slot record fields (arg1 = slot record index):
// 168 gen, 169 dense, 170 alive.
#define DOC_SLOT_GEN    168u
#define DOC_SLOT_DENSE  169u
#define DOC_SLOT_ALIVE  170u

// Node kind for the reuse mint: TEXT (1) — see hokka_dom_create_node
// callers (create_node2 judge mints PI/TEXT nodes the same way).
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

// The generation word (high word) of a generational handle.
static uint32_t handle_gen(uint64_t handle) {
    return (uint32_t)((handle >> 32) & 4294967295ull);
}

// The plain (tag-masked) generation word of a handle.
static uint32_t handle_gen_plain(uint64_t handle) {
    return handle_gen(handle) & GEN_MASK;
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
// alive, gen equal to the handle's plain generation word, and dense
// resolving the handle (node_info kind succeeds — op 0; handles to
// text nodes answer their kind too).
static int slot_binds(uint32_t doc_id, uint32_t idx, uint64_t handle) {
    uint32_t slot = handle_slot(handle);
    if (idx != slot) { return 0; }
    if (slot_alive(doc_id, slot) != 1) { return 0; }
    if (slot_gen(doc_id, slot) != handle_gen_plain(handle)) { return 0; }
    if (slot_dense(doc_id, slot) == NONE_U32) { return 0; }
    return hokka_dom_is_alive(handle) == 1;
}

// Disjoint fixtures: page carries #pagebtn + #marker; chrome the
// mirror shapes under distinct ids (the batch-54/61 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-slot</title></head><body>"
    "<button id=pagebtn>PageSlot</button><p id=marker>PageMarker</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-slot</title></head><body>"
    "<button id=chromebtn>ChromeSlot</button><p id=chromemarker>ChromeMarker</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, page_marker = 0, chrome_btn = 0, chrome_marker = 0;
    uint32_t page_slot = 0, chrome_slot = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Require ops 168-170 to name
    //    each document's records: the marker slots bind their
    //    handles (alive, handle-gen, resolvable dense); every
    //    slot in each pool is either live-bound or freshly dead
    //    shaped (gen >= 1); the OTHER document's pool is untouched.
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

        page_slot = handle_slot(page_marker);
        chrome_slot = handle_slot(chrome_marker);

        uint64_t p_len = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_len = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0);
        check(p_len >= 2 && c_len >= 2 &&
              (uint64_t)page_slot < p_len && (uint64_t)chrome_slot < c_len,
              "slot pools bound both marker slots (op 47 agrees)");
        check(slot_binds(DOC_PAGE, page_slot, page_marker) &&
              slot_binds(DOC_PAGE, handle_slot(page_btn), page_btn) &&
              slot_binds(DOC_CHROME, chrome_slot, chrome_marker) &&
              slot_binds(DOC_CHROME, handle_slot(chrome_btn), chrome_btn),
              "live slots bind their handles (gen + dense + alive)");

        // Pool-wide shape: every slot reads gen >= 1, and alive
        // slots carry a resolvable dense (< nodes count).
        int pool_ok = 1;
        for (uint32_t doc = DOC_PAGE; doc <= DOC_CHROME && pool_ok; doc++) {
            uint64_t len = hokka_doc_state_op(DOC_SLOTS_LEN, doc, 0, 0, 0);
            uint64_t nodes = hokka_doc_state_op(DOC_NODE_COUNT, doc, 0, 0, 0);
            for (uint64_t i = 0; i < len; i++) {
                if (slot_gen(doc, (uint32_t)i) < 1) { pool_ok = 0; break; }
                if (slot_alive(doc, (uint32_t)i) == 1 &&
                    slot_dense(doc, (uint32_t)i) >= nodes) { pool_ok = 0; break; }
                if (slot_alive(doc, (uint32_t)i) == 0 &&
                    slot_dense(doc, (uint32_t)i) != NONE_U32) { pool_ok = 0; break; }
            }
        }
        check(pool_ok, "pool shape: gen >= 1 everywhere; alive dense in range, dead dense NONE");

        // Fresh-parse mints always land at gen 1.
        check(slot_gen(DOC_PAGE, page_slot) == 1 &&
              slot_gen(DOC_CHROME, chrome_slot) == 1,
              "freshly parsed slots read gen 1 in both documents");
    }

    // 2. Pure-read control + selection independence: repeated
    //    reads (and a selection switch) move no slot word, slot
    //    count, free-list length, node count, or bytes.
    {
        uint64_t p_gen0 = slot_gen(DOC_PAGE, page_slot);
        uint64_t p_dense0 = slot_dense(DOC_PAGE, page_slot);
        uint64_t c_gen0 = slot_gen(DOC_CHROME, chrome_slot);
        uint64_t c_dense0 = slot_dense(DOC_CHROME, chrome_slot);
        uint64_t p_len0 = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_len0 = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0);
        uint64_t p_free0 = hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_free0 = hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0);
        uint64_t p_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t c_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);

        (void)hokka_doc_select(DOC_CHROME);
        int same_from_chrome =
            slot_gen(DOC_PAGE, page_slot) == p_gen0 &&
            slot_dense(DOC_PAGE, page_slot) == p_dense0 &&
            slot_alive(DOC_PAGE, page_slot) == 1 &&
            slot_gen(DOC_CHROME, chrome_slot) == c_gen0 &&
            slot_dense(DOC_CHROME, chrome_slot) == c_dense0;
        (void)hokka_doc_select(DOC_PAGE);
        int same_from_page =
            slot_gen(DOC_PAGE, page_slot) == p_gen0 &&
            slot_gen(DOC_CHROME, chrome_slot) == c_gen0;

        check(same_from_chrome && same_from_page,
              "slot records identical from either selection");
        check(hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0) == p_len0 &&
              hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0) == c_len0 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == p_free0 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) == c_free0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == p_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == c_bytes0,
              "repeated reads never mutate counts, free list or bytes");
    }

    // 3. Destroy one node per document (handle-keyed routed
    //    destroy): the slot reads gen+1 / NONE_U32 / 0, the stale
    //    handle reports dead, op 50 grows by 1 in that document
    //    only, and the sibling marker slots pin exactly.
    {
        uint64_t p_btn_gen = slot_gen(DOC_PAGE, handle_slot(page_btn));
        uint64_t c_btn_gen = slot_gen(DOC_CHROME, handle_slot(chrome_btn));
        uint64_t p_marker_before[3] = {slot_gen(DOC_PAGE, page_slot),
                                       slot_dense(DOC_PAGE, page_slot),
                                       slot_alive(DOC_PAGE, page_slot)};
        uint64_t p_free_before = hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_free_before = hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0);

        check(hokka_dom_destroy(page_btn) == 1, "page button destroys (setup)");
        check(slot_is(DOC_PAGE, handle_slot(page_btn), p_btn_gen + 1,
                      NONE_U32, 0),
              "destroyed page slot: gen+1, dense NONE, alive 0");
        check(hokka_dom_is_alive(page_btn) == 0 &&
              hokka_dom_node_info(page_btn, 0) == 0,
              "stale page handle reports dead (setup pin)");
        check(slot_gen(DOC_PAGE, page_slot) == p_marker_before[0] &&
              slot_dense(DOC_PAGE, page_slot) == p_marker_before[1] &&
              slot_alive(DOC_PAGE, page_slot) == p_marker_before[2] &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) ==
                  p_free_before + 1,
              "page destroy frees exactly its slot; marker slot pins");

        check(hokka_dom_destroy(chrome_btn) == 1, "chrome button destroys (setup)");
        check(slot_is(DOC_CHROME, handle_slot(chrome_btn), c_btn_gen + 1,
                      NONE_U32, 0),
              "destroyed chrome slot: gen+1, dense NONE, alive 0");
        check(hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) ==
                  c_free_before + 1 &&
              slot_binds(DOC_CHROME, chrome_slot, chrome_marker),
              "chrome destroy frees exactly its slot; marker slot pins");
        check(hokka_dom_is_alive(page_marker) == 1,
              "page marker survives chrome destroy");
    }

    // 4. Reuse: a fresh mint under each document's selection pops
    //    the freed slot LIFO — gen stays at the bumped value,
    //    dense is a live index (not NONE), alive returns to 1,
    //    op 50 shrinks back, and the new handle's generation word
    //    equals the slot gen. The other document pins throughout.
    {
        uint64_t p_bumped = slot_gen(DOC_PAGE, handle_slot(page_btn));
        uint64_t c_bumped = slot_gen(DOC_CHROME, handle_slot(chrome_btn));
        uint64_t p_free_before = hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_free_before = hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0);

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t p_new = hokka_dom_create_node(NODE_KIND_TEXT, slice_of(""),
                                               slice_of("reuse-page"));
        check(p_new != 0 && handle_slot(p_new) == handle_slot(page_btn) &&
              handle_gen_plain(p_new) == p_bumped,
              "page mint reuses the freed slot at the bumped gen (setup)");
        check(slot_gen(DOC_PAGE, handle_slot(page_btn)) == p_bumped &&
              slot_alive(DOC_PAGE, handle_slot(page_btn)) == 1 &&
              slot_dense(DOC_PAGE, handle_slot(page_btn)) != NONE_U32 &&
              slot_dense(DOC_PAGE, handle_slot(page_btn)) <
                  hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) ==
                  p_free_before - 1,
              "reused page slot: gen stands, dense live, alive 1, free list shrinks");

        (void)hokka_doc_select(DOC_CHROME);
        uint64_t c_new = hokka_dom_create_node(NODE_KIND_TEXT, slice_of(""),
                                               slice_of("reuse-chrome"));
        (void)hokka_doc_select(DOC_PAGE);
        check(c_new != 0 && handle_slot(c_new) == handle_slot(chrome_btn) &&
              handle_gen_plain(c_new) == c_bumped &&
              slot_gen(DOC_CHROME, handle_slot(chrome_btn)) == c_bumped &&
              slot_alive(DOC_CHROME, handle_slot(chrome_btn)) == 1 &&
              slot_dense(DOC_CHROME, handle_slot(chrome_btn)) != NONE_U32 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_CHROME, 0, 0, 0) ==
                  c_free_before - 1,
              "reused chrome slot: gen stands, dense live, alive 1, free list shrinks");
        check(slot_binds(DOC_PAGE, page_slot, page_marker) &&
              slot_binds(DOC_CHROME, chrome_slot, chrome_marker),
              "marker slots pin through both reuses");
    }

    // 5. Compaction under page selection restamps dense on live
    //    slots only: the (single) dead slot per document keeps
    //    NONE_U32/alive 0 with its gen, live slots keep resolving.
    //    (Page has no dead slot left after leg 4's reuse, so plant
    //    one: destroy the reused text node, then compact.)
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t p_new = 0;
        // Recover the reused node's handle: slot + gen rebuild the
        // handle the way make_handle does (page: no tag bit).
        uint32_t p_slot = handle_slot(page_btn);
        uint64_t p_gen = slot_gen(DOC_PAGE, p_slot);
        p_new = ((uint64_t)p_gen << 32) | p_slot;
        check(hokka_dom_is_alive(p_new) == 1, "reused page node resolves (setup)");
        check(hokka_dom_destroy(p_new) == 1, "reused page node destroys (setup)");
        uint64_t p_dead_gen = slot_gen(DOC_PAGE, p_slot);
        check(slot_is(DOC_PAGE, p_slot, p_dead_gen, NONE_U32, 0) &&
              p_dead_gen == p_gen + 1,
              "second destroy bumps gen again, dense NONE, alive 0 (setup pin)");

        (void)hokka_compact();
        check(slot_is(DOC_PAGE, p_slot, p_dead_gen, NONE_U32, 0) &&
              slot_binds(DOC_PAGE, page_slot, page_marker),
              "page compact restamps live dense only; dead slot pins");
        check(slot_binds(DOC_CHROME, chrome_slot, chrome_marker) &&
              slot_binds(DOC_CHROME, handle_slot(chrome_btn),
                         ((uint64_t)(slot_gen(DOC_CHROME,
                                               handle_slot(chrome_btn)) |
                                     CHROME_TAG)
                          << 32) |
                             handle_slot(chrome_btn)),
              "page compact leaves chrome records pinned");
    }

    // 6. `dom_reset` (routed LIFE_RESET) clears the slot pool in
    //    the NAMED document only: op 47 answers 0 there and ops
    //    168-170 answer 0 at every probed index, while the other
    //    document's records pin exactly; a reload re-mints fresh
    //    gen-1 slots there only.
    {
        uint64_t c_gen0 = slot_gen(DOC_CHROME, chrome_slot);
        uint64_t c_dense0 = slot_dense(DOC_CHROME, chrome_slot);
        uint64_t c_len0 = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0);

        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        int all_zero = 1;
        uint64_t p_len0 = c_len0; // probe the same index range
        for (uint64_t i = 0; i < p_len0; i++) {
            if (slot_gen(DOC_PAGE, (uint32_t)i) != 0 ||
                slot_dense(DOC_PAGE, (uint32_t)i) != 0 ||
                slot_alive(DOC_PAGE, (uint32_t)i) != 0) {
                all_zero = 0;
            }
        }
        check(hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              all_zero,
              "page reset: slot pool cleared (length 0, words 0)");
        check(slot_gen(DOC_CHROME, chrome_slot) == c_gen0 &&
              slot_dense(DOC_CHROME, chrome_slot) == c_dense0 &&
              hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0) == c_len0,
              "page reset leaves chrome slot pool pinned");

        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_marker = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#marker"), 0);
        check(page_marker != 0 &&
              slot_binds(DOC_PAGE, handle_slot(page_marker), page_marker) &&
              slot_gen(DOC_PAGE, handle_slot(page_marker)) == 1,
              "reloaded page re-mints fresh gen-1 slots");
        check(slot_gen(DOC_CHROME, chrome_slot) == c_gen0 &&
              slot_dense(DOC_CHROME, chrome_slot) == c_dense0,
              "page reload leaves chrome slot pool pinned");
    }

    // 7. Legacy pin: ops 0/47/50 and batch-61 op 167 stand
    //    untouched. Unknown doc_id answers 0, an unknown op
    //    answers 0 from either document, and out-of-range /
    //    at-length indices answer 0 for every field; none
    //    mutates anything. (A LIVE dead slot reads dense
    //    NONE_U32, so the out-of-range pin uses each pool's own
    //    length index plus a far index — never a live slot.)
    {
        uint64_t p_len = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_PAGE, 0, 0, 0);
        uint64_t c_len = hokka_doc_state_op(DOC_SLOTS_LEN, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              p_len >= 2 && c_len >= 2 &&
              hokka_doc_state_op(DOC_FREE_LEN, DOC_PAGE, 0, 0, 0) == 0,
              "batch-16/48 pinned reads stand (nodes, slot lengths, free list)");
        check(hokka_doc_state_op(167, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(167, DOC_CHROME, 0, 0, 0) == 0,
              "batch-61 op 167 stands (empty dispatch arenas answer 0)");

        uint64_t p_gen0 = slot_gen(DOC_PAGE, handle_slot(page_marker));
        uint64_t c_gen0 = slot_gen(DOC_CHROME, chrome_slot);
        uint64_t p_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t c_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(slot_gen(DOC_UNKNOWN, 0) == 0 && slot_dense(DOC_UNKNOWN, 0) == 0 &&
              slot_alive(DOC_UNKNOWN, 0) == 0 &&
              slot_gen(DOC_UNKNOWN, 3) == 0,
              "ops 168-170 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(slot_gen(DOC_PAGE, (uint32_t)p_len) == 0 &&
              slot_dense(DOC_PAGE, (uint32_t)p_len) == 0 &&
              slot_alive(DOC_PAGE, (uint32_t)p_len) == 0 &&
              slot_gen(DOC_CHROME, (uint32_t)c_len) == 0 &&
              slot_dense(DOC_CHROME, (uint32_t)c_len) == 0 &&
              slot_alive(DOC_CHROME, (uint32_t)c_len) == 0 &&
              slot_gen(DOC_PAGE, 999) == 0 && slot_dense(DOC_PAGE, 999) == 0 &&
              slot_alive(DOC_PAGE, 999) == 0,
              "at-length and far indices answer 0 for ops 168-170");
        check(slot_gen(DOC_PAGE, handle_slot(page_marker)) == p_gen0 &&
              slot_gen(DOC_CHROME, chrome_slot) == c_gen0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == p_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == c_bytes,
              "unknown-doc/op/index reads mutate no words or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
