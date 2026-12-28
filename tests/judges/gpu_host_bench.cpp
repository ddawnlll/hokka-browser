// ============================================================================
// judges/gpu_host_bench.cpp — Gates 1-5 benchmark for on-demand GpuHost
// ============================================================================
//
// WHY
//   Measures Hokka's GpuHost lifecycle across all 5 acceptance gates:
//     Gate 1: idle CPU baseline + loaded GPU module list.
//     Gate 2: active test consumer total Private WS + Commit (parent + helper).
//     Gate 3: post-close total Private WS + Commit (after idle teardown).
//     Gate 4: trigger -> open ms and trigger -> first GPU frame ms.
//     Gate 5: exact 0 px difference across CPU / GPU-active / CPU-after.
//
// WHAT
//   Accepts:
//     gpu_host_bench.exe --gpu-process ...   (helper child mode)
//     gpu_host_bench.exe --mode <inproc|process> --power <low|high>
//                        [--fixture <path>] [--idle-ms <ms>] [--runs <n>]
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1] [M:I9] [M:TIER3]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "hokka_core.h"
#include "operating_systems/win32/gpu_host.h"
#include "wgpu_renderer.h"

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

static bool read_proc_mem(HANDLE proc, double *out_pws_mb, double *out_commit_mb) {
    HokkaPmcEx2 counters = {};
    counters.cb = sizeof(counters);
    if (!GetProcessMemoryInfo(proc, reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                              sizeof(counters))) {
        *out_pws_mb = 0.0;
        *out_commit_mb = 0.0;
        return false;
    }
    *out_pws_mb = static_cast<double>(counters.PrivateWorkingSetSize) / (1024.0 * 1024.0);
    *out_commit_mb = static_cast<double>(counters.PrivateUsage) / (1024.0 * 1024.0);
    return true;
}

static bool read_pid_mem(DWORD pid, double *out_pws_mb, double *out_commit_mb) {
    if (pid == 0) { *out_pws_mb = 0.0; *out_commit_mb = 0.0; return false; }
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!h) { *out_pws_mb = 0.0; *out_commit_mb = 0.0; return false; }
    bool ok = read_proc_mem(h, out_pws_mb, out_commit_mb);
    CloseHandle(h);
    return ok;
}

