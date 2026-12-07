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
#include <unistd.h>

#ifdef __APPLE__
#include <mach/mach.h>
#include <sandbox.h>
#endif
#ifdef __linux__
#include <sys/prctl.h>
#include <sys/resource.h>
#endif

#ifdef HOKKA_USE_HARFBUZZ
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

#include "hokka_core.h"
#include "net_broker.h"
#include "scene_painter.h"
#include "devtools_core.h"
#include "../core/image.h"
#include "../core/shaper.h"
#ifdef HOKKA_WITH_V8
#include "hokka_v8.h"
#endif

#define SCENE_RECT  1
#define SCENE_TEXT  2
#define SCENE_IMAGE 3

// Returns monotonic clock time in microseconds.
static double now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}

// Returns process CPU time in microseconds.
static double cpu_now_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}

// Monotonic navigation-to-stable-render critical path trace (#63).
typedef struct {
    double dns_us;
    double connect_us;
    double tls_us;
    double ttfb_us;
    double html_fetch_us;
    double html_parse_us;
    double css_fetch_us;
    double css_compute_us;
    double layout_us;
    double img_fetch_us;
    double img_decode_us;
    double js_fetch_us;
    double raster_us;
} HokkaStageTrace;

static HokkaStageTrace g_trace;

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

// Blends an ARGB color onto an RGB pixel buffer at (x, y) within clip bounds.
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

// Blends an ARGB color only when (x, y) falls inside the item's optional clip rectangle.
static void put_px_clipped(uint8_t *rgb, int W, int H, int x, int y, uint32_t argb, const SceneItem_g *it) {
    if (it->clip_w_g >= 0.0f && it->clip_h_g >= 0.0f) {
        if ((float)x < it->clip_x_g || (float)x >= it->clip_x_g + it->clip_w_g ||
            (float)y < it->clip_y_g || (float)y >= it->clip_y_g + it->clip_h_g) {
            return;
        }
    }
    put_px(rgb, W, H, x, y, argb);
}

