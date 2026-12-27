// probe batch27b: backgrounds / scene kinds
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 sl(const char*t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static void dump(const char*label, uint32_t doc){
  uint64_t n=hokka_doc_state_op(7,doc,0,0,0);
  printf("%s scenes=%llu content_h=%.2f\n",label,(unsigned long long)n,(double)hokka_content_height_op(doc));
  for(uint64_t i=0;i<n;i++){ SceneItem_g it=hokka_scene_item_op(doc,(uint32_t)i); printf("  [%llu] kind=%u x=%.1f y=%.1f w=%.1f h=%.1f bot=%.1f color=%08x border=%08x bw=%.1f\n",(unsigned long long)i,(unsigned)it.kind_g,(double)it.x_g,(double)it.y_g,(double)it.w_g,(double)it.h_g,(double)(it.y_g+it.h_g),(unsigned)it.color_g,(unsigned)it.border_color_g,(double)it.border_width_g); }
}
int main(int argc,char**argv){
 goose_init(argc,argv);
 const char* tests[]={
  "<!doctype html><html><head><style>div{height:50vh;width:10px;background:#ff0000}</style></head><body><div></div></body></html>",
  "<!doctype html><html><head><style>div{height:100px;width:10px;background:#ff0000}</style></head><body><div></div></body></html>",
  "<!doctype html><html><head><style>p{line-height:3}</style></head><body><p>hello</p></body></html>",
  "<!doctype html><html><head><style>@media (min-height:600px){div{height:123px;width:10px;background:#00ff00}} div{width:10px}</style></head><body><div></div></body></html>",
  "<!doctype html><html><head><style>@media (min-height:1000px){div{height:123px;width:10px;background:#00ff00}} div{width:10px;background:#0000ff}</style></head><body><div></div></body></html>",
  "<!doctype html><html><head><style>div{position:fixed;bottom:0;height:20px;width:10px;background:#ff0000}</style></head><body><div></div><p>x</p></body></html>",
  "<!doctype html><html><head><style>div{height:50dvh;width:10px;background:#ff0000}</style></head><body><div></div></body></html>",
 };
 for(int i=0;i<7;i++){
   char lab[32]; snprintf(lab,sizeof(lab),"T%d",i);
   hokka_doc_select(DOC_PAGE); hokka_doc_reset(); hokka_load_html(sl(tests[i]),1024.0f);
   dump(lab,DOC_PAGE);
 }
 // welcome sanity
 hokka_doc_select(DOC_PAGE); hokka_doc_reset();
 { FILE*f=fopen("fixtures/welcome.html","rb"); fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); char*b=malloc(n); fread(b,1,n,f); fclose(f);
   sl_u8 s={(uint8_t*)b,n}; hokka_load_html(s,1024.0f); dump("welcome",DOC_PAGE); free(b); }
 return 0;
}
