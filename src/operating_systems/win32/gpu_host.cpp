// ============================================================================
// src/operating_systems/win32/gpu_host.cpp — Single-owner on-demand GPU host & helper process
// ============================================================================
//
// WHY
//   Keeps the main Hokka process completely free of GPU DLLs (wgpu_native.dll,
//   vulkan-1.dll, d3d12.dll, driver ICDs) until a consumer explicitly requests
//   GPU acceleration, and guarantees kernel-level memory reclamation on close
//   when run in helper-process mode [M:HOKKA_BACKEND] [M:I1] [M:I9].
//
// WHAT
//   - Consumer slot table (max 32) with ref-counting and context-lost hooks.
//   - Power preference resolution (GetSystemPowerStatus battery saver override).
//   - In-process backend mode over host/hokka_backend.c.
//   - Killable helper process mode (`Hokka.exe --gpu-process`) using shared
//     memory (BGRA8 viewport buffer) + stdin/stdout control pipes + child HWND.
//
// WHERE
//   windows/wgpu_renderer.cpp ──calls──▶ windows/gpu_host.cpp (this file)
//                                          └──calls──▶ hokka_backend_* (leaf C)
//
// INVARIANTS
//   - No GPU DLL is touched until consumer_count transitions 0 -> 1.
//   - Active consumers (consumer_count > 0) block idle teardown.
//   - Helper process never initializes Goose, V8, WinHTTP, or DevTools.
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1] [M:I9] [M:Y8]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include "gpu_host.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#pragma comment(lib, "user32.lib")

namespace {

constexpr uint32_t kMaxGpuConsumers = 32u;
constexpr uint32_t kHelperQuitWaitMs = 1500u;
constexpr uint32_t kHelperOpenWaitMs = 15000u;

// IPC commands sent parent -> GPU helper process over stdin pipe.
enum HelperCommandKind : uint32_t {
    kCmdQuit    = 1,
    kCmdPresent = 2,
    kCmdResize  = 3
};

struct HelperCommand {
    uint32_t kind;
    uint32_t width_px;
    uint32_t height_px;
    uint32_t stride_bytes;
    uint32_t dirty_x;
    uint32_t dirty_y;
    uint32_t dirty_w;
    uint32_t dirty_h;
};

// Reply header sent helper -> parent after open or command completion.
struct HelperReply {
    uint32_t status;      // 1 = ok, 0 = failed
    uint32_t tier;        // HokkaBackendTier
    double   open_ms;
    char     adapter_name[128];
};

struct ConsumerSlot {
    bool active;
    uint32_t id;
    HokkaGpuConsumerKind kind;
    HokkaGpuPowerPreference requested_power;
    HokkaGpuContextLostFn on_lost;
    void *userdata;
};

std::atomic<uint32_t> g_next_shm_seq{1};

// Monotonic wall time in milliseconds.
double now_ms(void) {
    LARGE_INTEGER freq = {}, counter = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart * 1000.0 / (double)freq.QuadPart;
}

// Extracts adapter_name="..." from HokkaBackendProbe.detail into `out`.
void parse_adapter_name(const char *detail, char *out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (!detail) return;
    const char *key = std::strstr(detail, "adapter_name=\"");
    if (!key) return;
    key += 14;
    const char *end = std::strchr(key, '"');
    size_t len = end ? static_cast<size_t>(end - key) : std::strlen(key);
    if (len >= cap) len = cap - 1;
    std::memcpy(out, key, len);
    out[len] = '\0';
}

// Reads exactly `byte_count` bytes from a Win32 pipe/handle.
bool read_exact(HANDLE handle, void *buffer, DWORD byte_count) {
    uint8_t *cursor = static_cast<uint8_t *>(buffer);
    DWORD remaining = byte_count;
    while (remaining > 0) {
        DWORD got = 0;
        if (!ReadFile(handle, cursor, remaining, &got, nullptr) || got == 0) return false;
        cursor += got;
        remaining -= got;
    }
    return true;
}

// Writes exactly `byte_count` bytes to a Win32 pipe/handle.
bool write_exact(HANDLE handle, const void *buffer, DWORD byte_count) {
    const uint8_t *cursor = static_cast<const uint8_t *>(buffer);
    DWORD remaining = byte_count;
    while (remaining > 0) {
        DWORD put = 0;
        if (!WriteFile(handle, cursor, remaining, &put, nullptr) || put == 0) return false;
        cursor += put;
        remaining -= put;
    }
    return true;
}

}  // namespace

