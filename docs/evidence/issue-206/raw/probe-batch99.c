// probe-batch99.c — failed∩adopted DECODED-bytes discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded (titles page-bothdecg /
// chrome-bothdecg) and image stamps ONLY via routed hokka_image_op
// op 4 (nat != dec on purpose) — what do ops 112 (img_id), 113/114
// (nat dims), 115/116 (dec dims), 117 (failed), 194 (adopted nat
// bytes), 209 (adopted count), 211 (failed count), 212 (decoded
// bytes), 213 (decoded count), 214 (failed nat bytes), 215 (failed
// dec bytes), 216 (failed dec count), 217 (failed nat count), 218
// (failed∩adopted count), 219 (failed∩adopted dec count), 220
// (failed∩adopted nat bytes), 221? (failed∩adopted dec bytes),
// 208/19 answer per document? Does the failed∩adopted
// DECODED-bytes sum (sum dec_w*dec_h*4 over records with
// failed != 0 && img_id != 0 && nat_w != 0 && nat_h != 0 — NO
// separate dec-gate term: a dec_w 0 record charges a zero term,
// exactly as ops 212/215 charge it) separate from op 215 at
// img_id 0 and from op 212 by the failed term, and from op 220
// by the dims? Do op 221 answer 0 pre-fix?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-bothdecg</title></head><body><p id=pageone>hi</p><img src=page99.png><img src=page2-99.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-bothdecg</title></head><body><p id=chromex>z</p><img src=chrome99.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu nat1=%llu/%llu dec1=%llu/%llu f0=%llu f1=%llu imgid0=%llu imgid1=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(218,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(219,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(221,DOC_PAGE,0,0,0),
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
  printf("  chrome 19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(218,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(219,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(221,DOC_CHROME,0,0,0),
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
  /* page idx0 adopted not-failed nat 20x10 dec 5x8 -> 194=800 209=1 213=1 212=160, 221? stays 0 (failed control) */
  stamp(DOC_PAGE,0,0, 7, 20,10, 5,8);
  show("after-page-idx0-adopted-nat20x10-dec5x8:");
  /* page idx1 failed+adopted nat 5x5 dec 3x7 img 9 -> 209=2 211=1 217=1 218=1 219=1 220=100, 221? should be 84 (3*7*4) while 215=84 194=900 212=244 */
  stamp(DOC_PAGE,1,1, 9, 5,5, 3,7);
  show("after-page-idx1-failed-nat5x5-dec3x7:");
  /* page idx1 restamp failed img0 nat 9x1 dec 2x3 -> 217/216 pinned 1, 218/219/220 fall 0, 214=36 215=24, 221? falls 0 (img_id separation) */
  stamp(DOC_PAGE,1,1, 0, 9,1, 2,3);
  show("after-page-idx1-failed-img0-nat9x1-dec2x3:");
  /* page idx1 restamp failed img 4 nat 0x5 dec 3x7 -> 217 falls 0, 218/219/220/221? stay 0, 215/216 pinned 84/1, 214 falls 0 (adopted gate nat_w term) */
  stamp(DOC_PAGE,1,1, 4, 0,5, 3,7);
  show("after-page-idx1-failed-nat0x5-dec3x7:");
  /* page idx1 restamp failed img 4 nat 5x0 dec 3x7 -> 218/219/220/221? stay 0 */
  stamp(DOC_PAGE,1,1, 4, 5,0, 3,7);
  show("after-page-idx1-failed-nat5x0-dec3x7:");
  /* page idx1 restamp failed img 4 nat 5x5 dec 0x9 -> 218 climbs 1, 219 stays 0, 220 climbs 100, 221? stays 0 (dec_w 0 charges a zero term), 216 falls 0 */
  stamp(DOC_PAGE,1,1, 4, 5,5, 0,9);
  show("after-page-idx1-failed-nat5x5-dec0x9:");
  /* page idx0 restamp to failed (img 7 kept) -> 209=2 211=2 217=2 218=2, 219=1, 220=900, 221? =160 (5*8*4 from idx0; idx1 dec0x9 charges 0) with 215=160 */
  stamp(DOC_PAGE,0,1, 7, 20,10, 5,8);
  show("after-page-idx0-restamp-failed:");
  /* chrome idx0 failed nat 4x4 dec 2x6 img 11 -> 218 chrome=1, 219 chrome=1, 220 chrome=100? no 64, 221? chrome=48 with 215 chrome=48 */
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
  printf("unknown op221=%llu\n",
    (unsigned long long)hokka_doc_state_op(221,9u,0,0,0));
  printf("capstone op221 page=%llu chrome=%llu op220 page=%llu chrome=%llu op219 page=%llu chrome=%llu op218 page=%llu chrome=%llu op217 page=%llu chrome=%llu op216 page=%llu chrome=%llu op213 page=%llu chrome=%llu op209 page=%llu chrome=%llu op211 page=%llu chrome=%llu op214 page=%llu chrome=%llu op215 page=%llu chrome=%llu op194 page=%llu chrome=%llu op212 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(221,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(221,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(219,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(219,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(218,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(218,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(216,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0));
  return 0;
}
