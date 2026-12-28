// probe-batch67.c — scratch probe (not a judge): print style-table facts
// for the two fixtures the batch-67 RED judge will use, via the
// selection-bound computed-style text (hokka_dom_data_op op 3) and
// style counts (op 1), so fixture pins are empirical, not guessed.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static sl_u8 slice_of(const char *t){ sl_u8 s={(uint8_t*)t,(int64_t)strlen(t)}; return s; }
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-style</title><style>"
    "body{margin:0}h1{color:#112233;font-size:20px;font-weight:700}"
    "#uniq{color:#445566;display:flex}"
    "p{color:#778899}"
    "</style></head><body><h1>PageHead</h1><p>Page words.</p>"
    "<div id=uniq>PageUniq</div><span>PageSpan</span></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-style</title><style>"
    "body{margin:0}h2{color:#aabbcc;font-size:28px}"
    "#uniq{color:#ddeeff;display:block}"
    "</style></head><body><h2>ChromeHead</h2>"
    "<div id=uniq>ChromeUniq</div><span>ChromeSpan</span></body></html>";
static void dump(const char *label, uint32_t doc, const char *sel){
    uint64_t h = hokka_dom_doc_query(1, doc, slice_of(sel), 0);
    int64_t len=0; const uint8_t *p = hokka_dom_data_op(3, h, slice_of(""), &len);
    printf("%s %s handle=%llu computed=[%.*s]\n", label, sel,
      (unsigned long long)h, (int)(len>0?len:0), p?(const char*)p:"(null)");
}
int main(int argc, char **argv){
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset(); (void)hokka_load_html(slice_of(kPageHtml), 800.0f);
    printf("page styles=%u nodes-via-op0=%llu canvas=%llu\n", hokka_style_count(),
      (unsigned long long)hokka_doc_state_op(0,DOC_PAGE,0,0,0),
      (unsigned long long)hokka_doc_state_op(26,DOC_PAGE,0,0,0));
    dump("page", DOC_PAGE, "h1"); dump("page", DOC_PAGE, "#uniq");
    dump("page", DOC_PAGE, "p"); dump("page", DOC_PAGE, "span");
    dump("page", DOC_PAGE, "body"); dump("page", DOC_PAGE, "html");
    (void)hokka_doc_select(DOC_CHROME);
    hokka_doc_reset(); (void)hokka_load_html(slice_of(kChromeHtml), 800.0f);
    printf("chrome styles=%u nodes-via-op0=%llu\n", hokka_style_count(),
      (unsigned long long)hokka_doc_state_op(0,DOC_CHROME,0,0,0));
    printf("cross page op1 from chrome sel=%llu\n",
      (unsigned long long)hokka_doc_state_op(1,DOC_PAGE,0,0,0));
    dump("chrome", DOC_CHROME, "h2"); dump("chrome", DOC_CHROME, "#uniq");
    dump("chrome", DOC_CHROME, "span");
    // reset residue: style_dirty etc via ops 36; styles len after reset
    (void)hokka_doc_select(DOC_PAGE);
    (void)hokka_doc_lifecycle_op(0, DOC_PAGE, 0,0,0);
    printf("after page RESET: page styles(op1)=%llu legacy=%u chrome styles(op1)=%llu legacy-sel-chrome-skipped style_dirty(op36 page)=%llu\n",
      (unsigned long long)hokka_doc_state_op(1,DOC_PAGE,0,0,0), hokka_style_count(),
      (unsigned long long)hokka_doc_state_op(1,DOC_CHROME,0,0,0),
      (unsigned long long)hokka_doc_state_op(36,DOC_PAGE,0,0,0));
    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome legacy style_count after page reset=%u\n", hokka_style_count());
    return 0;
}
