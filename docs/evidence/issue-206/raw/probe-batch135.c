// probe-batch135.c -- unfailed-natural-bytes discriminator (batch 135)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 5,19,208,209,211,214,249,253,254,256,257? answer?
// Predicted op 257 = sum over records with failed == 0 of nat_w*nat_h*4
// (NO img_id term, NO nat-nonzero terms, NO dec-nonzero terms -- complement twin of
//  failed_image_natural_bytes op 214; partition op257 + op214 == op249 on every stamp):
// fresh (0,0); idx0 adopted not-failed (800,0); idx1 failed (800,0);
// img0 (800,0); nat0x5 (800,0); nat5x0 (800,0); dec0x9 (800,0); dec3x0 (800,0);
// idx0 restamped failed (0,0); chrome failed (0,0); OOR (0,0);
// after page reset (0,0); after page reload (0,0).
// Separates from op 214 (the failed complement) once any unfailed record carries
// natural bytes, from op 249 (ungated total) once any record stands failed at
// nonzero natural bytes, from op 194 (adopted gate) at fresh loads (0=0 overlap
// only after stamps separate), and from op 254 (both-dims gated) at nat0x5
// restamps where the failed record's zero term differs.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-unfailednb</title></head><body><p id=pageone>hi</p><img src=page257.png><img src=page2-257.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-unfailednb</title></head><body><p id=chromex>z</p><img src=chrome257.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page 19=%llu 208=%llu 5=%llu 209=%llu 211=%llu 214=%llu 249=%llu 253=%llu 254=%llu 256=%llu 257?=%llu imgid0=%llu f0=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(254,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 209=%llu 211=%llu 214=%llu 249=%llu 253=%llu 254=%llu 256=%llu 257?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(254,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_CHROME,0,0,0));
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
  printf("unknown op257=%llu\n",
    (unsigned long long)hokka_doc_state_op(257,9u,0,0,0));
  printf("capstone op257 page=%llu chrome=%llu op249 page=%llu chrome=%llu op214 page=%llu chrome=%llu op256 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(257,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0));
  return 0;
}
