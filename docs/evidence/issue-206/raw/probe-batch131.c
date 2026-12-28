// probe-batch131.c -- total both-dims count discriminator (batch 131)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 5,209,211,213,217,227,243,249,250,251,252,253? answer?
// Predicted op 253 = count of records with nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0
// over ALL records (NO failed/img_id terms): the both-dims count of the ungated family.
// 0 fresh; idx0 adopted 1 (213/227 pinned 1, 249 pinned 800/250 pinned 160);
// idx1 failed 2 (227 pinned 1); img0 2 (213 pinned 1, 227 pinned 0 -- img_id separation
// from the adopted/failed-with-id both-dims gates, 251 pinned 2);
// nat0x5/nat5x0 1 (251 pinned 2, 252 pinned 1 -- the nat separation);
// dec0x9/dec3x0 1 (251 pinned 1, 252 pinned 2 -- the dec separation);
// idx0-failed 1 (failed toggle moves nothing; idx 1 drops behind dec_h 0, 232 pinned 1);
// chrome (1,1); OOR/reset move nothing.
// Separates from 213 at img0 (2 vs 1), from 227 at img0 (2 vs 0), from 251 at nat0 (1 vs 2),
// from 252 at dec0 (1 vs 2), from 249/250 at nat0/dec0 (1 here vs 800/160 or 244 there).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-totalbothc</title></head><body><p id=pageone>hi</p><img src=page253.png><img src=page2-253.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-totalbothc</title></head><body><p id=chromex>z</p><img src=chrome253.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 5=%llu 209=%llu 211=%llu 213=%llu 217=%llu 227=%llu 232=%llu 243=%llu 249=%llu 250=%llu 251=%llu 252=%llu 253?=%llu imgid0=%llu f0=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 209=%llu 211=%llu 213=%llu 217=%llu 227=%llu 232=%llu 243=%llu 249=%llu 250=%llu 251=%llu 252=%llu 253?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_CHROME,0,0,0));
}
static uint32_t dims_arg1(uint32_t idx, uint32_t failed){
  return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}
static void stamp(uint32_t doc, uint32_t idx, uint32_t failed, uint32_t img_id,
                  uint32_t nat_w, uint32_t nat_h, uint32_t dec_w, uint32_t dec_h){
  uint32_t arg2 = (nat_w << 16) | nat_h;
  uint64_t arg_bytes = ((uint64_t)img_id << 32) | ((uint64_t)dec_w << 16) | dec_h;
  printf("imgop4 doc=%u idx=%u failed=%u img=%u nat=%ux%u dec=%ux%u ret=%llu\n",
    doc, idx, failed, img_id, nat_w, nat_h, dec_w, dec_h,
    (unsigned long long)hokka_image_op(4,doc,dims_arg1(idx,failed),arg2,arg_bytes));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show("after-loads:");
  stamp(DOC_PAGE,0,0, 7, 20,10, 5,8);
  show("after-page-idx0-adopted-nat20x10-dec5x8:");
  stamp(DOC_PAGE,1,1, 9, 5,5, 3,7);
  show("after-page-idx1-failed-nat5x5-dec3x7:");
  stamp(DOC_PAGE,1,1, 0, 9,1, 2,3);
  show("after-page-idx1-failed-img0-nat9x1-dec2x3:");
  stamp(DOC_PAGE,1,1, 4, 0,5, 3,7);
  show("after-page-idx1-failed-nat0x5-dec3x7:");
  stamp(DOC_PAGE,1,1, 4, 5,0, 3,7);
  show("after-page-idx1-failed-nat5x0-dec3x7:");
  stamp(DOC_PAGE,1,1, 4, 5,5, 0,9);
  show("after-page-idx1-failed-nat5x5-dec0x9:");
  stamp(DOC_PAGE,1,1, 4, 5,5, 3,0);
  show("after-page-idx1-failed-nat5x5-dec3x0:");
  stamp(DOC_PAGE,0,1, 7, 20,10, 5,8);
  show("after-page-idx0-restamp-failed:");
  stamp(DOC_CHROME,0,1, 11, 4,4, 2,6);
  show("after-chrome-idx0-failed-nat4x4-dec2x6:");
  stamp(DOC_PAGE,99,1, 3, 8,8, 8,8);
  show("after-oor-stamp:");
  printf("life-reset page=%llu\n",
    (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op253=%llu\n",
    (unsigned long long)hokka_doc_state_op(253,9u,0,0,0));
  printf("capstone op253 page=%llu chrome=%llu op252 page=%llu chrome=%llu op251 page=%llu chrome=%llu op213 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(253,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0));
  return 0;
}
