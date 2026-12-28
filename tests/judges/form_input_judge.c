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

    // #253: range input paints track+thumb (no value text) and arrow keys
    // step the value within [min, max] via the existing form handling.
    {
        static const char *RANGE_HTML =
            "<html><head></head><body>"
            "<input type=\"range\" min=\"0\" max=\"100\" step=\"5\" value=\"25\">"
            "</body></html>";
        sl_u8 rsrc = { (uint8_t *)RANGE_HTML, (int64_t)strlen(RANGE_HTML) };
        hokka_load_html(rsrc, 900.0f);
        int track_idx = -1, thumb_idx = -1;
        uint32_t n = hokka_scene_count();
        for (uint32_t i = 0; i < n; i++) {
            SceneItem_g it = hokka_scene_item(i);
            if (it.kind_g == 6) track_idx = (int)i;
            if (it.kind_g == 7) thumb_idx = (int)i;
        }
        CHECK(track_idx >= 0, "range scene has a track item (kind 6)");
        CHECK(thumb_idx >= 0, "range scene has a thumb item (kind 7)");
        if (track_idx >= 0 && thumb_idx >= 0) {
            SceneItem_g tr = hokka_scene_item((uint32_t)track_idx);
            SceneItem_g th = hokka_scene_item((uint32_t)thumb_idx);
            float cx = tr.x_g + tr.w_g * 0.25f;
            float cy = tr.y_g;
            CHECK(th.x_g + th.w_g * 0.5f > cx - 4.0f && th.x_g + th.w_g * 0.5f < cx + 12.0f,
                  "thumb centre sits at the 25% value fraction");
            CHECK(hokka_input_at(cx, cy) == 1, "click focuses the range input");
            (void)hokka_input_key(39, 0, &len);  // ArrowRight: +step
            v = hokka_input_value(&len);
            CHECK(len == 2 && memcmp(v, "30", 2) == 0, "ArrowRight steps 25 -> 30");
            (void)hokka_input_key(37, 0, &len);  // ArrowLeft: -step
            v = hokka_input_value(&len);
            CHECK(len == 2 && memcmp(v, "25", 2) == 0, "ArrowLeft steps 30 -> 25");
            (void)hokka_input_key(40, 0, &len);  // ArrowDown: -step
            v = hokka_input_value(&len);
            CHECK(len == 2 && memcmp(v, "20", 2) == 0, "ArrowDown steps 25 -> 20");
            (void)hokka_input_key(0, 'x', &len);  // printable keys never edit a range
            v = hokka_input_value(&len);
            CHECK(len == 2 && memcmp(v, "20", 2) == 0, "printable key leaves range value unchanged");
        }
    }
    printf(failures ? "FAILURES %d\n" : "ALL PASS\n", failures);
    return failures ? 1 : 0;
}
