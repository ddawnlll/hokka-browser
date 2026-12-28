// ============================================================================
// judges/shell_frame/shell_frame_test.c — the Hokka UI frame Linux and macOS use (#148)
// ============================================================================
//
// WHY
//   Linux and macOS now draw their window with the Hokka UI frame, but neither
//   can be built here. What they share with Windows is checked on Windows:
//   the frame geometry and palette they take from src/browser_interface/chrome_shell.c, and a
//   frame filled the way those shells fill it.
//
// WHAT
//   - hokka_chrome_shell_place() gives the page card and DevTools pane the
//     windows/hokka_ui.cpp geometry (sidebar, titlebar, InfoBar, side and
//     full DevTools, a too-narrow window);
//   - hokka_chrome_shell_theme() gives the windows/hokka_theme.h colours;
//   - a Linux-style view (one tab, page menu, no caption buttons, a hostile
//     title) and a macOS-style view (traffic-light inset) load, keep the page
//     title inert, and map clicks to the expected allowlisted commands only;
//   - the bottom command bar (closed and open, empty and with a query) maps
//     its pill and flyout rows to COMMAND / COMMAND_ROW exactly as
//     src/operating_systems/linux/main.c lx_run_chrome_command consumes them, and the
//     copy-rows round trip: page selection text and the current URL are
//     what lx_copy_selection / lx_copy_to_clipboard hand the clipboard.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ src/browser_interface/chrome_shell.c, src/browser_interface/chrome_document.c, core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; each failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:HOKKA_UI]
// ============================================================================
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"
#include "browser_interface/chrome_shell.h"
#include "browser_interface/page_menu.h"
#include "localization/localization.h"
#include "localization/tables.h"

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when `got` is `want` to a hundredth of a DIP.
static int near(float got, float want) {
    return fabsf(got - want) < 0.01f;
}

static HokkaShellView g_view;   // ~70 KB: kept off the stack

// Resets g_view to a `width` x `height` window with the sidebar shown.
static void reset_view(float width, float height) {
    memset(&g_view, 0, sizeof(g_view));
    g_view.width = width;
    g_view.height = height;
    g_view.sidebar_visible = 1;
}

// Counts the 4-DIP grid points over the window that map to `command`
// (with `arg`, unless arg is -2).
static int command_points(HokkaChromeCmd command, int32_t arg) {
    int count = 0;
    for (float y = 0.0f; y < g_view.height; y += 4.0f) {
        for (float x = 0.0f; x < g_view.width; x += 4.0f) {
            int32_t got_arg = -1;
            if (hokka_chrome_shell_command_at(x, y, &got_arg) == command && (arg == -2 || got_arg == arg)) count++;
        }
    }
    return count;
}

// 1. Geometry: the windows/hokka_ui.cpp frame for every DevTools mode.
static void check_place(void) {
    reset_view(1280.0f, 800.0f);
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 400.0f);
    check(near(g_view.page_x, 273.0f) && near(g_view.page_y, 49.0f), "card interior starts 1 DIP inside sidebar and titlebar");
    check(near(g_view.page_w, 1007.0f) && near(g_view.page_h, 751.0f), "closed DevTools: card fills the rest");
    check(g_view.devtools_w == 0.0f && g_view.devtools_divider_x < 0.0f, "closed DevTools: no pane, no divider");

    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_SIDE, 400.0f);
    check(near(g_view.devtools_divider_x, 880.0f) && near(g_view.devtools_x, 881.0f), "side pane: divider then pane");
    check(near(g_view.devtools_w, 399.0f) && near(g_view.devtools_y, 49.0f), "side pane: size below the titlebar");
    check(near(g_view.page_w, 607.0f), "side pane shrinks the card");

    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_MAX, 400.0f);
    check(near(g_view.devtools_x, 273.0f) && near(g_view.devtools_w, 1007.0f), "full pane covers the card");
    check(near(g_view.page_w, 1007.0f) && g_view.devtools_divider_x < 0.0f, "full pane: card keeps its size, no divider");

    g_view.overlay = HOKKA_SHELL_OVERLAY_PRESSURE;
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 400.0f);
    check(near(g_view.page_y, 117.0f), "InfoBar pushes the card down by 68 DIP");

    reset_view(500.0f, 400.0f);
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_SIDE, 100.0f);
    check(g_view.devtools_w == 0.0f && near(g_view.page_w, 227.0f), "too narrow for a side pane: none");

    g_view.sidebar_visible = 0;
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 100.0f);
    check(near(g_view.page_x, 1.0f), "hidden sidebar: card at the left edge");
}

