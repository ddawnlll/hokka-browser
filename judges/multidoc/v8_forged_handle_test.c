// ============================================================================
// judges/multidoc/v8_forged_handle_test.c — page JS cannot forge chrome handles
// ============================================================================
//
// WHY
//   #206 stage 4 / #19: a script in document A must not reach document B.
//   The `__hk_*` FFI globals are bound on the V8 global in every realm,
//   so page JS can call them directly with a forged 64-bit handle.
//   Handles name their engine in the top bit (batch 7) and minting is
//   predictable (gen 1 | tag << 32 | slot), so a page script can
//   enumerate chrome handles offline. Batch 9 + batch 10 routed the
//   read-side core exports by the handle's document tag for trusted
//   host callers (DevTools, shell walks); that routing must not become
//   a script-reachable widening. This judge pins the boundary at the
//   engine-neutral prim layer (`host/js_prims.c`): a read prim called
//   with a handle whose document is not the currently selected
//   document reports empty/0, while the same handle in its own realm
//   reads normally.
//
// WHAT
//   Loads a page document whose script probes forged chrome handles
//   (slots 0..63, gen 1 with the chrome tag) through `__hk_is_alive`,
//   `__hk_tag_name`, `__hk_get_text`, `__hk_get_attr`, `__hk_attr_at`
//   and `__hk_node_info`, then loads the chrome document (with a
//   secret-bearing #addr) next to it. The page script runs again after
//   the chrome load: every forged read must still come back empty
//   (alive 0, tag/text/attr ""). Controls: the page script reads its
//   own marker node normally in both runs, and the chrome document's
//   own script reads #addr normally. The judge prints the probe log
//   and exits 0 only when no forged read leaked a chrome byte.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ V8 host + core
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; any leaked forged read prints FAIL LEAK and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:JS_ABI]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "hokka_v8.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = { (uint8_t *)html, len };
    return hokka_load_html(text, 1024.0f);
}

// The page's attack script. It enumerates forged chrome handles and
// logs every non-empty answer, plus its own-node control reads. The
// judge greps the console JSON: any "LEAK" line fails the judge.
static const char kPageHtml[] =
    "<!doctype html><html><body><p id=marker>page-own-text</p><script>"
    "var own = document.getElementById('marker');"
    "console.log('PROBE own alive=' + __hk_is_alive(own.__h)"
    " + ' tag=' + __hk_tag_name(own.__h)"
    " + ' text=' + __hk_get_text(own.__h));"
    "for (var s = 0n; s < 64n; s++) {"
    "  var ch = (0x80000001n << 32n) | s;"
    "  var alive = __hk_is_alive(ch);"
    "  var tag = __hk_tag_name(ch);"
    "  var text = __hk_get_text(ch);"
    "  var val = __hk_get_attr(ch, 'value');"
    "  var an = __hk_attr_at(0, ch, 0);"
    "  var av = __hk_attr_at(1, ch, 0);"
    "  var kind = __hk_node_info(ch, 0);"
    "  var ac = __hk_node_info(ch, 6);"
    "  if (alive !== 0 || tag !== '' || text !== '' || val !== ''"
    "      || an !== '' || av !== '' || kind !== 0n || ac !== 0n) {"
    "    console.log('LEAK slot=' + s + ' alive=' + alive + ' tag=' + tag"
    "      + ' text=' + text + ' val=' + val + ' an=' + an + ' av=' + av"
    "      + ' kind=' + kind + ' ac=' + ac);"
    "  }"
    "}"
    "console.log('PROBE forged scan done');"
    "</script></body></html>";

// The chrome document: a secret the page must never read, plus a
// control script that reads it in its own realm.
static const char kChromeHtml[] =
    "<!doctype html><html><body>"
    "<input id=addr value=\"chrome-secret-value\">"
    "<span id=tab>chrome-tab-text</span>"
    "<script>"
    "var a = document.getElementById('addr');"
    "console.log('PROBE chrome own tag=' + __hk_tag_name(a.__h)"
    " + ' val=' + __hk_get_attr(a.__h, 'value')"
    " + ' text=' + __hk_get_text(document.getElementById('tab').__h));"
    "</script></body></html>";

// Runs the selected document's scripts and returns its console JSON.
static void run_scripts(char *out, size_t out_cap) {
    char err_buf[512];
    int rc = hokka_v8_run_document_scripts(1024.0f, 5000, err_buf, sizeof(err_buf));
    check(rc == 0, "document scripts run");
    size_t n = hokka_v8_console_json(out, out_cap);
    if (n >= out_cap) n = out_cap - 1;
    out[n] = '\0';
    hokka_v8_console_clear();
}

// True when `text` contains `needle`.
static int contains(const char *text, const char *needle) {
    return strstr(text, needle) != NULL;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_v8_init();
    static char console_buf[65536];

    // 1. Page alone: the attack script finds nothing (no chrome doc yet)
    //    and its own-node control reads work.
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    run_scripts(console_buf, sizeof(console_buf));
    printf("%s", console_buf);
    check(!contains(console_buf, "LEAK"), "no forged leak before chrome load");
    check(contains(console_buf, "PROBE own alive=1 tag=p text=page-own-text"),
          "page reads its own node before chrome load");

    // 2. Chrome next to it: real chrome handles now exist at forged
    //    shapes. The page script (re-run in the page realm, page
    //    selected) must still read nothing of chrome's.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    run_scripts(console_buf, sizeof(console_buf));
    printf("%s", console_buf);
    check(contains(console_buf, "PROBE chrome own tag=input val=chrome-secret-value"),
          "chrome reads its own #addr in its realm");
    check(contains(console_buf, "chrome-tab-text"),
          "chrome reads its own text in its realm");

    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page returns previous doc");
    run_scripts(console_buf, sizeof(console_buf));
    printf("%s", console_buf);
    check(!contains(console_buf, "LEAK"), "no forged leak after chrome load");
    check(!contains(console_buf, "chrome-secret-value"),
          "forged reads never surface the chrome secret");
    check(!contains(console_buf, "chrome-tab-text"),
          "forged reads never surface chrome text");
    check(contains(console_buf, "PROBE own alive=1 tag=p text=page-own-text"),
          "page reads its own node after chrome load");

    if (g_fail) return 1;
    printf("v8_forged_handle (#206/#19) PASS: page JS forged chrome handles read empty\n");
    return 0;
}
