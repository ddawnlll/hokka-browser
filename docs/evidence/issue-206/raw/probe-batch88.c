// Probe batch 88: scene_z / line_items standing values at rest.
// Loads page/chrome fixtures exercising inline-block, svg, img,
// position:relative stacking, then reports routed lengths and
// scene counts. Ops 195-199 do not exist yet (expected 0).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>probe-page</title><style>"
    "span{display:inline-block;width:40px;height:20px}"
    "#rel{position:relative;z-index:5}"
    "#abs{position:absolute;z-index:-2;top:0px;left:0px;width:10px;height:10px}"
    "</style></head><body>"
    "<p><span>x</span><span>yy</span> tail</p>"
    "<div id=rel><p>rel</p></div><div id=abs>a</div>"
    "<p><svg width=\"20\" height=\"20\"><rect x=\"0\" y=\"0\" width=\"10\" height=\"10\"/></svg> s</p>"
    "</body></html>";
static const char *kChrome =
    "<!doctype html><html><head><title>probe-chrome</title><style>"
    "b{display:inline-block;width:30px;height:12px}"
    "</style></head><body><p>hi <b>bb</b> there</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0);
    hokka_doc_reset();
    uint32_t n1 = hokka_load_html(slice_of(kPage), 800.0f);
    uint32_t pscene = (uint32_t)hokka_doc_state_op(7, 0, 0, 0, 0);
    uint64_t pz = hokka_doc_state_op(68, 0, 0, 0, 0);
    uint64_t pli = hokka_doc_state_op(69, 0, 0, 0, 0);
    hokka_doc_select(1);
    hokka_doc_reset();
    uint32_t n2 = hokka_load_html(slice_of(kChrome), 1024.0f);
    uint32_t cscene = (uint32_t)hokka_doc_state_op(7, 1, 0, 0, 0);
    uint64_t cz = hokka_doc_state_op(68, 1, 0, 0, 0);
    uint64_t cli = hokka_doc_state_op(69, 1, 0, 0, 0);
    printf("page_load=%u page_scene=%u page_zlen=%llu page_lilen=%llu\n",
           n1, pscene, (unsigned long long)pz, (unsigned long long)pli);
    printf("chrome_load=%u chrome_scene=%u chrome_zlen=%llu chrome_lilen=%llu\n",
           n2, cscene, (unsigned long long)cz, (unsigned long long)cli);
    for (uint32_t op = 195; op <= 199; op++) {
        printf("op%u page=%lld chrome=%lld\n", op,
               (long long)hokka_doc_state_op(op, 0, 0, 0, 0),
               (long long)hokka_doc_state_op(op, 1, 0, 0, 0));
    }
    return 0;
}
