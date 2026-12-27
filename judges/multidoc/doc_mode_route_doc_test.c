// ============================================================================
// judges/multidoc/doc_mode_route_doc_test.c — quirks/scripting modes
//                                             resolve in the named
//                                             document (batch 31)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 22/29/30 gave the remaining per-document
//   scalar reads their own lossless routed exports (content height,
//   the viewport pair, root font size). Two per-document stamped
//   enums still have no host read at all, so a trusted host composing
//   page+chrome under one selection cannot name either document's
//   mode without switching selection and re-deriving it from a
//   side effect:
//   - `Engine.quirks` (`QuirksMode`: NoQuirks/LimitedQuirks/Quirks,
//     core/limits.goose) — stamped by tb_quirks_for_doctype from the
//     doctype token (core/tree_builder.goose; a missing doctype
//     stamps Quirks and a bare `<!doctype html>` stamps NoQuirks).
//     Observable today only through selector case-sensitivity
//     (core/selector_matcher.goose reads `doc.quirks`).
//   - `Engine.scripting` (`ScriptingMode`: Disabled/Enabled,
//     core/limits.goose) — stamped from `js_enabled` when a document
//     is parsed (core/hokka.goose hokka_parse_html_only__doc derives
//     it; the routed SET_JS_ENABLED write is batch 18). Observable
//     today only through the <noscript> parsed shape.
//   Hosts need the exact stamped values symmetric with the
//   viewport-pair read (batch 29): devtools/inspection surfaces, and
//   any driver that arms scripting or audits conformance per
//   document, must not have to guess which document is in which
//   mode. Both enums are small integers and ride one new numeric
//   multiplex, `hokka_doc_mode_op(doc_id)` (batch-22/29/30 argument
//   grain — a new export, NOT a widening of hokka_doc_state_op:
//   that multiplex is batch-16 pinned, and its op numbering is
//   frozen by its judge):
//     op 0 -> the named document's quirks as u64
//             (0 NoQuirks, 1 LimitedQuirks, 2 Quirks — the
//             declaration order in core/limits.goose);
//     op 1 -> the named document's scripting as u64
//             (0 Disabled, 1 Enabled — declaration order);
//     op 2 -> the named document's js_enabled flag as u64
//             (0/1 — the live arming the next parse stamps from;
//             it differs from op 1 between a routed SET_JS_ENABLED
//             and the re-parse that consumes it, and a host arming
//             the next load needs the live value, not the last
//             parse's stamp).
//   An unknown doc_id answers all-zeros and mutates nothing; an
//   unknown op answers 0 and mutates nothing. No legacy export
//   exists for either scalar, so nothing changes semantics; the
//   reads widen only the trusted C/Rust host surface. Script
//   boundary unchanged: no `__hk_*` prim exposes the new export
//   (grep-verified in host/js_prims.c, 0 hits, #19).
//
// WHAT
//   Loads page and chrome documents with disjoint modes (page:
//   `<!doctype html>` NoQuirks + js armed OFF; chrome: missing
//   doctype Quirks + js armed ON before its parse — fixtures chosen
//   so the stamped values differ in BOTH documents), records the
//   side effects (quirks: selector case behaviour is not re-derived
//   here — the probe proved the stamps; scripting: the noscript
//   shape), then requires, from EITHER selection:
//   - DOC_MODE_OP names the requested document: quirks op page=0 /
//     chrome=2, scripting op page=Disabled / chrome=Enabled, and the
//     js_enabled op agrees with scripting right after each parse;
//   - a routed SET_JS_ENABLED (lifecycle op 3) moves ONLY the named
//     document's live-armed op (and, after a re-parse into that
//     document, its scripting stamp), leaving the other's armed
//     flag and stamp pinned;
//   - LimitedQuirks answers 1 (HTML 4.01 Transitional doctype with a
//     system id — tb_quirks_for_doctype), in the document it was
//     loaded into only;
//   - a routed reset closes the named document back to the Engine
//     defaults (NoQuirks/Disabled — the reset stamps in
//     core/dom.goose, batch 31 mirroring the quirks stamp; the
//     js_enabled arming flag is host config like preferred_dark,
//     not cleared state, and stands pinned), the survivor pinned,
//     and a default-fixture reload after the reset + re-arm-off
//     parses Disabled/NoQuirks;
//   - unknown doc_id / unknown op answer 0 and mutate nothing (both
//     documents' modes and node counts pinned across the refusal);
//   - legacy pins: the batch-30 root font read and the batch-29
//     viewport pair are untouched by the new read, and the batch-18
//     routed SET_JS_ENABLED write keeps its exact semantics (its
//     return stays 0).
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

