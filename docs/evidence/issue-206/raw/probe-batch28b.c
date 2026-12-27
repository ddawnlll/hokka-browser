// probe batch28b: leg6 fixture — idx0 unstamped, idx1 op4-stamped; dump kind-3 items
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
static sl_u8 sl(const char*t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
int main(int argc,char**argv){
 goose_init(argc,argv);
 hokka_doc_select(0); hokka_doc_reset();
 hokka_load_html(sl("<!doctype html><html><head><title>p</title></head><body><p><img src=\"p.png\"></p><p><img src=\"big.png\" style=\"width:6000px;height:5400px\"></p></body></html>"),1024.0f);
 printf("images=%u\n",hokka_image_count());
 uint32_t arg2=((4096u&65535u)<<16)|(4096u&65535u);
 uint64_t ab=((uint64_t)4096<<32)|((uint64_t)4096<<16)|4096;
 printf("op4 idx1 ret=%llu\n",(unsigned long long)hokka_image_op(4,0,1,arg2,ab));
 hokka_doc_state_op(29,0,1024000,0,0);
 uint64_t n=hokka_doc_state_op(7,0,0,0,0);
 printf("scenes=%llu\n",(unsigned long long)n);
 for(uint64_t i=0;i<n;i++){ SceneItem_g it=hokka_scene_item_op(0,(uint32_t)i);
   if(it.kind_g==3) printf(" kind3 #%llu id=%u box=%.1fx%.1f src=%.1fx%.1f\n",(unsigned long long)i,it.img_id_g,(double)it.w_g,(double)it.h_g,(double)it.src_w_g,(double)it.src_h_g); }
 return 0;
}
