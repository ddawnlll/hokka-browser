// ============================================================================
// tests/css_realworld_regression_test.c — Regression tests for real-world CSS
// ============================================================================
//
// WHY
//   Captures two generic CSS bugs uncovered by opening Wikipedia's Vector 2022
//   page in Hokka:
//     1. CSS Overflow Level 3 two-value shorthands (`overflow: hidden auto`)
//        and `auto`/`scroll` failed to clip descendants to `max-height`,
//        letting tall containers overlap following siblings.
//     2. `eval_media_feature()` stripped `calc(` before calling
//        `parse_length_px()`, causing `@media (max-width: calc(1120px - 1px))`
//        to evaluate to `1120px` instead of `1119px`.
//
// WHAT
//   Loads minimal HTML documents through `hokka_load_html()` and asserts the
//   emitted Scene IR clip rectangles and matched `@media` rules.
//
// WHERE
//   Standalone C test linked against `build/hokka_core.lib` (Windows) or
//   `build/libhokka_core.a` (POSIX).
//
// INVARIANTS
//   - Tests Scene IR output directly; CSSOM-only checks are insufficient.
//   - Uses generic CSS constructs with zero site-specific assumptions.
//
// MONOGRAPH   [M:K2] [M:0.5.2§9.2]
// ============================================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "hokka_core.h"

// Wraps a C string literal in a Goose byte slice.
static sl_u8 slice_from_cstr(const char *text) {
    sl_u8 slice = { (uint8_t *)text, (int64_t)strlen(text) };
    return slice;
}

// Finds the first Scene IR text item containing `needle`, or returns 0.
static int find_scene_text_item(const char *needle, SceneItem_g *out_item) {
    uint32_t count = hokka_scene_count();
    size_t needle_len = strlen(needle);
    for (uint32_t index = 0; index < count; index++) {
        SceneItem_g item = hokka_scene_item(index);
        if (item.kind_g != 2) continue;
        int64_t text_len = 0;
        const uint8_t *text = hokka_scene_text(index, &text_len);
        if (!text || text_len < (int64_t)needle_len) continue;
        for (int64_t pos = 0; pos + (int64_t)needle_len <= text_len; pos++) {
            if (memcmp(text + pos, needle, needle_len) == 0) {
                *out_item = item;
                return 1;
            }
        }
    }
    return 0;
}

// Asserts that `overflow` declaration clips tall descendants to `max-height`.
static int check_overflow_clips(const char *label, const char *overflow_decl, int expect_clipped) {
    char html[1024];
    snprintf(html, sizeof(html),
             "<!doctype html><html><body style='margin:0'>"
             "<div style='%s'>"
             "<div style='max-height:60px'>"
             "<p style='margin:0;line-height:20px'>LineOne</p>"
             "<p style='margin:0;line-height:20px'>LineTwo</p>"
             "<p style='margin:0;line-height:20px'>LineThree</p>"
             "<p style='margin:0;line-height:20px'>LineFour</p>"
             "<p style='margin:0;line-height:20px'>LineFive</p>"
             "</div></div>"
             "<p style='margin:0;line-height:20px'>AfterBox</p>"
             "</body></html>",
             overflow_decl);
    hokka_load_html(slice_from_cstr(html), 800.0f);

    SceneItem_g line_five = {0};
    SceneItem_g after_box = {0};
    if (!find_scene_text_item("LineFive", &line_five) ||
        !find_scene_text_item("AfterBox", &after_box)) {
        // When clipped outside the box, layout may omit LineFive entirely (also PASS).
        if (expect_clipped && !find_scene_text_item("LineFive", &line_five) &&
            find_scene_text_item("AfterBox", &after_box)) {
            printf("PASS [%s]: LineFive culled outside clip rect\n", label);
            return 0;
        }
        fprintf(stderr, "FAIL [%s]: missing expected text items\n", label);
        return 1;
    }

    int is_clipped = (line_five.clip_w_g >= 0.0f && line_five.clip_h_g >= 0.0f &&
                      line_five.clip_y_g + line_five.clip_h_g <= after_box.y_g + 0.5f);
    if (expect_clipped && !is_clipped) {
        fprintf(stderr,
                "FAIL [%s]: expected LineFive clipped <= AfterBox.y (%.1f), got clip=(%.1f,%.1f,%.1f,%.1f)\n",
                label, after_box.y_g, line_five.clip_x_g, line_five.clip_y_g,
                line_five.clip_w_g, line_five.clip_h_g);
        return 1;
    }
    if (!expect_clipped && is_clipped) {
        fprintf(stderr, "FAIL [%s]: expected overflow:visible to stay unclipped\n", label);
        return 1;
    }
    printf("PASS [%s]: clipped=%d clip_h=%.1f after_y=%.1f\n",
           label, is_clipped, line_five.clip_h_g, after_box.y_g);
    return 0;
}

