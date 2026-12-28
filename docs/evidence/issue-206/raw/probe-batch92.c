// probe-batch92.c — decoded-image bytes/count discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded and image stamps ONLY via routed
// hokka_image_op op 4 (nat != dec on purpose) — what do ops 115/116
// (dec_w/dec_h), 113/114 (nat_w/nat_h), 194 (adopted nat bytes), 209
// (adopted count), 211 (failed count), 208/19 answer per document?
// Does the dec-dims sum (dec_w*dec_h*4 over adopted-gate records)
// decompose from 115/116? Do ops 212/213 answer 0 pre-fix everywhere?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-decimg</title></head><body><p id=pageone>hi</p><img src=page.png><img src=page2.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-decimg</title></head><body><p id=chromex>z</p><img src=chrome.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212?=%llu 213?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu nat1=%llu/%llu dec1=%llu/%llu f0=%llu f1=%llu imgid0=%llu imgid1=%llu id0=%llu id1=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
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
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,1,0,0));
  printf("  chrome 19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212?=%llu 213?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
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
  /* page idx0: nat 10x40 (batch-91 shape, dec==nat) -> dec sum 1600 */
  stamp(DOC_PAGE,0,0, 7, 10,40, 10,40);
  show("after-page-idx0-nat10x40-dec10x40:");
  /* page idx0 restamp nat==dec 20x10 -> dec sum 800; nat sum also 800 (discriminator needs nat!=dec) */
  stamp(DOC_PAGE,0,0, 7, 20,10, 20,10);
  show("after-page-idx0-restamp20x10:");
  /* page idx0 restamp nat 20x10, dec 5x8 -> nat-charged 800, dec-charged 160; count 1 */
  stamp(DOC_PAGE,0,0, 7, 20,10, 5,8);
  show("after-page-idx0-nat20x10-dec5x8:");
  /* page idx1 failed+adoptedgate nat 5x5 dec 3x7 -> counts in 209/212/213? dec bytes 84 */
  stamp(DOC_PAGE,1,1, 9, 5,5, 3,7);
  show("after-page-idx1-failed-nat5x5-dec3x7:");
  /* page idx1 restamp dec 0x9 (zero width) -> dec bytes 0, count? */
  stamp(DOC_PAGE,1,1, 9, 5,5, 0,9);
  show("after-page-idx1-dec0x9:");
  /* chrome idx0: nat 4x4 dec 2x6 -> dec bytes 48, nat 64 */
  stamp(DOC_CHROME,0,0, 11, 4,4, 2,6);
  show("after-chrome-idx0-nat4x4-dec2x6:");
  /* out-of-range stamp must move nothing */
  stamp(DOC_PAGE,99,0, 3, 8,8, 8,8);
  show("after-oor-stamp:");
  printf("life-reset page=%llu\n",
    (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload:");
  printf("unknown op212=%llu op213=%llu\n",
    (unsigned long long)hokka_doc_state_op(212,9u,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,9u,0,0,0));
  printf("capstone op212 page=%llu chrome=%llu op213 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0));
  return 0;
}
