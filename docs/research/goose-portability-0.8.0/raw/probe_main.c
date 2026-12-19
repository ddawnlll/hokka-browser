/* Goose Portability Gate probe host for Hokka core (v0.8.0 investigation).
 *
 * WHY
 *   Runs actual Hokka Goose core code (HTML parser/tokenizer, DOM, CSS, layout,
 *   Scene IR, Semantic IR, resource ledger) on each cross-compiled target and
 *   prints deterministic, machine-comparable fields: FNV-1a hashes of the
 *   scene/semantic/ledger JSON, counts, content height bits, restyle hash and
 *   process address-space/RSS facts. Also supplies the two leaf C functions
 *   the Hokka core calls through Goose `extern fn` (the C FFI path).
 *
 * WHAT
 *   Compile with the target C compiler together with the target's generated
 *   hokka_core.c (from `goose --standalone --header`); run under qemu-user or
 *   natively: ./probe <fixture.html>.
 *
 * WHERE
 *   Scratch investigation harness; not part of the Hokka repository.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#ifndef _WIN32
#include <sys/resource.h>
#endif
#include "hokka_core.h"

static uint64_t g_measure_calls = 0;

/* Deterministic stub for core/shaper.c's HarfBuzz/CoreText leaf: width from
 * UTF-8 codepoint count, scaled by the requested font attributes. Never
 * re-enters Goose (Y8); the real leaf is only needed for pixel-exact text. */
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    (void)font_family;
    (void)ff_len;
    g_measure_calls++;
    int64_t n = 0;
    for (int64_t i = 0; i < len; i++) {
        if ((utf8[i] & 0xC0) != 0x80) n++;
    }
    float adv = is_mono ? 0.6f : 0.5f;
    if (font_weight >= 600) adv *= 1.05f;
    if (is_italic) adv *= 0.98f;
    return (float)n * font_size * adv;
}

/* Deterministic-enough monotonic clock for stage timings: core only uses it
 * for the stage_timings struct. clock() is C89 and available everywhere. */
double hokka_monotonic_us(void) {
    return (double)clock() * (1000000.0 / (double)CLOCKS_PER_SEC);
}

static uint64_t fnv1a(const uint8_t *p, size_t n) {
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static long long ledger_text_css(const uint8_t *j, int64_t n) {
    char buf[8192];
    size_t m = (size_t)n < sizeof(buf) - 1 ? (size_t)n : sizeof(buf) - 1;
    memcpy(buf, j, m);
    buf[m] = 0;
    const char *key = "\"core_text_css_bytes\": ";
    const char *k = strstr(buf, key);
    return k ? atoll(k + strlen(key)) : -1;
}

#ifndef _WIN32
static long read_status_field(const char *key) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long v = -1;
    size_t kl = strlen(key);
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, key, kl) == 0) {
            v = atol(line + kl);
            break;
        }
    }
    fclose(f);
    return v;
}
#else
static long read_status_field(const char *key) { (void)key; return -1; }
#endif

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("usage: %s fixture.html\n", argv[0]);
        return 2;
    }
    clock_t t0 = clock();
    goose_init(argc, argv);

    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        printf("PROBE fail reason=cannot_open_fixture\n");
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long flen = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *src = (uint8_t *)malloc((size_t)flen);
    if (!src || fread(src, 1, (size_t)flen, f) != (size_t)flen) {
        printf("PROBE fail reason=cannot_read_fixture\n");
        return 1;
    }
    fclose(f);

    uint32_t loaded = hokka_load_html((sl_u8){src, flen}, 1200.0f);
    int64_t sn = 0, mn = 0, ln = 0;
    const uint8_t *scene = hokka_scene_json(&sn);
    if (argc > 2) {
        FILE *df = fopen(argv[2], "wb");
        if (df) { fwrite(scene, 1, (size_t)sn, df); fclose(df); }
    }
    uint64_t scene_h = fnv1a(scene, (size_t)sn);
    const uint8_t *led0 = hokka_ledger_json(&ln);
    long long css_before = ledger_text_css(led0, ln);
    const uint8_t *sem = hokka_semantic_json(&mn);
    uint64_t sem_h = fnv1a(sem, (size_t)mn);
    const uint8_t *led = hokka_ledger_json(&ln);
    uint64_t led_h = fnv1a(led, (size_t)ln);

    uint32_t items = hokka_scene_count();
    uint32_t dom_nodes = hokka_dom_node_count();
    uint32_t styles = hokka_style_count();
    uint32_t semantic_items = hokka_semantic_count();
    float ch = hokka_content_height();
    uint32_t ch_bits = 0;
    memcpy(&ch_bits, &ch, sizeof ch_bits);

    /* Restyle path: alternate viewport widths so css_compute_styles and
     * layout_document run repeatedly (exercises reclaim/trim). */
    for (int i = 0; i < 10; i++) {
        hokka_recompute_and_layout((i % 2 == 0) ? 1200.0f : 1199.0f);
    }
    hokka_recompute_and_layout(1200.0f);
    hokka_recompute_and_layout(1200.0f);
    scene = hokka_scene_json(&sn);
    uint64_t restyle_h = fnv1a(scene, (size_t)sn);
    led = hokka_ledger_json(&ln);
    long long css_after = ledger_text_css(led, ln);
    uint64_t led_h2 = fnv1a(led, (size_t)ln);

    unsigned short one = 1;
    int is_le = ((uint8_t *)&one)[0] == 1;
    long maxrss_kb = -1;
#ifndef _WIN32
    struct rusage ru;
    memset(&ru, 0, sizeof ru);
    getrusage(RUSAGE_SELF, &ru);
    maxrss_kb = ru.ru_maxrss;
#endif
    long vmpeak = read_status_field("VmPeak:");
    long vmhwm = read_status_field("VmHWM:");
    long vmsize = read_status_field("VmSize:");
    double wall_ms = (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;

    printf("PROBE ok ptr_bytes=%d sl_bytes=%d le=%d loaded=%u items=%u dom=%u styles=%u sem=%u "
           "scene_items=%u scene_bytes=%lld semantic_bytes=%lld content_h_bits=%08x "
           "scene_hash=%016llx restyle_hash=%016llx sem_hash=%016llx led_hash=%016llx led_hash2=%016llx "
           "text_css_before=%lld text_css_after=%lld measure_calls=%llu maxrss_kb=%ld vmpeak_kb=%ld vmhwm_kb=%ld vmsize_kb=%ld wall_ms=%.0f\n",
           (int)sizeof(void *), (int)sizeof(sl_u8), is_le, loaded, items, dom_nodes, styles, semantic_items,
           (unsigned)hokka_scene_count(), (long long)sn, (long long)mn, ch_bits,
           (unsigned long long)scene_h, (unsigned long long)restyle_h, (unsigned long long)sem_h,
           (unsigned long long)led_h, (unsigned long long)led_h2,
           css_before, css_after, (unsigned long long)g_measure_calls, maxrss_kb,
           vmpeak, vmhwm, vmsize, wall_ms);
    fflush(stdout);
    free(src);
    return 0;
}
