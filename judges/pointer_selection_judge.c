// Harness for core/pointer.goose and inline text geometry: hover restyle,
// cursor kind, selection and nowrap shaping work at the leaf boundary [M:Y8].
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "hokka_core.h"
#include "page_pointer.h"

static int64_t measured_bytes;

// Leaf stub for the platform shaper: advance is half the font size per byte.
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    (void)utf8; (void)font_weight; (void)is_mono; (void)is_italic; (void)font_family; (void)ff_len;
    measured_bytes += len;
    return (float)len * font_size * 0.5f;
}
double hokka_monotonic_us(void) { return 0.0; }

// JS-off stubs: this judge links no V8 lib, so the trusted-click helper in
// host/page_pointer.c must see a dead engine [M:JS_ABI].
int hokka_js_ready(void) { return 0; }
int hokka_js_click_eval(const char *expr, size_t expr_len, float viewport_w,
                        char *out_buf, size_t out_cap, int *out_is_error) {
    (void)expr; (void)expr_len; (void)viewport_w; (void)out_buf; (void)out_cap;
    if (out_is_error) *out_is_error = 1;
    return 1;
}

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } else { printf("ok:   %s\n", msg); } } while (0)

static const char *HTML =
    "<html><head><style>"
    "p { color: #ff0000 } p:hover { color: #0000ff } a:hover { color: #00ff00 }"
    "</style></head><body>"
    "<p>Hello world</p>"
    "<p>Second line</p>"
    "<a href=\"next.html\">next</a>"
    "</body></html>";

// Returns the index of the n-th SCENE_TEXT item (kind 2), or -1.
static int nth_text(uint32_t n) {
    uint32_t count = hokka_scene_count();
    uint32_t seen = 0;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 2) { if (seen == n) return (int)i; seen++; }
    }
    return -1;
}

// Bound work to one full run plus the line-end space trim (#221).
static void test_nowrap_measurement(void) {
    const char prefix[] = "<p style=\"white-space:nowrap\">";
    const char word[] = "market ";
    char page[sizeof(prefix) + 4000 * (sizeof(word) - 1)];
    memcpy(page, prefix, sizeof(prefix) - 1);
    for (int words = 1000; words <= 4000; words *= 2) {
        size_t length = sizeof(prefix) - 1;
        for (int index = 0; index < words; index++) {
            memcpy(page + length, word, sizeof(word) - 1);
            length += sizeof(word) - 1;
        }
        measured_bytes = 0;
        hokka_load_html((sl_u8){(uint8_t *)page, (int64_t)length}, 100.0f);
        printf("nowrap: %d words, %lld bytes measured\n", words, (long long)measured_bytes);
        CHECK(nth_text(0) >= 0 && nth_text(1) < 0, "nowrap emits a single overflowing run");
        int64_t text_bytes = (int64_t)(length - (sizeof(prefix) - 1));
        CHECK(measured_bytes >= text_bytes - 1 && measured_bytes <= 2 * text_bytes,
              "nowrap measures at most two runs of text");
    }
}

// Moves the pointer onto the n-th text run of the loaded page; returns its index.
static int hover_text_run(uint32_t n) {
    int index = nth_text(n);
    if (index < 0) return -1;
    SceneItem_g item = hokka_scene_item((uint32_t)index);
    hokka_pointer_move(item.x_g + 1.0f, item.y_g + 1.0f);
    return index;
}

