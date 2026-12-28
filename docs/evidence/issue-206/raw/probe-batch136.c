// probe-batch136.c -- unfailed-decoded-bytes discriminator (batch 136)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 5,19,208,212,214,215,249,250,255,256,257,258? answer?
// Predicted op 258 = sum over records with failed == 0 of dec_w*dec_h*4
// (NO img_id term, NO nat-nonzero terms, NO dec-nonzero terms -- complement twin of
//  failed_image_decoded_bytes op 215; decoded twin of unfailed_natural_image_bytes op 257;
//  partition op258 + op215 == op250 on every stamp):
// fresh (0,0); idx0 adopted (160,0); idx1 failed (160,0); img0 (160,0);
// nat0x5 (160,0); nat5x0 (160,0); dec0x9 (160,0); dec3x0 (160,0);
// idx0 restamped failed (0,0); chrome failed (0,0); OOR (0,0);
// after page reset (0,0); after page reload (0,0).
// Separates from op 215 (the failed complement) once any unfailed record carries
// decoded bytes, from op 250 (ungated total) once any record stands failed at
// nonzero decoded bytes, from op 212 (adopted gate) at idx1-failed img9 (244 vs 160),
// and from op 257 (natural twin) at idx0-adopted (800 nat vs 160 dec).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-unfaileddecb</title></head><body><p id=pageone>hi</p><img src=page258.png><img src=page2-258.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-unfaileddecb</title></head><body><p id=chromex>z</p><img src=chrome258.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page 19=%llu 208=%llu 5=%llu 212=%llu 214=%llu 215=%llu 249=%llu 250=%llu 255=%llu 256=%llu 257=%llu 258?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(255,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(258,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 212=%llu 214=%llu 215=%llu 249=%llu 250=%llu 255=%llu 256=%llu 257=%llu 258?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(255,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(258,DOC_CHROME,0,0,0));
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
  printf("unknown op258=%llu\n",
    (unsigned long long)hokka_doc_state_op(258,9u,0,0,0));
  printf("capstone op258 page=%llu chrome=%llu op250 page=%llu chrome=%llu op215 page=%llu chrome=%llu op256 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(258,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(258,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0));
  return 0;
}