struct HokkaGpuHost {
    HWND parent_hwnd;
    uint32_t width_px;
    uint32_t height_px;
    HokkaGpuHostMode mode;
    uint32_t idle_timeout_ms;

    ConsumerSlot consumers[kMaxGpuConsumers];
    uint32_t consumer_count;
    uint32_t next_consumer_id;

    bool is_open;
    bool first_frame_recorded;
    double trigger_ms;
    double open_ms;
    double first_frame_ms;
    uint64_t idle_since_ms;
    uint64_t frame_count;
    HokkaGpuPowerPreference effective_power;
    char tier_name[16];
    char adapter_name[128];

    // In-process mode state.
    HokkaBackend *inproc_backend;

    // Helper-process mode state.
    PROCESS_INFORMATION helper_proc;
    HANDLE cmd_write;
    HANDLE reply_read;
    HANDLE shm_handle;
    void  *shm_view;
    size_t shm_bytes;
    wchar_t shm_name[96];
};

// True when Windows reports Energy/Battery Saver mode is currently active.
bool hokka_gpu_host_battery_saver_active(void) {
    SYSTEM_POWER_STATUS status = {};
    if (!GetSystemPowerStatus(&status)) return false;
    return status.SystemStatusFlag == 1;
}

// Resolves effective adapter power preference honoring battery saver override.
static HokkaGpuPowerPreference resolve_power_preference(const HokkaGpuHost *host) {
    if (hokka_gpu_host_battery_saver_active()) return HOKKA_GPU_POWER_LOW;
    for (uint32_t index = 0; index < kMaxGpuConsumers; index++) {
        if (host->consumers[index].active &&
            host->consumers[index].requested_power == HOKKA_GPU_POWER_HIGH_PERFORMANCE) {
            return HOKKA_GPU_POWER_HIGH_PERFORMANCE;
        }
    }
    return HOKKA_GPU_POWER_LOW;
}

// Releases shared memory mapping used to pass BGRA8 frames to the helper.
static void release_shared_memory(HokkaGpuHost *host) {
    if (host->shm_view) {
        UnmapViewOfFile(host->shm_view);
        host->shm_view = nullptr;
    }
    if (host->shm_handle) {
        CloseHandle(host->shm_handle);
        host->shm_handle = nullptr;
    }
    host->shm_bytes = 0;
}

// Ensures the shared memory buffer fits `width_px * height_px * 4`.
static bool ensure_shared_memory(HokkaGpuHost *host, uint32_t width_px, uint32_t height_px) {
    size_t needed = static_cast<size_t>(width_px) * static_cast<size_t>(height_px) * 4u;
    if (needed == 0) needed = 4u;
    if (host->shm_view && host->shm_bytes >= needed) return true;
    release_shared_memory(host);
    if (host->shm_name[0] == L'\0') {
        uint32_t seq = g_next_shm_seq.fetch_add(1u);
        std::swprintf(host->shm_name, 96, L"Local\\HokkaGpuShm_%lu_%u",
                      static_cast<unsigned long>(GetCurrentProcessId()), seq);
    }
    DWORD high = static_cast<DWORD>((static_cast<uint64_t>(needed) >> 32) & 0xFFFFFFFFu);
    DWORD low  = static_cast<DWORD>(needed & 0xFFFFFFFFu);
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                        high, low, host->shm_name);
    if (!mapping) return false;
    void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, needed);
    if (!view) {
        CloseHandle(mapping);
        return false;
    }
    host->shm_handle = mapping;
    host->shm_view = view;
    host->shm_bytes = needed;
    return true;
}

