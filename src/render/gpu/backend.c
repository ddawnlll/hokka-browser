// ============================================================================
// src/render/gpu/backend.c — Startup probe, tier waterfall, Tiers 1 (wgpu), 2 (GL), 3 (GDI)
// ============================================================================
//
// WHY
//   Implements hokka_backend.h [M:HOKKA_BACKEND]: the shell asks for a backend,
//   this file tries each compiled-in tier from the highest down and keeps the
//   first that opens. A missing GPU runtime or adapter costs a log line, not
//   a crash (#143).
//
// WHAT
//   1. kTiers[]: the waterfall, highest first.
//   2. Tier 1 ops over host/wgpu_present.c. On Windows wgpu_native.dll is
//      delay-loaded, so the probe loads it explicitly first and skips the
//      tier when it is absent instead of letting the loader kill the process.
//      Windows then tries one native API at a time (Vulkan, then D3D12;
//      kTier1Apis) instead of all at once, which cut the probe ~4x (E20).
//      The chosen tier's step times go into HokkaBackendProbe.detail.
//      hokka_backend_prewarm() builds the runtime, instance, adapter and
//      device on a worker during shell startup; the probe joins it and only
//      the window-bound steps remain (~7 ms, E20).
//   3. Tier 2 on Windows (#145): OpenGL >= 2.1 through WGL, opengl32.dll
//      loaded from the system directory at probe time, frame drawn 1:1.
//   4. Tier 3 on Windows (#144): Windows GDI presentation fallback —
//      SetDIBitsToDevice of the shell's CPU frame, Windows 95 API only, the
//      presentation path of the Win95 legacy experiment [M:PORTABILITY]. Not a
//      general portable rasterizer. Other
//      OSes get their Tier 3 presenter through the platform layer (#155).
//   5. Thin NULL-tolerant dispatch helpers.
//
// WHERE
//   shells ──calls──▶ hokka_backend_* (this file) ──calls──▶ host/wgpu_present.c
//
// INVARIANTS
//   - Leaf C; no Goose export is ever called from here [M:Y8], also not
//     from the prewarm worker, which touches no window and no shell state.
//   - The waterfall never retries a tier that failed in this probe.
//   - Probe time is measured around the whole waterfall and reported.
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:TIER1] [M:TIER2] [M:TIER3] [M:PORTABILITY] [M:Y8] [M:I9]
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

#include "render/gpu/backend.h"

#ifndef HOKKA_NO_WGPU
#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"
#include "render/gpu/wgpu_present.h"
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

// Step times written by the last tier create(); copied into the probe (E20).
static char g_tier_detail[256];
// Optional adapter power override set by GpuHost before opening Tier 1.
static HokkaBackendPower g_power_pref = HOKKA_POWER_DEFAULT;

// Sets the adapter power preference used by subsequent Tier 1 GPU opens.
void hokka_backend_set_power_preference(HokkaBackendPower pref) {
    g_power_pref = pref;
}

#ifndef HOKKA_NO_WGPU
// ---- Tier 1: webgpu.h over host/wgpu_present.c -----------------------------

#ifdef _WIN32
// True when `path` starts with a DOS header whose e_lfanew points at "PE\0\0".
// Rejecting a missing or corrupt file here is a 1-page read; LoadLibrary on
// the same file maps and scans it first (~0.3-1.5 s, E20). LoadLibrary still
// validates everything else.
static int tier1_looks_like_pe(const char *path) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    unsigned char hdr[512];
    DWORD got = 0;
    BOOL ok = ReadFile(f, hdr, sizeof(hdr), &got, NULL);
    CloseHandle(f);
    if (!ok || got < 64 || hdr[0] != 'M' || hdr[1] != 'Z') return 0;
    uint32_t lfanew = (uint32_t)hdr[60] | ((uint32_t)hdr[61] << 8) |
                      ((uint32_t)hdr[62] << 16) | ((uint32_t)hdr[63] << 24);
    if (lfanew > got - 4) return 0;   // headers beyond the first page: not ours
    return memcmp(hdr + lfanew, "PE\0\0", 4) == 0;
}
#endif

