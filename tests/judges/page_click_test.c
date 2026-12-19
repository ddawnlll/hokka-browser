// ============================================================================
// judges/page_click_test.c — Trusted shell click + form keys judge
// ============================================================================
//
// WHY
//   The shells dispatch trusted clicks through host/page_pointer.c
//   (hokka_page_click_js) and form keys through hokka_page_form_key. Without
//   a judge, a shell can silently stop firing JS events again (the demos
//   page buttons were dead in the GUI while headless scene counts passed).
//
// WHAT
//   1. Minimal page: click fires the listener, DOM text changes.
//   2. Real demos page at width 812: Grow button reshapes flex, output text.
//   3. Form: click focuses, typing appends (Hokka -> Hokka!).
//   4. Real demos page at width 1007: MessageChannel ping-pong completes
//      (async setTimeout delivery drained by the click eval) and the
//      ArrayBuffer transfer detaches the sender buffer.
//
// WHERE
//   make test -> judges/page_click_test.c (links libhokka_v8.a)
//
// MONOGRAPH   [M:Y8] [M:M2] [M:M3]
// ============================================================================
// Click probe: load a page with a button listener, fire the trusted click
// helper at the button, and check the DOM text changed [M:M2].
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#include "javascript/js_abi.h"
#include "input/page_pointer.h"
#include "browser_interface/chrome_shell.h"
#include "browser_interface/chrome_document.h"

float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    (void)utf8; (void)font_weight; (void)is_mono; (void)is_italic;
    (void)font_family; (void)ff_len;
    return (float)len * font_size * 0.5f;
}
double hokka_monotonic_us(void) { return 0.0; }

