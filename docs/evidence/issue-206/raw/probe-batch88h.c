// Probe batch 88h: directed words post-fix + css-var residue.
// Loads judge fixtures; reports ops 195-206 at idx 0/1, then
// routed page reset and re-reports css-var rows.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>page-directed</title>"
    "<link rel=stylesheet href=page.css>"
    "<style>@font-face{font-family:PageFont;src:url(page.woff2)}"
    "@layer pagebase{div{color:red}}"
    ":root{--pagehue:red}</style>"
    "<script src=page.js></script>"
    "<script>pageInline()</script>"
    "</head><body><div id=pagebox data-page-attr=x>hi</div>"
    "<svg width=\"10\" height=\"10\">"
    "<a xlink:href=\"#frag\"><rect width=\"5\" height=\"5\"/></a></svg>"
    "</body></html>";

static void dump_directed(uint32_t doc, uint32_t idx, const char *tag) {
    printf("%s doc%u idx%u:", tag, doc, idx);
    for (uint32_t op = 195; op <= 206; op++) {
        printf(" %u:%llu", op, (unsigned long long)hokka_doc_state_op(op, doc, idx, 0, 0));
    }
    printf("\n  counts vn=%llu vv=%llu scr=%llu ext=%llu ff=%llu layer=%llu\n",
           (unsigned long long)hokka_doc_state_op(54, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(55, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(3, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(4, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(6, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(53, doc, 0, 0, 0));
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    dump_directed(0, 0, "loaded");
    dump_directed(0, 1, "loaded");
    hokka_doc_state_op(0, 0, 0, 0, 0); // no-op sanity
    uint64_t w = 0;
    // routed reset via lifecycle numeric op 0
    w = hokka_doc_state_op(0, 0, 0, 0, 0);
    (void)w;
    // use public reset under page selection
    hokka_doc_reset();
    dump_directed(0, 0, "after-reset");
    return 0;
}