#ifdef _WIN32
typedef BOOL (WINAPI *SetThreadErrorModeFn)(DWORD mode, LPDWORD old_mode);

// Returns kernel32's SetThreadErrorMode, or NULL on systems that lack it
// (pre-Win7). Resolved at run time so the binary still starts on Win95.
static SetThreadErrorModeFn error_mode_thread_fn(void) {
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    return k32 ? (SetThreadErrorModeFn)(void *)GetProcAddress(k32, "SetThreadErrorMode") : NULL;
}
#endif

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
    if (!tier1_looks_like_pe(path)) {
        snprintf(why, why_len, "gpu: wgpu_native.dll missing or not a PE image");
        return 0;
    }
    // A PE-shaped but broken DLL makes the loader show a modal "Bad Image"
    // box (0xc000012f) that blocks the fallback; suppress it for this load.
    // Thread-local where the OS has it (Win7+), so other threads' error mode
    // is never touched; Win95-era systems fall back to the process-wide mode.
    DWORD thread_old = 0;
    UINT process_old = 0;
    SetThreadErrorModeFn set_thread_mode = error_mode_thread_fn();
    if (set_thread_mode) {
        set_thread_mode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &thread_old);
    } else {
        process_old = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    }
    HMODULE m = LoadLibraryA(path);
    DWORD err = GetLastError();
    if (set_thread_mode) set_thread_mode(thread_old, NULL);
    else SetErrorMode(process_old);
    if (m) return 1;
    SetLastError(err);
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

// One native API attempt inside Tier 1.
typedef struct {
    WGPUInstanceBackend api;     // a wgpu.h WGPUInstanceBackend_* bit, or 0 = all
    const char *name;            // for the probe record
    int guard;                   // 1: skip when the API has no adapter (see below)
    WGPUPowerPreference power;   // adapter preference for this API
} Tier1Api;

// Native APIs inside Tier 1, in order. Windows asks for one API at a time:
// asking for all of them initialises and enumerates every API (D3D12 device
// creation per adapter, ~350 ms here) and lets the runtime pick the discrete
// GPU, whose cross-adapter Vulkan swapchain costs ~300 ms (E20). A later API
// is tried only when an earlier one yields no adapter/device/surface, so the
// coverage is the same as "all" [M:TIER1]. Vulkan asks for low power: the
// integrated GPU drives the panel and a blit presenter never needs more.
// D3D12 keeps the runtime default, which measured faster than low power.
// OpenGL is not tried here: it is Tier 2 (#145), below this tier.
// `api` values are wgpu.h's WGPUInstanceBackend_* bits spelled as literals,
// because C does not accept a `static const` object as an initializer.
#ifdef _WIN32
// DX12-only on Windows: asking for Vulkan/All loads every vendor ICD in the
// process (nvoglv64 even when selecting AMD iGPU). Adapter choice uses
// powerPreference.
static const Tier1Api kTier1Apis[] = {
    { 1u << 3, "dx12",   0, WGPUPowerPreference_Undefined },  // _DX12
};
#else
static const Tier1Api kTier1Apis[] = {
    { 0u, "all", 0, WGPUPowerPreference_Undefined },          // _All
};
#endif

// Creates an instance restricted to `api`, or NULL when that API is
// unusable. wgpu-native aborts the process when a surface is created on an
// instance whose only API failed to initialise (a Vulkan loader without
// drivers, a GL without a usable driver), so a guarded API is rejected here
// when it has no adapter. D3D12 initialises wherever wgpu-native runs
// (Windows 10+), so it skips this second enumeration, which would double its
// ~350 ms cost. Safe on any thread (wgpu instances are thread-safe).
static WGPUInstance tier1_instance(const Tier1Api *api) {
    WGPUInstanceExtras ix;
    memset(&ix, 0, sizeof(ix));
    ix.chain.sType = (WGPUSType)WGPUSType_InstanceExtras;
    ix.backends = api->api;
    ix.flags = WGPUInstanceFlag_Default;
    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    idesc.nextInChain = &ix.chain;
    WGPUInstance inst = wgpuCreateInstance(&idesc);
    if (inst && api->guard && wgpuInstanceEnumerateAdapters(inst, NULL, NULL) == 0) {
        wgpuInstanceRelease(inst);
        return NULL;
    }
    return inst;
}

