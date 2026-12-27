// probe batch28: decoded dims through legacy vs op4-split vs op2-clamp
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 sl(const char*t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char* NOATTR="<!doctype html><html><head><title>p</title></head><body><p><img src=\"p.png\"></p></body></html>";
static const char* BG="<!doctype html><html><head><style>div{width:200px;height:100px;background:url(bg.png) no-repeat}</style></head><body><div></div></body></html>";
static void show(const char*tag,uint32_t d){
  uint64_t n=hokka_doc_state_op(7,d,0,0,0);
  printf("%s doc=%u scenes=%llu:",tag,d,(unsigned long long)n);
  for(uint64_t i=0;i<n;i++){ SceneItem_g it=hokka_scene_item_op(d,(uint32_t)i);
    if(it.kind_g==3) printf(" [img id=%u box=%.1fx%.1f src=%.1fx%.1f]",it.img_id_g,(double)it.w_g,(double)it.h_g,(double)it.src_w_g,(double)it.src_h_g); }
  printf("\n");
}
int main(int argc,char**argv){
 goose_init(argc,argv);
 hokka_doc_select(DOC_PAGE); hokka_doc_reset(); hokka_load_html(sl(NOATTR),1024.0f);
 hokka_doc_select(DOC_CHROME); hokka_doc_reset(); hokka_load_html(sl(NOATTR),1024.0f);
 printf("A legacy page 5000x4500 id104296 + recompute\n");
 hokka_doc_select(DOC_PAGE); hokka_image_set_meta_decoded(0,104296,5000,4500,5000,4500,0); hokka_recompute_and_layout(1024.0f);
 show("A",DOC_PAGE); show("A",DOC_CHROME);
 printf("B op2 chrome clamped 255 (batch26 pin)\n");
 uint64_t p2=((uint64_t)104296<<32)|((uint64_t)255<<24)|((uint64_t)255<<16)|((uint64_t)255<<8)|255;
 hokka_image_op(2,DOC_CHROME,0,0,p2); hokka_doc_state_op(29,DOC_CHROME,1024000,0,0); show("B",DOC_CHROME);
 printf("C op4-split dims decision: nat uses u32 cap, dec uses u32 no-clamp\n");
 // try arg2=nat_w(5000) arg_bytes low24=nat_h(4500) high32=id; second call arg1=idx same, arg2=failed0? conflicts; test dec via src on bg later
 // First: stamp with nat=5000x4500 dec=0x0 via guessed shape id|nat_h, then recompute
 uint64_t p4=((uint64_t)104296<<32)|(uint64_t)4500;
 hokka_doc_select(DOC_PAGE);
 printf(" op4 ret=%llu\n",(unsigned long long)hokka_image_op(4,DOC_PAGE,0,5000,p4));
 hokka_doc_state_op(29,DOC_PAGE,1024000,0,0); show("C page after op4 guess",DOC_PAGE); show("C",DOC_CHROME);
 printf("D op4 again with arg2 as failed+nat? try arg2 packed nat in high? just re-stamp same idx different arg2 low bits\n");
 hokka_image_op(4,DOC_PAGE,0,5000|(0u<<16),p4); hokka_doc_state_op(29,DOC_PAGE,1024000,0,0); show("D",DOC_PAGE);
 printf("E bg fixture legacy dec\n");
 hokka_doc_select(DOC_PAGE); hokka_doc_reset(); hokka_load_html(sl(BG),1024.0f);
 printf(" images=%u\n",hokka_image_count());
 hokka_image_set_meta_decoded(0,777,5000,4500,1000,900,0); hokka_recompute_and_layout(1024.0f); show("E legacy bg",DOC_PAGE);
 printf("F bg op2 clamp dec 255\n");
 hokka_doc_select(DOC_CHROME); hokka_doc_reset(); hokka_load_html(sl(BG),1024.0f);
 uint64_t p2b=((uint64_t)777<<32)|((uint64_t)255<<24)|((uint64_t)255<<16)|((uint64_t)255<<8)|255;
 hokka_image_op(2,DOC_CHROME,0,0,p2b); hokka_doc_state_op(29,DOC_CHROME,1024000,0,0); show("F",DOC_CHROME);
 return 0;
}
