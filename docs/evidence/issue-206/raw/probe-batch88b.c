// Probe batch 88b: adopted-image relayout scene counts.
// Loads page/chrome fixtures (same as layoutscratch judge),
// stamps image record 0 via routed image op 4, recomputes,
// reports scene counts before/after.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>page-scratch</title><style>"
    "span{display:inline-block;width:40px;height:20px}"
    "#rel{position:relative;z-index:5}"
    "#abs{position:absolute;z-index:-2;top:0px;left:0px;width:10px;height:10px}"
    "</style></head><body>"
    "<p><span>x</span><span>yy</span> tail</p>"
    "<div id=rel><p>rel</p></div><div id=abs>a</div>"
    "<p><svg width=\"20\" height=\"20\"><rect x=\"0\" y=\"0\" width=\"10\" height=\"10\"/></svg> s</p>"
    "<p><img src=page.png width=30 height=40 alt=p></p>"
    "</body></html>";
static const char *kChrome =
    "<!doctype html><html><head><title>chrome-scratch</title><style>"
    "b{display:inline-block;width:30px;height:12px}"
    "</style></head><body><p>hi <b>bb</b> there</p>"
    "<p><img src=chrome.png width=12 height=9 alt=c></p></body></html>";

static void report(const char *tag, uint32_t doc) {
    printf("%s doc%u scene=%llu zlen=%llu lilen=%llu images=%llu opt112=%llu failed=%llu\n",
           tag, doc,
           (unsigned long long)hokka_doc_state_op(7, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(68, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(69, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(5, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(112, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(117, doc, 0, 0, 0));
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    hokka_doc_select(1); hokka_doc_reset();
    hokka_load_html(slice_of(kChrome), 1024.0f);
    hokka_doc_select(0);
    report("before", 0); report("before", 1);
    uint32_t arg2p = (30u << 16) | 40u;
    uint64_t abp = ((uint64_t)7 << 32) | ((uint64_t)30 << 16) | 40u;
    hokka_image_op(4, 0, 0, arg2p, abp);
    report("stamped-page", 0); report("stamped-page", 1);
    hokka_doc_state_op(29, 0, 800000, 0, 0);
    report("recomputed-page", 0); report("recomputed-page", 1);
    uint32_t arg2c = (12u << 16) | 9u;
    uint64_t abc = ((uint64_t)9 << 32) | ((uint64_t)12 << 16) | 9u;
    hokka_image_op(4, 1, 0, arg2c, abc);
    report("stamped-chrome", 0); report("stamped-chrome", 1);
    hokka_doc_state_op(29, 1, 1024000, 0, 0);
    report("recomputed-chrome", 0); report("recomputed-chrome", 1);
    return 0;
}
