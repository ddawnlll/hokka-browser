// probe3-batch19.c — exact judge sequence for chrome_before capture.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t load_frame(const char *html){ hokka_doc_reset(); return hokka_load_html(slice_of(html), 800.0f); }
static void routed_text(uint32_t op, uint32_t doc, uint32_t arg1, char *out, size_t n){
    int64_t len=0; const uint8_t *p=hokka_doc_state_op_text(op,doc,arg1,slice_of(""),&len);
    size_t c=(p&&len>0)?(size_t)len:0; if(c>=n)c=n-1; if(c)memcpy(out,p,c); out[c]='\0';
    printf(" routed_text op=%u doc=%u len=%lld '%s'\n", op, doc, (long long)len, out);
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    const char *page_html="<html><head><title>page-scene</title><style>p{font-family:PageFont,sans-serif;color:#111111}</style></head><body><p id=marker>page words here</p></body></html>";
    const char *chrome_html="<html><head><title>chrome-scene</title><style>p{font-family:ChromeFont,sans-serif;color:#222222}</style></head><body><p id=marker>chrome words here</p></body></html>";
    char buf[8192];
    (void)hokka_doc_select(DOC_PAGE); load_frame(page_html);
    uint64_t pm=hokka_dom_query_selector(slice_of("#marker"));
    (void)hokka_doc_select(DOC_CHROME); load_frame(chrome_html);
    // judge section 2 reads (scene item/text/font several times) omitted;
    // go straight to section 3 sequence:
    (void)hokka_doc_select(DOC_CHROME);
    printf("set_text=%u\n", hokka_dom_set_text(pm, slice_of("page mutated words")));
    routed_text(15, DOC_PAGE, 0, buf, sizeof(buf));
    int64_t clen0=0; const uint8_t *p=hokka_doc_state_op_text(15, DOC_CHROME, 0, slice_of(""), &clen0);
    printf("direct chrome capture len=%lld ptr=%p\n", (long long)clen0, (void*)p);
    if(p&&clen0>0) fwrite(p,1,(size_t)clen0,stdout);
    printf("\n");
    routed_text(15, DOC_CHROME, 0, buf, sizeof(buf));
    return 0;
}
