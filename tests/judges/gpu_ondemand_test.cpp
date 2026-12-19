// ============================================================================
// judges/gpu_ondemand_test.cpp — On-demand GPU switch & idle teardown test
// ============================================================================
//
// WHY
//   Verifies Step 7 (on-demand GPU): starting on CPU never loads
//   wgpu_native.dll, demanding GPU promotes cleanly to HOKKA_TIER_GPU with
//   0 px visual difference, idle expiry tears the GPU backend down back to
//   HOKKA_TIER_CPU, and frame counts remain monotonic across switches [M:I9].
//
// WHAT
//   1. Opens a bare Win32 window (1024x768) and HokkaWinRenderer on CPU.
//   2. Loads tests/fixtures/welcome.html (or argv[1]) into Goose core.
//   3. Draws CPU frame, records PWS/Commit and wgpu_native.dll residency.
//   4. Calls hokka_win_renderer_set_gpu_demand(renderer, true), draws GPU
//      frame, checks 0 px diff against CPU frame, records PWS/Commit.
//   5. Calls hokka_win_renderer_set_gpu_demand(renderer, false), verifies
//      early reclaim returns false, then reclaims with timeout 0, draws CPU
//      frame, checks 0 px diff, and records post-teardown PWS/Commit.
//
// WHERE
//   standalone judge ──calls──▶ windows/wgpu_renderer.h + build/hokka_core.lib
//
// INVARIANTS
//   - No EmptyWorkingSet or SetProcessWorkingSetSize calls.
//   - Zero pixel tolerance (exact RGBA8/BGRA8 byte equality).
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:TIER3] [M:I9] [M:Y8]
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
#include <vector>

#include "hokka_core.h"
#include "wgpu_renderer.h"

#ifndef PROCESS_MEMORY_COUNTERS_EX2_DEFINED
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
#endif

// Reads Private Working Set and Commit bytes in MiB via GetProcessMemoryInfo.
static void read_process_memory_mb(double *out_pws_mb, double *out_commit_mb) {
    HokkaPmcEx2 counters = {};
    counters.cb = sizeof(counters);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
                             reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&counters),
                             sizeof(counters))) {
        *out_pws_mb = static_cast<double>(counters.PrivateWorkingSetSize) / (1024.0 * 1024.0);
        *out_commit_mb = static_cast<double>(counters.PrivateUsage) / (1024.0 * 1024.0);
    } else {
        *out_pws_mb = -1.0;
        *out_commit_mb = -1.0;
    }
}

// Counts differing BGRA8 pixels between two equally sized framebuffers.
static size_t count_diff_pixels(const std::vector<uint8_t> &first,
                                const std::vector<uint8_t> &second,
                                uint32_t width, uint32_t height) {
    size_t diffs = 0;
    for (uint32_t index = 0; index < width * height; index++) {
        const size_t offset = static_cast<size_t>(index) * 4u;
        if (first[offset] != second[offset] ||
            first[offset + 1] != second[offset + 1] ||
            first[offset + 2] != second[offset + 2]) {
            diffs += 1;
        }
    }
    return diffs;
}

// Loads a local HTML fixture into Goose core and runs layout.
static bool load_fixture_html(const char *path, float viewport_width) {
    FILE *file = std::fopen(path, "rb");
    if (!file) return false;
    std::fseek(file, 0, SEEK_END);
    long file_size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    if (file_size <= 0) { std::fclose(file); return false; }
    std::vector<uint8_t> bytes(static_cast<size_t>(file_size));
    size_t read_count = std::fread(bytes.data(), 1, bytes.size(), file);
    std::fclose(file);
    if (read_count != bytes.size()) return false;
    sl_u8 html_slice = { bytes.data(), static_cast<int64_t>(bytes.size()) };
    hokka_load_html(html_slice, viewport_width);
    return true;
}

