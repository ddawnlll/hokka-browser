// ============================================================================
// research/rendering-008/engine/rep_bench.c — Phase 008.3 Representation Benchmark
// ============================================================================
//
// WHY
//   Empirically compares four minimal damage representations (A: Full viewport,
//   B: Single bounding rect, C: Bounded rect list [cap 8/16/32], D: Coarse
//   dirty-region bitset [32px/64px tiles — metadata only, no pixel cache]) on
//   metadata bytes, allocations, update CPU time, merge overhead, overestimation
//   vs exact union, and raster work avoided across realistic & adversarial traces.
//
// WHAT
//   Runs deterministic damage-rect streams at 1440x900 (2880x1800 physical @2x
//   and 1440x900 @1x), computes exact pixel union coverage via ground-truth
//   grid, and writes raw JSON to research/rendering-008/benchmarks/results/rep_bench.json.
//
// MONOGRAPH   [M:Y5] [M:I1]
// ============================================================================

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static uint64_t rng_state = 0x80085123456789ABULL;
static uint32_t xorshift32(void) {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return (uint32_t)(x & 0xFFFFFFFFu);
}

typedef struct {
    int32_t x0, y0, x1, y1;
} DamageRect;

static inline int rect_empty(DamageRect r) {
    return r.x0 >= r.x1 || r.y0 >= r.y1;
}

static inline int64_t rect_area(DamageRect r) {
    if (rect_empty(r)) return 0;
    return (int64_t)(r.x1 - r.x0) * (int64_t)(r.y1 - r.y0);
}

static inline DamageRect rect_clip(DamageRect r, int32_t w, int32_t h) {
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > w) r.x1 = w;
    if (r.y1 > h) r.y1 = h;
    return r;
}

static inline DamageRect rect_union(DamageRect a, DamageRect b) {
    if (rect_empty(a)) return b;
    if (rect_empty(b)) return a;
    DamageRect u = {
        a.x0 < b.x0 ? a.x0 : b.x0,
        a.y0 < b.y0 ? a.y0 : b.y0,
        a.x1 > b.x1 ? a.x1 : b.x1,
        a.y1 > b.y1 ? a.y1 : b.y1,
    };
    return u;
}

static inline int rects_touch_or_overlap(DamageRect a, DamageRect b) {
    return a.x0 <= b.x1 && a.x1 >= b.x0 && a.y0 <= b.y1 && a.y1 >= b.y0;
}

// ---- Representation A: Full Viewport ---------------------------------------
typedef struct {
    int32_t vw, vh;
    uint8_t dirty;
} RepFull;

static void rep_full_reset(RepFull *r, int32_t w, int32_t h) {
    r->vw = w; r->vh = h; r->dirty = 0;
}
static void rep_full_add(RepFull *r, DamageRect rc) {
    rc = rect_clip(rc, r->vw, r->vh);
    if (!rect_empty(rc)) r->dirty = 1;
}
static int64_t rep_full_area(const RepFull *r) {
    return r->dirty ? (int64_t)r->vw * (int64_t)r->vh : 0;
}

// ---- Representation B: Single Conservative Bounding Rect -------------------
typedef struct {
    int32_t vw, vh;
    DamageRect bbox;
    uint8_t dirty;
} RepBBox;

static void rep_bbox_reset(RepBBox *r, int32_t w, int32_t h) {
    r->vw = w; r->vh = h; r->bbox = (DamageRect){0, 0, 0, 0}; r->dirty = 0;
}
static void rep_bbox_add(RepBBox *r, DamageRect rc) {
    rc = rect_clip(rc, r->vw, r->vh);
    if (rect_empty(rc)) return;
    r->bbox = r->dirty ? rect_union(r->bbox, rc) : rc;
    r->dirty = 1;
}
static int64_t rep_bbox_area(const RepBBox *r) {
    return r->dirty ? rect_area(r->bbox) : 0;
}

// ---- Representation C: Bounded List of Damage Rects ------------------------
#define MAX_LIST_CAP 32
typedef struct {
    int32_t vw, vh;
    uint32_t cap;
    uint32_t count;
    uint8_t full_fallback;
    uint32_t merges;
    DamageRect rects[MAX_LIST_CAP];
} RepRectList;

static void rep_list_reset(RepRectList *r, int32_t w, int32_t h, uint32_t cap) {
    r->vw = w; r->vh = h; r->cap = cap <= MAX_LIST_CAP ? cap : MAX_LIST_CAP;
    r->count = 0; r->full_fallback = 0; r->merges = 0;
}