static std::string collect_gpu_modules(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return "";
    MODULEENTRY32W me = {};
    me.dwSize = sizeof(me);
    std::string found;
    if (Module32FirstW(snap, &me)) {
        do {
            char name[260] = {};
            WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, name, sizeof(name), nullptr, nullptr);
            std::string lower = name;
            for (char &ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (lower.find("wgpu") != std::string::npos ||
                lower.find("vulkan") != std::string::npos ||
                lower.find("d3d12") != std::string::npos ||
                lower.find("d3d11") != std::string::npos ||
                lower.find("d3d10") != std::string::npos ||
                lower.find("dxgi") != std::string::npos ||
                lower.find("amdvlk") != std::string::npos ||
                lower.find("amdxn") != std::string::npos ||
                lower.find("amdxx") != std::string::npos ||
                lower.find("atidxx") != std::string::npos ||
                lower.find("atio") != std::string::npos ||
                lower.find("nvoglv") != std::string::npos ||
                lower.find("nvwgf") != std::string::npos ||
                lower.find("nvldum") != std::string::npos ||
                lower.find("nvlddmkm") != std::string::npos ||
                lower.find("igvk") != std::string::npos ||
                lower.find("igd") != std::string::npos ||
                lower.find("opengl") != std::string::npos ||
                lower.find("d2d1") != std::string::npos ||
                lower.find("dwrite") != std::string::npos) {
                if (!found.empty()) found += ",";
                found += name;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

static size_t count_diff_pixels(const std::vector<uint8_t> &a,
                                const std::vector<uint8_t> &b,
                                uint32_t w, uint32_t h) {
    size_t diffs = 0;
    for (uint32_t i = 0; i < w * h; i++) {
        size_t o = static_cast<size_t>(i) * 4u;
        if (a[o] != b[o] || a[o + 1] != b[o + 1] || a[o + 2] != b[o + 2]) diffs++;
    }
    return diffs;
}

static bool load_fixture(const char *path, float vw) {
    FILE *f = std::fopen(path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 0) { std::fclose(f); return false; }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    size_t got = std::fread(buf.data(), 1, buf.size(), f);
    std::fclose(f);
    if (got != buf.size()) return false;
    sl_u8 s = { buf.data(), static_cast<int64_t>(buf.size()) };
    hokka_load_html(s, vw);
    return true;
}

static double median(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    size_t n = v.size();
    return (n % 2 == 1) ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) * 0.5;
}

static bool g_lost_fired = false;
static void on_test_lost(uint32_t, void *) { g_lost_fired = true; }

int main(int argc, char **argv) {
    if (argc >= 2 && std::strcmp(argv[1], "--gpu-process") == 0) {
        return hokka_gpu_host_run_helper_process(argc, argv);
    }

    HokkaGpuHostMode mode = HOKKA_GPU_MODE_IN_PROCESS;
    HokkaGpuPowerPreference power = HOKKA_GPU_POWER_LOW;
    const char *fixture = "tests/fixtures/wikipedia_wu_wei.html";
    uint32_t idle_ms = 2000u;
    int run_id = 1;

    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            mode = (std::strcmp(argv[++i], "process") == 0)
                ? HOKKA_GPU_MODE_HELPER_PROCESS : HOKKA_GPU_MODE_IN_PROCESS;
        } else if (std::strcmp(argv[i], "--power") == 0 && i + 1 < argc) {
            power = (std::strcmp(argv[++i], "high") == 0)
                ? HOKKA_GPU_POWER_HIGH_PERFORMANCE : HOKKA_GPU_POWER_LOW;
        } else if (std::strcmp(argv[i], "--fixture") == 0 && i + 1 < argc) {
            fixture = argv[++i];
        } else if (std::strcmp(argv[i], "--idle-ms") == 0 && i + 1 < argc) {
            idle_ms = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "--run") == 0 && i + 1 < argc) {
            run_id = std::atoi(argv[++i]);
        }
    }

    const uint32_t width = 1024, height = 768;
    goose_init(argc, argv);
    if (!load_fixture(fixture, static_cast<float>(width))) {
        std::fprintf(stderr, "FAIL: load_fixture %s\n", fixture);
        return 1;
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"HokkaGpuHostBenchWnd";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"GpuHostBench",
                                WS_POPUP | WS_VISIBLE, 0, 0,
                                static_cast<int>(width), static_cast<int>(height),
                                nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) return 1;

    HokkaWinRenderer *renderer = hokka_win_renderer_create(hwnd, width, height, 1.0f, HOKKA_TIER_CPU);
    HokkaGpuHost *host = hokka_gpu_host_create(hwnd, width, height, mode, idle_ms);
    if (!renderer || !host) return 1;

    auto pump = [](DWORD ms) {
        DWORD end = GetTickCount() + ms;
        do {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
            Sleep(10);
        } while (GetTickCount() < end);
    };

    const uint32_t stride = width * 4u;
    std::vector<uint8_t> frame_before(static_cast<size_t>(stride) * height);
    std::vector<uint8_t> frame_after(static_cast<size_t>(stride) * height);

    // Phase 1: CPU idle (Gate 1)
    hokka_win_renderer_draw(renderer, 0.0f);
    hokka_win_renderer_copy_frame(renderer, frame_before.data(), stride);
    pump(200);
    double before_pws = 0.0, before_commit = 0.0;
    read_proc_mem(GetCurrentProcess(), &before_pws, &before_commit);
    std::string mods_before = collect_gpu_modules(GetCurrentProcessId());

    // Phase 2: Acquire test consumer -> open GPU + first frame (Gate 2 & 4)
    uint32_t c1 = hokka_gpu_host_acquire(host, HOKKA_GPU_CONSUMER_TEST, power, on_test_lost, nullptr);
    uint32_t c2 = hokka_gpu_host_acquire(host, HOKKA_GPU_CONSUMER_WEBGL, power, nullptr, nullptr);
    int present_ok = hokka_gpu_host_present_bgra(host, frame_before.data(), stride, 0, 0, width, height, 1);
    pump(300);

    HokkaGpuHostStats st = {};
    hokka_gpu_host_stats(host, &st);
    double parent_act_pws = 0.0, parent_act_commit = 0.0;
    double helper_act_pws = 0.0, helper_act_commit = 0.0;
    read_proc_mem(GetCurrentProcess(), &parent_act_pws, &parent_act_commit);
    if (st.helper_pid) read_pid_mem(st.helper_pid, &helper_act_pws, &helper_act_commit);
    std::string mods_parent_act = collect_gpu_modules(GetCurrentProcessId());
    std::string mods_helper_act = st.helper_pid ? collect_gpu_modules(st.helper_pid) : "";

    // Verify active consumer blocks idle reclaim.
    bool blocked_by_active = !hokka_gpu_host_reclaim_if_idle(host, 0);

    // Phase 3: Release c1 via lose_consumer (webglcontextlost hook), release c2, wait idle_ms.
    g_lost_fired = false;
    hokka_gpu_host_lose_consumer(host, c1);
    bool blocked_by_c2 = !hokka_gpu_host_reclaim_if_idle(host, 0);
    hokka_gpu_host_release(host, c2);
    pump(idle_ms + 250u);
    bool reclaimed = hokka_gpu_host_reclaim_if_idle(host, UINT64_MAX);
    pump(1000u);

    hokka_win_renderer_draw(renderer, 0.0f);
    hokka_win_renderer_copy_frame(renderer, frame_after.data(), stride);
    size_t diff_px = count_diff_pixels(frame_before, frame_after, width, height);

    double after_pws = 0.0, after_commit = 0.0;
    read_proc_mem(GetCurrentProcess(), &after_pws, &after_commit);
    std::string mods_after = collect_gpu_modules(GetCurrentProcessId());

    std::printf(
        "{\"run\":%d,\"mode\":\"%s\",\"power\":\"%s\",\"effective_power\":\"%s\","
        "\"battery_saver\":%s,\"adapter\":\"%s\",\"tier\":\"%s\","
        "\"open_ms\":%.2f,\"first_frame_ms\":%.2f,\"present_ok\":%d,"
        "\"before_pws_mb\":%.2f,\"before_commit_mb\":%.2f,"
        "\"parent_active_pws_mb\":%.2f,\"parent_active_commit_mb\":%.2f,"
        "\"helper_active_pws_mb\":%.2f,\"helper_active_commit_mb\":%.2f,"
        "\"total_active_pws_mb\":%.2f,\"total_active_commit_mb\":%.2f,"
        "\"after_pws_mb\":%.2f,\"after_commit_mb\":%.2f,"
        "\"delta_after_pws_mb\":%.2f,\"delta_after_commit_mb\":%.2f,"
        "\"lost_fired\":%s,\"blocked_active\":%s,\"blocked_c2\":%s,\"reclaimed\":%s,"
        "\"diff_px\":%zu,"
        "\"mods_before\":\"%s\",\"mods_parent_active\":\"%s\",\"mods_helper_active\":\"%s\",\"mods_after\":\"%s\"}\n",
        run_id,
        (mode == HOKKA_GPU_MODE_HELPER_PROCESS) ? "process" : "inproc",
        (power == HOKKA_GPU_POWER_HIGH_PERFORMANCE) ? "high" : "low",
        (st.effective_power == HOKKA_GPU_POWER_HIGH_PERFORMANCE) ? "high" : "low",
        st.battery_saver ? "true" : "false",
        st.adapter_name,
        st.tier_name,
        st.open_ms, st.first_frame_ms, present_ok,
        before_pws, before_commit,
        parent_act_pws, parent_act_commit,
        helper_act_pws, helper_act_commit,
        parent_act_pws + helper_act_pws, parent_act_commit + helper_act_commit,
        after_pws, after_commit,
        after_pws - before_pws, after_commit - before_commit,
        g_lost_fired ? "true" : "false",
        blocked_by_active ? "true" : "false",
        blocked_by_c2 ? "true" : "false",
        reclaimed ? "true" : "false",
        diff_px,
        mods_before.c_str(), mods_parent_act.c_str(), mods_helper_act.c_str(), mods_after.c_str());

    hokka_gpu_host_destroy(host);
    hokka_win_renderer_destroy(renderer);
    DestroyWindow(hwnd);
    goose_exit();
    return 0;
}
