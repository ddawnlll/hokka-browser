// probe-batch90.c — ledger core-total / adopted-count discriminator probe
// (throwaway, preserved as evidence; not a judge).
// Question: on disjoint fixtures with one <img> each, pre/post
// hokka_image_set_meta adoption, after routed resets — what are
// op19 (fused total), op191-194 (raw components), the stage-3
// hokka_ledger_doc_bytes(export), op5 (image count), node count?
// Does nodes==0 exactly gate the stage-3 zero? Does op208/209
// absence (pre-fix 0) hold everywhere?
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPage[]="<!doctype html><html><head><title>page-ledgercore</title><style>p{color:red}</style><script>var x=1;</script></head><body><p id=pageone>hi</p><img src=page.png></body></html>";
static const char kChrome[]="<!doctype html><html><head><title>chrome-ledgercore</title></head><body><p id=chromex>z</p><img src=chrome.png></body></html>";
static void show(const char *tag){
  printf("%s\n  page 19=%llu 191=%llu 192=%llu 193=%llu 194=%llu sum=%llu export=%llu nodes=%llu imgs=%llu sem8=%llu\n",
    tag,
    (unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(191,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(192,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(193,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),
    (unsigned long long)(hokka_doc_state_op(191,DOC_PAGE,0,0,0)+hokka_doc_state_op(192,DOC_PAGE,0,0,0)+hokka_doc_state_op(193,DOC_PAGE,0,0,0)+hokka_doc_state_op(194,DOC_PAGE,0,0,0)),
    (unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE),
    (unsigned long long)hokka_doc_state_op(0,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(8,DOC_PAGE,0,0,0));
  printf("  chrome 19=%llu 191=%llu 192=%llu 193=%llu 194=%llu sum=%llu export=%llu nodes=%llu imgs=%llu sem8=%llu\n",
    (unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(191,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(192,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(193,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),
    (unsigned long long)(hokka_doc_state_op(191,DOC_CHROME,0,0,0)+hokka_doc_state_op(192,DOC_CHROME,0,0,0)+hokka_doc_state_op(193,DOC_CHROME,0,0,0)+hokka_doc_state_op(194,DOC_CHROME,0,0,0)),
    (unsigned long long)hokka_ledger_doc_bytes(DOC_CHROME),
    (unsigned long long)hokka_doc_state_op(0,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(5,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(8,DOC_CHROME,0,0,0));
}
static void show_raw(const char *tag){
  /* no op8 (no build): 191 192 193 194 export 19 nodes */
  printf("%s page191=%llu page192=%llu page193=%llu page194=%llu pageExport=%llu page19=%llu pageNodes=%llu | chrome191=%llu chrome192=%llu chrome193=%llu chrome194=%llu chromeExport=%llu chrome19=%llu chromeNodes=%llu\n", tag,
    (unsigned long long)hokka_doc_state_op(191,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(192,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(193,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(194,DOC_PAGE,0,0,0),(unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE),(unsigned long long)hokka_doc_state_op(19,DOC_PAGE,0,0,0),(unsigned long long)hokka_doc_state_op(0,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(191,DOC_CHROME,0,0,0),(unsigned long long)hokka_doc_state_op(192,DOC_CHROME,0,0,0),(unsigned long long)hokka_doc_state_op(193,DOC_CHROME,0,0,0),(unsigned long long)hokka_doc_state_op(194,DOC_CHROME,0,0,0),(unsigned long long)hokka_ledger_doc_bytes(DOC_CHROME),(unsigned long long)hokka_doc_state_op(19,DOC_CHROME,0,0,0),(unsigned long long)hokka_doc_state_op(0,DOC_CHROME,0,0,0));
}
int main(int argc,char**argv){
  goose_init(argc,argv);
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  (void)hokka_doc_select(DOC_PAGE);
  show_raw("after-loads-no-build:");
  show("after-op8-builds:");
  /* adopt page img0 10x40 -> +1600; chrome img0 5x5 -> +100 */
  (void)hokka_doc_select(DOC_PAGE); hokka_image_set_meta(0,7,10,40,0);
  show_raw("after-page-adopt:");
  (void)hokka_doc_select(DOC_CHROME); hokka_image_set_meta(0,9,5,5,0);
  show_raw("after-chrome-adopt:");
  /* out-of-range stamp: idx 99 must be a no-op */
  (void)hokka_doc_select(DOC_PAGE); hokka_image_set_meta(99,3,2,2,0);
  show_raw("after-page-oor-stamp:");
  /* routed resets */
  (void)hokka_doc_select(DOC_PAGE);
  printf("life-reset page=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_PAGE,0,0,0));
  show_raw("after-page-reset:");
  (void)hokka_doc_select(DOC_PAGE); hokka_doc_reset(); (void)hokka_load_html(slice_of(kPage),800.0f);
  show_raw("after-page-reload:");
  printf("life-reset chrome=%llu\n",(unsigned long long)hokka_doc_lifecycle_op(0,DOC_CHROME,0,0,0));
  show_raw("after-chrome-reset:");
  (void)hokka_doc_select(DOC_CHROME); hokka_doc_reset(); (void)hokka_load_html(slice_of(kChrome),1024.0f);
  show_raw("after-chrome-reload:");
  printf("op208 page=%llu chrome=%llu pageUnknown=%llu op209 page=%llu chrome=%llu\n",
    (unsigned long long)hokka_doc_state_op(208,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(208,9u,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(209,DOC_CHROME,0,0,0));
  return 0;
}
