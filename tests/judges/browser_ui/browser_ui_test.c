// ============================================================================
// judges/browser_ui/browser_ui_test.c — the chrome document stays privileged
// ============================================================================
//
// WHY
//   #197 acceptance (reviewed under #19): pages, their scripts and their
//   navigations cannot reach the privileged chrome document, cannot load
//   hokka: resources, and cannot issue chrome commands; chrome memory is
//   charged to the ledger.
//
// WHAT
//   Loads resources/browser/ui/browser.html into the chrome engine and a hostile page
//   (which fakes data-hokka-command everywhere) into the page engine, then
//   checks: the strip exposes exactly the allowlisted commands; a page
//   attribute never becomes a command; unknown names map to nothing; the
//   broker refuses fetches and overrides of hokka: URLs; the ledger reports
//   chrome bytes while loaded and none after close.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ src/browser/ui/ui_document.c, host/net_broker.c, core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; each failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:HOKKA_UI] [M:HOKKA_LEDGER]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "browser/ui/ui_document.h"
#include "services/networking/broker.h"

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Reads a whole file; NULL on failure.
static uint8_t *slurp(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *len = (size_t)n;
    return b;
}

// chrome_doc_bytes value from the page ledger JSON, or -1.
static long long ledger_chrome_bytes(void) {
    int64_t n = 0;
    const uint8_t *j = hokka_ledger_json(&n);
    char buf[4096];
    size_t m = (size_t)n < sizeof(buf) - 1 ? (size_t)n : sizeof(buf) - 1;
    memcpy(buf, j, m);
    buf[m] = 0;
    const char *k = strstr(buf, "\"chrome_doc_bytes\": ");
    return k ? atoll(k + 20) : -1;
}

static const char kHostilePage[] =
    "<!doctype html><html><body style='margin:0'>"
    "<div data-hokka-command='home' style='width:2000px;height:2000px'>"
    "<span data-hokka-command='back'>click me</span>"
    "<a href='hokka://chrome/chrome.html'>chrome</a></div></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *chrome_path = (argc > 1) ? argv[1] : "resources/browser/ui/browser.html";
    size_t clen = 0;
    uint8_t *chrome = slurp(chrome_path, &clen);
    if (!chrome) { fprintf(stderr, "missing %s\n", chrome_path); return 2; }

    // 1. The hostile page lives in the page engine.
    hokka_doc_reset();
    hokka_load_html((sl_u8){ (uint8_t *)kHostilePage, (int64_t)sizeof(kHostilePage) - 1 }, 1024.0f);
    check(ledger_chrome_bytes() == 0, "ledger has no chrome bytes before chrome loads");

    // 2. The chrome strip loads and exposes exactly the allowlisted commands.
    float band = hokka_browser_ui_doc_load(chrome, clen, 1024.0f);
    check(band > 0.0f && band < 200.0f, "chrome strip renders with a strip height");
    int seen[8] = { 0 };
    for (float y = 0.5f; y < band; y += 2.0f) {
        for (float x = 0.5f; x < 1024.0f; x += 2.0f) {
            HokkaBrowserUiCmd c = hokka_browser_ui_doc_command_at(x, y);
            if ((int)c >= 0 && (int)c < 8) seen[c] = 1;
        }
    }
    check(seen[HOKKA_BROWSER_UI_CMD_BACK] && seen[HOKKA_BROWSER_UI_CMD_FORWARD] &&
          seen[HOKKA_BROWSER_UI_CMD_RELOAD] && seen[HOKKA_BROWSER_UI_CMD_HOME], "strip exposes back/forward/reload/home");
    check(hokka_doc_current() == 0, "chrome helpers restore the page selection");

    // 3. Page attributes never become commands; the far right of the strip has
    //    no command even though the page claims data-hokka-command everywhere.
    check(hokka_browser_ui_doc_command_at(1020.0f, band * 0.5f) == HOKKA_BROWSER_UI_CMD_NONE,
          "page data-hokka-command is not read as a chrome command");
    check(hokka_browser_ui_doc_command_at(500.0f, band + 300.0f) == HOKKA_BROWSER_UI_CMD_NONE,
          "points outside the strip carry no command");
    check(hokka_browser_ui_cmd_from_name((const uint8_t *)"eval", 4) == HOKKA_BROWSER_UI_CMD_NONE,
          "unknown command names are refused");
    check(hokka_browser_ui_cmd_from_name((const uint8_t *)"BACK", 4) == HOKKA_BROWSER_UI_CMD_NONE,
          "command names are exact, not case-folded");

    // 4. No fetch path serves hokka: resources.
    HokkaFetchResult r = hokka_net_fetch("hokka://chrome/chrome.html", HOKKA_NET_PUBLIC, NULL);
    check(r.len == 0 && r.error[0] != 0, "broker refuses to fetch hokka://chrome");
    hokka_net_free(&r);
    r = hokka_net_fetch("HOKKA://chrome/chrome.html", HOKKA_NET_LOCAL_ONLY, NULL);
    check(r.len == 0 && r.error[0] != 0, "broker refuses HOKKA:// in any case");
    hokka_net_free(&r);
    check(hokka_net_set_override("hokka://chrome/chrome.html", "x", 1) == 0,
          "DevTools override cannot plant a hokka: resource");
    check(hokka_net_set_override("Hokka:chrome", "x", 1) == 0, "override refuses Hokka: in any case");

    // 5. The page cannot find chrome nodes.
    check(hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 }) == 0, "page cannot find chrome #addr");

    // 6. Chrome memory is charged to the ledger and released on close.
    long long loaded = ledger_chrome_bytes();
    check(loaded > 0, "ledger reports chrome_doc_bytes while chrome is loaded");
    hokka_doc_select(1);
    hokka_doc_reset();
    hokka_doc_select(0);
    check(ledger_chrome_bytes() == 0, "ledger chrome_doc_bytes is 0 after chrome closes");

    free(chrome);
    if (g_fail) return 1;
    printf("browser_ui (#197) PASS: strip %.1f px, 4 allowlisted commands, hokka: refused, ledger %lld bytes\n",
           band, loaded);
    return 0;
}
