// Harness for core/form.goose: focus, typing, Backspace, GET submit.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "hokka_core.h"

// Leaf stubs for the platform shaper: advance is half the font size per byte.
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    (void)utf8; (void)font_weight; (void)is_mono; (void)is_italic; (void)font_family; (void)ff_len;
    return (float)len * font_size * 0.5f;
}
double hokka_monotonic_us(void) { return 0.0; }

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } else { printf("ok:   %s\n", msg); } } while (0)

static const char *HTML =
    "<html><head><title>Search Fixture</title></head><body>"
    "<form action=\"/search\" method=\"get\">"
    "<input type=\"text\" name=\"q\" value=\"\">"
    "<input type=\"submit\" name=\"btnG\" value=\"Go\">"
    "<input type=\"hidden\" name=\"gbv\" value=\"1\">"
    "</form></body></html>";

// Finds the first scene INPUT box (rect with w>50) by geometry: the q box.
static int input_rect(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1 && it.w_g > 50.0f) return (int)i;
    }
    return -1;
}

static int eq(const char *s, const char *want) { return s && strcmp(s, want) == 0; }

int main(void) {
    goose_init(0, NULL);
    sl_u8 src = { (uint8_t *)HTML, (int64_t)strlen(HTML) };
    hokka_load_html(src, 900.0f);
    int idx = input_rect();
    CHECK(idx >= 0, "scene has a search input box");
    if (idx < 0) return 1;
    SceneItem_g a = hokka_scene_item((uint32_t)idx);
    float cx = a.x_g + a.w_g / 2.0f, cy = a.y_g + a.h_g / 2.0f;
    CHECK(hokka_input_at(cx, cy) == 1, "click focuses the search input");

    int64_t len = 0;
    const uint8_t *v;
    const char *word = "hoka";
    for (int i = 0; word[i]; i++) {
        v = hokka_input_key(0, (uint32_t)word[i], &len);
        CHECK(len == 0, "printable key does not submit");
    }
    v = hokka_input_value(&len);
    CHECK(len == 4 && memcmp(v, "hoka", 4) == 0, "typed hoka is stored in value");
    v = hokka_input_key(8, 0, &len);
    CHECK(len == 0, "backspace does not submit");
    v = hokka_input_value(&len);
    CHECK(len == 3 && memcmp(v, "hok", 3) == 0, "backspace deletes one char");
    v = hokka_input_key(0, 'a', &len);
    v = hokka_input_value(&len);
    CHECK(len == 4 && memcmp(v, "hoka", 4) == 0, "retyped a restores hoka");
    v = hokka_input_key(8, 0, &len);
    v = hokka_input_key(0, 0x015F, &len);
    v = hokka_input_value(&len);
    CHECK(len == 5 && memcmp(v, "hok\xC5\x9f", 5) == 0, "UTF-8 key encodes two bytes");
    v = hokka_input_key(8, 0, &len);
    v = hokka_input_value(&len);
    CHECK(len == 3 && memcmp(v, "hok", 3) == 0, "backspace deletes a whole UTF-8 char");
    v = hokka_input_key(0, 'a', &len);
    v = hokka_input_value(&len);
    CHECK(len == 4 && memcmp(v, "hoka", 4) == 0, "retyped a restores hoka again");
    v = hokka_input_key(0, ' ', &len);
    v = hokka_input_key(0, 'b', &len);
    v = hokka_input_key(13, 0, &len);
    CHECK(len > 0 && eq((const char *)v, "/search?q=hoka+b&gbv=1"), "Space encodes as + in GET query");
    // Focus cleared by a miss must not accept keys.
    CHECK(hokka_input_at(890.0f, 690.0f) == 0, "click off input clears focus");
    v = hokka_input_value(&len);
    CHECK(len == 0, "unfocused value is empty");
    printf(failures ? "FAILURES %d\n" : "ALL PASS\n", failures);
    return failures ? 1 : 0;
}