// Opens Tier 1 GPU inside this process.
static bool open_in_process(HokkaGpuHost *host, HokkaGpuPowerPreference power) {
    HokkaBackendPower backend_power = (power == HOKKA_GPU_POWER_HIGH_PERFORMANCE)
        ? HOKKA_POWER_HIGH_PERFORMANCE : HOKKA_POWER_LOW;
    hokka_backend_set_power_preference(backend_power);

    HokkaBackendTarget target = { HOKKA_SURFACE_WIN32_HWND,
                                  (void *)GetModuleHandleW(nullptr),
                                  (void *)host->parent_hwnd };
    HokkaBackendProbe probe = {};
    HokkaBackend *backend = hokka_backend_open(&target, host->width_px, host->height_px,
                                               HOKKA_TIER_GPU, &probe);
    if (!backend || hokka_backend_tier(backend) >= HOKKA_TIER_CPU) {
        if (backend) hokka_backend_destroy(backend);
        return false;
    }
    host->inproc_backend = backend;
    std::snprintf(host->tier_name, sizeof(host->tier_name), "%s",
                  hokka_backend_tier_name(probe.tier));
    parse_adapter_name(probe.detail, host->adapter_name, sizeof(host->adapter_name));
    return true;
}

// Spawns `Hokka.exe --gpu-process` and waits for its ready handshake.
static bool open_helper_process(HokkaGpuHost *host, HokkaGpuPowerPreference power) {
    if (!ensure_shared_memory(host, host->width_px, host->height_px)) return false;

    SECURITY_ATTRIBUTES sec = { sizeof(sec), nullptr, TRUE };
    HANDLE cmd_read = nullptr, cmd_write = nullptr;
    HANDLE reply_read = nullptr, reply_write = nullptr;
    if (!CreatePipe(&cmd_read, &cmd_write, &sec, 0)) return false;
    if (!CreatePipe(&reply_read, &reply_write, &sec, 0)) {
        CloseHandle(cmd_read);
        CloseHandle(cmd_write);
        return false;
    }
    SetHandleInformation(cmd_write, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(reply_read, HANDLE_FLAG_INHERIT, 0);

    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    wchar_t cmd_line[1024] = {};
    std::swprintf(cmd_line, 1024,
                  L"\"%s\" --gpu-process %llu %u %u %s %s",
                  exe_path,
                  static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(host->parent_hwnd)),
                  host->width_px, host->height_px,
                  (power == HOKKA_GPU_POWER_HIGH_PERFORMANCE) ? L"high" : L"low",
                  host->shm_name);

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = cmd_read;
    startup.hStdOutput = reply_write;
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    PROCESS_INFORMATION proc = {};
    BOOL ok = CreateProcessW(exe_path, cmd_line, nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &startup, &proc);
    CloseHandle(cmd_read);
    CloseHandle(reply_write);
    if (!ok) {
        CloseHandle(cmd_write);
        CloseHandle(reply_read);
        return false;
    }

    HelperReply reply = {};
    bool got = read_exact(reply_read, &reply, sizeof(reply));
    if (!got || !reply.status) {
        CloseHandle(cmd_write);
        CloseHandle(reply_read);
        TerminateProcess(proc.hProcess, 1);
        WaitForSingleObject(proc.hProcess, 1000);
        CloseHandle(proc.hThread);
        CloseHandle(proc.hProcess);
        return false;
    }

    host->helper_proc = proc;
    host->cmd_write = cmd_write;
    host->reply_read = reply_read;
    std::snprintf(host->tier_name, sizeof(host->tier_name), "%s",
                  hokka_backend_tier_name(static_cast<HokkaBackendTier>(reply.tier)));
    std::snprintf(host->adapter_name, sizeof(host->adapter_name), "%s", reply.adapter_name);
    return true;
}

