// probe2-batch19.c — is the recompute leg judge bug or core bug?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t load_frame(const char *html){ hokka_doc_reset(); return hokka_load_html(slice_of(html), 800.0f); }
static void routed_text(uint32_t op, uint32_t doc, uint32_t arg1, char *out){
    int64_t len=0; const uint8_t *p=hokka_doc_state_op_text(op,doc,arg1,slice_of(""),&len);
    size_t n=(p&&len>0)?(size_t)len:0; if(n>4095)n=4095; if(n)memcpy(out,p,n); out[n]='\0';
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    const char *page_html="<html><head><title>page-scene</title><style>p{font-family:PageFont,sans-serif;color:#111111}</style></head><body><p id=marker>page words here</p></body></html>";
    const char *chrome_html="<html><head><title>chrome-scene</title><style>p{font-family:ChromeFont,sans-serif;color:#222222}</style></head><body><p id=marker>chrome words here</p></body></html>";
    char buf[8192], before[8192];
    (void)hokka_doc_select(DOC_PAGE);
    printf("page load=%u\n", load_frame(page_html));
    uint64_t pm=hokka_dom_query_selector(slice_of("#marker"));
    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome load=%u\n", load_frame(chrome_html));
    uint64_t cm=hokka_dom_query_selector(slice_of("#marker"));
    printf("page_marker=%llu chrome_marker=%llu page_doc=%u chrome_doc=%u\n",
        (unsigned long long)pm,(unsigned long long)cm,hokka_dom_node_doc_id(pm),hokka_dom_node_doc_id(cm));
    routed_text(15, DOC_CHROME, 0, before);
    printf("chrome before='%s'\n", before);
    printf("set_text(page_marker) under chrome sel=%u\n", hokka_dom_set_text(pm, slice_of("page mutated words")));
    routed_text(15, DOC_PAGE, 0, buf); printf("page scene after set='%s'\n", buf);
    routed_text(15, DOC_CHROME, 0, buf); printf("chrome scene after set='%s'\n", buf);
    printf("routed recompute(page,800000)=%llu\n", (unsigned long long)hokka_doc_state_op(29, DOC_PAGE, 800000, 0, 0));
    routed_text(15, DOC_PAGE, 0, buf); printf("page scene after recompute='%s'\n", buf);
    routed_text(15, DOC_CHROME, 0, buf); printf("chrome scene after recompute='%s'\n", buf);
    printf("chrome scene_count=%llu page scene_count=%llu\n",
        (unsigned long long)hokka_doc_state_op(7,DOC_CHROME,0,0,0),
        (unsigned long long)hokka_doc_state_op(7,DOC_PAGE,0,0,0));
    // legacy-path control: same dance with legacy exports under own selections
    (void)hokka_doc_select(DOC_PAGE);
    int64_t l=0; const uint8_t *p=hokka_scene_text(0,&l); printf("legacy page scene_text='"); if(p&&l>0)fwrite(p,1,(size_t)l,stdout); printf("'\n");
    (void)hokka_doc_select(DOC_CHROME);
    l=0; p=hokka_scene_text(0,&l); printf("legacy chrome scene_text='"); if(p&&l>0)fwrite(p,1,(size_t)l,stdout); printf("'\n");
    (void)cm;
    return 0;
}
