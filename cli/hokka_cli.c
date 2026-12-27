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
//     --sandbox-probe                    Check filesystem denials in this process only
//     --dom <file>                       Print Indexed DOM tree
//     --scene <file> [--width N]         Print Scene IR JSON
//     --semantic <file> [--js|--no-js]   Print Semantic IR JSON (scripts off by default)
//     --render-ppm <file> <out.ppm> [--width N --height N]
//                                        Rasterize Scene IR to P6 PPM
//     --bench <file> [--width N]         Measure parse/layout/semantic & RSS
//     --image-mem <file> [--dpr N --ppm-out out.ppm]
//                        [--dump-decoded out.ppm] [--no-sized-decode]
//                                        Attribute image residency, transient
//                                        peaks and display-sized decode
//
// WHERE
//   hokka CLI (this file) ──calls──▶ hokka_* exports (build/libhokka_core.a)
//
// INVARIANTS
//   - Calls goose_init() once on startup and goose_exit() before exit.
//   - Returns nonzero exit codes on bad flags, I/O errors, or empty loads.
//   - On POSIX, batch inputs and PPM outputs never wait for a FIFO peer.
//   - Literal file paths survive broker URL decoding without changing targets.
//   - Never duplicates parsing, layout, or semantic logic outside Goose.
//
// MONOGRAPH   [M:Y8] [M:I8] [M:I9] [M:M1c] [M:0.5.2§10d]
// ============================================================================

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>

#ifdef __APPLE__
#include <mach/mach.h>
#include <sandbox.h>
#endif
#ifdef __linux__
#if __has_include(<linux/landlock.h>)
#include <linux/landlock.h>
#endif
#include <sys/prctl.h>
#include <sys/syscall.h>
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
#include "hokka_js_abi.h"
#include "hokka_v8.h"  // hokka_whatwg_url_resolve only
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

static uint64_t current_mem_kib(void);

// OS memory detail: RSS plus PSS/private where the platform exposes them.
typedef struct {
    uint64_t rss_kib;
    uint64_t pss_kib;
    uint64_t private_kib;
} HokkaMemDetail;

// Reads RSS/PSS/private for the current process. Linux uses statm + smaps_rollup;
// macOS uses phys_footprint (PSS is not exposed without root).
static void read_mem_detail(HokkaMemDetail *out) {
    memset(out, 0, sizeof(*out));
    out->rss_kib = current_mem_kib();
    out->pss_kib = out->rss_kib;
    out->private_kib = out->rss_kib;
#ifdef __linux__
    FILE *f = fopen("/proc/self/smaps_rollup", "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "Rss:", 4) == 0) {
            out->rss_kib = strtoull(line + 4, NULL, 10);
        } else if (strncmp(line, "Pss:", 4) == 0) {
            out->pss_kib = strtoull(line + 4, NULL, 10);
        } else if (strncmp(line, "Private_Clean:", 14) == 0 ||
                   strncmp(line, "Private_Dirty:", 14) == 0) {
            out->private_kib += strtoull(line + 14, NULL, 10);
        }
    }
    fclose(f);
#endif
}

#define HOKKA_MEM_SAMPLES 2048

// High-frequency sampler used by --image-mem to capture transient decode peaks,
// not only the post-load steady state.
typedef struct {
    double t0_us;
    double at_us[HOKKA_MEM_SAMPLES];
    HokkaMemDetail mem[HOKKA_MEM_SAMPLES];
    HokkaImageStats img[HOKKA_MEM_SAMPLES];
    const char *phase[HOKKA_MEM_SAMPLES];
    uint32_t sample_jobs_total[HOKKA_MEM_SAMPLES];
    uint32_t sample_jobs_done[HOKKA_MEM_SAMPLES];
    int count;
    volatile int stop;
    _Atomic(const char *) current_phase;
    _Atomic uint32_t jobs_total;
    _Atomic uint32_t jobs_done;
    pthread_t thread;
    int running;
} HokkaMemSampler;

static HokkaMemSampler *g_active_sampler = NULL;

// Sets the phase label attached to subsequent samples. Static literals only.
static void sampler_mark(HokkaMemSampler *s, const char *phase) {
    if (s) atomic_store_explicit(&s->current_phase, phase, memory_order_relaxed);
}

// Samples RSS/PSS/private and the image ledger until stopped.
static void *mem_sampler_main(void *arg) {
    HokkaMemSampler *s = (HokkaMemSampler *)arg;
    while (!s->stop && s->count < HOKKA_MEM_SAMPLES) {
        int i = s->count;
        s->at_us[i] = now_us() - s->t0_us;
        read_mem_detail(&s->mem[i]);
        hokka_image_stats(&s->img[i]);
        s->phase[i] = atomic_load_explicit(&s->current_phase, memory_order_relaxed);
        s->sample_jobs_total[i] =
            atomic_load_explicit(&s->jobs_total, memory_order_relaxed);
        s->sample_jobs_done[i] =
            atomic_load_explicit(&s->jobs_done, memory_order_relaxed);
        s->count = i + 1;
        struct timespec ts = {0, 2 * 1000 * 1000};  // 2 ms
        nanosleep(&ts, NULL);
    }
    return NULL;
}

// Starts the sampler thread; falls back to a single synchronous sample.
static void sampler_start(HokkaMemSampler *s) {
    memset(s, 0, sizeof(*s));
    s->t0_us = now_us();
    atomic_store_explicit(&s->current_phase, "start", memory_order_relaxed);
    if (pthread_create(&s->thread, NULL, mem_sampler_main, s) == 0) {
        s->running = 1;
    } else {
        s->at_us[0] = 0.0;
        read_mem_detail(&s->mem[0]);
        hokka_image_stats(&s->img[0]);
        s->phase[0] = "start";
        s->count = 1;
    }
}

// Stops the sampler thread and joins it.
static void sampler_stop(HokkaMemSampler *s) {
    s->stop = 1;
    if (s->running) pthread_join(s->thread, NULL);
    s->running = 0;
}

// Per-image attribution captured during the single image fetch/decode loop.
typedef struct {
    int64_t encoded_bytes;
    double decode_us;
    uint32_t img_id;
    uint32_t nat_w;
    uint32_t nat_h;
    uint32_t decoded_w;
    uint32_t decoded_h;
    uint64_t decoded_bytes;
    int failed;
    int scene_items;
    float x;
    float y;
    float w;
    float h;
    int onscreen;
} HokkaImageRow;

#define HOKKA_IMAGE_ROWS 256
static HokkaImageRow g_img_rows[HOKKA_IMAGE_ROWS];
static uint32_t g_img_row_count = 0;

// Encoded bytes retained for eviction/re-decode; bounded by the corpus size.
typedef struct {
    uint8_t *data;
    size_t len;
} HokkaImageSource;
static HokkaImageSource g_img_sources[HOKKA_IMAGE_ROWS];
static size_t g_img_source_bytes = 0;

// Residency sweep counters for #128 evidence.
typedef struct {
    uint32_t cycles;
    uint32_t steps;
    uint32_t evictions;
    uint32_t redecodes;
    uint32_t missing_visible;
    uint64_t resident_min;
    uint64_t resident_max;
} HokkaResidencySummary;
static HokkaResidencySummary g_residency;

// Releases the retained encoded sources from a previous load.
static void free_image_sources(void) {
    for (uint32_t i = 0; i < HOKKA_IMAGE_ROWS; i++) {
        free(g_img_sources[i].data);
        g_img_sources[i].data = NULL;
        g_img_sources[i].len = 0;
    }
    g_img_source_bytes = 0;
}
static int g_capture_images = 0;
static uint32_t g_jobs_total = 0;
static uint32_t g_jobs_pending_peak = 0;
static uint32_t g_jobs_failed = 0;
// #127 display-sized decode is the default; the judge can force intrinsic
// decode in the same binary for a before/after comparator.
static int g_sized_decode = 1;

