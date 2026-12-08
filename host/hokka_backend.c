// ============================================================================
// host/hokka_backend.c — Startup probe, tier waterfall and Tier 1 (webgpu.h)
// ============================================================================
//
// WHY
//   Implements hokka_backend.h [M:0.7.0§4.2]: the shell asks for a backend,
//   this file tries each compiled-in tier from the highest down and keeps the
//   first that opens. A missing GPU runtime or adapter costs a log line, not
//   a crash (#143).
//
// WHAT
//   1. kTiers[]: the waterfall. Tier 1 only for now; Tier 3 (#144) and
//      Tier 2 (#145) append their HokkaBackendOps here.
//   2. Tier 1 ops over host/wgpu_present.c. On Windows wgpu_native.dll is
//      delay-loaded, so the probe loads it explicitly first and skips the
//      tier when it is absent instead of letting the loader kill the process.
//   3. Thin NULL-tolerant dispatch helpers.
//
// WHERE
//   shells ──calls──▶ hokka_backend_* (this file) ──calls──▶ host/wgpu_present.c
//
// INVARIANTS
//   - Leaf C; no Goose export is ever called from here [M:Y8].
//   - The waterfall never retries a tier that failed in this probe.
//   - Probe time is measured around the whole waterfall and reported.
//
// MONOGRAPH   [M:0.7.0§4.2] [M:Y8] [M:I9]
// ============================================================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

#include "hokka_backend.h"

#ifndef HOKKA_NO_WGPU
#include "webgpu/webgpu.h"
#include "wgpu_present.h"
#endif

struct HokkaBackend {
    const HokkaBackendOps *ops;
    void *impl;
};

// Monotonic milliseconds, for the probe cost only.
static double backend_now_ms(void) {
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
#endif
}

#ifndef HOKKA_NO_WGPU
// ---- Tier 1: webgpu.h over host/wgpu_present.c -----------------------------

// True when the wgpu runtime can be called. Windows delay-loads the DLL, so a
// missing file must be caught here, before the first wgpu* call.
static int tier1_runtime_present(char *why, size_t why_len) {
#ifdef _WIN32
    // Load by absolute path next to the exe, never via the working directory
    // or PATH: a planted DLL there must not be loaded. An absolute path works
    // on every Windows version, unlike LOAD_LIBRARY_SEARCH_* (Win8+). Kept
    // loaded for the process, so the delay-load helper resolves to it.
    char path[MAX_PATH + 32];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = (n > 0 && n < MAX_PATH) ? strrchr(path, '\\') : NULL;
    if (!slash) { snprintf(why, why_len, "gpu: exe path unavailable"); return 0; }
    strcpy(slash + 1, "wgpu_native.dll");
    if (LoadLibraryA(path)) return 1;
    snprintf(why, why_len, "gpu: wgpu_native.dll not loadable (error %lu)",
             (unsigned long)GetLastError());
    return 0;
#else
    (void)why; (void)why_len;
    return 1;   // linked at build time on macOS
#endif
}

// Builds the webgpu.h surface for the shell's native window, or NULL.
static WGPUSurface tier1_surface(WGPUInstance inst, const HokkaBackendTarget *t) {
    WGPUSurfaceDescriptor sd = WGPU_SURFACE_DESCRIPTOR_INIT;
    WGPUSurfaceSourceWindowsHWND hwnd = WGPU_SURFACE_SOURCE_WINDOWS_HWND_INIT;
    WGPUSurfaceSourceMetalLayer metal = WGPU_SURFACE_SOURCE_METAL_LAYER_INIT;
    WGPUSurfaceSourceXlibWindow xlib = WGPU_SURFACE_SOURCE_XLIB_WINDOW_INIT;
    switch (t->kind) {
        case HOKKA_SURFACE_WIN32_HWND:
            hwnd.hinstance = t->display;
            hwnd.hwnd = t->window;
            sd.nextInChain = &hwnd.chain;
            break;
        case HOKKA_SURFACE_METAL_LAYER:
            metal.layer = t->window;
            sd.nextInChain = &metal.chain;
            break;
        case HOKKA_SURFACE_XLIB_WINDOW:
            xlib.display = t->display;
            xlib.window = (uint64_t)(uintptr_t)t->window;
            sd.nextInChain = &xlib.chain;
            break;
        default:
            return NULL;
    }
    return wgpuInstanceCreateSurface(inst, &sd);
}