// Opens the GPU backend using the host's configured mode.
static bool open_backend(HokkaGpuHost *host) {
    if (host->is_open) return true;
    host->trigger_ms = now_ms();
    host->first_frame_recorded = false;
    host->first_frame_ms = 0.0;
    host->effective_power = resolve_power_preference(host);

    bool ok = (host->mode == HOKKA_GPU_MODE_HELPER_PROCESS)
        ? open_helper_process(host, host->effective_power)
        : open_in_process(host, host->effective_power);
    if (!ok) return false;

    host->open_ms = now_ms() - host->trigger_ms;
    host->is_open = true;
    return true;
}

// Closes whichever backend (in-process or helper process) is currently open.
static void close_backend(HokkaGpuHost *host) {
    if (!host->is_open) return;
    if (host->inproc_backend) {
        hokka_backend_destroy(host->inproc_backend);
        host->inproc_backend = nullptr;
    }
    if (host->helper_proc.hProcess) {
        if (host->cmd_write) {
            HelperCommand quit = {};
            quit.kind = kCmdQuit;
            write_exact(host->cmd_write, &quit, sizeof(quit));
            CloseHandle(host->cmd_write);
            host->cmd_write = nullptr;
        }
        if (host->reply_read) {
            CloseHandle(host->reply_read);
            host->reply_read = nullptr;
        }
        if (WaitForSingleObject(host->helper_proc.hProcess, kHelperQuitWaitMs) == WAIT_TIMEOUT) {
            TerminateProcess(host->helper_proc.hProcess, 0);
            WaitForSingleObject(host->helper_proc.hProcess, 1000);
        }
        CloseHandle(host->helper_proc.hThread);
        CloseHandle(host->helper_proc.hProcess);
        std::memset(&host->helper_proc, 0, sizeof(host->helper_proc));
    }
    release_shared_memory(host);
    host->shm_name[0] = L'\0';
    host->is_open = false;
    host->tier_name[0] = '\0';
    host->adapter_name[0] = '\0';
}

HokkaGpuHost *hokka_gpu_host_create(HWND parent_hwnd, uint32_t width_px, uint32_t height_px,
                                    HokkaGpuHostMode mode, uint32_t idle_timeout_ms) {
    HokkaGpuHost *host = static_cast<HokkaGpuHost *>(std::calloc(1, sizeof(HokkaGpuHost)));
    if (!host) return nullptr;
    host->parent_hwnd = parent_hwnd;
    host->width_px = width_px ? width_px : 1;
    host->height_px = height_px ? height_px : 1;
    host->mode = mode;
    host->idle_timeout_ms = idle_timeout_ms ? idle_timeout_ms : HOKKA_GPU_DEFAULT_IDLE_MS;
    host->next_consumer_id = 1u;
    return host;
}

void hokka_gpu_host_destroy(HokkaGpuHost *host) {
    if (!host) return;
    close_backend(host);
    std::free(host);
}

uint32_t hokka_gpu_host_acquire(HokkaGpuHost *host, HokkaGpuConsumerKind kind,
                                HokkaGpuPowerPreference requested_power,
                                HokkaGpuContextLostFn on_lost, void *userdata) {
    if (!host || kind == HOKKA_GPU_CONSUMER_NONE) return 0;
    uint32_t slot_index = kMaxGpuConsumers;
    for (uint32_t index = 0; index < kMaxGpuConsumers; index++) {
        if (!host->consumers[index].active) { slot_index = index; break; }
    }
    if (slot_index == kMaxGpuConsumers) return 0;

    ConsumerSlot &slot = host->consumers[slot_index];
    slot.active = true;
    slot.id = host->next_consumer_id++;
    slot.kind = kind;
    slot.requested_power = requested_power;
    slot.on_lost = on_lost;
    slot.userdata = userdata;
    host->consumer_count += 1u;

    if (!host->is_open && !open_backend(host)) {
        slot = {};
        host->consumer_count -= 1u;
        return 0;
    }
    return slot.id;
}

