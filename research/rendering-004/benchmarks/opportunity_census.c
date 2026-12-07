// ============================================================================
// opportunity_census.c — Phase 5 Scene IR optimization opportunity census
// ============================================================================
//
// WHY
//   Measures actual AR-SCC optimization opportunities (R1–R5), eligible vs
//   reducible opacity groups, fallback causes (text/image/limits), and
//   compile/cache CPU costs across W01–W13 and real-world HTML snapshots.
//
// MONOGRAPH   [M:Y5] [M:I8] [M:0.5.2§10b]
// ============================================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "hokka_core.h"
#include "ar_scc.h"

static uint8_t *read_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = 0;
    fclose(f);
    *out_len = n;
    return buf;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    if (argc < 2) {
        fprintf(stderr, "usage: %s <html_file> [html_file ...]\n", argv[0]);
        goose_exit();
        return 1;
    }

    uint32_t full_flags = AR_SCC_FUSION | AR_SCC_SPATIAL_PRUNE | AR_SCC_IDENTITY_ELIM |
                          AR_SCC_EXACT_OCCLUSION | AR_SCC_LEGAL_FLATTEN | AR_SCC_CONST_FOLD |
                          AR_SCC_ADAPTIVE_PLANNER;

    printf("[\n");
    for (int i = 1; i < argc; i++) {
        size_t len = 0;
        uint8_t *buf = read_all(argv[i], &len);
        if (!buf) continue;

        sl_u8 html_sl = { .data = buf, .len = (int64_t)len };
        hokka_load_html(html_sl, 1280.0f);
        hokka_layout(1280.0f);
        float content_h = hokka_content_height();

        // Sample at scroll_y = 0, 25%, 50%, 75% of scrollable height
        float max_scroll = content_h > 800.0f ? (content_h - 800.0f) : 0.0f;
        float scrolls[4] = { 0.0f, max_scroll * 0.25f, max_scroll * 0.50f, max_scroll * 0.75f };

        ArSccPlan p0;
        ar_scc_compile_scene(&p0, 1280.0f, 800.0f, 0.0f, full_flags, AR_SCC_FMT_RGBA8);

        // Also run a 20-step scroll with Config C vs Config D (64 KiB cache) to measure
        // compilation cost, hit rate, and cache memory overhead.
        ArSccBandCache cache;
        ar_scc_cache_init(&cache, 64 * 1024);
        double c_cpu_sum = 0.0, d_cpu_sum = 0.0;
        uint32_t d_hits = 0, d_misses = 0, d_evicts = 0;
        uint64_t d_max_bytes = 0;
        for (int s = 0; s < 20; s++) {
            float sy = (max_scroll > 0.0f) ? (max_scroll * (float)s / 19.0f) : 0.0f;
            ArSccPlan pc, pd;
            ar_scc_compile_scene(&pc, 1280.0f, 800.0f, sy, full_flags, AR_SCC_FMT_RGBA8);
            ar_scc_compile_scene_cached(&cache, &pd, 1280.0f, 800.0f, sy,
                                        full_flags | AR_SCC_RETAINED_CACHE, AR_SCC_FMT_RGBA8);
            c_cpu_sum += pc.compile_cpu_us;
            d_cpu_sum += pd.compile_cpu_us;
            d_hits += pd.cache_hits;
            d_misses += pd.cache_misses;
            d_evicts += pd.cache_evictions;
            if (pd.cache_bytes > d_max_bytes) d_max_bytes = pd.cache_bytes;
        }
        ar_scc_cache_free(&cache);

        // Count total scene items by kind across the whole document
        uint32_t total_items = hokka_scene_count();
        uint32_t n_rect = 0, n_text = 0, n_img = 0, n_grp = 0;
        for (uint32_t k = 0; k < total_items; k++) {
            SceneItem_g it = hokka_scene_item(k);
            if (it.kind_g == 1) n_rect++;
            else if (it.kind_g == 2) n_text++;
            else if (it.kind_g == 3) n_img++;
            else if (it.kind_g == 4) n_grp++;
        }

        // Average reductions across the 4 scroll checkpoints
        double avg_out = 0, avg_pruned = 0, avg_id = 0, avg_occ = 0, avg_flat = 0, avg_fold = 0;
        uint32_t fb_any = 0;
        for (int s = 0; s < 4; s++) {
            ArSccPlan ps;
            ar_scc_compile_scene(&ps, 1280.0f, 800.0f, scrolls[s], full_flags, AR_SCC_FMT_RGBA8);
            avg_out    += ps.op_count;
            avg_pruned += ps.pruned_count;
            avg_id     += ps.identity_elim_count;
            avg_occ    += ps.occluded_count;
            avg_flat   += ps.flattened_count;
            avg_fold   += ps.folded_count;
            if (ps.has_unsupported) fb_any = 1;
        }

        const char *base = strrchr(argv[i], '/');
        base = base ? (base + 1) : argv[i];
        printf("  {\"file\":\"%s\",\"content_h\":%.1f,\"total_items\":%u,"
               "\"rects\":%u,\"texts\":%u,\"images\":%u,\"groups\":%u,"
               "\"gpu_eligible\":%s,\"fallback_reason\":%u,"
               "\"avg_out_ops\":%.1f,\"avg_pruned\":%.1f,\"avg_id_elim\":%.1f,"
               "\"avg_occluded\":%.1f,\"avg_flattened\":%.1f,\"avg_folded\":%.1f,"
               "\"eligible_groups_y0\":%u,\"txt_y0\":%u,\"img_y0\":%u,"
               "\"configC_compile_cpu_us\":%.2f,\"configD_compile_cpu_us\":%.2f,"
               "\"configD_hits\":%u,\"configD_misses\":%u,\"configD_evicts\":%u,\"configD_max_bytes\":%llu}%s\n",
               base, content_h, total_items,
               n_rect, n_text, n_img, n_grp,
               fb_any ? "false" : "true", p0.fallback_reason,
               avg_out / 4.0, avg_pruned / 4.0, avg_id / 4.0,
               avg_occ / 4.0, avg_flat / 4.0, avg_fold / 4.0,
               p0.eligible_group_count, p0.unsupported_text_count, p0.unsupported_image_count,
               c_cpu_sum / 20.0, d_cpu_sum / 20.0,
               d_hits, d_misses, d_evicts, (unsigned long long)d_max_bytes,
               (i + 1 < argc) ? "," : "");
        free(buf);
    }
    printf("]\n");
    goose_exit();
    return 0;
}