// Batch-18 routed JS-arming write (arg1 = 0/1).
#define LIFE_SET_JS_ENABLED 3u
// Batch-18 routed reset.
#define LIFE_RESET          0u

// Doc-mode ops (batch 31): declaration order in core/limits.goose.
#define MODE_QUIRKS     0u
#define MODE_SCRIPTING  1u
#define MODE_JS_ENABLED 2u

// QuirksMode values (core/limits.goose declaration order).
#define QUIRKS_NONE    0u
#define QUIRKS_LIMITED 1u
#define QUIRKS_FULL    2u

// ScriptingMode values (core/limits.goose declaration order).
#define SCRIPTING_DISABLED 0u
#define SCRIPTING_ENABLED  1u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Disjoint-mode fixtures: page is a standards-mode document parsed
// with scripting armed off; chrome omits the doctype (Quirks) and is
// parsed with scripting armed on.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-mode</title></head>"
    "<body><p>page words</p></body></html>";
static const char kChromeHtml[] =
    "<html><head><title>chrome-mode</title></head>"
    "<body><p>chrome words</p></body></html>";
// HTML 4.01 Transitional WITH a system id -> LimitedQuirks
// (tb_quirks_for_doctype: pub prefix + has_sys_id).
static const char kLimitedHtml[] =
    "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.01 Transitional//EN\" "
    "\"http://www.w3.org/TR/html4/loose.dtd\">"
    "<html><head><title>limited-mode</title></head>"
    "<body><p>limited words</p></body></html>";
static const char kDefaultHtml[] =
    "<!doctype html><html><head><title>default-mode</title></head>"
    "<body><p>default words</p></body></html>";

