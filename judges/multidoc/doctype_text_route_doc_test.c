// ============================================================================
// judges/multidoc/doctype_text_route_doc_test.c — the doctype
//                              name/public/system BYTES resolve
//                              in the named document (batch 71)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 57 routed the DoctypeData RANGE words
//   (ops 127-132: name_start/name_len/pub_start/pub_len/
//   sys_start/sys_len into `text_buf`), and batch 48 the doctype
//   count (op 52) — but no named-document read answers the doctype
//   BYTES the ranges point at: the text multiplex carries title,
//   lang/description/canonical/robots/charset meta slices, ext-css
//   hrefs, script src/code, font-face family/src, image srcs and
//   (batch 70) CSS rule selector/declarations, yet neither a
//   doctype's name slice, public-id slice nor system-id slice. So
//   a host composing page+chrome under one selection can audit
//   either document's doctype ranges yet never learn the name,
//   public id, or system id a record carries — the exact bytes
//   `create_doctype` stamped into `text_buf`
//   (core/html_dom.goose) and `tb_quirks_for_doctype` matched
//   against the quirks tables (core/tree_builder.goose) — without
//   switching selection and re-deriving the slices from the raw
//   `text_buf` bytes. The three slices ride the batch-16 text
//   document-state multiplex as three new ops (no new export, no
//   widening of any pinned op, no signature change), keyed by the
//   record index in arg1 (the batch-57 record-keyed precedent):
//       text op 28 -> `doctypes[arg1]` name slice
//                     `text_buf[name_start .. name_start+name_len]`
//       text op 29 -> `doctypes[arg1]` public-id slice
//                     `text_buf[pub_start .. pub_start+pub_len]`
//                     (an absent public id stamps length 0, so a
//                     live record answers "" here)
//       text op 30 -> `doctypes[arg1]` system-id slice
//                     `text_buf[sys_start .. sys_start+sys_len]`
//                     (an absent system id stamps length 0, so a
//                     live record answers "" here)
//   Text ops 28-30 are the next free slots after text op 27
//   (rule declaration, batch 70); text ops 0-27 keep their exact
//   semantics (pinned by the batch-16..70 judges and re-pinned
//   here for text op 0 (title binding leg) and the numeric ops
//   0/52/127-132). An out-of-range index answers "" (ops 52/127-132
//   distinguish that from a live zero-length slice); an unknown
//   doc_id answers "" (op 28 with unknown doc must answer "",
//   never another document's name); an unknown op answers "";
//   none of the three mutates either engine (reading a slice
//   writes nothing — in particular the reads never re-parse).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op_text` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads the batch-57 disjoint documents side by side (page:
//   `<!DOCTYPE html PUBLIC "-//W3C//DTD HTML 4.01//EN"
//   "http://www.w3.org/TR/html4/strict.dtd">` — name + public +
//   system ids; chrome: `<!DOCTYPE svg PUBLIC
//   "-//W3C//DTD SVG 1.1//EN">` — name + public id, empty system
//   id), then requires, from EITHER selection:
//   - text ops 28-30 name each document's bytes exactly: page
//     name `html`, public `-//W3C//DTD HTML 4.01//EN`, system
//     `http://www.w3.org/TR/html4/strict.dtd`; chrome name `svg`,
//     public `-//W3C//DTD SVG 1.1//EN`, system `` (absent id on a
//     live record answers empty, pinned against op 52 == 1) — the
//     slices the batch-57 range words (re-pinned: page rec0
//     0/4/4/25/29/37, chrome rec0 0/3/3/23/26/0) point at in each
//     document's own `text_buf`;
//   - cross-document absence: page has no record 1 and chrome no
//     record 1 (both answer ""), and no page slice equals a chrome
//     slice or vice versa (record 0 answers `html` in page and
//     `svg` in chrome, never the other's bytes);
//   - a routed reload re-parses the NAMED document only: resetting
//     page and reloading a SYSTEM-only doctype fixture mints a
//     fresh record 0 (name `html`, public ``, system
//     `http://www.w3.org/TR/html4/strict.dtd`) while chrome pins
//     exactly — mirror image resetting chrome and reloading a
//     no-id doctype fixture (name `html`, public ``, system ``)
//     while page pins exactly;
//   - pure-read control: repeated slice reads move no slice,
//     doctype count, node count, or accounted bytes in either
//     engine;
//   - `dom_reset` (routed LIFE_RESET) clears the records AND
//     `text_buf` in the NAMED document only: op 52 answers 0
//     there and text ops 28-30 answer "" at every index, while
//     the other document's slices pin exactly; reloads re-parse
//     fresh bytes in that document only — mirror image;
//   - legacy pin: numeric ops 0/52/127-132 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all slices,
//     both counts and both accounted bytes pinned across the
//     refusals); no `__hk_*` prim exposes
//     `hokka_doc_state_op_text` (#19, grep-verified).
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48 pinned reads re-pinned here (legacy pin leg; op 52
// distinguishes a closed document / out-of-range index from a live
// record whose absent-id slice is legitimately empty).
#define DOC_NODE_COUNT    0u
#define DOC_DOCTYPE_COUNT 52u

// Batch-57 doctype range words re-pinned here: 127 name_start,
// 128 name_len, 129 pub_start, 130 pub_len, 131 sys_start,
// 132 sys_len (arg1 = index).
#define DOC_DOCTYPE_NAME_START 127u
#define DOC_DOCTYPE_NAME_LEN   128u
#define DOC_DOCTYPE_PUB_START  129u
#define DOC_DOCTYPE_PUB_LEN    130u
#define DOC_DOCTYPE_SYS_START  131u
#define DOC_DOCTYPE_SYS_LEN    132u

// Batch-16 text op pinned here (title binding leg): each
// document's own title, read in the named document from either
// selection, names only itself.
#define DOC_TEXT_TITLE 0u

// Batch-71 doctype slices: 28 name, 29 public id, 30 system id.
#define DOC_TEXT_DOCTYPE_NAME   28u
#define DOC_TEXT_DOCTYPE_PUBLIC 29u
#define DOC_TEXT_DOCTYPE_SYSTEM 30u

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

// True when text op `op`'s slice of record `idx` in `doc_id`
// byte-equals `want` (the batch-70 slice_is shape).
static int doctype_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                            const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when record `idx`'s name (text op 28) in `doc_id`
// byte-equals `want`.
static int name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return doctype_slice_is(DOC_TEXT_DOCTYPE_NAME, doc_id, idx, want);
}

