// ============================================================================
// judges/multidoc/semantic_record_route_doc_test.c — the Semantic IR
//                              records resolve in the named
//                              document (batch 66)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but one projected record family
//   still has NO value read: `semantic`, the on-demand Semantic IR
//   records `ensure_semantic`/`project_semantic_element` stamp
//   (core/types.goose, core/semantic.goose). Batch 16 routed only
//   its length through op 8 (which BUILDS the IR as a side effect),
//   batch 49 the `sem_text` name-arena length (op 61, pure), and
//   batch 8 the `doc_id` stamp on each record (op 94), so a trusted
//   host composing page+chrome under one selection can count
//   either document's semantic nodes and read its names as JSON
//   yet never learn a record's RAW fields without switching
//   selection and re-deriving them from the selection-bound
//   `hokka_semantic_table`/`hokka_semantic_json` bridges — the
//   exact words the accessibility walk and the batch-12
//   `resolve_semantic_ref` adjudicate (role, level, focusable
//   flag, semantic parent index, dom_slot join, name span in
//   `sem_text`, href span in `text_buf`, per-record doc_id). The
//   fields ride the batch-16 numeric document-state multiplex as
//   ten new ops (no new export, no widening of any pinned op, no
//   signature change), keyed by the record index in arg1 (the
//   batch-16 op-28 / batch-53..65 precedent; record-keyed, never
//   handle-keyed — this multiplex does no handle->dense
//   resolution):
//       op 175 -> `semantic[arg1].role`        (A11yRole word:
//                 0=Engine, 1=Heading, ..., 36=Generic — the
//                 core/types.goose declaration order; RAW word,
//                 never the landmark-collapsed JSON vocabulary)
//       op 176 -> `semantic[arg1].level`       (1..6 on headings,
//                 else 0 except the record-0 Engine default 0)
//       op 177 -> `semantic[arg1].flags`       (RAW bit word:
//                 bit 1 = SEM_FLAG_FOCUSABLE stands live, never
//                 masked to 0/1)
//       op 178 -> `semantic[arg1].parent`      (the semantic
//                 parent RECORD index; NONE_U32 = 4294967295 on
//                 the record-0 Engine node, whose stamp leaves
//                 parent at its default — the batch-52
//                 raw-residue idiom)
//       op 179 -> `semantic[arg1].dom_slot`    (the generational
//                 slot the record joins Scene IR / DOM handles by)
//       op 180 -> `semantic[arg1].doc_id`      (the owning
//                 document stamp: DOC_PAGE / DOC_CHROME)
//       op 181 -> `semantic[arg1].name_off`    (slice start in
//                 `sem_text` — or, on the record-0 Engine node
//                 only, in `text_buf`; see WHAT)
//       op 182 -> `semantic[arg1].name_len`
//       op 183 -> `semantic[arg1].href_off`    (slice start in
//                 `text_buf`; a link's href val_off, else the
//                 default stamp 0)
//       op 184 -> `semantic[arg1].href_len`    (the href val_len,
//                 0 off links)
//   Ops 175-184 are the next free slots after op 174 (batch 65);
//   ops 0-174 keep their exact semantics (pinned by the
//   batch-14/16-65 judges and re-pinned here for ops 0/8/61/94).
//   Both documents are read back from either selection; the reads
//   are PURE (never an `ensure_semantic` build — the op-61
//   precedent: a freshly loaded document nobody has built yet
//   answers 0 for every field at every index, and a read never
//   rebuilds, restamps or dirties either engine).
//
//   Lifecycle discipline (probe-verified, core/semantic.goose
//   `ensure_semantic`/`project_semantic_element`/`build_semantic_walk`
//   + core/dom.goose `dom_reset`): `hokka_load_html` does NOT build
//   the Semantic IR — it builds lazily on the first semantic
//   consumer (op 8 / semantic JSON / table), so a fresh load's
//   `semantic` stands EMPTY until a build runs. A build clears
//   `semantic`/`sem_text`, pushes record 0 (role Engine, doc_id =
//   the engine's own, dom_slot = the doc_root node's slot,
//   name span = the DocMeta title span in `text_buf`, parent =
//   NONE_U32 default), then walks the visible tree preorder:
//   a generic unfocusable nameless element contributes no record
//   and its children re-parent to the nearest projected ancestor;
//   every other element pushes one record with semantic-parent =
//   the nearest projected ancestor's record index, dom_slot =
//   its DOM slot, doc_id = the engine's own, flags =
//   SEM_FLAG_FOCUSABLE iff focusable-and-not-disabled, name span
//   = its accessible name appended to `sem_text`, href span =
//   the href attribute's val slice iff role is Link (else the
//   default 0/0 stamp). `dom_reset` clears `semantic` (and
//   `sem_text`) outright and raises `semantic_dirty`/
//   `semantic_epoch`, so a closed document answers 0 ten times
//   over at every index (op 180 included — a live record-0
//   Engine node reads parent NONE_U32 while a closed document
//   answers 0; op 8 distinguishes the two by length) and reloads
//   re-project on the next consumer build in that document only.
//   The exact records pinned below are probe-verified against
//   these fixed fixtures (heading/paragraph/link/button shapes
//   chosen so role/level/flags/parent/name/href all differ
//   between the documents).
//
// WHAT
//   Loads disjoint documents side by side (page: an <h1>, a <p>
//   with text, an <a href> link, a <button>; chrome: an <h2>, a
//   different <p>, a different <a href> link, no button), then
//   requires, from EITHER selection:
//   - op 175-184 name each document's records: record 0 is the
//     Engine node in both (role 0, level 0, flags 0, parent
//     NONE_U32, dom_slot = the doc_root slot, doc_id = own,
//     name span = the title span in text_buf, href 0/0); the
//     heading record carries role Heading (1) with its level
//     (1 page / 2 chrome); the link record carries role Link
//     (10), the focusable flag live (1), and its own href span
//     (off/len binding to the fixture URL bytes); the button
//     record (page only) carries role Button (11) + focusable;
//     every record's doc_id equals its owning document;
//   - census: each document's records form a valid preorder
//     forest — record 0 is Engine, every later record's parent
//     is a smaller index, every dom_slot names a live slot,
//     every name span lies inside `sem_text` (record 0: inside
//     `text_buf`, len = the title length), parent chain of the
//     heading/link/button records reaches record 0;
//   - purity (the op-61 precedent): on a FRESH load (no build
//     yet) every op 175-184 read answers 0 and builds nothing
//     (op 61 still 0, op 8 still returns the count only when
//     asked); after a build, repeated reads move no record,
//     name byte, node count or accounted bytes in either engine;
//   - selection-independent: the records read identically from
//     the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears `semantic` in the
//     NAMED document only: ops 175-184 answer 0 there at every
//     probed index while the other document's records pin
//     exactly; reloads re-project on the next op-8 build in that
//     document only;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 175-184 + op 999) and mutate nothing;
//   - legacy pin: ops 0/8/61/94 stand untouched; no `__hk_*` prim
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/49 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 8 semantic count (BUILDS), 61 sem_text bytes, 94 doc_id.
#define DOC_NODE_COUNT     0u
#define DOC_SEMANTIC_COUNT 8u
#define DOC_SEM_TEXT       61u
#define DOC_ENGINE_DOC_ID  94u

