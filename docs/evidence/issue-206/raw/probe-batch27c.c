// probe batch27c: why does page follow chrome height? isolate reset/load interactions
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 sl(const char*t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static float box(uint32_t d){
  uint64_t n=hokka_doc_state_op(7,d,0,0,0);
  for(uint64_t i=0;i<n;i++){ SceneItem_g it=hokka_scene_item_op(d,(uint32_t)i); if(it.kind_g==1) return it.h_g; }
  return -1;
}
static uint64_t scenes(uint32_t d){ return hokka_doc_state_op(7,d,0,0,0); }
static const char* VH="<!doctype html><html><head><style>div{height:50vh;width:10px;background:#f00}</style></head><body><div></div></body></html>";
static void load(uint32_t d){
  hokka_doc_select(d); hokka_doc_reset(); hokka_load_html(sl(VH),1024.0f);
  printf("  after legacy load doc %u: page box=%.1f (n=%llu) chrome box=%.1f (n=%llu)\n", d, (double)box(DOC_PAGE),(unsigned long long)scenes(DOC_PAGE),(double)box(DOC_CHROME),(unsigned long long)scenes(DOC_CHROME));
}
int main(int argc,char**argv){
 goose_init(argc,argv); int64_t len=0;
 printf("step1 load page\n"); load(DOC_PAGE);
 printf("step2 load chrome\n"); load(DOC_CHROME);
 printf("step3 routed load_height chrome 1200 from page sel\n");
 hokka_doc_select(DOC_PAGE);
 hokka_doc_lifecycle_op_text(3,DOC_CHROME,1024000,1200000,sl(VH),&len);
 printf("  page box=%.1f chrome box=%.1f\n",(double)box(DOC_PAGE),(double)box(DOC_CHROME));
 printf("step4 legacy load page fresh\n"); load(DOC_PAGE);
 printf("step5 routed layout_height chrome 1200 from page sel\n");
 hokka_doc_select(DOC_PAGE);
 hokka_doc_state_op(33,DOC_CHROME,1024000,1200000,0);
 printf("  page box=%.1f chrome box=%.1f\n",(double)box(DOC_PAGE),(double)box(DOC_CHROME));
 printf("step6 legacy load page fresh again (does reset clear height?)\n"); load(DOC_PAGE);
 printf("step7 routed load_height chrome 1200, then legacy load page\n");
 hokka_doc_select(DOC_PAGE);
 hokka_doc_lifecycle_op_text(3,DOC_CHROME,1024000,1200000,sl(VH),&len);
 printf("  after routed: page box=%.1f chrome box=%.1f\n",(double)box(DOC_PAGE),(double)box(DOC_CHROME));
 load(DOC_PAGE);
 printf("step8 check: after load(page) chrome box=%.1f (want 600 if isolated)\n",(double)box(DOC_CHROME));
 return 0;
}