// Renders current Goose Scene IR into a P6 PPM file using FreeType (when available) or 5x7 fallback.
static int render_scene_ppm(const char *out_path, int W, int H) {
    uint8_t *rgb = (uint8_t *)malloc((size_t)W * (size_t)H * 3);
    if (!rgb) return 1;
    // Clear canvas to the CSS-propagated document canvas color (default opaque white).
    uint32_t cbg = hokka_canvas_bg_color();
    uint8_t cr = (uint8_t)((cbg >> 16) & 0xFF);
    uint8_t cg = (uint8_t)((cbg >> 8) & 0xFF);
    uint8_t cb = (uint8_t)(cbg & 0xFF);
    for (int i = 0; i < W * H; i++) {
        rgb[i * 3 + 0] = cr;
        rgb[i * 3 + 1] = cg;
        rgb[i * 3 + 2] = cb;
    }

    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if ((it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) ||
            (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f)) continue;
        if (it.kind_g == SCENE_RECT) {
            int x0 = (int)it.x_g, y0 = (int)it.y_g;
            int x1 = (int)(it.x_g + it.w_g), y1 = (int)(it.y_g + it.h_g);
            if (it.color_g != 0) {
                for (int y = y0; y < y1; y++)
                    for (int x = x0; x < x1; x++)
                        put_px_clipped(rgb, W, H, x, y, it.color_g, &it);
            }
            if (it.border_width_g > 0.0f && it.border_color_g != 0) {
                int bw = (int)it.border_width_g;
                if (bw < 1) bw = 1;
                for (int y = y0; y < y1; y++) {
                    for (int x = x0; x < x1; x++) {
                        if (x < x0 + bw || x >= x1 - bw || y < y0 + bw || y >= y1 - bw) {
                            put_px_clipped(rgb, W, H, x, y, it.border_color_g, &it);
                        }
                    }
                }
            }
        } else if (it.kind_g == SCENE_TEXT) {
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
#ifdef HOKKA_USE_HARFBUZZ
            int64_t fflen = 0;
            const uint8_t *ff = hokka_scene_font_family(i, &fflen);
            hokka_paint_text_rgb(rgb, W, H, (int)it.x_g, (int)it.y_g,
                                 (int)it.clip_x_g, (int)it.clip_y_g,
                                 (int)it.clip_w_g, (int)it.clip_h_g,
                                 it.color_g, txt, tlen, it.font_size_g,
                                 it.font_weight_g, it.is_monospace_g, it.is_italic_g,
                                 ff, fflen);
            if (it.text_deco_g == 1 || it.text_deco_g == 2) {
                int ly = (it.text_deco_g == 1) ? ((int)(it.y_g + it.font_size_g * 0.95f) + 1) : ((int)(it.y_g + it.font_size_g * 0.55f));
                int x0 = (int)it.x_g, x1 = (int)(it.x_g + it.w_g);
                for (int x = x0; x < x1; x++) put_px_clipped(rgb, W, H, x, ly, it.color_g, &it);
            }
            continue;
#endif
            int scale = (it.font_size_g >= 22.0f) ? 2 : 1;
            int cx = (int)it.x_g;
            int cy = (int)it.y_g + 2;
            for (int64_t k = 0; k < tlen; k++) {
                uint8_t ch = txt[k];
                if ((ch & 0xC0) == 0x80) continue;
                uint8_t rows[7];
                glyph_5x7(ch, rows);
                for (int r = 0; r < 7; r++) {
                    for (int c = 0; c < 5; c++) {
                        if (rows[r] & (1u << (4 - c))) {
                            for (int sy = 0; sy < scale; sy++)
                                for (int sx = 0; sx < scale; sx++)
                                    put_px_clipped(rgb, W, H, cx + c * scale + sx, cy + r * scale + sy, it.color_g, &it);
                        }
                    }
                }
                cx += 6 * scale;
            }
            if (it.text_deco_g == 1 || it.text_deco_g == 2) {
                int ly = (it.text_deco_g == 1) ? ((int)(it.y_g + it.font_size_g * 0.95f) + 1) : ((int)(it.y_g + it.font_size_g * 0.55f));
                int x0 = (int)it.x_g, x1 = (int)(it.x_g + it.w_g);
                for (int x = x0; x < x1; x++) put_px_clipped(rgb, W, H, x, ly, it.color_g, &it);
            }
        } else if (it.kind_g == SCENE_IMAGE && it.img_id_g > 0) {
            uint32_t iw = 0, ih = 0;
            const uint8_t *rgba = hokka_image_pixels(it.img_id_g, &iw, &ih);
            if (rgba && iw > 0 && ih > 0 && it.w_g > 0.0f && it.h_g > 0.0f) {
                int dx0 = (int)it.x_g, dy0 = (int)it.y_g;
                int dw = (int)it.w_g, dh = (int)it.h_g;
                // Optional source rect (sprite cell): sample only that sub-rect.
                int sx0 = 0, sy0 = 0;
                int sw = iw, sh = ih;
                if (it.src_w_g > 0.5f && it.src_h_g > 0.5f) {
                    sx0 = (int)it.src_x_g; sy0 = (int)it.src_y_g;
                    sw = (int)it.src_w_g; sh = (int)it.src_h_g;
                    if (sx0 < 0) sx0 = 0; if (sy0 < 0) sy0 = 0;
                    if (sx0 + sw > (int)iw) sw = (int)iw - sx0;
                    if (sy0 + sh > (int)ih) sh = (int)ih - sy0;
                }
                for (int dy = 0; dy < dh; dy++) {
                    uint32_t sy = (uint32_t)(sy0 + (uint64_t)dy * sh / (uint64_t)dh);
                    if (sy >= (uint32_t)(sy0 + sh)) sy = (uint32_t)(sy0 + sh - 1);
                    for (int dx = 0; dx < dw; dx++) {
                        uint32_t sx = (uint32_t)(sx0 + (uint64_t)dx * sw / (uint64_t)dw);
                        if (sx >= (uint32_t)(sx0 + sw)) sx = (uint32_t)(sx0 + sw - 1);
                        const uint8_t *p = rgba + ((size_t)sy * iw + sx) * 4;
                        uint32_t argb = ((uint32_t)p[3] << 24) | ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
                        put_px_clipped(rgb, W, H, dx0 + dx, dy0 + dy, argb, &it);
                    }
                }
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
        "Hokka headless CLI (Goose core + libcurl network broker)\n"
        "Usage:\n"
        "  hokka --dom <file-or-url> [--public-net]\n"
        "  hokka --scene <file-or-url> [--width N] [--public-net]\n"
        "  hokka --semantic <file-or-url> [--public-net]\n"
        "  hokka --render-ppm <file-or-url> <out.ppm> [--width N --height N]\n"
        "  hokka --hit-test <file-or-url> <x> <y> [--width N]\n"
        "  hokka --resolve <base-url> <rel-url>\n"
        "  hokka --bench <file-or-url> [--width N]\n"
        "  hokka --bench-full <file-or-url> [--width N --height N --runs N --js]\n"
        "  hokka inspect <sayfa|konsol|kod|ag|ağ|zaman|bellek|depo|sahne|denetim> <file-or-url>\n"
        "                [--seç <id>] [--düzey <lvl>] [--width N] [--js] [--json] [--public-net]\n");
}

#ifdef HOKKA_WITH_V8
static HokkaNetPolicy g_v8_net_policy = HOKKA_NET_LOCAL_ONLY;

// Bridges V8 ES module / fetch() requests to the central libcurl net_broker [M:M2] [M:M3].
static void cli_v8_fetch(const char *method, const char *url,
                         const char *req_headers, const uint8_t *body, size_t body_len,
                         int32_t redirect_mode, HokkaV8FetchResp *out) {
    memset(out, 0, sizeof(*out));
    HokkaFetchRequest req;
    memset(&req, 0, sizeof(req));
    req.url = url;
    req.method = (method && method[0]) ? method : "GET";
    req.req_headers = req_headers;
    req.body = body;
    req.body_len = body_len;
    req.policy = g_v8_net_policy;
    req.redirect = (redirect_mode == 1) ? HOKKA_REDIR_MANUAL
                 : (redirect_mode == 2) ? HOKKA_REDIR_ERROR
                 : HOKKA_REDIR_FOLLOW;
    HokkaFetchResult r = hokka_net_fetch_ex(&req);
    out->ok = r.ok ? 1 : 0;
    out->status_code = (int32_t)r.status_code;
    out->body = r.data;
    out->body_len = r.len;
    out->final_url = r.final_url;
    out->content_type = r.content_type;
    out->resp_headers = r.resp_headers;
    memcpy(out->error, r.error, sizeof(out->error));
}

static void cli_v8_fetch_free(HokkaV8FetchResp *resp) {
    if (!resp) return;
    free(resp->body);
    free(resp->final_url);
    free(resp->content_type);
    free(resp->resp_headers);
    memset(resp, 0, sizeof(*resp));
}
#endif

// Loads a local path or URL through the network broker, then fetches any
// external <link rel="stylesheet"> and <script src> resources via hokka_url_resolve [M:M2].
static int load_target_with_resources(const char *target, float width, HokkaNetPolicy policy,
                                      int fetch_scripts, HokkaDevTools *dt,
                                      char *out_base_url, size_t base_cap,
                                      size_t *out_bytes, double *out_load_us, uint32_t *out_scene_n) {
    char url_buf[4096];
    const char *fetch_url = target;
    if (strncmp(target, "http://", 7) != 0 &&
        strncmp(target, "https://", 8) != 0 &&
        strncmp(target, "file://", 7) != 0 &&
        strstr(target, ":") == NULL) {
        char *resolved = realpath(target, NULL);
        if (resolved) {
            snprintf(url_buf, sizeof(url_buf), "file://%.4000s", resolved);
            free(resolved);
        } else {
            snprintf(url_buf, sizeof(url_buf), "file://%.4000s", target);
        }
        fetch_url = url_buf;
    }

    memset(&g_trace, 0, sizeof(g_trace));
    double tf0 = now_us();
    HokkaFetchResult doc = hokka_net_fetch(fetch_url, policy, NULL);
    g_trace.html_fetch_us = now_us() - tf0;
    g_trace.dns_us = doc.namelookup_us;
    g_trace.connect_us = doc.connect_us;
    g_trace.tls_us = doc.appconnect_us;
    g_trace.ttfb_us = doc.starttransfer_us;
    if (!doc.ok) {
        fprintf(stderr, "error: fetch failed for %s: %s\n", target, doc.error);
        hokka_net_free(&doc);
        return 1;
    }

    char base_url[4096];
    if (doc.final_url && strncmp(doc.final_url, "http", 4) == 0) {
        snprintf(base_url, sizeof(base_url), "%s", doc.final_url);
    } else if (doc.final_url && doc.final_url[0] == '/') {
        snprintf(base_url, sizeof(base_url), "file://%s", doc.final_url);
    } else {
        snprintf(base_url, sizeof(base_url), "%s", fetch_url);
    }
    if (out_base_url && base_cap > 0) {
        snprintf(out_base_url, base_cap, "%s", base_url);
    }

    sl_u8 src = { doc.data, (int64_t)doc.len };
    double t0 = now_us();
    hokka_image_clear_all();
    if (doc.content_type && doc.content_type[0]) {
        sl_u8 ct = { (uint8_t *)doc.content_type, (int64_t)strlen(doc.content_type) };
        hokka_set_doc_charset(ct);
    }
    uint32_t scene_n = hokka_load_html(src, width);

    // Fetch and apply external <link rel="stylesheet"> resources.
    uint32_t css_n = hokka_ext_css_count();
    for (uint32_t i = 0; i < css_n; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        sl_u8 b_sl = { (uint8_t *)base_url, (int64_t)strlen(base_url) };
        sl_u8 r_sl = { (uint8_t *)href, hlen };
        int64_t rlen = 0;
        const uint8_t *res_u = hokka_url_resolve(b_sl, r_sl, &rlen);
        if (!res_u || rlen <= 0 || rlen >= 4095) continue;
        char css_url[4096];
        memcpy(css_url, res_u, (size_t)rlen);
        css_url[rlen] = 0;
        double tcf0 = now_us();
        HokkaFetchResult css = hokka_net_fetch(css_url, policy, NULL);
        g_trace.css_fetch_us += now_us() - tcf0;
        if (css.ok && css.len > 0) {
            sl_u8 csl = { css.data, (int64_t)css.len };
            scene_n = hokka_append_css(csl, width);
        }
        hokka_net_free(&css);
    }

    // Fetch and decode <img> resources via core/image.c (bounded table + budget) [M:M1c].
    uint32_t img_n = hokka_image_count();
    int loaded_any_img = 0;
    for (uint32_t i = 0; i < img_n; i++) {
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        sl_u8 b_sl = { (uint8_t *)base_url, (int64_t)strlen(base_url) };
        sl_u8 r_sl = { (uint8_t *)isrc, ilen };
        int64_t rlen = 0;
        const uint8_t *res_u = hokka_url_resolve(b_sl, r_sl, &rlen);
        if (!res_u || rlen <= 0 || rlen >= 4095) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        char img_url[4096];
        memcpy(img_url, res_u, (size_t)rlen);
        img_url[rlen] = 0;
        double tif0 = now_us();
        HokkaFetchResult im = hokka_net_fetch(img_url, policy, NULL);
        g_trace.img_fetch_us += now_us() - tif0;
        if (im.ok && im.len > 0) {
            uint32_t nw = 0, nh = 0;
            double tid0 = now_us();
            uint32_t iid = hokka_image_decode_bytes(im.data, im.len, &nw, &nh);
            g_trace.img_decode_us += now_us() - tid0;
            if (iid > 0) {
                hokka_image_set_meta(i, iid, nw, nh, 0);
                loaded_any_img = 1;
            } else {
                hokka_image_set_meta(i, 0, 0, 0, 1);
            }
        } else {
            hokka_image_set_meta(i, 0, 0, 0, 1);
        }
        hokka_net_free(&im);
    }
    if (loaded_any_img) {
        scene_n = hokka_layout(width);
    }

    // Fetch external <script src="..."> resources in document order when JS is enabled [M:M3].
    if (fetch_scripts) {
        uint32_t sc_n = hokka_script_count();
        for (uint32_t i = 0; i < sc_n; i++) {
            int64_t slen = 0;
            const uint8_t *ssrc = hokka_script_src(i, &slen);
            if (!ssrc || slen <= 0) continue;
            sl_u8 b_sl = { (uint8_t *)base_url, (int64_t)strlen(base_url) };
            sl_u8 r_sl = { (uint8_t *)ssrc, slen };
            int64_t rlen = 0;
            const uint8_t *res_u = hokka_url_resolve(b_sl, r_sl, &rlen);
            if (!res_u || rlen <= 0 || rlen >= 4095) continue;
            char js_url[4096];
            memcpy(js_url, res_u, (size_t)rlen);
            js_url[rlen] = 0;
            double tjf0 = now_us();
            HokkaFetchResult js = hokka_net_fetch(js_url, policy, NULL);
            g_trace.js_fetch_us += now_us() - tjf0;
            if (js.ok && js.len > 0) {
                sl_u8 jsl = { js.data, (int64_t)js.len };
                hokka_script_set_code(i, jsl);
            }
            hokka_net_free(&js);
        }
    }
    StageTimings_g st = hokka_stage_timings();
    g_trace.html_parse_us = st.html_parse_us_g;
    g_trace.css_compute_us = st.css_compute_us_g;
    g_trace.layout_us = st.layout_us_g;
    double t_load_us = now_us() - t0;

    if (out_bytes) *out_bytes = doc.len;
    if (out_load_us) *out_load_us = t_load_us;
    if (out_scene_n) *out_scene_n = scene_n;
    if (dt) {
        hokka_devtools_set_document_source(dt, NULL, base_url,
                                           (const char *)doc.data, (size_t)doc.len);
    }
    hokka_net_free(&doc);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--sandbox-probe") == 0) {
        // Minimal OS-sandboxed content-worker experiment [M:0.5.2§12.1] (#19).
        // Applies OS-level deny-default sandbox before touching untrusted content.
        // shortcut: experimental Seatbelt/prctl probe only; full IPC broker + site isolation stays open in #19.
        int sandbox_applied = 0;
#ifdef __APPLE__
        const char *profile =
            "(version 1)"
            "(deny default)"
            "(allow process-info-pidinfo (target self))"
            "(allow sysctl-read)"
            "(allow mach-lookup (global-name \"com.apple.system.logger\"))"
            "(allow file-read-data (subpath \"/usr/lib\") (subpath \"/System/Library\"))";
        char *errbuf = NULL;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        if (sandbox_init(profile, 0, &errbuf) == 0) {
            sandbox_applied = 1;
        } else if (errbuf) {
            sandbox_free_error(errbuf);
        }
#pragma clang diagnostic pop
#elif defined(__linux__)
        if (prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0) {
            struct rlimit rl = {0, 0};
            setrlimit(RLIMIT_FSIZE, &rl);
            sandbox_applied = 1;
        }
#endif
        int blocked_read_passwd = (fopen("/etc/passwd", "r") == NULL);
        int blocked_write_tmp   = (fopen("/tmp/hokka_sandbox_escape_test", "w") == NULL);
        printf("{\"sandbox_applied\":%s,\"blocked_read_passwd\":%s,\"blocked_write_tmp\":%s}\n",
               sandbox_applied ? "true" : "false",
               blocked_read_passwd ? "true" : "false",
               blocked_write_tmp ? "true" : "false");
        return sandbox_applied ? 0 : 1;
    }

    if (argc < 3) {
        print_usage();
        return 2;
    }

    const char *mode = argv[1];
    if (strcmp(mode, "inspect") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        const char *pstr = argv[2];
        HokkaDevToolsPanel panel = HOKKA_DT_PANEL_SAYFA;
        if (strcmp(pstr, "sayfa") == 0) panel = HOKKA_DT_PANEL_SAYFA;
        else if (strcmp(pstr, "konsol") == 0) panel = HOKKA_DT_PANEL_KONSOL;
        else if (strcmp(pstr, "kod") == 0) panel = HOKKA_DT_PANEL_KOD;
        else if (strcmp(pstr, "ag") == 0 || strcmp(pstr, "a\xc4\x9f") == 0) panel = HOKKA_DT_PANEL_AG;
        else if (strcmp(pstr, "zaman") == 0) panel = HOKKA_DT_PANEL_ZAMAN;
        else if (strcmp(pstr, "bellek") == 0) panel = HOKKA_DT_PANEL_BELLEK;
        else if (strcmp(pstr, "depo") == 0) panel = HOKKA_DT_PANEL_DEPO;
        else if (strcmp(pstr, "sahne") == 0) panel = HOKKA_DT_PANEL_SAHNE;
        else if (strcmp(pstr, "denetim") == 0) panel = HOKKA_DT_PANEL_DENETIM;
        else {
            fprintf(stderr, "error: unknown inspect panel: %s\n", pstr);
            return 2;
        }

        const char *target = argv[3];
        const char *sel_id = NULL;
        const char *level_str = NULL;
        int width = 1020;
        int enable_js = 0;
        int emit_json = 0;
        HokkaNetPolicy policy = HOKKA_NET_LOCAL_ONLY;
        for (int i = 4; i < argc; i++) {
            if ((strcmp(argv[i], "--se\xc3\xa7") == 0 || strcmp(argv[i], "--sec") == 0) && i + 1 < argc) {
                sel_id = argv[++i];
            } else if ((strcmp(argv[i], "--d\xc3\xbczey") == 0 || strcmp(argv[i], "--duzey") == 0) && i + 1 < argc) {
                level_str = argv[++i];
            } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
                width = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--js") == 0) {
                enable_js = 1;
            } else if (strcmp(argv[i], "--json") == 0) {
                emit_json = 1;
            } else if (strcmp(argv[i], "--public-net") == 0) {
                policy = HOKKA_NET_PUBLIC;
            } else {
                fprintf(stderr, "error: unknown inspect option: %s\n", argv[i]);
                return 2;
            }
        }

        goose_init(argc, argv);
        HokkaDevTools *dt = hokka_devtools_create();
        if (!dt) { goose_exit(); return 1; }
        hokka_net_set_observer(hokka_devtools_record_net_event, dt);

        char base_url[4096] = {0};
        size_t html_len = 0;
        double t_load_us = 0.0;
        uint32_t scene_n = 0;
        double tw0 = now_us();
        int lrc = load_target_with_resources(target, (float)width, policy, enable_js, dt,
                                             base_url, sizeof(base_url), &html_len, &t_load_us, &scene_n);
        if (lrc != 0) {
            hokka_net_set_observer(NULL, NULL);
            hokka_devtools_destroy(dt);
            goose_exit();
            return 1;
        }

        if (enable_js) {
#ifdef HOKKA_WITH_V8
            g_v8_net_policy = policy;
            hokka_v8_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
            hokka_v8_set_document_url(base_url, strlen(base_url));
            char jerr[256] = {0};
            if (hokka_v8_run_document_scripts((float)width, 500, jerr, sizeof(jerr)) != 0 && jerr[0]) {
                hokka_devtools_add_log(dt, HOKKA_DT_LOG_ERROR, jerr, base_url, 0, NULL);
            }
#ifdef HOKKA_V8_HAS_DEVTOOLS
            // Ingest live V8 console, heap stats, and storage snapshots added in host/hokka_v8.h:
            //   hokka_v8_console_json, hokka_v8_heap_stats, hokka_v8_storage_json.
            {
                char v8buf[65536];
                size_t cn = hokka_v8_console_json(v8buf, sizeof(v8buf));
                if (cn > 0) hokka_devtools_ingest_v8_console_json(dt, v8buf, cn);
                HokkaV8HeapStats hs;
                if (hokka_v8_heap_stats(&hs) == 0) {
                    hokka_devtools_ingest_v8_heap_stats(dt, hs.total_heap_bytes, hs.used_heap_bytes,
                                                        hs.heap_limit_bytes, hs.external_memory_bytes,
                                                        hs.malloced_bytes, hs.peak_malloced_bytes);
                }
                size_t sn = hokka_v8_storage_json(v8buf, sizeof(v8buf));
                if (sn > 0) hokka_devtools_ingest_v8_storage_json(dt, v8buf, sn);
            }
#endif
#endif
        }

        HokkaDtFrameSample fs;
        memset(&fs, 0, sizeof(fs));
        fs.frame_id = 1;
        fs.layout_ms = (float)(g_trace.layout_us / 1000.0);
        fs.scene_ms = (float)(g_trace.css_compute_us / 1000.0);
        double fp0 = now_us();
        hokka_paint_visible_scene_ex(NULL, (float)width, 800.0f, 0.0f, &fs.plan_stats);
        fs.frame_plan_ms = (float)((now_us() - fp0) / 1000.0);
        fs.total_ms = (float)((now_us() - tw0) / 1000.0);
        hokka_devtools_record_frame(dt, &fs);

        hokka_devtools_refresh_from_core(dt, base_url, 1, current_mem_kib() * 1024ULL);
        if (level_str) {
            if (strcmp(level_str, "hata") == 0) { dt->console_filter = 1; dt->issue_filter = 1; }
            else if (strcmp(level_str, "uyar\xc4\xb1") == 0 || strcmp(level_str, "uyari") == 0) dt->console_filter = 2;
            else if (strcmp(level_str, "bilgi") == 0) dt->console_filter = 3;
            else if (strcmp(level_str, "bellek") == 0) dt->issue_filter = 2;
            else if (strcmp(level_str, "eri\xc5\x9fim") == 0 || strcmp(level_str, "erisim") == 0) dt->issue_filter = 3;
        }
        if (sel_id && sel_id[0]) {
            (void)hokka_devtools_select_ref(dt, sel_id);
        }

        char *out_buf = (char *)malloc(131072);
        if (out_buf) {
            size_t out_n = emit_json
                ? hokka_devtools_format_panel_json(dt, panel, out_buf, 131072)
                : hokka_devtools_format_panel_text(dt, panel, out_buf, 131072);
            fwrite(out_buf, 1, out_n, stdout);
            free(out_buf);
        }

        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        goose_exit();
        return 0;
    }
    if (strcmp(mode, "--resolve") == 0) {
        if (argc < 4) { print_usage(); return 2; }
#ifdef HOKKA_WITH_V8
        char out[8192];
        size_t out_len = 0;
        if (hokka_whatwg_url_resolve(argv[2], strlen(argv[2]), argv[3], strlen(argv[3]),
                                     out, sizeof(out), &out_len) == 0) {
            fwrite(out, 1, out_len, stdout);
            fputc('\n', stdout);
            return 0;
        }
        return 1;
#else
        goose_init(argc, argv);
        sl_u8 b = { (uint8_t *)argv[2], (int64_t)strlen(argv[2]) };
        sl_u8 r = { (uint8_t *)argv[3], (int64_t)strlen(argv[3]) };
        int64_t len = 0;
        const uint8_t *out = hokka_url_resolve(b, r, &len);
        fwrite(out, 1, (size_t)len, stdout);
        fputc('\n', stdout);
        goose_exit();
        return 0;
#endif
    }

    const char *html_path = argv[2];
    const char *ppm_out = NULL;
    float hit_x = 0.0f, hit_y = 0.0f;
    int width = 900;
    int height = 700;
    int enable_js = 0;
    HokkaNetPolicy policy = HOKKA_NET_LOCAL_ONLY;

    int argi = 3;
    int lifecycle_tabs = 0;
    int bench_runs = 20;
    if (strcmp(mode, "--render-ppm") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        ppm_out = argv[3];
        argi = 4;
    } else if (strcmp(mode, "--hit-test") == 0) {
        if (argc < 5) { print_usage(); return 2; }
        hit_x = (float)atof(argv[3]);
        hit_y = (float)atof(argv[4]);
        argi = 5;
    } else if (strcmp(mode, "--lifecycle-bench") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        lifecycle_tabs = atoi(argv[3]);
        if (lifecycle_tabs < 1) lifecycle_tabs = 1;
        if (lifecycle_tabs > 500) lifecycle_tabs = 500;
        argi = 4;
    }
    while (argi < argc) {
        if (strcmp(argv[argi], "--width") == 0 && argi + 1 < argc) {
            width = atoi(argv[argi + 1]);
            argi += 2;
        } else if (strcmp(argv[argi], "--height") == 0 && argi + 1 < argc) {
            height = atoi(argv[argi + 1]);
            argi += 2;
        } else if (strcmp(argv[argi], "--runs") == 0 && argi + 1 < argc) {
            bench_runs = atoi(argv[argi + 1]);
            if (bench_runs < 1) bench_runs = 1;
            if (bench_runs > 200) bench_runs = 200;
            argi += 2;
        } else if (strcmp(argv[argi], "--public-net") == 0) {
            policy = HOKKA_NET_PUBLIC;
            argi += 1;
        } else if (strcmp(argv[argi], "--js") == 0) {
            enable_js = 1;
            argi += 1;
        } else {
            fprintf(stderr, "error: unknown option: %s\n", argv[argi]);
            return 2;
        }
    }

    int is_wpt = (strcmp(mode, "--wpt") == 0);
    if (is_wpt) enable_js = 1;

    uint64_t mem_cold = current_mem_kib();
    goose_init(argc, argv);

    if (strcmp(mode, "--bench-full") == 0) {
        double *frts = (double *)calloc((size_t)bench_runs, sizeof(double));
        double *cpus = (double *)calloc((size_t)bench_runs, sizeof(double));
        uint64_t mem_peak_max = mem_cold;
        uint32_t last_nodes = 0, last_styles = 0, last_rules = 0, last_scene = 0;
        double last_ch = 0.0;
        printf("{\n  \"file\": \"%s\",\n  \"runs\": %d,\n  \"viewport\": [%d, %d],\n  \"js_enabled\": %s,\n  \"observations\": [\n",
               html_path, bench_runs, width, height, enable_js ? "true" : "false");
        for (int r = 0; r < bench_runs; r++) {
            hokka_doc_reset();
            double w0 = now_us();
            double c0 = cpu_now_us();
            char b_url[4096] = {0};
            size_t b_len = 0;
            double l_us = 0.0;
            uint32_t s_n = 0;
            if (load_target_with_resources(html_path, (float)width, policy, enable_js, NULL,
                                           b_url, sizeof(b_url), &b_len, &l_us, &s_n) != 0) {
                free(frts); free(cpus); goose_exit(); return 1;
            }
            double js_exec_us = 0.0;
#ifdef HOKKA_WITH_V8
            if (enable_js) {
                double tj0 = now_us();
                g_v8_net_policy = policy;
                hokka_v8_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
                hokka_v8_set_document_url(b_url, strlen(b_url));
                char jerr[256] = {0};
                if (hokka_v8_run_document_scripts((float)width, 500, jerr, sizeof(jerr)) != 0) {
                    free(frts); free(cpus); goose_exit(); return 3;
                }
                s_n = hokka_scene_count();
                js_exec_us = now_us() - tj0;
            }
#endif
            double tr0 = now_us();
            render_scene_ppm("/dev/null", width, height);
            double raster_us = now_us() - tr0;
            double frt_us = now_us() - w0;
            double cpu_us = cpu_now_us() - c0;
            frts[r] = frt_us;
            cpus[r] = cpu_us;
            uint64_t mp = current_mem_kib();
            if (mp > mem_peak_max) mem_peak_max = mp;
            last_nodes = hokka_dom_node_count();
            last_styles = hokka_style_count();
            last_rules = hokka_css_rule_count();
            last_scene = s_n;
            last_ch = (double)hokka_content_height();
            printf("    {\"run\": %d, \"frt_us\": %.1f, \"cpu_us\": %.1f, \"dns_us\": %.1f, \"connect_us\": %.1f, "
                   "\"tls_us\": %.1f, \"ttfb_us\": %.1f, \"html_fetch_us\": %.1f, \"html_parse_us\": %.1f, "
                   "\"css_fetch_us\": %.1f, \"css_compute_us\": %.1f, \"layout_us\": %.1f, \"img_fetch_us\": %.1f, "
                   "\"img_decode_us\": %.1f, \"js_fetch_us\": %.1f, \"js_exec_us\": %.1f, \"raster_us\": %.1f, \"rss_kib\": %llu}%s\n",
                   r, frt_us, cpu_us, g_trace.dns_us, g_trace.connect_us, g_trace.tls_us, g_trace.ttfb_us,
                   g_trace.html_fetch_us, g_trace.html_parse_us, g_trace.css_fetch_us, g_trace.css_compute_us,
                   g_trace.layout_us, g_trace.img_fetch_us, g_trace.img_decode_us, g_trace.js_fetch_us,
                   js_exec_us, raster_us, (unsigned long long)mp, (r + 1 < bench_runs) ? "," : "");
        }
        // Sort a copy for p50 / p95
        for (int i = 0; i < bench_runs; i++) {
            for (int j = i + 1; j < bench_runs; j++) {
                if (frts[j] < frts[i]) { double t = frts[i]; frts[i] = frts[j]; frts[j] = t; }
            }
        }
        double p50_us = frts[bench_runs / 2];
        int p95_idx = (int)((bench_runs * 95) / 100);
        if (p95_idx >= bench_runs) p95_idx = bench_runs - 1;
        double p95_us = frts[p95_idx];
        hokka_doc_reset();
        uint64_t mem_settled = current_mem_kib();
        printf("  ],\n  \"summary\": {\n"
               "    \"dom_nodes\": %u, \"shared_styles\": %u, \"css_rules\": %u, \"scene_items\": %u, \"content_height_px\": %.1f,\n"
               "    \"frt_p50_ms\": %.3f, \"frt_p95_ms\": %.3f,\n"
               "    \"mem_cold_kib\": %llu, \"mem_peak_kib\": %llu, \"mem_settled_kib\": %llu\n  }\n}\n",
               last_nodes, last_styles, last_rules, last_scene, last_ch,
               p50_us / 1000.0, p95_us / 1000.0,
               (unsigned long long)mem_cold, (unsigned long long)mem_peak_max, (unsigned long long)mem_settled);
        free(frts);
        free(cpus);
        goose_exit();
        return 0;
    }

    char base_url[4096] = {0};
    size_t html_len = 0;
    double t_load_us = 0.0;
    uint32_t scene_n = 0;
    if (load_target_with_resources(html_path, (float)width, policy, enable_js, NULL,
                                   base_url, sizeof(base_url), &html_len, &t_load_us, &scene_n) != 0) {
        goose_exit();
        return 1;
    }

    if (is_wpt) {
#ifdef HOKKA_WITH_V8
        g_v8_net_policy = policy;
        hokka_v8_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
        hokka_v8_set_document_url(base_url, strlen(base_url));
        char js_err[1024] = {0};
        int jrc = hokka_v8_run_document_scripts((float)width, 8000, js_err, sizeof(js_err));
        size_t rcap = 1024 * 1024;
        char *rbuf = (char *)malloc(rcap);
        size_t rlen = rbuf ? hokka_v8_take_wpt_report(rbuf, rcap) : 0;
        if (rlen > 0) {
            fwrite(rbuf, 1, rlen, stdout);
            fputc('\n', stdout);
        } else {
            // Emit structured JSON error so the runner never swallows a harness failure.
            printf("{\"harness_status\":\"%s\",\"exit_code\":%d,\"error\":\"",
                   (jrc == 2) ? "TIMEOUT" : "ERROR", jrc);
            for (const char *p = js_err; *p; p++) {
                if (*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
                else if (*p == '\n') { fputs("\\n", stdout); }
                else if (*p == '\r') { fputs("\\r", stdout); }
                else if ((unsigned char)*p >= 32) { putchar(*p); }
            }
            printf("\",\"tests\":[]}\n");
        }
        free(rbuf);
        goose_exit();
        return 0;
#else
        fprintf(stderr, "error: this build was compiled without V8 support\n");
        goose_exit();
        return 2;
#endif
    }

    if (enable_js) {
#ifdef HOKKA_WITH_V8
        g_v8_net_policy = policy;
        hokka_v8_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
        hokka_v8_set_document_url(base_url, strlen(base_url));
        char js_err[256] = {0};
        int jrc = hokka_v8_run_document_scripts((float)width, 500, js_err, sizeof(js_err));
        if (jrc != 0) {
            fprintf(stderr, "error: V8 script execution failed (code %d): %s\n", jrc, js_err);
            goose_exit();
            return 3;
        }
        scene_n = hokka_scene_count();
#else
        fprintf(stderr, "error: this build was compiled without V8 support\n");
        goose_exit();
        return 2;
#endif
    }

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
    } else if (strcmp(mode, "--hit-test") == 0) {
        int64_t len = 0;
        const uint8_t *s = hokka_hit_test_href(hit_x, hit_y, &len);
        fwrite(s, 1, (size_t)len, stdout);
        fputc('\n', stdout);
    } else if (strcmp(mode, "--render-ppm") == 0) {
        rc = render_scene_ppm(ppm_out, width, height);
        if (rc == 0) {
            printf("rendered %s (%dx%d, %u scene items, content_h=%.1f)\n",
                   ppm_out, width, height, scene_n, (double)hokka_content_height());
        }
    } else if (strcmp(mode, "--lifecycle-bench") == 0) {
        // Real multi-tab lifecycle benchmark: ACTIVE -> FROZEN -> ON DISK -> DISCARDED -> RESTORED [M:I1] [M:M4].
        uint32_t tids[512];
        int n = lifecycle_tabs;
        for (int i = 0; i < n; i++) {
            tids[i] = hokka_tab_register(4ULL * 1024ULL * 1024ULL); // 4 MiB surface budget per active tab
        }
        uint64_t b_active = hokka_ledger_total_bytes();
        uint64_t mem_active = current_mem_kib();

        // Transition all background tabs (1..n-1) to FROZEN, then all to FROZEN.
        for (int i = 0; i < n; i++) hokka_tab_transition(tids[i], 2);
        uint64_t b_frozen = hokka_ledger_total_bytes();
        uint64_t mem_frozen = current_mem_kib();

        // Persist lightweight snapshots (URL + title + scrollY; never passwords) to temp dir and transition to ON DISK.
        char snap_dir[] = "/tmp/hokka_snap_XXXXXX";
        size_t disk_bytes = 0;
        int64_t tlen = 0;
        const uint8_t *tptr = hokka_doc_title(&tlen);
        if (mkdtemp(snap_dir)) {
            for (int i = 0; i < n; i++) {
                char spath[512];
                snprintf(spath, sizeof(spath), "%s/tab_%u.json", snap_dir, tids[i]);
                FILE *sf = fopen(spath, "wb");
                if (sf) {
                    int w = fprintf(sf, "{\"tab\":%u,\"url\":\"%s\",\"title\":\"%.*s\",\"scrollY\":0}\n",
                                    tids[i], base_url, (int)(tlen > 120 ? 120 : tlen), tptr ? (const char *)tptr : "");
                    if (w > 0) disk_bytes += (size_t)w;
                    fclose(sf);
                }
                hokka_tab_transition(tids[i], 3); // TAB_ONDISK: releases arenas + trim_memory()
            }
        }
        uint64_t b_ondisk = hokka_ledger_total_bytes();
        uint64_t mem_ondisk = current_mem_kib();

        for (int i = 0; i < n; i++) hokka_tab_transition(tids[i], 4); // TAB_DISCARDED
        uint64_t b_discarded = hokka_ledger_total_bytes();
        uint64_t mem_discarded = current_mem_kib();

        // Restore tab 0 from disk + reload document and measure latency.
        double tr0 = now_us();
        char rpath[512];
        snprintf(rpath, sizeof(rpath), "%s/tab_%u.json", snap_dir, tids[0]);
        FILE *rf = fopen(rpath, "rb");
        if (rf) { char rbuf[512]; (void)fread(rbuf, 1, sizeof(rbuf), rf); fclose(rf); }
        hokka_tab_transition(tids[0], 0); // TAB_ACTIVE
        char rbase[4096] = {0};
        size_t rlen = 0;
        double rtus = 0.0;
        uint32_t rsc = 0;
        (void)load_target_with_resources(html_path, (float)width, policy, 0, NULL, rbase, sizeof(rbase), &rlen, &rtus, &rsc);
        double restore_ms = (now_us() - tr0) / 1000.0;
        uint64_t mem_restored = current_mem_kib();

        // Clean up temp snapshot files.
        for (int i = 0; i < n; i++) {
            char spath[512];
            snprintf(spath, sizeof(spath), "%s/tab_%u.json", snap_dir, tids[i]);
            remove(spath);
        }
        rmdir(snap_dir);

        printf("{\n"
               "  \"tabs\": %d,\n"
               "  \"active_ledger_bytes\": %llu,\n"
               "  \"frozen_ledger_bytes\": %llu,\n"
               "  \"ondisk_ledger_bytes\": %llu,\n"
               "  \"discarded_ledger_bytes\": %llu,\n"
               "  \"disk_snapshot_bytes\": %zu,\n"
               "  \"phys_cold_kib\": %llu,\n"
               "  \"phys_active_kib\": %llu,\n"
               "  \"phys_frozen_kib\": %llu,\n"
               "  \"phys_ondisk_kib\": %llu,\n"
               "  \"phys_discarded_kib\": %llu,\n"
               "  \"phys_restored_kib\": %llu,\n"
               "  \"restore_ms\": %.3f\n"
               "}\n",
               n,
               (unsigned long long)b_active,
               (unsigned long long)b_frozen,
               (unsigned long long)b_ondisk,
               (unsigned long long)b_discarded,
               disk_bytes,
               (unsigned long long)mem_cold,
               (unsigned long long)mem_active,
               (unsigned long long)mem_frozen,
               (unsigned long long)mem_ondisk,
               (unsigned long long)mem_discarded,
               (unsigned long long)mem_restored,
               restore_ms);
    } else if (strcmp(mode, "--ledger") == 0) {
        uint32_t tid = hokka_tab_register(8ULL * 1024ULL * 1024ULL); // 8 MiB simulated GPU surface
        uint64_t b_active = hokka_ledger_total_bytes();
        uint64_t rss_active = current_mem_kib();
        hokka_tab_transition(tid, 2); // TAB_FROZEN: drops GPU surface, preserves Scene IR [M:I9]
        uint64_t b_frozen = hokka_ledger_total_bytes();
        uint32_t scene_after_freeze = hokka_scene_count();
        hokka_tab_transition(tid, 4); // TAB_DISCARDED: clears arenas + trim_memory() [M:I1]
        uint64_t b_discarded = hokka_ledger_total_bytes();
        uint64_t rss_discarded = current_mem_kib();
        int64_t llen = 0;
        const uint8_t *ljson = hokka_ledger_json(&llen);
        printf("{\n"
               "  \"active_accounted_bytes\": %llu,\n"
               "  \"frozen_accounted_bytes\": %llu,\n"
               "  \"scene_items_after_freeze\": %u,\n"
               "  \"discarded_accounted_bytes\": %llu,\n"
               "  \"rss_active_kib\": %llu,\n"
               "  \"rss_discarded_kib\": %llu,\n"
               "  \"ledger\": %.*s\n"
               "}\n",
               (unsigned long long)b_active,
               (unsigned long long)b_frozen,
               scene_after_freeze,
               (unsigned long long)b_discarded,
               (unsigned long long)rss_active,
               (unsigned long long)rss_discarded,
               (int)llen, (const char *)ljson);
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
    return rc;
}