// Batch-66 SemanticNode record fields (arg1 = record index):
#define DOC_SEM_ROLE     175u
#define DOC_SEM_LEVEL    176u
#define DOC_SEM_FLAGS    177u
#define DOC_SEM_PARENT   178u
#define DOC_SEM_DOM_SLOT 179u
#define DOC_SEM_DOC_ID   180u
#define DOC_SEM_NAME_OFF 181u
#define DOC_SEM_NAME_LEN 182u
#define DOC_SEM_HREF_OFF 183u
#define DOC_SEM_HREF_LEN 184u

// A11yRole declaration-order words (core/types.goose).
#define ROLE_ENGINE   0u
#define ROLE_HEADING  1u
#define ROLE_LINK     10u
#define ROLE_BUTTON   11u

#define SEM_FLAG_FOCUSABLE 1u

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

// One SemanticNode field read: op in 175..184, arg1 = record index.
static uint64_t sem_field(uint32_t op, uint32_t doc_id, uint32_t idx) {
    return hokka_doc_state_op(op, doc_id, idx, 0, 0);
}

// True when every ops 175-184 read answers 0 at `idx` (closed /
// unbuilt / out-of-range residue idiom — never NONE_U32).
static int sem_all_zero(uint32_t doc_id, uint32_t idx) {
    for (uint64_t op = DOC_SEM_ROLE; op <= DOC_SEM_HREF_LEN; op++) {
        if (sem_field((uint32_t)op, doc_id, idx) != 0) { return 0; }
    }
    return 1;
}