#ifdef _WIN32
// ---- Tier 1 prewarm: overlap the runtime + first instance with startup ----
// The worker only loads wgpu_native.dll and builds the first API's instance
// (the ~150 ms Vulkan loader, E20); it calls no Goose export [M:Y8] and
// touches no window. The probe joins it and adopts the instance.
static HANDLE g_prewarm_thread;
static WGPUInstance g_prewarm_inst;
static WGPUAdapter g_prewarm_adapter;   // with g_prewarm_device, or both NULL
static WGPUDevice g_prewarm_device;
static int g_prewarm_api;               // kTier1Apis index the above belong to
// One-shot hand-off between worker and joiner: RUNNING until exactly one of
// the worker (PUBLISHED) or a joiner that gave up (ABANDONED) claims it.
#define PREWARM_RUNNING   0
#define PREWARM_PUBLISHED 1
#define PREWARM_ABANDONED 2
static volatile LONG g_prewarm_state;
// A healthy prewarm takes ~150-300 ms (E20). Past this the joiner builds the
// Tier 1 path itself, so a stalled GPU driver cannot block the fallback.
#define PREWARM_JOIN_MS 2000

// Worker body: runtime, then per kTier1Apis entry in order an instance and
// a surface-less adapter + device of its power preference; stops at the
// first API that yields a device. Publishes it unless the joiner gave up,
// in which case the worker releases what it built.
static DWORD WINAPI prewarm_main(LPVOID unused) {
    (void)unused;
    char why[96];
    WGPUInstance inst_r = NULL;
    WGPUAdapter adapter_r = NULL;
    WGPUDevice device_r = NULL;
    int api_r = 0;
    if (tier1_runtime_present(why, sizeof(why))) {
        for (int i = 0; i < (int)(sizeof(kTier1Apis) / sizeof(kTier1Apis[0])); i++) {
            WGPUInstance inst = tier1_instance(&kTier1Apis[i]);
            if (!inst) continue;
            if (hokka_wgpu_open_device(inst, kTier1Apis[i].power, &adapter_r, &device_r)) {
                inst_r = inst;
                api_r = i;
                break;
            }
            wgpuInstanceRelease(inst);
        }
    }
    if (InterlockedCompareExchange(&g_prewarm_state, PREWARM_PUBLISHED, PREWARM_RUNNING) ==
        PREWARM_RUNNING) {
        g_prewarm_inst = inst_r;
        g_prewarm_adapter = adapter_r;
        g_prewarm_device = device_r;
        g_prewarm_api = api_r;
    } else {
        // The joiner gave up, so nobody takes this result: free it here.
        if (device_r) wgpuDeviceRelease(device_r);
        if (adapter_r) wgpuAdapterRelease(adapter_r);
        if (inst_r) wgpuInstanceRelease(inst_r);
    }
    return 0;
}

// Joins the prewarm worker, if any, and hands over what it built: the
// instance, adapter and device of kTier1Apis[*api] (or NULLs). The join is
// bounded: past PREWARM_JOIN_MS it abandons the worker and returns NULLs.
static WGPUInstance prewarm_take(int *was_started, WGPUAdapter *adapter, WGPUDevice *device,
                                 int *api) {
    *was_started = g_prewarm_thread != NULL;
    *adapter = NULL;
    *device = NULL;
    if (!g_prewarm_thread) return NULL;
    if (WaitForSingleObject(g_prewarm_thread, PREWARM_JOIN_MS) != WAIT_OBJECT_0) {
        if (InterlockedCompareExchange(&g_prewarm_state, PREWARM_ABANDONED, PREWARM_RUNNING) ==
            PREWARM_RUNNING) {
            CloseHandle(g_prewarm_thread);   // the worker frees its own result
            g_prewarm_thread = NULL;
            return NULL;
        }
        // The worker published just now; it has nothing left to do but exit.
        WaitForSingleObject(g_prewarm_thread, INFINITE);
    }
    CloseHandle(g_prewarm_thread);
    g_prewarm_thread = NULL;
    WGPUInstance inst = g_prewarm_inst;
    *adapter = g_prewarm_adapter;
    *device = g_prewarm_device;
    *api = g_prewarm_api;
    g_prewarm_inst = NULL;
    g_prewarm_adapter = NULL;
    g_prewarm_device = NULL;
    return inst;
}
#endif

