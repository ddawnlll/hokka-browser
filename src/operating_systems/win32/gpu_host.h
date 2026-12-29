// ============================================================================
// src/operating_systems/win32/gpu_host.h — Single-owner on-demand GPU lifecycle manager (Win32)
// ============================================================================
//
// WHY
//   Pages always render on the CPU. The GPU runtime (wgpu_native.dll and its
//   DX12/Vulkan driver ICDs) must never load until a real consumer requests
//   it, and must release all memory when the last consumer leaves plus T
//   idle seconds [M:HOKKA_BACKEND] [M:I1] [M:I9].
//
// WHAT
//   - Reference-counted consumer slots (WebGL, WebGPU, video decode, test).
//   - Adapter power selection: low-power by default, high-performance only
//     when requested AND Windows battery saver is off.
//   - Idle teardown after T ms (default 30000 ms) once consumer_count == 0.
//     Active consumers are never forcibly destroyed; background tabs may
//     explicitly invoke hokka_gpu_host_lose_consumer() (webglcontextlost hook).
//   - Two hosting modes:
//       * HOKKA_GPU_MODE_IN_PROCESS: opens HokkaBackend inside this process.
//       * HOKKA_GPU_MODE_HELPER_PROCESS: spawns killable `Hokka.exe --gpu-process`
//         presenting shared-memory BGRA8 frames over a child HWND so process
//         exit guarantees kernel reclamation of pinned driver memory.
//
// WHERE
//   windows/wgpu_renderer.cpp ──owns──▶ HokkaGpuHost (this module)
//   windows/main.cpp          ──--gpu-process──▶ hokka_gpu_host_run_helper_process()
//
// INVARIANTS
//   - Creating HokkaGpuHost never loads wgpu_native.dll or any GPU DLL.
//   - Zero active consumers for >= idle_timeout_ms closes everything.
//   - Leaf host code; never re-enters Goose [M:Y8].
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1] [M:I9] [M:Y8]
// ============================================================================

#pragma once

#include <stdint.h>
#include <windows.h>

#include "render/gpu/backend.h"

#ifdef __cplusplus
extern "C" {
#endif

// Default idle grace period after the last GPU consumer releases (30 s).
#define HOKKA_GPU_DEFAULT_IDLE_MS 30000u

// GPU consumer categories that justify opening a GPU device.
typedef enum {
    HOKKA_GPU_CONSUMER_NONE         = 0,
    HOKKA_GPU_CONSUMER_WEBGL        = 1, // canvas.getContext('webgl' | 'webgl2')
    HOKKA_GPU_CONSUMER_WEBGPU       = 2, // canvas.getContext('webgpu') / navigator.gpu
    HOKKA_GPU_CONSUMER_VIDEO_DECODE = 3, // hardware video decode (interface only)
    HOKKA_GPU_CONSUMER_TEST         = 4  // --gpu-test-consumer lifecycle probe
} HokkaGpuConsumerKind;

// Adapter power preference requested by a consumer.
typedef enum {
    HOKKA_GPU_POWER_LOW              = 0, // default: integrated / low power
    HOKKA_GPU_POWER_HIGH_PERFORMANCE = 1  // discrete when battery saver is off
} HokkaGpuPowerPreference;

// Where the wgpu backend lives when opened.
typedef enum {
    HOKKA_GPU_MODE_IN_PROCESS     = 0,
    HOKKA_GPU_MODE_HELPER_PROCESS = 1
} HokkaGpuHostMode;

// Optional callback fired when a backgrounded consumer is lost (webglcontextlost).
typedef void (*HokkaGpuContextLostFn)(uint32_t consumer_id, void *userdata);

// Telemetry snapshot for benchmarks and Gate 1-5 reports.
typedef struct {
    bool open;
    HokkaGpuHostMode mode;
    uint32_t consumer_count;
    HokkaGpuPowerPreference effective_power;
    bool battery_saver;
    DWORD helper_pid;          // 0 when closed or in-process
    double open_ms;            // trigger -> GPU backend opened
    double first_frame_ms;     // trigger -> first GPU frame presented
    char tier_name[16];
    char adapter_name[128];
} HokkaGpuHostStats;

typedef struct HokkaGpuHost HokkaGpuHost;

// True when Windows reports battery saver mode enabled.
bool hokka_gpu_host_battery_saver_active(void);

// Creates a lazy GPU host bound to `parent_hwnd`. Loads zero GPU DLLs.
HokkaGpuHost *hokka_gpu_host_create(HWND parent_hwnd, uint32_t width_px, uint32_t height_px,
                                    HokkaGpuHostMode mode, uint32_t idle_timeout_ms);

// Destroys the host, closing any live backend or helper process immediately.
void hokka_gpu_host_destroy(HokkaGpuHost *host);

// Registers a GPU consumer; 0 -> 1 opens the GPU backend immediately.
// Returns a nonzero consumer ID on success, or 0 on failure.
uint32_t hokka_gpu_host_acquire(HokkaGpuHost *host, HokkaGpuConsumerKind kind,
                                HokkaGpuPowerPreference requested_power,
                                HokkaGpuContextLostFn on_lost, void *userdata);

// Unregisters a consumer. When count reaches 0, starts the idle timer.
void hokka_gpu_host_release(HokkaGpuHost *host, uint32_t consumer_id);

// Invokes the consumer's on_lost hook (webglcontextlost) and releases it.
// Intended for long-backgrounded tabs; never called on active foreground tabs.
bool hokka_gpu_host_lose_consumer(HokkaGpuHost *host, uint32_t consumer_id);

// Closes the GPU backend/helper when consumer_count == 0 and idle time has
// elapsed. Pass override_timeout_ms = UINT64_MAX to use the configured default.
// Returns true if teardown occurred.
bool hokka_gpu_host_reclaim_if_idle(HokkaGpuHost *host, uint64_t override_timeout_ms);

// Updates the viewport dimensions (and helper shared memory if open).
void hokka_gpu_host_resize(HokkaGpuHost *host, uint32_t width_px, uint32_t height_px);

// Composites and presents a premultiplied BGRA8 CPU framebuffer through GPU.
// Returns 1 on success, 0 if GPU is closed or presentation failed.
int hokka_gpu_host_present_bgra(HokkaGpuHost *host, const void *pixels, uint32_t stride,
                                uint32_t dirty_x, uint32_t dirty_y,
                                uint32_t dirty_w, uint32_t dirty_h, int block);

// Current consumer count, open state, and telemetry.
uint32_t hokka_gpu_host_consumer_count(const HokkaGpuHost *host);
bool hokka_gpu_host_is_open(const HokkaGpuHost *host);
uint64_t hokka_gpu_host_frame_count(const HokkaGpuHost *host);
void hokka_gpu_host_stats(const HokkaGpuHost *host, HokkaGpuHostStats *out);

// Entry point for `Hokka.exe --gpu-process ...` (runs without Goose or V8).
int hokka_gpu_host_run_helper_process(int argc, char **argv);

#ifdef __cplusplus
}
#endif
