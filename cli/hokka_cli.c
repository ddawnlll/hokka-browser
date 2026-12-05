// ============================================================================
// cli/hokka_cli.c — Headless CLI driving Hokka's Goose core directly
// ============================================================================
//
// WHY
//   Provides a thin C driver for headless engine execution, DOM/Scene/Semantic
//   diagnostic dumps, deterministic PPM fixture rendering, and memory/timing
//   measurements using the exact same Goose core linked into Hokka.app.
//
// WHAT
//   CLI flags:
//     --dom <file>                       Print Indexed DOM tree
//     --scene <file> [--width N]         Print Scene IR JSON
//     --semantic <file>                  Print Semantic IR JSON
//     --render-ppm <file> <out.ppm> [--width N --height N]
//                                        Rasterize Scene IR to P6 PPM
//     --bench <file> [--width N]         Measure parse/layout/semantic & RSS
//
// WHERE
//   hokka CLI (this file) ──calls──▶ hokka_* exports (build/libhokka_core.a)
//
// INVARIANTS
//   - Calls goose_init() once on startup and goose_exit() before exit.
//   - Returns nonzero exit codes on bad flags, I/O errors, or empty loads.
//   - Never duplicates parsing, layout, or semantic logic outside Goose.
//
// MONOGRAPH   [M:Y8] [M:I8] [M:I9] [M:M1c] [M:0.5.2§10d]
// ============================================================================

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __APPLE__
#include <mach/mach.h>
#endif

#include "hokka_core.h"

#define SCENE_RECT 1
#define SCENE_TEXT 2

// Reads an entire file into a malloc'd buffer; returns NULL on failure.
static uint8_t *read_all_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[n] = 0;
    *out_len = n;
    return buf;
}

// Returns monotonic clock time in microseconds.
static double now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}

// Reads process resident memory (KiB) on Linux or physical footprint (KiB) on macOS.
static uint64_t current_mem_kib(void) {
#ifdef __linux__
    FILE *f = fopen("/proc/self/statm", "r");
    if (!f) return 0;
    unsigned long size = 0, rss = 0;
    int ok = fscanf(f, "%lu %lu", &size, &rss);
    fclose(f);
    return (ok == 2) ? (uint64_t)rss * 4ULL : 0;
#elif defined(__APPLE__)
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS) {
        return (uint64_t)(info.phys_footprint / 1024ULL);
    }
    return 0;
#else
    return 0;
#endif
}