// Starts Tier 1's slow, window-independent setup in the background.
//
// Called by   a shell, once, as early as possible and only in modes that
//             will open a windowed backend (an unused prewarm is joined by
//             hokka_backend_prewarm_cancel()).
// See         [M:HOKKA_BACKEND] [M:TIER1], E20
void hokka_backend_prewarm(HokkaBackendTier want) {
#ifdef _WIN32
    if (g_prewarm_thread || (want != HOKKA_TIER_AUTO && want != HOKKA_TIER_GPU)) return;
    g_prewarm_state = PREWARM_RUNNING;
    g_prewarm_thread = CreateThread(NULL, 0, prewarm_main, NULL, 0, NULL);
#else
    (void)want;   // SKIP: no worker thread outside Windows yet; the probe runs inline.
#endif
}

// Joins an unused prewarm and releases what it built.
void hokka_backend_prewarm_cancel(void) {
#ifdef _WIN32
    int started = 0;
    WGPUAdapter adapter;
    WGPUDevice device;
    int api = 0;
    WGPUInstance inst = prewarm_take(&started, &adapter, &device, &api);
    if (device) wgpuDeviceRelease(device);
    if (adapter) wgpuAdapterRelease(adapter);
    if (inst) wgpuInstanceRelease(inst);
#endif
}

