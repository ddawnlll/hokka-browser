// probe-batch163.c -- id+natural-count discriminator (batch 163)
// Predicted op285 = count(img_id!=0 && nat_w!=0 && nat_h!=0, ANY failed, NO dec):
// fresh 0/0; adopted 1/0; failed 2/0; img0 1/0; nat0x5 1/0; nat5x0 1/0; dec0x9 2/0; dec3x0 2/0;
// restamp-failed 2/0; chrome 2/1; reset 0/1; reload 0/1. Partition op279+op226==op285 everywhere.
// probe-batch163.c -- total-image-count discriminator (batch 162)
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 211/243/251/252/253/256/283/284 answer?
// Predicted op284 = record count of every image record
// (ANY failed, ANY img_id, NO nat/dec terms -- the ungated count twin of
// unfailed_image_count op 256 / failed_image_count op 211;
// count twin of total_natural_image_bytes op 249; parent op5 is the raw len,
// so partition op256+op211==op284==op5 holds on EVERY stamp):
// fresh (284 2, 256 2, 211 0); idx0 adopted img7 nat20x10 dec5x8 (284 2, 256 2, 211 0);
// idx1 failed img9 nat5x5 dec3x7 (284 2, 256 1, 211 1);
// img0 failed nat9x1 dec2x3 (284 2, 256 1, 211 1 -- partition 284==256+211 holds);
// nat0x5 failed img4 dec3x7 (284 2, 256 1, 211 1 -- no gate drops idx1);
// nat5x0 failed img4 (284 2, 256 1, 211 1);
// dec0x9 failed img4 nat5x5 (284 2, 256 1, 211 1 -- no gate drops idx1);
// dec3x0 failed img4 (284 2, 256 1, 211 1);
// idx0 restamp failed img7 nat20x10 dec5x8 (284 2, 256 0, 211 2 -- idx1 behind dec_h 0 still counted here);
// chrome failed img11 nat4x4 dec2x6 (284 1);
// OOR no move; after page reset (0,1); after page reload (2,1) with op256 back to 2/1.
// Same stamps as probe-batch161 (titles/srcs renumbered 162/284); op284 column added, 283 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 237/250/252/255/266/281/282/283 answer?
// Predicted op283 = decoded bytes of records with nat_w != 0 && nat_h != 0
// (ANY failed, ANY img_id, NO dec-nonzero terms) (ungated twin of
// unfailed_natural_decoded_image_bytes op 266 / failed_natural_decoded_image_bytes op 237;
// dec-charge twin of total_natural_natural op 282; parent op250 ungated, op255 both-gated):
// fresh (283 0, 266 0, 237 0); idx0 adopted img7 nat20x10 dec5x8 (283 160, 266 160, 237 0);
// idx1 failed img9 nat5x5 dec3x7 (283 244, 266 160, 237 84);
// img0 failed nat9x1 dec2x3 (283 184, 266 160, 237 24 -- partition 283==266+237 holds);
// nat0x5 failed img4 dec3x7 (283 160, 266 160, 237 0 -- nat gate drops idx1);
// nat5x0 failed img4 (283 160, 266 160, 237 0);
// dec0x9 failed img4 nat5x5 (283 160, 266 160, 237 0 -- nat gate holds idx1 at zero term, dec separation vs op282 at 900);
// dec3x0 failed img4 (283 160, 266 160, 237 0);
// idx0 restamp failed img7 nat20x10 dec5x8 (283 160, 266 0, 237 160 -- idx1 behind dec_h 0 at zero term here);
// chrome failed img11 nat4x4 dec2x6 (283 48);
// OOR no move; after page reset (0,48); after page reload (0,48) with op256 back to 2/1.
// Same stamps as probe-batch160 (titles/srcs renumbered 161/283); op283 column added, 282 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 241/249/252/254/267/280/281/282 answer?
// Predicted op282 = natural bytes of records with nat_w != 0 && nat_h != 0
// (ANY failed, ANY img_id, NO dec-nonzero terms) (ungated twin of
// unfailed_natural_natural_image_bytes op 267 / failed_natural_natural_image_bytes op 241;
// nat-charge twin of total_decoded_natural op 280; parent op249 ungated, op254 both-gated):
// fresh (282 0, 267 0, 241 0); idx0 adopted img7 nat20x10 dec5x8 (282 800, 267 800, 241 0);
// idx1 failed img9 nat5x5 dec3x7 (282 900, 267 800, 241 100);
// img0 failed nat9x1 dec2x3 (282 836, 267 800, 241 36 -- partition 282==267+241 holds);
// nat0x5 failed img4 dec3x7 (282 800, 267 800, 241 0 -- nat gate drops idx1);
// nat5x0 failed img4 (282 800, 267 800, 241 0);
// dec0x9 failed img4 nat5x5 (282 900, 267 800, 241 100 -- nat gate holds idx1, dec separation vs op280 at 800);
// dec3x0 failed img4 (282 900, 267 800, 241 100);
// idx0 restamp failed img7 nat20x10 dec5x8 (282 900, 267 0, 241 900 -- idx1 behind dec_h 0 still counted here);
// chrome failed img11 nat4x4 dec2x6 (282 64);
// OOR no move; after page reset (0,64); after page reload (0,64) with op256 back to 2/1.
// Same stamps as probe-batch159 (titles/srcs renumbered 160/282); op282 column added, 281 kept as predecessor pin.
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) -- what do ops 236/248/250/251/255/263/265/280/281 answer?
// Predicted op281 = decoded bytes of records with dec_w != 0 && dec_h != 0
// (ANY failed, ANY img_id, NO nat-nonzero terms) (ungated twin of
// unfailed_decoded_decoded_image_bytes op 265 / failed_decoded_decoded_image_bytes op 236;
// dec-charge twin of total_decoded_natural op 280; parent op248 is img_id-gated):
// fresh (281 0, 265 0, 236 0, 248 0); idx0 adopted img7 nat20x10 dec5x8 (281 160, 265 160, 236 0, 248 160);
// idx1 failed img9 nat5x5 dec3x7 (281 244, 265 160, 236 84, 248 244);
// img0 failed nat9x1 dec2x3 (281 184, 265 160, 236 24, 248 160 -- partition 281==265+236 holds, vs 248 DENIED 184!=160 img_id separation);
// nat0x5 failed img4 dec3x7 (281 244, 265 160, 236 84, 248 244 -- nat-zero charges full dec bytes, partition holds);
// nat5x0 failed img4 (281 244, 265 160, 236 84, 248 244);
// dec0x9 failed img4 nat5x5 (281 160, 265 160, 236 0, 248 160 -- dec-gate drops idx1, idx0 still counts);
// dec3x0 failed img4 (281 160, 265 160, 236 0, 248 160);
// idx0 restamp failed img7 nat20x10 dec5x8 (281 160, 265 0, 236 160, 248 160 -- idx1 behind dec_h 0 dropped);
// chrome failed img11 nat4x4 dec2x6 (281 48);
// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2/1.
// Same stamps as probe-batch158 (titles/srcs renumbered 159/281); op281 column added, 280 kept as predecessor.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-idnatcntb</title></head><body><p id=pageone>hi</p><img src=page285.png><img src=page2-285.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-idnatcntb</title></head><body><p id=chromex>z</p><img src=chrome285.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 281?=%llu 282?=%llu 283?=%llu 284?=%llu 285?=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(284,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 5=%llu 211=%llu 213=%llu 214=%llu 216=%llu 217=%llu 246=%llu 249=%llu 251=%llu 252=%llu 253=%llu 256=%llu 257=%llu 258=%llu 259=%llu 260=%llu 261=%llu 262=%llu 263=%llu 264=%llu 255=%llu 234=%llu 235=%llu 236=%llu 237=%llu 240=%llu 245=%llu 269=%llu 226=%llu 243=%llu 247=%llu 248=%llu 250=%llu 265=%llu 241=%llu 242=%llu 225=%llu 244=%llu 266=%llu 267=%llu 281?=%llu 282?=%llu 283?=%llu 284?=%llu 285?=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(284,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0));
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
  printf("unknown op285=%llu\n",
    (unsigned long long)hokka_doc_state_op(285,9u,0,0,0));
  printf("capstone op285 page=%llu chrome=%llu op284 page=%llu chrome=%llu op283 page=%llu chrome=%llu op282 page=%llu chrome=%llu op281 page=%llu chrome=%llu op226 page=%llu chrome=%llu op243 page=%llu chrome=%llu op267 page=%llu chrome=%llu op241 page=%llu chrome=%llu op249 page=%llu chrome=%llu op266 page=%llu chrome=%llu op237 page=%llu chrome=%llu op250 page=%llu chrome=%llu op265 page=%llu chrome=%llu op264 page=%llu chrome=%llu op248 page=%llu chrome=%llu op236 page=%llu chrome=%llu op256 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(284,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(284,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(283,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(282,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(281,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(281,DOC_CHROME,0,0,0),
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
