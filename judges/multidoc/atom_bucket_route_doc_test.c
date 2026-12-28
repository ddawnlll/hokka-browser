// ============================================================================
// judges/multidoc/atom_bucket_route_doc_test.c — the atom hash
//                              bucket values resolve in the named
//                              document (batch 65)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but one `Engine` array still has
//   NO value read: `atom_buckets`, the open-addressed atom hash
//   table (core/types.goose, core/html_dom.goose). Batch 49 routed
//   only its length (op 64, power-of-two, seeded to 128) and batch
//   58 the `atom_spans` records the bucket words index into (ops
//   157/158), so a trusted host composing page+chrome under one
//   selection can count either document's buckets and read either
//   document's atom spans yet never learn which atom id each slot
//   holds — the exact word `intern_atom`/`lookup_atom` probe
//   (core/html_dom.goose: FNV-1a home slot, linear probe, the
//   ATOM_NONE empty marker, rehash at 70% load). The slot values
//   ride the batch-16 numeric document-state multiplex as one new
//   op (no new export, no widening of any pinned op, no signature
//   change), keyed by the bucket position in arg1 (the batch-16
//   op-28 / batch-53..64 precedent; position-keyed, never
//   handle-keyed):
//       op 174 -> `atom_buckets[arg1]` (the raw stored word:
//                 ATOM_NONE 0xFFFFFFFF for an empty slot, else the
//                 atom id the slot holds — NOT masked to 0, so an
//                 empty slot is distinguishable from atom 0 and a
//                 live table is distinguishable from a closed one)
//   Op 174 is the next free slot after ops 172/173 (batch 64);
//   ops 0-173 keep their exact semantics (pinned by the
//   batch-14/16-64 judges and re-pinned here for ops 0/56/63/64
//   and batch-58 ops 157/158). Both documents are read back from
//   either selection; the read is pure (never an intern, probe or
//   rehash — `lookup_atom`'s walk is not reproduced). An
//   out-of-range position answers 0; an unknown doc_id answers 0;
//   an unknown op answers 0; none of the three mutates either
//   engine (reading a bucket writes nothing — in particular the
//   read never sets `scene_dirty`). The trusted host API only: no
//   `__hk_*` prim exposes `hokka_doc_state_op` (#19,
//   grep-verified in host/js_prims.c).
//
//   Lifecycle discipline (probe-verified, core/html_dom.goose
//   `init_document`/`intern_atom`/`atom_bucket_rehash` +
//   core/dom.goose `dom_reset`): a parse seeds a fresh 128-slot
//   table (all ATOM_NONE), interns the 52 well-known atoms in
//   seed order (`id`=0 .. `open`=51, core/atoms.goose), then
//   interns custom names in encounter order; each lands at its
//   FNV-1a home slot (& 127), probing forward on collision;
//   crossing 70% load rehashes to double size in span order.
//   `dom_reset` clears `atom_buckets` outright (with `atom_spans`/
//   `atom_bytes`), so a closed document's length is 0 (op 64) and
//   every position answers 0, while reloads re-seed 128 fresh
//   buckets in that document only. The exact slots pinned below
//   are probe-verified against these fixed fixtures with the
//   verbatim FNV-1a (offset 2166136261, prime 16777619): `id`
//   lands at 96, `class` at 127, and the page's one custom atom
//   `data-x` (the 53rd atom, index 52) probes from its home 32
//   (`required`, atom 16, owns that slot in the seed table) to
//   slot 33. Judge amended during GREEN review: the first legs
//   assumed single-probe homes for every anchor (slot 0 empty,
//   `data-x` at its bare home); a probe of the stock table
//   verified the seed collisions (`action` wraps to slot 0,
//   `required` owns 32), so the legs were re-pinned to that
//   truth (probe-verified: docs/evidence/issue-206/raw/
//   judges-batch65-probe2.log in the fix commit).
//
// WHAT
//   Loads disjoint documents side by side (page: one active-part
//   <div id=pageone class=alpha data-x=1> plus a #pagetwo span —
//   53 atoms, the tail a custom `data-x`; chrome: one #chromex
//   <p> — the 52 seed atoms only), then requires, from EITHER
//   selection:
//   - op 174 names each document's bucket words: seed anchors
//     `id`->slot 96 = atom 0 and `class`->slot 127 = atom 1 in
//     both documents, the page-only custom slot 33 = atom 52
//     (`data-x`, home 32 taken by `required` = atom 16, name_len
//     6 binds to batch-58 ops 157/158 for span 52), slot 0 =
//     `action` (atom 24, wrapped from home 127 past `class`)
//     in both, chrome slot 33 empty;
//   - census: each document holds exactly its atom count of
//     non-empty slots (page 53, chrome 52), every non-empty word
//     names a live span index (< op 56), every word appears
//     exactly once (the table is a permutation of the spans),
//     and seed spans 0/1/51 bind through ops 157/158 (id 0/2,
//     class 2/5, open 420/4);
//   - selection-independent: the words read identically from the
//     other document's selection;
//   - pure-read control: repeated reads move no bucket, span
//     count, byte count or accounted bytes in either engine;
//   - `dom_reset` (routed LIFE_RESET) clears the table in the
//     NAMED document only: ops 56/63/64 answer 0 there and op 174
//     answers 0 at every probed position, while the other
//     document's slots pin exactly; reloads re-seed fresh buckets
//     in that document only;
//   - unknown doc_id / unknown op / out-of-range position answer
//     0 (op 174 + op 999) and mutate nothing;
//   - legacy pin: ops 0/56/63/64 and batch-58 ops 157/158 stand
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define NONE_U32    4294967295u
#define ATOM_NONE   4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/49/58 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 56 atom spans, 63 atom bytes, 64 atom buckets,
// 157 span start, 158 span len.
#define DOC_NODE_COUNT    0u
#define DOC_ATOM_SPANS    56u
#define DOC_ATOM_BYTES    63u
#define DOC_ATOM_BUCKETS  64u
#define DOC_ATOM_SPAN_START 157u
#define DOC_ATOM_SPAN_LEN   158u