// Batch framing requires a seekable file. Check the opened file, not its path.
static FILE *open_batch_input(const char *path) {
#ifdef O_NONBLOCK
    int descriptor = open(path, O_RDONLY | O_NONBLOCK);
    if (descriptor < 0) return NULL;
    struct stat input;
    if (fstat(descriptor, &input) != 0 || !S_ISREG(input.st_mode)) {
        close(descriptor);
        return NULL;
    }
    FILE *stream = fdopen(descriptor, "rb");
    if (!stream) close(descriptor);
    return stream;
#else
    return fopen(path, "rb");
#endif
}

// Fail instead of waiting indefinitely for a missing or stalled FIFO reader.
static FILE *open_ppm_output(const char *path) {
#ifdef O_NONBLOCK
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NONBLOCK, 0666);
    if (descriptor < 0) return NULL;
    FILE *stream = fdopen(descriptor, "wb");
    if (!stream) close(descriptor);
    return stream;
#else
    return fopen(path, "wb");
#endif
}

// Writes one decoded RGBA buffer as a binary PPM for visual comparison.
static int write_rgba_ppm(const char *path, const uint8_t *rgba, uint32_t w, uint32_t h) {
    if (!path || !rgba || w == 0 || h == 0) return 0;
    FILE *f = open_ppm_output(path);
    if (!f) return 0;
    int ok = fprintf(f, "P6\n%u %u\n255\n", w, h) > 0;
    for (size_t i = 0; ok && i < (size_t)w * h; i++) {
        ok = fputc(rgba[i * 4 + 0], f) != EOF &&
             fputc(rgba[i * 4 + 1], f) != EOF &&
             fputc(rgba[i * 4 + 2], f) != EOF;
    }
    return fclose(f) == 0 && ok;
}

// Joins adopted image ids to their Scene IR boxes and initial-viewport visibility.
static void capture_image_geometry(int viewport_w, int viewport_h) {
    uint32_t n = hokka_scene_count();
    for (uint32_t i = 0; i < n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g != SCENE_IMAGE || it.img_id_g == 0) continue;
        for (uint32_t r = 0; r < g_img_row_count; r++) {
            HokkaImageRow *row = &g_img_rows[r];
            if (row->img_id != it.img_id_g) continue;
            if (row->scene_items == 0) {
                row->x = it.x_g;
                row->y = it.y_g;
                row->w = it.w_g;
                row->h = it.h_g;
            }
            row->scene_items += 1;
            if (it.x_g < (float)viewport_w && it.y_g < (float)viewport_h &&
                it.x_g + it.w_g > 0.0f && it.y_g + it.h_g > 0.0f) {
                row->onscreen = 1;
            }
            break;
        }
    }
}

// True when any Scene IR image item for `img_id` intersects the viewport band.
static int image_is_visible(uint32_t img_id, float view_top, float view_bottom) {
    uint32_t n = hokka_scene_count();
    for (uint32_t i = 0; i < n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g != SCENE_IMAGE || it.img_id_g != img_id) continue;
        float top = it.y_g;
        float bottom = it.y_g + it.h_g;
        if (bottom >= view_top && top <= view_bottom) return 1;
    }
    return 0;
}

// Evicts offscreen residents and refills visible evicted slots from the
// retained encoded source. #128 policy: visible + margin stays resident.
static void residency_apply(float scroll_y, float view_h, float margin) {
    float top = scroll_y - margin;
    float bottom = scroll_y + view_h + margin;
    if (top < 0.0f) top = 0.0f;
    for (uint32_t r = 0; r < g_img_row_count; r++) {
        HokkaImageRow *row = &g_img_rows[r];
        if (row->img_id == 0 || row->failed) continue;
        uint32_t dw = 0, dh = 0;
        int resident = hokka_image_pixels(row->img_id, &dw, &dh) != NULL;
        if (image_is_visible(row->img_id, top, bottom)) {
            if (resident) continue;
            HokkaImageSource *src = &g_img_sources[r];
            if (!src->data || src->len == 0) { g_residency.missing_visible += 1; continue; }
            uint32_t tw = row->decoded_w ? row->decoded_w : row->nat_w;
            uint32_t th = row->decoded_h ? row->decoded_h : row->nat_h;
            uint32_t nw = 0, nh = 0;
            uint8_t *rgba = hokka_image_decode_rgba_sized(src->data, src->len, tw, th, &nw, &nh);
            if (!rgba) { g_residency.missing_visible += 1; continue; }
            if (hokka_image_replace_rgba(row->img_id, rgba, nw, nh)) {
                row->decoded_w = nw;
                row->decoded_h = nh;
                g_residency.redecodes += 1;
            } else {
#if defined(__APPLE__) || defined(_WIN32)
                hokka_image_release_reservation((size_t)nw * nh * 4);
#endif
                hokka_image_discard(rgba, nw, nh);
                g_residency.missing_visible += 1;
            }
        } else if (resident && hokka_image_evict(row->img_id)) {
            g_residency.evictions += 1;
        }
    }
    HokkaImageStats st;
    hokka_image_stats(&st);
    if (st.resident_bytes < g_residency.resident_min) g_residency.resident_min = st.resident_bytes;
    if (st.resident_bytes > g_residency.resident_max) g_residency.resident_max = st.resident_bytes;
    g_residency.steps += 1;
}

// Scrolls down and back up for `cycles`, applying the residency policy each step.
static void run_scroll_simulation(int cycles, float margin, float view_h) {
    float page_h = hokka_content_height();
    float max_y = page_h > view_h ? page_h - view_h : 0.0f;
    float step = view_h * 0.5f;
    if (step < 64.0f) step = 64.0f;
    g_residency.cycles = (uint32_t)cycles;
    g_residency.resident_min = UINT64_MAX;
    for (int c = 0; c < cycles; c++) {
        for (float y = 0.0f; y < max_y; y += step) residency_apply(y, view_h, margin);
        residency_apply(max_y, view_h, margin);
        for (float y = max_y; y > 0.0f; y -= step) residency_apply(y, view_h, margin);
        residency_apply(0.0f, view_h, margin);
    }
    if (g_residency.resident_min == UINT64_MAX) g_residency.resident_min = 0;
}

// Return the width of a non-ASCII UTF-8 scalar, or zero for malformed input.
// Stop at the first missing continuation so a truncated string stays in bounds.
static int json_scalar_width(const unsigned char *bytes) {
    unsigned char lead = bytes[0];
    if (lead < 0xc2 || lead > 0xf4) {
        return 0;
    }
    int width = lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
    for (int index = 1; index < width; index++) {
        if ((bytes[index] & 0xc0) != 0x80) {
            return 0;
        }
    }
    // Exclude overlong sequences, surrogates and values above U+10FFFF.
    if ((lead == 0xe0 && bytes[1] < 0xa0) || (lead == 0xed && bytes[1] >= 0xa0) ||
        (lead == 0xf0 && bytes[1] < 0x90) || (lead == 0xf4 && bytes[1] >= 0x90)) {
        return 0;
    }
    return width;
}

// Escape controls and replace malformed bytes in diagnostic strings, not paths on disk.
static void print_json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            fputc('\\', f);
            fputc(c, f);
        } else if (c == '\n') {
            fputs("\\n", f);
        } else if (c == '\r') {
            fputs("\\r", f);
        } else if (c == '\t') {
            fputs("\\t", f);
        } else if (c < 0x20) {
            fprintf(f, "\\u%04x", c);
        } else if (c >= 0x80) {
            int width = json_scalar_width((const unsigned char *)s);
            if (!width) {
                fputs("\\ufffd", f);
                continue;
            }
            fwrite(s, 1, (size_t)width, f);
            s += width - 1;
        } else {
            fputc(c, f);
        }
    }
    fputc('"', f);
}

