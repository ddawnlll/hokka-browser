// probe-batch91.c — tab GPU-total / failed-image-count discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: with two documents loaded and tabs registered/stamped
// ONLY in the page engine (ops 10/14/15), plus image stamps via the
// routed hokka_image_op op 4 (failed + adopted) — what do op 19
// (fused total), op 44 (tab count), ops 185-189 (tab records),
// op 13 (per-tab gpu), op 5 (image count), ops 112-118 (per-record
// words incl. 117 failed), op 209 (adopted count) and op 194
// (adopted bytes) answer per document? Does the page tab-GPU sum
// (1500+1000, then frozen-tab zeroing) decompose op 19? Is a failed
// record adopted-shaped counted by op 209 (gate has no failed term)?
// Do op210/211 answer 0 pre-fix everywhere (unknown-op fallthrough)?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-gpufail</title></head><body><p id=pageone>hi</p><img src=page.png><img src=page2.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-gpufail</title></head><body><p id=chromex>z</p><img src=chrome.png></body></html>";
static void show(const char *tag){
  printf("%s\n", tag);
  printf("  page  19=%llu tabcount(op44)=%llu op13(tab1)=%llu op189(rec0)=%llu op189(rec1)=%llu imgs(op5)=%llu op210?=%llu op211?=%llu op117(f0)=%llu op117(f1)=%llu op209=%llu op194=%llu nodes=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(44,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(13,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(189,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(189,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(210,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_PAGE,1,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(0,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu tabcount(op44)=%llu op13(tab1)=%llu op189(rec0)=%llu imgs(op5)=%llu op210?=%llu op211?=%llu op117(f0)=%llu op209=%llu op194=%llu nodes=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(44,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(13,DOC_CHROME,1,0,0),
    (unsigned long long)hokka_doc_state_op(189,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(210,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(117,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(0,DOC_CHROME,0,0,0));
}
static uint32_t dims_arg1(uint32_t idx, uint32_t failed){
  return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show("after-loads:");
  /* register two page tabs via routed op 10 (arg_bytes = gpu bytes) */
  uint64_t tab1 = hokka_doc_state_op(10,DOC_PAGE,0,0,1000);
  uint64_t tab2 = hokka_doc_state_op(10,DOC_PAGE,0,0,2000);
  printf("register page tab1=%llu tab2=%llu\n",
    (unsigned long long)tab1, (unsigned long long)tab2);
  /* restamp tab1 gpu to 1500 via op 15 (arg1=tab id, arg_bytes) */
  printf("setgpu tab1->1500 ret=%llu\n",
    (unsigned long long)hokka_doc_state_op(15,DOC_PAGE,1,0,1500));
  show("after-page-tabs-1500+2000:");
  /* failed stamp page img1 via routed image op 4 (everything 0) */
  {
    uint64_t packed0 = 0;
    printf("imgop4 page idx1 failed-zero ret=%llu\n",
      (unsigned long long)hokka_image_op(4,DOC_PAGE,dims_arg1(1,1),0,packed0));
    /* adopted stamp page img0 (img 7, nat 10x40, dec 10x40, not failed) */
    uint64_t packedA = ((uint64_t)7<<32) | (10u<<16) | 40u;
    uint32_t arg2A = (10u<<16) | 40u;
    printf("imgop4 page idx0 adopted ret=%llu\n",
      (unsigned long long)hokka_image_op(4,DOC_PAGE,dims_arg1(0,0),arg2A,packedA));
    /* failed stamp that is ALSO nominally adopted-shaped (img 9 nat 5x5 failed) */
    uint64_t packedF = ((uint64_t)9<<32) | (5u<<16) | 5u;
    uint32_t arg2F = (5u<<16) | 5u;
    printf("imgop4 page idx1 failed+adopted-shape ret=%llu\n",
      (unsigned long long)hokka_image_op(4,DOC_PAGE,dims_arg1(1,1),arg2F,packedF));
  }
  show("after-page-img-stamps:");
  /* freeze page tab1 via op 11 (arg1=tid, arg2=state 2 Frozen) -> gpu zeroed */
  printf("transition page tab1->Frozen ret=%llu\n",
    (unsigned long long)hokka_doc_state_op(11,DOC_PAGE,1,2,0));
  show("after-page-tab1-frozen:");
  /* chrome: register one tab 500, fail its img0 */
  uint64_t ctab1 = hokka_doc_state_op(10,DOC_CHROME,0,0,500);
  printf("register chrome tab1=%llu\n", (unsigned long long)ctab1);
  {
    uint64_t packed = 0;
    printf("imgop4 chrome idx0 failed-zero ret=%llu\n",
      (unsigned long long)hokka_image_op(4,DOC_CHROME,dims_arg1(0,1),0,packed));
  }
  show("after-chrome-tab+fail:");
  /* out-of-range stamps must move nothing */
  printf("setgpu tab99 ret=%llu\n",
    (unsigned long long)hokka_doc_state_op(15,DOC_PAGE,99,0,777));
  {
    uint64_t packed = ((uint64_t)3<<32) | (8u<<16) | 8u;
    printf("imgop4 page idx99 failed ret=%llu\n",
      (unsigned long long)hokka_image_op(4,DOC_PAGE,dims_arg1(99,1),(8u<<16)|8u,packed));
  }
  show("after-oor-stamps:");
  /* routed reset of page: tabs survive (op44), images cleared */
  printf("life-reset page=%llu\n",
    (unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show("after-page-reset:");
  uint64_t tab3 = hokka_doc_state_op(10,DOC_PAGE,0,0,7000);
  printf("register page tab3 after reset=%llu\n", (unsigned long long)tab3);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show("after-page-reload+tab3:");
  printf("unknown op210=%llu op211=%llu\n",
    (unsigned long long)hokka_doc_state_op(210,9u,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,9u,0,0,0));
  printf("capstone op210 page=%llu chrome=%llu op211 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(210,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(210,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(211,DOC_CHROME,0,0,0));
  return 0;
}