int main(void) {
    const char *html =
        "<!doctype html><html><body>"
        "<button id=\"b\" type=\"button\" style=\"width:200px;height:60px\">PROBE</button>"
        "<p id=\"out\">not clicked</p>"
        "<script>document.getElementById('b').addEventListener('click',function(){"
        "document.getElementById('out').textContent='CLICKED OK';});</script>"
        "</body></html>";
    goose_init(0, NULL);
    sl_u8 bytes = { (const uint8_t *)html, (int64_t)strlen(html) };
    hokka_load_html(bytes, 800.0f);
    hokka_js_init();
    hokka_js_set_document_url("file:///tmp/probe.html", strlen("file:///tmp/probe.html"));
    char jerr[256] = {0};
    int src_rc = hokka_js_run_document_scripts(800.0f, 500, jerr, sizeof(jerr));
    printf("scripts rc=%d %s\n", src_rc, jerr);
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        printf("scene[%u] kind=%u x=%.0f y=%.0f w=%.0f h=%.0f slot=%u\n",
               i, it.kind_g, (double)it.x_g, (double)it.y_g, (double)it.w_g, (double)it.h_g, it.dom_slot_g);
    }
    uint64_t owner = hokka_hit_test_owner(100.0f, 30.0f);
    printf("owner handle=%llu slot=%llu\n",
           (unsigned long long)owner, (unsigned long long)(owner & 0xFFFFFFFFull));
    // Mimic the shell: build+show the chrome document (selects CHROME
    // internally, restores PAGE), then fire the trusted click.
    HokkaShellView view; memset(&view, 0, sizeof(view));
    view.width = 1024.0f; view.height = 640.0f; view.sidebar_visible = 1;
    hokka_chrome_shell_place(&view, 0, 0.0f);
    printf("page rect x=%.0f y=%.0f w=%.0f h=%.0f doc_cur(before show)=%u\n",
           (double)view.page_x, (double)view.page_y, (double)view.page_w, (double)view.page_h,
           hokka_doc_current());
    hokka_chrome_shell_show(&view);
    printf("doc_cur(after show)=%u\n", hokka_doc_current());
    uint8_t fired = hokka_page_click_js(100.0f, 30.0f, 800.0f);
    printf("fired=%u\n", fired);
    char out[128]; int iserr = 0;
    const char *expr = "document.getElementById('out').textContent";
    hokka_js_eval_console(expr, strlen(expr), out, sizeof(out), &iserr);
    printf("out text=%s err=%d\n", out, iserr);
    if (!(fired && strstr(out, "CLICKED") != NULL)) return 2;

    // Probe 2: the real demos page at shell width. Grow button rect is
    // (57,347,167,39) at width 812; click its centre (140,366).
    FILE *f = fopen("tests/fixtures/demos.html", "rb");
    if (!f) { printf("no demos fixture\n"); return 3; }
    fseek(f, 0, SEEK_END); long flen = ftell(f); fseek(f, 0, SEEK_SET);
    char *fbuf = malloc((size_t)flen + 1);
    if (fread(fbuf, 1, (size_t)flen, f) != (size_t)flen) { fclose(f); return 3; }
    fclose(f); fbuf[flen] = 0;
    sl_u8 fbytes = { (const uint8_t *)fbuf, (int64_t)flen };
    hokka_load_html(fbytes, 812.0f);
    hokka_js_set_document_url("file:///tests/fixtures/demos.html", strlen("file:///tests/fixtures/demos.html"));
    char jerr2[256] = {0};
    int rc2 = hokka_js_run_document_scripts(812.0f, 500, jerr2, sizeof(jerr2));
    printf("demos scripts rc=%d %s\n", rc2, jerr2);
    uint64_t owner2 = hokka_hit_test_owner(140.0f, 366.0f);
    printf("demos owner slot=%llu\n", (unsigned long long)(owner2 & 0xFFFFFFFFull));
    uint8_t fired2 = hokka_page_click_js(140.0f, 366.0f, 812.0f);
    printf("demos fired=%u\n", fired2);
    char out2[256]; int iserr2 = 0;
    const char *expr2 = "document.getElementById('flex-output').textContent";
    hokka_js_eval_console(expr2, strlen(expr2), out2, sizeof(out2), &iserr2);
    printf("flex-output=%s err=%d\n", out2, iserr2);
    // Probe 3: form focus + typing through the shared helpers.
    const char *iform = "<form><input id=\"n\" type=\"text\" value=\"Hokka\"></form>";
    sl_u8 ibytes = { (const uint8_t *)iform, (int64_t)strlen(iform) };
    hokka_load_html(ibytes, 800.0f);
    uint8_t focused_hit = hokka_page_click_js(60.0f, 20.0f, 800.0f);
    printf("input click fired=%u focused=%u\n", focused_hit, hokka_input_focused());
    const uint8_t *surl = NULL; int64_t slen2 = 0;
    uint8_t consumed = hokka_page_form_key(0, '!', &surl, &slen2);
    int64_t vlen = -1; const uint8_t *val = hokka_input_value(&vlen);
    char val_copy[64];
    if (vlen >= 0 && vlen < (int64_t)sizeof(val_copy)) { memcpy(val_copy, val, (size_t)vlen); val_copy[vlen] = 0; } else val_copy[0] = 0;
    printf("typed consumed=%u value=%.*s (len=%lld)\n", consumed, (int)vlen, val, (long long)vlen);
    // Probe 4: MessageChannel ping-pong (async setTimeout delivery).
    sl_u8 pbytes = { (const uint8_t *)fbuf, (int64_t)flen };
    hokka_load_html(pbytes, 1007.0f);
    hokka_js_set_document_url("file:///tests/fixtures/demos.html", strlen("file:///tests/fixtures/demos.html"));
    char jerr3[256] = {0};
    int rc3 = hokka_js_run_document_scripts(1007.0f, 500, jerr3, sizeof(jerr3));
    printf("ping scripts rc=%d %s\n", rc3, jerr3);
    uint8_t fired4 = hokka_page_click_js(221.0f, 3540.0f, 1007.0f);
    char out4[256]; int iserr4 = 0;
    const char *expr4 = "document.getElementById('js-output').textContent";
    hokka_js_eval_console(expr4, strlen(expr4), out4, sizeof(out4), &iserr4);
    printf("ping fired=%u js-output=%s err=%d\n", fired4, out4, iserr4);
    uint8_t fired5 = hokka_page_click_js(535.0f, 3540.0f, 1007.0f);
    char out5[256]; int iserr5 = 0;
    hokka_js_eval_console(expr4, strlen(expr4), out5, sizeof(out5), &iserr5);
    printf("clone fired=%u js-output=%s err=%d\n", fired5, out5, iserr5);
    free(fbuf);
    return (fired2 && strstr(out2, "flex-grows 4x") != NULL && consumed && vlen == 6 && memcmp(val_copy, "Hokka!", 6) == 0
            && fired4 && strstr(out4, "hops") != NULL
            && fired5 && strstr(out5, "detached") != NULL) ? 0 : 4;
}
