// ============================================================================
// judges/memory_panel/memory_panel_test.c — Hokka UI memory panel parity (#198)
// ============================================================================
//
// WHY
//   #198 moves the memory inspector into the chrome document. It must show
//   the numbers the native panel shows, and its cost must be reported (E23).
//
// WHAT
//   Feeds src/browser/ui/ui_document.c a fixed memory view (the struct the Windows shell
//   fills from the same HokkaUiState the native flyout draws) and checks:
//   - the panel's text holds every native string and number;
//   - the MB formatter matches windows/hokka_theme.h hokka_win_format_mb;
//   - the sleep button is an allowlisted command; closing restores the strip;
//   - the Semantic IR snapshot for screen readers has the roles and names;
//   - unchanged refreshes rebuild nothing, changed ones always do; closed
//     panels leave no dead nodes;
//   - it prints open/close latency and private-bytes growth over 200 cycles.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ src/browser/ui/ui_document.c, core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; each failed check prints one line and exits 1.
//   - Windows-only for the memory probe (psapi); the checks are portable.
//
// MONOGRAPH   [M:I10] [M:HOKKA_UI] [M:HOKKA_LEDGER]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <psapi.h>

#include "hokka_core.h"
#include "browser/ui/ui_document.h"
#include "base/localization/localization.h"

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

// textContent of the chrome #mem element, NUL-terminated in `out`.
static void panel_text(char *out, size_t cap) {
    uint32_t prev = hokka_doc_select(1);
    uint64_t mem = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"mem", 3 });
    int64_t n = 0;
    const uint8_t *t = mem ? hokka_dom_get_text(mem, &n) : NULL;
    size_t m = (t && n > 0) ? ((size_t)n < cap - 1 ? (size_t)n : cap - 1) : 0;
    if (m) memcpy(out, t, m);
    out[m] = 0;
    hokka_doc_select(prev);
}

// Private bytes of this process.
static uint64_t private_bytes(void) {
    PROCESS_MEMORY_COUNTERS_EX pmc = { 0 };
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
    return pmc.PrivateUsage;
}