// Opens Tier 1: runtime, instance, surface, adapter, device, blit pipeline.
static void *tier1_create(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                          char *why, size_t why_len) {
    if (!tier1_runtime_present(why, why_len)) return NULL;

    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    WGPUInstance inst = wgpuCreateInstance(&idesc);
    if (!inst) { snprintf(why, why_len, "gpu: wgpuCreateInstance failed"); return NULL; }

    WGPUSurface surf = tier1_surface(inst, t);
    if (!surf) {
        wgpuInstanceRelease(inst);
        snprintf(why, why_len, "gpu: no surface for target kind %d", (int)t->kind);
        return NULL;
    }
    // hokka_wgpu_create owns instance + surface from here, also on failure.
    HokkaWgpuSurface *s = hokka_wgpu_create(inst, surf, w, h);
    if (!s) snprintf(why, why_len, "gpu: no compatible adapter or device");
    return s;
}

static void tier1_resize(void *p, uint32_t w, uint32_t h) { hokka_wgpu_resize((HokkaWgpuSurface *)p, w, h); }
static uint32_t tier1_stride(const void *p) { return hokka_wgpu_bytes_per_row((const HokkaWgpuSurface *)p); }
static int tier1_can_present(void *p) { return hokka_wgpu_can_present((HokkaWgpuSurface *)p); }
static void tier1_poll(void *p) { hokka_wgpu_poll((HokkaWgpuSurface *)p); }
static uint32_t tier1_in_flight(const void *p) { return hokka_wgpu_in_flight((const HokkaWgpuSurface *)p); }
static uint64_t tier1_frames(const void *p) { return hokka_wgpu_frame_count((const HokkaWgpuSurface *)p); }
static void tier1_destroy(void *p) { hokka_wgpu_destroy((HokkaWgpuSurface *)p); }

// Presents one frame; with `block`, first drains the GPU until a slot frees.
static int tier1_present(void *p, const void *px, uint32_t stride, int block) {
    HokkaWgpuSurface *s = (HokkaWgpuSurface *)p;
    if (block) hokka_wgpu_wait_slot(s);
    return hokka_wgpu_present_pixels(s, px, stride);
}

static const HokkaBackendOps kTier1 = {
    HOKKA_TIER_GPU, "gpu", tier1_create, tier1_resize, tier1_stride,
    tier1_can_present, tier1_present, tier1_poll, tier1_in_flight,
    tier1_frames, tier1_destroy,
};
#endif  // HOKKA_NO_WGPU

// The waterfall, highest tier first. #144 / #145 append here.
static const HokkaBackendOps *const kTiers[] = {
#ifndef HOKKA_NO_WGPU
    &kTier1,
#endif
    NULL,
};

// Parses a --backend value: auto | gpu | gl | cpu. Unknown → HOKKA_TIER_AUTO.
HokkaBackendTier hokka_backend_parse_tier(const char *arg) {
    if (!arg) return HOKKA_TIER_AUTO;
    if (strcmp(arg, "gpu") == 0) return HOKKA_TIER_GPU;
    if (strcmp(arg, "gl") == 0)  return HOKKA_TIER_LEGACY_GPU;
    if (strcmp(arg, "cpu") == 0) return HOKKA_TIER_CPU;
    return HOKKA_TIER_AUTO;
}

// Short name of a tier for logs and diagnostics.
const char *hokka_backend_tier_name(HokkaBackendTier tier) {
    switch (tier) {
        case HOKKA_TIER_GPU:        return "gpu";
        case HOKKA_TIER_LEGACY_GPU: return "gl";
        case HOKKA_TIER_CPU:        return "cpu";
        case HOKKA_TIER_NONE:       return "none";
        default:                    return "auto";
    }
}

