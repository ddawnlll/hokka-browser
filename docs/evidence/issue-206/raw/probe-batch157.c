// probe-batch157.c -- unfailed-img_id+natural-gated-count discriminator (batch 157)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 226/243/260/270/274/275/276/277/278/279 answer?
// Predicted op279 = count of records with failed == 0 && img_id != 0
// && nat_w != 0 && nat_h != 0 && (NO dec term) (complement twin of
// failed_id_natural_image_count op 226; count twin of
// unfailed_id_natural_natural_image_bytes op 274 and
// unfailed_id_natural_decoded_image_bytes op 278 on the same gate;
// partition op279+op226==op243 on EVERY stamp EXCEPT img_id-0 and
// nat-zero stamps, where the parent counts records the twins both
// drop -- DENIED pinned there):
// fresh (279 0, 226 0, 243 0); idx0 adopted img7 nat20x10 dec5x8 (279 1, 226 0, 243 1);
// idx1 failed img9 nat5x5 dec3x7 (279 1, 226 1, 243 2);
// img0 failed nat9x1 dec2x3 (279 1, 226 0, 243 1 -- partition HOLDS 1+0==1: the img_id-0 parent counts NOTHING there, both records zero terms);
// nat0x5 failed img4 (279 1, 226 0, 243 2 -- partition DENIED 1+0 != 2);
// nat5x0 failed img4 (279 1, 226 0, 243 2 -- DENIED);
// dec0x9 failed img4 (279 1, 226 1, 243 2 -- NO dec term, partition holds);
// dec3x0 failed img4 (279 1, 226 1, 243 2);
// idx0 restamped failed (279 0, 226 1, 243 2 -- idx1 behind dec_h 0 still counts, NO dec term);
// chrome failed img11 nat4x4 dec2x6 (279 0, 226 1, 243 1);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.
// Same stamps as probe-batch156 (titles/srcs renumbered 157/279); op226/243 columns added.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-unfailedidnatcnt</title></head><body><p id=pageone>hi</p><img src=page279.png><img src=page2-279.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-unfailedidnatcnt</title></head><body><p id=chromex>z</p><img src=chrome279.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 279?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(258,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(259,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(260,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(261,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(262,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(263,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(255,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(234,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(245,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(269,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(248,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(279,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 279?=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(246,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(251,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(252,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(253,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(257,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(258,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(259,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(260,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(261,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(262,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(263,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(255,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(234,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(245,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(269,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(247,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(248,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(279,DOC_CHROME,0,0,0));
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
  printf("unknown op279=%llu\n",
    (unsigned long long)hokka_doc_state_op(279,9u,0,0,0));
  printf("capstone op279 page=%llu chrome=%llu op226 page=%llu chrome=%llu op243 page=%llu chrome=%llu op267 page=%llu chrome=%llu op241 page=%llu chrome=%llu op249 page=%llu chrome=%llu op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(279,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(279,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(267,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(267,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(249,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(266,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(266,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(250,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(265,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(265,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(264,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(264,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(244,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(256,DOC_CHROME,0,0,0));
  return 0;
}