// Emits the single image-memory ledger snapshot as JSON fields.
static void print_image_stats_json(const HokkaImageStats *s) {
    printf("{\"table_count\": %u, \"table_capacity\": %u, \"max_dimension\": %u, "
           "\"decode_count\": %u, \"decode_failures\": %u, \"budget_rejections\": %u, "
           "\"resident_bytes\": %llu, \"resident_peak_bytes\": %llu, "
           "\"inflight_bytes\": %llu, \"inflight_peak_bytes\": %llu, "
           "\"owned_peak_bytes\": %llu, \"total_decoded_bytes\": %llu, "
           "\"total_encoded_bytes\": %llu, \"reserved_bytes\": %llu, "
           "\"budget_bytes\": %llu}",
           s->table_count, s->table_capacity, s->max_dimension,
           s->decode_count, s->decode_failures, s->budget_rejections,
           (unsigned long long)s->resident_bytes,
           (unsigned long long)s->resident_peak_bytes,
           (unsigned long long)s->inflight_bytes,
           (unsigned long long)s->inflight_peak_bytes,
           (unsigned long long)s->owned_peak_bytes,
           (unsigned long long)s->total_decoded_bytes,
           (unsigned long long)s->total_encoded_bytes,
           (unsigned long long)s->reserved_bytes,
           (unsigned long long)s->budget_bytes);
}

// Emits per-image attribution collected during the load.
static void print_images_json(void) {
    printf("[");
    for (uint32_t i = 0; i < g_img_row_count; i++) {
        const HokkaImageRow *row = &g_img_rows[i];
        int64_t slen = 0;
        const uint8_t *src = hokka_image_src(i, &slen);
        char src_buf[512];
        size_t n = (src && slen > 0) ? (size_t)slen : 0;
        if (n >= sizeof(src_buf)) n = sizeof(src_buf) - 1;
        if (n) memcpy(src_buf, src, n);
        src_buf[n] = 0;
        if (i) printf(",");
        printf("\n    {\"index\": %u, \"src\": ", i);
        print_json_string(stdout, src_buf);
        printf(", \"encoded_bytes\": %lld, \"decode_us\": %.1f, \"img_id\": %u, "
               "\"nat_w\": %u, \"nat_h\": %u, \"decoded_w\": %u, \"decoded_h\": %u, "
               "\"decoded_bytes\": %llu, \"failed\": %s, \"scene_items\": %d, "
               "\"display\": {\"x\": %.1f, \"y\": %.1f, \"w\": %.1f, \"h\": %.1f}, "
               "\"onscreen\": %s}",
               (long long)row->encoded_bytes, row->decode_us, row->img_id,
               row->nat_w, row->nat_h, row->decoded_w, row->decoded_h,
               (unsigned long long)row->decoded_bytes,
               row->failed ? "true" : "false", row->scene_items,
               row->x, row->y, row->w, row->h,
               row->onscreen ? "true" : "false");
    }
    printf("\n  ]");
}

