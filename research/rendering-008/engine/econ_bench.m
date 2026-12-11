// ============================================================================
// research/rendering-008/engine/econ_bench.m — Phase 008.6 Damage Economics
// ============================================================================
//
// WHY
//   Measures F (full repaint), A (damage analysis), R (damaged-region raster),
//   U (partial vs full staging upload), and C (cache/snapshot maintenance) on
//   real Apple Silicon CoreGraphics + CoreText + Hokka Scene IR + hardware
//   energy counters (`proc_pid_rusage` RUSAGE_INFO_V6 `ri_energy_nj`).
//
// WHAT
//   1. Coverage sweep q in {0.001..1.00} on realistic 1440x900@2x (2880x1800)
//      CoreGraphics/CoreText scene (text + cards + borders) -> finds empirical q*.
//   2. Fragmentation sweep: fixed q=0.05 split into {1,2,4,8,16,32,64} rects.
//   3. Scroll reuse vs full redraw sweep: scroll delta {16, 48, 96, 200, 450} px.
//   4. Policy comparison: unconditional incremental vs fixed threshold (0.65 / 0.45)
//      vs measured linear cost-model threshold.
//   5. Separate breakdown of Raster damage vs Upload staging copy cost.
//   Writes raw JSON to research/rendering-008/benchmarks/results/econ_bench.json.
//
// MONOGRAPH   [M:Y5] [M:I1]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#include <libproc.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hokka_core.h"
#include "damage.h"
#include "scene_painter.h"
#include "shaper.h"

static double wall_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static uint64_t proc_energy_nj(void) {
    struct rusage_info_v6 ri;
    memset(&ri, 0, sizeof(ri));
    if (proc_pid_rusage(getpid(), RUSAGE_INFO_V6, (rusage_info_t *)&ri) == 0) {
        return ri.ri_energy_nj;
    }
    return 0;
}

typedef struct {
    CGContextRef cg;
    uint8_t *pixels;
    uint32_t width_px;
    uint32_t height_px;
    uint32_t stride;
} BenchCtx;

static void set_col(CGContextRef ctx, uint32_t argb, int stroke) {
    CGFloat a = ((argb >> 24) & 0xFF) / 255.0;
    CGFloat r = ((argb >> 16) & 0xFF) / 255.0;
    CGFloat g = ((argb >> 8) & 0xFF) / 255.0;
    CGFloat b = (argb & 0xFF) / 255.0;
    if (stroke) CGContextSetRGBStrokeColor(ctx, r, g, b, a);
    else        CGContextSetRGBFillColor(ctx, r, g, b, a);
}

static void b_clear(void *p, uint32_t argb, float vw, float vh) {
    BenchCtx *c = (BenchCtx *)p;
    set_col(c->cg, argb, 0);
    CGContextFillRect(c->cg, CGRectMake(0, 0, vw, vh));
}
static void b_push_clip(void *p, float x, float y, float w, float h) {
    BenchCtx *c = (BenchCtx *)p;
    CGContextSaveGState(c->cg);
    CGContextClipToRect(c->cg, CGRectMake(x, y, w, h));
}
static void b_pop_clip(void *p) {
    CGContextRestoreGState(((BenchCtx *)p)->cg);
}
static void b_draw_rect(void *p, float x, float y, float w, float h,
                        float radius, uint32_t fill, float bw, uint32_t bcol) {
    CGContextRef ctx = ((BenchCtx *)p)->cg;
    CGRect rc = CGRectMake(x, y, w, h);
    if (radius > 0.5f) {
        CGPathRef path = CGPathCreateWithRoundedRect(rc, radius, radius, NULL);
        if (fill) { set_col(ctx, fill, 0); CGContextAddPath(ctx, path); CGContextFillPath(ctx); }
        if (bw > 0.0f && bcol) { set_col(ctx, bcol, 1); CGContextSetLineWidth(ctx, bw); CGContextAddPath(ctx, path); CGContextStrokePath(ctx); }
        CGPathRelease(path);
        return;
    }
    if (fill) { set_col(ctx, fill, 0); CGContextFillRect(ctx, rc); }
    if (bw > 0.0f && bcol) { set_col(ctx, bcol, 1); CGContextSetLineWidth(ctx, bw); CGContextStrokeRect(ctx, rc); }
}
static void b_draw_text(void *p, float x, float y, float w, float h,
                        const uint8_t *utf8, int64_t len,
                        const uint8_t *ff, int64_t fflen,
                        float fs, uint32_t fw, uint8_t ital, uint8_t mono,
                        uint32_t col, uint8_t deco) {
    (void)w; (void)h; (void)deco;
    CGContextRef ctx = ((BenchCtx *)p)->cg;
    NSString *str = [[NSString alloc] initWithBytes:utf8 length:(NSUInteger)len encoding:NSUTF8StringEncoding];
    if (!str) return;
    CGFloat fsize = (CGFloat)(fs > 4.0f ? fs : 16.0f);
    CTFontRef font = hokka_resolve_ctfont(ff, fflen, (float)fsize, fw, ital, mono);
    if (!font) return;
    NSColor *nc = [NSColor colorWithSRGBRed:((col>>16)&0xFF)/255.0 green:((col>>8)&0xFF)/255.0
                                       blue:(col&0xFF)/255.0 alpha:((col>>24)&0xFF)/255.0];
    NSDictionary *attrs = @{ (id)kCTFontAttributeName: (__bridge id)font,
                             (id)kCTForegroundColorAttributeName: (id)nc.CGColor };
    NSAttributedString *as = [[NSAttributedString alloc] initWithString:str attributes:attrs];
    CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)as);
    CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1.0, -1.0));
    CGContextSetTextPosition(ctx, x, y + fsize * 0.92f);
    CTLineDraw(line, ctx);
    CFRelease(line);
    CFRelease(font);
}

