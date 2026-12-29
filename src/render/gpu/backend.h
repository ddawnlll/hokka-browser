// ============================================================================
// src/render/gpu/backend.h — Single-binary presentation backend vtable (tiers)
// ============================================================================
//
// WHY
//   One `hokka` binary must adapt to the host at startup instead of shipping
//   separate Modern / Classic / Minimal builds [M:HOKKA_BACKEND]. Shells therefore
//   never call a GPU API directly: they open a backend here, and the probe
//   picks the highest tier that actually works, without crashing when a GPU
//   runtime or adapter is missing (#143).
//
// WHAT
//   - HokkaBackendTier: 1 modern GPU (webgpu.h), 2 legacy GPU, 3 CPU framebuffer.
//   - HokkaBackendOps:  the C vtable one tier implements.
//   - hokka_backend_open(): startup probe, waterfall, chosen tier + reason + cost.
//   - Thin dispatch helpers the shells call every frame.
//
// WHERE
//   windows/wgpu_renderer.cpp, macos/wgpu_renderer.m ──calls──▶ this API
//                                                    └─▶ host/hokka_backend.c
//                                                         └─▶ host/wgpu_present.c (Tier 1)
//
// INVARIANTS
//   - Host side only: leaf C, never calls a Goose export [M:Y8]. Goose emits
//     the same Scene IR on every tier.
//   - The input today is the shell's rasterised BGRA8 viewport; the direct
//     Scene IR path (#130) will add an op here, not a new shell API.
//   - A tier that is not compiled in or fails its probe is skipped, never fatal.
//   - Draw on demand: a backend presents only when the shell asks [M:I9].
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:Y8] [M:I9]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Tier numbers follow the monograph waterfall [M:HOKKA_BACKEND].
typedef enum {
    HOKKA_TIER_AUTO       = 0,  // probe: highest working tier
    HOKKA_TIER_GPU        = 1,  // webgpu.h (Metal / DX12 / Vulkan)
    HOKKA_TIER_LEGACY_GPU = 2,  // OpenGL >= 2.1 (#145; Windows WGL so far)
    HOKKA_TIER_CPU        = 3,  // CPU framebuffer (#144; Windows GDI so far)
    HOKKA_TIER_NONE       = 4   // nothing could present
} HokkaBackendTier;

// Native surface the shell owns. Only the fields of `kind` are read.
typedef enum {
    HOKKA_SURFACE_WIN32_HWND  = 1,  // display = HINSTANCE, window = HWND
    HOKKA_SURFACE_METAL_LAYER = 2,  // window = CAMetalLayer*
    HOKKA_SURFACE_XLIB_WINDOW = 3   // display = Display*, window = (Window) cast
} HokkaSurfaceKind;

typedef struct {
    HokkaSurfaceKind kind;
    void *display;
    void *window;
} HokkaBackendTarget;

// What the probe decided, for diagnostics and the memory/devtools surface.
typedef struct {
    HokkaBackendTier tier;   // chosen tier, or HOKKA_TIER_NONE
    double probe_ms;         // wall time of the whole waterfall
    char reason[160];        // why higher tiers were skipped, or "ok"
    char detail[256];        // chosen tier's step times (E20), or ""
} HokkaBackendProbe;

// The vtable one tier implements. `impl` is the tier's own state.
typedef struct {
    HokkaBackendTier tier;
    const char *name;
    // Returns NULL on failure and writes a short cause into `why`.
    void *(*create)(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                    char *why, size_t why_len);
    void (*resize)(void *impl, uint32_t w, uint32_t h);
    uint32_t (*row_stride)(const void *impl);   // preferred BGRA8 row bytes
    int (*can_present)(void *impl);
    // Presents a premultiplied BGRA8 frame with `stride` bytes per row.
    // `block` waits for a free slot instead of skipping. 1 = presented.
    int (*present_bgra)(void *impl, const void *px, uint32_t stride, int block);
    void (*poll)(void *impl);
    uint32_t (*in_flight)(const void *impl);
    uint64_t (*frame_count)(const void *impl);
    void (*destroy)(void *impl);
} HokkaBackendOps;

typedef struct HokkaBackend HokkaBackend;

// Optional adapter power override for subsequent Tier 1 GPU opens.
typedef enum {
    HOKKA_POWER_DEFAULT          = 0,  // keep API table default
    HOKKA_POWER_LOW              = 1,  // prefer integrated / low-power GPU
    HOKKA_POWER_HIGH_PERFORMANCE = 2   // prefer discrete / high-performance GPU
} HokkaBackendPower;

// Sets the adapter power preference used by subsequent hokka_backend_open() calls.
void hokka_backend_set_power_preference(HokkaBackendPower pref);

// Parses a --backend value: auto | gpu | gl | cpu. Unknown → HOKKA_TIER_AUTO.
HokkaBackendTier hokka_backend_parse_tier(const char *arg);

// Short name of a tier ("gpu", "gl", "cpu", "none", "auto").
const char *hokka_backend_tier_name(HokkaBackendTier tier);

// Probes tiers from `want` (AUTO = Tier 1) downwards and opens the first one
// that works. A forced tier (gpu/gl/cpu) still falls back to any lower tier —
// `want` is a floor, not an exact selection. Always fills `out` when non-NULL.
// Returns NULL if none works.
HokkaBackend *hokka_backend_open(const HokkaBackendTarget *t, uint32_t w, uint32_t h,
                                 HokkaBackendTier want, HokkaBackendProbe *out);

// Starts Tier 1's window-independent setup (runtime + first instance) on a
// worker so it overlaps the shell's startup; hokka_backend_open() joins it.
// No-op for a forced gl/cpu tier and outside Windows. Call once, early.
void hokka_backend_prewarm(HokkaBackendTier want);

// Joins an unused prewarm and frees it (when no backend will be opened).
void hokka_backend_prewarm_cancel(void);

// Per-frame dispatch; every helper tolerates NULL.
HokkaBackendTier hokka_backend_tier(const HokkaBackend *b);
void hokka_backend_resize(HokkaBackend *b, uint32_t w, uint32_t h);
uint32_t hokka_backend_row_stride(const HokkaBackend *b);
int hokka_backend_can_present(HokkaBackend *b);
// Borrows the Tier 1 surface for the experimental AR-SCC path; otherwise NULL.
struct HokkaWgpuSurface *hokka_backend_wgpu_surface(HokkaBackend *b);
int hokka_backend_present_bgra(HokkaBackend *b, const void *px, uint32_t stride, int block);
void hokka_backend_poll(HokkaBackend *b);
uint32_t hokka_backend_in_flight(const HokkaBackend *b);
uint64_t hokka_backend_frame_count(const HokkaBackend *b);
void hokka_backend_destroy(HokkaBackend *b);

#ifdef __cplusplus
}
#endif
