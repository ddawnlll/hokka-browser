// Probe batch 88g: attrdirected fixture shapes.
// Loads the judge's page/chrome fixtures; reports counts,
// val_lens (ops 136/140/144/146/152/156), plain pool records,
// div resolution and set_attr behavior.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>page-directed</title>"
    "<link rel=stylesheet href=page.css>"
    "<style>@font-face{font-family:PageFont;src:url(page.woff2)}"
    "@layer pagebase{div{color:red}}"
    ":root{--pagehue:red}</style>"
    "<script src=page.js></script>"
    "<script>pageInline()</script>"
    "</head><body><div id=pagebox data-page-attr=x>hi</div>"
    "<svg width=\"10\" height=\"10\">"
    "<a xlink:href=\"#frag\"><rect width=\"5\" height=\"5\"/></a></svg>"
    "</body></html>";
static const char *kChrome =
    "<!doctype html><html><head><title>chrome-directed</title>"
    "<link rel=stylesheet href=chrome.css>"
    "<style>@font-face{font-family:ChromeFont;src:url(chrome.woff2)}"
    "@layer chromebase{span{color:blue}}"
    ":root{--chromehue:blue}</style>"
    "<script src=chrome.js></script>"
    "<script>chromeInline()</script>"
    "</head><body><span id=chromebox data-chrome-attr=y>x</span>"
    "</body></html>";

static void dump_pool(uint32_t doc, const char *tag) {
    uint64_t n = hokka_doc_state_op(46, doc, 0, 0, 0);
    printf("%s doc%u pool=%llu nodes=%llu ext=%llu ff=%llu scr=%llu layer=%llu vn=%llu vv=%llu atoms=%llu\n",
           tag, doc, (unsigned long long)n,
           (unsigned long long)hokka_doc_state_op(0, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(4, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(6, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(3, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(53, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(54, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(55, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(56, doc, 0, 0, 0));
    printf("  val_lens ext136=%llu ff140=%llu scr144[0]=%llu scr144[1]=%llu layer146=%llu vn152=%llu vv156=%llu\n",
           (unsigned long long)hokka_doc_state_op(136, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(140, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(144, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(144, doc, 1, 0, 0),
           (unsigned long long)hokka_doc_state_op(146, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(152, doc, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(156, doc, 0, 0, 0));
    for (uint64_t i = 0; i < n; i++) {
        int64_t nlen = -1, vlen = -1;
        const uint8_t *nm = hokka_doc_state_op_text(38, doc, (uint32_t)i, slice_of(""), &nlen);
        const uint8_t *vl = hokka_doc_state_op_text(39, doc, (uint32_t)i, slice_of(""), &vlen);
        char nb[64] = "", vb[64] = "";
        if (nm && nlen > 0) { size_t c = nlen < 63 ? (size_t)nlen : 63; memcpy(nb, nm, c); }
        if (vl && vlen > 0) { size_t c = vlen < 63 ? (size_t)vlen : 63; memcpy(vb, vl, c); }
        printf("  [%llu] %s=%s atom=%llu ns=%llu\n",
               (unsigned long long)i, nb, vb,
               (unsigned long long)hokka_doc_state_op(164, doc, (uint32_t)i, 0, 0),
               (unsigned long long)hokka_doc_state_op(163, doc, (uint32_t)i, 0, 0));
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(0); hokka_doc_reset();
    hokka_load_html(slice_of(kPage), 800.0f);
    hokka_doc_select(1); hokka_doc_reset();
    hokka_load_html(slice_of(kChrome), 1024.0f);
    hokka_doc_select(0);
    dump_pool(0, "page");
    dump_pool(1, "chrome");
    uint64_t div = hokka_dom_get_by_id(slice_of("pagebox"));
    printf("div=%llu doc_id=%u\n", (unsigned long long)div, hokka_dom_node_doc_id(div));
    uint64_t pool0 = hokka_doc_state_op(46, 0, 0, 0, 0);
    printf("set class=%u pool=%llu\n",
           hokka_dom_set_attr(div, slice_of("class"), slice_of("wide")),
           (unsigned long long)hokka_doc_state_op(46, 0, 0, 0, 0));
    printf("set data-new=%u pool=%llu\n",
           hokka_dom_set_attr(div, slice_of("data-new"), slice_of("v1")),
           (unsigned long long)hokka_doc_state_op(46, 0, 0, 0, 0));
    (void)pool0;
    dump_pool(0, "page-after");
    return 0;
}
