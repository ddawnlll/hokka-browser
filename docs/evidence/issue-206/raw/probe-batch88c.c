// Probe batch 88c: does a forced relayout (new width) emit the
// adopted <img> item? Page fixture only. Stamp via routed image
// op 4, then recompute at a NEW width (900000) to force layout.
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

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    printf("loaded scene=%llu\n", (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    uint32_t arg2p = (30u << 16) | 40u;
    uint64_t abp = ((uint64_t)7 << 32) | ((uint64_t)30 << 16) | 40u;
    hokka_image_op(4, 0, 0, arg2p, abp);
    printf("stamped img_id(op112)=%llu scene=%llu\n",
           (unsigned long long)hokka_doc_state_op(112,0,0,0,0),
           (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    hokka_doc_state_op(29, 0, 800000, 0, 0);
    printf("recompute-same-width scene=%llu\n", (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    uint64_t r = hokka_doc_state_op(20, 0, 900000, 0, 0);
    printf("layout-new-width returned=%llu scene=%llu\n",
           (unsigned long long)r, (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    return 0;
}