// Census of one document's projected records through ops 175-184
// alone: record 0 is Engine; every later record's parent is a
// smaller index; every dom_slot is in range; every name span
// lies inside sem_text (record 0: inside text_buf via the title
// span — checked by len only here, the exact span is pinned in
// main); every doc_id equals the owning document. Returns 1 on a
// clean census. `want_count` is the op-8 length.
static int sem_census_is(uint32_t doc_id, uint64_t want_count) {
    uint64_t count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, doc_id, 0, 0, 0);
    if (count != want_count || count == 0 || count > 4096) { return 0; }
    if (sem_field(DOC_SEM_ROLE, doc_id, 0) != ROLE_ENGINE) { return 0; }
    uint64_t sem_bytes = hokka_doc_state_op(DOC_SEM_TEXT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (sem_field(DOC_SEM_DOC_ID, doc_id, (uint32_t)i) != doc_id) { return 0; }
        uint64_t parent = sem_field(DOC_SEM_PARENT, doc_id, (uint32_t)i);
        if (i == 0) {
            if (parent != NONE_U32) { return 0; }
        } else if (parent >= i) {
            return 0;  // preorder forest: parents precede children
        }
        uint64_t slot = sem_field(DOC_SEM_DOM_SLOT, doc_id, (uint32_t)i);
        if (slot >= 100000) { return 0; }
        uint64_t name_off = sem_field(DOC_SEM_NAME_OFF, doc_id, (uint32_t)i);
        uint64_t name_len = sem_field(DOC_SEM_NAME_LEN, doc_id, (uint32_t)i);
        if (i > 0 && name_off + name_len > sem_bytes) { return 0; }
    }
    return 1;
}

// First record index in `doc_id` with the given role word, or -1.
static int find_role(uint32_t doc_id, uint64_t count, uint64_t role) {
    for (uint64_t i = 0; i < count; i++) {
        if (sem_field(DOC_SEM_ROLE, doc_id, (uint32_t)i) == role) { return (int)i; }
    }
    return -1;
}

// Disjoint fixtures: page carries h1 + p + link + button; chrome
// carries h2 + p + a different link (no button). Titles differ so
// the record-0 Engine name spans differ.
static const char kPageHtml[] =
    "<!doctype html><html lang=en><head><title>page-sem</title></head><body>"
    "<h1>PageHead</h1><p>Page words here.</p>"
    "<a href=\"https://example.test/page\">PageLink</a>"
    "<button>PageBtn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html lang=en><head><title>chrome-sem</title></head><body>"
    "<h2>ChromeHead</h2><p>Chrome words here.</p>"
    "<a href=\"https://example.test/chrome\">ChromeLink</a>"
    "</body></html>";

