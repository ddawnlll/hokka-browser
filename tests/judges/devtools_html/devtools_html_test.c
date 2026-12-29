// ============================================================================
// judges/devtools_html/devtools_html_test.c — DevTools markup stays inert (#201)
// ============================================================================
//
// WHY
//   DevTools now draws as markup inside the privileged chrome document
//   (host/devtools_html.c). Console, DOM and network text come from the web
//   page. If any of it reached the markup unescaped, a page could add an
//   element with a data-hokka-command attribute and drive the browser chrome.
//
// WHAT
//   Logs a console message and source made of hostile markup, renders the
//   Konsol panel as markup and checks:
//   - the markup holds the text escaped and no raw tag or command from it;
//   - loaded as a chrome document, no point of the pane maps to a command;
//   - every panel rebuilt and reloaded again adds no image to the core's
//     table (its SVG icons and strokes reuse their rasters);
//   - it prints the markup size and the load time.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ host/devtools_html.c, src/browser/ui/ui_shell.c, src/developer_tools/ui.c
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
#include "engine/images/decoder.h"
#include "browser/ui/ui_shell.h"
#include "developer_tools/html_view.h"
#include "engine/text/shaper.h"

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
                           "<div data-hokka-command=\"close\">x</div> & <script>", "<b data-hokka-command=\"memory\">", 7, "");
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
    check(!contains(markup, len, "<div data-hokka-command") && !contains(markup, len, "<b data-hokka-command"),
          "page text added a chrome command element");
    check(!contains(markup, len, "<script"), "page text added a raw tag");
    check(contains(markup, len, "&lt;div"), "page text is escaped, not dropped");
    check(contains(markup, len, "&lt;script&gt;") && contains(markup, len, "&amp;"),
          "every markup character of the page text is escaped");
    check(!contains(markup, len, "<b"), "page source text added a raw tag");

    // 3. Loaded as the chrome document, no point of the pane is a command.
    double t0 = hokka_monotonic_us();
    hokka_ui_shell_show_pane(markup, len, w, h, 0xFF202020u);
    double load_ms = (hokka_monotonic_us() - t0) / 1000.0;
    int commands = 0;
    for (float y = 2.0f; y < h; y += 6.0f) {
        for (float x = 2.0f; x < w; x += 6.0f) {
            int32_t arg = 0;
            if (hokka_ui_shell_command_at(x, y, &arg) != HOKKA_BROWSER_UI_CMD_NONE) commands++;
        }
    }
    check(commands == 0, "a point of the DevTools pane maps to a chrome command");

    // 4. Each panel, built and loaded three times: the third round must find
    //    every SVG raster already in the image table.
    uint32_t images_after_round[3] = {0, 0, 0};
    double slowest_ms = 0.0;
    size_t largest_len = 0;
    for (int round = 0; round < 3; round++) {
        for (int panel = 0; panel < HOKKA_DT_PANEL_COUNT; panel++) {
            ui.panel = (HokkaDevToolsPanel)panel;
            size_t panel_len = 0;
            const char *panel_markup = hokka_devtools_html(&ui, dt, w, h, 1, &panel_len);
            double started = hokka_monotonic_us();
            if (panel_markup) hokka_ui_shell_show_pane(panel_markup, panel_len, w, h, 0xFF202020u);
            double took_ms = (hokka_monotonic_us() - started) / 1000.0;
            if (round == 2 && took_ms > slowest_ms) slowest_ms = took_ms;
            if (panel_len > largest_len) largest_len = panel_len;
        }
        HokkaImageStats stats;
        hokka_image_stats(&stats);
        images_after_round[round] = stats.table_count;
    }
    check(images_after_round[2] == images_after_round[1], "reloading DevTools grows the image table");
    check(images_after_round[2] > 0, "DevTools icons rasterize as SVG");

    hokka_devtools_destroy(dt);
    if (g_failed) return 1;
    printf("devtools_html (#201) PASS: Konsol markup %zu bytes, escaped page text, no commands, load %.2f ms, "
           "%u images stable over reloads, slowest panel %zu bytes / %.2f ms\n",
           len, load_ms, images_after_round[2], largest_len, slowest_ms);
    return 0;
}
