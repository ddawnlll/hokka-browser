// probe-batch107.c — failed-with-img_id BOTH-dims decoded-bytes discriminator (batch 107)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded (titles page-fbdec /
// chrome-fbdec) and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) — what do ops 211,214,215,217,218,219,220,221,222,223,224,225,226,227?
// (F&&I&&nat&&dec count: failed != 0 && img_id != 0 && nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0;
// NO dec term), 208/19 answer per document? Does the figure separate
// from op 226 at dec 0x9/3x0, from op 223 at nat 0x5/5x0, from op 217 at img0, from op 219 never
// (same gate - pinned equality)? Does op 227 answer 0 pre-fix?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-fbdec</title></head><body><p id=pageone>hi</p><img src=page102.png><img src=page2-102.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-fbdec</title></head><body><p id=chromex>z</p><img src=chrome102.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221=%llu 222=%llu 223=%llu 224=%llu 225=%llu 226=%llu 227=%llu 228?=%llu 229?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu nat1=%llu/%llu dec1=%llu/%llu f0=%llu f1=%llu imgid0=%llu imgid1=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(222,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(223,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(229,DOC_PAGE,0,0,0),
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
  printf("  chrome 19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221=%llu 222=%llu 223=%llu 224=%llu 225=%llu 226=%llu 227=%llu 228?=%llu 229?=%llu imgs(op5)=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(222,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(223,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(229,DOC_CHROME,0,0,0),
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
  printf("unknown op225=%llu op226=%llu\n",
    (unsigned long long)hokka_doc_state_op(225,9u,0,0,0),(unsigned long long)hokka_doc_state_op(226,9u,0,0,0));
  printf("capstone op226 page=%llu chrome=%llu op225 page=%llu chrome=%llu op224 page=%llu chrome=%llu op223 page=%llu chrome=%llu op222 page=%llu chrome=%llu op221 page=%llu chrome=%llu op220 page=%llu chrome=%llu op219 page=%llu chrome=%llu op218 page=%llu chrome=%llu op217 page=%llu chrome=%llu op216 page=%llu chrome=%llu op215 page=%llu chrome=%llu op214 page=%llu chrome=%llu op213 page=%llu chrome=%llu op209 page=%llu chrome=%llu op211 page=%llu chrome=%llu op194 page=%llu chrome=%llu op212 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(226,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(226,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(223,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(223,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(222,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(222,DOC_CHROME,0,0,0),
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
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(213,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(212,DOC_CHROME,0,0,0));
  printf("capstone228 op228 page=%llu chrome=%llu op227 page=%llu chrome=%llu op220 page=%llu chrome=%llu op225 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(228,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(229,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(229,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(227,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(220,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0));
  printf("unknown op227=%llu op228=%llu\n",
    (unsigned long long)hokka_doc_state_op(227,9u,0,0,0),(unsigned long long)hokka_doc_state_op(228,9u,0,0,0));
  printf("capstone229 op229 page=%llu chrome=%llu op228 page=%llu chrome=%llu op221 page=%llu chrome=%llu op224 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(229,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(229,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(221,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(221,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(224,DOC_CHROME,0,0,0));
  printf("unknown op228=%llu op229=%llu\n",
    (unsigned long long)hokka_doc_state_op(228,9u,0,0,0),(unsigned long long)hokka_doc_state_op(229,9u,0,0,0));
  return 0;
}
