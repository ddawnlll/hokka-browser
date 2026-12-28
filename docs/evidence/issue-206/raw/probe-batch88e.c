// Probe batch 88e: plain attrs pool directed fields.
// Fixtures: page with foreignContent (svg/math attr), standard
// attrs, a custom attr; chrome with only standard attrs.
// Reports op46 (attrs len), ops 159-164 per record + name slices
// (text ops 38/39), and hokka_dom_set_attr appends (known name
// vs unknown name) with resulting op164 values.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>probe-page</title></head><body>"
    "<p id=pg class=lead title=hi data-x=1>hi</p>"
    "<svg viewBox=\"0 0 10 10\" xmlns:xlink=\"http://www.w3.org/1999/xlink\">"
    "<a xlink:href=\"#frag\"><rect width=\"5\" height=\"5\"/></a></svg>"
    "<math><mi>x</mi><annotation-xml encoding=\"text/html\"><span>y</span></annotation-xml></math>"
    "</body></html>";
static const char *kChrome =
    "<!doctype html><html><head><title>probe-chrome</title></head><body>"
    "<p id=cg class=x>z</p></body></html>";

static void dump_attrs(uint32_t doc, const char *tag) {
    uint64_t n = hokka_doc_state_op(46, doc, 0, 0, 0);
    printf("%s doc%u attrs=%llu\n", tag, doc, (unsigned long long)n);
    for (uint64_t i = 0; i < n && i < 40; i++) {
        int64_t nlen = -1, vlen = -1;
        const uint8_t *nm = hokka_doc_state_op_text(38, doc, (uint32_t)i, slice_of(""), &nlen);
        const uint8_t *vl = hokka_doc_state_op_text(39, doc, (uint32_t)i, slice_of(""), &vlen);
        char nb[64] = "", vb[64] = "";
        if (nm && nlen > 0) { size_t c = nlen < 63 ? (size_t)nlen : 63; memcpy(nb, nm, c); }
        if (vl && vlen > 0) { size_t c = vlen < 63 ? (size_t)vlen : 63; memcpy(vb, vl, c); }
        printf("  [%llu] name=%s val=%s off=%llu/%llu len=%llu/%llu ns=%llu atom=%llu\n",
               (unsigned long long)i, nb, vb,
               (unsigned long long)hokka_doc_state_op(159, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(161, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(160, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(162, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(163, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(164, doc, (uint32_t)i, 0, 0));
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    hokka_doc_select(1); hokka_doc_reset();
    hokka_load_html(slice_of(kChrome), 1024.0f);
    hokka_doc_select(0);
    dump_attrs(0, "page");
    dump_attrs(1, "chrome");
    return 0;
}