// Emits the sampled RSS/PSS/private and ledger time series.
static void print_samples_json(const HokkaMemSampler *s) {
    printf("[");
    for (int i = 0; i < s->count; i++) {
        const HokkaMemDetail *m = &s->mem[i];
        const HokkaImageStats *im = &s->img[i];
        if (i) printf(",");
        printf("\n    {\"t_ms\": %.3f, \"phase\": ", s->at_us[i] / 1000.0);
        print_json_string(stdout, s->phase[i] ? s->phase[i] : "unknown");
        uint32_t jobs_total = s->sample_jobs_total[i];
        uint32_t jobs_done = s->sample_jobs_done[i];
        printf(", \"rss_kib\": %llu, \"pss_kib\": %llu, \"private_kib\": %llu, "
               "\"resident_bytes\": %llu, \"inflight_bytes\": %llu, "
               "\"owned_bytes\": %llu, \"table_count\": %u, \"decode_count\": %u, "
               "\"budget_rejections\": %u, \"jobs_total\": %u, \"jobs_pending\": %u}",
               (unsigned long long)m->rss_kib,
               (unsigned long long)m->pss_kib,
               (unsigned long long)m->private_kib,
               (unsigned long long)im->resident_bytes,
               (unsigned long long)im->inflight_bytes,
               (unsigned long long)(im->resident_bytes + im->inflight_bytes),
               im->table_count, im->decode_count, im->budget_rejections,
               jobs_total, jobs_total > jobs_done ? jobs_total - jobs_done : 0);
    }
    printf("\n  ]");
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
        // Round the combined channel once; truncation darkens translucent layers.
        rgb[idx]     = (uint8_t)((r * a + rgb[idx]     * (255 - a) + 127) / 255);
        rgb[idx + 1] = (uint8_t)((g * a + rgb[idx + 1] * (255 - a) + 127) / 255);
        rgb[idx + 2] = (uint8_t)((b * a + rgb[idx + 2] * (255 - a) + 127) / 255);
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
    size_t pixel_bytes = (size_t)W * (size_t)H * 3;
    uint8_t *rgb = (uint8_t *)malloc(pixel_bytes);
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
            float r = it.radius_g;
            float max_r = (it.w_g < it.h_g ? it.w_g : it.h_g) * 0.5f;
            if (r > max_r) r = max_r;
            if (r < 0.0f) r = 0.0f;
            int x0 = (int)it.x_g, y0 = (int)it.y_g;
            int x1 = (int)(it.x_g + it.w_g + 0.5f), y1 = (int)(it.y_g + it.h_g + 0.5f);
            if (r <= 0.5f) {
                if (it.color_g != 0) {
                    for (int y = y0; y < y1; y++)
                        for (int x = x0; x < x1; x++)
                            put_px_clipped(rgb, W, H, x, y, it.color_g, &it);
                }
                if (it.border_width_g > 0.0f && it.border_color_g != 0) {
                    int bw = (int)it.border_width_g;
                    if (bw < 1) bw = 1;
                    for (int y = y0; y < y1; y++)
                        for (int x = x0; x < x1; x++)
                            if (x < x0 + bw || x >= x1 - bw || y < y0 + bw || y >= y1 - bw)
                                put_px_clipped(rgb, W, H, x, y, it.border_color_g, &it);
                }
            } else {
                float cx = it.x_g + it.w_g * 0.5f, cy = it.y_g + it.h_g * 0.5f;
                float hx = it.w_g * 0.5f - r, hy = it.h_g * 0.5f - r;
                float bw = it.border_width_g;
                for (int y = y0; y < y1; y++) {
                    float dy = fabsf(((float)y + 0.5f) - cy) - hy;
                    if (dy < 0.0f) dy = 0.0f;
                    for (int x = x0; x < x1; x++) {
                        float dx = fabsf(((float)x + 0.5f) - cx) - hx;
                        if (dx < 0.0f) dx = 0.0f;
                        float dist = sqrtf(dx * dx + dy * dy) - r;
                        if (dist > 0.5f) continue;
                        uint32_t col = it.color_g;
                        if (bw > 0.0f && it.border_color_g != 0 && dist > -bw) {
                            col = it.border_color_g;
                        }
                        if (col != 0) put_px_clipped(rgb, W, H, x, y, col, &it);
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
                    if (sx0 < 0) sx0 = 0;
                    if (sy0 < 0) sy0 = 0;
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

    FILE *f = open_ppm_output(out_path);
    if (!f) { free(rgb); return 1; }
    int written = fprintf(f, "P6\n%d %d\n255\n", W, H) > 0 &&
                  fwrite(rgb, 1, pixel_bytes, f) == pixel_bytes;
    int closed = fclose(f) == 0;
    free(rgb);
    return !written || !closed;
}

// Catch identical names before creation and existing aliases (including hard links).
static int paths_collide(const char *first, const char *second) {
    if (!first || !second) return 0;
    if (strcmp(first, second) == 0) return 1;

    struct stat first_file, second_file;
    return stat(first, &first_file) == 0 && stat(second, &second_file) == 0 &&
           first_file.st_dev == second_file.st_dev && first_file.st_ino == second_file.st_ino;
}

// Reject empty values and switches such as --no-js before loading the target.
static int has_text_argument(const char *text) {
    return text != NULL && *text != '\0' && strncmp(text, "--", 2) != 0;
}

// Reject malformed or out-of-range integers before narrowing to int.
static int parse_bounded_int(const char *text, int minimum, int maximum, int *value) {
    char *end;
    errno = 0;
    long requested = strtol(text, &end, 10);
    if (errno || end == text || *end != '\0' || requested < minimum || requested > maximum) {
        fprintf(stderr, "error: expected integer in %d..%d\n", minimum, maximum);
        return 0;
    }
    *value = (int)requested;
    return 1;
}

// Parse at engine precision so overflow cannot slip through a narrowing cast.
static int parse_finite_float(const char *text, float *value) {
    char *end;
    errno = 0;
    float requested = strtof(text, &end);
    if (errno || end == text || *end != '\0' || !isfinite(requested)) {
        return 0;
    }
    *value = requested;
    return 1;
}

static void print_usage(void) {
    fprintf(stderr,
        "Hokka headless CLI (Goose core + libcurl network broker)\n"
        "Usage:\n"
        "  hokka --dom <file-or-url> [--public-net]\n"
        "  hokka --scene <file-or-url> [--width N] [--public-net]\n"
        "  hokka --semantic <file-or-url> [--js|--no-js] [--public-net]\n"
        "  hokka --render-ppm <file-or-url> <out.ppm> [--width N --height N]\n"
        "  hokka --hit-test <file-or-url> <x> <y> [--width N]\n"
        "  hokka --resolve <base-url> <rel-url>\n"
        "  hokka --bench <file-or-url> [--width N]\n"
        "  hokka --image-mem <file-or-url> [--width N --height N --dpr N --ppm-out out.ppm]\n"
        "        [--no-sized-decode] [--scroll-sim N] [--scroll-margin PX]\n"
        "  hokka --bench-full <file-or-url> [--width N --height N --runs N] [--js|--no-js]\n"
        "  hokka inspect <sayfa|konsol|kod|ag|ağ|zaman|bellek|depo|sahne|denetim> <file-or-url>\n"
        "                [--seç <id>] [--düzey <lvl>] [--width N] [--js|--no-js] [--json] [--public-net]\n");
}

#ifdef HOKKA_WITH_V8
static HokkaNetPolicy g_v8_net_policy = HOKKA_NET_LOCAL_ONLY;

// Bridges V8 ES module / fetch() requests to the central libcurl net_broker [M:M2] [M:M3].
static void cli_v8_fetch(const char *method, const char *url,
                         const char *req_headers, const uint8_t *body, size_t body_len,
                         int32_t redirect_mode, HokkaJsFetchResp *out) {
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

static void cli_v8_fetch_free(HokkaJsFetchResp *resp) {
    if (!resp) return;
    free(resp->body);
    free(resp->final_url);
    free(resp->content_type);
    free(resp->resp_headers);
    memset(resp, 0, sizeof(*resp));
}
#endif

// Keep separators and unreserved ASCII; even non-UTF-8 paths must yield valid JSON.
// Return the URL length or -1 if the complete URL and terminator do not fit.
static int format_file_url(char *url, size_t capacity, const char *path) {
    static const char prefix[] = "file://";
    static const char hex[] = "0123456789ABCDEF";
    size_t length = sizeof(prefix) - 1;
    if (capacity <= length) {
        return -1;
    }
    memcpy(url, prefix, length);
    while (*path) {
        unsigned char byte = (unsigned char)*path++;
        int escape = !((byte >= 'a' && byte <= 'z') ||
                       (byte >= 'A' && byte <= 'Z') ||
                       (byte >= '0' && byte <= '9') || strchr("/-._~", byte));
        if (capacity - length <= (escape ? 3u : 1u)) {
            return -1;
        }
        if (escape) {
            url[length++] = '%';
            url[length++] = hex[byte >> 4];
            url[length++] = hex[byte & 15];
        } else {
            url[length++] = (char)byte;
        }
    }
    url[length] = '\0';
    return (int)length;
}

// Only a colon before the first slash can introduce a URL scheme.
static int target_is_path(const char *target) {
    return target[strcspn(target, "/:")] != ':';
}

// Loads a local path or URL through the network broker, then fetches any
// external <link rel="stylesheet"> and <script src> resources via hokka_url_resolve [M:M2].
static int load_target_with_resources(const char *target, float width, HokkaNetPolicy policy,
                                      int fetch_scripts, HokkaDevTools *dt, float dpr,
                                      char *base_url, size_t base_cap,
                                      size_t *out_bytes, double *out_load_us, uint32_t *out_scene_n) {
    char url_buf[4096];
    const char *fetch_url = target;
    if (target_is_path(target)) {
        char *resolved = realpath(target, NULL);
        int length = format_file_url(url_buf, sizeof(url_buf), resolved ? resolved : target);
        free(resolved);
        // A truncated path can name a different, existing file.
        if (length < 0) {
            fprintf(stderr, "error: local file URL too long\n");
            return 1;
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
        fprintf(stderr, "error: fetch failed for %s: %s\n",
                hokka_net_diagnostic_url(target), doc.error);
        hokka_net_free(&doc);
        return 1;
    }

    int base_length;
    if (doc.final_url && strncmp(doc.final_url, "http", 4) == 0) {
        base_length = snprintf(base_url, base_cap, "%s", doc.final_url);
    } else if (doc.final_url && doc.final_url[0] == '/') {
        base_length = format_file_url(base_url, base_cap, doc.final_url);
    } else {
        base_length = snprintf(base_url, base_cap, "%s", fetch_url);
    }
    if (base_length < 0 || (size_t)base_length >= base_cap) {
        fprintf(stderr, "error: document base URL too long\n");
        hokka_net_free(&doc);
        return 1;
    }

    sl_u8 src = { doc.data, (int64_t)doc.len };
    double t0 = now_us();
    free_image_sources();
    hokka_image_clear_all();
    if (doc.content_type && doc.content_type[0]) {
        sl_u8 ct = { (uint8_t *)doc.content_type, (int64_t)strlen(doc.content_type) };
        hokka_set_doc_charset(ct);
    }
    hokka_set_js_enabled(fetch_scripts ? 1 : 0);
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
    if (g_capture_images) {
        memset(g_img_rows, 0, sizeof(g_img_rows));
        g_img_row_count = img_n < HOKKA_IMAGE_ROWS ? img_n : HOKKA_IMAGE_ROWS;
        g_jobs_total = img_n;
        g_jobs_pending_peak = img_n;
        g_jobs_failed = 0;
        if (g_active_sampler) {
            atomic_store_explicit(&g_active_sampler->jobs_total, img_n, memory_order_relaxed);
        }
    }
    sampler_mark(g_active_sampler, "decode");
    int loaded_any_img = 0;
    for (uint32_t i = 0; i < img_n; i++) {
        if (g_active_sampler) {
            atomic_store_explicit(&g_active_sampler->jobs_done, i, memory_order_relaxed);
        }
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) {
            hokka_image_set_meta(i, 0, 0, 0, 1);
            if (g_capture_images) {
                if (i < g_img_row_count) g_img_rows[i].failed = 1;
                g_jobs_failed += 1;
            }
            continue;
        }
        sl_u8 b_sl = { (uint8_t *)base_url, (int64_t)strlen(base_url) };
        sl_u8 r_sl = { (uint8_t *)isrc, ilen };
        int64_t rlen = 0;
        const uint8_t *res_u = hokka_url_resolve(b_sl, r_sl, &rlen);
        if (!res_u || rlen <= 0 || rlen >= 4095) {
            hokka_image_set_meta(i, 0, 0, 0, 1);
            if (g_capture_images) {
                if (i < g_img_row_count) g_img_rows[i].failed = 1;
                g_jobs_failed += 1;
            }
            continue;
        }
        char img_url[4096];
        memcpy(img_url, res_u, (size_t)rlen);
        img_url[rlen] = 0;
        double tif0 = now_us();
        HokkaFetchResult im = hokka_net_fetch(img_url, policy, NULL);
        g_trace.img_fetch_us += now_us() - tif0;
        if (im.ok && im.len > 0) {
            // Retain a bounded encoded copy so an evicted image can be refilled
            // without a network round trip (#128).
            if (g_capture_images && i < g_img_row_count &&
                g_img_source_bytes + im.len <= 32u * 1024u * 1024u) {
                uint8_t *copy = (uint8_t *)malloc(im.len);
                if (copy) {
                    memcpy(copy, im.data, im.len);
                    free(g_img_sources[i].data);
                    g_img_sources[i].data = copy;
                    g_img_sources[i].len = im.len;
                    g_img_source_bytes += im.len;
                }
            }
            uint32_t iw = 0, ih = 0, nw = 0, nh = 0;
            uint32_t tw = 0, th = 0;
            double tid0 = now_us();
            // Header probe is cheap; the CSS box + DPR picks the decode size.
            int probed = hokka_image_probe(im.data, im.len, &iw, &ih);
            if (probed && g_sized_decode) {
                uint64_t box = hokka_image_target_size(i, iw, ih, (float)width, dpr);
                tw = (uint32_t)(box >> 32);
                th = (uint32_t)(box & 0xffffffffu);
            }
            uint32_t iid = hokka_image_decode_bytes_sized(im.data, im.len, tw, th, &nw, &nh);
            g_trace.img_decode_us += now_us() - tid0;
            if (!probed) { iw = nw; ih = nh; }
            if (g_capture_images && i < g_img_row_count) {
                HokkaImageRow *row = &g_img_rows[i];
                row->encoded_bytes = (int64_t)im.len;
                row->decode_us = now_us() - tid0;
                row->img_id = iid;
                row->nat_w = iw;
                row->nat_h = ih;
                row->decoded_w = nw;
                row->decoded_h = nh;
                row->decoded_bytes = iid ? (uint64_t)nw * nh * 4 : 0;
                row->failed = iid ? 0 : 1;
            }
            if (iid > 0) {
                hokka_image_set_meta_decoded(i, iid, iw, ih, nw, nh, 0);
                loaded_any_img = 1;
            } else {
                hokka_image_set_meta(i, 0, 0, 0, 1);
                if (g_capture_images) {
                    if (i < g_img_row_count) g_img_rows[i].failed = 1;
                    g_jobs_failed += 1;
                }
            }
        } else {
            hokka_image_set_meta(i, 0, 0, 0, 1);
            if (g_capture_images && i < g_img_row_count) {
                g_img_rows[i].failed = 1;
            }
            if (g_capture_images) g_jobs_failed += 1;
        }
        hokka_net_free(&im);
    }
    if (g_active_sampler) {
        atomic_store_explicit(&g_active_sampler->jobs_done, img_n, memory_order_relaxed);
    }
    sampler_mark(g_active_sampler, "layout");
    if (loaded_any_img) {
        scene_n = hokka_layout(width);
    }
    sampler_mark(g_active_sampler, "load_done");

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

// An empty allowlist denies new file reads, writes and regular file creation.
// Only the disposable probe process opts in; this is not site isolation (#19).
#ifdef __linux__
static int restrict_probe_filesystem(void) {
#if defined(LANDLOCK_ACCESS_FS_READ_FILE) && defined(SYS_landlock_create_ruleset) && \
    defined(SYS_landlock_restrict_self)
    const struct landlock_ruleset_attr rules = {
        .handled_access_fs = LANDLOCK_ACCESS_FS_READ_FILE |
                             LANDLOCK_ACCESS_FS_WRITE_FILE | LANDLOCK_ACCESS_FS_MAKE_REG
    };
    int ruleset = syscall(SYS_landlock_create_ruleset, &rules, sizeof(rules), 0);
    if (ruleset < 0) {
        return 0;
    }
    int applied = prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 &&
                  syscall(SYS_landlock_restrict_self, ruleset, 0) == 0;
    close(ruleset);
    return applied;
#else
    return 0;
#endif
}
#endif

// Require an actual permission denial, not a missing file or exhausted descriptors.
static int probe_denied(const char *path, int flags) {
    int descriptor = open(path, flags, 0600);
    if (descriptor < 0) {
        return errno == EACCES || errno == EPERM;
    }
    close(descriptor);
    if (flags & O_CREAT) {
        unlink(path);
    }
    return 0;
}

// Check the URL line for short writes; main checks the final flush.
static int write_resolved_url(const void *url, size_t length) {
    return fwrite(url, 1, length, stdout) != length || fputc('\n', stdout) == EOF;
}

// Dispatch CLI commands; the sandbox probe exits before engine initialization.
static int run_cli(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "--sandbox-probe") == 0) {
        if (argc != 2) { print_usage(); return 2; }
        // Prove both operations work before applying policy [M:0.5.2§12.1].
        char temporary_path[] = "/tmp/hokka-probe-XXXXXX";
        int readable = open("/etc/passwd", O_RDONLY);
        if (readable < 0) {
            return 1;
        }
        close(readable);
        int writable = mkstemp(temporary_path);
        if (writable < 0) {
            return 1;
        }
        close(writable);
        if (unlink(temporary_path) != 0) {
            return 1;
        }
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
        sandbox_applied = restrict_probe_filesystem();
#endif
        int blocked_read_passwd = sandbox_applied && probe_denied("/etc/passwd", O_RDONLY);
        int blocked_write_tmp = sandbox_applied &&
            probe_denied(temporary_path, O_WRONLY | O_CREAT | O_EXCL);
        printf("{\"sandbox_applied\":%s,\"blocked_read_passwd\":%s,\"blocked_write_tmp\":%s}\n",
               sandbox_applied ? "true" : "false",
               blocked_read_passwd ? "true" : "false",
               blocked_write_tmp ? "true" : "false");
        return sandbox_applied && blocked_read_passwd && blocked_write_tmp ? 0 : 1;
    }

    if (argc < 3) {
        print_usage();
        return 2;
    }

    const char *mode = argv[1];
    if (strcmp(mode, "inspect") == 0) {
        if (!has_text_argument(argv[3])) {
            print_usage();
            return 2;
        }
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
            if ((strcmp(argv[i], "--se\xc3\xa7") == 0 || strcmp(argv[i], "--sec") == 0) &&
                has_text_argument(argv[i + 1])) {
                sel_id = argv[++i];
            } else if ((strcmp(argv[i], "--d\xc3\xbczey") == 0 || strcmp(argv[i], "--duzey") == 0) &&
                       has_text_argument(argv[i + 1])) {
                level_str = argv[++i];
            } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
                if (!parse_bounded_int(argv[++i], 1, INT_MAX, &width)) {
                    return 2;
                }
            } else if (strcmp(argv[i], "--js") == 0) {
                enable_js = 1;
            } else if (strcmp(argv[i], "--no-js") == 0) {
                enable_js = 0;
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
        int lrc = load_target_with_resources(target, (float)width, policy, enable_js, dt, 1.0f,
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
            hokka_js_init();  // engine starts only on --js [M:JS_ABI]
            hokka_js_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
            hokka_js_set_document_url(base_url, strlen(base_url));
            char jerr[256] = {0};
            if (hokka_js_run_document_scripts((float)width, 500, jerr, sizeof(jerr)) != 0 && jerr[0]) {
                hokka_devtools_add_log(dt, HOKKA_DT_LOG_ERROR, jerr, base_url, 0, NULL);
            }
#ifdef HOKKA_JS_HAS_DEVTOOLS
            // Ingest live V8 console, heap stats, and storage snapshots from host/hokka_js_abi.h:
            //   hokka_js_console_json, hokka_js_heap_stats, hokka_js_storage_json.
            {
                char v8buf[65536];
                size_t cn = hokka_js_console_json(v8buf, sizeof(v8buf));
                if (cn > 0) hokka_devtools_ingest_v8_console_json(dt, v8buf, cn);
                HokkaJsHeapStats hs;
                if (hokka_js_heap_stats(&hs) == 0) {
                    hokka_devtools_ingest_v8_heap_stats(dt, hs.total_heap_bytes, hs.used_heap_bytes,
                                                        hs.heap_limit_bytes, hs.external_memory_bytes,
                                                        hs.malloced_bytes, hs.peak_malloced_bytes);
                }
                size_t sn = hokka_js_storage_json(v8buf, sizeof(v8buf));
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
    // URL resolution takes URL strings, not a document path or batch file.
    if (strcmp(mode, "--resolve") != 0 && !has_text_argument(argv[2])) {
        print_usage();
        return 2;
    }
    if (strcmp(mode, "batch") == 0) {
        if (argc != 3) { print_usage(); return 2; }
        FILE *bf = open_batch_input(argv[2]);
        if (!bf) return 2;
        // A failed seek can leave the position at zero, like an empty batch.
        if (fseek(bf, 0, SEEK_END) != 0) {
            fclose(bf);
            return 2;
        }
        long flen = ftell(bf);
        if (flen < 0 || fseek(bf, 0, SEEK_SET) != 0) {
            fclose(bf);
            return 2;
        }
        uint8_t *raw = (uint8_t *)malloc((size_t)flen + 1);
        // Some virtual files report zero length but still return bytes.
        if (!raw || fread(raw, 1, (size_t)flen, bf) != (size_t)flen ||
            fgetc(bf) != EOF || ferror(bf)) {
            free(raw);
            fclose(bf);
            return 2;
        }
        fclose(bf);
        goose_init(argc, argv);
        long pos = 0;
        while (pos < flen) {
            long nl = pos;
            // Only the length-delimited payload may contain NUL bytes.
            while (nl < flen && raw[nl] != '\n' && raw[nl] != '\0') {
                nl++;
            }
            if (nl >= flen || raw[nl] != '\n' || nl - pos < 3) {
                free(raw);
                goose_exit();
                return 1;
            }
            long hlen = nl - pos;
            const uint8_t *hdr = raw + pos;
            pos = nl + 1;

            const uint8_t *last_bar = NULL;
            for (long i = hlen - 1; i >= 0; i--) {
                if (hdr[i] == '|') { last_bar = hdr + i; break; }
            }
            if (!last_bar) { free(raw); goose_exit(); return 1; }
            // Bound conversion to this header, even when the length is empty.
            raw[nl] = '\0';
            const char *length_text = (const char *)(last_bar + 1);
            char *length_end;
            errno = 0;
            long blen = strtol(length_text, &length_end, 10);
            if (*length_text < '0' || *length_text > '9' || errno != 0 ||
                length_end != (char *)(raw + nl) || blen > flen - pos) {
                free(raw);
                goose_exit();
                return 1;
            }
            const uint8_t *payload = raw + pos;
            pos += blen;
            if (hdr[0] == 'T' && hdr[1] == '|') {
                const uint8_t *p1 = (const uint8_t *)memchr(hdr + 2, '|', (size_t)(hlen - 2));
                if (!p1) { free(raw); goose_exit(); return 1; }
                const uint8_t *p2 = (const uint8_t *)memchr(p1 + 1, '|', (size_t)(hdr + hlen - (p1 + 1)));
                if (!p2 || p2 != last_bar) { free(raw); goose_exit(); return 1; }
                long st_len = p1 - (hdr + 2);
                uint32_t st_id = 0;
                int st_ok = 1;
                if (st_len == 4 && memcmp(hdr + 2, "data", 4) == 0) st_id = 0;
                else if (st_len == 6 && memcmp(hdr + 2, "rcdata", 6) == 0) st_id = 1;
                else if (st_len == 7 && memcmp(hdr + 2, "rawtext", 7) == 0) st_id = 2;
                else if (st_len == 6 && memcmp(hdr + 2, "script", 6) == 0) st_id = 3;
                else if (st_len == 9 && memcmp(hdr + 2, "plaintext", 9) == 0) st_id = 4;
                else if (st_len == 5 && memcmp(hdr + 2, "cdata", 5) == 0) st_id = 5;
                else st_ok = 0;
                if (!st_ok) {
                    // An unrecognized state is a malformed frame, not a per-case
                    // result: stop like every other bad header, keeping the
                    // completed records and exiting nonzero (#19).
                    free(raw); goose_exit(); return 1;
                } else {
                    sl_u8 src_sl = { (uint8_t *)payload, (int64_t)blen };
                    sl_u8 lt_sl = { (uint8_t *)(p1 + 1), (int64_t)(p2 - (p1 + 1)) };
                    int64_t tlen = 0;
                    const uint8_t *tout = hokka_html5lib_tokens(src_sl, st_id, lt_sl, &tlen);
                    if (tlen > 0) {
                        printf("{\"ok\":true,\"out\":");
                        fwrite(tout, 1, (size_t)tlen, stdout);
                        printf("}\n");
                    } else {
                        printf("{\"ok\":false,\"err\":\"TokenizerError\"}\n");
                    }
                }
            } else if (hdr[0] == 'D' && hdr[1] == '|' && last_bar == hdr + 3 &&
                       (hdr[2] == '0' || hdr[2] == '1')) {
                hokka_doc_reset();
                sl_u8 sl = { (uint8_t *)payload, (int64_t)blen };
                hokka_parse_html_only(sl);
                int64_t dlen = 0;
                const uint8_t *dump = hokka_html5lib_tree_dump(&dlen);
                printf("{\"ok\":true,\"out\":\"");
                for (int64_t j = 0; j < dlen; j++) {
                    uint8_t c = dump[j];
                    if (c == '"' || c == '\\') { fputc('\\', stdout); fputc(c, stdout); }
                    else if (c == '\n') fputs("\\n", stdout);
                    else if (c == '\r') fputs("\\r", stdout);
                    else if (c == '\t') fputs("\\t", stdout);
                    else if (c < 0x20) fprintf(stdout, "\\u%04x", (unsigned)c);
                    else fputc(c, stdout);
                }
                printf("\"}\n");
            } else {
                free(raw); goose_exit(); return 1;
            }
        }
        free(raw);
        goose_exit();
        return 0;
    }

    if (strcmp(mode, "--resolve") == 0) {
        if (argc != 4) { print_usage(); return 2; }
#ifdef HOKKA_WITH_V8
        char out[8192];
        size_t out_len = 0;
        if (hokka_whatwg_url_resolve(argv[2], strlen(argv[2]), argv[3], strlen(argv[3]),
                                     out, sizeof(out), &out_len) == 0) {
            return write_resolved_url(out, out_len);
        }
        return 1;
#else
        goose_init(argc, argv);
        sl_u8 b = { (uint8_t *)argv[2], (int64_t)strlen(argv[2]) };
        sl_u8 r = { (uint8_t *)argv[3], (int64_t)strlen(argv[3]) };
        int64_t len = 0;
        const uint8_t *out = hokka_url_resolve(b, r, &len);
        int status = write_resolved_url(out, (size_t)len);
        goose_exit();
        return status;
#endif
    }

    const char *html_path = argv[2];
    const char *ppm_out = NULL;
    const char *image_ppm_out = NULL;
    const char *dump_decoded_out = NULL;
    int scroll_cycles = 0;
    float scroll_margin = 128.0f;
    float dpr = 1.0f;
    float hit_x = 0.0f, hit_y = 0.0f;
    int width = 900;
    int height = 700;
    int enable_js = 0;
    HokkaNetPolicy policy = HOKKA_NET_LOCAL_ONLY;

    int is_wpt = (strcmp(mode, "--wpt") == 0);
    const int is_image_memory = strcmp(mode, "--image-mem") == 0;
    const int is_full_benchmark = strcmp(mode, "--bench-full") == 0;
    int argi = 3;
    int lifecycle_tabs = 0;
    int park_cycles = 100;
    int bench_runs = 20;
    if (strcmp(mode, "--render-ppm") == 0) {
        if (!has_text_argument(argv[3])) { print_usage(); return 2; }
        ppm_out = argv[3];
        argi = 4;
    } else if (strcmp(mode, "--hit-test") == 0) {
        if (argc < 5) { print_usage(); return 2; }
        if (!parse_finite_float(argv[3], &hit_x) || !parse_finite_float(argv[4], &hit_y)) {
            fprintf(stderr, "error: --hit-test requires finite coordinates\n");
            return 2;
        }
        argi = 5;
    } else if (strcmp(mode, "--lifecycle-bench") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        if (!parse_bounded_int(argv[3], 1, 500, &lifecycle_tabs)) {
            return 2;
        }
        argi = 4;
    } else if (strcmp(mode, "--park-cycles") == 0) {
        if (argc < 4) { print_usage(); return 2; }
        if (!parse_bounded_int(argv[3], 1, 10000, &park_cycles)) {
            return 2;
        }
        argi = 4;
    } else if (!is_wpt && strcmp(mode, "--dom") != 0 && strcmp(mode, "--scene") != 0 &&
               strcmp(mode, "--semantic") != 0 && strcmp(mode, "--ledger") != 0 &&
               strcmp(mode, "--bench") != 0 && !is_full_benchmark &&
               !is_image_memory) {
        // A mistyped command must not fetch a target or run its scripts.
        fprintf(stderr, "error: unknown mode: %s\n", mode);
        return 2;
    }
    while (argi < argc) {
        if (strcmp(argv[argi], "--width") == 0 && argi + 1 < argc) {
            if (!parse_bounded_int(argv[argi + 1], 1, INT_MAX, &width)) {
                return 2;
            }
            argi += 2;
        } else if (strcmp(argv[argi], "--height") == 0 && argi + 1 < argc) {
            if (!parse_bounded_int(argv[argi + 1], 1, INT_MAX, &height)) {
                return 2;
            }
            argi += 2;
        } else if (is_full_benchmark && strcmp(argv[argi], "--runs") == 0 && argi + 1 < argc) {
            if (!parse_bounded_int(argv[argi + 1], 1, 200, &bench_runs)) {
                return 2;
            }
            argi += 2;
        } else if (is_image_memory && strcmp(argv[argi], "--dpr") == 0 && argi + 1 < argc) {
            if (!parse_finite_float(argv[argi + 1], &dpr) || dpr <= 0.0f) {
                fprintf(stderr, "error: --dpr requires a positive finite number\n");
                return 2;
            }
            argi += 2;
        } else if (strcmp(argv[argi], "--no-sized-decode") == 0) {
            g_sized_decode = 0;
            argi += 1;
        } else if (is_image_memory && strcmp(argv[argi], "--scroll-sim") == 0 && argi + 1 < argc) {
            if (!parse_bounded_int(argv[argi + 1], 0, INT_MAX, &scroll_cycles)) {
                return 2;
            }
            argi += 2;
        } else if (is_image_memory && strcmp(argv[argi], "--scroll-margin") == 0 && argi + 1 < argc) {
            if (!parse_finite_float(argv[argi + 1], &scroll_margin) || scroll_margin < 0.0f) {
                fprintf(stderr, "error: --scroll-margin requires a nonnegative finite number\n");
                return 2;
            }
            argi += 2;
        } else if (is_image_memory && strcmp(argv[argi], "--ppm-out") == 0 &&
                   has_text_argument(argv[argi + 1])) {
            image_ppm_out = argv[argi + 1];
            argi += 2;
        } else if (is_image_memory && strcmp(argv[argi], "--dump-decoded") == 0 &&
                   has_text_argument(argv[argi + 1])) {
            dump_decoded_out = argv[argi + 1];
            argi += 2;
        } else if (strcmp(argv[argi], "--public-net") == 0) {
            policy = HOKKA_NET_PUBLIC;
            argi += 1;
        } else if (strcmp(argv[argi], "--js") == 0) {
            enable_js = 1;
            argi += 1;
        } else if (!is_wpt && strcmp(argv[argi], "--no-js") == 0) {
            // WPT requires scripts; reject --no-js there rather than ignoring it.
            enable_js = 0;
            argi += 1;
        } else {
            fprintf(stderr, "error: unknown option: %s\n", argv[argi]);
            return 2;
        }
    }

    // Output files are opened with truncation. Keep the document and both images separate.
    char decoded_input[4096];
    const char *local_input = target_is_path(html_path) ? html_path : NULL;
    if (strncmp(html_path, "file://", 7) == 0 &&
        hokka_net_decode_file_url_path(html_path + 7, decoded_input, sizeof(decoded_input))) {
        local_input = decoded_input;
    }
    if (paths_collide(local_input, ppm_out) || paths_collide(local_input, image_ppm_out) ||
        paths_collide(local_input, dump_decoded_out)) {
        fprintf(stderr, "error: image output would overwrite input\n");
        return 2;
    }
    if (paths_collide(image_ppm_out, dump_decoded_out)) {
        fprintf(stderr, "error: --ppm-out and --dump-decoded require distinct paths\n");
        return 2;
    }
    if (is_wpt) enable_js = 1;

    uint64_t mem_cold = current_mem_kib();
    goose_init(argc, argv);

    if (is_image_memory) {
        HokkaMemSampler sampler;
        g_capture_images = 1;
        g_active_sampler = &sampler;
        sampler_start(&sampler);
        sampler_mark(&sampler, "fetch");

        char base_url[4096] = {0};
        size_t html_len = 0;
        double t_load_us = 0.0;
        uint32_t scene_n = 0;
        int load_rc = load_target_with_resources(
            html_path, (float)width, policy, 0, NULL, dpr, base_url, sizeof(base_url),
            &html_len, &t_load_us, &scene_n);
        if (load_rc != 0) {
            sampler_stop(&sampler);
            g_active_sampler = NULL;
            g_capture_images = 0;
            goose_exit();
            return 1;
        }

        sampler_mark(&sampler, "geometry");
        capture_image_geometry(width, height);
        if (scroll_cycles > 0) {
            sampler_mark(&sampler, "scroll");
            run_scroll_simulation(scroll_cycles, scroll_margin, (float)height);
            // Leave the page at the top so a PPM dump shows the first viewport.
            residency_apply(0.0f, (float)height, scroll_margin);
            capture_image_geometry(width, height);
        }
        double draw_us = 0.0;
        int output_failed = 0;
        if (image_ppm_out) {
            sampler_mark(&sampler, "draw");
            double d0 = now_us();
            output_failed = render_scene_ppm(image_ppm_out, width, height);
            draw_us = now_us() - d0;
        }
        sampler_mark(&sampler, "steady");
        struct timespec settle = {0, 20 * 1000 * 1000};
        nanosleep(&settle, NULL);
        sampler_stop(&sampler);

        HokkaImageStats stats;
        hokka_image_stats(&stats);
        HokkaMemDetail steady;
        read_mem_detail(&steady);

        // Creating the scene can make a previously missing alias resolvable.
        if (!output_failed && paths_collide(image_ppm_out, dump_decoded_out)) {
            fprintf(stderr, "error: --ppm-out and --dump-decoded require distinct paths\n");
            output_failed = 1;
        }

        // #127 evidence: dump the largest adopted variant for visual comparison.
        if (dump_decoded_out && !output_failed) {
            uint32_t best_id = 0, best_w = 0, best_h = 0;
            uint64_t best_bytes = 0;
            for (uint32_t id = 1; id <= stats.table_capacity; id++) {
                uint32_t iw = 0, ih = 0;
                if (!hokka_image_pixels(id, &iw, &ih)) continue;
                uint64_t bytes = (uint64_t)iw * ih * 4;
                if (bytes > best_bytes) { best_id = id; best_w = iw; best_h = ih; best_bytes = bytes; }
            }
            output_failed = !best_id || !write_rgba_ppm(dump_decoded_out,
                hokka_image_pixels(best_id, NULL, NULL), best_w, best_h);
        }
        if (output_failed) {
            g_active_sampler = NULL;
            g_capture_images = 0;
            goose_exit();
            return 1;
        }

        printf("{\n  \"mode\": \"image-mem\",\n  \"fixture\": ");
        print_json_string(stdout, html_path);
        printf(",\n  \"base_url\": ");
        print_json_string(stdout, base_url);
        printf(",\n  \"viewport\": [%d, %d],\n", width, height);
        printf("  \"device_pixel_ratio\": %.2f,\n", dpr);
        printf("  \"html_bytes\": %zu,\n", html_len);
        printf("  \"scene_items\": %u,\n", scene_n);
        printf("  \"jobs\": {\"total\": %u, \"attempted\": %u, \"pending_peak\": %u, "
               "\"failed\": %u},\n",
               g_jobs_total, g_jobs_total, g_jobs_pending_peak, g_jobs_failed);
        if (scroll_cycles > 0) {
            printf("  \"residency\": {\"cycles\": %u, \"steps\": %u, \"evictions\": %u, "
                   "\"redecodes\": %u, \"missing_visible\": %u, "
                   "\"resident_min\": %llu, \"resident_max\": %llu},\n",
                   g_residency.cycles, g_residency.steps, g_residency.evictions,
                   g_residency.redecodes, g_residency.missing_visible,
                   (unsigned long long)g_residency.resident_min,
                   (unsigned long long)g_residency.resident_max);
        }
        printf("  \"content_height_px\": %.1f,\n", (double)hokka_content_height());
        printf("  \"load_us\": %.1f,\n", t_load_us);
        printf("  \"fetch_us\": %.1f,\n", g_trace.html_fetch_us);
        printf("  \"decode_us\": %.1f,\n", g_trace.img_decode_us);
        printf("  \"layout_us\": %.1f,\n", g_trace.layout_us);
        printf("  \"draw_us\": %.1f,\n", draw_us);
        printf("  \"ppm_out\": ");
        if (image_ppm_out) print_json_string(stdout, image_ppm_out);
        else printf("null");
        printf(",\n  \"steady\": {\"rss_kib\": %llu, \"pss_kib\": %llu, \"private_kib\": %llu},\n",
               (unsigned long long)steady.rss_kib,
               (unsigned long long)steady.pss_kib,
               (unsigned long long)steady.private_kib);
        printf("  \"image_stats\": ");
        print_image_stats_json(&stats);
        printf(",\n  \"images\": ");
        print_images_json();
        printf(",\n  \"samples\": ");
        print_samples_json(&sampler);

        // Release document and image state, then measure recovery.
        hokka_doc_reset();
        hokka_image_clear_all();
        hokka_trim();
        nanosleep(&settle, NULL);
        HokkaMemDetail recovery;
        read_mem_detail(&recovery);
        HokkaImageStats after;
        hokka_image_stats(&after);
        printf(",\n  \"recovery\": {\"rss_kib\": %llu, \"pss_kib\": %llu, "
               "\"private_kib\": %llu, \"resident_bytes\": %llu,\n",
               (unsigned long long)recovery.rss_kib,
               (unsigned long long)recovery.pss_kib,
               (unsigned long long)recovery.private_kib,
               (unsigned long long)after.resident_bytes);
        printf("    \"image_stats\": ");
        print_image_stats_json(&after);
        printf("}\n}\n");

        g_active_sampler = NULL;
        g_capture_images = 0;
        goose_exit();
        return 0;
    }

    if (is_full_benchmark) {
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
            if (load_target_with_resources(html_path, (float)width, policy, enable_js, NULL, 1.0f,
                                           b_url, sizeof(b_url), &b_len, &l_us, &s_n) != 0) {
                free(frts); free(cpus); goose_exit(); return 1;
            }
            double js_exec_us = 0.0;
#ifdef HOKKA_WITH_V8
            if (enable_js) {
                double tj0 = now_us();
                g_v8_net_policy = policy;
                hokka_js_init();  // engine starts only on --js [M:JS_ABI]
                hokka_js_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
                hokka_js_set_document_url(b_url, strlen(b_url));
                char jerr[256] = {0};
                if (hokka_js_run_document_scripts((float)width, 500, jerr, sizeof(jerr)) != 0) {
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
    if (load_target_with_resources(html_path, (float)width, policy, enable_js, NULL, 1.0f,
                                   base_url, sizeof(base_url), &html_len, &t_load_us, &scene_n) != 0) {
        goose_exit();
        return 1;
    }

    if (is_wpt) {
#ifdef HOKKA_WITH_V8
        g_v8_net_policy = policy;
        hokka_js_init();  // engine starts only on --js [M:JS_ABI]
        hokka_js_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
        hokka_js_set_document_url(base_url, strlen(base_url));
        char js_err[1024] = {0};
        int jrc = hokka_js_run_document_scripts((float)width, 8000, js_err, sizeof(js_err));
        size_t rcap = 1024 * 1024;
        char *rbuf = (char *)malloc(rcap);
        size_t rlen = rbuf ? hokka_js_take_wpt_report(rbuf, rcap) : 0;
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
        hokka_js_init();  // engine starts only on --js [M:JS_ABI]
        hokka_js_set_fetch_callback(cli_v8_fetch, cli_v8_fetch_free);
        hokka_js_set_document_url(base_url, strlen(base_url));
        char js_err[256] = {0};
        int jrc = hokka_js_run_document_scripts((float)width, 500, js_err, sizeof(js_err));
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
        (void)load_target_with_resources(html_path, (float)width, policy, 0, NULL, 1.0f, rbase, sizeof(rbase), &rlen, &rtus, &rsc);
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
    } else if (strcmp(mode, "--park-cycles") == 0) {
        // Exp 006 PARKED: repeated Freeze(park)/Active cycles on the loaded doc.
        // Freeze releases derived semantic caches (rebuilt on demand from the
        // retained DOM); Scene IR and DOM state must be unchanged after resume.
        uint32_t tid = hokka_tab_register(0);
        uint32_t sem0 = hokka_semantic_count();
        uint32_t scene0 = hokka_scene_count();
        uint64_t b_active = hokka_ledger_total_bytes();
        uint64_t b_parked = b_active;
        uint64_t rss0 = current_mem_kib();
        double worst_us = 0, total_us = 0;
        int ok = (sem0 > 0 && scene0 > 0);
        for (int i = 0; i < park_cycles; i++) {
            double t0 = now_us();
            hokka_tab_transition(tid, 2); // TAB_FROZEN/PARKED
            if (i == 0) b_parked = hokka_ledger_total_bytes();
            hokka_tab_transition(tid, 0); // TAB_ACTIVE
            uint32_t sem1 = hokka_semantic_count(); // forces derived rebuild
            double dt = now_us() - t0;
            if (dt > worst_us) worst_us = dt;
            total_us += dt;
            if (sem1 != sem0 || hokka_scene_count() != scene0) ok = 0;
            if (hokka_ledger_total_bytes() != b_active) ok = 0;
        }
        uint64_t rss1 = current_mem_kib();
        printf("{\n"
               "  \"cycles\": %d,\n"
               "  \"ok\": %d,\n"
               "  \"semantic_nodes\": %u,\n"
               "  \"scene_items\": %u,\n"
               "  \"active_bytes\": %llu,\n"
               "  \"parked_bytes\": %llu,\n"
               "  \"reclaimed_bytes\": %lld,\n"
               "  \"cycle_mean_us\": %.1f,\n"
               "  \"cycle_worst_us\": %.1f,\n"
               "  \"rss_start_kib\": %llu,\n"
               "  \"rss_end_kib\": %llu\n"
               "}\n",
               park_cycles, ok, sem0, scene0,
               (unsigned long long)b_active,
               (unsigned long long)b_parked,
               (long long)(b_active - b_parked),
               total_us / (park_cycles > 0 ? park_cycles : 1), worst_us,
               (unsigned long long)rss0, (unsigned long long)rss1);
        if (!ok) rc = 1;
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

// Reject lost evidence, including buffered writes that fail only at exit.
int main(int argc, char **argv) {
    int status = run_cli(argc, argv);
    if (status != 0) return status;
    return fflush(stdout) == EOF || ferror(stdout);
}