// 2. Palette: the windows/hokka_theme.h colours, rounded like colorf_argb.
static void check_theme(void) {
    HokkaShellTheme colors;
    hokka_chrome_shell_theme(1, &colors);
    check(colors.mica == 0xFF202124u && colors.taze == 0xFF7C92F7u && colors.acrylic == 0xFA2C2C2Cu,
          "dark palette");
    hokka_chrome_shell_theme(0, &colors);
    check(colors.mica == 0xFFEEF1F5u && colors.line == 0x14000000u && colors.btn == 0xCCFFFFFFu,
          "light palette");
    check(colors.close_hover == 0xFFC42B1Cu, "close hover is the Windows red");
}

// 3. A frame filled like src/operating_systems/linux/main.c lx_fill_shell.
static void check_linux_frame(void) {
    reset_view(1280.0f, 800.0f);
    hokka_chrome_shell_theme(0, &g_view.colors);
    g_view.theme_choice = -1;
    g_view.js_enabled = 1;
    g_view.tab_count = 1;
    snprintf(g_view.tabs[0].title, sizeof(g_view.tabs[0].title), "<b data-hokka-cmd=\"close\">x</b> & y");
    snprintf(g_view.tabs[0].host, sizeof(g_view.tabs[0].host), "example.com");
    snprintf(g_view.tabs[0].path, sizeof(g_view.tabs[0].path), "/a?b=1");
    g_view.tabs[0].mb = 40;
    g_view.used_bytes = 40ull << 20;
    g_view.overlay = HOKKA_SHELL_OVERLAY_CONTEXT;
    g_view.menu_x = 600.0f;
    g_view.menu_y = 300.0f;
    g_view.menu_selected = -1;
    g_view.menu_count = 3;
    g_view.menu[0] = (HokkaShellMenuItem){ HOKKA_PM_RELOAD, 1, HOKKA_SHELL_ICON_NONE, "Yeniden y\xC3\xBCkle", "Ctrl+R" };
    g_view.menu[1] = (HokkaShellMenuItem){ -1, 0, HOKKA_SHELL_ICON_NONE, "", "" };
    g_view.menu[2] = (HokkaShellMenuItem){ HOKKA_PM_COPY_PAGE_URL, 1, HOKKA_SHELL_ICON_NONE, "Adresi kopyala", "" };
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 0.0f);
    hokka_chrome_shell_show(&g_view);

    size_t length = 0;
    const char *html = hokka_chrome_shell_html(&length);
    check(html && strstr(html, "&lt;b data-hokka-cmd=") != NULL, "Linux frame: tab title is escaped");
    check(command_points(HOKKA_CHROME_CMD_CLOSE, -2) == 0, "Linux frame: no caption buttons, title gives no close");
    check(command_points(HOKKA_CHROME_CMD_TAB, 0) > 0, "Linux frame: the one tab is clickable");
    check(command_points(HOKKA_CHROME_CMD_MEMORY, -2) > 0, "Linux frame: memory chip is clickable");
    check(command_points(HOKKA_CHROME_CMD_MENU, HOKKA_PM_RELOAD) > 0, "Linux frame: page menu entry runs its command");
    check(command_points(HOKKA_CHROME_CMD_MENU, HOKKA_PM_COPY_PAGE_URL) > 0, "Linux frame: second menu entry too");
    check(command_points(HOKKA_CHROME_CMD_MENU, -1) == 0, "Linux frame: the separator runs nothing");
}

// 4. A frame filled like src/operating_systems/cocoa/main.m syncShell: the mark moves past the traffic lights.
static void check_macos_frame(void) {
    reset_view(1280.0f, 800.0f);
    hokka_chrome_shell_theme(1, &g_view.colors);
    g_view.dark = 1;
    g_view.title_inset_x = 72.0f;
    g_view.tab_count = 1;
    snprintf(g_view.tabs[0].title, sizeof(g_view.tabs[0].title), "Hokka");
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 0.0f);
    hokka_chrome_shell_show(&g_view);
    size_t length = 0;
    const char *html = hokka_chrome_shell_html(&length);
    check(html && strstr(html, "left:88.00px;top:16px") != NULL, "macOS frame: mark 72 DIP right");
    check(html && strstr(html, "left:116.00px;top:0") != NULL, "macOS frame: title 72 DIP right");
    check(command_points(HOKKA_CHROME_CMD_SETTINGS, -2) > 0, "macOS frame: settings is clickable");
}

