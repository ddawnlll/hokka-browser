// ============================================================================
// judges/gpu_cmd_ring_test.cpp — Step E async command buffer & Gate 4 bench
// ============================================================================
//
// WHY
//   Measures:
//     1. Standby helper memory (Private WS / Commit) before GPU opens
//        (gate: <= 3 MB PWS to allow parser <canvas> prelaunch).
//     2. Async command buffer enqueue latency (returns immediately).
//     3. New Gate 4: elapsed ms from page-load-complete to first canvas frame
//        in the seqlock ring when GPU opens in parallel with page load
//        (target <= 100 ms; cold and warm dGPU measured separately).
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I9]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "operating_systems/win32/gpu_cmd_ring.h"
#include "operating_systems/win32/gpu_canvas_ring.h"

struct HokkaPmcEx2 {
    DWORD  cb;
    DWORD  PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivateUsage;
    SIZE_T PrivateWorkingSetSize;
    ULONG64 SharedCommitUsage;
};

static void read_pid_mem(HANDLE proc, double *out_pws, double *out_commit) {
    HokkaPmcEx2 c = {};
    c.cb = sizeof(c);
    if (GetProcessMemoryInfo(proc, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&c), sizeof(c))) {
        *out_pws = static_cast<double>(c.PrivateWorkingSetSize) / (1024.0 * 1024.0);
        *out_commit = static_cast<double>(c.PrivateUsage) / (1024.0 * 1024.0);
    } else {
        *out_pws = -1.0;
        *out_commit = -1.0;
    }
}