// True when record `idx`'s public id (text op 29) in `doc_id`
// byte-equals `want`.
static int public_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return doctype_slice_is(DOC_TEXT_DOCTYPE_PUBLIC, doc_id, idx, want);
}

// True when record `idx`'s system id (text op 30) in `doc_id`
// byte-equals `want`.
static int system_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return doctype_slice_is(DOC_TEXT_DOCTYPE_SYSTEM, doc_id, idx, want);
}

// Disjoint fixtures: the batch-57 doctypes verbatim (page: html
// name + public + system ids; chrome: svg name + public id only).
static const char kPageHtml[] =
    "<!DOCTYPE html PUBLIC \"-//W3C//DTD HTML 4.01//EN\" "
    "\"http://www.w3.org/TR/html4/strict.dtd\">"
    "<html><head><title>page-doctype</title></head><body><p>hi</p></body></html>";
static const char kChromeHtml[] =
    "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\">"
    "<html><head><title>chrome-doctype</title></head><body><span>x</span></body></html>";

// Leg-3 reload fixtures: a SYSTEM-only doctype (name + system id,
// empty public id) and a no-id doctype (name only).
static const char kPageSysHtml[] =
    "<!DOCTYPE html SYSTEM \"http://www.w3.org/TR/html4/strict.dtd\">"
    "<html><head><title>page-doctype</title></head><body><p>hi</p></body></html>";
static const char kChromeBareHtml[] =
    "<!DOCTYPE html>"
    "<html><head><title>chrome-doctype</title></head><body><span>x</span></body></html>";

static const char kPageName[] = "html";
static const char kPagePub[] = "-//W3C//DTD HTML 4.01//EN";
static const char kPageSys[] = "http://www.w3.org/TR/html4/strict.dtd";
static const char kChromeName[] = "svg";
static const char kChromePub[] = "-//W3C//DTD SVG 1.1//EN";

