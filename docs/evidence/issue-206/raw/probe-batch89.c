// probe-batch89.c — pure standing semantic.len discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: after load with NO ensure_semantic consumer, what are
// op8 (BUILD), op175 (any record), op193 fused, dirty flags, sem_text?
// After building page only, what is chrome standing? After dom_set_attr,
// what stands/dirty? After routed reset, what stands?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>probe89-page</title></head><body><h1 id=ph>Page head</h1><p><a href=/x>linktext</a></p><button>Btn</button></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>probe89-chrome</title></head><body><h2 id=ch>Chrome head</h2><p>chrometext</p></body></html>";
static void show(const char *tag){
  printf("%s page8=%llu chrome8=%llu page175=%llu chrome175=%llu page193=%llu chrome193=%llu "
         "pageSemDirty=%llu pageStyleDirty=%llu chromeSemDirty=%llu chromeStyleDirty=%llu "
         "pageSemText=%llu chromeSemText=%llu pageNodes=%llu chromeNodes=%llu\n", tag,
    (unsigned long long)hokka_doc_state_op(8,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(8,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(175,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(175,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(193,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(193,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(37,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(36,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(37,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(36,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(61,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(61,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(0,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(0,DOC_CHROME,0,0,0));
}
static void show_raw(const char *tag){
  /* order: 61 sem_text, 37 sem_dirty, 36 style_dirty, 175, 193 */
  printf("%s page61=%llu chrome61=%llu page37=%llu chrome37=%llu page36=%llu chrome36=%llu page175=%llu chrome175=%llu page193=%llu chrome193=%llu\n", tag,
    (unsigned long long)hokka_doc_state_op(61,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(61,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(37,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(37,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(36,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(36,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(175,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(175,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(193,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(193,DOC_CHROME,0,0,0));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); (void)hokka_load_html(slice_of(kChrome),800.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show_raw("after-loads-no-consumer: ");
  printf("build-page-only via op8 page=%llu\n",(unsigned long long)hokka_doc_state_op(8,DOC_PAGE,0,0,0));
  show_raw("after-build-page-only: ");
  printf("build-chrome via op8 chrome=%llu\n",(unsigned long long)hokka_doc_state_op(8,DOC_CHROME,0,0,0));
  show_raw("after-build-both: ");
  /* set_attr on page h1 via handle (selected page) */
  uint64_t h1=0; { sl_u8 id=slice_of("ph"); h1=hokka_dom_get_by_id(id); }
  printf("h1 handle=%llu\n",(unsigned long long)h1);
  uint32_t r=hokka_dom_set_attr(h1,slice_of("data-x"),slice_of("9"));
  printf("set_attr ret=%u\n",r);
  show_raw("after-page-set_attr: ");
  printf("rebuild-page op8=%llu\n",(unsigned long long)hokka_doc_state_op(8,DOC_PAGE,0,0,0));
  show_raw("after-rebuild-page: ");
  /* routed reset chrome */
  printf("life-reset chrome=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_CHROME,0,0,0));
  show_raw("after-chrome-reset: ");
  printf("page op8 again=%llu\n",(unsigned long long)hokka_doc_state_op(8,DOC_PAGE,0,0,0));
  (void)show;
  return 0;
}