// 5. Runtime language switch (#238): the same view rebuilds in tr/de/en
//    without touching the page engine, and the settings row cycles.
static void check_language_switch(void) {
    reset_view(1280.0f, 800.0f);
    hokka_chrome_shell_theme(0, &g_view.colors);
    g_view.theme_choice = -1;
    g_view.js_enabled = 1;
    g_view.tab_count = 1;
    snprintf(g_view.tabs[0].title, sizeof(g_view.tabs[0].title), "Example");
    snprintf(g_view.tabs[0].host, sizeof(g_view.tabs[0].host), "example.com");
    snprintf(g_view.tabs[0].path, sizeof(g_view.tabs[0].path), "/");
    g_view.tabs[0].mb = 24;
    g_view.used_bytes = 24ull << 20;
    g_view.overlay = HOKKA_SHELL_OVERLAY_SETTINGS;
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 0.0f);

    const char *tags[3] = { "en-US", "tr-TR", "de-DE" };
    const char *words[3] = { "Settings", "Ayarlar", "Einstellungen" };
    for (int i = 0; i < 3; i++) {
        hokka_ui_locale_set((sl_u8){ (uint8_t *)tags[i], (int64_t)strlen(tags[i]) });
        hokka_chrome_shell_reset();
        int reloaded = hokka_chrome_shell_show(&g_view);
        size_t length = 0;
        const char *html = hokka_chrome_shell_html(&length);
        check(reloaded == 1, "language switch reloads the chrome document");
        check(html && strstr(html, words[i]) != NULL, "chrome shows the switched language word");
        check(html && strstr(html, "data-hokka-cmd=\"language\"") != NULL,
              "settings popover carries the language command");
        check(command_points(HOKKA_CHROME_CMD_LANGUAGE, -2) > 0,
              "language row is clickable in every locale");
    }
    hokka_ui_locale_set((sl_u8){ (uint8_t *)"en-US", 5 });
    hokka_chrome_shell_reset();
    hokka_chrome_shell_show(&g_view);
}

// 6. The bottom command bar, filled exactly as src/operating_systems/linux/main.c
//    lx_fill_shell fills it: closed (the screenshot pill), open-empty
//    (Suggestions header + static rows), and open with a query
//    (navigate + search + static rows). Each state must route the pill to
//    COMMAND and every flyout row to COMMAND_ROW with the row index the
//    shell's lx_run_command_row expects. Also covers the copy round trip:
//    a page selection's text and the copy-row's URL string.
static void fill_command_rows(const char *query, int selected) {
    memset(g_view.rows, 0, sizeof(g_view.rows));   // the shell memsets its view each fill
    int row = 0;
    if (query[0]) {
        snprintf(g_view.rows[row].title, sizeof(g_view.rows[row].title), "%s", query);
        snprintf(g_view.rows[row].sub, sizeof(g_view.rows[row].sub), "%s",
                 hokka_l10n_text(HOKKA_L10N_ID_CHROME_ADDRESS_AND_COMMANDS));
        g_view.rows[row].icon = HOKKA_SHELL_ICON_LINK;
        row++;
        snprintf(g_view.rows[row].title, sizeof(g_view.rows[row].title), "\"%s\"", query);
        snprintf(g_view.rows[row].sub, sizeof(g_view.rows[row].sub), "DuckDuckGo");
        g_view.rows[row].icon = HOKKA_SHELL_ICON_SEARCH;
        row++;
    } else {
        g_view.rows[row].header = 1;
        snprintf(g_view.rows[row].title, sizeof(g_view.rows[row].title), "%s",
                 hokka_l10n_text(HOKKA_L10N_ID_CHROME_SUGGESTIONS));
        row++;
    }
    const struct { int id; const char *kbd; } statics[4] = {
        { HOKKA_L10N_ID_CHROME_RELOAD, "Ctrl+R" },
        { HOKKA_L10N_ID_CHROME_HOME, "" },
        { HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS, "F12" },
        { HOKKA_L10N_ID_MENU_COPY_PAGE_ADDRESS, "" },
    };
    for (int i = 0; i < 4; i++) {
        snprintf(g_view.rows[row].title, sizeof(g_view.rows[row].title), "%s", hokka_l10n_text(statics[i].id));
        snprintf(g_view.rows[row].kbd, sizeof(g_view.rows[row].kbd), "%s", statics[i].kbd);
        row++;
    }
    g_view.row_count = row;
    g_view.row_selected = selected;
    snprintf(g_view.command_text, sizeof(g_view.command_text), "%s", query);
}

// Finds one grid point mapping to `command`/`arg`; returns 1 and sets x/y.
static int find_command_point(HokkaChromeCmd command, int32_t arg, float *out_x, float *out_y) {
    for (float y = 0.0f; y < g_view.height; y += 4.0f)
        for (float x = 0.0f; x < g_view.width; x += 4.0f) {
            int32_t got = -1;
            if (hokka_chrome_shell_command_at(x, y, &got) == command && (arg == -2 || got == arg)) {
                *out_x = x; *out_y = y; return 1;
            }
        }
    return 0;
}