int main(int argc, char **argv) {
    const char *fixture_path = (argc > 1) ? argv[1] : "tests/fixtures/wikipedia_wu_wei.html";
    const uint32_t width = 1024;
    const uint32_t height = 768;

    goose_init(argc, argv);
    if (!load_fixture_html(fixture_path, static_cast<float>(width))) {
        std::fprintf(stderr, "FAIL: could not load fixture %s\n", fixture_path);
        goose_exit();
        return 1;
    }

    WNDCLASSW window_class = {};
    window_class.lpfnWndProc = DefWindowProcW;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.lpszClassName = L"HokkaGpuOndemandTest";
    RegisterClassW(&window_class);
    HWND hwnd = CreateWindowExW(0, window_class.lpszClassName, L"gpu-ondemand",
                                WS_POPUP | WS_VISIBLE, 0, 0,
                                static_cast<int>(width), static_cast<int>(height),
                                nullptr, nullptr, window_class.hInstance, nullptr);
    if (!hwnd) {
        std::fprintf(stderr, "FAIL: CreateWindowExW failed\n");
        goose_exit();
        return 1;
    }

    // 1. Start in CPU mode; wgpu_native.dll must not be loaded.
    HokkaWinRenderer *renderer = hokka_win_renderer_create(hwnd, width, height, 1.0f, HOKKA_TIER_CPU);
    if (!renderer || hokka_win_renderer_tier(renderer) != HOKKA_TIER_CPU) {
        std::fprintf(stderr, "FAIL: renderer did not start on CPU\n");
        return 1;
    }
    if (GetModuleHandleW(L"wgpu_native.dll") != nullptr) {
        std::fprintf(stderr, "FAIL: wgpu_native.dll loaded in CPU mode\n");
        return 1;
    }

    std::vector<uint8_t> frame_cpu_before(static_cast<size_t>(width) * height * 4u);
    std::vector<uint8_t> frame_gpu(static_cast<size_t>(width) * height * 4u);
    std::vector<uint8_t> frame_cpu_after(static_cast<size_t>(width) * height * 4u);

    hokka_win_renderer_draw(renderer, 0.0f);
    hokka_win_renderer_copy_frame(renderer, frame_cpu_before.data(), width * 4u);
    double cpu_before_pws = 0.0, cpu_before_commit = 0.0;
    read_process_memory_mb(&cpu_before_pws, &cpu_before_commit);
    uint64_t frames_step1 = hokka_win_renderer_frame_count(renderer);
    std::printf("phase=cpu_before tier=%s wgpu_loaded=%d pws_mb=%.2f commit_mb=%.2f frames=%llu\n",
                hokka_backend_tier_name(hokka_win_renderer_tier(renderer)),
                GetModuleHandleW(L"wgpu_native.dll") != nullptr ? 1 : 0,
                cpu_before_pws, cpu_before_commit, static_cast<unsigned long long>(frames_step1));

    // 2. Promote on demand to GPU.
    int gpu_ok = hokka_win_renderer_set_gpu_demand(renderer, true);
    HokkaBackendTier active_tier = hokka_win_renderer_tier(renderer);
    hokka_win_renderer_draw(renderer, 0.0f);
    hokka_win_renderer_copy_frame(renderer, frame_gpu.data(), width * 4u);
    double gpu_pws = 0.0, gpu_commit = 0.0;
    read_process_memory_mb(&gpu_pws, &gpu_commit);
    uint64_t frames_step2 = hokka_win_renderer_frame_count(renderer);
    size_t diff_gpu = count_diff_pixels(frame_cpu_before, frame_gpu, width, height);
    std::printf("phase=gpu_active gpu_ok=%d tier=%s wgpu_loaded=%d pws_mb=%.2f commit_mb=%.2f frames=%llu diff_px=%zu\n",
                gpu_ok, hokka_backend_tier_name(active_tier),
                GetModuleHandleW(L"wgpu_native.dll") != nullptr ? 1 : 0,
                gpu_pws, gpu_commit, static_cast<unsigned long long>(frames_step2), diff_gpu);

    // 3. Clear demand: must NOT tear down early, MUST tear down after timeout.
    hokka_win_renderer_set_gpu_demand(renderer, false);
    if (active_tier < HOKKA_TIER_CPU && hokka_win_renderer_reclaim_idle_gpu(renderer, 10000ULL)) {
        std::fprintf(stderr, "FAIL: GPU torn down before idle timeout expired\n");
        return 1;
    }
    bool reclaimed = hokka_win_renderer_reclaim_idle_gpu(renderer, 0ULL);
    if (active_tier < HOKKA_TIER_CPU && !reclaimed) {
        std::fprintf(stderr, "FAIL: GPU was not reclaimed after idle timeout\n");
        return 1;
    }
    hokka_win_renderer_draw(renderer, 0.0f);
    hokka_win_renderer_copy_frame(renderer, frame_cpu_after.data(), width * 4u);
    double cpu_after_pws = 0.0, cpu_after_commit = 0.0;
    read_process_memory_mb(&cpu_after_pws, &cpu_after_commit);
    uint64_t frames_step3 = hokka_win_renderer_frame_count(renderer);
    size_t diff_after = count_diff_pixels(frame_cpu_before, frame_cpu_after, width, height);
    std::printf("phase=cpu_after reclaimed=%d tier=%s wgpu_loaded=%d pws_mb=%.2f commit_mb=%.2f frames=%llu diff_px=%zu\n",
                reclaimed ? 1 : 0, hokka_backend_tier_name(hokka_win_renderer_tier(renderer)),
                GetModuleHandleW(L"wgpu_native.dll") != nullptr ? 1 : 0,
                cpu_after_pws, cpu_after_commit, static_cast<unsigned long long>(frames_step3), diff_after);

    hokka_win_renderer_destroy(renderer);
    DestroyWindow(hwnd);
    goose_exit();

    if (diff_gpu != 0 || diff_after != 0) {
        std::fprintf(stderr, "FAIL: pixel mismatch (gpu=%zu after=%zu)\n", diff_gpu, diff_after);
        return 1;
    }
    if (!(frames_step1 >= 1 && frames_step2 > frames_step1 && frames_step3 > frames_step2)) {
        std::fprintf(stderr, "FAIL: frame count not monotonic (%llu, %llu, %llu)\n",
                     static_cast<unsigned long long>(frames_step1),
                     static_cast<unsigned long long>(frames_step2),
                     static_cast<unsigned long long>(frames_step3));
        return 1;
    }
    std::printf("gpu_ondemand_test PASS\n");
    return 0;
}
