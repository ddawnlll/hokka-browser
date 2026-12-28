// probe-batch158.c -- total-decoded-gated-natural-bytes discriminator (batch 158)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 235/247/249/251/254/262/264/265/279/280 answer?
// Predicted op280 = natural bytes of records with dec_w != 0 && dec_h != 0
// (ANY failed, ANY img_id, NO nat-nonzero terms) (ungated twin of
// unfailed_decoded_natural_image_bytes op 264 / failed_decoded_natural_image_bytes op 235;
// nat-charge twin of total_decoded_decoded op281-to-be; parent op247 is img_id-gated):
// fresh (280 0, 264 0, 235 0, 247 0); idx0 adopted img7 nat20x10 dec5x8 (280 800, 264 800, 235 0, 247 800);
// idx1 failed img9 nat5x5 dec3x7 (280 900, 264 800, 235 100, 247 900);
// img0 failed nat9x1 dec2x3 (280 836, 264 800, 235 36, 247 800 -- partition 280==264+235 holds, vs 247 DENIED 836!=800 img_id separation);
// nat0x5 failed img4 dec3x7 (280 800, 264 800, 235 0, 247 800 -- nat-zero charges zero term, partition holds);
// nat5x0 failed img4 (280 800, 264 800, 235 0, 247 800);
// dec0x9 failed img4 nat5x5 (280 800, 264 800, 235 0, 247 800 -- dec-gate drops idx1, idx0 still counts);
// dec3x0 failed img4 (280 800, 264 800, 235 0, 247 800);
// idx0 restamp failed img7 nat20x10 dec5x8 (280 800, 264 0, 235 800, 247 800 -- idx1 behind dec_h 0 dropped);
// chrome failed img11 nat4x4 dec2x6 (280 64);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.
// Same stamps as probe-batch157 (titles/srcs renumbered 158/280); op280 column added, 279 kept as predecessor pin.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-totaldecnatb</title></head><body><p id=pageone>hi</p><img src=page280.png><img src=page2-280.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-totaldecnatb</title></head><body><p id=chromex>z</p><img src=chrome280.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 280?=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(280,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 280?=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(280,DOC_CHROME,0,0,0));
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
  printf("unknown op280=%llu\n",
    (unsigned long long)hokka_doc_state_op(280,9u,0,0,0));
  printf("capstone op280 page=%llu chrome=%llu op226 page=%llu chrome=%llu op243 page=%llu chrome=%llu op267 page=%llu chrome=%llu op241 page=%llu chrome=%llu op249 page=%llu chrome=%llu op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(280,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(280,DOC_CHROME,0,0,0),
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