// Opens Tier 1: runtime, then per API instance, surface, adapter, device,
// blit pipeline and swapchain; the first API that opens wins. The first
// API's instance comes from the prewarm worker when one ran.
//
// Fails      NULL with the cause in `why`; every attempt's resources are
//            released before the next one starts.
// Cost       E20: step times go into g_tier_detail.
// See        [M:HOKKA_BACKEND] [M:TIER1]
static void *tier1_create(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                          char *why, size_t why_len) {
    // 1. Prewarmed instance (joins the worker), then the runtime library.
    double t0 = backend_now_ms();
    int prewarmed = 0;
    WGPUInstance warm = NULL;
    WGPUAdapter warm_adapter = NULL;
    WGPUDevice warm_device = NULL;
    int warm_api = 0;
#ifdef _WIN32
    warm = prewarm_take(&prewarmed, &warm_adapter, &warm_device, &warm_api);
#endif
    const char *prewarm_label = !prewarmed ? "off" : warm_device ? "device" : "empty";
    if (!tier1_runtime_present(why, why_len)) {
        // The prewarmed objects were taken from the worker; free them here.
        if (warm_device) wgpuDeviceRelease(warm_device);
        if (warm_adapter) wgpuAdapterRelease(warm_adapter);
        if (warm) wgpuInstanceRelease(warm);
        return NULL;
    }
    double t_dll = backend_now_ms();

    char tried[64] = {0};
    for (int i = 0; i < (int)(sizeof(kTier1Apis) / sizeof(kTier1Apis[0])); i++) {
        // 2. Instance restricted to one API, and the window surface.
        double ta = backend_now_ms();
        const Tier1Api *api = &kTier1Apis[i];
        // The worker already found the APIs before warm_api unusable.
        if (prewarmed && warm && i < warm_api) {
            size_t u = strlen(tried);
            snprintf(tried + u, sizeof(tried) - u, "%s%s", u ? "," : "", api->name);
            continue;
        }
        int use_warm = (prewarmed && warm && i == warm_api);
        WGPUInstance inst = use_warm ? warm : tier1_instance(api);
        size_t used = strlen(tried);
        snprintf(tried + used, sizeof(tried) - used, "%s%s", used ? "," : "",
                 api->name);
        if (!inst) continue;
        double t_inst = backend_now_ms();

        WGPUSurface surf = tier1_surface(inst, t);
        if (!surf) {
            if (use_warm && warm_device) {
                wgpuDeviceRelease(warm_device);
                wgpuAdapterRelease(warm_adapter);
            }
            wgpuInstanceRelease(inst);
            snprintf(why, why_len, "gpu: no surface for target kind %d", (int)t->kind);
            return NULL;   // the target kind itself is wrong; no API will do
        }
        double t_surf = backend_now_ms();

        // 3. Adapter, device, pipeline, swapchain; owns instance + surface
        //    from here, also on failure.
        WGPUPowerPreference effective_power = api->power;
        if (g_power_pref == HOKKA_POWER_LOW) {
            effective_power = WGPUPowerPreference_LowPower;
        } else if (g_power_pref == HOKKA_POWER_HIGH_PERFORMANCE) {
            effective_power = WGPUPowerPreference_HighPerformance;
        }
        HokkaWgpuSurface *s = hokka_wgpu_create(inst, surf, w, h, effective_power,
                                                use_warm ? warm_adapter : NULL,
                                                use_warm ? warm_device : NULL);
        if (!s && use_warm && warm_device) {
            // The surface-less prewarmed adapter could not drive this window:
            // retry the same API the serial way (it is all released by now).
            prewarmed = 0;
            i--;
            continue;
        }
        if (!s) continue;

        HokkaWgpuCreatePhases ph;
        hokka_wgpu_create_phases(&ph);
        snprintf(g_tier_detail, sizeof(g_tier_detail),
                 "prewarm=%s tried=%s dll=%.1f before=%.1f instance=%.1f surface=%.1f adapter=%.1f "
                 "device=%.1f caps=%.1f pipeline=%.1f swapchain=%.1f adapter_name=\"%s\"",
                 prewarm_label, tried, t_dll - t0, ta - t_dll, t_inst - ta, t_surf - t_inst,
                 ph.adapter_ms, ph.device_ms, ph.caps_ms, ph.pipeline_ms,
                 ph.resources_ms, ph.device);
        return s;
    }
    snprintf(why, why_len, "gpu: no compatible adapter or device (%s)", tried);
    return NULL;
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
#else
// Without Tier 1 there is nothing to prewarm.
void hokka_backend_prewarm(HokkaBackendTier want) { (void)want; }

// Without Tier 1 there is nothing to cancel.
void hokka_backend_prewarm_cancel(void) {}
#endif  // HOKKA_NO_WGPU

#ifdef _WIN32
// ---- Tier 2 (Windows): legacy GPU over OpenGL >= 2.1 via WGL (#145) --------
// opengl32.dll is loaded at probe time from the system directory, never
// imported, so its absence is a probe result and not a loader failure
// [M:TIER2]. The frame is drawn 1:1 with glDrawPixels, which keeps the
// pixels exact (TIER3 judge) and needs no shader. Microsoft's software
// "GDI Generic" GL 1.1 is rejected: Tier 3 does that job without a context.

typedef const unsigned char *(WINAPI *GlGetStringFn)(unsigned int);
typedef void (WINAPI *GlViewportFn)(int, int, int, int);
typedef void (WINAPI *GlPixelStoreiFn)(unsigned int, int);
typedef void (WINAPI *GlRasterPos2iFn)(int, int);
typedef void (WINAPI *GlPixelZoomFn)(float, float);
typedef void (WINAPI *GlDrawPixelsFn)(int, int, unsigned int, unsigned int, const void *);
typedef HGLRC (WINAPI *WglCreateContextFn)(HDC);
typedef BOOL (WINAPI *WglMakeCurrentFn)(HDC, HGLRC);
typedef BOOL (WINAPI *WglDeleteContextFn)(HGLRC);

#define HK_GL_RENDERER           0x1F01
#define HK_GL_VERSION            0x1F02
#define HK_GL_UNSIGNED_BYTE      0x1401
#define HK_GL_BGRA_EXT           0x80E1
#define HK_GL_UNPACK_ROW_LENGTH  0x0CF2
#define HK_GL_UNPACK_ALIGNMENT   0x0CF5

typedef struct {
    HWND hwnd;
    HDC dc;
    HGLRC rc;
    uint32_t w, h;
    uint64_t frames;
    GlViewportFn viewport;
    GlPixelStoreiFn pixel_store;
    GlRasterPos2iFn raster_pos;
    GlPixelZoomFn pixel_zoom;
    GlDrawPixelsFn draw_pixels;
    WglMakeCurrentFn make_current;
    WglDeleteContextFn delete_context;
} Tier2Gl;

// Releases the context and the window DC; tolerates a half-built state.
static void tier2_gl_destroy(void *p) {
    Tier2Gl *g = (Tier2Gl *)p;
    if (!g) return;
    if (g->rc) {
        g->make_current(NULL, NULL);
        g->delete_context(g->rc);
    }
    if (g->dc) ReleaseDC(g->hwnd, g->dc);
    free(g);
}

// Opens Tier 2: system opengl32.dll, a double-buffered pixel format on the
// window, a context, and a GL >= 2.1 hardware driver check.
static void *tier2_gl_create(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                             char *why, size_t why_len) {
    if (t->kind != HOKKA_SURFACE_WIN32_HWND || !IsWindow((HWND)t->window)) {
        snprintf(why, why_len, "gl: no HWND target");
        return NULL;
    }
    // SKIP: the driver profile picks the GPU (the dGPU on Optimus laptops).
    // 1. Runtime by absolute system path (no planting via cwd/PATH).
    char path[MAX_PATH + 16];
    UINT n = GetSystemDirectoryA(path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) { snprintf(why, why_len, "gl: no system directory"); return NULL; }
    strcpy(path + n, "\\opengl32.dll");
    HMODULE gl = LoadLibraryA(path);
    if (!gl) { snprintf(why, why_len, "gl: opengl32.dll not loadable (error %lu)", (unsigned long)GetLastError()); return NULL; }

    Tier2Gl *g = (Tier2Gl *)calloc(1, sizeof(Tier2Gl));
    if (!g) { snprintf(why, why_len, "gl: out of memory"); return NULL; }
    g->hwnd = (HWND)t->window;
    g->w = w;
    g->h = h;
    WglCreateContextFn create_context = (WglCreateContextFn)(void *)GetProcAddress(gl, "wglCreateContext");
    GlGetStringFn get_string = (GlGetStringFn)(void *)GetProcAddress(gl, "glGetString");
    g->make_current = (WglMakeCurrentFn)(void *)GetProcAddress(gl, "wglMakeCurrent");
    g->delete_context = (WglDeleteContextFn)(void *)GetProcAddress(gl, "wglDeleteContext");
    g->viewport = (GlViewportFn)(void *)GetProcAddress(gl, "glViewport");
    g->pixel_store = (GlPixelStoreiFn)(void *)GetProcAddress(gl, "glPixelStorei");
    g->raster_pos = (GlRasterPos2iFn)(void *)GetProcAddress(gl, "glRasterPos2i");
    g->pixel_zoom = (GlPixelZoomFn)(void *)GetProcAddress(gl, "glPixelZoom");
    g->draw_pixels = (GlDrawPixelsFn)(void *)GetProcAddress(gl, "glDrawPixels");
    if (!create_context || !get_string || !g->make_current || !g->delete_context || !g->viewport ||
        !g->pixel_store || !g->raster_pos || !g->pixel_zoom || !g->draw_pixels) {
        free(g);
        snprintf(why, why_len, "gl: opengl32.dll lacks a required entry point");
        return NULL;
    }

    // 2. Pixel format and context. A window's pixel format is set once; a
    //    failure here leaves the window usable for Tier 3 (GDI).
    g->dc = GetDC(g->hwnd);
    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.iLayerType = PFD_MAIN_PLANE;
    int fmt = g->dc ? ChoosePixelFormat(g->dc, &pfd) : 0;
    if (!fmt || !SetPixelFormat(g->dc, fmt, &pfd) || !(g->rc = create_context(g->dc)) ||
        !g->make_current(g->dc, g->rc)) {
        snprintf(why, why_len, "gl: no pixel format or context (error %lu)", (unsigned long)GetLastError());
        tier2_gl_destroy(g);
        return NULL;
    }

    // 3. A hardware driver of GL 2.1 or newer [M:TIER2].
    const char *ver = (const char *)get_string(HK_GL_VERSION);
    const char *ren = (const char *)get_string(HK_GL_RENDERER);
    int major = 0, minor = 0;
    if (!ver || sscanf(ver, "%d.%d", &major, &minor) != 2 || major * 10 + minor < 21 ||
        (ren && strstr(ren, "GDI Generic"))) {
        snprintf(why, why_len, "gl: driver too old (%.24s, %.24s)", ver ? ver : "?", ren ? ren : "?");
        tier2_gl_destroy(g);
        return NULL;
    }
    snprintf(g_tier_detail, sizeof(g_tier_detail), "gl_version=\"%.40s\" renderer=\"%.60s\"", ver, ren ? ren : "?");
    return g;
}

static void tier2_gl_resize(void *p, uint32_t w, uint32_t h) { Tier2Gl *g = (Tier2Gl *)p; g->w = w; g->h = h; }
static uint32_t tier2_gl_stride(const void *p) { return ((const Tier2Gl *)p)->w * 4u; }
static int tier2_gl_can_present(void *p) { (void)p; return 1; }   // SwapBuffers is synchronous
static void tier2_gl_poll(void *p) { (void)p; }
static uint32_t tier2_gl_in_flight(const void *p) { (void)p; return 0; }
static uint64_t tier2_gl_frames(const void *p) { return ((const Tier2Gl *)p)->frames; }

// Draws a top-down BGRA8 frame 1:1 at the window's top-left and swaps.
static int tier2_gl_present(void *p, const void *px, uint32_t stride, int block) {
    (void)block;
    Tier2Gl *g = (Tier2Gl *)p;
    if (!px || g->w == 0 || g->h == 0 || stride < g->w * 4u || (stride & 3u)) return 0;
    if (!g->make_current(g->dc, g->rc)) return 0;
    g->viewport(0, 0, (int)g->w, (int)g->h);
    g->pixel_store(HK_GL_UNPACK_ROW_LENGTH, (int)(stride / 4u));
    g->pixel_store(HK_GL_UNPACK_ALIGNMENT, 4);
    g->raster_pos(-1, 1);          // top-left corner in clip space
    g->pixel_zoom(1.0f, -1.0f);    // rows go down: the frame is top-down
    g->draw_pixels((int)g->w, (int)g->h, HK_GL_BGRA_EXT, HK_GL_UNSIGNED_BYTE, px);
    if (!SwapBuffers(g->dc)) return 0;
    g->frames += 1;
    return 1;
}

static const HokkaBackendOps kTier2Gl = {
    HOKKA_TIER_LEGACY_GPU, "gl", tier2_gl_create, tier2_gl_resize, tier2_gl_stride,
    tier2_gl_can_present, tier2_gl_present, tier2_gl_poll, tier2_gl_in_flight,
    tier2_gl_frames, tier2_gl_destroy,
};

// ---- Tier 3 (Windows): Windows GDI presentation fallback (#144) ------------
// Only GDI32/USER32 calls that exist since Windows 95, so modern Windows and
// the Win95 legacy experiment can both present through it [M:PORTABILITY]. This is the
// Windows GDI presentation fallback, not a full legacy-portable rasterizer:
// the CPU framebuffer is rasterised by Direct2D/WIC elsewhere and blitted
// here via SetDIBitsToDevice. Other OSes get their own panel via #155.

typedef struct {
    HWND hwnd;
    uint32_t w, h;
    uint64_t frames;
} Tier3Gdi;

// Opens the GDI presenter; needs only a live HWND.
static void *tier3_gdi_create(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                              char *why, size_t why_len) {
    if (t->kind != HOKKA_SURFACE_WIN32_HWND || !IsWindow((HWND)t->window)) {
        snprintf(why, why_len, "cpu: no HWND target");
        return NULL;
    }
    Tier3Gdi *g = (Tier3Gdi *)calloc(1, sizeof(Tier3Gdi));
    if (!g) { snprintf(why, why_len, "cpu: out of memory"); return NULL; }
    g->hwnd = (HWND)t->window;
    g->w = w;
    g->h = h;
    return g;
}

static void tier3_gdi_resize(void *p, uint32_t w, uint32_t h) { Tier3Gdi *g = (Tier3Gdi *)p; g->w = w; g->h = h; }
static uint32_t tier3_gdi_stride(const void *p) { return ((const Tier3Gdi *)p)->w * 4u; }
static int tier3_gdi_can_present(void *p) { (void)p; return 1; }   // synchronous, never busy
static void tier3_gdi_poll(void *p) { (void)p; }
static uint32_t tier3_gdi_in_flight(const void *p) { (void)p; return 0; }
static uint64_t tier3_gdi_frames(const void *p) { return ((const Tier3Gdi *)p)->frames; }
static void tier3_gdi_destroy(void *p) { free(p); }

// Blits a top-down BGRA8 frame to the window. A padded `stride` is expressed
// as a wider DIB of which only `w` columns are drawn, so no repack is needed.
static int tier3_gdi_present(void *p, const void *px, uint32_t stride, int block) {
    (void)block;
    Tier3Gdi *g = (Tier3Gdi *)p;
    if (!px || g->w == 0 || g->h == 0 || stride < g->w * 4u || (stride & 3u)) return 0;

    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = (LONG)(stride / 4u);
    bi.bmiHeader.biHeight = -(LONG)g->h;        // negative: top-down rows
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;               // BGRX; GDI ignores alpha
    bi.bmiHeader.biCompression = BI_RGB;

    HDC dc = GetDC(g->hwnd);
    if (!dc) return 0;
    int lines = SetDIBitsToDevice(dc, 0, 0, g->w, g->h, 0, 0, 0, g->h, px, &bi, DIB_RGB_COLORS);
    ReleaseDC(g->hwnd, dc);
    if (lines <= 0) return 0;
    g->frames += 1;
    return 1;
}

static const HokkaBackendOps kTier3Gdi = {
    HOKKA_TIER_CPU, "cpu", tier3_gdi_create, tier3_gdi_resize, tier3_gdi_stride,
    tier3_gdi_can_present, tier3_gdi_present, tier3_gdi_poll, tier3_gdi_in_flight,
    tier3_gdi_frames, tier3_gdi_destroy,
};
#endif  // _WIN32

// The waterfall, highest tier first [M:HOKKA_BACKEND].
static const HokkaBackendOps *const kTiers[] = {
#ifndef HOKKA_NO_WGPU
    &kTier1,
#endif
#ifdef _WIN32
    &kTier2Gl,
    &kTier3Gdi,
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
// See         [M:HOKKA_BACKEND]
HokkaBackend *hokka_backend_open(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                                 HokkaBackendTier want, HokkaBackendProbe *out) {
    HokkaBackendProbe local;
    HokkaBackendProbe *p = out ? out : &local;
    memset(p, 0, sizeof(*p));
    p->tier = HOKKA_TIER_NONE;
    if (!t) { snprintf(p->reason, sizeof(p->reason), "no target"); return NULL; }

    double t0 = backend_now_ms();
    g_tier_detail[0] = 0;
    HokkaBackend *b = NULL;
    int want_built = (want == HOKKA_TIER_AUTO);
    for (size_t i = 0; kTiers[i]; i++) want_built |= (kTiers[i]->tier == want);
    if (!want_built) {
        // A forced tier that is not compiled in is named, then the waterfall
        // continues below it (`want` is a floor).
        char msg[64];
        snprintf(msg, sizeof(msg), "%s: tier not built", hokka_backend_tier_name(want));
        reason_append(p, msg);
    }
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
    if (b && p->reason[0] == '\0') snprintf(p->reason, sizeof(p->reason), "ok");
    if (b) snprintf(p->detail, sizeof(p->detail), "%s", g_tier_detail);
    hokka_backend_prewarm_cancel();   // a prewarm Tier 1 never took (forced lower tier)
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

// Borrows the live GPU surface without transferring backend ownership.
struct HokkaWgpuSurface *hokka_backend_wgpu_surface(HokkaBackend *b) {
    return hokka_backend_tier(b) == HOKKA_TIER_GPU ? b->impl : NULL;
}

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
