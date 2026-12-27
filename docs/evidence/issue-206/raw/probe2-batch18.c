// probe2-batch18.c — THROWAWAY probe 2: diagnose 3 GREEN-run FAIL legs.
//   A. dark: routed dark (while chrome selected) + routed layout ->
//      page canvas? vs legacy set_dark+recompute, vs routed dark under
//      page selection.
//   B. reset: page title via routed op after routed chrome reset from
//      page selection — is the TITLE slice stale/emptied by reset of
//      the OTHER engine, or is the judge sequence wrong (js/charset
//      fixtures replaced page content)?
//   C. numeric load empty: node count after numeric empty load in
//      page from chrome selection vs legacy load_html("").
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static void title_of(uint32_t doc, char *out) {
    int64_t len = 0;
    const uint8_t *s = hokka_doc_state_op_text(0, doc, 0, (sl_u8){(uint8_t*)"", 0}, &len);
    if (s && len > 0 && len < 127) { memcpy(out, s, len); out[len] = 0; } else out[0] = 0;
}
int main(int argc, char **argv) {
    goose_init(argc, argv);
    char t[128];
    const char *dark = "<html><head><style>@media (prefers-color-scheme: dark){ body { background: #101010 } } p { color: #ffffff }</style></head><body><p>darkprobe</p></body></html>";
    const char *simple = "<html><head><title>S</title></head><body><p>x</p></body></html>";
    // A1: legacy dark+recompute (probe1 said canvas=ff101010)
    hokka_doc_select(DOC_PAGE); hokka_doc_reset(); hokka_set_preferred_dark(0);
    (void)hokka_load_html((sl_u8){(uint8_t*)dark, (int64_t)strlen(dark)}, 800.0f);
    printf("A1 light canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    hokka_set_preferred_dark(1); (void)hokka_recompute_and_layout(800.0f);
    printf("A1 legacy-dark+recompute canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    // A2: routed dark+routed layout, page selected
    hokka_doc_reset(); hokka_set_preferred_dark(0);
    (void)hokka_load_html((sl_u8){(uint8_t*)dark, (int64_t)strlen(dark)}, 800.0f);
    (void)hokka_doc_lifecycle_op(4, DOC_PAGE, 1, 0, 0); // SET_DARK page
    (void)hokka_doc_state_op(20, DOC_PAGE, 800000, 0, 0); // layout
    printf("A2 routed-dark+routed-layout (page sel) canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    (void)hokka_recompute_and_layout(800.0f);
    printf("A2 then legacy recompute canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    // A3: routed dark while CHROME selected + routed layout
    hokka_doc_reset(); hokka_set_preferred_dark(0);
    (void)hokka_load_html((sl_u8){(uint8_t*)dark, (int64_t)strlen(dark)}, 800.0f);
    hokka_doc_select(DOC_CHROME);
    (void)hokka_doc_lifecycle_op(4, DOC_PAGE, 1, 0, 0);
    (void)hokka_doc_state_op(20, DOC_PAGE, 800000, 0, 0);
    printf("A3 routed-dark(chrome sel)+routed-layout canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    (void)hokka_doc_select(DOC_PAGE); (void)hokka_recompute_and_layout(800.0f);
    printf("A3 then legacy recompute canvas=%08llx\n", (unsigned long long)hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0));
    // A4: does routed layout (hokka_layout__doc) recompute styles? read its code path via scene count
    printf("A4 scene(page)=%llu\n", (unsigned long long)hokka_doc_state_op(7, DOC_PAGE, 0, 0, 0));
    // B: titles around routed reset of other doc
    hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html((sl_u8){(uint8_t*)simple, (int64_t)strlen(simple)}, 800.0f);
    hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html((sl_u8){(uint8_t*)simple, (int64_t)strlen(simple)}, 800.0f);
    title_of(DOC_PAGE, t); printf("B page title before: '%s'\n", t);
    hokka_doc_select(DOC_PAGE);
    (void)hokka_doc_lifecycle_op(0, DOC_CHROME, 0, 0, 0); // reset chrome
    title_of(DOC_PAGE, t); printf("B page title after routed chrome reset: '%s' bytes=%llu nodes=%llu\n", t,
        (unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE), (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    // C: numeric empty load
    hokka_doc_select(DOC_PAGE); hokka_doc_reset(); uint32_t n0 = hokka_load_html((sl_u8){(uint8_t*)"", 0}, 800.0f);
    printf("C legacy load_html(\"\") scene=%u nodes=%llu\n", n0, (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    (void)hokka_doc_lifecycle_op(1, DOC_PAGE, 800000, 0, 0);
    printf("C numeric empty load nodes=%llu\n", (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    printf("PROBE2 DONE\n");
    return 0;
}
