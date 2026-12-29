// probe-batch168.c -- background-image (ownerless) DECODED bytes discriminator (batch 168)
// Predicted op290 = sum dec_w*dec_h*4 over dom_dense==NONE_U32 records (ownerless gate
// + decoded charge only; NO failed/img_id/nat/dec-nonzero terms).
// Runs on PRE-fix build: op290 reads 0 (fallback); companion ops pinned per record.
// Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).
// Reads: 19 fused core, 208 core, 5 image count, 249 total natural bytes,
// 250 total decoded bytes, 286 id-natural decoded bytes, 287 id-natural
// natural bytes, 288 bg count, 289 bg natural bytes, 290? predicted,
// 258 unfailed decoded bytes, 211 failed count, 256 unfailed count.
// Per-record: 112 img_id, 113 nat_w, 114 nat_h, 115 dec_w, 116 dec_h,
// 117 failed, 118 dom_dense.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-bg290</title><style>body{background-image:url(bg290.png)}</style></head><body><p id=pageone>hi</p><img src=page290.png><img src=page2-290.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-bg290</title><style>body{background-image:url(cbg290.png)}</style></head><body><p id=chromex>z</p><img src=chrome290.png></body></html>";
static uint64_t R(uint32_t op, uint32_t doc){ return hokka_doc_state_op(op,doc,0,0,0); }
static uint64_t owned_dec_bytes(uint32_t doc){
  uint64_t n=R(5,doc); uint64_t s=0;
  for(uint64_t i=0;i<n;i++){ if(hokka_doc_state_op(118,doc,(uint32_t)i,0,0)!=4294967295ULL){ s+=hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4ULL; } }
  return s;
}
static uint64_t bg_scan_dec_bytes(uint32_t doc){
  uint64_t n=R(5,doc); uint64_t s=0;
  for(uint64_t i=0;i<n;i++){ if(hokka_doc_state_op(118,doc,(uint32_t)i,0,0)==4294967295ULL){ s+=hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4ULL; } }
  return s;
}
static void show(const char *tag){
  printf("%s\n", tag);
  for (uint32_t doc=0; doc<2; doc++){
    printf("  doc%u 19=%llu 208=%llu 5=%llu 249=%llu 250=%llu 286=%llu 287=%llu 288=%llu 289=%llu 290?=%llu ownedScanDec=%llu bgScanDec=%llu 258=%llu 211=%llu 256=%llu part=%s\n",
      doc,
      (unsigned long long)R(19,doc),
      (unsigned long long)R(208,doc),
      (unsigned long long)R(5,doc),
      (unsigned long long)R(249,doc),
      (unsigned long long)R(250,doc),
      (unsigned long long)R(286,doc),
      (unsigned long long)R(287,doc),
      (unsigned long long)R(288,doc),
      (unsigned long long)R(289,doc),
      (unsigned long long)R(290,doc),
      (unsigned long long)owned_dec_bytes(doc),
      (unsigned long long)bg_scan_dec_bytes(doc),
      (unsigned long long)R(258,doc),
      (unsigned long long)R(211,doc),
      (unsigned long long)R(256,doc),
      bg_scan_dec_bytes(doc)+owned_dec_bytes(doc)==R(250,doc) ? "OK" : "MISMATCH");
    uint64_t n = R(5,doc);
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
  show("after-page-rec1-failed-img9:");
  stamp(DOC_PAGE,2,1, 0, 9,1, 2,3);
  show("after-page-rec2-bg-failed-img0-nat9x1-dec2x3:");
  stamp(DOC_PAGE,1,1, 0, 5,5, 3,7);
  show("after-page-rec1-restamp-img0:");
  stamp(DOC_PAGE,2,0, 77, 9,1, 2,3);
  show("after-page-rec2-bg-adopted-img77:");
  stamp(DOC_PAGE,2,1, 0, 0,1, 2,3);
  show("after-page-rec2-bg-natw0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0, 9,1, 0,3);
  show("after-page-rec2-bg-decw0:");
  stamp(DOC_PAGE,2,1, 0, 9,1, 2,0);
  show("after-page-rec2-bg-dech0:");
  stamp(DOC_CHROME,0,1, 11, 4,4, 2,6);
  stamp(DOC_CHROME,1,0, 0, 6,3, 2,1);
  show("after-chrome-rec0-failed+rec1-bg-nat6x3-dec2x1:");
  printf("life-reset page=%llu\n", (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op290=%llu farargs-page=%llu (expect 0 pre-fix / 0 gated)\n",
    (unsigned long long)hokka_doc_state_op(290,9u,0,0,0),
    (unsigned long long)hokka_doc_state_op(290,DOC_PAGE,4242u,7u,99ULL));
  return 0;
}