// Compact 5x7 ASCII bitmap font (rows packed in 5 bits) for headless PPM rendering.
// Covers printable ASCII 32..126; non-ASCII renders as a clean box glyph.
static void glyph_5x7(uint8_t ch, uint8_t rows[7]) {
    memset(rows, 0, 7);
    if (ch <= 32) return;
    if (ch >= 'a' && ch <= 'z') ch = (uint8_t)(ch - 32);
    static const uint8_t map_az[26][7] = {
        {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // A
        {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // B
        {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // C
        {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, // D
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // E
        {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // F
        {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}, // G
        {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // H
        {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // I
        {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}, // J
        {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // K
        {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // L
        {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // M
        {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // N
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // O
        {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // P
        {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // Q
        {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // R
        {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // S
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // T
        {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // U
        {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // V
        {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, // W
        {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // X
        {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // Y
        {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // Z
    };
    static const uint8_t map_09[10][7] = {
        {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
        {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // 2
        {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}, // 3
        {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
        {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
        {0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E}, // 6
        {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 7
        {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
        {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
    };
    if (ch >= 'A' && ch <= 'Z') { memcpy(rows, map_az[ch - 'A'], 7); return; }
    if (ch >= '0' && ch <= '9') { memcpy(rows, map_09[ch - '0'], 7); return; }
    if (ch == '.') { rows[6] = 0x04; return; }
    if (ch == ',') { rows[5] = 0x04; rows[6] = 0x08; return; }
    if (ch == ':') { rows[2] = 0x04; rows[5] = 0x04; return; }
    if (ch == '-') { rows[3] = 0x1F; return; }
    if (ch == '/') { rows[1]=1; rows[2]=2; rows[3]=4; rows[4]=8; rows[5]=16; return; }
    // Fallback dot for punctuation/non-ASCII.
    rows[2] = 0x0E; rows[3] = 0x0E; rows[4] = 0x0E;
}

// Blends an ARGB color onto an RGB pixel buffer at (x, y).
static void put_px(uint8_t *rgb, int W, int H, int x, int y, uint32_t argb) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint32_t a = (argb >> 24) & 0xFF;
    if (a == 0) return;
    uint8_t r = (uint8_t)((argb >> 16) & 0xFF);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFF);
    uint8_t b = (uint8_t)(argb & 0xFF);
    size_t idx = ((size_t)y * (size_t)W + (size_t)x) * 3;
    if (a == 255) {
        rgb[idx] = r; rgb[idx + 1] = g; rgb[idx + 2] = b;
    } else {
        rgb[idx]     = (uint8_t)((r * a + rgb[idx]     * (255 - a)) / 255);
        rgb[idx + 1] = (uint8_t)((g * a + rgb[idx + 1] * (255 - a)) / 255);
        rgb[idx + 2] = (uint8_t)((b * a + rgb[idx + 2] * (255 - a)) / 255);
    }
}

// Renders current Goose Scene IR into a P6 PPM file for headless visual testing.
static int render_scene_ppm(const char *out_path, int W, int H) {
    uint8_t *rgb = (uint8_t *)malloc((size_t)W * (size_t)H * 3);
    if (!rgb) return 1;
    // Warm paper background.
    for (int i = 0; i < W * H; i++) {
        rgb[i * 3 + 0] = 250;
        rgb[i * 3 + 1] = 249;
        rgb[i * 3 + 2] = 245;
    }

    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == SCENE_RECT) {
            int x0 = (int)it.x_g, y0 = (int)it.y_g;
            int x1 = (int)(it.x_g + it.w_g), y1 = (int)(it.y_g + it.h_g);
            if (it.color_g != 0) {
                for (int y = y0; y < y1; y++)
                    for (int x = x0; x < x1; x++)
                        put_px(rgb, W, H, x, y, it.color_g);
            }
            if (it.border_width_g > 0.0f && it.border_color_g != 0) {
                int bw = (int)it.border_width_g;
                if (bw < 1) bw = 1;
                for (int y = y0; y < y1; y++) {
                    for (int x = x0; x < x1; x++) {
                        if (x < x0 + bw || x >= x1 - bw || y < y0 + bw || y >= y1 - bw) {
                            put_px(rgb, W, H, x, y, it.border_color_g);
                        }
                    }
                }
            }
        } else if (it.kind_g == SCENE_TEXT) {
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
            int scale = (it.font_size_g >= 22.0f) ? 2 : 1;
            int cx = (int)it.x_g;
            int cy = (int)it.y_g + 2;
            for (int64_t k = 0; k < tlen; k++) {
                uint8_t ch = txt[k];
                if ((ch & 0xC0) == 0x80) continue; // skip UTF-8 continuation bytes
                uint8_t rows[7];
                glyph_5x7(ch, rows);
                for (int r = 0; r < 7; r++) {
                    for (int c = 0; c < 5; c++) {
                        if (rows[r] & (1u << (4 - c))) {
                            for (int sy = 0; sy < scale; sy++)
                                for (int sx = 0; sx < scale; sx++)
                                    put_px(rgb, W, H, cx + c * scale + sx, cy + r * scale + sy, it.color_g);
                        }
                    }
                }
                cx += 6 * scale;
            }
        }
    }

    FILE *f = fopen(out_path, "wb");
    if (!f) { free(rgb); return 1; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(rgb, 1, (size_t)W * (size_t)H * 3, f);
    fclose(f);
    free(rgb);
    return 0;
}

static void print_usage(void) {
    fprintf(stderr,
        "Hokka v0.1.0 headless CLI (Goose core)\n"
        "Usage:\n"
        "  hokka --dom <file.html>\n"
        "  hokka --scene <file.html> [--width N]\n"
        "  hokka --semantic <file.html>\n"
        "  hokka --render-ppm <file.html> <out.ppm> [--width N --height N]\n"
        "  hokka --bench <file.html> [--width N]\n");
}

int main(int argc, char **argv) {
    if (argc < 3) {
        print_usage();
        return 2;
    }

    const char *mode = argv[1];
    const char *html_path = argv[2];
    const char *ppm_out = NULL;
    int width = 900;
    int height = 700;

    int argi = 3;
    if (strcmp(mode, "--render-ppm") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        ppm_out = argv[3];
        argi = 4;
    }
    while (argi < argc) {
        if (strcmp(argv[argi], "--width") == 0 && argi + 1 < argc) {
            width = atoi(argv[argi + 1]);
            argi += 2;
        } else if (strcmp(argv[argi], "--height") == 0 && argi + 1 < argc) {
            height = atoi(argv[argi + 1]);
            argi += 2;
        } else {
            fprintf(stderr, "error: unknown option: %s\n", argv[argi]);
            return 2;
        }
    }

    size_t html_len = 0;
    uint8_t *html = read_all_file(html_path, &html_len);
    if (!html) {
        fprintf(stderr, "error: cannot read file: %s\n", html_path);
        return 1;
    }

    uint64_t mem_cold = current_mem_kib();
    goose_init(argc, argv);

    sl_u8 src = { html, (int64_t)html_len };
    double t0 = now_us();
    uint32_t scene_n = hokka_load_html(src, (float)width);
    double t_load_us = now_us() - t0;

    int rc = 0;
    if (strcmp(mode, "--dom") == 0) {
        int64_t len = 0;
        const uint8_t *s = hokka_dom_dump(&len);
        fwrite(s, 1, (size_t)len, stdout);
    } else if (strcmp(mode, "--scene") == 0) {
        int64_t len = 0;
        const uint8_t *s = hokka_scene_json(&len);
        fwrite(s, 1, (size_t)len, stdout);
    } else if (strcmp(mode, "--semantic") == 0) {
        int64_t len = 0;
        const uint8_t *s = hokka_semantic_json(&len);
        fwrite(s, 1, (size_t)len, stdout);
    } else if (strcmp(mode, "--render-ppm") == 0) {
        rc = render_scene_ppm(ppm_out, width, height);
        if (rc == 0) {
            printf("rendered %s (%dx%d, %u scene items, content_h=%.1f)\n",
                   ppm_out, width, height, scene_n, (double)hokka_content_height());
        }
    } else if (strcmp(mode, "--bench") == 0) {
        double ts0 = now_us();
        uint32_t sem_n = hokka_semantic_count();
        double t_sem_us = now_us() - ts0;
        uint64_t mem_peak = current_mem_kib();
        uint32_t nodes = hokka_dom_node_count();
        uint32_t styles = hokka_style_count();
        uint32_t rules = hokka_css_rule_count();
        float ch = hokka_content_height();

        hokka_doc_reset();
        uint64_t mem_after = current_mem_kib();

        printf("{\n"
               "  \"file\": \"%s\",\n"
               "  \"bytes\": %zu,\n"
               "  \"dom_nodes\": %u,\n"
               "  \"shared_styles\": %u,\n"
               "  \"css_rules\": %u,\n"
               "  \"scene_items\": %u,\n"
               "  \"semantic_nodes\": %u,\n"
               "  \"content_height_px\": %.1f,\n"
               "  \"load_parse_style_layout_us\": %.1f,\n"
               "  \"semantic_build_us\": %.1f,\n"
               "  \"mem_cold_kib\": %llu,\n"
               "  \"mem_peak_kib\": %llu,\n"
               "  \"mem_after_reset_trim_kib\": %llu\n"
               "}\n",
               html_path, html_len, nodes, styles, rules, scene_n, sem_n,
               (double)ch, t_load_us, t_sem_us,
               (unsigned long long)mem_cold,
               (unsigned long long)mem_peak,
               (unsigned long long)mem_after);
    } else {
        fprintf(stderr, "error: unknown mode: %s\n", mode);
        rc = 2;
    }

    goose_exit();
    free(html);
    return rc;
}
