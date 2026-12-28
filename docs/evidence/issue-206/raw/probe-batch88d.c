// Probe batch 88d: scene item kinds before/after adoption.
// Counts SCENE_IMAGE (kind 3) items via the batch-19 routed
// scene-item read if available, else via scene JSON text op 7.
// Page fixture only; stamp via routed image op 4, force layout
// at a new width (op 20, 900000).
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

static void dump_scene_json(const char *tag) {
    int64_t len = -1;
    const uint8_t *s = hokka_doc_state_op_text(7, 0, 0, slice_of(""), &len);
    printf("%s jsonlen=%lld\n", tag, (long long)len);
    if (s && len > 0) {
        // Count occurrences of an image-ish marker in the JSON.
        static char buf[65536];
        size_t n = len < (int64_t)sizeof(buf) - 1 ? (size_t)len : sizeof(buf) - 1;
        memcpy(buf, s, n); buf[n] = 0;
        int images = 0; const char *p = buf;
        while ((p = strstr(p, "\"image\"")) != NULL) { images++; p += 7; }
        int kinds = 0; p = buf;
        while ((p = strstr(p, "\"kind\"")) != NULL) { kinds++; p += 6; }
        printf("%s image-markers=%d kind-markers=%d\n", tag, images, kinds);
        printf("%s %.400s\n", tag, buf);
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    printf("loaded scene=%llu\n", (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    dump_scene_json("before");
    uint32_t arg2p = (30u << 16) | 40u;
    uint64_t abp = ((uint64_t)7 << 32) | ((uint64_t)30 << 16) | 40u;
    hokka_image_op(4, 0, 0, arg2p, abp);
    hokka_doc_state_op(20, 0, 900000, 0, 0);
    printf("after-stamp+layout scene=%llu\n", (unsigned long long)hokka_doc_state_op(7,0,0,0,0));
    dump_scene_json("after");
    return 0;
}
