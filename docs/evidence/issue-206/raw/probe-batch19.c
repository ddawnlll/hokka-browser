// probe-batch19.c — legacy semantics probe for batch 19 (#206).
// Scene text/font reads, recompute coalescing visibility, step queue,
// tab reason text, html5lib tree dump discriminators.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t load_frame(const char *html){
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}
static void show(const char *label, const uint8_t *p, int64_t len){
    printf("%s len=%lld [", label, (long long)len);
    if (p && len>0){ int64_t n=len>120?120:len; fwrite(p,1,(size_t)n,stdout); }
    printf("]\n");
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    const char *page_html =
        "<html><head><title>page-scene</title><style>"
        "p { font-family: PageFont, sans-serif; color: #111111 }"
        "</style></head><body><p>page words here</p></body></html>";
    const char *chrome_html =
        "<html><head><title>chrome-scene</title><style>"
        "p { font-family: ChromeFont, sans-serif; color: #222222 }"
        "</style></head><body><p>chrome words here</p></body></html>";
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t ps = load_frame(page_html);
    printf("page scene=%u nodes=%u\n", ps, hokka_dom_node_count());
    for (uint32_t i=0;i<hokka_scene_count();i++){
        SceneItem_g it = hokka_scene_item(i);
        int64_t tl=0, fl=0;
        const uint8_t *tp = hokka_scene_text(i,&tl);
        const uint8_t *fp = hokka_scene_font_family(i,&fl);
        printf(" page item %u kind=%u doc=%u x=%.1f y=%.1f w=%.1f h=%.1f color=%u dom_slot=%u text=", i, it.kind_g, it.doc_id_g, it.x_g,it.y_g,it.w_g,it.h_g,it.color_g,it.dom_slot_g);
        if(tp&&tl>0) fwrite(tp,1,(size_t)(tl>80?80:tl),stdout);
        printf(" font=");
        if(fp&&fl>0) fwrite(fp,1,(size_t)(fl>80?80:fl),stdout);
        printf("\n");
    }
    int64_t tl=0; show("page scene_text(9999)", hokka_scene_text(9999,&tl), tl);
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t cs = load_frame(chrome_html);
    printf("chrome scene=%u nodes=%u\n", cs, hokka_dom_node_count());
    for (uint32_t i=0;i<hokka_scene_count();i++){
        SceneItem_g it = hokka_scene_item(i);
        int64_t tl2=0, fl=0;
        const uint8_t *tp = hokka_scene_text(i,&tl2);
        const uint8_t *fp = hokka_scene_font_family(i,&fl);
        printf(" chrome item %u kind=%u doc=%u text=", i, it.kind_g, it.doc_id_g);
        if(tp&&tl2>0) fwrite(tp,1,(size_t)(tl2>80?tl2:tl2),stdout);
        printf(" font=");
        if(fp&&fl>0) fwrite(fp,1,(size_t)(fl>80?fl:fl),stdout);
        printf("\n");
    }
    // html5lib tree dump (legacy, selected)
    { int64_t l=0; const uint8_t *p=hokka_html5lib_tree_dump(&l); show("chrome html5lib-tree head", p, l); }
    (void)hokka_doc_select(DOC_PAGE);
    { int64_t l=0; const uint8_t *p=hokka_html5lib_tree_dump(&l); show("page html5lib-tree head", p, l); }
    // recompute: mutate page dom text via legacy set_text on a handle, then recompute under selection; check scene text changes.
    // Simpler discriminator: after load, hokka_recompute_and_layout(800) returns cached scene len (no dirty). Record.
    printf("page recompute(800)=%u scene_count=%u\n", hokka_recompute_and_layout(800.0f), hokka_scene_count());
    printf("page recompute(801)=%u scene_count=%u\n", hokka_recompute_and_layout(801.0f), hokka_scene_count());
    printf("page recompute(800)=%u\n", hokka_recompute_and_layout(800.0f));
    // step queue legacy
    printf("page step before queue=%u arg=%llu\n", hokka_step(), (unsigned long long)hokka_step_arg());
    hokka_step_queue(1, 4242);
    printf("page step_arg after queue(1,4242)=%llu immediate step=%u after=%u arg=%llu\n",
        (unsigned long long)hokka_step_arg(), hokka_step(), hokka_step(), (unsigned long long)hokka_step_arg());
    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome step (page queued/consumed) =%u arg=%llu\n", hokka_step(), (unsigned long long)hokka_step_arg());
    hokka_step_queue(3, 777);
    printf("chrome step_arg=%llu step=%u\n", (unsigned long long)hokka_step_arg(), hokka_step());
    (void)hokka_doc_select(DOC_PAGE);
    printf("page step after chrome queue/step=%u arg=%llu\n", hokka_step(), (unsigned long long)hokka_step_arg());
    // tab reason legacy
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t t1 = hokka_tab_register(100);
    printf("page tab=%u reason=", t1);
    { int64_t l=0; const uint8_t *p=hokka_tab_reason(t1,&l); if(p&&l>0) fwrite(p,1,(size_t)l,stdout); printf("\n"); }
    printf("page tab_set_reason(3 idle)=%u reason=", hokka_tab_set_reason(t1,3));
    { int64_t l=0; const uint8_t *p=hokka_tab_reason(t1,&l); if(p&&l>0) fwrite(p,1,(size_t)l,stdout); printf("\n"); }
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t t2 = hokka_tab_register(200);
    printf("chrome tab=%u set_reason(5)=%u reason=", t2, hokka_tab_set_reason(t2,5));
    { int64_t l=0; const uint8_t *p=hokka_tab_reason(t2,&l); if(p&&l>0) fwrite(p,1,(size_t)l,stdout); printf("\n"); }
    printf("chrome unknown tab 999 reason len check: ");
    { int64_t l=-1; const uint8_t *p=hokka_tab_reason(999,&l); show("unknown",p,l); }
    return 0;
}
