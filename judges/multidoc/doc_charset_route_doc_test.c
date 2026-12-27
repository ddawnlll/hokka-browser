// ============================================================================
// judges/multidoc/doc_charset_route_doc_test.c — the per-document
//                                              transport charset hint
//                                              resolves in the named
//                                              document (batch 37)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-36 gave the last per-document stamped
//   host scalars and text slices a named-document read
//   (`hokka_doc_mode_op`: quirks / scripting / js_enabled /
//   preferred_dark / semantic_epoch / budget_bytes / the sixteen
//   SandboxLimits ceilings; batch-16 text ops 0-24: title, ext-css
//   hrefs, script src/code, font-face family/src, image src, scene /
//   semantic / ledger JSON, dom + html5lib dumps, the css append and
//   script-set-code writes, semantic table, scene text/font, tab
//   reason, and the four remaining DocMeta slices). One
//   per-document slice still has a routed write but NO
//   named-document read at all:
//   - `Engine.doc_charset` (`core/types.goose`) — the per-document
//     armed transport charset label, stamped by
//     `hokka_set_doc_charset__doc` (legacy `hokka_set_doc_charset`,
//     core/hokka.goose) and consumed + cleared by every
//     `parse_html_into_eng` (`decode_html_to_utf8(src,
//     eng.doc_charset[..], ...)` then `eng.doc_charset.clear()`).
//     The batch-18 lifecycle text op 2 routes the WRITE
//     (`SET_DOC_CHARSET` arms only the named document), but a
//     trusted host driver composing page+chrome under one selection
//     cannot read either document's armed hint back in place: it
//     can only arm blind (no getter exists) and infer the arming
//     from the decoded shape of a later load. The hint is one
//     `u8[>..]` slice and rides the batch-16 text multiplex as one
//     new op (no new export, no widening of any pinned op, no
//     signature change):
//       op 25 -> the named document's live `doc_charset` slice
//   Ops 0-24 keep their exact batch-16..36 semantics (pinned by
//   the batch-16/19/25/27/36 judges and re-pinned here for ops
//   0/21). An unknown doc_id answers "" and an unknown op answers
//   ""; neither mutates either engine (reading the hint writes
//   nothing). No legacy read export exists for this field — only
//   the decoded shape of a later load reveals it — so nothing
//   changes semantics; the read widens only the trusted C/Rust
//   host surface.
//
// WHAT
//   Arms disjoint hints side by side via the pinned batch-18 routed
//   write (page "windows-1254" while chrome is selected, chrome
//   "iso-8859-9" while page is selected), then requires, from
//   EITHER selection:
//   - op 25 names the requested document: it answers that
//     document's live armed hint exactly, and repeated reads never
//     write either engine (both hints and both node counts pinned
//     across the reads);
//   - a routed load CONSUMES the hint: after the batch-18 fixture
//     (0xFD) loads under its own selection, `parse_html_into_eng`
//     cleared the named document's hint (op 25 answers "" there and
//     the decoded dump carries U+0131) while the other document's
//     armed hint stands pinned and its node count is untouched;
//   - `dom_reset` does NOT clear the hint: a routed reset of the
//     page leaves its armed "windows-1254" standing (op 25 still
//     answers it) while its accounted bytes clip to 0 — the same
//     host-config survival `budget_bytes` (batch 34) and the
//     sixteen limits (batch 35) already pin, because
//     `dom_reset` never touches `doc_charset` — and the other
//     document's hint and node count stay pinned;
//   - unknown doc_id / unknown op answer "" and mutate nothing
//     (both hints, both node counts and both accounted byte totals
//     pinned across the refusal);
//   - legacy pin: the legacy selection-bound setter
//     `hokka_set_doc_charset` keeps its exact selection-bound
//     semantics, the legacy selection-bound title (op 0 and
//     `hokka_doc_title`) keeps its semantics, batch-36 meta ops
//     21-24 and batch-31..35 mode ops 0/5 stand untouched.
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

// Batch-18 routed lifecycle ops used here: reset (numeric), charset
// write (text op 2, pinned).
#define LIFE_RESET            0u
#define LIFE_TEXT_SET_CHARSET 2u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-31..35 doc-mode ops re-pinned here: 0 quirks, 5 budget_bytes.
#define MODE_QUIRKS       0u
#define MODE_BUDGET_BYTES 5u

