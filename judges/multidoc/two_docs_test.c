// ============================================================================
// judges/multidoc/two_docs_test.c — page and chrome documents live side by side
// ============================================================================
//
// WHY
//   #206 acceptance, the precondition of the privileged chrome document
//   (#197): two documents loaded at once render independently, closing one
//   leaves the other unchanged and returns its memory, and neither can name
//   the other's nodes.
//
// WHAT
//   Loads fixtures/welcome.html as the page (DOC_PAGE = 0) and a small chrome
//   document (DOC_CHROME = 1), then checks: page output is unchanged by the
//   chrome load and close; a core handle resolves only in its owning engine
//   (batches 7/9/10 routing — the handle's document tag names the engine, so
//   trusted host callers can inspect either document from either selection,
//   while script-reachable prims refuse foreign handles outright, pinned by
//   judges/multidoc/v8_forged_handle_test.c); invalid selection is refused;
//   200 chrome load/close cycles do not grow private memory.
//
// WHERE
//   windows/build-windows-app.ps1 or `make multidoc-test` ──builds/runs──▶
//   this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HOKKA_UI]
// ============================================================================
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// FNV-1a 64 over `n` bytes.
static uint64_t fnv(const uint8_t *p, int64_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (int64_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}

// Fingerprint of the selected document: DOM, Scene IR and Semantic IR.
typedef struct { uint64_t dom, scene, sem; uint32_t items; } Print;

static Print fingerprint(void) {
    Print p;
    int64_t n = 0;
    const uint8_t *s = hokka_dom_dump(&n);
    p.dom = fnv(s, n);
    s = hokka_scene_json(&n);
    p.scene = fnv(s, n);
    s = hokka_semantic_json(&n);
    p.sem = fnv(s, n);
    p.items = hokka_scene_count();
    return p;
}

static int same(Print a, Print b) {
    return a.dom == b.dom && a.scene == b.scene && a.sem == b.sem && a.items == b.items;
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 s = { (uint8_t *)html, len };
    return hokka_load_html(s, 1024.0f);
}

// Private bytes of this process. Windows feeds this judge from
// GetProcessMemoryInfo; POSIX reads the same-physical-page counted-once
// Private_Clean/Private_Dirty of /proc/self/smaps_rollup (Linux).
static size_t private_bytes(void) {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pmc;
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
    return pmc.PrivateUsage;
#else
    FILE *f = fopen("/proc/self/smaps_rollup", "r");
    if (!f) return 0;
    char line[256];
    size_t total = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "Private_Clean:", 14) == 0 ||
            strncmp(line, "Private_Dirty:", 14) == 0) {
            total += (size_t)strtoull(line + 14, NULL, 10) * 1024;
        }
    }
    fclose(f);
    return total;
#endif
}

static const char kChrome[] =
    "<!doctype html><html><head><style>"
    "body{margin:0;font:13px sans-serif;background:#202124;color:#e8eaed}"
    "nav{display:flex;gap:8px;padding:6px}button{padding:2px 8px}"
    "</style></head><body><nav><button id=back>Back</button>"
    "<button id=fwd>Forward</button><input id=addr value=\"hokka://chrome\">"
    "<span id=tab>Tab 1</span></nav></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";

    FILE *f = fopen(page_path, "rb");
    if (!f) { fprintf(stderr, "missing %s\n", page_path); return 2; }
    fseek(f, 0, SEEK_END);
    long plen = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *page = (char *)malloc((size_t)plen);
    if (!page || fread(page, 1, (size_t)plen, f) != (size_t)plen) { fclose(f); return 2; }
    fclose(f);

    // 1. The page alone.
    check(hokka_doc_current() == DOC_PAGE, "page is selected at start");
    check(load(page, plen) > 0, "page renders scene items");
    Print page_print = fingerprint();
    uint64_t page_root = hokka_dom_doc_root();
    check(hokka_dom_is_alive(page_root) == 1, "page root handle resolves in the page");

    // 2. The chrome document next to it.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load(kChrome, (int64_t)sizeof(kChrome) - 1) > 0, "chrome renders scene items");
    Print chrome_print = fingerprint();
    check(chrome_print.dom != page_print.dom, "chrome DOM differs from page DOM");
    uint64_t chrome_root = hokka_dom_doc_root();
    check(hokka_dom_is_alive(chrome_root) == 1, "chrome root handle resolves in chrome");
    // Batch 10: core is_alive routes by the handle's tag (batch-9 pattern),
    // so the page root still reports live here; it resolves in the page
    // engine, never as a chrome node. Script isolation is pinned by
    // v8_forged_handle_test, not by this trusted-core query.
    check(hokka_dom_is_alive(page_root) == 1, "page root still resolves (in page) from chrome");
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE, "page root names the page from chrome");
    check(hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 }) != 0, "chrome finds its own #addr");

    // 3. The page is untouched by the chrome load.
    hokka_doc_select(DOC_PAGE);
    check(same(fingerprint(), page_print), "page output unchanged after chrome load");
    check(hokka_dom_is_alive(chrome_root) == 1, "chrome root still resolves (in chrome) from page");
    check(hokka_dom_node_doc_id(chrome_root) == DOC_CHROME, "chrome root names chrome from page");
    check(hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 }) == 0, "page cannot find chrome #addr");

    // 4. Invalid selection is refused and changes nothing.
    check(hokka_doc_select(7) == 0xFFFFFFFFu, "invalid doc id is refused");
    check(hokka_doc_current() == DOC_PAGE, "refused select keeps current doc");

    // 5. Closing chrome leaves the page intact.
    hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    check(hokka_scene_count() == 0, "closed chrome has no scene items");
    hokka_doc_select(DOC_PAGE);
    check(same(fingerprint(), page_print), "page output unchanged after chrome close");

    // 6. Chrome load/close cycles return their memory.
    hokka_doc_select(DOC_CHROME);
    size_t warm = 0;
    for (int i = 0; i < 200; i++) {
        load(kChrome, (int64_t)sizeof(kChrome) - 1);
        hokka_doc_reset();
        if (i == 19) warm = private_bytes();
    }
    size_t after = private_bytes();
    long long growth = (long long)after - (long long)warm;
    printf("chrome cycles: private %zu KiB after 20, %zu KiB after 200 (growth %lld KiB)\n",
           warm / 1024, after / 1024, growth / 1024);
    check(growth < 1024 * 1024, "200 chrome load/close cycles grow private memory < 1 MiB");
    hokka_doc_select(DOC_PAGE);
    check(same(fingerprint(), page_print), "page output unchanged after chrome cycles");

    free(page);
    if (g_fail) return 1;
    printf("two_docs (#206) PASS: page %u items, chrome %u items, isolation and close verified\n",
           page_print.items, chrome_print.items);
    return 0;
}
