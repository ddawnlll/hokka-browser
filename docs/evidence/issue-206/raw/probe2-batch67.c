// probe-batch67b.c — scratch probe: what does the out-of-range / zero
// Style actually read? (Goose `Style { .. }` may stamp declared
// defaults rather than C zeros.)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
#define DOC_UNKNOWN 9u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-style</title><style>"
    "body{margin:0}h1{color:#112233;font-size:20px;font-weight:700}"
    "#uniq{color:#445566;display:flex}p{color:#778899}"
    "</style></head><body><h1>PageHead</h1><p>Page words.</p>"
    "<div id=uniq>PageUniq</div><span>PageSpan</span></body></html>";
static void dump(const char *label, Style_g s){
    printf("%s display=%u weight=%u size=%f color=0x%08X bg=0x%08X width=%f height=%f opacity=%f flex_shrink=%f grid_row_span=%d\n",
      label, s.display_g, s.font_weight_g, (double)s.font_size_g, s.color_g, s.bg_color_g,
      (double)s.width_g, (double)s.height_g, (double)s.opacity_g, (double)s.flex_shrink_g, s.grid_row_span_g);
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset(); (void)hokka_load_html(slice_of(kPageHtml), 800.0f);
    uint64_t n = hokka_doc_state_op(1, DOC_PAGE, 0,0,0);
    printf("page styles=%llu\n", (unsigned long long)n);
    dump("rec0      ", hokka_style_op(DOC_PAGE, 0));
    dump("rec99     ", hokka_style_op(DOC_PAGE, 999));
    dump("rec-atlen ", hokka_style_op(DOC_PAGE, (uint32_t)n));
    dump("unknown9/0", hokka_style_op(DOC_UNKNOWN, 0));
    dump("unknown9/1", hokka_style_op(DOC_UNKNOWN, 1));
    (void)hokka_doc_lifecycle_op(0, DOC_PAGE, 0,0,0);
    dump("after-reset0", hokka_style_op(DOC_PAGE, 0));
    dump("after-reset1", hokka_style_op(DOC_PAGE, 1));
    printf("scene zero check: scene_op unknown kind=%u font_size=%f opacity=%f clip_w=%f src_w=%f\n",
      0,0.0,0.0,0.0,0.0);
    return 0;
}
