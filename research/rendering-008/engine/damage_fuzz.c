// ============================================================================
// research/rendering-008/engine/damage_fuzz.c — Randomized soundness check
// ============================================================================
//
// WHY
//   The fixture workloads exercise a few mutation shapes. The token matcher
//   and the pixel-move path must stay sound for any mix of inserts, removals,
//   restyles, opacity groups, scrolls and overlays, so this drives the real
//   Goose core with random DOM mutations and compares every incremental frame
//   byte-for-byte with a full repaint [M:Y5] [M:I1].
//
// WHAT
//   Random documents (nested boxes, text, opacity groups, integer and
//   fractional sizes), then per frame one to three random mutations from:
//   text edit, restyle (colour, size, opacity, border, radius, margin),
//   insert, remove, integer or fractional scroll, selection drag, DevTools
//   highlight. Prints one summary line; exits 1 on any mismatch.
//
// WHERE
//   damage_fuzz ──includes──▶ damage_bench.c (CPU painter, DOM helpers)
//               ──calls──▶ host/damage.c, Goose exports
//
// INVARIANTS
//   - Deterministic for a given seed: a failure is reproducible by seed.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I1]
// ============================================================================

#define main damage_bench_main
#include "damage_bench.c"
#undef main

static uint64_t g_random_state;

static uint32_t random_u32(void) {
    uint64_t x = g_random_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_random_state = x;
    return (uint32_t)(x >> 16);
}

static int random_range(int low, int high) { return low + (int)(random_u32() % (uint32_t)(high - low + 1)); }

#define FUZZ_MAX_ELEMENTS 160

static int g_element_count;
static int g_integer_lengths;   // DAMAGE_FUZZ_INTEGER=1: whole-pixel layout, so moves fire often

static void random_colour(char *out, size_t size) {
    snprintf(out, size, "#%02x%02x%02x", random_range(0, 255), random_range(0, 255), random_range(0, 255));
}

// Random length: integer px most of the time, fractional sometimes.
static void random_length(char *out, size_t size, int low, int high) {
    if (!g_integer_lengths && random_range(0, 3) == 0) {
        snprintf(out, size, "%d.%dpx", random_range(low, high), random_range(1, 9));
    }
    else snprintf(out, size, "%dpx", random_range(low, high));
}

static void random_style(char *out, size_t size) {
    char colour[16], height[24], margin[24];
    random_colour(colour, sizeof(colour));
    random_length(height, sizeof(height), 8, 90);
    random_length(margin, sizeof(margin), 0, 14);
    int with_background = random_range(0, 2) != 0;
    int opacity_kind = random_range(0, 7);
    const char *opacity = opacity_kind == 0 ? "opacity:0.5;" : (opacity_kind == 1 ? "opacity:0;" : "");
    snprintf(out, size, "%s%s%s;height:%s;margin:%s %dpx;padding:%dpx;%s%s",
             with_background ? "background:" : "", with_background ? colour : "",
             with_background ? "" : "color:#222",
             height, margin, random_range(0, 40), random_range(0, 8),
             random_range(0, 3) == 0 ? "border:2px solid #345;" : "",
             random_range(0, 4) == 0 ? "border-radius:6px;" : "");
    (void)opacity;
    if (opacity[0]) {
        size_t length = strlen(out);
        snprintf(out + length, size - length, "%s", opacity);
    }
}

static void random_text(char *out, size_t size) {
    static const char *words[] = {"damage", "token", "scene", "goose", "hokka", "pixel", "frame",
                                  "Türkçe", "ağaç", "ğüşiöç", "render", "move", "scroll"};
    size_t length = 0;
    int count = random_range(1, 14);
    for (int index = 0; index < count && length + 16 < size; index++) {
        length += (size_t)snprintf(out + length, size - length, "%s%s", index ? " " : "",
                                   words[random_u32() % (sizeof(words) / sizeof(words[0]))]);
    }
}

