// Probe batch 88f: set_attr name_atom legs + getElementById.
// Page <p id=pg>: set_attr(data-new) new record; set_attr(title)
// existing record (in-place val swap); set_attr(id) existing.
// Chrome control. Reports op46/op164 + name slices after each.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char *kPage =
    "<!doctype html><html><head><title>probe-page</title></head><body>"
    "<p id=pg class=lead title=hi>hi</p>"
    "</body></html>";

static void dump_attrs(uint32_t doc, const char *tag) {
    uint64_t n = hokka_doc_state_op(46, doc, 0, 0, 0);
    printf("%s doc%u attrs=%llu\n", tag, doc, (unsigned long long)n);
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
    dump_attrs(0, "loaded");
    uint64_t h = hokka_dom_get_by_id(slice_of("pg"));
    printf("set_attr(data-new)=%u\n", hokka_dom_set_attr(h, slice_of("data-new"), slice_of("v1")));
    dump_attrs(0, "after-data-new");
    printf("set_attr(title)=%u\n", hokka_dom_set_attr(h, slice_of("title"), slice_of("bye")));
    dump_attrs(0, "after-title-swap");
    printf("set_attr(brand-new-thing)=%u\n", hokka_dom_set_attr(h, slice_of("brand-new-thing"), slice_of("v2")));
    dump_attrs(0, "after-brand-new");
    return 0;
}
