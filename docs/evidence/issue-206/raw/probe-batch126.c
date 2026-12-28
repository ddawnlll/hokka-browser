// probe-batch126.c — with-img_id decoded-gated decoded-bytes discriminator (batch 126)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) — what do ops 211,212,213,230,231,235,236,238,239,244,245,246,247?
// Predicted op 248 = decoded bytes (dec_w*dec_h*4) over img_id!=0 && dec_w!=0 && dec_h!=0
// (NO failed term, NO nat-nonzero terms): 0 fresh; idx0 adopted 160; idx1 failed 244;
// img0 restamp 160 (236 pinned 24, 239 pinned 0); nat0x5/nat5x0 244 (idx1 dec 84 here,
// 231 pinned 160); dec0x9/dec3x0 160 (idx1 falls, 245 pinned 160, 247 pinned 800);
// idx0-failed 160 (failed toggle moves nothing; idx1 falls at dec_h 0, 239 pinned 160);
// chrome 48; OOR/reset move nothing. Separates from 236 at img0, from 245 at dec0,
// from 231 at nat0, from 239 when not-failed, from 247 by charge (160 vs 800).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-iddecdec</title></head><body><p id=pageone>hi</p><img src=page248.png><img src=page2-248.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-iddecdec</title></head><body><p id=chromex>z</p><img src=chrome248.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 211=%llu 212=%llu 213=%llu 230=%llu 231=%llu 235=%llu 236=%llu 238=%llu 239=%llu 244=%llu 245=%llu 246=%llu 247=%llu 248?=%llu imgs=%llu imgid0=%llu f0=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(230,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(231,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(245,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 211=%llu 212=%llu 213=%llu 230=%llu 231=%llu 235=%llu 236=%llu 238=%llu 239=%llu 244=%llu 245=%llu 246=%llu 247=%llu 248?=%llu imgs=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(230,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(231,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(245,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0));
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
  printf("unknown op248=%llu\n",
    (unsigned long long)hokka_doc_state_op(248,9u,0,0,0));
  printf("capstone op248 page=%llu chrome=%llu op247 page=%llu chrome=%llu op246 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_CHROME,0,0,0));
  return 0;
}