// Legacy load of `html` into the selected document (fixture setup
// only; js arming is the caller's job before this runs — the arming
// flag is captured across the load's internal reset and consumed
// by the parse, exactly as a host shell arms it).
static uint32_t legacy_load(const char *html) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    hokka_doc_reset();
    return hokka_load_html(s, 800.0f);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];

    // 1. Page and chrome side by side with disjoint modes (legacy
    //    loads under each selection — fixture setup; scripting is
    //    armed per document BEFORE its parse, on the selected
    //    document, exactly as a host shell would).
    (void)hokka_doc_select(DOC_PAGE);
    hokka_set_js_enabled(0);
    check(legacy_load(kPageHtml) > 0, "page loads (setup)");
    (void)hokka_doc_select(DOC_CHROME);
    hokka_set_js_enabled(1);
    check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
    uint64_t page_nodes = hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0);
    uint64_t chrome_nodes = hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0);
    check(page_nodes > 0 && chrome_nodes > 0,
          "both documents loaded (setup)");

    // 2. Routed DOC_MODE_OP names the requested document from page
    //    selection: page NoQuirks/Disabled/armed-off, chrome
    //    Quirks/Enabled/armed-on.
    {
        uint64_t pq = hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE);
        snprintf(label, sizeof(label),
                 "doc_mode_op(quirks, page) from page selection is "
                 "NoQuirks/0 (got %llu)", (unsigned long long)pq);
        check(pq == QUIRKS_NONE, label);
        uint64_t cq = hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "doc_mode_op(quirks, chrome) from page selection is "
                 "Quirks/2 (got %llu)", (unsigned long long)cq);
        check(cq == QUIRKS_FULL, label);
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_DISABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 0,
              "page scripting Disabled + armed flag 0 (from page selection)");
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 1,
              "chrome scripting Enabled + armed flag 1 (from page selection)");
    }

    // 3. Mirror image from chrome selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == QUIRKS_FULL &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE,
              "quirks name their documents from chrome selection");
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_DISABLED,
              "scripting names their documents from chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Routed SET_JS_ENABLED (batch-18 write, pinned return 0)
    //    moves ONLY the named document's live-armed flag; the
    //    scripting STAMP does not move until the next parse consumes
    //    the arming — then it does, in that document only.
    {
        uint64_t w = hokka_doc_lifecycle_op(LIFE_SET_JS_ENABLED, DOC_PAGE, 1, 0, 0);
        check(w == 0, "legacy routed SET_JS_ENABLED return stays 0 (pinned)");
        check(hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 1,
              "routed arm flips page's live js_enabled flag");
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_DISABLED,
              "page scripting stamp stands until a re-parse consumes the arming");
        check(hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 1 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED,
              "page arm leaves chrome's flag and stamp pinned");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE,
              "re-parse stamps page scripting Enabled (quirks stay NoQuirks)");
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == QUIRKS_FULL,
              "page re-parse leaves chrome's modes pinned");
    }

    // 5. LimitedQuirks answers 1, in the document it was loaded into
    //    only (chrome under its own selection; js stays armed on, so
    //    its scripting stamp stays Enabled).
    {
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kLimitedHtml);
        uint64_t cq = hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "doc_mode_op(quirks, chrome) is LimitedQuirks/1 after "
                 "HTML 4.01 Transitional doctype (got %llu)",
                 (unsigned long long)cq);
        check(cq == QUIRKS_LIMITED, label);
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED,
              "limited-fixture parse keeps chrome scripting Enabled");
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_ENABLED,
              "chrome limited load leaves page's modes pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (modes and counts snapshotted immediately before — leg 4/5
    //    legitimately re-parsed both documents, so leg-1 pins on
    //    chrome nodes are stale here).
    {
        uint64_t page_nodes_now = hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes_now = hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_UNKNOWN) == 0 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_UNKNOWN) == 0 &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_UNKNOWN) == 0,
              "doc_mode_op with unknown doc_id answers all-zeros");
        check(hokka_doc_mode_op(99, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(99, DOC_CHROME) == 0,
              "doc_mode_op with unknown op answers 0");
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 1 &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == QUIRKS_LIMITED &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 1 &&
              hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0) == page_nodes_now &&
              hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0) == chrome_nodes_now,
              "unknown-doc/op doc_mode_op mutates no mode and no nodes");
    }

    // 7. Routed reset closes the named document back to the Engine
    //    defaults (NoQuirks/Disabled — batch 31 restamps scripting
    //    in dom_reset, mirroring the quirks stamp); the survivor is
    //    pinned. The js_enabled arming flag is host config like
    //    preferred_dark, not cleared state: it stands pinned at its
    //    armed value (1, from leg 4) across the reset, and the
    //    reload leg re-arms it off through the legacy setter first,
    //    exactly as a host shell would.
    {
        (void)hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_DISABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 1,
              "page modes are the Engine defaults after routed reset (arming stands)");
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == QUIRKS_LIMITED &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == SCRIPTING_ENABLED &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 1,
              "page reset leaves chrome's modes pinned");
        (void)hokka_doc_select(DOC_PAGE);
        hokka_set_js_enabled(0);
        (void)legacy_load(kDefaultHtml);
        check(hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == SCRIPTING_DISABLED &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == QUIRKS_NONE,
              "default-fixture reload after reset parses Disabled/NoQuirks");
        check(hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0) > 0,
              "chrome document itself survives the page reset + reload");
    }

    // 8. Legacy pins: the batch-29 viewport pair and the batch-30
    //    root font read are untouched by the new read (page width
    //    still answers its stamped 800.0; default root stands).
    {
        ViewportSize_g vp = hokka_viewport_op(DOC_PAGE);
        check(vp.width_px_g == 800.0f,
              "legacy viewport_op(page) still answers the stamped width (pinned)");
        check(hokka_root_font_size_op(DOC_PAGE) == 16.0f,
              "legacy root_font_size_op(page) still answers the default (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