// Asserts that `@media (max-width: calc(1120px - 1px))` evaluates to 1119px, not 1120px.
static int check_media_calc_boundary(void) {
    const char *html =
        "<!doctype html><html><head><style>"
        "#probe { color: #0000ff; }"
        "@media screen and (max-width: calc(1120px - 1px)) { #probe { color: #ff0000; } }"
        "</style></head><body><p id='probe'>MediaProbe</p></body></html>";

    hokka_load_html(slice_from_cstr(html), 1120.0f);
    SceneItem_g at_1120 = {0};
    if (!find_scene_text_item("MediaProbe", &at_1120)) {
        fprintf(stderr, "FAIL [media_calc_1120]: missing MediaProbe\n");
        return 1;
    }
    if (at_1120.color_g != 0xFF0000FFu) {
        fprintf(stderr, "FAIL [media_calc_1120]: expected #ff0000ff at 1120px, got #%.8x\n",
                at_1120.color_g);
        return 1;
    }

    hokka_load_html(slice_from_cstr(html), 1119.0f);
    SceneItem_g at_1119 = {0};
    if (!find_scene_text_item("MediaProbe", &at_1119)) {
        fprintf(stderr, "FAIL [media_calc_1119]: missing MediaProbe\n");
        return 1;
    }
    if (at_1119.color_g != 0xFFFF0000u) {
        fprintf(stderr, "FAIL [media_calc_1119]: expected #ffff0000 at 1119px, got #%.8x\n",
                at_1119.color_g);
        return 1;
    }
    printf("PASS [media_calc]: 1120px=#%08x 1119px=#%08x\n", at_1120.color_g, at_1119.color_g);
    return 0;
}

// Asserts that `overflow-x: clip; overflow-y: visible` does NOT clip vertically.
static int check_overflow_axis_independence(void) {
    const char *html =
        "<!doctype html><html><body style='margin:0'>"
        "<div style='width:200px;max-height:40px;overflow-x:clip;overflow-y:visible;'>"
        "<p style='margin:0;line-height:20px'>TopLine</p>"
        "<p style='margin:0;line-height:20px'>MidLine</p>"
        "<p style='margin:0;line-height:20px'>OverflowYVisible</p>"
        "</div></body></html>";
    hokka_load_html(slice_from_cstr(html), 800.0f);
    SceneItem_g item = {0};
    if (!find_scene_text_item("OverflowYVisible", &item)) {
        fprintf(stderr, "FAIL [overflow_x_clip_y_visible]: OverflowYVisible was incorrectly culled vertically\n");
        return 1;
    }
    if (item.clip_h_g >= 0.0f && item.clip_h_g < 100.0f) {
        fprintf(stderr, "FAIL [overflow_x_clip_y_visible]: vertical clip_h=%.1f should be unbounded\n",
                item.clip_h_g);
        return 1;
    }
    printf("PASS [overflow_x_clip_y_visible]: clip_w=%.1f clip_h=%.1f\n", item.clip_w_g, item.clip_h_g);
    return 0;
}

// Asserts that @supports does NOT falsely advertise mask-image / -webkit-mask-image.
static int check_supports_mask_image_false(void) {
    const char *html =
        "<!doctype html><html><head><style>"
        "#icon { color: #008000; }"
        "@supports (-webkit-mask-image: none) or (mask-image: none) { #icon { color: #ff0000; } }"
        "</style></head><body><p id='icon'>MaskProbe</p></body></html>";
    hokka_load_html(slice_from_cstr(html), 800.0f);
    SceneItem_g probe = {0};
    if (!find_scene_text_item("MaskProbe", &probe)) {
        fprintf(stderr, "FAIL [supports_mask_image]: missing MaskProbe\n");
        return 1;
    }
    if (probe.color_g != 0xFF008000u) {
        fprintf(stderr, "FAIL [supports_mask_image]: expected fallback #ff008000, got #%08x\n",
                probe.color_g);
        return 1;
    }
    printf("PASS [supports_mask_image]: color=#%08x (fallback kept)\n", probe.color_g);
    return 0;
}

// Entry point running all real-world CSS regression checks.
int main(int argc, char **argv) {
    goose_init(argc, argv);
    int failures = 0;
    failures += check_overflow_clips("overflow_hidden_auto", "overflow: hidden auto;", 1);
    failures += check_overflow_clips("overflow_auto", "overflow: auto;", 1);
    failures += check_overflow_clips("overflow_scroll", "overflow: scroll;", 1);
    failures += check_overflow_clips("overflow_visible", "overflow: visible;", 0);
    failures += check_overflow_axis_independence();
    failures += check_media_calc_boundary();
    failures += check_supports_mask_image_false();
    if (failures > 0) {
        fprintf(stderr, "FAILED: %d check(s) failed\n", failures);
        return 1;
    }
    printf("ALL PASS\n");
    return 0;
}
