// hover_bench.c — times full restyle, layout-only and hover-driven restyle on a saved page.
// Usage: hover_bench page.html a.css b.css
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>
#include "hokka_core.h"
#include "sampler.h"
#pragma comment(lib, "winmm.lib")

static double now_ms(void) {
    LARGE_INTEGER frequency, counter;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart * 1000.0 / (double)frequency.QuadPart;
}

static uint8_t *read_file(const char *path, int64_t *out_len) {
    FILE *file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *bytes = (uint8_t *)malloc((size_t)size + 1);
    fread(bytes, 1, (size_t)size, file);
    fclose(file);
    *out_len = size;
    return bytes;
}

static sl_u8 slice_of(uint8_t *bytes, int64_t len) { sl_u8 s = { bytes, len }; return s; }

// FNV-1a over every scene item's paint fields and text bytes (text offsets excluded).
static uint64_t scene_hash(void) {
    uint64_t hash = 1469598103934665603ULL;
    uint32_t count = hokka_scene_count();
    for (uint32_t index = 0; index < count; index++) {
        SceneItem_g item = hokka_scene_item(index);
        item.text_off_g = 0;
        const uint8_t *bytes = (const uint8_t *)&item;
        for (size_t k = 0; k < sizeof(item); k++) { hash ^= bytes[k]; hash *= 1099511628211ULL; }
        int64_t text_len = 0;
        const uint8_t *text = item.kind_g == 2 ? hokka_scene_text(index, &text_len) : NULL;
        for (int64_t k = 0; text && k < text_len; k++) { hash ^= text[k]; hash *= 1099511628211ULL; }
    }
    return hash;
}

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    goose_init(argc, argv);
    int64_t html_len = 0, css_a_len = 0, css_b_len = 0;
    uint8_t *html = read_file(argv[1], &html_len);
    uint8_t *css_a = read_file(argv[2], &css_a_len);
    uint8_t *css_b = read_file(argv[3], &css_b_len);
    const float viewport_w = 1007.2f;

    double t0 = now_ms();
    hokka_parse_html_only(slice_of(html, html_len));
    double t1 = now_ms();
    hokka_css_add(slice_of(css_a, css_a_len));
    hokka_css_add(slice_of(css_b, css_b_len));
    double t2 = now_ms();
    uint32_t scene = hokka_recompute_and_layout(viewport_w);
    double t3 = now_ms();
    printf("parse_html      %8.1f ms\n", t1 - t0);
    printf("css_add         %8.1f ms\n", t2 - t1);
    printf("first restyle+layout %8.1f ms  scene=%u hash=%016llx\n", t3 - t2, scene, (unsigned long long)scene_hash());

    // Layout only: a viewport change without style_dirty goes through hokka_layout.
    const char *profile = getenv("PROFILE");
    HANDLE sampler = NULL;
    if (profile && strcmp(profile, "layout") == 0) sampler = sampler_start();
    double layout_total = 0.0;
    for (int run = 0; run < 3; run++) {
        double a = now_ms();
        hokka_layout(run % 2 ? viewport_w : viewport_w + 1.0f);
        layout_total += now_ms() - a;
    }
    hokka_layout(viewport_w);
    if (sampler) { sampler_stop_and_report(sampler, 45); sampler = NULL; }
    printf("layout only (avg of 3) %8.1f ms\n", layout_total / 3.0);

    // Hover sweep: move over text items spread across the first screen.
    uint32_t count = hokka_scene_count();
    if (profile && strcmp(profile, "hover") == 0) sampler = sampler_start();
    int restyles = 0, moves = 0, verified = 0, mismatches = 0;
    double restyle_total = 0.0, restyle_max = 0.0, move_total = 0.0, move_max = 0.0;
    int verify = getenv("VERIFY") != NULL;
    uint32_t stride = (count / 400) + 1;
    for (uint32_t index = 0; index < count && moves < 80; index += stride) {
        SceneItem_g item = hokka_scene_item(index);
        if (item.kind_g != 2 || item.y_g > 3000.0f) continue;
        moves++;
        double m0 = now_ms();
        hokka_pointer_move(item.x_g + 1.0f, item.y_g + item.h_g * 0.5f);
        double move_spent = now_ms() - m0;
        move_total += move_spent;
        if (move_spent > move_max) move_max = move_spent;
        if (!hokka_pointer_needs_layout()) {
            // Skipped: a forced full restyle must reproduce the same scene.
            if (verify) {
                uint64_t before = scene_hash();
                hokka_css_add(slice_of((uint8_t *)" ", 1));
                hokka_recompute_and_layout(viewport_w);
                uint64_t after = scene_hash();
                verified++;
                if (before != after) { mismatches++; printf("MISMATCH at scene item %u\n", index); }
            }
            continue;
        }
        double a = now_ms();
        hokka_recompute_and_layout(viewport_w);
        double spent = now_ms() - a;
        restyle_total += spent;
        if (spent > restyle_max) restyle_max = spent;
        restyles++;
    }
    if (sampler) { sampler_stop_and_report(sampler, 45); sampler = NULL; }
    printf("hover moves=%d restyles=%d avg=%.1f ms max=%.1f ms\n", moves, restyles,
           restyles ? restyle_total / restyles : 0.0, restyle_max);
    printf("pointer_move avg=%.3f ms max=%.3f ms\n", moves ? move_total / moves : 0.0, move_max);
    if (verify) printf("verified skips=%d mismatches=%d\n", verified, mismatches);
    hokka_pointer_leave();
    hokka_recompute_and_layout(viewport_w);
    printf("scene after leave=%u hash=%016llx\n", hokka_scene_count(), (unsigned long long)scene_hash());
    return 0;
}
