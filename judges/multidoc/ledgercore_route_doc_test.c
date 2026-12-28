// ============================================================================
// judges/multidoc/ledgercore_route_doc_test.c — the per-document ledger
//            CORE TOTAL and adopted-image COUNT resolve in the
//            named document (batch 90)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the ledger's two headline figures
//   still have no read on the batch-16 numeric multiplex. Batch 87
//   routed the four COMPONENTS of `engine_core_bytes`
//   (core/lifecycle.goose) as numeric ops 191-194 — but the core
//   TOTAL itself rides only the fused selection-bound op 19
//   (`ledger_total_bytes`: the selected engine's core bytes PLUS
//   the chrome document's core bytes PLUS tab GPU bytes — under
//   page selection it answers page+chrome fused, under chrome
//   selection chrome alone) and the pre-multiplex stage-3 export
//   `hokka_ledger_doc_bytes(doc_id)`, which is not on the multiplex
//   at all and answers 0 on a closed document (its `nodes.len == 0`
//   gate) while the raw components answer the reset residue
//   (0/0/88/0 — pinned by batch 87, deliberately not repaired). A
//   host composing page+chrome under one selection can sum four
//   routed components, but cannot ask the multiplex "what does
//   THIS document's core hold, counted exactly as the stage-3
//   export counts it — and what does it answer on a closed
//   document?" without leaving the multiplex for the legacy export
//   or re-deriving (and re-guessing the closed-document gate) from
//   four separate reads. The adopted-image figure has the mirror
//   gap: op 194 answers its BYTES (`adopted_image_bytes`: RGBA8 per
//   adopted pixel, img_id/nat_w/nat_h nonzero only) but no op
//   answers how many records are adopted — the count that
//   distinguishes "no image adopted yet" (0) from "adopted at zero
//   bytes" and that a host needs to audit its decode stamps
//   against the routed per-record words (ops 112-118). Both figures
//   are plain u64 sums, so they ride the batch-16 numeric document-
//   state multiplex as two new ops (no new export, no widening of
//   any pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 208 -> `engine_core_bytes` of the document
//                         `doc_id` names — 0 when no document root
//                         stands there (the stage-3 gate, mirrored
//                         exactly: `nodes.len == 0` answers 0, NOT
//                         the raw residue the components answer)
//       numeric op 209 -> the adopted-image COUNT of the document
//                         `doc_id` names (records with img_id != 0
//                         && nat_w != 0 && nat_h != 0 — the exact
//                         `adopted_image_bytes` gate)
//   Numeric ops 208/209 are the next free slots after numeric op
//   207 (pure standing semantic count, batch 89); numeric ops
//   0-207 keep their exact semantics (pinned here for ops
//   0/1/5/8/19/191-194 and the stage-3 `hokka_ledger_doc_bytes` /
//   selection-bound `hokka_ledger_total_bytes` exports). The reads
//   are PURE (never a format, build, restamp, or dirty stamp —
//   op 208 reads the standing lengths exactly as ops 191-194 do,
//   op 193 among them charging the standing `semantic.len`, never
//   an `ensure_semantic` build — the op-8 contrast, probe-verified
//   on the unbuilt shape). On a live document op 208 is exactly
//   ops 191+192+193+194 and exactly the stage-3 export; op 19 then
//   decomposes as op208(page) + op208(chrome) under page selection
//   (tab GPU bytes stand at 0 — no tab is registered here) and as
//   op208(chrome) alone under chrome selection (pinned). A closed
//   document answers 0 from op 208 (stage-3 gate) while op 19
//   still charges its 88-byte seeded-style residue plus the other
//   document (pinned, probe-verified) — the batch-87 idiom: the
//   gate is the stage-3 contract, mirrored, not repaired. Only an
//   explicit reload restamps fresh figures in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: style + script +
//   p + img — 14 nodes, one unadopted image record; chrome: p +
//   img — 10 nodes, one unadopted record; probe-verified in
//   raw/probe-batch90.c/.log), then requires, from EITHER
//   selection:
//   - fresh-load pin: on loads no consumer has built or adopted
//     into yet, op 208 answers the standing core total in BOTH
//     documents byte-equal to the op191+192+193+194 sum and to
//     the stage-3 export (page 1576 = 984+76+516+0, chrome 1273 =
//     712+45+516+0), op 209 answers 0 in both (one unadopted
//     record each, op 5 == 1), op 193 still charges the unbuilt
//     semantic length (516 — the pure reads build nothing, repeat
//     reads identical), and op 19 fuses exactly as pinned (page
//     2849 = 1576+1273, chrome 1273);
//   - selection independence: each document's own title (text
//     op 0) names only itself; ops 208/209 read identically from
//     either selection;
//   - build contrast: op 8 BUILDS the named document only (its
//     side effect restamps the standing lengths): page first
//     (op 208 page 1576 -> 1674, op 193 516 -> 612, op 209 still
//     0 — while chrome pins at 1273/516 unbuilt), mirror image
//     for chrome (1370/612) — op 208 moves only through the build,
//     never through its own read;
//   - adoption binding: the selection-bound
//     `hokka_image_set_meta` (fixture setup) adopts record 0 in
//     the SELECTED document only: page (10x40) moves op 209 page
//     0 -> 1 and op 208 page by exactly +1600 (1674 -> 3274, the
//     op-194 delta), chrome pinned; mirror image for chrome
//     (5x5: +100, 1370 -> 1470). An out-of-range stamp (idx 99)
//     moves nothing in either document. A zero-dimension restamp
//     (nat_w 0, still stamped under page selection) drops the
//     count back to 0 and the total by the same 1600 — the
//     `adopted_image_bytes` gate pinned from the count side —
//     and re-adopting restores both figures exactly;
//   - pure-read control: repeated op-208/op-209 reads (and a
//     far-arg read) move no component, count, node count, image
//     count, `out_buf` length (text op 50, pinned), or accounted
//     byte in either engine, and never build (op 193 pinned);
//   - reset pin: `dom_reset` (routed LIFE_RESET) closes the NAMED
//     document only: op 208 answers the stage-3 gated 0 there
//     (node count 0 distinguishes closed from live; the raw
//     components keep their batch-87 residue 0/0/88/0 and op 209
//     answers 0) while op 19 still charges the 88-byte residue
//     plus the other document (page closed: 1558 = 88 + 1470,
//     probe-verified — pinned, not repaired), the other document
//     pinning exactly; a reload restamps only that document
//     (fresh unbuilt figures again: 1576/516 with op 209 at 0).
//     Mirror image;
//   - legacy pin: numeric ops 0/1/5/19/191-194 and text op 0 stand
//     untouched; on two live documents op 19 decomposes per
//     selection (page: op208(page)+op208(chrome) = 2849; chrome:
//     op208(chrome) alone = 1273) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused
//     semantics under each selection (pinned); the stage-3
//     `hokka_ledger_doc_bytes` export still answers the same core
//     total per document (pinned in every leg above); unknown
//     doc_id / unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED (far-out-of-range args still
//     answer the standing figures); no `__hk_*` prim exposes
//     `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER]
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

