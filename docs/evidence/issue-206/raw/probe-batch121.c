// probe-batch121.c — with-img_id count discriminator (batch 121)
// (throwaway, preserved as evidence; not a judge).
// Question: with page+chrome loaded (titles page-imgidcnt /
// chrome-imgidcnt) and stamps ONLY via routed hokka_image_op op 4
// (nat != dec on purpose) — what do ops 194,209,211,212,213,214,215,
// 216,217,218,219,220,221,222,223,224,225,226,227,228,229,230,231,232,
// 233,234,235,236,237,238,239,240,241,242?
// Predicted op 243 = count img_id!=0 (NO failed term, NO nat/dec terms).
// Separates from op 209 at nat0 (falls there, stands here), from op 211 at
// img0 (stands there, falls here), from op 222 when not-failed (stands at 0
// there, counts here), from op 213 at dec0 (falls there).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-imgidcnt</title></head><body><p id=pageone>hi</p><img src=page102.png><img src=page2-102.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-imgidcnt</title></head><body><p id=chromex>z</p><img src=chrome102.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221=%llu 222=%llu 223=%llu 224=%llu 225=%llu 226=%llu 227=%llu 228=%llu 229=%llu 230=%llu 231=%llu 232=%llu 233=%llu 234=%llu 235=%llu 236=%llu 237=%llu 238=%llu 239=%llu 240=%llu 241=%llu 242=%llu 243?=%llu imgs=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(230,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(231,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(232,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(233,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(234,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(113,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(114,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(115,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(116,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(112,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 208=%llu 194=%llu 209=%llu 211=%llu 212=%llu 213=%llu 214=%llu 215=%llu 216=%llu 217=%llu 218=%llu 219=%llu 220=%llu 221=%llu 222=%llu 223=%llu 224=%llu 225=%llu 226=%llu 227=%llu 228=%llu 229=%llu 230=%llu 231=%llu 232=%llu 233=%llu 234=%llu 235=%llu 236=%llu 237=%llu 238=%llu 239=%llu 240=%llu 241=%llu 242=%llu 243?=%llu imgs=%llu nat0=%llu/%llu dec0=%llu/%llu f0=%llu imgid0=%llu\n",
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
    (unsigned long long)hokka_doc_state_op(230,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(231,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(232,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(233,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(234,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(235,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(236,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(238,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(239,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_CHROME,0,0,0),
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
  printf("unknown op240=%llu op241=%llu op242=%llu op243=%llu\n",
    (unsigned long long)hokka_doc_state_op(240,9u,0,0,0),(unsigned long long)hokka_doc_state_op(241,9u,0,0,0),(unsigned long long)hokka_doc_state_op(242,9u,0,0,0),(unsigned long long)hokka_doc_state_op(243,9u,0,0,0));
  printf("capstone243 op243 page=%llu chrome=%llu op242 page=%llu chrome=%llu op241 page=%llu chrome=%llu op240 page=%llu chrome=%llu op225 page=%llu chrome=%llu op228 page=%llu chrome=%llu op233 page=%llu chrome=%llu op237 page=%llu chrome=%llu op214 page=%llu chrome=%llu op215 page=%llu chrome=%llu op217 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(243,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(243,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(241,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(225,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(228,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(233,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(233,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(237,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(214,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(215,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(217,DOC_CHROME,0,0,0));
  return 0;
}
