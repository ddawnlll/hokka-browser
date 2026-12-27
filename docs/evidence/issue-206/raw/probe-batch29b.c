// probe-batch29b: replay judge legs 1-4 with prints after each step.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE  0u
#define DOC_CHROME 1u

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-viewport</title>"
    "<style>div{height:50vh;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-viewport</title>"
    "<style>div{height:50vh;width:10px;background:#00f}</style>"
    "</head><body><div></div></body></html>";

static void show(const char *tag, uint32_t doc) {
    ViewportSize_g vp = hokka_viewport_op(doc);
    uint64_t scenes = hokka_doc_state_op(7, doc, 0, 0, 0);
    uint64_t nodes = hokka_doc_state_op(0, doc, 0, 0, 0);
    printf("%s doc=%u viewport %f x %f scenes=%llu nodes=%llu\n", tag, doc,
           vp.width_px_g, vp.height_px_g, (unsigned long long)scenes,
           (unsigned long long)nodes);
}

static void load_h(uint32_t doc, const char *html, uint32_t w, uint32_t h) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    int64_t len = 0;
    const uint8_t *r = hokka_doc_lifecycle_op_text(3, doc, w, h, s, &len);
    printf("load_h doc=%u reply len=%lld bytes=%.*s\n", doc, (long long)len,
           (int)(len > 0 ? len : 0), len > 0 ? (const char *)r : "");
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    load_h(DOC_PAGE, kPageHtml, 1024500u, 1200250u);
    show("after page stamp", DOC_PAGE);
    load_h(DOC_CHROME, kChromeHtml, 400750u, 200500u);
    show("after chrome stamp", DOC_CHROME);
    show("page after chrome stamp", DOC_PAGE);
    /* leg 4 as in judge (text op 1) */
    sl_u8 s = {(uint8_t *)kPageHtml, (int64_t)strlen(kPageHtml)};
    int64_t len = 0;
    const uint8_t *r = hokka_doc_lifecycle_op_text(1, DOC_PAGE, 800000u, 0, s, &len);
    printf("width-only text load reply len=%lld bytes=%.*s\n", (long long)len,
           (int)(len > 0 ? len : 0), len > 0 ? (const char *)r : "");
    show("page after width-only text load", DOC_PAGE);
    /* alternative: routed layout op 20 at width 800 (no reload) */
    uint64_t n = hokka_doc_state_op(20, DOC_PAGE, 800000u, 0, 0);
    printf("layout op20 reply scenes=%llu\n", (unsigned long long)n);
    show("page after layout op", DOC_PAGE);
    return 0;
}