// Appends "; <msg>" (or just <msg>) to the probe reason, truncating safely.
static void reason_append(HokkaBackendProbe *p, const char *msg) {
    size_t used = strlen(p->reason);
    snprintf(p->reason + used, sizeof(p->reason) - used, "%s%s", used ? "; " : "", msg);
}

// Probes tiers from `want` downwards and opens the first that works.
//
// Called by   shell renderer create, once per window surface.
// Returns     backend, or NULL when no tier works (`out->tier` = NONE).
// Cost        Tier 1 adapter/device request dominates; measured into probe_ms.
// See         [M:0.7.0§4.2]
HokkaBackend *hokka_backend_open(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                                 HokkaBackendTier want, HokkaBackendProbe *out) {
    HokkaBackendProbe local;
    HokkaBackendProbe *p = out ? out : &local;
    memset(p, 0, sizeof(*p));
    p->tier = HOKKA_TIER_NONE;
    if (!t) { snprintf(p->reason, sizeof(p->reason), "no target"); return NULL; }

    double t0 = backend_now_ms();
    HokkaBackend *b = NULL;
    for (size_t i = 0; kTiers[i] && !b; i++) {
        const HokkaBackendOps *ops = kTiers[i];
        if (want != HOKKA_TIER_AUTO && ops->tier < want) continue;  // forced lower tier
        char why[96] = {0};
        void *impl = ops->create(t, w ? w : 1, h ? h : 1, why, sizeof(why));
        if (!impl) { reason_append(p, why[0] ? why : ops->name); continue; }
        b = (HokkaBackend *)calloc(1, sizeof(HokkaBackend));
        if (!b) { ops->destroy(impl); reason_append(p, "out of memory"); break; }
        b->ops = ops;
        b->impl = impl;
        p->tier = ops->tier;
    }
    if (!b && want != HOKKA_TIER_AUTO && p->reason[0] == '\0') {
        char msg[64];
        snprintf(msg, sizeof(msg), "tier '%s' is not built", hokka_backend_tier_name(want));
        reason_append(p, msg);
    }
    if (b && p->reason[0] == '\0') snprintf(p->reason, sizeof(p->reason), "ok");
    p->probe_ms = backend_now_ms() - t0;
    return b;
}

// Chosen tier of an open backend, or NONE.
HokkaBackendTier hokka_backend_tier(const HokkaBackend *b) { return b ? b->ops->tier : HOKKA_TIER_NONE; }

// Resizes the backend's swapchain/framebuffer to physical pixels.
void hokka_backend_resize(HokkaBackend *b, uint32_t w, uint32_t h) { if (b) b->ops->resize(b->impl, w, h); }

// Preferred BGRA8 row stride; rasterising at this stride avoids a repack.
uint32_t hokka_backend_row_stride(const HokkaBackend *b) { return b ? b->ops->row_stride(b->impl) : 0; }

// 1 if a present now would not be skipped.
int hokka_backend_can_present(HokkaBackend *b) { return b ? b->ops->can_present(b->impl) : 0; }

// Presents one BGRA8 frame; see HokkaBackendOps.present_bgra.
int hokka_backend_present_bgra(HokkaBackend *b, const void *px, uint32_t stride, int block) {
    return b ? b->ops->present_bgra(b->impl, px, stride, block) : 0;
}

// Retires finished GPU work without blocking.
void hokka_backend_poll(HokkaBackend *b) { if (b) b->ops->poll(b->impl); }

// Frames submitted but not yet finished.
uint32_t hokka_backend_in_flight(const HokkaBackend *b) { return b ? b->ops->in_flight(b->impl) : 0; }

// Frames presented so far (proves draw on demand).
uint64_t hokka_backend_frame_count(const HokkaBackend *b) { return b ? b->ops->frame_count(b->impl) : 0; }

// Releases the tier's resources and the backend.
void hokka_backend_destroy(HokkaBackend *b) {
    if (!b) return;
    b->ops->destroy(b->impl);
    free(b);
}
