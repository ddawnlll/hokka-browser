// probe4-batch19.c — replicate judge sections 1-3 exactly.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
#define DOC_UNKNOWN 9u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t load_frame(const char *html){ hokka_doc_reset(); return hokka_load_html(slice_of(html), 800.0f); }
static void routed_text(uint32_t op, uint32_t doc, uint32_t arg1, char *out, size_t n){
    int64_t len=0; const uint8_t *p=hokka_doc_state_op_text(op,doc,arg1,slice_of(""),&len);
    size_t c=(p&&len>0)?(size_t)len:0; if(c>=n)c=n-1; if(c)memcpy(out,p,c); out[c]='\0';
}
static void copy_text(const uint8_t *p, int64_t len, char *out, size_t n){
    size_t c=(p&&len>0)?(size_t)len:0; if(c>=n)c=n-1; if(c)memcpy(out,p,c); out[c]='\0';
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    const char *page_html="<html><head><title>page-scene</title><style>p{font-family:PageFont,sans-serif;color:#111111}</style></head><body><p id=marker>page words here</p></body></html>";
    const char *chrome_html="<html><head><title>chrome-scene</title><style>p{font-family:ChromeFont,sans-serif;color:#222222}</style></head><body><p id=marker>chrome words here</p></body></html>";
    char buf[8192]; int64_t slen=0;
    (void)hokka_doc_select(DOC_PAGE); load_frame(page_html);
    uint64_t pm=hokka_dom_query_selector(slice_of("#marker"));
    (void)hokka_doc_select(DOC_CHROME); load_frame(chrome_html);
    uint64_t cm=hokka_dom_query_selector(slice_of("#marker"));
    (void)cm;
    // section 2 page selection
    (void)hokka_doc_select(DOC_PAGE);
    SceneItem_g a=hokka_scene_item_op(DOC_PAGE,0); SceneItem_g b=hokka_scene_item_op(DOC_CHROME,0);
    printf("items page doc=%u chrome doc=%u kinds %u %u slots %u %u\n", a.doc_id_g,b.doc_id_g,a.kind_g,b.kind_g,a.dom_slot_g,b.dom_slot_g);
    routed_text(15,DOC_CHROME,0,buf,sizeof(buf)); printf("chrome text='%s'\n",buf);
    routed_text(15,DOC_PAGE,0,buf,sizeof(buf)); printf("page text='%s'\n",buf);
    routed_text(16,DOC_CHROME,0,buf,sizeof(buf)); printf("chrome font='%s'\n",buf);
    routed_text(16,DOC_PAGE,0,buf,sizeof(buf)); printf("page font='%s'\n",buf);
    routed_text(15,DOC_CHROME,9999,buf,sizeof(buf)); printf("chrome 9999='%s'\n",buf);
    SceneItem_g z1=hokka_scene_item_op(DOC_CHROME,9999); printf("zero9999 kind=%u doc=%u w=%f\n",z1.kind_g,z1.doc_id_g,z1.w_g);
    SceneItem_g z2=hokka_scene_item_op(DOC_UNKNOWN,0); printf("zero unk kind=%u doc=%u\n",z2.kind_g,z2.doc_id_g);
    // section 2 mirror
    (void)hokka_doc_select(DOC_CHROME);
    SceneItem_g c=hokka_scene_item_op(DOC_PAGE,0); printf("mirror page item doc=%u\n",c.doc_id_g);
    routed_text(15,DOC_PAGE,0,buf,sizeof(buf)); printf("mirror page text='%s'\n",buf);
    // section 3
    (void)hokka_doc_select(DOC_CHROME);
    printf("set_text=%u\n", hokka_dom_set_text(pm, slice_of("page mutated words")));
    routed_text(15,DOC_PAGE,0,buf,sizeof(buf)); printf("page after set='%s'\n",buf);
    int64_t clen0=0; char chrome_before[256];
    copy_text(hokka_doc_state_op_text(15,DOC_CHROME,0,slice_of(""),&clen0), clen0, chrome_before, sizeof(chrome_before));
    printf("chrome_before len=%lld '%s'\n",(long long)clen0,chrome_before);
    printf("recompute page=%llu\n",(unsigned long long)hokka_doc_state_op(29,DOC_PAGE,800000,0,0));
    routed_text(15,DOC_PAGE,0,buf,sizeof(buf)); printf("page after recompute='%s'\n",buf);
    routed_text(15,DOC_CHROME,0,buf,sizeof(buf)); printf("chrome after='%s' equal=%d\n",buf,strcmp(buf,chrome_before)==0);
    (void)slen;
    return 0;
}