static double now_ms(void) {
    LARGE_INTEGER f = {}, c = {};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

static int run_helper(int argc, char **argv) {
    // --helper <cmd_shm_name> <canvas_shm_name> <ready_event_name>
    if (argc < 5) return 2;
    auto to_wide = [](const char *s) {
        int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
        std::wstring w(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
        return w;
    };
    std::wstring cmd_name = to_wide(argv[2]);
    std::wstring cv_name = to_wide(argv[3]);
    std::wstring ev_name = to_wide(argv[4]);

    HANDLE cmd_shm = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, cmd_name.c_str());
    auto *cmd_ring = cmd_shm
        ? static_cast<HokkaGpuCmdRing *>(MapViewOfFile(cmd_shm, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HokkaGpuCmdRing)))
        : nullptr;
    HANDLE cv_shm = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, cv_name.c_str());
    HANDLE ready_ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, ev_name.c_str());
    if (!cmd_ring || !cv_shm) return 3;
    if (ready_ev) SetEvent(ready_ev);

    // Stay in standby (zero GPU DLLs loaded!) until HOKKA_GPU_CMD_OPEN arrives.
    HokkaGpuCmd cmd = {};
    void *cv_view = nullptr;
    size_t cv_bytes = 0;
    while (true) {
        if (!hokka_gpu_cmd_pop(cmd_ring, &cmd)) {
            Sleep(1);
            continue;
        }
        if (cmd.kind == HOKKA_GPU_CMD_QUIT) break;
        if (cmd.kind == HOKKA_GPU_CMD_OPEN) {
            uint32_t width = cmd.arg1 ? cmd.arg1 : 800u;
            uint32_t height = cmd.arg2 ? cmd.arg2 : 600u;
            cv_bytes = hokka_canvas_ring_bytes(width, height);
            cv_view = MapViewOfFile(cv_shm, FILE_MAP_ALL_ACCESS, 0, 0, cv_bytes);
            if (cv_view) {
                double open_ms = 0.0, rb_ms = 0.0;
                char adapter[128] = {}, err[128] = {};
                (void)hokka_gpu_canvas_run_readback_pattern(width, height, static_cast<int>(cmd.arg0),
                                                            cv_view, 1, &open_ms, &rb_ms,
                                                            adapter, sizeof(adapter), err, sizeof(err));
                if (ready_ev) SetEvent(ready_ev);
            }
        }
    }
    if (cv_view) UnmapViewOfFile(cv_view);
    if (ready_ev) CloseHandle(ready_ev);
    CloseHandle(cv_shm);
    UnmapViewOfFile(cmd_ring);
    CloseHandle(cmd_shm);
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && std::strcmp(argv[1], "--helper") == 0) {
        return run_helper(argc, argv);
    }

    const char *power = "low";
    uint32_t load_ms = 500u;
    uint32_t width = 800u, height = 600u;
    int run_id = 1;
    const char *label = "default";
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--power") == 0 && i + 1 < argc) power = argv[++i];
        else if (std::strcmp(argv[i], "--load-ms") == 0 && i + 1 < argc) load_ms = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (std::strcmp(argv[i], "--run") == 0 && i + 1 < argc) run_id = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--label") == 0 && i + 1 < argc) label = argv[++i];
    }
    int high_power = (std::strcmp(power, "high") == 0) ? 1 : 0;

    wchar_t cmd_name[96], cv_name[96], ev_name[96];
    std::swprintf(cmd_name, 96, L"Local\\HokkaCmdRing_%lu_%d", static_cast<unsigned long>(GetCurrentProcessId()), run_id);
    std::swprintf(cv_name, 96, L"Local\\HokkaCmdCanvas_%lu_%d", static_cast<unsigned long>(GetCurrentProcessId()), run_id);
    std::swprintf(ev_name, 96, L"Local\\HokkaCmdReady_%lu_%d", static_cast<unsigned long>(GetCurrentProcessId()), run_id);

    HANDLE cmd_shm = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(HokkaGpuCmdRing), cmd_name);
    auto *cmd_ring = static_cast<HokkaGpuCmdRing *>(MapViewOfFile(cmd_shm, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HokkaGpuCmdRing)));
    std::memset(cmd_ring, 0, sizeof(HokkaGpuCmdRing));

    size_t cv_bytes = hokka_canvas_ring_bytes(width, height);
    HANDLE cv_shm = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, static_cast<DWORD>(cv_bytes), cv_name);
    void *cv_view = MapViewOfFile(cv_shm, FILE_MAP_ALL_ACCESS, 0, 0, cv_bytes);
    std::memset(cv_view, 0, sizeof(HokkaCanvasRingHeader));
    HANDLE ready_ev = CreateEventW(nullptr, FALSE, FALSE, ev_name);

    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t cmd_line[1024] = {};
    std::swprintf(cmd_line, 1024, L"\"%s\" --helper %s %s %s", exe, cmd_name, cv_name, ev_name);
    STARTUPINFOW si = {}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe, cmd_line, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return 1;
    }
    WaitForSingleObject(ready_ev, 5000);
    Sleep(150);

    // 1. Measure standby helper (NO GPU opened yet).
    double standby_pws = 0.0, standby_commit = 0.0;
    read_pid_mem(pi.hProcess, &standby_pws, &standby_commit);
    bool standby_wgpu_loaded = (GetModuleHandleW(L"wgpu_native.dll") != nullptr);

    // 2. Async enqueue OPEN command while page load is simulated (`load_ms`).
    double t_enqueue0 = now_ms();
    HokkaGpuCmd open_cmd = { HOKKA_GPU_CMD_OPEN, static_cast<uint32_t>(high_power), width, height, 0, 0, 0, 0 };
    hokka_gpu_cmd_push(cmd_ring, &open_cmd);
    double enqueue_ms = now_ms() - t_enqueue0;

    if (load_ms > 0) Sleep(load_ms);
    double t_load_done = now_ms();

    // Wait for first frame in seqlock ring.
    auto *hdr = static_cast<HokkaCanvasRingHeader *>(cv_view);
    double deadline = now_ms() + 10000.0;
    while (now_ms() < deadline) {
        LONG seq = InterlockedCompareExchange(&hdr->seq, 0, 0);
        if (seq > 0 && (seq & 1) == 0) break;
        Sleep(1);
    }
    double after_load_ms = now_ms() - t_load_done;
    double total_from_trigger_ms = now_ms() - t_enqueue0;

    HokkaGpuCmd quit_cmd = { HOKKA_GPU_CMD_QUIT, 0, 0, 0, 0, 0, 0, 0 };
    hokka_gpu_cmd_push(cmd_ring, &quit_cmd);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    std::printf("{\"label\":\"%s\",\"power\":\"%s\",\"run\":%d,\"load_ms\":%u,\"standby_pws_mb\":%.2f,\"standby_commit_mb\":%.2f,\"parent_wgpu_loaded\":%s,\"enqueue_ms\":%.4f,\"after_load_to_first_frame_ms\":%.2f,\"total_from_trigger_ms\":%.2f,\"frame_id\":%u}\n",
                label, power, run_id, load_ms, standby_pws, standby_commit,
                standby_wgpu_loaded ? "true" : "false",
                enqueue_ms, after_load_ms, total_from_trigger_ms, hdr->frame_id);

    CloseHandle(ready_ev);
    UnmapViewOfFile(cv_view);
    CloseHandle(cv_shm);
    UnmapViewOfFile(cmd_ring);
    CloseHandle(cmd_shm);
    return 0;
}
