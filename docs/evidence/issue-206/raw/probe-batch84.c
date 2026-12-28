// Probe batch84: atom_bytes arena contents/offsets (throwaway).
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
  printf("  textop%u idx%u len=%lld [",op,idx,(long long)len);
  if(s&&len>0) fwrite(s,1,(size_t)len,stdout); printf("]\n");
}
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-atombuf</title></head><body>"
    "<div id=pageone class=alpha data-page-marker=1>hi</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-atombuf</title></head><body>"
    "<p id=chromex data-chrome-marker=2>z</p>"
    "</body></html>";
int main(int argc,char**argv){
  goose_init(argc,argv);
  hokka_doc_select(DOC_PAGE); legacy_load(kPageHtml);
  hokka_doc_select(DOC_CHROME); legacy_load(kChromeHtml);
  hokka_doc_select(DOC_PAGE);
  for(int d=0;d<2;d++){
    uint32_t doc=d?DOC_CHROME:DOC_PAGE;
    printf("%s op63(atom_bytes)=%llu op56(spans)=%llu op67(base)=%llu op64(buckets)=%llu nodes=%llu\n", d?"chrome":"page",
      (unsigned long long)hokka_doc_state_op(63,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(56,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(67,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(64,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(0,doc,0,0,0));
    uint64_t n=hokka_doc_state_op(56,doc,0,0,0);
    for(uint64_t i=0;i<n;i++){
      uint64_t start=hokka_doc_state_op(157,doc,(uint32_t)i,0,0);
      uint64_t len=hokka_doc_state_op(158,doc,(uint32_t)i,0,0);
      printf(" span%llu start=%llu len=%llu :", (unsigned long long)i,(unsigned long long)start,(unsigned long long)len);
      dump_slice(43,doc,(uint32_t)i);
      if(i>60) break;
    }
    int64_t len=-99; const uint8_t *s=hokka_doc_state_op_text(55,doc,0,slice_of(""),&len);
    printf(" textop55 pre-fix len=%lld\n",(long long)len);
    // charset hint leg probe: arm + read text op25
    dump_slice(25,doc,0);
  }
  // recompute probe: numeric op29 in named doc, then recount
  printf("recompute page ret=%llu\n",(unsigned long long)hokka_doc_state_op(29,DOC_PAGE,800000,0,0));
  printf("after recompute page op63=%llu op56=%llu chrome op63=%llu op56=%llu\n",
    (unsigned long long)hokka_doc_state_op(63,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(56,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(63,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(56,DOC_CHROME,0,0,0));
  return 0;
}
