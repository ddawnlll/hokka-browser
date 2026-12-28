// probe-batch166.c -- background-image (ownerless, dom_dense==NONE_U32) discriminator (batch 166)
// Predicted op288 = count of dom_dense==NONE_U32 records (NO failed/img/nat/dec terms):
// fresh page 1 (one bg record among? records), chrome 0/1?. Stamps move other totals only.
// Runs on PRE-fix build: op288 reads 0 (fallback); companion ops 5/118/112-117 pinned per record.
// Fixture: page has <style> body{background-image:url(bg288.png)} + 2 <img>; chrome has <style> + 1 <img>.
// Question: are bg records registered at LOAD or only after compute (layout/style resolve)?
// Probe prints per-record 112..118 + counts 5/249/250/284/243/256 + core 19/208 after load, stamp, reset, reload.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-bg288</title><style>body{background-image:url(bg288.png)}</style></head><body><p id=pageone>hi</p><img src=page288.png><img src=page2-288.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-bg288</title><style>body{background-image:url(cbg288.png)}</style></head><body><p id=chromex>z</p><img src=chrome288.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  for (uint32_t doc=0; doc<2; doc++){
    printf("  doc%u 19=%llu 208=%llu 5=%llu 284=%llu 249=%llu 243=%llu 256=%llu 211=%llu 288?=%llu\n",
      doc,
      (unsigned long long)hokka_doc_state_op(19,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(208,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(5,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(284,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(249,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(243,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(256,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(211,doc,0,0,0),
      (unsigned long long)hokka_doc_state_op(288,doc,0,0,0));
    uint64_t n = hokka_doc_state_op(5,doc,0,0,0);
    for (uint64_t i=0;i<n && i<6;i++){
      printf("    rec%llu img=%llu nat=%llux%llu dec=%llux%llu failed=%llu dom_dense=%llu\n",
        (unsigned long long)i,
        (unsigned long long)hokka_doc_state_op(112,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(113,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(114,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(115,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(116,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(117,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(118,doc,(uint32_t)i,0,0));
    }
  }
}
static uint32_t dims_arg1(uint32_t idx, uint32_t failed){ return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu); }
static void stamp(uint32_t doc, uint32_t idx, uint32_t failed, uint32_t img_id, uint32_t nat_w, uint32_t nat_h, uint32_t dec_w, uint32_t dec_h){
  uint32_t arg2 = (nat_w << 16) | nat_h;
  uint64_t arg_bytes = ((uint64_t)img_id << 32) | ((uint64_t)dec_w << 16) | dec_h;
  printf("imgop4 doc=%u idx=%u failed=%u img=%u nat=%ux%u dec=%ux%u ret=%llu\n", doc, idx, failed, img_id, nat_w, nat_h, dec_w, dec_h,
    (unsigned long long)hokka_image_op(4,doc,dims_arg1(idx,failed),arg2,arg_bytes));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show("after-loads:");
  stamp(DOC_PAGE,0,0, 7, 20,10, 5,8);
  show("after-page-rec0-adopted:");
  stamp(DOC_PAGE,1,1, 9, 5,5, 3,7);
  show("after-page-rec1-failed:");
  stamp(DOC_PAGE,2,1, 0, 9,1, 2,3);
  show("after-page-rec2-failed-img0:");
  stamp(DOC_CHROME,0,1, 11, 4,4, 2,6);
  show("after-chrome-rec0-failed:");
  printf("life-reset page=%llu\n", (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op288=%llu\n", (unsigned long long)hokka_doc_state_op(288,9u,0,0,0));
  return 0;
}