// A random nested document; every element gets id "e<n>".
static char *make_random_document(size_t *out_length) {
    size_t capacity = 256 * 1024, length = 0;
    char *html = (char *)malloc(capacity);
    length += (size_t)snprintf(html + length, capacity - length,
                               g_integer_lengths
                               ? "<html><body style=\"margin:0;background:#ffffff;font-family:sans-serif;"
                                 "font-size:16px;line-height:20px\">"
                               : "<html><body style=\"margin:0;background:#ffffff;font-family:sans-serif\">");
    int depth = 0;
    g_element_count = random_range(30, FUZZ_MAX_ELEMENTS - 40);
    for (int index = 0; index < g_element_count; index++) {
        char style[256], text[160];
        random_style(style, sizeof(style));
        random_text(text, sizeof(text));
        length += (size_t)snprintf(html + length, capacity - length, "<div id=\"e%d\" style=\"%s\">%s",
                                   index, style, random_range(0, 2) ? text : "");
        int max_depth = g_integer_lengths ? 1 : 4;   // flatter pages: sibling moves dominate
        if (depth < max_depth && random_range(0, 2) == 0) { depth++; continue; }
        length += (size_t)snprintf(html + length, capacity - length, "</div>");
        while (depth > 0 && random_range(0, 2) == 0) {
            length += (size_t)snprintf(html + length, capacity - length, "</div>");
            depth--;
        }
    }
    while (depth-- > 0) length += (size_t)snprintf(html + length, capacity - length, "</div>");
    length += (size_t)snprintf(html + length, capacity - length, "</body></html>");
    *out_length = length;
    return html;
}

static uint64_t random_element(void) {
    char id[16];
    snprintf(id, sizeof(id), "e%d", random_range(0, g_element_count - 1));
    return element_by_id(id);
}

static float g_scroll_y;
static int g_inserted;