static const char kPageTitle[] = "page-doctype";
static const char kChromeTitle[] = "chrome-doctype";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Text ops 28-30 name each
    //    document's bytes exactly from page selection; chrome's
    //    absent system id answers empty on a LIVE record (op 52
    //    == 1 distinguishes it from a closed document). The
    //    batch-57 range words (re-pinned exactly) point at these
    //    slices in each document's own `text_buf`.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 52 counts one doctype record in each document (setup pin)");
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, kPagePub) &&
              system_is(DOC_PAGE, 0, kPageSys),
              "page slices name name/public/system exactly");
        check(name_is(DOC_CHROME, 0, kChromeName) &&
              public_is(DOC_CHROME, 0, kChromePub) &&
              system_is(DOC_CHROME, 0, ""),
              "chrome slices name name/public exactly; absent system answers empty (live record)");
        check(hokka_doc_state_op(DOC_DOCTYPE_NAME_START, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_START, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_LEN, DOC_PAGE, 0, 0, 0) == 25 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_START, DOC_PAGE, 0, 0, 0) == 29 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, DOC_PAGE, 0, 0, 0) == 37,
              "batch-57 page range words pin exactly (0/4/4/25/29/37, legacy pin)");
        check(hokka_doc_state_op(DOC_DOCTYPE_NAME_START, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_START, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_LEN, DOC_CHROME, 0, 0, 0) == 23 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_START, DOC_CHROME, 0, 0, 0) == 26 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "batch-57 chrome range words pin exactly (0/3/3/23/26/0, legacy pin)");
        check(name_is(DOC_PAGE, 1, "") && public_is(DOC_PAGE, 1, "") &&
              system_is(DOC_PAGE, 1, "") &&
              name_is(DOC_CHROME, 1, "") && public_is(DOC_CHROME, 1, "") &&
              system_is(DOC_CHROME, 1, "") &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "at-length index answers empty slices in both docs (op 52 distinguishes)");
        check(!name_is(DOC_PAGE, 0, kChromeName) &&
              !name_is(DOC_CHROME, 0, kPageName) &&
              !public_is(DOC_PAGE, 0, kChromePub) &&
              !public_is(DOC_CHROME, 0, kPagePub) &&
              !system_is(DOC_PAGE, 0, "") &&
              !system_is(DOC_CHROME, 0, kPageSys),
              "cross-document absence: no record carries the other document's bytes");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself, so the record stamps pinned above stand in
    //    the owning document's arena; the slices read identically
    //    from either selection.
    {
        int64_t slen = 0;
        const uint8_t *page_title = hokka_doc_state_op_text(
            DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
        int page_title_ok = page_title != NULL && slen == (int64_t)strlen(kPageTitle) &&
                            memcmp(page_title, kPageTitle, (size_t)slen) == 0;
        slen = 0;
        const uint8_t *chrome_title = hokka_doc_state_op_text(
            DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_title_ok = chrome_title != NULL && slen == (int64_t)strlen(kChromeTitle) &&
                              memcmp(chrome_title, kChromeTitle, (size_t)slen) == 0;
        check(page_title_ok && chrome_title_ok,
              "each document's title names only itself (slice binding, text op 0 pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, kPagePub) &&
              system_is(DOC_PAGE, 0, kPageSys) &&
              name_is(DOC_CHROME, 0, kChromeName) &&
              public_is(DOC_CHROME, 0, kChromePub) &&
              system_is(DOC_CHROME, 0, ""),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(name_is(DOC_CHROME, 0, kChromeName) &&
              system_is(DOC_PAGE, 0, kPageSys),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Routed reloads re-parse the NAMED document only. Resetting
    //    page and reloading the SYSTEM-only fixture mints a fresh
    //    record 0 (name `html`, public empty, system pinned) while
    //    chrome pins exactly. Mirror image: the no-id chrome
    //    fixture (name `html`, public empty, system empty) while
    //    page pins exactly.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              name_is(DOC_PAGE, 0, "") && public_is(DOC_PAGE, 0, "") &&
              system_is(DOC_PAGE, 0, ""),
              "page closed: no record, slices answer empty");
        check(legacy_load(kPageSysHtml) > 0, "page reloads SYSTEM-only fixture (setup)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, "") &&
              system_is(DOC_PAGE, 0, kPageSys),
              "reloaded page record 0: name html, public empty, system pinned");
        check(name_is(DOC_CHROME, 0, kChromeName) &&
              public_is(DOC_CHROME, 0, kChromePub) &&
              system_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              name_is(DOC_CHROME, 0, "") && public_is(DOC_CHROME, 0, "") &&
              system_is(DOC_CHROME, 0, ""),
              "chrome closed: no record, slices answer empty");
        check(legacy_load(kChromeBareHtml) > 0, "chrome reloads no-id fixture (setup)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              name_is(DOC_CHROME, 0, kPageName) &&
              public_is(DOC_CHROME, 0, "") &&
              system_is(DOC_CHROME, 0, ""),
              "reloaded chrome record 0: name html, public/system empty (live record)");
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, "") &&
              system_is(DOC_PAGE, 0, kPageSys),
              "chrome reload leaves page slices pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Pure-read control: repeated slice reads move no slice,
    //    doctype count, node count, or accounted bytes in either
    //    engine.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)name_is(DOC_PAGE, 0, kPageName);
        (void)system_is(DOC_PAGE, 0, kPageSys);
        (void)name_is(DOC_CHROME, 0, kPageName);
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, "") &&
              system_is(DOC_PAGE, 0, kPageSys) &&
              name_is(DOC_CHROME, 0, kPageName) &&
              public_is(DOC_CHROME, 0, "") &&
              system_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 5. `dom_reset` (routed LIFE_RESET) clears the records and
    //    `text_buf` in the NAMED document only: op 52 answers 0
    //    there and text ops 28-30 answer "" at every index, while
    //    the other document pins exactly. Reloads re-parse fresh
    //    bytes in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              name_is(DOC_PAGE, 0, "") && public_is(DOC_PAGE, 0, "") &&
              system_is(DOC_PAGE, 0, "") &&
              name_is(DOC_PAGE, 7, "") && system_is(DOC_PAGE, 7, ""),
              "page closed: no records, text_buf cleared, slices answer empty");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              name_is(DOC_CHROME, 0, kPageName) &&
              public_is(DOC_CHROME, 0, "") &&
              system_is(DOC_CHROME, 0, ""),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, kPagePub) &&
              system_is(DOC_PAGE, 0, kPageSys),
              "reloaded page re-parses fresh slices (SYSTEM-only record gone)");
        check(name_is(DOC_CHROME, 0, kPageName) &&
              system_is(DOC_CHROME, 0, ""),
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              name_is(DOC_CHROME, 0, "") && public_is(DOC_CHROME, 0, "") &&
              system_is(DOC_CHROME, 0, "") &&
              name_is(DOC_CHROME, 7, ""),
              "chrome closed: no records, slices answer empty");
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, kPagePub) &&
              system_is(DOC_PAGE, 0, kPageSys) &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reset leaves page slices pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              name_is(DOC_CHROME, 0, kChromeName) &&
              public_is(DOC_CHROME, 0, kChromePub) &&
              system_is(DOC_CHROME, 0, "") &&
              name_is(DOC_CHROME, 1, ""),
              "reloaded chrome re-parses fresh slices (no-id record gone)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 0/52/127-132 and text
    //    op 0 stand untouched (re-pinned in legs 1/2/5); unknown
    //    doc_id answers "" for all three slice ops, an unknown
    //    text op (999) answers "" from either document, a
    //    far-out-of-range index answers ""; none of the refusals
    //    mutates anything (all slices, both counts and both
    //    accounted bytes pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, DOC_PAGE, 0, 0, 0) == 37 &&
              hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "batch-16/48/57 pinned reads stand (node counts, range words)");
        check(name_is(DOC_UNKNOWN, 0, "") &&
              public_is(DOC_UNKNOWN, 0, "") &&
              system_is(DOC_UNKNOWN, 0, "") &&
              name_is(DOC_UNKNOWN, 4242, ""),
              "text ops 28-30 with unknown doc_id answer empty");
        check(doctype_slice_is(999, DOC_PAGE, 0, "") &&
              doctype_slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(name_is(DOC_PAGE, 4242, "") &&
              public_is(DOC_PAGE, 4242, "") &&
              system_is(DOC_PAGE, 4242, "") &&
              name_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(name_is(DOC_PAGE, 0, kPageName) &&
              public_is(DOC_PAGE, 0, kPagePub) &&
              system_is(DOC_PAGE, 0, kPageSys) &&
              name_is(DOC_CHROME, 0, kChromeName) &&
              public_is(DOC_CHROME, 0, kChromePub) &&
              system_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