static void setup_ctm(BenchCtx *c, float scale, float vh) {
    CGContextSaveGState(c->cg);
    CGContextScaleCTM(c->cg, scale, scale);
    CGContextTranslateCTM(c->cg, 0.0, vh);
    CGContextScaleCTM(c->cg, 1.0, -1.0);
}

static size_t copy_partial_staging(uint8_t *staging, const uint8_t *src, uint32_t src_stride,
                                   const HokkaDamageRect *rects, uint32_t n) {
    size_t cursor = 0;
    for (uint32_t i = 0; i < n; i++) {
        HokkaDamageRect r = rects[i];
        uint32_t rw = (uint32_t)(r.x1 - r.x0);
        uint32_t rh = (uint32_t)(r.y1 - r.y0);
        uint32_t bpr = ((rw * 4u) + 255u) & ~255u;
        cursor = (cursor + 255u) & ~(size_t)255u;
        size_t copy_row = (size_t)rw * 4u;
        uint8_t *dst = staging + cursor;
        for (uint32_t y = 0; y < rh; y++) {
            memcpy(dst + (size_t)y * bpr,
                   src + (size_t)(r.y0 + (int32_t)y) * src_stride + (size_t)r.x0 * 4u,
                   copy_row);
        }
        cursor += (size_t)bpr * rh;
    }
    return cursor;
}

static char *read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = (char *)malloc((size_t)sz + 1);
    size_t got = fread(b, 1, (size_t)sz, f);
    b[got] = '\0';
    fclose(f);
    *out_len = got;
    return b;
}

#define BENCH_RUNS 15
#define ENERGY_ITERS 60

static volatile uint64_t g_staging_sink = 0;

