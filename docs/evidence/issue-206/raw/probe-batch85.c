// Probe batch85: script_flags bytes + recompute lifecycle (throwaway).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static uint32_t legacy_load(const char *h){ hokka_doc_reset(); return hokka_load_html(slice_of(h),800.0f); }
static const char LOOP = 0;
static void dump56(uint32_t doc){
  int64_t len=-99; const uint8_t *s=hokka_doc_state_op_text(56,doc,4242,slice_of(""),&len);
  printf("  textop56 len=%lld bytes=[", (long long)len);
  if(s&&len>0){ for(int64_t i=0;i<len;i++) printf("%u%s",(unsigned)s[i], i+1<len?",":""); }
  printf("]\n");
}
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-scriptflags</title></head><body>"
    "<p id=pageone>hi</p>"
    "<script type=\"module\">var pageModule = 1;</script>"
    "<script>var pageClassic = 2;</script>"
    "<script type=\"MODULE\">var pageModuleUpper = 3;</script>"
    "<script src=page-ext.js></script>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-scriptflags</title></head><body>"
    "<p id=chromex>z</p>"
    "<script>var chromeClassic = 4;</script>"
    "<script type=\"text/javascript\">var chromeTyped = 5;</script>"
    "<script type=\"module\" src=chrome-ext.js></script>"
    "</body></html>";
int main(int argc,char**argv){
  (void)LOOP;
  goose_init(argc,argv);
  hokka_doc_select(DOC_PAGE); legacy_load(kPageHtml);
  hokka_doc_select(DOC_CHROME); legacy_load(kChromeHtml);
  hokka_doc_select(DOC_PAGE);
  for(int d=0;d<2;d++){
    uint32_t doc=d?DOC_CHROME:DOC_PAGE;
    uint64_t flags=hokka_doc_state_op(60,doc,0,0,0);
    uint64_t scripts=hokka_doc_state_op(3,doc,0,0,0);
    printf("%s op60(script_flags)=%llu op3(scripts)=%llu nodes=%llu title_len_op80=%llu\n", d?"chrome":"page",
      (unsigned long long)flags,(unsigned long long)scripts,
      (unsigned long long)hokka_doc_state_op(0,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(80,doc,0,0,0));
    for(uint64_t i=0;i<flags;i++){
      printf("  flag[%llu] op28=%llu src_len=%lld code_probe=",
        (unsigned long long)i,(unsigned long long)hokka_doc_state_op(28,doc,(uint32_t)i,0,0),
        (long long)0);
      int64_t sl=-1; const uint8_t *sr=hokka_doc_state_op_text(2,doc,(uint32_t)i,slice_of(""),&sl);
      printf("src_len=%lld [",(long long)sl); if(sr&&sl>0) fwrite(sr,1,(size_t)sl,stdout); printf("]\n");
      int64_t cl=-1; const uint8_t *co=hokka_doc_state_op_text(3,doc,(uint32_t)i,slice_of(""),&cl);
      printf("      code_len=%lld [",(long long)cl); if(co&&cl>0) fwrite(co,1,(size_t)cl,stdout); printf("]\n");
    }
    dump56(doc);
  }
  printf("recompute page ret=%llu\n",(unsigned long long)hokka_doc_state_op(29,DOC_PAGE,800000,0,0));
  printf("after recompute page op60=%llu chrome op60=%llu\n",
    (unsigned long long)hokka_doc_state_op(60,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(60,DOC_CHROME,0,0,0));
  for(uint64_t i=0;i<4;i++) printf(" page flag[%llu]=%llu\n",(unsigned long long)i,(unsigned long long)hokka_doc_state_op(28,DOC_PAGE,(uint32_t)i,0,0));
  printf("recompute chrome ret=%llu\n",(unsigned long long)hokka_doc_state_op(29,DOC_CHROME,800000,0,0));
  printf("after chrome recompute page op60=%llu chrome op60=%llu\n",
    (unsigned long long)hokka_doc_state_op(60,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(60,DOC_CHROME,0,0,0));
  /* script-set-code leg probe: text op 12 on page script 1 then flags */
  int64_t rl=-1; const uint8_t *r=hokka_doc_state_op_text(12,DOC_PAGE,1,slice_of("var pageClassic = 22;"),&rl);
  printf("set-code page idx1 ret_len=%lld [%.*s] op60=%llu flag1=%llu\n",(long long)rl,(int)(rl>0?rl:0), r?"x":"", (unsigned long long)hokka_doc_state_op(60,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(28,DOC_PAGE,1,0,0));
  dump56(DOC_PAGE); dump56(DOC_CHROME);
  /* bogus set-code idx */
  rl=-1; r=hokka_doc_state_op_text(12,DOC_PAGE,99,slice_of("x"),&rl);
  printf("set-code bogus ret=[%.*s] op60=%llu scripts=%llu\n",(int)(rl>0?rl:0), r?"x":"", (unsigned long long)hokka_doc_state_op(60,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(3,DOC_PAGE,0,0,0));
  return 0;
}
