// ============================================================================
// judges/devtools_html/devtools_html_test.c — DevTools markup stays inert (#201)
// ============================================================================
//
// WHY
//   DevTools now draws as markup inside the privileged chrome document
//   (host/devtools_html.c). Console, DOM and network text come from the web
//   page. If any of it reached the markup unescaped, a page could add an
//   element with a data-hokka-cmd attribute and drive the browser chrome.
//
// WHAT
//   Logs a console message and source made of hostile markup, renders the
//   Konsol panel as markup and checks:
//   - the markup holds the text escaped and no raw tag or command from it;
//   - loaded as a chrome document, no point of the pane maps to a command;
//   - it prints the markup size and the load time.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ host/devtools_html.c, host/chrome_shell.c, host/devtools_ui.c
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; each failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:HOKKA_UI] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "chrome_shell.h"
#include "devtools_html.h"
#include "shaper.h"

static int g_failed;

// Prints `what` and marks the run failed when `ok` is false.
static void check(int ok, const char *what) {
    if (!ok) {
        printf("devtools_html FAIL: %s\n", what);
        g_failed = 1;
    }
}

// True if the first `n` bytes of `hay` contain `needle`.
static int contains(const char *hay, size_t n, const char *needle) {
    size_t k = strlen(needle);
    for (size_t i = 0; i + k <= n; i++) {
        if (memcmp(hay + i, needle, k) == 0) return 1;
    }
    return 0;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    // 1. A console entry whose text and source are hostile markup.
    HokkaDevTools *dt = hokka_devtools_create();
    check(dt != NULL, "devtools state");
    if (!dt) return 1;
    hokka_devtools_add_log(dt, HOKKA_DT_LOG_ERROR,
                           "<div data-hokka-cmd=\"close\">x</div> & <script>", "<b data-hokka-cmd=\"memory\">", 7, "");
    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    ui.panel = HOKKA_DT_PANEL_KONSOL;

    // 2. The markup keeps the text but none of its tags.
    const float w = 900.0f, h = 600.0f;
    size_t len = 0;
    const char *markup = hokka_devtools_html(&ui, dt, w, h, 1, &len);
    check(markup != NULL && len > 0, "markup built");
    if (!markup) return 1;
    // The words stay as text; only a raw '<' would make them markup.
    check(!contains(markup, len, "<div data-hokka-cmd") && !contains(markup, len, "<b data-hokka-cmd"),
          "page text added a chrome command element");
    check(!contains(markup, len, "<script"), "page text added a raw tag");
    check(contains(markup, len, "&lt;div"), "page text is escaped, not dropped");

    // 3. Loaded as the chrome document, no point of the pane is a command.
    double t0 = hokka_monotonic_us();
    hokka_chrome_shell_show_pane(markup, len, w, h, 0xFF202020u);
    double load_ms = (hokka_monotonic_us() - t0) / 1000.0;
    int commands = 0;
    for (float y = 2.0f; y < h; y += 6.0f) {
        for (float x = 2.0f; x < w; x += 6.0f) {
            int32_t arg = 0;
            if (hokka_chrome_shell_command_at(x, y, &arg) != HOKKA_CHROME_CMD_NONE) commands++;
        }
    }
    check(commands == 0, "a point of the DevTools pane maps to a chrome command");

    hokka_devtools_destroy(dt);
    if (g_failed) return 1;
    printf("devtools_html (#201) PASS: Konsol markup %zu bytes, escaped page text, no commands, load %.2f ms\n",
           len, load_ms);
    return 0;
}
