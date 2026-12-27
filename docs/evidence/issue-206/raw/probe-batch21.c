// probe-batch21.c — pins stage-timing semantics for batch 21 (#206).
// Legacy hokka_stage_timings() reads the SELECTED engine's triple losslessly;
// the batch-16 u64 ops 16-18 truncate each f64 to u64. A host composing both
// documents under one selection cannot read the other document's triple
// losslessly. This probe loads disjoint documents, records both triples via
// legacy reads under each selection, and shows the u64 truncation discards
// the fractional microseconds.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hokka_core.h"

static const char kPageHtml[] =
    "<!doctype html><html><head><title>probe-page</title></head><body>"
    "<p>hello page</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>probe-chrome</title></head><body>"
    "<p>hello chrome</p></body></html>";

static uint32_t load_selected(const char *html) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    hokka_doc_reset();
    return hokka_load_html(s, 1024.0f);
}

static void show(const char *label, StageTimings_g t) {
    printf("%s html=%.3f css=%.3f layout=%.3f frac_html=%.3f\n", label,
           t.html_parse_us_g, t.css_compute_us_g, t.layout_us_g,
           t.html_parse_us_g - (double)(uint64_t)t.html_parse_us_g);
}

int main(void) {
    goose_init(0, 0);
    (void)hokka_doc_select(0);
    load_selected(kPageHtml);
    StageTimings_g page = hokka_stage_timings();
    show("page(legacy under page)", page);
    (void)hokka_doc_select(1);
    load_selected(kChromeHtml);
    StageTimings_g chrome = hokka_stage_timings();
    show("chrome(legacy under chrome)", chrome);
    // From chrome selection, legacy still names chrome (selection-bound):
    StageTimings_g under_chrome = hokka_stage_timings();
    printf("legacy under chrome selection == chrome triple: %d\n",
           under_chrome.html_parse_us_g == chrome.html_parse_us_g &&
           under_chrome.css_compute_us_g == chrome.css_compute_us_g &&
           under_chrome.layout_us_g == chrome.layout_us_g);
    // Batch-16 u64 ops truncate:
    uint64_t ht = hokka_doc_state_op(16, 0, 0, 0, 0);
    printf("op16 html(page)=%llu legacy=%.3f lost_frac=%.3f\n",
           (unsigned long long)ht, page.html_parse_us_g,
           page.html_parse_us_g - (double)ht);
    printf("page==chrome html triple: %d (want 0: disjoint records)\n",
           page.html_parse_us_g == chrome.html_parse_us_g &&
           page.css_compute_us_g == chrome.css_compute_us_g &&
           page.layout_us_g == chrome.layout_us_g);
    return 0;
}