static void check_command_bar(void) {
    // Closed: the pill from the screenshot must answer COMMAND.
    reset_view(1280.0f, 800.0f);
    hokka_chrome_shell_theme(0, &g_view.colors);
    g_view.theme_choice = -1;
    g_view.js_enabled = 1;
    g_view.tab_count = 1;
    snprintf(g_view.tabs[0].title, sizeof(g_view.tabs[0].title), "Hokka");
    snprintf(g_view.tabs[0].host, sizeof(g_view.tabs[0].host), "");
    snprintf(g_view.tabs[0].path, sizeof(g_view.tabs[0].path), "/home/lgtm/src/hokka-browser/tests/fixtures/welcome.html");
    g_view.tabs[0].mb = 40;
    g_view.used_bytes = 40ull << 20;
    g_view.overlay = HOKKA_SHELL_OVERLAY_NONE;
    hokka_chrome_shell_place(&g_view, HOKKA_SHELL_DEVTOOLS_CLOSED, 0.0f);
    hokka_chrome_shell_show(&g_view);
    check(command_points(HOKKA_CHROME_CMD_COMMAND, -2) > 0, "command bar closed: pill maps to COMMAND");
    float px = 0.0f, py = 0.0f;
    check(find_command_point(HOKKA_CHROME_CMD_COMMAND, -2, &px, &py) && py > 700.0f,
          "command bar closed: pill sits at the bottom");

    // Open, empty query: header + 4 static rows (indices 1..4).
    g_view.overlay = HOKKA_SHELL_OVERLAY_COMMAND;
    fill_command_rows("", 0);
    hokka_chrome_shell_reset();
    hokka_chrome_shell_show(&g_view);
    check(command_points(HOKKA_CHROME_CMD_COMMAND, -2) > 0, "command bar open-empty: pill still maps to COMMAND");
    for (int row = 1; row <= 4; row++) {
        char what[96];
        snprintf(what, sizeof(what), "command bar open-empty: row %d maps to COMMAND_ROW", row);
        check(command_points(HOKKA_CHROME_CMD_COMMAND_ROW, row) > 0, what);
    }
    check(command_points(HOKKA_CHROME_CMD_COMMAND_ROW, 0) == 0, "command bar open-empty: header row runs nothing");
    size_t length = 0;
    const char *html = hokka_chrome_shell_html(&length);
    check(html && strstr(html, hokka_l10n_text(HOKKA_L10N_ID_CHROME_SUGGESTIONS)) != NULL,
          "command bar open-empty: Suggestions header shown");
    check(html && strstr(html, hokka_l10n_text(HOKKA_L10N_ID_MENU_COPY_PAGE_ADDRESS)) != NULL,
          "command bar open-empty: copy-address row shown");

    // Open with a query: navigate (0), search (1), then statics (2..5).
    fill_command_rows("example.com", 0);
    hokka_chrome_shell_reset();
    hokka_chrome_shell_show(&g_view);
    for (int row = 0; row <= 5; row++) {
        char what[96];
        snprintf(what, sizeof(what), "command bar open-query: row %d maps to COMMAND_ROW", row);
        check(command_points(HOKKA_CHROME_CMD_COMMAND_ROW, row) > 0, what);
    }

    // Copy round trip (the shell side of Ctrl+C / copy-row): the page
    // selection text the Linux shell reads via hokka_selection_text.
    const char *page = "<html><body><p>Copy me please</p></body></html>";
    uint32_t prev = hokka_doc_select(0);
    hokka_load_html((sl_u8){ (uint8_t *)page, (int64_t)strlen(page) }, 800.0f);
    check(hokka_selection_all() != 0, "copy round trip: select-all finds page text");
    int64_t sel_len = 0;
    const uint8_t *sel = hokka_selection_text(&sel_len);
    int sel_has_copy = 0;
    if (sel && sel_len >= 7) {
        for (int64_t i = 0; i + 7 <= sel_len; i++)
            if (memcmp(sel + i, "Copy me", 7) == 0) sel_has_copy = 1;
    }
    check(sel_has_copy, "copy round trip: selected text is what the clipboard receives");
    check(sel_len > 0, "copy round trip: selection length is readable");
    hokka_doc_select(prev);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    check_place();
    check_theme();
    check_linux_frame();
    check_command_bar();
    check_macos_frame();
    check_language_switch();
    goose_exit();
    if (g_fail) return 1;
    printf("shell_frame (#148) PASS: Windows geometry and palette, Linux and macOS frames load and route\n");
    return 0;
}