// Batch-16..36 text ops: 0 title (re-pinned), 21 lang (re-pinned),
// 25 the armed transport charset hint (batch 37).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_LANG    21u
#define DOC_TEXT_CHARSET 25u

// The 1 GiB Hokka contract figure stamped in Engine.budget_bytes
// (core/types.goose, [M:0.5.2§6.3]); batch-34 pin.
#define BUDGET_CONTRACT_BYTES 1073741824ULL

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

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    sl_u8 text = slice_of(html);
    hokka_doc_reset();
    return hokka_load_html(text, 800.0f);
}

// Copies a core text slice into a NUL-terminated buffer.
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= out_size) n = out_size - 1;
        memcpy(out, ptr, n);
    }
    out[n] = '\0';
}

// Routed DOM dump of the named document (batch-16 text op 9).
static void routed_dump(uint32_t doc_id, char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice =
        hokka_doc_state_op_text(9u /* DOC_TEXT_DOM_DUMP */, doc_id, 0,
                                slice_of(""), &len);
    copy_text(slice, len, out, out_size);
}

// windows-1254 fixture built at runtime: "<p>char" + 0xFD + "</p>..."
// (the batch-18 fixture: 0xFD decodes to U+0131 with windows-1254
// armed, U+FFFD without).
static int64_t build_charset_fixture(char *out, size_t out_size) {
    const char *pre = "<html><body><p>char";
    const char *post = "</p></body></html>";
    size_t pre_len = strlen(pre), post_len = strlen(post);
    if (pre_len + 1 + post_len + 1 > out_size) return -1;
    memcpy(out, pre, pre_len);
    out[pre_len] = (char)0xfd;
    memcpy(out + pre_len + 1, post, post_len);
    out[pre_len + 1 + post_len] = '\0';
    return (int64_t)(pre_len + 1 + post_len);
}