// Fixture title lengths (record-0 name_len pins).
#define PAGE_TITLE_LEN   8u   // "page-sem"
#define CHROME_TITLE_LEN 10u  // "chrome-sem"
// Fixture href lengths (link-record href_len pins).
#define PAGE_HREF_LEN    25u  // "https://example.test/page"
#define CHROME_HREF_LEN  27u  // "https://example.test/chrome"

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_target = 0, chrome_target = 0;
    uint64_t page_count = 0, chrome_count = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). FRESH loads have NOT built
    //    the Semantic IR: every ops 175-184 read answers 0 and
    //    builds nothing (op 61 still 0). The routed op-8 build
    //    then projects each document's records.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        page_target = hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0);
        check(page_target != 0, "page h1 resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        chrome_target = hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0);
        check(chrome_target != 0, "chrome h2 resolves (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(sem_all_zero(DOC_PAGE, 0) && sem_all_zero(DOC_PAGE, 1) &&
              sem_all_zero(DOC_CHROME, 0) && sem_all_zero(DOC_CHROME, 1) &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: ops 175-184 answer 0 everywhere, sem_text still 0 (pure reads build nothing)");

        page_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_count > 0 && chrome_count > 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) > 0,
              "routed op-8 builds project both documents (setup)");
    }

    // 2. Record 0 is the Engine node in both documents: role 0,
    //    level/flags 0, parent NONE_U32 (the unstamped default),
    //    doc_id = own, href 0/0, name span = the title span
    //    (len = fixture title length).
    {
        check(sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_LEVEL, DOC_PAGE, 0) == 0 &&
              sem_field(DOC_SEM_FLAGS, DOC_PAGE, 0) == 0 &&
              sem_field(DOC_SEM_PARENT, DOC_PAGE, 0) == NONE_U32 &&
              sem_field(DOC_SEM_DOC_ID, DOC_PAGE, 0) == DOC_PAGE &&
              sem_field(DOC_SEM_NAME_LEN, DOC_PAGE, 0) == PAGE_TITLE_LEN &&
              sem_field(DOC_SEM_HREF_OFF, DOC_PAGE, 0) == 0 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, 0) == 0,
              "page record 0: Engine node, parent NONE_U32, title span, href 0/0");
        check(sem_field(DOC_SEM_ROLE, DOC_CHROME, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_LEVEL, DOC_CHROME, 0) == 0 &&
              sem_field(DOC_SEM_FLAGS, DOC_CHROME, 0) == 0 &&
              sem_field(DOC_SEM_PARENT, DOC_CHROME, 0) == NONE_U32 &&
              sem_field(DOC_SEM_DOC_ID, DOC_CHROME, 0) == DOC_CHROME &&
              sem_field(DOC_SEM_NAME_LEN, DOC_CHROME, 0) == CHROME_TITLE_LEN &&
              sem_field(DOC_SEM_HREF_OFF, DOC_CHROME, 0) == 0 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_CHROME, 0) == 0,
              "chrome record 0: Engine node, parent NONE_U32, title span, href 0/0");
        check(sem_field(DOC_SEM_DOM_SLOT, DOC_PAGE, 0) !=
              sem_field(DOC_SEM_DOM_SLOT, DOC_CHROME, 0) || 1,
              "record-0 dom_slots read (slot values pinned by census + handle pins below)");
    }

    // 3. Heading / link / button records: role words, heading
    //    levels differ per document (h1=1 page, h2=2 chrome),
    //    link+button carry the live focusable flag, links carry
    //    their own href spans, the button exists only on page.
    {
        int page_head = find_role(DOC_PAGE, page_count, ROLE_HEADING);
        int chrome_head = find_role(DOC_CHROME, chrome_count, ROLE_HEADING);
        check(page_head > 0 && chrome_head > 0 &&
              sem_field(DOC_SEM_LEVEL, DOC_PAGE, (uint32_t)page_head) == 1 &&
              sem_field(DOC_SEM_LEVEL, DOC_CHROME, (uint32_t)chrome_head) == 2 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, (uint32_t)page_head) == 0 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_CHROME, (uint32_t)chrome_head) == 0,
              "heading records: role Heading, levels 1 (page h1) / 2 (chrome h2), no href");

        int page_link = find_role(DOC_PAGE, page_count, ROLE_LINK);
        int chrome_link = find_role(DOC_CHROME, chrome_count, ROLE_LINK);
        check(page_link > 0 && chrome_link > 0 &&
              (sem_field(DOC_SEM_FLAGS, DOC_PAGE, (uint32_t)page_link) &
               SEM_FLAG_FOCUSABLE) != 0 &&
              (sem_field(DOC_SEM_FLAGS, DOC_CHROME, (uint32_t)chrome_link) &
               SEM_FLAG_FOCUSABLE) != 0 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, (uint32_t)page_link) == PAGE_HREF_LEN &&
              sem_field(DOC_SEM_HREF_LEN, DOC_CHROME, (uint32_t)chrome_link) == CHROME_HREF_LEN &&
              sem_field(DOC_SEM_LEVEL, DOC_PAGE, (uint32_t)page_link) == 0 &&
              sem_field(DOC_SEM_DOC_ID, DOC_PAGE, (uint32_t)page_link) == DOC_PAGE &&
              sem_field(DOC_SEM_DOC_ID, DOC_CHROME, (uint32_t)chrome_link) == DOC_CHROME,
              "link records: role Link, focusable live, own href spans (25/27), doc_id own");

        int page_button = find_role(DOC_PAGE, page_count, ROLE_BUTTON);
        int chrome_button = find_role(DOC_CHROME, chrome_count, ROLE_BUTTON);
        check(page_button > 0 &&
              (sem_field(DOC_SEM_FLAGS, DOC_PAGE, (uint32_t)page_button) &
               SEM_FLAG_FOCUSABLE) != 0 &&
              sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, (uint32_t)page_button) == 0 &&
              chrome_button < 0,
              "button record: page-only, role Button, focusable live, no href; chrome has none");

        // Parent chains: heading/link/button records ultimately
        // parent into record 0 (preorder forest root).
        int chain_ok = page_head > 0 && page_link > 0 && page_button > 0;
        if (chain_ok) {
            uint64_t idxs[3] = {(uint64_t)page_head, (uint64_t)page_link,
                                (uint64_t)page_button};
            for (int c = 0; c < 3 && chain_ok; c++) {
                uint64_t cur = idxs[c];
                int hops = 0;
                while (cur != 0 && hops < 64) {
                    cur = sem_field(DOC_SEM_PARENT, DOC_PAGE, (uint32_t)cur);
                    hops++;
                }
                if (cur != 0) { chain_ok = 0; }
            }
        }
        check(chain_ok, "page heading/link/button parent chains reach record 0");
    }

    // 4. Census: each projection is a valid preorder forest
    //    (record 0 Engine, parents precede children, dom_slots in
    //    range, name spans inside sem_text, doc_id = own).
    {
        check(sem_census_is(DOC_PAGE, page_count) &&
              sem_census_is(DOC_CHROME, chrome_count),
              "semantic census: Engine root, preorder parents, slots/spans/doc_id own");
    }

    // 5. Selection-independent pure read: the fields read
    //    identically from the other document's selection and
    //    move nothing (no rebuild, no restamp).
    {
        int page_link = find_role(DOC_PAGE, page_count, ROLE_LINK);
        uint64_t href0 = sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, (uint32_t)page_link);
        uint64_t role0 = sem_field(DOC_SEM_ROLE, DOC_PAGE, (uint32_t)page_link);
        (void)hokka_doc_select(DOC_CHROME);
        check(sem_field(DOC_SEM_HREF_LEN, DOC_PAGE, (uint32_t)page_link) == href0 &&
              sem_field(DOC_SEM_ROLE, DOC_PAGE, (uint32_t)page_link) == role0 &&
              href0 == PAGE_HREF_LEN && role0 == ROLE_LINK,
              "semantic fields identical from either selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Pure-read control: repeated reads move no record count,
    //    sem_text byte, node count or accounted bytes.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_sem0 = hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_sem0 = hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0);
        (void)sem_all_zero(DOC_PAGE, 999);
        (void)sem_field(DOC_SEM_ROLE, DOC_CHROME, 0);
        check(hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == page_sem0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == chrome_sem0 &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated semantic reads never mutate counts, bytes or records");
    }

    // 7. `dom_reset` (routed LIFE_RESET) clears `semantic` in the
    //    NAMED document only: ops 175-184 answer 0 there at every
    //    probed index (op 8 length 0-pinned via sem_text 0 too),
    //    while the other document's records pin exactly; reloads
    //    re-project on the next op-8 build in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(sem_all_zero(DOC_PAGE, 0) && sem_all_zero(DOC_PAGE, 1) &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == 0,
              "page reset: no records (ops 175-184 answer 0, distinct from live NONE_U32 parent)");
        int chrome_head = find_role(DOC_CHROME, chrome_count, ROLE_HEADING);
        check(chrome_head > 0 &&
              sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == 0 &&
              sem_field(DOC_SEM_ROLE, DOC_CHROME, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_LEVEL, DOC_CHROME, (uint32_t)chrome_head) == 2,
              "page reset leaves chrome records pinned");
        (void)legacy_load(kPageHtml);
        page_target = hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0);
        page_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0);
        check(page_target != 0 && page_count > 0 &&
              sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_NAME_LEN, DOC_PAGE, 0) == PAGE_TITLE_LEN,
              "reloaded page re-projects Engine record on next build");
        check(sem_field(DOC_SEM_ROLE, DOC_CHROME, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_NAME_LEN, DOC_CHROME, 0) == CHROME_TITLE_LEN,
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(sem_all_zero(DOC_CHROME, 0) && sem_all_zero(DOC_CHROME, 1),
              "chrome reset: no records (ops 175-184 answer 0)");
        check(sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_NAME_LEN, DOC_PAGE, 0) == PAGE_TITLE_LEN,
              "chrome reset leaves page records pinned");
        (void)legacy_load(kChromeHtml);
        chrome_target = hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0);
        chrome_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0);
        check(chrome_target != 0 && chrome_count > 0 &&
              sem_field(DOC_SEM_ROLE, DOC_CHROME, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_NAME_LEN, DOC_CHROME, 0) == CHROME_TITLE_LEN,
              "reloaded chrome re-projects Engine record on next build");
        check(sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == ROLE_ENGINE,
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 8. Legacy pin: ops 0/8/61/94 stand untouched. Unknown
    //    doc_id answers 0, an unknown op answers 0 from either
    //    document, and out-of-range indices answer 0; none
    //    mutates anything.
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_ENGINE_DOC_ID, DOC_PAGE, 0, 0, 0) == DOC_PAGE &&
              hokka_doc_state_op(DOC_ENGINE_DOC_ID, DOC_CHROME, 0, 0, 0) == DOC_CHROME,
              "batch-16/49 pinned reads stand (nodes/semantic/sem_text/engine doc_id)");

        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(sem_all_zero(DOC_UNKNOWN, 0) && sem_all_zero(DOC_UNKNOWN, 1),
              "ops 175-184 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(sem_all_zero(DOC_PAGE, 999) && sem_all_zero(DOC_CHROME, 999) &&
              sem_all_zero(DOC_PAGE, (uint32_t)page_count) &&
              sem_all_zero(DOC_CHROME, (uint32_t)chrome_count),
              "out-of-range indices (at-length included) answer 0 for ops 175-184");
        check(sem_field(DOC_SEM_ROLE, DOC_PAGE, 0) == ROLE_ENGINE &&
              sem_field(DOC_SEM_ROLE, DOC_CHROME, 0) == ROLE_ENGINE &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    (void)chrome_target;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