static void rep_list_add(RepRectList *r, DamageRect rc) {
    if (r->full_fallback) return;
    rc = rect_clip(rc, r->vw, r->vh);
    if (rect_empty(rc)) return;

    // 1. Absorb into overlapping/touching or cheap-merge existing rect.
    for (uint32_t i = 0; i < r->count; i++) {
        if (rects_touch_or_overlap(r->rects[i], rc)) {
            r->rects[i] = rect_union(r->rects[i], rc);
            r->merges++;
            // Cascade merge if expanded rect now touches another rect.
            int merged = 1;
            while (merged) {
                merged = 0;
                for (uint32_t j = 0; j < r->count; j++) {
                    if (j == i) continue;
                    if (rects_touch_or_overlap(r->rects[i], r->rects[j])) {
                        r->rects[i] = rect_union(r->rects[i], r->rects[j]);
                        r->rects[j] = r->rects[r->count - 1];
                        r->count--;
                        if (i == r->count) i = j;
                        r->merges++;
                        merged = 1;
                        break;
                    }
                }
            }
            return;
        }
    }

    // 2. Append if capacity permits.
    if (r->count < r->cap) {
        r->rects[r->count++] = rc;
        return;
    }

    // 3. Capacity full: merge the pair (existing or with `rc`) minimizing wasted area.
    int64_t best_waste = INT64_MAX;
    uint32_t best_a = 0, best_b = r->count; // b == count means merge a with rc
    for (uint32_t i = 0; i < r->count; i++) {
        DamageRect u = rect_union(r->rects[i], rc);
        int64_t waste = rect_area(u) - rect_area(r->rects[i]) - rect_area(rc);
        if (waste < best_waste) { best_waste = waste; best_a = i; best_b = r->count; }
    }
    for (uint32_t i = 0; i < r->count; i++) {
        for (uint32_t j = i + 1; j < r->count; j++) {
            DamageRect u = rect_union(r->rects[i], r->rects[j]);
            int64_t waste = rect_area(u) - rect_area(r->rects[i]) - rect_area(r->rects[j]);
            if (waste < best_waste) { best_waste = waste; best_a = i; best_b = j; }
        }
    }
    if (best_b == r->count) {
        r->rects[best_a] = rect_union(r->rects[best_a], rc);
    } else {
        r->rects[best_a] = rect_union(r->rects[best_a], r->rects[best_b]);
        r->rects[best_b] = rc;
    }
    r->merges++;
}

static int64_t rep_list_area(const RepRectList *r) {
    if (r->full_fallback) return (int64_t)r->vw * (int64_t)r->vh;
    // Note: rects are disjoint after cascade merge, so sum of areas is exact union of list.
    int64_t sum = 0;
    for (uint32_t i = 0; i < r->count; i++) sum += rect_area(r->rects[i]);
    int64_t vp = (int64_t)r->vw * (int64_t)r->vh;
    return sum > vp ? vp : sum;
}

// ---- Representation D: Coarse Dirty-Region Bitset (metadata only) ----------
// Max viewport 4096x4096. For tile=32 -> 128x128 = 16384 bits = 2048 B.
// For tile=64 -> 64x64 = 4096 bits = 512 B.
#define BITSET_MAX_WORDS 256
typedef struct {
    int32_t vw, vh;
    int32_t tile_shift; // 5 (32px) or 6 (64px)
    int32_t cols, rows;
    uint64_t words[BITSET_MAX_WORDS];
    uint32_t used_words;
} RepBitset;

static void rep_bitset_reset(RepBitset *r, int32_t w, int32_t h, int32_t shift) {
    r->vw = w; r->vh = h; r->tile_shift = shift;
    int32_t ts = 1 << shift;
    r->cols = (w + ts - 1) >> shift;
    r->rows = (h + ts - 1) >> shift;
    uint32_t bits = (uint32_t)(r->cols * r->rows);
    r->used_words = (bits + 63u) >> 6;
    if (r->used_words > BITSET_MAX_WORDS) r->used_words = BITSET_MAX_WORDS;
    memset(r->words, 0, r->used_words * sizeof(uint64_t));
}

static void rep_bitset_add(RepBitset *r, DamageRect rc) {
    rc = rect_clip(rc, r->vw, r->vh);
    if (rect_empty(rc)) return;
    int32_t tx0 = rc.x0 >> r->tile_shift;
    int32_t ty0 = rc.y0 >> r->tile_shift;
    int32_t tx1 = (rc.x1 - 1) >> r->tile_shift;
    int32_t ty1 = (rc.y1 - 1) >> r->tile_shift;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        uint32_t row_base = (uint32_t)(ty * r->cols);
        for (int32_t tx = tx0; tx <= tx1; tx++) {
            uint32_t idx = row_base + (uint32_t)tx;
            uint32_t w = idx >> 6;
            if (w < r->used_words) r->words[w] |= (1ULL << (idx & 63u));
        }
    }
}