// Applies one random mutation; returns a short label for failure reports.
static const char *mutate_once(void) {
    char buffer[256];
    int kind = random_range(0, 10);
    if (g_integer_lengths && random_range(0, 1) == 0) kind = random_range(2, 5);   // restyle/insert/remove
    switch (kind) {
    case 0: case 1: {
        random_text(buffer, sizeof(buffer));
        set_text(random_element(), buffer);
        return "text";
    }
    case 2: case 3: {
        uint64_t element = random_element();
        random_style(buffer, sizeof(buffer));
        if (element) hokka_dom_set_attr(element, make_slice("style"), make_slice(buffer));
        return "style";
    }
    case 4: {
        if (g_element_count >= FUZZ_MAX_ELEMENTS) return "insert-skip";
        char style[256], text[160];
        random_style(style, sizeof(style));
        random_text(text, sizeof(text));
        uint64_t created = make_div(style, text);
        char id[16];
        snprintf(id, sizeof(id), "e%d", g_element_count++);
        if (created) hokka_dom_set_attr(created, make_slice("id"), make_slice(id));
        uint64_t reference = random_element();
        uint64_t parent = reference ? hokka_dom_node_info(reference, 1) : 0;
        if (created && reference && parent) hokka_dom_tree_op(0, parent, created, reference);
        else if (created) hokka_dom_append_child(element_by_id("e0"), created);
        g_inserted++;
        return "insert";
    }
    case 5: {
        uint64_t element = random_element();
        uint64_t parent = element ? hokka_dom_node_info(element, 1) : 0;
        if (element && parent) hokka_dom_tree_op(1, parent, element, 0);
        return "remove";
    }
    case 6: case 7: {
        int delta = random_range(-300, 300);
        g_scroll_y += (float)delta;
        if (random_range(0, 9) == 0) g_scroll_y += 0.5f;
        if (g_scroll_y < 0.0f) g_scroll_y = 0.0f;
        return "scroll";
    }
    case 8: {
        float x = (float)random_range(0, VIEW_WIDTH), y = g_scroll_y + (float)random_range(0, VIEW_HEIGHT);
        if (random_range(0, 3) == 0) hokka_selection_clear();
        else if (random_range(0, 1)) hokka_pointer_begin_select(x, y);
        else hokka_pointer_extend_select(x, y);
        return "selection";
    }
    default: {
        if (random_range(0, 2) == 0) hokka_paint_set_highlight(0.0f, 0.0f, 0.0f, 0.0f);
        else hokka_paint_set_highlight((float)random_range(0, 900), g_scroll_y + (float)random_range(0, 700),
                                       (float)random_range(4, 300), (float)random_range(4, 200));
        return "highlight";
    }
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    uint64_t seed = argc > 1 ? strtoull(argv[1], NULL, 10) : 1;
    int documents = argc > 2 ? atoi(argv[2]) : 20;
    int frames = argc > 3 ? atoi(argv[3]) : 150;
    const char *moves = getenv("DAMAGE_BENCH_ALLOW_MOVES");
    const char *integer_lengths = getenv("DAMAGE_FUZZ_INTEGER");
    g_integer_lengths = integer_lengths && integer_lengths[0] == '1';

    CpuSurface incremental = make_surface();
    CpuSurface reference = make_surface();
    static HokkaDamageTracker tracker;
    hokka_damage_tracker_init(&tracker);
#ifndef DAMAGE_BENCH_V1
    tracker.allow_moves = (moves && moves[0] == '1') ? 1 : 0;
#else
    (void)moves;
#endif
    const size_t frame_bytes = (size_t)VIEW_WIDTH * VIEW_HEIGHT * 4u;
    long total_frames = 0, mismatches = 0, partial_frames = 0, move_frames = 0, scroll_reuse_frames = 0;
    double coverage_sum = 0.0;

    for (int document = 0; document < documents; document++) {
        g_random_state = seed * 0x9E3779B97F4A7C15ull + (uint64_t)document * 0xD1B54A32D192ED03ull + 1;
        size_t length = 0;
        char *html = make_random_document(&length);
        g_scroll_y = 0.0f;
        g_inserted = 0;
        hokka_selection_clear();
        hokka_paint_set_highlight(0.0f, 0.0f, 0.0f, 0.0f);
        hokka_load_html(make_slice(html), (float)VIEW_WIDTH);
        hokka_recompute_and_layout((float)VIEW_WIDTH);
        hokka_damage_tracker_invalidate(&tracker);

        for (int frame = 0; frame < frames; frame++) {
            const char *labels[3] = {"", "", ""};
            int mutation_count = frame == 0 ? 0 : random_range(1, 3);
            for (int index = 0; index < mutation_count; index++) labels[index] = mutate_once();
            hokka_recompute_and_layout((float)VIEW_WIDTH);
            float max_scroll = hokka_content_height() - (float)VIEW_HEIGHT;
            if (g_scroll_y > max_scroll && max_scroll > 0.0f) g_scroll_y = floorf(max_scroll);
            if (max_scroll <= 0.0f) g_scroll_y = 0.0f;

            HokkaDamagePlan plan;
            hokka_damage_analyze_scene(&tracker, VIEW_WIDTH, VIEW_HEIGHT, 1.0f, 0.0f, g_scroll_y, 1, &plan);
            paint_incremental(&incremental, &plan, 0.0f, g_scroll_y);
            paint_full(&reference, 0.0f, g_scroll_y);
            total_frames++;
            if (!plan.is_full_repaint) { partial_frames++; coverage_sum += plan.coverage_ratio; }
            if (plan.can_reuse_scroll) scroll_reuse_frames++;
#ifndef DAMAGE_BENCH_V1
            if (plan.has_move) move_frames++;
#endif
            if (memcmp(incremental.bgra, reference.bgra, frame_bytes) != 0) {
                mismatches++;
                fprintf(stderr, "MISMATCH seed=%llu doc=%d frame=%d ops=[%s,%s,%s] scroll=%.1f full=%d "
                        "fallback=%d rects=%u\n", (unsigned long long)seed, document, frame,
                        labels[0], labels[1], labels[2], g_scroll_y, (int)plan.is_full_repaint,
                        (int)plan.fallback_reason, plan.region.count);
                paint_full(&incremental, 0.0f, g_scroll_y);   // resync so one bug reports once
            }
        }
        free(html);
    }
    printf("damage_fuzz seed=%llu documents=%d frames=%ld mismatches=%ld partial=%ld "
           "scroll_reuse=%ld moves=%ld mean_partial_q=%.4f\n",
           (unsigned long long)seed, documents, total_frames, mismatches, partial_frames,
           scroll_reuse_frames, move_frames, partial_frames ? coverage_sum / (double)partial_frames : 0.0);
    return mismatches == 0 ? 0 : 1;
}
