// probe-batch211.c -- failed owned IMG_ID+BOTH-GATED COUNT discriminator (batch 211, #206)
// Predicted op333 = count over records failed!=0 && dom_dense!=NONE && img_id!=0 && nat!=0 && dec!=0
// (failed + owned + adopted + both-gated ONLY, count charge). Count twin of op315
// (failed owned both-gated count, batch 193) on the img_id term; twins op227
// (failed img_id+both count, batch 106) on the owner gate; twins op327 (batch 205) on the failed gate.
// Probe verifies: op333-pred + op330 (failed bg id both count) == op227 on every stamp;
// op333-pred <= op315 on every stamp. Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-own333</title><style>body{background-image:url(bg333.png)}</style></head><body><p id=pageone>hi</p><img src=page333.png><img src=page2-333.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-own333</title><style>body{background-image:url(cbg333.png)}</style></head><body><p id=chromex>z</p><img src=chrome333.png></body></html>";
static uint64_t R(uint32_t op, uint32_t doc){ return hokka_doc_state_op(op,doc,0,0,0); }
static int rec_failed(uint32_t doc, uint32_t i){ return hokka_doc_state_op(117,doc,i,0,0)!=0; }
static int rec_id(uint32_t doc, uint32_t i){ return hokka_doc_state_op(112,doc,i,0,0)!=0; }
static int bg_ownerless(uint32_t doc, uint32_t i){ return hokka_doc_state_op(118,doc,i,0,0)==4294967295ULL; }
static int nat_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(113,doc,i,0,0)!=0 && hokka_doc_state_op(114,doc,i,0,0)!=0; }
static int dec_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(115,doc,i,0,0)!=0 && hokka_doc_state_op(116,doc,i,0,0)!=0; }
static uint64_t scan333(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s += 1;
  return s;
}
static void show(const char *tag){
  printf("%s\n", tag);
  for (uint32_t doc=0; doc<2; doc++){
    uint64_t p=scan333(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu P333: pred=%llu op333?=%llu part227=%s op227=%llu op330=%llu inside315=%s op315=%llu op316=%llu op317=%llu op327=%llu op328=%llu op329=%llu op318=%llu op319=%llu op320=%llu op312=%llu op313=%llu op314=%llu op324=%llu op325=%llu op326=%llu op228=%llu op229=%llu op253=%llu op254=%llu op255=%llu op261=%llu op263=%llu op275=%llu op276=%llu op277=%llu op232=%llu op233=%llu op234=%llu op211=%llu op288=%llu op289=%llu op290=%llu op291=%llu op306=%llu op309=%llu op310=%llu op311=%llu op321=%llu op322=%llu op323=%llu op330x=%llu op331=%llu op332=%llu\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)p,(unsigned long long)R(333,doc),
      p+R(330,doc)==R(227,doc)?"OK":"MISMATCH",(unsigned long long)R(227,doc),(unsigned long long)R(330,doc),
      p<=R(315,doc)?"OK":"MISMATCH",(unsigned long long)R(315,doc),(unsigned long long)R(316,doc),(unsigned long long)R(317,doc),
      (unsigned long long)R(327,doc),(unsigned long long)R(328,doc),(unsigned long long)R(329,doc),
      (unsigned long long)R(318,doc),(unsigned long long)R(319,doc),(unsigned long long)R(320,doc),
      (unsigned long long)R(312,doc),(unsigned long long)R(313,doc),(unsigned long long)R(314,doc),
      (unsigned long long)R(324,doc),(unsigned long long)R(325,doc),(unsigned long long)R(326,doc),
      (unsigned long long)R(228,doc),(unsigned long long)R(229,doc),(unsigned long long)R(253,doc),(unsigned long long)R(254,doc),
      (unsigned long long)R(255,doc),(unsigned long long)R(261,doc),(unsigned long long)R(263,doc),(unsigned long long)R(275,doc),
      (unsigned long long)R(276,doc),(unsigned long long)R(277,doc),(unsigned long long)R(232,doc),(unsigned long long)R(233,doc),
      (unsigned long long)R(234,doc),(unsigned long long)R(211,doc),(unsigned long long)R(288,doc),(unsigned long long)R(289,doc),
      (unsigned long long)R(290,doc),(unsigned long long)R(291,doc),(unsigned long long)R(306,doc),(unsigned long long)R(309,doc),
      (unsigned long long)R(310,doc),(unsigned long long)R(311,doc),(unsigned long long)R(321,doc),(unsigned long long)R(322,doc),
      (unsigned long long)R(323,doc),(unsigned long long)R(330,doc),(unsigned long long)R(331,doc),(unsigned long long)R(332,doc));
    uint64_t n=R(5,doc);
    for(uint64_t i=0;i<n && i<6;i++){
      printf("    rec%llu img=%llu nat=%llux%llu dec=%llux%llu failed=%llu dom_dense=%llu pred333inc=%d\n",
        (unsigned long long)i,(unsigned long long)hokka_doc_state_op(112,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(113,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(114,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(115,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(116,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(117,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(118,doc,(uint32_t)i,0,0),
        (rec_failed(doc,(uint32_t)i) && !bg_ownerless(doc,(uint32_t)i) && rec_id(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))?1:0);
    }
  }
}
static uint32_t dims_arg1(uint32_t idx, uint32_t failed){ return (failed?0x80000000u:0u)|(idx&0x7FFFFFFFu); }
static void stamp(uint32_t doc,uint32_t idx,uint32_t failed,uint32_t img_id,uint32_t nat_w,uint32_t nat_h,uint32_t dec_w,uint32_t dec_h){
  uint32_t arg2=(nat_w<<16)|nat_h; uint64_t arg_bytes=((uint64_t)img_id<<32)|((uint64_t)dec_w<<16)|dec_h;
  printf("imgop4 doc=%u idx=%u failed=%u img=%u nat=%ux%u dec=%ux%u ret=%llu\n",doc,idx,failed,img_id,nat_w,nat_h,dec_w,dec_h,
    (unsigned long long)hokka_image_op(4,doc,dims_arg1(idx,failed),arg2,arg_bytes));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show("after-loads:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-adopted-nat20x10-dec5x8:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-img9-nat5x5-dec3x7:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-failed-img0-nat9x1-dec2x3:");
  stamp(DOC_PAGE,2,0, 77,9,1,2,3); show("after-page-rec2-bg-adopted-img77-nat9x1-dec2x3:");
  stamp(DOC_PAGE,2,0, 0,9,1,2,3); show("after-page-rec2-bg-adopted-img0-nat9x1-dec2x3:");
  stamp(DOC_PAGE,2,0, 77,9,1,2,3); show("after-page-rec2-bg-adopted-img77-again:");
  stamp(DOC_PAGE,2,1, 77,9,1,2,3); show("after-page-rec2-bg-failed-img77:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-failed-img0-nat9x1-dec2x3-b:");
  stamp(DOC_PAGE,2,1, 0,9,1,0,3); show("after-page-rec2-bg-decw0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,0); show("after-page-rec2-bg-dech0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,0,1,2,3); show("after-page-rec2-bg-natw0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,0,2,3); show("after-page-rec2-bg-nath0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-restored-failed:");
  stamp(DOC_PAGE,0,1, 7,20,10,0,8); show("after-page-rec0-owned-decw0-failed-nat20x10-dec0x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,0); show("after-page-rec0-owned-dech0-nat20x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored:");
  stamp(DOC_PAGE,0,1, 7,0,10,5,8); show("after-page-rec0-owned-natw0-failed-nat0x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,0,5,8); show("after-page-rec0-owned-nath0-nat20x0-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored2:");
  stamp(DOC_PAGE,1,1, 9,5,5,0,7); show("after-page-rec1-owned-failed-decw0-nat5x5-dec0x7:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-restored:");
  stamp(DOC_PAGE,1,1, 9,0,5,3,7); show("after-page-rec1-owned-failed-natw0-nat0x5-dec3x7:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-restored2:");
  stamp(DOC_PAGE,1,1, 9,5,0,3,7); show("after-page-rec1-owned-failed-nath0-nat5x0-dec3x7:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-restored3:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,0); show("after-page-rec1-owned-failed-dech0-nat5x5-dec3x0:");
  stamp(DOC_PAGE,1,1, 9,5,5,3,7); show("after-page-rec1-owned-failed-restored4:");
  stamp(DOC_PAGE,0,1, 7,20,10,5,8); show("after-page-rec0-owned-failed-img7-nat20x10-dec5x8-b2:");
  stamp(DOC_PAGE,0,1, 0,20,10,5,8); show("after-page-rec0-owned-failed-img0-nat20x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored3:");
  stamp(DOC_CHROME,0,1, 11,4,4,2,6); stamp(DOC_CHROME,1,1, 5,6,3,2,1); show("after-chrome-rec0-failed-nat4x4-dec2x6+bg-failed-img5-nat6x3-dec2x1:");
  stamp(DOC_CHROME,1,0, 5,6,3,2,1); show("after-chrome-bg-adopted-img5-nat6x3-dec2x1:");
  printf("life-reset page=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op333=%llu farargs-page=%llu (expect 0 pre-fix)\n",(unsigned long long)hokka_doc_state_op(333,9u,0,0,0),(unsigned long long)hokka_doc_state_op(333,DOC_PAGE,4242u,7u,99ULL));
  return 0;
}