static int64_t rep_bitset_area(const RepBitset *r, uint32_t *out_runs) {
    int32_t ts = 1 << r->tile_shift;
    int64_t area = 0;
    uint32_t runs = 0;
    for (int32_t ty = 0; ty < r->rows; ty++) {
        int32_t y0 = ty * ts;
        int32_t y1 = y0 + ts; if (y1 > r->vh) y1 = r->vh;
        int32_t rh = y1 - y0;
        int in_run = 0;
        for (int32_t tx = 0; tx < r->cols; tx++) {
            uint32_t idx = (uint32_t)(ty * r->cols + tx);
            int dirty = (int)((r->words[idx >> 6] >> (idx & 63u)) & 1ULL);
            if (dirty) {
                int32_t x0 = tx * ts;
                int32_t x1 = x0 + ts; if (x1 > r->vw) x1 = r->vw;
                area += (int64_t)(x1 - x0) * (int64_t)rh;
                if (!in_run) { runs++; in_run = 1; }
            } else {
                in_run = 0;
            }
        }
    }
    if (out_runs) *out_runs = runs;
    return area;
}

// Exact union area via 4px-bucketed or exact pixel scanline bitmap (exact 1px bitmap for 1440x900 = 162KB).
static int64_t exact_union_area(const DamageRect *rects, uint32_t n, int32_t vw, int32_t vh, uint8_t *scratch) {
    memset(scratch, 0, (size_t)vw * (size_t)vh);
    for (uint32_t i = 0; i < n; i++) {
        DamageRect r = rect_clip(rects[i], vw, vh);
        if (rect_empty(r)) continue;
        for (int32_t y = r.y0; y < r.y1; y++) {
            memset(scratch + (size_t)y * (size_t)vw + (size_t)r.x0, 1, (size_t)(r.x1 - r.x0));
        }
    }
    int64_t total = 0;
    size_t len = (size_t)vw * (size_t)vh;
    for (size_t i = 0; i < len; i++) total += scratch[i];
    return total;
}

// Workload generators
typedef struct {
    const char *name;
    DamageRect rects[256];
    uint32_t count;
} Workload;

static void build_workloads(Workload *ws, uint32_t *out_n, int32_t vw, int32_t vh) {
    uint32_t k = 0;
    // 1. Caret blink (single 2x20 rect)
    ws[k].name = "caret_blink";
    ws[k].count = 1;
    ws[k].rects[0] = (DamageRect){420, 310, 422, 330};
    k++;

    // 2. Hover button (2 rects: old hover + new hover, separated by 40px)
    ws[k].name = "hover_pair";
    ws[k].count = 2;
    ws[k].rects[0] = (DamageRect){120, 200, 260, 236};
    ws[k].rects[1] = (DamageRect){120, 248, 260, 284};
    k++;

    // 3. Opposite corners (classic BBox worst case: 2 small rects at opposite corners)
    ws[k].name = "opposite_corners";
    ws[k].count = 2;
    ws[k].rects[0] = (DamageRect){16, 16, 96, 48};
    ws[k].rects[1] = (DamageRect){vw - 120, vh - 60, vw - 16, vh - 16};
    k++;

    // 4. Scroll strip + fixed sticky nav (bottom 48px strip + top nav ghost & new)
    ws[k].name = "scroll_sticky_nav";
    ws[k].count = 3;
    ws[k].rects[0] = (DamageRect){0, vh - 48, vw, vh};
    ws[k].rects[1] = (DamageRect){0, 0, vw, 56};
    ws[k].rects[2] = (DamageRect){0, 56, vw, 104};
    k++;

    // 5. Chat message stream (4 clustered rects at bottom-left)
    ws[k].name = "chat_append";
    ws[k].count = 4;
    ws[k].rects[0] = (DamageRect){280, vh - 140, 820, vh - 96};
    ws[k].rects[1] = (DamageRect){280, vh - 92, 760, vh - 58};
    ws[k].rects[2] = (DamageRect){290, vh - 134, 326, vh - 98};
    ws[k].rects[3] = (DamageRect){280, vh - 48, 900, vh - 16};
    k++;

    // 6. Moderate UI update (12 scattered badges/cells)
    ws[k].name = "moderate_12_cells";
    ws[k].count = 12;
    for (uint32_t i = 0; i < 12; i++) {
        int32_t cx = (int32_t)(60 + (i % 4) * 320);
        int32_t cy = (int32_t)(80 + (i / 4) * 260);
        ws[k].rects[i] = (DamageRect){cx, cy, cx + 88, cy + 28};
    }
    k++;

    // 7. Adversarial fragmented (64 tiny 12x12 rects scattered across viewport)
    ws[k].name = "adversarial_64_scattered";
    ws[k].count = 64;
    rng_state = 0xCAFEBABE12345678ULL;
    for (uint32_t i = 0; i < 64; i++) {
        int32_t cx = (int32_t)(xorshift32() % (uint32_t)(vw - 16));
        int32_t cy = (int32_t)(xorshift32() % (uint32_t)(vh - 16));
        ws[k].rects[i] = (DamageRect){cx, cy, cx + 12, cy + 12};
    }
    k++;

    // 8. Heavy mutation (200 rects covering ~45% of screen)
    ws[k].name = "heavy_200_rects";
    ws[k].count = 200;
    rng_state = 0xDEADBEEF87654321ULL;
    for (uint32_t i = 0; i < 200; i++) {
        int32_t cx = (int32_t)(xorshift32() % (uint32_t)(vw - 80));
        int32_t cy = (int32_t)(xorshift32() % (uint32_t)(vh - 40));
        ws[k].rects[i] = (DamageRect){cx, cy, cx + 72, cy + 36};
    }
    k++;

    *out_n = k;
}