// Expects hokka_browser_ui_format_mb(bytes) == want (hokka_win_format_mb's output).
static void check_fmt(uint64_t bytes, const char *want) {
    char got[32];
    hokka_browser_ui_format_mb(bytes, got, sizeof got);
    if (strcmp(got, want) != 0) { printf("FAIL format_mb(%llu) = \"%s\", want \"%s\"\n",
                                         (unsigned long long)bytes, got, want); g_fail = 1; }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    // The panel renders in the active catalog locale; pin Turkish here so
    // the historical parity strings below stay the specification (#238).
    hokka_l10n_set_locale("tr-TR");
    const char *chrome_path = (argc > 1) ? argv[1] : "resources/browser/ui/browser.html";
    size_t clen = 0;
    uint8_t *chrome = slurp(chrome_path, &clen);
    if (!chrome) { fprintf(stderr, "missing %s\n", chrome_path); return 2; }

    // 1. The formatter is the native one, case by case.
    check_fmt(48234496ULL, "46 MB");
    check_fmt(3355443ULL, "3.2 MB");
    check_fmt(51200ULL, "50 KB");
    check_fmt(512ULL, "0 MB");
    check_fmt(1073741824ULL, "1024 MB");

    // 2. A workload: foreground, live background, asleep with a core reason, on disk.
    float strip = hokka_browser_ui_doc_load(chrome, clen, 1024.0f);
    HokkaBrowserUiMemTab tabs[4] = {
        { "Hokka v0.7.0", "", 46, HOKKA_BROWSER_UI_TAB_AWAKE, 0, 1 },
        { "chat.example", "", 31, HOKKA_BROWSER_UI_TAB_AWAKE, 1, 0 },
        { "docs.example", "Uyutuldu \xC2\xB7 10 dakikad\xC4\xB1r bak\xC4\xB1lmad\xC4\xB1", 2, HOKKA_BROWSER_UI_TAB_ASLEEP, 0, 0 },
        { "old.example", "", 0, HOKKA_BROWSER_UI_TAB_ONDISK, 0, 0 },
    };
    HokkaBrowserUiMemView v = { 48234496ULL, 0, tabs, 4 };
    float open_h = hokka_browser_ui_doc_show_memory(&v, 1024.0f);
    check(open_h > strip + 100.0f, "open panel grows the strip");

    // 3. Every native string and number is in the panel.
    char text[4096];
    panel_text(text, sizeof text);
    static const char *const want[] = {
        "Bellek", "46 MB kullan\xC4\xB1l\xC4\xB1yor \xC2\xB7 b\xC3\xBCt\xC3\xA7" "e 1024 MB",
        "Hokka v0.7.0", "46 MB", "\xC3\x96n\xC3\xBCnde \xC2\xB7 uyan\xC4\xB1k",
        "chat.example", "31 MB", "Canl\xC4\xB1 ba\xC4\x9Flant\xC4\xB1 \xC2\xB7 uyan\xC4\xB1k tutuluyor",
        "docs.example", "2 MB", "Uyutuldu \xC2\xB7 10 dakikad\xC4\xB1r bak\xC4\xB1lmad\xC4\xB1",
        "old.example", "diskte", "Diske al\xC4\xB1nd\xC4\xB1 \xC2\xB7 uzun s\xC3\xBCredir bak\xC4\xB1lmad\xC4\xB1",
        "Arka plandakileri \xC5\x9Fimdi uyut",
    };
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        if (!strstr(text, want[i])) { printf("FAIL panel lacks \"%s\"\n", want[i]); g_fail = 1; }
    }

    // 4. The sleep button is an allowlisted command somewhere in the panel.
    int sleep_hit = 0;
    for (float y = strip; y < open_h && !sleep_hit; y += 2.0f) {
        if (hokka_browser_ui_doc_command_at(512.0f, y) == HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND) sleep_hit = 1;
    }
    check(sleep_hit, "sleep button maps to HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND");
    check(hokka_browser_ui_cmd_from_name((const uint8_t *)"memory", 6) == HOKKA_BROWSER_UI_CMD_MEMORY,
          "memory is an allowlisted command");

    // 4b. Screen readers get the panel through Semantic IR: the snapshot the
    //     platform bridges (UIA today) read carries roles, names and commands.
    static HokkaBrowserUiA11yNode ax[256];
    int axn = hokka_browser_ui_doc_a11y(ax, 256);
    int saw_back = 0, saw_region = 0, saw_row = 0, saw_sleep = 0, parents_ok = 1;
    for (int i = 0; i < axn; i++) {
        if (ax[i].parent >= i) parents_ok = 0;
        if (!strcmp(ax[i].role, "button") && !strcmp(ax[i].name, "Geri") && ax[i].cmd == HOKKA_BROWSER_UI_CMD_BACK) saw_back = 1;
        if (!strcmp(ax[i].role, "region") && !strcmp(ax[i].name, "Bellek paneli")) saw_region = 1;
        if (!strcmp(ax[i].role, "listitem") &&
            !strcmp(ax[i].name, "chat.example, 31 MB, Canl\xC4\xB1 ba\xC4\x9Flant\xC4\xB1 \xC2\xB7 uyan\xC4\xB1k tutuluyor")) saw_row = 1;
        if (!strcmp(ax[i].role, "button") && ax[i].cmd == HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND && ax[i].w > 0.0f) saw_sleep = 1;
    }
    check(parents_ok, "a11y snapshot is in preorder (parent before child)");
    check(saw_back, "a11y: back button carries the back command");
    check(saw_region, "a11y: panel is a named region");
    check(saw_row, "a11y: tab row is a listitem named \"title, MB, why\"");
    check(saw_sleep, "a11y: sleep button is invocable and on screen");

    // 5. Closing empties the panel and restores the strip.
    float closed_h = hokka_browser_ui_doc_show_memory(NULL, 1024.0f);
    check(closed_h == strip, "closing restores the strip height");
    panel_text(text, sizeof text);
    check(text[0] == 0, "closed panel holds no text");

    // 6. E23: open/close latency and memory growth over repeated cycles.
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    for (int i = 0; i < 20; i++) { hokka_browser_ui_doc_show_memory(&v, 1024.0f); hokka_browser_ui_doc_show_memory(NULL, 1024.0f); }
    uint64_t before = private_bytes();
    double open_ms = 0.0, close_ms = 0.0;
    const int cycles = 200;
    for (int i = 0; i < cycles; i++) {
        QueryPerformanceCounter(&t0);
        hokka_browser_ui_doc_show_memory(&v, 1024.0f);
        QueryPerformanceCounter(&t1);
        open_ms += (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
        QueryPerformanceCounter(&t0);
        hokka_browser_ui_doc_show_memory(NULL, 1024.0f);
        QueryPerformanceCounter(&t1);
        close_ms += (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart;
    }
    int64_t growth = (int64_t)private_bytes() - (int64_t)before;
    check(growth < 1024 * 1024, "200 open/close cycles grow private bytes < 1 MiB");

    // 7. Refreshing an open panel with unchanged data rebuilds nothing.
    hokka_browser_ui_doc_show_memory(&v, 1024.0f);
    uint64_t steady = private_bytes();
    QueryPerformanceCounter(&t0);
    for (int i = 0; i < cycles; i++) hokka_browser_ui_doc_show_memory(&v, 1024.0f);
    QueryPerformanceCounter(&t1);
    double same_ms = (double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)f.QuadPart / cycles;
    int64_t same_growth = (int64_t)private_bytes() - (int64_t)steady;
    check(same_growth < 16 * 1024, "unchanged-view refreshes grow private bytes < 16 KiB");
    check(same_ms < 0.1, "unchanged-view refresh costs < 0.1 ms");

    // 7b. A changed view refreshes the open panel (the skip only hides no-ops).
    tabs[1].mb = 37;
    hokka_browser_ui_doc_show_memory(&v, 1024.0f);
    panel_text(text, sizeof text);
    check(strstr(text, "37 MB") != NULL && strstr(text, "31 MB") == NULL, "changed MB refreshes the open panel");
    tabs[1].mb = 31;
    HokkaBrowserUiMemTab swap_a[1] = { { NULL, "x", 5, HOKKA_BROWSER_UI_TAB_ASLEEP, 0, 0 } };
    HokkaBrowserUiMemTab swap_b[1] = { { "x", NULL, 5, HOKKA_BROWSER_UI_TAB_ASLEEP, 0, 0 } };
    HokkaBrowserUiMemView va = { 48234496ULL, 0, swap_a, 1 }, vb = { 48234496ULL, 0, swap_b, 1 };
    hokka_browser_ui_doc_show_memory(&va, 1024.0f);
    panel_text(text, sizeof text);
    // ...and the untitled fallback now follows the catalog locale.
    check(strstr(text, hokka_l10n_text_for_name("window.untitled_new_tab")) != NULL,
          "untitled fallback text follows the active locale");
    hokka_browser_ui_doc_show_memory(&vb, 1024.0f);
    panel_text(text, sizeof text);
    check(strstr(text, "Yeni sekme") == NULL, "NULL title/reason swap is not mistaken for no change");

    // 8. Open/close cycles must not pile up dead nodes (they are destroyed and compacted).
    hokka_browser_ui_doc_show_memory(NULL, 1024.0f);
    hokka_doc_select(1);
    uint32_t closed_nodes = hokka_dom_node_count();
    hokka_doc_select(0);
    check(closed_nodes < 64, "closed chrome document keeps no dead panel nodes");

    free(chrome);
    if (g_fail) return 1;
    printf("memory_panel (#198) PASS: native strings/numbers match, open %.3f ms, close %.3f ms, "
           "growth %lld KiB over %d cycles, unchanged refresh %.4f ms, %u chrome nodes closed\n",
           open_ms / cycles, close_ms / cycles, (long long)(growth / 1024), cycles, same_ms, closed_nodes);
    return 0;
}