// Batch-16/87 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 1 styles, 5 images, 8 semantic count (BUILDS),
// 19 ledger total (fused, selection-bound engine total),
// 191 dom, 192 text/css, 193 ir, 194 image (raw components).
#define DOC_NODE_COUNT    0u
#define DOC_STYLE_COUNT   1u
#define DOC_IMAGE_COUNT   5u
#define DOC_SEM_COUNT     8u
#define DOC_LEDGER_TOTAL  19u
#define DOC_LEDGER_DOM    191u
#define DOC_LEDGER_TEXT   192u
#define DOC_LEDGER_IR     193u
#define DOC_LEDGER_IMAGE  194u

// Batch-16 text ops pinned here (title binding + purity legs).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_OUT_BUF 50u

// Batch-90 core-total + adopted-count: 208 engine_core_bytes
// (stage-3 gated), 209 adopted-image count.
#define DOC_LEDGER_CORE     208u
#define DOC_LEDGER_ADOPTED  209u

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

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`.
static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// Disjoint fixtures (probe-verified; raw/probe-batch90.c): page
// carries a <style> and an inline script; chrome carries neither.
// Each carries one <img> record (img_id 0 until the adoption write
// in leg 4, so the adopted count stands at 0).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-ledgercore</title>"
    "<style>p{color:red}</style>"
    "<script>var x=1;</script></head><body>"
    "<p id=pageone>hi</p><img src=page.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-ledgercore</title></head><body>"
    "<p id=chromex>z</p><img src=chrome.png>"
    "</body></html>";

static const char kPageTitle[] = "page-ledgercore";
static const char kChromeTitle[] = "chrome-ledgercore";

// Probe-verified standing figures on these fixtures: fresh loads
// (no build, no adoption) — page 984/76/516/0 = 1576, chrome
// 712/45/516/0 = 1273; after op-8 builds both — page 1674, chrome
// 1370 (sem_text +2/+1, ir 516 -> 612 each).
#define PAGE_CORE_FRESH    1576ULL
#define CHROME_CORE_FRESH  1273ULL
#define PAGE_CORE_BUILT    1674ULL
#define CHROME_CORE_BUILT  1370ULL
#define PAGE_ADOPTED_DELTA   1600ULL  // 10*40*4
#define CHROME_ADOPTED_DELTA  100ULL  // 5*5*4

// The four routed component figures of `doc_id` in one call-site
// shape (indices 0..3 = dom/text/ir/image).
static void components(uint32_t doc_id, uint64_t out[4]) {
    out[0] = hokka_doc_state_op(DOC_LEDGER_DOM, doc_id, 0, 0, 0);
    out[1] = hokka_doc_state_op(DOC_LEDGER_TEXT, doc_id, 0, 0, 0);
    out[2] = hokka_doc_state_op(DOC_LEDGER_IR, doc_id, 0, 0, 0);
    out[3] = hokka_doc_state_op(DOC_LEDGER_IMAGE, doc_id, 0, 0, 0);
}

// True when op 208 on `doc_id` equals the four-component sum AND
// the stage-3 per-document core total (the live-document identity).
static int core_matches_sum_and_export(uint32_t doc_id) {
    uint64_t c[4];
    components(doc_id, c);
    uint64_t core = hokka_doc_state_op(DOC_LEDGER_CORE, doc_id, 0, 0, 0);
    return core == c[0] + c[1] + c[2] + c[3] &&
           core == hokka_ledger_doc_bytes(doc_id);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing pin: neither document has been built
    //    or adopted into yet (the loads' own parse/style/layout
    //    never call ensure_semantic; image records mint with
    //    img_id 0). Op 208 answers the standing core total in
    //    BOTH documents (page 1576, chrome 1273 — probe-verified),
    //    byte-equal to the four-component sum and to the stage-3
    //    export; op 209 answers 0 in both (one unadopted record
    //    each); op 193 still charges the unbuilt semantic length
    //    (516 — the pure reads build nothing); op 19 fuses exactly
    //    (page 2849 = 1576+1273, chrome 1273 alone).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml, 800.0f) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes == 14 && chrome_nodes == 10 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "both documents carry their nodes and one image record each (setup pins)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "op 208 answers the standing core totals (1576/1273, probe-verified)");
        check(core_matches_sum_and_export(DOC_PAGE) &&
              core_matches_sum_and_export(DOC_CHROME),
              "op 208 equals the component sum and the stage-3 export in both documents");
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 0,
              "op 209 answers 0 in both documents (records unadopted, image bytes 0)");
        check(hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 0, 0, 0) == 516 &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 516 &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "unbuilt shape pinned: ir charges 516 pre-build; op 19 fuses page+chrome / chrome alone");
        // Pure-read purity on the never-built shape: op 208/209
        // (and the component reads) build nothing — ir stays 516,
        // totals stay put.
        (void)hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 0, 0, 0) == 516 &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 516,
              "pure reads build nothing: both documents stay unbuilt at fresh figures");
    }

    // 2. Selection independence: each document's own title (text
    //    op 0) names only itself; ops 208/209 read identically
    //    from either selection.
    {
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "each document's title names only itself (slice binding, text op 0 pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0,
              "core totals and adopted counts identical from chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "core totals identical from page selection (selection-independent)");
    }

    // 3. Build contrast: op 8 BUILDS the named document only (its
    //    side effect restamps the standing lengths op 208 sums
    //    over). Page first: op 208 page 1576 -> 1674 (ir 612,
    //    text 78), op 209 page still 0 — while chrome pins at the
    //    fresh unbuilt 1273/516. Mirror image for chrome (1370).
    //    Op 208 itself never builds: its own repeated reads leave
    //    the unbuilt document's ir at 516.
    {
        uint64_t built_page = hokka_doc_state_op(DOC_SEM_COUNT, DOC_PAGE, 0, 0, 0);
        check(built_page == 3 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_BUILT &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 0, 0, 0) == 612 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              core_matches_sum_and_export(DOC_PAGE),
              "op 8 builds page (3 records): op 208 restamps to 1674, adopted count still 0");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 516,
              "page build leaves chrome standing unbuilt (1273, ir 516)");
        (void)hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 516,
              "repeated op 208 reads never build the other document (ir still 516)");

        uint64_t built_chrome = hokka_doc_state_op(DOC_SEM_COUNT, DOC_CHROME, 0, 0, 0);
        check(built_chrome == 3 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_BUILT &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 612 &&
              core_matches_sum_and_export(DOC_CHROME),
              "op 8 builds chrome (3 records): op 208 restamps to 1370");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_BUILT,
              "chrome build leaves page standing pinned (1674)");
    }

    // 4. Adoption binding: the selection-bound
    //    `hokka_image_set_meta` (fixture setup) adopts record 0 in
    //    the SELECTED document only. Page (10x40): op 209 page
    //    0 -> 1, op 208 page +1600 (the op-194 delta), chrome
    //    pinned. Mirror image for chrome (5x5: +100). An
    //    out-of-range stamp (idx 99) moves nothing. A
    //    zero-dimension restamp (nat_w 0) drops the count to 0
    //    and the total by the same 1600 — the adopted gate pinned
    //    from the count side — and re-adopting restores both.
    {
        (void)hokka_doc_select(DOC_PAGE);
        hokka_image_set_meta(0, 7, 10, 40, 0);
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == PAGE_ADOPTED_DELTA &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_BUILT + PAGE_ADOPTED_DELTA &&
              core_matches_sum_and_export(DOC_PAGE),
              "page adoption: adopted count 1, image bytes +1600, core total follows exactly");
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_BUILT,
              "page adoption leaves chrome pinned (count 0, core 1370)");

        (void)hokka_doc_select(DOC_CHROME);
        hokka_image_set_meta(0, 9, 5, 5, 0);
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) ==
                  CHROME_CORE_BUILT + CHROME_ADOPTED_DELTA &&
              core_matches_sum_and_export(DOC_CHROME),
              "chrome adoption: adopted count 1, core total 1470");
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_BUILT + PAGE_ADOPTED_DELTA,
              "chrome adoption leaves page pinned (count 1, core 3274)");

        (void)hokka_doc_select(DOC_PAGE);
        hokka_image_set_meta(99, 3, 2, 2, 0);
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_BUILT + PAGE_ADOPTED_DELTA &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) ==
                  CHROME_CORE_BUILT + CHROME_ADOPTED_DELTA,
              "out-of-range adoption stamp (idx 99) moves no count or total in either document");

        uint64_t page_core_adopted =
            hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0);
        hokka_image_set_meta(0, 11, 0, 40, 0);
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) ==
                  page_core_adopted - PAGE_ADOPTED_DELTA,
              "zero-dimension restamp un-adopts: count 0, bytes 0, core total drops exactly 1600 (gate pinned)");
        hokka_image_set_meta(0, 7, 10, 40, 0);
        check(hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_BUILT + PAGE_ADOPTED_DELTA,
              "re-adopting restores page count and core total exactly (3274)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Pure-read control: repeated op-208/op-209 reads (and a
    //    far-arg read) move no component, count, node count, image
    //    count, out_buf length, or accounted byte in either
    //    engine, and never build or format.
    {
        uint64_t pc0[4], cc0[4];
        components(DOC_PAGE, pc0);
        components(DOC_CHROME, cc0);
        int64_t pout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        int64_t cout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0);
        uint64_t ptot0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 4242, 99, 777);
        uint64_t pc1[4], cc1[4];
        components(DOC_PAGE, pc1);
        components(DOC_CHROME, cc1);
        check(pc1[0] == pc0[0] && pc1[1] == pc0[1] && pc1[2] == pc0[2] && pc1[3] == pc0[3] &&
              cc1[0] == cc0[0] && cc1[1] == cc0[1] && cc1[2] == cc0[2] && cc1[3] == cc0[3] &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == pout0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0) == cout0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot0,
              "repeated core/adopted reads never mutate components, counts, out_buf lengths or bytes");
    }

    // 6. Reset pin: `dom_reset` (routed LIFE_RESET) closes the
    //    NAMED document only: op 208 answers the stage-3 gated 0
    //    there (raw components keep the batch-87 residue 0/0/88/0,
    //    op 209 answers 0, the stage-3 export answers 0) while
    //    op 19 still charges the 88-byte residue plus the other
    //    document (page closed: 88 + 1470 = 1558, probe-verified —
    //    pinned, not repaired); the other document pins exactly;
    //    a reload restamps only that document (fresh unbuilt
    //    figures again). Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        uint64_t pc[4];
        components(DOC_PAGE, pc);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              pc[0] == 0 && pc[1] == 0 && pc[2] == 88 && pc[3] == 0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == 1558,
              "page closed: op 208 gated to 0 (raw residue 0/0/88/0, op 19 still 1558 — stage-3 gate pinned)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) ==
                  CHROME_CORE_BUILT + CHROME_ADOPTED_DELTA &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1,
              "page reset leaves chrome pinned (core 1470, adopted 1)");
        check(legacy_load(kPageHtml, 800.0f) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_PAGE, 0, 0, 0) == 516 &&
              core_matches_sum_and_export(DOC_PAGE),
              "reloaded page restamps fresh unbuilt figures (1576, ir 516, adopted 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) ==
                  CHROME_CORE_BUILT + CHROME_ADOPTED_DELTA,
              "page reload leaves chrome pinned (1470)");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        uint64_t cc[4];
        components(DOC_CHROME, cc);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0 &&
              cc[0] == 0 && cc[1] == 0 && cc[2] == 88 && cc[3] == 0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "chrome closed: op 208 gated to 0 (raw residue 0/0/88/0 stands, stage-3 export 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH,
              "chrome reset leaves page pinned (1576)");
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IR, DOC_CHROME, 0, 0, 0) == 516 &&
              core_matches_sum_and_export(DOC_CHROME),
              "reloaded chrome restamps fresh unbuilt figures (1273, ir 516, adopted 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH,
              "chrome reload leaves page pinned (1576)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin + refusals: numeric ops 0/1/5/19/191-194 and
    //    text op 0 stand untouched; on two live (fresh-unbuilt)
    //    documents op 19 decomposes per selection (page:
    //    1576+1273 = 2849; chrome: 1273 alone) and the
    //    selection-bound `hokka_ledger_total_bytes` keeps exactly
    //    those fused semantics under each selection; unknown
    //    doc_id answers 0 for ops 208/209, an unknown op (999)
    //    answers 0 from either document, arg1/arg2/arg_bytes are
    //    IGNORED (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        check(hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0),
              "op 19 decomposition pinned on live documents (page fused 2849, chrome alone 1273)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_ledger_total_bytes() == PAGE_CORE_FRESH + CHROME_CORE_FRESH,
              "legacy hokka_ledger_total_bytes under page selection keeps fused semantics (2849, pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_ledger_total_bytes() == CHROME_CORE_FRESH,
              "legacy hokka_ledger_total_bytes under chrome selection keeps lone semantics (1273, pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "batch-16 pinned reads stand (counts, titles)");

        uint64_t ptot = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 208/209 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 4242u, 7u, 99ULL) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 4242u, 7u, 99ULL) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 4242u, 7u, 99ULL) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 4242u, 7u, 99ULL) == 0,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