// Disjoint fixtures (doctype so quirks answers NoQuirks for the mode
// pins; lang on page only so the batch-36 meta pin is disjoint).
static const char kPageHtml[] =
    "<!doctype html><html lang=\"en-US\"><head><title>page-charset</title>"
    "</head><body><p>page words</p><button id=pagebtn>PageBtn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-charset</title>"
    "</head><body><p>chrome words here and there</p>"
    "<button id=chromebtn>ChromeBtn</button>"
    "<ul><li>one</li><li>two</li></ul></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char buf[16384];
    char label[512];
    int64_t slen = 0;
    const uint8_t *slice = 0;
    char fixture[128];
    int64_t fixture_len = build_charset_fixture(fixture, sizeof(fixture));
    check(fixture_len > 0, "charset fixture built (setup)");

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Arm disjoint hints via the
    //    pinned batch-18 routed write (each from the OTHER
    //    selection), then op 25 names each document's live armed
    //    hint from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        check(hokka_dom_get_by_id(slice_of("pagebtn")) != 0,
              "page button resolves (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        check(hokka_dom_get_by_id(slice_of("chromebtn")) != 0,
              "chrome button resolves (setup)");

        // Armed from the other selection (the batch-18 write shape).
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_PAGE, 0, 0, slice_of("windows-1254"), &slen);
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_CHROME, 0, 0, slice_of("iso-8859-9"), &slen);
        (void)hokka_doc_select(DOC_PAGE);

        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        snprintf(label, sizeof(label), "doc_state_op_text(charset, page) from page selection");
        check(slice_eq(slice, slen, "windows-1254"), label);
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "iso-8859-9"),
              "doc_state_op_text(charset, chrome) from page selection");
    }

    // 2. Mirror image from chrome selection: every charset op
    //    still names each document's own hint; repeated reads never
    //    write either engine (both hints and both node counts
    //    pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        int ok = slice_eq(slice, slen, "windows-1254");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        ok = ok && slice_eq(slice, slen, "iso-8859-9");
        check(ok, "charset op names each document from chrome selection (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated charset reads never bump a node count");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A load CONSUMES the hint: the batch-18 0xFD fixture loads
    //    under page selection (legacy load — fixture setup), so
    //    `parse_html_into_eng` clears page's hint (op 25 answers ""
    //    there) while chrome's armed hint and node count stand
    //    pinned; the decoded page dump carries U+0131 (c4 b1), the
    //    windows-1254 decode the consumed hint armed.
    {
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_load_html((sl_u8){(uint8_t *)fixture, fixture_len}, 800.0f) > 0,
              "page 0xFD fixture loads consuming its hint (setup)");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, ""),
              "page charset hint answers empty after its load consumed it");
        routed_dump(DOC_PAGE, buf, sizeof(buf));
        check(memmem(buf, strlen(buf), "\xc4\xb1", 2) != NULL,
              "page dump carries U+0131 decoded via its consumed hint (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_ok = slice_eq(slice, slen, "iso-8859-9");
        check(chrome_ok &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page load consuming its hint leaves chrome hint and nodes pinned");
    }

    // 4. `dom_reset` does NOT clear the hint: re-arm page, then a
    //    routed RESET of the page from page selection leaves its
    //    armed hint standing (op 25 still answers it) while its
    //    accounted bytes clip to 0; chrome stands pinned. Mirror
    //    image from chrome selection: a routed reset of chrome
    //    leaves chrome's armed hint standing too.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_PAGE, 0, 0, slice_of("windows-1254"), &slen);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        int page_ok = slice_eq(slice, slen, "windows-1254");
        check(page_ok,
              "page charset hint survives a routed reset (dom_reset never touches it)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_ok = slice_eq(slice, slen, "iso-8859-9");
        check(chrome_ok &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome hint and nodes pinned");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_ok = slice_eq(slice, slen, "iso-8859-9");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        chrome_ok = chrome_ok && slice_eq(slice, slen, "windows-1254");
        check(chrome_ok,
              "both charset hints survive the routed chrome reset from chrome selection");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer "" and mutate nothing
    //    (both hints snapshotted immediately before, node counts
    //    and accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_UNKNOWN, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, ""),
              "doc_state_op_text(charset) with unknown doc_id answers empty");
        slice = hokka_doc_state_op_text(99, DOC_PAGE, 0, slice_of(""), &slen);
        int unknown_op_empty = slice_eq(slice, slen, "");
        slice = hokka_doc_state_op_text(99, DOC_CHROME, 0, slice_of(""), &slen);
        unknown_op_empty = unknown_op_empty && slice_eq(slice, slen, "");
        check(unknown_op_empty, "doc_state_op_text with unknown op answers empty");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        int pinned = slice_eq(slice, slen, "windows-1254");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        pinned = pinned && slice_eq(slice, slen, "iso-8859-9");
        check(pinned &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op charset reads mutate no hint, nodes or bytes");
    }

    // 6. Legacy pin: the legacy selection-bound setter
    //    `hokka_set_doc_charset` keeps its exact selection-bound
    //    semantics (arming under page selection stamps page only,
    //    read back in place); the legacy selection-bound title,
    //    batch-36 titles/lang and batch-31..35 mode ops stand
    //    untouched on both documents.
    {
        // Rebuild both fixtures so the title/meta pins are live.
        // (Legacy loads consume whatever hint each document still
        // holds — the loads below reset first via legacy_load, and
        // the consumed hints are re-armed by the legacy setter leg.)
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        hokka_set_doc_charset(slice_of("windows-1254"));
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        int legacy_ok = slice_eq(slice, slen, "windows-1254");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        legacy_ok = legacy_ok && slice_eq(slice, slen, "");
        check(legacy_ok,
              "legacy charset setter under page arms page only (pinned)");
        slice = hokka_doc_title(&slen);
        check(slice_eq(slice, slen, "page-charset"),
              "legacy title under page names page (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
        int title_ok = slice_eq(slice, slen, "chrome-charset");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_PAGE, 0, slice_of(""), &slen);
        title_ok = title_ok && slice_eq(slice, slen, "en-US");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_CHROME, 0, slice_of(""), &slen);
        title_ok = title_ok && slice_eq(slice, slen, "");
        check(title_ok && hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES,
              "legacy/batch-31..36 title, lang and mode ops stand untouched (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        slice = hokka_doc_title(&slen);
        check(slice_eq(slice, slen, "chrome-charset"),
              "legacy title under chrome names chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