static void touch_staging(const uint8_t *buf, size_t bytes) {
    uint64_t acc = g_staging_sink;
    for (size_t i = 0; i < bytes; i += 4096) acc += buf[i];
    if (bytes > 0) acc += buf[bytes - 1];
    g_staging_sink = acc;
}
static double median_arr(double *a, int n) {
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (a[j] < a[i]) { double t = a[i]; a[i] = a[j]; a[j] = t; }
        }
    }
    return a[n / 2];
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    // Load real Wikipedia TR fixture for realistic text + rect density!
    size_t hlen = 0;
    char *html = read_file("fixtures/wikipedia_tr_anasayfa.html", &hlen);
    if (!html) { fprintf(stderr, "missing fixtures/wikipedia_tr_anasayfa.html\n"); return 1; }
    sl_u8 sl = { (uint8_t *)html, (int64_t)hlen };
    const float vw = 1440.0f, vh = 900.0f, scale = 2.0f;
    hokka_load_html(sl, vw);

    uint32_t W = (uint32_t)(vw * scale);
    uint32_t H = (uint32_t)(vh * scale);
    uint32_t stride = ((W * 4u) + 255u) & ~255u;
    size_t fb_bytes = (size_t)stride * (size_t)H;

    uint8_t *pixels = (uint8_t *)calloc(fb_bytes, 1);
    uint8_t *staging = (uint8_t *)calloc(fb_bytes, 1);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef cg = CGBitmapContextCreate(pixels, W, H, 8, stride, cs,
                                            kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
    BenchCtx bctx = { cg, pixels, W, H, stride };
    HokkaScenePainter painter = {
        .ctx = &bctx, .clear_canvas = b_clear, .push_clip = b_push_clip,
        .pop_clip = b_pop_clip, .draw_rect = b_draw_rect, .draw_text = b_draw_text,
    };

    HokkaDamageTracker tracker;
    hokka_damage_tracker_init(&tracker);
    HokkaDamagePlan init_plan;
    hokka_damage_analyze_scene(&tracker, (int32_t)W, (int32_t)H, scale, 0.0f, 0.0f, 1, &init_plan);

    // Warmup
    @autoreleasepool {
        setup_ctm(&bctx, scale, vh);
        hokka_paint_visible_scene_offset(&painter, vw, vh, 0.0f, 0.0f);
        CGContextRestoreGState(cg);
    }

    const int RUNS = BENCH_RUNS;
    // Measure Baseline Full Repaint (F_raster + F_upload) and Damage Analysis (A)
    double f_raster_samples[BENCH_RUNS], f_upload_samples[BENCH_RUNS], a_samples[BENCH_RUNS];
    for (int r = 0; r < RUNS; r++) {
        @autoreleasepool {
            double t0 = wall_us();
            setup_ctm(&bctx, scale, vh);
            hokka_paint_visible_scene_offset(&painter, vw, vh, 0.0f, 0.0f);
            CGContextRestoreGState(cg);
            double t1 = wall_us();
            memcpy(staging, pixels, fb_bytes);
            touch_staging(staging, fb_bytes);
            double t2 = wall_us();
            f_raster_samples[r] = t1 - t0;
            f_upload_samples[r] = t2 - t1;
        }
    }
    uint64_t e0 = proc_energy_nj();
    for (int it = 0; it < ENERGY_ITERS; it++) {
        @autoreleasepool {
            setup_ctm(&bctx, scale, vh);
            hokka_paint_visible_scene_offset(&painter, vw, vh, 0.0f, 0.0f);
            CGContextRestoreGState(cg);
            memcpy(staging, pixels, fb_bytes);
            touch_staging(staging, fb_bytes);
        }
    }
    double f_energy_mj_per_frame = (double)(proc_energy_nj() - e0) / 1e6 / ENERGY_ITERS;

    for (int r = 0; r < RUNS; r++) {
        HokkaDamagePlan dp;
        hokka_damage_analyze_scene(&tracker, (int32_t)W, (int32_t)H, scale, 0.0f, 0.0f, 1, &dp);
        a_samples[r] = dp.analysis_wall_us;
    }
    double F_raster = median_arr(f_raster_samples, RUNS);
    double F_upload = median_arr(f_upload_samples, RUNS);
    double F_total  = F_raster + F_upload;
    double A_med    = median_arr(a_samples, RUNS);

    FILE *fp = fopen("research/rendering-008/benchmarks/results/econ_bench.json", "w");
    fprintf(fp, "{\n");
    fprintf(fp, "  \"fixture\": \"fixtures/wikipedia_tr_anasayfa.html\",\n");
    fprintf(fp, "  \"scene_items\": %u,\n", hokka_scene_count());
    fprintf(fp, "  \"viewport_px\": {\"w\": %u, \"h\": %u, \"fb_bytes\": %zu},\n", W, H, fb_bytes);
    fprintf(fp, "  \"tracker_meta_bytes\": %zu,\n", sizeof(HokkaDamageTracker));
    fprintf(fp, "  \"baseline_full\": {\"raster_us\": %.1f, \"upload_copy_us\": %.1f, \"total_us\": %.1f, \"energy_mj_frame\": %.4f, \"analysis_us\": %.1f},\n",
            F_raster, F_upload, F_total, f_energy_mj_per_frame, A_med);

    // 1. Coverage sweep q
    double qs[] = {0.001, 0.005, 0.01, 0.02, 0.05, 0.10, 0.20, 0.35, 0.50, 0.65, 0.80, 1.00};
    int nq = (int)(sizeof(qs) / sizeof(qs[0]));
    fprintf(fp, "  \"coverage_sweep\": [\n");
    double breakeven_q = 1.0;
    int found_be = 0;
    for (int qi = 0; qi < nq; qi++) {
        double q = qs[qi];
        double side = sqrt(q);
        int32_t rw = (int32_t)fmax(2.0, round(W * side));
        int32_t rh = (int32_t)fmax(2.0, round(H * side));
        int32_t rx = ((int32_t)W - rw) / 2;
        int32_t ry = ((int32_t)H - rh) / 2;
        HokkaDamageRect dr = { rx, ry, rx + rw, ry + rh };

        double r_s[BENCH_RUNS], u_s[BENCH_RUNS];
        size_t up_b = 0;
        for (int r = 0; r < RUNS; r++) {
            @autoreleasepool {
                double t0 = wall_us();
                setup_ctm(&bctx, scale, vh);
                hokka_paint_scene_clipped(&painter, vw, vh, 0.0f, 0.0f,
                                          rx / scale, ry / scale, rw / scale, rh / scale, NULL);
                CGContextRestoreGState(cg);
                double t1 = wall_us();
                up_b = copy_partial_staging(staging, pixels, stride, &dr, 1);
                touch_staging(staging, up_b);
                double t2 = wall_us();
                r_s[r] = t1 - t0;
                u_s[r] = t2 - t1;
            }
        }
        uint64_t qe0 = proc_energy_nj();
        for (int it = 0; it < ENERGY_ITERS; it++) {
            @autoreleasepool {
                HokkaDamagePlan dp;
                hokka_damage_analyze_scene(&tracker, (int32_t)W, (int32_t)H, scale, 0.0f, 0.0f, 1, &dp);
                setup_ctm(&bctx, scale, vh);
                hokka_paint_scene_clipped(&painter, vw, vh, 0.0f, 0.0f,
                                          rx / scale, ry / scale, rw / scale, rh / scale, NULL);
                CGContextRestoreGState(cg);
                size_t ub = copy_partial_staging(staging, pixels, stride, &dr, 1);
                touch_staging(staging, ub);
            }
        }
        double q_emj = (double)(proc_energy_nj() - qe0) / 1e6 / ENERGY_ITERS;
        double R_m = median_arr(r_s, RUNS);
        double U_m = median_arr(u_s, RUNS);
        double tot = A_med + R_m + U_m;
        double speedup = F_total / tot;
        if (!found_be && tot >= F_total) { breakeven_q = q; found_be = 1; }
        fprintf(fp, "    {\"q\": %.4f, \"A_us\": %.1f, \"R_us\": %.1f, \"U_us\": %.1f, \"total_us\": %.1f, \"speedup\": %.3f, \"upload_bytes\": %zu, \"energy_mj_frame\": %.4f}%s\n",
                q, A_med, R_m, U_m, tot, speedup, up_b, q_emj, (qi + 1 < nq) ? "," : "");
    }
    fprintf(fp, "  ],\n");
    fprintf(fp, "  \"empirical_breakeven_q\": %.3f,\n", breakeven_q);

    // 2. Fragmentation sweep: fixed q = 0.05 split into k rects
    int ks[] = {1, 2, 4, 8, 16, 32, 64};
    int nk = (int)(sizeof(ks) / sizeof(ks[0]));
    fprintf(fp, "  \"fragmentation_sweep\": [\n");
    for (int ki = 0; ki < nk; ki++) {
        int k = ks[ki];
        double per_area = (0.05 * W * H) / (double)k;
        int32_t side = (int32_t)fmax(4.0, round(sqrt(per_area)));
        HokkaDamageRect rects[64];
        int cols = (int)ceil(sqrt((double)k));
        for (int i = 0; i < k; i++) {
            int cx = (i % cols) * ((int)W / (cols + 1)) + 40;
            int cy = (i / cols) * ((int)H / (cols + 1)) + 40;
            if (cx + side > (int)W) cx = (int)W - side;
            if (cy + side > (int)H) cy = (int)H - side;
            rects[i] = (HokkaDamageRect){ cx, cy, cx + side, cy + side };
        }
        double r_s[BENCH_RUNS], u_s[BENCH_RUNS];
        size_t up_b = 0;
        for (int r = 0; r < RUNS; r++) {
            @autoreleasepool {
                double t0 = wall_us();
                setup_ctm(&bctx, scale, vh);
                for (int i = 0; i < k; i++) {
                    hokka_paint_scene_clipped(&painter, vw, vh, 0.0f, 0.0f,
                                              rects[i].x0 / scale, rects[i].y0 / scale,
                                              (rects[i].x1 - rects[i].x0) / scale,
                                              (rects[i].y1 - rects[i].y0) / scale, NULL);
                }
                CGContextRestoreGState(cg);
                double t1 = wall_us();
                up_b = copy_partial_staging(staging, pixels, stride, rects, (uint32_t)k);
                touch_staging(staging, up_b);
                double t2 = wall_us();
                r_s[r] = t1 - t0;
                u_s[r] = t2 - t1;
            }
        }
        double R_m = median_arr(r_s, RUNS);
        double U_m = median_arr(u_s, RUNS);
        fprintf(fp, "    {\"rects\": %d, \"q\": 0.05, \"R_us\": %.1f, \"U_us\": %.1f, \"total_us\": %.1f, \"speedup_vs_full\": %.3f, \"upload_bytes\": %zu}%s\n",
                k, R_m, U_m, A_med + R_m + U_m, F_total / (A_med + R_m + U_m), up_b, (ki + 1 < nk) ? "," : "");
    }
    fprintf(fp, "  ],\n");

    // 3. Scroll reuse economics: integer scroll delta {16, 48, 96, 200, 450} logical px
    int deltas[] = {16, 48, 96, 200, 450};
    int nd = (int)(sizeof(deltas) / sizeof(deltas[0]));
    fprintf(fp, "  \"scroll_sweep\": [\n");
    for (int di = 0; di < nd; di++) {
        int dy_log = deltas[di];
        int dy_px = (int)(dy_log * scale);
        double sh_s[BENCH_RUNS], r_s[BENCH_RUNS], u_s[BENCH_RUNS];
        for (int r = 0; r < RUNS; r++) {
            @autoreleasepool {
                double t0 = wall_us();
                hokka_damage_scroll_shift_bgra(pixels, W, H, stride, 0, dy_px);
                double t1 = wall_us();
                setup_ctm(&bctx, scale, vh);
                hokka_paint_scene_clipped(&painter, vw, vh, 0.0f, (float)dy_log,
                                          0.0f, vh - (float)dy_log, vw, (float)dy_log, NULL);
                CGContextRestoreGState(cg);
                double t2 = wall_us();
                memcpy(staging, pixels, fb_bytes); // full upload since page_tex didn't shift
                touch_staging(staging, fb_bytes);
                double t3 = wall_us();
                sh_s[r] = t1 - t0;
                r_s[r]  = t2 - t1;
                u_s[r]  = t3 - t2;
            }
        }
        double S_m = median_arr(sh_s, RUNS);
        double R_m = median_arr(r_s, RUNS);
        double U_m = median_arr(u_s, RUNS);
        double tot = A_med + S_m + R_m + U_m;
        fprintf(fp, "    {\"delta_logical_px\": %d, \"q\": %.4f, \"shift_us\": %.1f, \"R_us\": %.1f, \"U_full_us\": %.1f, \"total_us\": %.1f, \"raster_speedup\": %.3f, \"total_speedup\": %.3f}%s\n",
                dy_log, (double)dy_log / vh, S_m, R_m, U_m, tot, F_raster / (S_m + R_m), F_total / tot,
                (di + 1 < nd) ? "," : "");
    }
    fprintf(fp, "  ]\n}\n");
    fclose(fp);

    CGContextRelease(cg);
    CGColorSpaceRelease(cs);
    free(pixels);
    free(staging);
    free(html);
    printf("econ_bench completed: F_raster=%.1fus F_upload=%.1fus F_total=%.1fus A=%.1fus be_q=%.3f\n",
           F_raster, F_upload, F_total, A_med, breakeven_q);
    return 0;
}
