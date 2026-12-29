// probe-batch185.c -- background BOTH-GATED NATURAL BYTES discriminator (batch 185, #206)
// Predicted op307 = sum(nat_w*nat_h*4 for records dom_dense==NONE && nat!=0 && dec!=0)
// (ownerless + both-gated ONLY; NO failed/img_id terms) -- natural-bytes twin of op254
// on the ownerless gate; partition vs owned-both-natbytes scan on op254 (total both
// natural bytes 254), mirroring batch184 (bgbothC 306 + owned scan == op253).
// Fixture: page <style> bg + 2 <img> (bg idx2); chrome <style> bg + 1 <img> (bg idx1).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-bg307</title><style>body{background-image:url(bg307.png)}</style></head><body><p id=pageone>hi</p><img src=page307.png><img src=page2-307.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-bg307</title><style>body{background-image:url(cbg307.png)}</style></head><body><p id=chromex>z</p><img src=chrome307.png></body></html>";
static uint64_t R(uint32_t op, uint32_t doc){ return hokka_doc_state_op(op,doc,0,0,0); }
static int bg_ownerless(uint32_t doc, uint32_t i){ return hokka_doc_state_op(118,doc,i,0,0)==4294967295ULL; }
static int nat_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(113,doc,i,0,0)!=0 && hokka_doc_state_op(114,doc,i,0,0)!=0; }
static uint64_t ownnatc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t ownnatb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t ownnatdecb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static int dec_gated(uint32_t doc, uint32_t i){ return hokka_doc_state_op(115,doc,i,0,0)!=0 && hokka_doc_state_op(116,doc,i,0,0)!=0; }
static uint64_t bgbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t ownbothc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static uint64_t bgbothnb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t ownbothnb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(!bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(113,doc,(uint32_t)i,0,0)*hokka_doc_state_op(114,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t bgbothdb(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i) && dec_gated(doc,(uint32_t)i))
    s += hokka_doc_state_op(115,doc,(uint32_t)i,0,0)*hokka_doc_state_op(116,doc,(uint32_t)i,0,0)*4;
  return s;
}
static uint64_t bgnatc(uint32_t doc){
  uint64_t n=R(5,doc), s=0;
  for(uint64_t i=0;i<n;i++) if(bg_ownerless(doc,(uint32_t)i) && nat_gated(doc,(uint32_t)i)) s+=1;
  return s;
}
static void show(const char *tag){
  printf("%s\n", tag);
  for (uint32_t doc=0; doc<2; doc++){
    uint64_t own = ownnatc(doc), bg = bgnatc(doc);
    uint64_t ownb = ownnatb(doc);
    uint64_t owndecb = ownnatdecb(doc);
    printf("  doc%u 19=%llu 208=%llu 5=%llu 252=%llu 303=%llu 304=%llu 305?=%llu ownnatdecB=%llu bgnatdecB(302)=%llu part283=%s 300=%llu 301=%llu 302=%llu 288=%llu 289=%llu 290=%llu 291=%llu 292=%llu 293=%llu 294=%llu 295=%llu 296=%llu 297=%llu 298=%llu 299=%llu 211=%llu 256=%llu 251=%llu 280=%llu 281=%llu 282=%llu 283=%llu\n",
      doc,(unsigned long long)R(19,doc),(unsigned long long)R(208,doc),(unsigned long long)R(5,doc),
      (unsigned long long)R(252,doc),(unsigned long long)R(303,doc),(unsigned long long)R(304,doc),(unsigned long long)R(305,doc),(unsigned long long)owndecb,(unsigned long long)R(302,doc),
      owndecb+R(302,doc)==R(283,doc)?"OK":"MISMATCH",
      (unsigned long long)R(300,doc),(unsigned long long)R(301,doc),(unsigned long long)R(302,doc),
      (unsigned long long)R(288,doc),(unsigned long long)R(289,doc),(unsigned long long)R(290,doc),
      (unsigned long long)R(291,doc),(unsigned long long)R(292,doc),(unsigned long long)R(293,doc),
      (unsigned long long)R(294,doc),(unsigned long long)R(295,doc),(unsigned long long)R(296,doc),
      (unsigned long long)R(297,doc),(unsigned long long)R(298,doc),(unsigned long long)R(299,doc),
      (unsigned long long)R(211,doc),(unsigned long long)R(256,doc),(unsigned long long)R(251,doc),
      (unsigned long long)R(280,doc),(unsigned long long)R(281,doc),
      (unsigned long long)R(282,doc),(unsigned long long)R(283,doc));
    { uint64_t bc=bgbothc(doc), oc=ownbothc(doc);
      uint64_t bnb=bgbothnb(doc), onb=ownbothnb(doc);
      printf("  doc%u BOTH: bgbothC=%llu ownbothC=%llu part253=%s op253=%llu op306=%llu op254=%llu op255=%llu op300=%llu op303=%llu bgbothNB=%llu ownbothNB=%llu part254=%s op307?=%llu bgbothDBscan=%llu\n",
        doc,(unsigned long long)bc,(unsigned long long)oc,
        bc+oc==R(253,doc)?"OK":"MISMATCH",
        (unsigned long long)R(253,doc),(unsigned long long)R(306,doc),
        (unsigned long long)R(254,doc),(unsigned long long)R(255,doc),
        (unsigned long long)R(300,doc),(unsigned long long)R(303,doc),
        (unsigned long long)bnb,(unsigned long long)onb,
        bnb+onb==R(254,doc)?"OK":"MISMATCH",
        (unsigned long long)R(307,doc),(unsigned long long)bgbothdb(doc)); }
    uint64_t n=R(5,doc);
    for(uint64_t i=0;i<n && i<6;i++){
      printf("    rec%llu img=%llu nat=%llux%llu dec=%llux%llu failed=%llu dom_dense=%llu\n",
        (unsigned long long)i,(unsigned long long)hokka_doc_state_op(112,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(113,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(114,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(115,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(116,doc,(uint32_t)i,0,0),
        (unsigned long long)hokka_doc_state_op(117,doc,(uint32_t)i,0,0),(unsigned long long)hokka_doc_state_op(118,doc,(uint32_t)i,0,0));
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
  stamp(DOC_PAGE,1,1, 0,5,5,3,7); show("after-page-rec1-restamp-img0:");
  stamp(DOC_PAGE,2,0, 77,9,1,2,3); show("after-page-rec2-bg-adopted-img77:");
  stamp(DOC_PAGE,2,1, 0,9,1,0,3); show("after-page-rec2-bg-decw0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,0); show("after-page-rec2-bg-dech0-nat9x1:");
  stamp(DOC_PAGE,2,1, 0,0,1,2,3); show("after-page-rec2-bg-natw0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,0,2,3); show("after-page-rec2-bg-nath0-dec2x3:");
  stamp(DOC_PAGE,2,1, 0,9,1,2,3); show("after-page-rec2-bg-restored:");
  stamp(DOC_PAGE,0,1, 7,20,10,0,8); show("after-page-rec0-owned-decw0-nat20x10-dec0x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,0); show("after-page-rec0-owned-dech0-nat20x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored:");
  stamp(DOC_PAGE,0,1, 7,0,10,5,8); show("after-page-rec0-owned-natw0-nat0x10-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,0,5,8); show("after-page-rec0-owned-nath0-nat20x0-dec5x8:");
  stamp(DOC_PAGE,0,0, 7,20,10,5,8); show("after-page-rec0-owned-restored2:");
  stamp(DOC_CHROME,0,1, 11,4,4,2,6); stamp(DOC_CHROME,1,0, 0,6,3,2,1); show("after-chrome-rec0-failed-nat4x4-dec2x6+bg-nat6x3-dec2x1:");
  printf("life-reset page=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op307=%llu farargs-page=%llu (expect 0 pre-fix)\n",(unsigned long long)hokka_doc_state_op(307,9u,0,0,0),(unsigned long long)hokka_doc_state_op(307,DOC_PAGE,4242u,7u,99ULL));
  return 0;
}