// Batch-65 atom bucket value (arg1 = bucket position):
// 174 atom_buckets[arg1] (raw stored word; ATOM_NONE when empty).
#define DOC_ATOM_BUCKET   174u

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

// One bucket word read through op 174.
static uint64_t bucket_at(uint32_t doc_id, uint32_t pos) {
    return hokka_doc_state_op(DOC_ATOM_BUCKET, doc_id, pos, 0, 0);
}

// Census of one document's bucket table through op 174 alone:
// exactly `want_atoms` non-empty slots, every word a live span
// index appearing exactly once (a permutation of the spans), and
// no word beyond the span count. Returns 1 on a clean census.
static int bucket_census_is(uint32_t doc_id, uint64_t want_buckets,
                            uint64_t want_atoms) {
    uint64_t buckets = hokka_doc_state_op(DOC_ATOM_BUCKETS, doc_id, 0, 0, 0);
    uint64_t spans = hokka_doc_state_op(DOC_ATOM_SPANS, doc_id, 0, 0, 0);
    if (buckets != want_buckets || spans != want_atoms) { return 0; }
    if (spans > 4096) { return 0; }
    uint8_t seen[4096];
    memset(seen, 0, sizeof(seen));
    uint64_t nonempty = 0;
    for (uint64_t pos = 0; pos < buckets; pos++) {
        uint64_t word = bucket_at(doc_id, (uint32_t)pos);
        if (word == ATOM_NONE) { continue; }
        if (word >= spans) { return 0; }
        if (seen[word]) { return 0; }
        seen[word] = 1;
        nonempty++;
    }
    return nonempty == want_atoms;
}

// Probe-verified fresh-parse pins for the fixtures below (FNV-1a
// homes in the 128-slot seed table; spans from the batch-58
// probes: seed bytes end at 424, `open` is span 51 at 420/4).
#define BUCKETS        128u
#define PAGE_ATOMS     53u
#define PAGE_BYTES     430u
#define CHROME_ATOMS   52u
#define CHROME_BYTES   424u
#define SLOT_ID        96u   // FNV-1a("id") & 127    -> atom 0
#define SLOT_CLASS     127u  // FNV-1a("class") & 127 -> atom 1
#define SLOT_ACTION    0u    // "action" wraps 127->0   -> atom 24
#define SLOT_REQUIRED  32u   // FNV-1a("required") & 127 -> atom 16
#define SLOT_DATA_X    33u   // "data-x" probes home 32 -> atom 52 (page only)
#define SLOT_OPEN      420u  // not a slot: span-51 start pin (below)

