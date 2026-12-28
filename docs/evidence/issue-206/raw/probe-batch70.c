// probe-batch70: verify css_buf append+reparse stamps a new rule record.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-rules</title>"
    "<style>#pagea{color:red}.pageb{width:10px}p::before{content:'x'}</style>"
    "</head><body><div id=pagea class=pageb><p>hi</p></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-rules</title>"
    "<style>@layer base{span{color:green}}*{margin:0}</style>"
    "</head><body><span>x</span></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    (void)argc; (void)argv;
    (void)hokka_doc_select(0);
    (void)legacy_load(kPageHtml);
    (void)hokka_doc_select(1);
    (void)legacy_load(kChromeHtml);
    (void)hokka_doc_select(0);
    printf("pre  page rules=%llu chrome rules=%llu page cssbytes=%llu\n",
           (unsigned long long)hokka_doc_state_op(2, 0, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(2, 1, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(49, 0, 0, 0, 0));
    int64_t len = -1;
    (void)hokka_doc_state_op_text(13, 0, 0, slice_of("#late{left:2px}"), &len);
    printf("append page: rules=%llu cssbytes=%llu rec3 sel_off=%llu sel_len=%llu decl_off=%llu decl_len=%llu spec=%llu order=%llu\n",
           (unsigned long long)hokka_doc_state_op(2, 0, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(49, 0, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(119, 0, 3, 0, 0),
           (unsigned long long)hokka_doc_state_op(120, 0, 3, 0, 0),
           (unsigned long long)hokka_doc_state_op(121, 0, 3, 0, 0),
           (unsigned long long)hokka_doc_state_op(122, 0, 3, 0, 0),
           (unsigned long long)hokka_doc_state_op(123, 0, 3, 0, 0),
           (unsigned long long)hokka_doc_state_op(124, 0, 3, 0, 0));
    printf("chrome untouched: rules=%llu rec2 sel_len=%llu\n",
           (unsigned long long)hokka_doc_state_op(2, 1, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(120, 1, 2, 0, 0));
    // text ops 26/27 pre-fix should answer "" (unhandled)
    const uint8_t *s = hokka_doc_state_op_text(26, 0, 3, slice_of(""), &len);
    printf("pre-fix text26 page rec3: len=%lld ptr=%p first=%d\n",
           (long long)len, (void *)s, s ? s[0] : -1);
    // reset residue: css_rules/css_buf after LIFE_RESET op0 on page
    (void)hokka_doc_state_op_text(26, 0, 0, slice_of(""), &len);
    uint64_t w = hokka_doc_lifecycle_op(0, 0, 0, 0, 0);
    printf("reset page w=%llu rules=%llu cssbytes=%llu nodes=%llu\n",
           (unsigned long long)w,
           (unsigned long long)hokka_doc_state_op(2, 0, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(49, 0, 0, 0, 0),
           (unsigned long long)hokka_doc_state_op(0, 0, 0, 0, 0));
    return 0;
}