// A hover move restyles only when a :hover selector prefix can match an
// element whose hover state flips (hover_change_restyles, core/css.goose).
static void test_hover_filter(void) {
    static const char *SCOPED =
        "<html><head><style>"
        ".missing a:hover { color: #00ff00 } .box:hover .child { color: #0000ff }"
        "</style></head><body>"
        "<p>Plain text</p><div class=\"box\"><p class=\"child\">Child text</p></div>"
        "<a href=\"next.html\">link</a>"
        "</body></html>";
    hokka_load_html((sl_u8){(uint8_t *)SCOPED, (int64_t)strlen(SCOPED)}, 800.0f);
    hokka_pointer_leave();
    hokka_recompute_and_layout(800.0f);

    hover_text_run(0);
    CHECK(hokka_pointer_needs_layout() == 0, "hover onto text no :hover prefix matches does not relayout");
    hover_text_run(2);
    CHECK(hokka_pointer_needs_layout() == 0, "a:hover under a missing ancestor does not relayout");

    int child = nth_text(1);
    uint32_t base = child >= 0 ? hokka_scene_item((uint32_t)child).color_g : 0;
    hover_text_run(1);
    CHECK(hokka_pointer_needs_layout() == 1, "entering .box marks layout dirty for .box:hover .child");
    hokka_recompute_and_layout(800.0f);
    child = nth_text(1);
    CHECK(child >= 0 && hokka_scene_item((uint32_t)child).color_g != base, ".box:hover .child restyles the child");
    hokka_pointer_leave();
    CHECK(hokka_pointer_needs_layout() == 1, "leaving .box marks layout dirty again");
    hokka_recompute_and_layout(800.0f);
    child = nth_text(1);
    CHECK(child >= 0 && hokka_scene_item((uint32_t)child).color_g == base, "leaving .box restores the child colour");

    // :hover inside a functional pseudo-class is not reasoned about: restyle.
    static const char *NEGATED =
        "<html><head><style>p:not(:hover) { color: #00ff00 }</style></head>"
        "<body><p>Negated</p></body></html>";
    hokka_load_html((sl_u8){(uint8_t *)NEGATED, (int64_t)strlen(NEGATED)}, 800.0f);
    hokka_pointer_leave();
    hokka_recompute_and_layout(800.0f);
    hover_text_run(0);
    CHECK(hokka_pointer_needs_layout() == 1, ":not(:hover) always restyles on a hover change");
    hokka_pointer_leave();
    hokka_recompute_and_layout(800.0f);
}