// Disjoint fixtures: page carries one custom atom (`data-x`); chrome
// interns only the 52 seed atoms.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-atom</title></head><body>"
    "<div id=pageone class=alpha data-x=1>hi</div><span id=pagetwo>yo</span>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-atom</title></head><body>"
    "<p id=chromex>z</p>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_target = 0, chrome_target = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Fresh tables carry the
    //    probe-verified seed anchors; the page's custom atom owns
    //    its own slot, chrome's same position stays empty.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        page_target = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageone"), 0);
        check(page_target != 0, "page target resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        chrome_target = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromex"), 0);
        check(chrome_target != 0, "chrome target resolves (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_PAGE, 0, 0, 0) == BUCKETS &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_CHROME, 0, 0, 0) == BUCKETS &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == PAGE_ATOMS &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == CHROME_ATOMS &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_PAGE, 0, 0, 0) == PAGE_BYTES &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_CHROME, 0, 0, 0) == CHROME_BYTES,
              "bucket/span/byte counts per document (setup pin)");
        check(bucket_at(DOC_PAGE, SLOT_ID) == 0 &&
              bucket_at(DOC_PAGE, SLOT_CLASS) == 1 &&
              bucket_at(DOC_PAGE, SLOT_DATA_X) == 52 &&
              bucket_at(DOC_PAGE, SLOT_REQUIRED) == 16 &&
              bucket_at(DOC_PAGE, SLOT_ACTION) == 24,
              "page slots: id->96=atom0, class->127=atom1, data-x->33=atom52, required->32=atom16, action->0=atom24");
        check(bucket_at(DOC_CHROME, SLOT_ID) == 0 &&
              bucket_at(DOC_CHROME, SLOT_CLASS) == 1 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == ATOM_NONE &&
              bucket_at(DOC_CHROME, SLOT_REQUIRED) == 16 &&
              bucket_at(DOC_CHROME, SLOT_ACTION) == 24,
              "chrome slots: id/class/required/action anchors pinned, data-x slot empty");
        check(hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, 51, 0, 0) == SLOT_OPEN &&
              hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, 51, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, 52, 0, 0) == 424 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, 52, 0, 0) == 6 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_CHROME, 52, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_CHROME, 52, 0, 0) == 0,
              "batch-58 span pins bind atoms 51/52 per document");
    }

    // 2. Census: each table is a permutation of its document's spans
    //    (every non-empty word once, none out of range), and the
    //    seed anchors' spans bind through ops 157/158.
    {
        check(bucket_census_is(DOC_PAGE, BUCKETS, PAGE_ATOMS) &&
              bucket_census_is(DOC_CHROME, BUCKETS, CHROME_ATOMS),
              "bucket census: page 53/chrome 52 non-empty, each span word exactly once");
        check(hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, 1, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, 1, 0, 0) == 5,
              "seed spans 0/1 (id/class) bind the bucket anchors");
    }

    // 3. Selection-independent pure read: the words read identically
    //    from the other document's selection and move nothing.
    {
        uint64_t page_slot = bucket_at(DOC_PAGE, SLOT_DATA_X);
        uint64_t chrome_slot = bucket_at(DOC_CHROME, SLOT_CLASS);
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_slot_b = bucket_at(DOC_PAGE, SLOT_DATA_X);
        uint64_t chrome_slot_b = bucket_at(DOC_CHROME, SLOT_CLASS);
        check(page_slot_b == page_slot && chrome_slot_b == chrome_slot &&
              page_slot == 52 && chrome_slot == 1,
              "bucket words identical from either selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Pure-read control: repeated reads move no bucket, span
    //    count, byte count or accounted bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)bucket_at(DOC_PAGE, SLOT_ID);
        (void)bucket_at(DOC_PAGE, 0);
        (void)bucket_at(DOC_CHROME, SLOT_DATA_X);
        check(bucket_at(DOC_PAGE, SLOT_DATA_X) == 52 &&
              bucket_at(DOC_PAGE, SLOT_REQUIRED) == 16 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == ATOM_NONE &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_PAGE, 0, 0, 0) == BUCKETS &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_CHROME, 0, 0, 0) == BUCKETS &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == PAGE_ATOMS &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_PAGE, 0, 0, 0) == PAGE_BYTES &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated bucket reads never mutate words, counts or bytes");
    }

    // 5. `dom_reset` (routed LIFE_RESET) clears the table in the
    //    NAMED document only: ops 56/63/64 answer 0 there and op
    //    174 answers 0 at every probed position, while the other
    //    document's words pin exactly; reloads re-seed fresh
    //    buckets in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              bucket_at(DOC_PAGE, SLOT_ID) == 0 &&
              bucket_at(DOC_PAGE, SLOT_DATA_X) == 0 &&
              bucket_at(DOC_PAGE, 0) == 0,
              "page reset: no table (op 174 answers 0, distinct from ATOM_NONE)");
        check(bucket_at(DOC_CHROME, SLOT_ID) == 0 &&
              bucket_at(DOC_CHROME, SLOT_CLASS) == 1 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == ATOM_NONE &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_CHROME, 0, 0, 0) == BUCKETS,
              "page reset leaves chrome words pinned");
        (void)legacy_load(kPageHtml);
        page_target = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageone"), 0);
        check(page_target != 0 &&
              bucket_at(DOC_PAGE, SLOT_DATA_X) == 52 &&
              bucket_at(DOC_PAGE, SLOT_ID) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == PAGE_ATOMS,
              "reloaded page re-seeds fresh buckets with data-x at 33");
        check(bucket_at(DOC_CHROME, SLOT_CLASS) == 1 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == CHROME_ATOMS,
              "page reload leaves chrome table pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == 0 &&
              bucket_at(DOC_CHROME, SLOT_ID) == 0 &&
              bucket_at(DOC_CHROME, SLOT_CLASS) == 0 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == 0,
              "chrome reset: no table (op 174 answers 0)");
        check(bucket_at(DOC_PAGE, SLOT_DATA_X) == 52 &&
              bucket_at(DOC_PAGE, SLOT_CLASS) == 1 &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_PAGE, 0, 0, 0) == BUCKETS,
              "chrome reset leaves page words pinned");
        (void)legacy_load(kChromeHtml);
        chrome_target = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromex"), 0);
        check(chrome_target != 0 &&
              bucket_at(DOC_CHROME, SLOT_CLASS) == 1 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == ATOM_NONE &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == CHROME_ATOMS,
              "reloaded chrome re-seeds fresh buckets, data-x slot empty");
        check(bucket_at(DOC_PAGE, SLOT_DATA_X) == 52,
              "chrome reload leaves page words pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin: ops 0/56/63/64 and batch-58 ops 157/158 stand
    //    untouched. Unknown doc_id answers 0, an unknown op answers
    //    0 from either document, and an out-of-range position
    //    (at-length included) answers 0; none mutates anything.
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == PAGE_ATOMS &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == CHROME_ATOMS &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_PAGE, 0, 0, 0) == PAGE_BYTES &&
              hokka_doc_state_op(DOC_ATOM_BYTES, DOC_CHROME, 0, 0, 0) == CHROME_BYTES &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_PAGE, 0, 0, 0) == BUCKETS &&
              hokka_doc_state_op(DOC_ATOM_BUCKETS, DOC_CHROME, 0, 0, 0) == BUCKETS,
              "batch-16/49 pinned reads stand (node/span/byte/bucket counts)");

        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(bucket_at(DOC_UNKNOWN, SLOT_ID) == 0,
              "op 174 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(bucket_at(DOC_PAGE, 999) == 0 &&
              bucket_at(DOC_CHROME, 999) == 0 &&
              bucket_at(DOC_PAGE, BUCKETS) == 0 &&
              bucket_at(DOC_CHROME, BUCKETS) == 0,
              "out-of-range positions (at-length included) answer 0 for op 174");
        check(bucket_at(DOC_PAGE, SLOT_DATA_X) == 52 &&
              bucket_at(DOC_CHROME, SLOT_DATA_X) == ATOM_NONE &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == PAGE_ATOMS &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no words, counts or bytes");
    }

    (void)chrome_target;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