void hokka_gpu_host_release(HokkaGpuHost *host, uint32_t consumer_id) {
    if (!host || consumer_id == 0) return;
    for (uint32_t index = 0; index < kMaxGpuConsumers; index++) {
        if (host->consumers[index].active && host->consumers[index].id == consumer_id) {
            host->consumers[index] = {};
            host->consumer_count -= 1u;
            if (host->consumer_count == 0) {
                host->idle_since_ms = GetTickCount64();
            }
            return;
        }
    }
}

bool hokka_gpu_host_lose_consumer(HokkaGpuHost *host, uint32_t consumer_id) {
    if (!host || consumer_id == 0) return false;
    for (uint32_t index = 0; index < kMaxGpuConsumers; index++) {
        if (host->consumers[index].active && host->consumers[index].id == consumer_id) {
            HokkaGpuContextLostFn on_lost = host->consumers[index].on_lost;
            void *userdata = host->consumers[index].userdata;
            hokka_gpu_host_release(host, consumer_id);
            if (on_lost) on_lost(consumer_id, userdata);
            return true;
        }
    }
    return false;
}

bool hokka_gpu_host_reclaim_if_idle(HokkaGpuHost *host, uint64_t override_timeout_ms) {
    if (!host || !host->is_open || host->consumer_count > 0) return false;
    uint64_t timeout = (override_timeout_ms == UINT64_MAX)
        ? static_cast<uint64_t>(host->idle_timeout_ms) : override_timeout_ms;
    if (GetTickCount64() - host->idle_since_ms < timeout) return false;
    close_backend(host);
    return true;
}

void hokka_gpu_host_resize(HokkaGpuHost *host, uint32_t width_px, uint32_t height_px) {
    if (!host || width_px < 1 || height_px < 1) return;
    if (width_px == host->width_px && height_px == host->height_px) return;
    host->width_px = width_px;
    host->height_px = height_px;
    if (!host->is_open) return;

    if (host->inproc_backend) {
        hokka_backend_resize(host->inproc_backend, width_px, height_px);
    } else if (host->cmd_write && host->reply_read) {
        if (!ensure_shared_memory(host, width_px, height_px)) return;
        HelperCommand cmd = {};
        cmd.kind = kCmdResize;
        cmd.width_px = width_px;
        cmd.height_px = height_px;
        HelperReply reply = {};
        if (!write_exact(host->cmd_write, &cmd, sizeof(cmd)) ||
            !read_exact(host->reply_read, &reply, sizeof(reply))) {
            close_backend(host);
        }
    }
}

int hokka_gpu_host_present_bgra(HokkaGpuHost *host, const void *pixels, uint32_t stride,
                                uint32_t dirty_x, uint32_t dirty_y,
                                uint32_t dirty_w, uint32_t dirty_h, int block) {
    if (!host || !host->is_open || !pixels) return 0;
    int ok = 0;
    if (host->inproc_backend) {
        ok = hokka_backend_present_bgra(host->inproc_backend, pixels, stride, block);
    } else if (host->cmd_write && host->reply_read && host->shm_view) {
        // Copy dirty rows (or full viewport) into shared memory before signaling helper.
        uint32_t row_bytes = host->width_px * 4u;
        uint32_t copy_h = host->height_px;
        size_t dst_stride = static_cast<size_t>(row_bytes);
        if (static_cast<size_t>(copy_h) * dst_stride <= host->shm_bytes) {
            const uint8_t *src = static_cast<const uint8_t *>(pixels);
            uint8_t *dst = static_cast<uint8_t *>(host->shm_view);
            for (uint32_t row = 0; row < copy_h; row++) {
                std::memcpy(dst + row * dst_stride, src + row * stride, row_bytes);
            }
            HelperCommand cmd = {};
            cmd.kind = kCmdPresent;
            cmd.width_px = host->width_px;
            cmd.height_px = host->height_px;
            cmd.stride_bytes = row_bytes;
            cmd.dirty_x = dirty_x;
            cmd.dirty_y = dirty_y;
            cmd.dirty_w = dirty_w ? dirty_w : host->width_px;
            cmd.dirty_h = dirty_h ? dirty_h : host->height_px;
            HelperReply reply = {};
            if (write_exact(host->cmd_write, &cmd, sizeof(cmd)) &&
                read_exact(host->reply_read, &reply, sizeof(reply))) {
                ok = reply.status ? 1 : 0;
            } else {
                close_backend(host);
                return 0;
            }
        }
    }
    if (ok) {
        host->frame_count += 1u;
        if (!host->first_frame_recorded) {
            host->first_frame_ms = now_ms() - host->trigger_ms;
            host->first_frame_recorded = true;
        }
    }
    return ok;
}