// Run the pointer and layout checks in the same engine.
int main(void) {
    goose_init(0, NULL);
    sl_u8 src = { (uint8_t *)HTML, (int64_t)strlen(HTML) };
    hokka_load_html(src, 800.0f);
    int t0 = nth_text(0), t1 = nth_text(1);
    CHECK(t0 >= 0 && t1 >= 0, "scene has two paragraph text runs");
    if (t0 < 0 || t1 < 0) return 1;

    SceneItem_g a = hokka_scene_item((uint32_t)t0);
    uint32_t red = a.color_g;

    // Hover over the first paragraph's text.
    uint32_t cur = hokka_pointer_move(a.x_g + 2.0f, a.y_g + 2.0f);
    CHECK(cur == 2, "pointer over text reports CURSOR_TEXT");
    CHECK(hokka_pointer_needs_layout() == 1, "hover change marks layout dirty when :hover rule exists");
    hokka_recompute_and_layout(800.0f);
    CHECK(hokka_scene_item((uint32_t)t0).color_g != red, "p:hover restyles hovered paragraph");
    uint32_t hovered = hokka_scene_item((uint32_t)t0).color_g;

    // Moving to the same spot again must not dirty the layout.
    hokka_pointer_move(a.x_g + 2.0f, a.y_g + 2.0f);
    CHECK(hokka_pointer_needs_layout() == 0, "unchanged hover target does not relayout");

    // Leaving the page restores the paragraph colour.
    hokka_pointer_leave();
    hokka_recompute_and_layout(800.0f);
    CHECK(hokka_scene_item((uint32_t)t0).color_g == red, "leaving page restores paragraph colour");
    CHECK(hovered != red, "hover colour differed from base colour");

    // Link text reports CURSOR_POINTER.
    SceneItem_g l = hokka_scene_item((uint32_t)nth_text(2));
    if (nth_text(2) >= 0) {
        cur = hokka_pointer_move(l.x_g + 1.0f, l.y_g + 1.0f);
        CHECK(cur == 1, "pointer over link reports CURSOR_POINTER");
    } else {
        printf("FAIL: link text run not found\n"); failures++;
    }
    hokka_pointer_leave();

    // Selection: drag from the start of paragraph 0 into the end of paragraph 1.
    uint32_t started = hokka_pointer_begin_select(a.x_g + 0.0f, a.y_g + 1.0f);
    CHECK(started == 1, "begin_select on text returns 1");
    SceneItem_g b = hokka_scene_item((uint32_t)t1);
    uint32_t moved = hokka_pointer_extend_select(b.x_g + b.w_g - 1.0f, b.y_g + 1.0f);
    CHECK(moved == 1, "extend_select onto second paragraph returns 1");
    uint32_t rects = hokka_selection_rect_count();
    CHECK(rects >= 2, "selection across two runs yields at least two rects");
    int64_t len = 0;
    const uint8_t *txt = hokka_selection_text(&len);
    char buf[512] = {0};
    if (len > 0 && len < 511) memcpy(buf, txt, (size_t)len);
    printf("      selected text: [%s]\n", buf);
    CHECK(len > 0 && strncmp(buf, "Hello", 5) == 0, "selected text starts at 'Hello'");
    CHECK(strchr(buf, '\n') != NULL, "selection across lines inserts a newline");

    // Pointer press off text clears the selection.
    uint32_t none = hokka_pointer_begin_select(-50.0f, -50.0f);
    CHECK(none == 0, "begin_select off text returns 0");
    CHECK(hokka_selection_rect_count() == 0, "clearing selection removes rects");

    // Portable host/page_pointer.c state machine checks.
    HokkaPagePointer pt;
    hokka_page_pointer_reset(&pt);
    HokkaPointerResult mr = hokka_page_pointer_move(&pt, a.x_g + 2.0f, a.y_g + 2.0f, 10.0f, 10.0f);
    CHECK(mr.cursor == HOKKA_CURSOR_TEXT && mr.cursor_changed == 1, "page_pointer move sets TEXT cursor");
    CHECK(mr.needs_layout == 1 && mr.needs_redraw == 1, "page_pointer move flags relayout on :hover");
    hokka_recompute_and_layout(800.0f);

    HokkaPointerResult lr = hokka_page_pointer_leave(&pt);
    CHECK(lr.cursor == HOKKA_CURSOR_ARROW && lr.cursor_changed == 1, "page_pointer leave resets cursor to ARROW");
    CHECK(lr.needs_layout == 1, "page_pointer leave flags relayout on :hover");
    hokka_recompute_and_layout(800.0f);

    // Click within 4px threshold is not a drag; moving >= 4px is a drag.
    hokka_page_pointer_down(&pt, a.x_g + 1.0f, a.y_g + 1.0f, 10.0f, 10.0f);
    hokka_page_pointer_move(&pt, a.x_g + 2.0f, a.y_g + 2.0f, 11.0f, 11.0f);
    CHECK(hokka_page_pointer_up(&pt) == 0, "sub-4px move is a click, not a drag");

    hokka_page_pointer_down(&pt, a.x_g + 0.0f, a.y_g + 1.0f, 10.0f, 10.0f);
    HokkaPointerResult dr = hokka_page_pointer_move(&pt, b.x_g + b.w_g - 1.0f, b.y_g + 1.0f, 20.0f, 30.0f);
    CHECK(dr.needs_redraw == 1, "drag >= 4px extends selection and requests redraw");
    CHECK(hokka_page_pointer_up(&pt) == 1, "release after >= 4px move reports drag");

    // Double-click selects word; triple-click selects whole line/section.
    hokka_page_pointer_down_click(&pt, a.x_g + 2.0f, a.y_g + 1.0f, 10.0f, 10.0f, 2);
    len = 0;
    txt = hokka_selection_text(&len);
    memset(buf, 0, sizeof(buf));
    if (len > 0 && len < 511) memcpy(buf, txt, (size_t)len);
    CHECK(len == 5 && strcmp(buf, "Hello") == 0, "double-click selects word 'Hello'");
    CHECK(hokka_page_pointer_up(&pt) == 1, "release after a double click does not follow a link");

    hokka_page_pointer_down_click(&pt, a.x_g + 2.0f, a.y_g + 1.0f, 10.0f, 10.0f, 3);
    len = 0;
    txt = hokka_selection_text(&len);
    memset(buf, 0, sizeof(buf));
    if (len > 0 && len < 511) memcpy(buf, txt, (size_t)len);
    CHECK(len == 11 && strcmp(buf, "Hello world") == 0, "triple-click selects whole section 'Hello world'");
    hokka_selection_clear();

    // "Select all" takes every text run; only an <img> counts as an image.
    CHECK(hokka_selection_all() == 1, "select all reports a selection");
    len = 0;
    txt = hokka_selection_text(&len);
    memset(buf, 0, sizeof(buf));
    if (len > 0 && len < 511) memcpy(buf, txt, (size_t)len);
    CHECK(strncmp(buf, "Hello world", 11) == 0 && strstr(buf, "Second line") && strstr(buf, "next"),
          "select all returns the whole page text");
    len = -1;
    (void)hokka_hit_test_image(a.x_g + 1.0f, a.y_g + 1.0f, &len);
    CHECK(len == 0, "text is not an image");
    hokka_selection_clear();

    test_nowrap_measurement();
    test_hover_filter();
    goose_exit();
    printf(failures ? "RESULT: %d failure(s)\n" : "RESULT: all checks passed\n", failures);
    return failures ? 1 : 0;
}