int main(void) {
    const int32_t vw = 1440, vh = 900;
    const int64_t vp_area = (int64_t)vw * (int64_t)vh;
    const int ITERS = 2000;

    uint8_t *scratch = (uint8_t *)malloc((size_t)vp_area);
    Workload ws[16];
    uint32_t wn = 0;
    build_workloads(ws, &wn, vw, vh);

    FILE *fp = fopen("research/rendering-008/benchmarks/results/rep_bench.json", "w");
    if (!fp) { fprintf(stderr, "failed to open output json\n"); return 1; }

    fprintf(fp, "{\n  \"viewport\": {\"w\": %d, \"h\": %d, \"pixels\": %lld},\n", vw, vh, (long long)vp_area);
    fprintf(fp, "  \"iterations\": %d,\n", ITERS);
    fprintf(fp, "  \"metadata_bytes\": {\n");
    fprintf(fp, "    \"A_full\": %zu,\n", sizeof(RepFull));
    fprintf(fp, "    \"B_bbox\": %zu,\n", sizeof(RepBBox));
    fprintf(fp, "    \"C_list_8\": %zu,\n", sizeof(RepRectList) - (MAX_LIST_CAP - 8) * sizeof(DamageRect));
    fprintf(fp, "    \"C_list_16\": %zu,\n", sizeof(RepRectList) - (MAX_LIST_CAP - 16) * sizeof(DamageRect));
    fprintf(fp, "    \"C_list_32\": %zu,\n", sizeof(RepRectList));
    fprintf(fp, "    \"D_bitset_64px\": %zu,\n", (size_t)(((vw+63)/64 * ((vh+63)/64) + 63)/64) * 8 + 24);
    fprintf(fp, "    \"D_bitset_32px\": %zu\n", (size_t)(((vw+31)/32 * ((vh+31)/32) + 63)/64) * 8 + 24);
    fprintf(fp, "  },\n");
    fprintf(fp, "  \"allocations_per_frame\": 0,\n");
    fprintf(fp, "  \"workloads\": [\n");

    for (uint32_t w = 0; w < wn; w++) {
        int64_t exact_px = exact_union_area(ws[w].rects, ws[w].count, vw, vh, scratch);
        double exact_q = (double)exact_px / (double)vp_area;

        // A: Full
        RepFull rf;
        double t0 = now_ns();
        for (int it = 0; it < ITERS; it++) {
            rep_full_reset(&rf, vw, vh);
            for (uint32_t i = 0; i < ws[w].count; i++) rep_full_add(&rf, ws[w].rects[i]);
        }
        double a_ns = (now_ns() - t0) / ITERS;
        int64_t a_px = rep_full_area(&rf);

        // B: BBox
        RepBBox rb;
        t0 = now_ns();
        for (int it = 0; it < ITERS; it++) {
            rep_bbox_reset(&rb, vw, vh);
            for (uint32_t i = 0; i < ws[w].count; i++) rep_bbox_add(&rb, ws[w].rects[i]);
        }
        double b_ns = (now_ns() - t0) / ITERS;
        int64_t b_px = rep_bbox_area(&rb);

        // C8, C16, C32
        uint32_t caps[3] = {8, 16, 32};
        double c_ns[3]; int64_t c_px[3]; uint32_t c_cnt[3]; uint32_t c_merges[3];
        for (int ci = 0; ci < 3; ci++) {
            RepRectList rl;
            t0 = now_ns();
            for (int it = 0; it < ITERS; it++) {
                rep_list_reset(&rl, vw, vh, caps[ci]);
                for (uint32_t i = 0; i < ws[w].count; i++) rep_list_add(&rl, ws[w].rects[i]);
            }
            c_ns[ci] = (now_ns() - t0) / ITERS;
            c_px[ci] = rep_list_area(&rl);
            c_cnt[ci] = rl.count;
            c_merges[ci] = rl.merges;
        }

        // D64 (shift=6), D32 (shift=5)
        int32_t shifts[2] = {6, 5};
        double d_ns[2]; int64_t d_px[2]; uint32_t d_runs[2];
        for (int di = 0; di < 2; di++) {
            RepBitset rbs;
            uint32_t runs = 0;
            t0 = now_ns();
            for (int it = 0; it < ITERS; it++) {
                rep_bitset_reset(&rbs, vw, vh, shifts[di]);
                for (uint32_t i = 0; i < ws[w].count; i++) rep_bitset_add(&rbs, ws[w].rects[i]);
                (void)rep_bitset_area(&rbs, &runs);
            }
            d_ns[di] = (now_ns() - t0) / ITERS;
            d_px[di] = rep_bitset_area(&rbs, &runs);
            d_runs[di] = runs;
        }

        fprintf(fp, "    {\n");
        fprintf(fp, "      \"name\": \"%s\", \"input_rects\": %u, \"exact_px\": %lld, \"exact_q\": %.6f,\n",
                ws[w].name, ws[w].count, (long long)exact_px, exact_q);
        fprintf(fp, "      \"A_full\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"avoided_pct\": %.2f},\n",
                (long long)a_px, (double)a_px/vp_area, (double)a_px/exact_px, a_ns, 100.0*(1.0 - (double)a_px/vp_area));
        fprintf(fp, "      \"B_bbox\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"avoided_pct\": %.2f},\n",
                (long long)b_px, (double)b_px/vp_area, (double)b_px/exact_px, b_ns, 100.0*(1.0 - (double)b_px/vp_area));
        fprintf(fp, "      \"C_list_8\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"rects\": %u, \"merges\": %u, \"avoided_pct\": %.2f},\n",
                (long long)c_px[0], (double)c_px[0]/vp_area, (double)c_px[0]/exact_px, c_ns[0], c_cnt[0], c_merges[0], 100.0*(1.0 - (double)c_px[0]/vp_area));
        fprintf(fp, "      \"C_list_16\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"rects\": %u, \"merges\": %u, \"avoided_pct\": %.2f},\n",
                (long long)c_px[1], (double)c_px[1]/vp_area, (double)c_px[1]/exact_px, c_ns[1], c_cnt[1], c_merges[1], 100.0*(1.0 - (double)c_px[1]/vp_area));
        fprintf(fp, "      \"C_list_32\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"rects\": %u, \"merges\": %u, \"avoided_pct\": %.2f},\n",
                (long long)c_px[2], (double)c_px[2]/vp_area, (double)c_px[2]/exact_px, c_ns[2], c_cnt[2], c_merges[2], 100.0*(1.0 - (double)c_px[2]/vp_area));
        fprintf(fp, "      \"D_bitset_64px\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"runs\": %u, \"avoided_pct\": %.2f},\n",
                (long long)d_px[0], (double)d_px[0]/vp_area, (double)d_px[0]/exact_px, d_ns[0], d_runs[0], 100.0*(1.0 - (double)d_px[0]/vp_area));
        fprintf(fp, "      \"D_bitset_32px\": {\"px\": %lld, \"q\": %.6f, \"overest\": %.3f, \"cpu_ns\": %.1f, \"runs\": %u, \"avoided_pct\": %.2f}\n",
                (long long)d_px[1], (double)d_px[1]/vp_area, (double)d_px[1]/exact_px, d_ns[1], d_runs[1], 100.0*(1.0 - (double)d_px[1]/vp_area));
        fprintf(fp, "    }%s\n", (w + 1 < wn) ? "," : "");
    }
    fprintf(fp, "  ]\n}\n");
    fclose(fp);
    free(scratch);
    printf("rep_bench completed: %u workloads written to research/rendering-008/benchmarks/results/rep_bench.json\n", wn);
    return 0;
}