uint32_t hokka_gpu_host_consumer_count(const HokkaGpuHost *host) {
    return host ? host->consumer_count : 0;
}

bool hokka_gpu_host_is_open(const HokkaGpuHost *host) {
    return host ? host->is_open : false;
}

uint64_t hokka_gpu_host_frame_count(const HokkaGpuHost *host) {
    return host ? host->frame_count : 0;
}

void hokka_gpu_host_stats(const HokkaGpuHost *host, HokkaGpuHostStats *out) {
    if (!out) return;
    std::memset(out, 0, sizeof(*out));
    out->battery_saver = hokka_gpu_host_battery_saver_active();
    if (!host) return;
    out->open = host->is_open;
    out->mode = host->mode;
    out->consumer_count = host->consumer_count;
    out->effective_power = host->effective_power;
    out->helper_pid = host->helper_proc.dwProcessId;
    out->open_ms = host->open_ms;
    out->first_frame_ms = host->first_frame_ms;
    std::snprintf(out->tier_name, sizeof(out->tier_name), "%s", host->tier_name);
    std::snprintf(out->adapter_name, sizeof(out->adapter_name), "%s", host->adapter_name);
}

// Helper-process main loop: owns only a child HWND, shared memory view, and wgpu backend.
int hokka_gpu_host_run_helper_process(int argc, char **argv) {
    // Args: --gpu-process <parent_hwnd_u64> <width> <height> <low|high> <shm_name>
    if (argc < 7) return 2;
    uintptr_t parent_raw = static_cast<uintptr_t>(std::strtoull(argv[2], nullptr, 10));
    HWND parent_hwnd = reinterpret_cast<HWND>(parent_raw);
    uint32_t width_px = static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10));
    uint32_t height_px = static_cast<uint32_t>(std::strtoul(argv[4], nullptr, 10));
    bool high_power = (std::strcmp(argv[5], "high") == 0);
    if (width_px < 1) width_px = 1;
    if (height_px < 1) height_px = 1;

    int wide_len = MultiByteToWideChar(CP_UTF8, 0, argv[6], -1, nullptr, 0);
    std::wstring shm_name(static_cast<size_t>(wide_len > 0 ? wide_len : 1), L'\0');
    if (wide_len > 0) MultiByteToWideChar(CP_UTF8, 0, argv[6], -1, &shm_name[0], wide_len);

    HANDLE cmd_in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE reply_out = GetStdHandle(STD_OUTPUT_HANDLE);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"HokkaGpuHelperChild";
    RegisterClassW(&wc);

    // Position a frameless non-activating popup over parent_hwnd's client rect.
    // Avoids cross-process WS_CHILD SendMessage deadlocks during spawn/teardown.
    POINT origin = { 0, 0 };
    if (parent_hwnd) ClientToScreen(parent_hwnd, &origin);
    HWND child_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"",
                                      WS_POPUP | WS_VISIBLE | WS_DISABLED,
                                      origin.x, origin.y,
                                      static_cast<int>(width_px), static_cast<int>(height_px),
                                      nullptr, nullptr, wc.hInstance, nullptr);

    double t0 = now_ms();
    HokkaBackendPower backend_power = (high_power && !hokka_gpu_host_battery_saver_active())
        ? HOKKA_POWER_HIGH_PERFORMANCE : HOKKA_POWER_LOW;
    hokka_backend_set_power_preference(backend_power);

    HokkaBackendTarget target = { HOKKA_SURFACE_WIN32_HWND,
                                  (void *)wc.hInstance,
                                  (void *)(child_hwnd ? child_hwnd : parent_hwnd) };
    HokkaBackendProbe probe = {};
    HokkaBackend *backend = hokka_backend_open(&target, width_px, height_px, HOKKA_TIER_GPU, &probe);

    size_t shm_bytes = static_cast<size_t>(width_px) * static_cast<size_t>(height_px) * 4u;
    HANDLE shm_handle = OpenFileMappingW(FILE_MAP_READ, FALSE, shm_name.c_str());
    void *shm_view = shm_handle ? MapViewOfFile(shm_handle, FILE_MAP_READ, 0, 0, shm_bytes) : nullptr;

    HelperReply ready = {};
    ready.status = (backend && hokka_backend_tier(backend) < HOKKA_TIER_CPU && shm_view) ? 1u : 0u;
    ready.tier = static_cast<uint32_t>(probe.tier);
    ready.open_ms = now_ms() - t0;
    parse_adapter_name(probe.detail, ready.adapter_name, sizeof(ready.adapter_name));
    write_exact(reply_out, &ready, sizeof(ready));

    if (!ready.status) {
        if (shm_view) UnmapViewOfFile(shm_view);
        if (shm_handle) CloseHandle(shm_handle);
        if (backend) hokka_backend_destroy(backend);
        if (child_hwnd) DestroyWindow(child_hwnd);
        return 1;
    }

    HelperCommand cmd = {};
    while (read_exact(cmd_in, &cmd, sizeof(cmd))) {
        if (cmd.kind == kCmdQuit) break;
        if (cmd.kind == kCmdResize) {
            if (shm_view) { UnmapViewOfFile(shm_view); shm_view = nullptr; }
            if (shm_handle) { CloseHandle(shm_handle); shm_handle = nullptr; }
            width_px = cmd.width_px ? cmd.width_px : 1;
            height_px = cmd.height_px ? cmd.height_px : 1;
            shm_bytes = static_cast<size_t>(width_px) * static_cast<size_t>(height_px) * 4u;
            shm_handle = OpenFileMappingW(FILE_MAP_READ, FALSE, shm_name.c_str());
            shm_view = shm_handle ? MapViewOfFile(shm_handle, FILE_MAP_READ, 0, 0, shm_bytes) : nullptr;
            if (child_hwnd) {
                SetWindowPos(child_hwnd, nullptr, 0, 0, static_cast<int>(width_px),
                             static_cast<int>(height_px), SWP_NOZORDER | SWP_NOACTIVATE);
            }
            hokka_backend_resize(backend, width_px, height_px);
            HelperReply rep = {};
            rep.status = shm_view ? 1u : 0u;
            rep.tier = static_cast<uint32_t>(hokka_backend_tier(backend));
            write_exact(reply_out, &rep, sizeof(rep));
        } else if (cmd.kind == kCmdPresent) {
            int ok = 0;
            if (shm_view) {
                ok = hokka_backend_present_bgra(backend, shm_view, cmd.stride_bytes, 1);
            }
            HelperReply rep = {};
            rep.status = ok ? 1u : 0u;
            rep.tier = static_cast<uint32_t>(hokka_backend_tier(backend));
            write_exact(reply_out, &rep, sizeof(rep));
        }
    }

    if (shm_view) UnmapViewOfFile(shm_view);
    if (shm_handle) CloseHandle(shm_handle);
    if (backend) hokka_backend_destroy(backend);
    if (child_hwnd) DestroyWindow(child_hwnd);
    return 0;
}
