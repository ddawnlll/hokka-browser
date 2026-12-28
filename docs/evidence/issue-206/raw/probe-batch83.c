// Probe batch83: grid_text arena tiling/offsets (throwaway).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t legacy_load(const char *h){ hokka_doc_reset(); return hokka_load_html(slice_of(h),800.0f); }
static void dump_slice(uint32_t op,uint32_t doc,uint32_t idx){
  int64_t len=-1; const uint8_t *s=hokka_doc_state_op_text(op,doc,idx,slice_of(""),&len);
  printf("  op%u idx%u len=%lld [",op,idx,(long long)len);
  if(s&&len>0) fwrite(s,1,(size_t)len,stdout); printf("]\n");
}
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-styletext</title><style>"
    "#a{font-family:Page Serif, serif;color:#112233}"
    "#b{font-family:Page Mono}"
    "#g{display:grid;grid-template-columns:10px 20px;"
    "grid-template-rows:5px;grid-template-areas:\"a b\"}"
    "#bg{background-image:url(page-bg.png)}"
    "p::before{content:'page-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-styletext</title><style>"
    "#a{font-family:Chrome Sans;color:#445566}"
    "#b{font-family:Chrome Code}"
    "#g{display:grid;grid-template-columns:1px;"
    "grid-template-rows:2px 3px;grid-template-areas:\"x\"}"
    "#bg{background-image:url(chrome-bg.png)}"
    "p::before{content:'chrome-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";
int main(int argc,char**argv){
  goose_init(argc,argv);
  hokka_doc_select(DOC_PAGE); legacy_load(kPageHtml);
  hokka_doc_select(DOC_CHROME); legacy_load(kChromeHtml);
  hokka_doc_select(DOC_PAGE);
  for(int d=0;d<2;d++){
    uint32_t doc=d?DOC_CHROME:DOC_PAGE;
    printf("%s op57=%llu styles=%llu nodes=%llu\n", d?"chrome":"page",
      (unsigned long long)hokka_doc_state_op(57,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(1,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(0,doc,0,0,0));
    uint64_t n=hokka_doc_state_op(1,doc,0,0,0);
    for(uint64_t i=0;i<n;i++){
      Style_g st=hokka_style_op(doc,(uint32_t)i);
      if(st.grid_cols_len_g||st.grid_rows_len_g||st.grid_areas_len_g||st.grid_name_len_g){
        printf(" rec%llu cols off%u len%u rows off%u len%u areas off%u len%u name off%u len%u\n",
          (unsigned long long)i, st.grid_cols_off_g, st.grid_cols_len_g,
          st.grid_rows_off_g, st.grid_rows_len_g, st.grid_areas_off_g, st.grid_areas_len_g,
          st.grid_name_off_g, st.grid_name_len_g);
        dump_slice(34,doc,(uint32_t)i); dump_slice(35,doc,(uint32_t)i);
        dump_slice(36,doc,(uint32_t)i); dump_slice(37,doc,(uint32_t)i);
      }
    }
    // op54 pre-fix should be empty
    int64_t len=-99; const uint8_t *s=hokka_doc_state_op_text(54,doc,0,slice_of(""),&len);
    printf(" op54 pre-fix len=%lld ptr=%p\n",(long long)len,(void*)s);
  }
  // recompute leg probe: numeric op29 recompute page (arg1 width milli? check later) - just call via doc_state 29 page 800000?
  return 0;
}
