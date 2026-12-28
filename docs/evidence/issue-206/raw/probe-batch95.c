// probe-batch95.c — failed NATURAL-image COUNT discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and image stamps ONLY via routed
// hokka_image_op op 4 (nat != dec on purpose) — what do ops 113/114
// (nat dims), 115/116 (dec dims), 117 (failed), 194 (adopted nat
// bytes), 209 (adopted count), 211 (failed count), 212 (decoded
// bytes), 213 (decoded count), 214 (failed nat bytes), 215 (failed
// dec bytes), 216 (failed dec count), 208/19 answer per document?
// Does the failed NATURAL count (failed != 0 && nat_w != 0 &&
// nat_h != 0 — NO img_id/dec term) decompose from the per-record
// words? Do ops 217 answer 0 pre-fix everywhere?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-failnat</title></head><body><p id=pageone>hi</p><img src=page.png><img src=page2.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-failnat</title></head><body><p id=chromex>z</p><img src=chrome.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu nat1=%llu/%llu dec1=%llu/%llu f0=%llu f1=%llu imgid0=%llu imgid1=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(113,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(114,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(115,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(116,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(113,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(114,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(115,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(116,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,1,0,0));
  printf("  chrome 19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(113,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(114,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(115,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(116,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_CHROME,0,0,0));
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
  /* page idx0 adopted not-failed nat 20x10 dec 5x8 -> 194=800 212=160 213=1, 217? stays 0 */
  stamp(DOC_PAGE,0,0, 7, 20,10, 5,8);
  show("after-page-idx0-adopted-nat20x10-dec5x8:");
  /* page idx1 failed nat 5x5 dec 3x7 -> 211=1, 214=100 215=84 216=1, 217? should be 1 */
  stamp(DOC_PAGE,1,1, 9, 5,5, 3,7);
  show("after-page-idx1-failed-nat5x5-dec3x7:");
  /* page idx1 restamp failed nat 0x5 dec 3x7 -> 211 pinned 1, 214 falls 0, 215 pinned 84, 216 pinned 1, 217? falls 0 */
  stamp(DOC_PAGE,1,1, 9, 0,5, 3,7);
  show("after-page-idx1-failed-nat0x5-dec3x7:");
  /* page idx1 restamp failed nat 5x0 dec 3x7 -> symmetric: 217? stays 0 */
  stamp(DOC_PAGE,1,1, 9, 5,0, 3,7);
  show("after-page-idx1-failed-nat5x0-dec3x7:");
  /* page idx1 restamp failed img0 nat 9x1 dec 2x3 -> 211=1, 214=36, 215=24, 216=1, adopted falls out, 217? =1 */
  stamp(DOC_PAGE,1,1, 0, 9,1, 2,3);
  show("after-page-idx1-failed-img0-nat9x1-dec2x3:");
  /* page idx0 restamp to failed nat 20x10 dec 5x8 (img 7) -> 211=2, 217?=2, adopted pinned */
  stamp(DOC_PAGE,0,1, 7, 20,10, 5,8);
  show("after-page-idx0-restamp-failed:");
  /* chrome idx0 failed nat 4x4 dec 2x6 -> 211=1, 214=64 215=48 216=1, 217?=1 */
  stamp(DOC_CHROME,0,1, 11, 4,4, 2,6);
  show("after-chrome-idx0-failed-nat4x4-dec2x6:");
  /* out-of-range failed stamp must move nothing */
  stamp(DOC_PAGE,99,1, 3, 8,8, 8,8);
  show("after-oor-stamp:");
  printf("life-reset page=%llu\n",
    (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op217=%llu\n",
    (unsigned long long)hokka_doc_state_op(217,9u,0,0,0));
  printf("capstone op217 page=%llu chrome=%llu op214 page=%llu chrome=%llu op215 page=%llu chrome=%llu op216 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_CHROME,0,0,0));
  return 0;
}
