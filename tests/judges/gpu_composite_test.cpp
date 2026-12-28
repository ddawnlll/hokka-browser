// ============================================================================
// judges/gpu_composite_test.cpp — Step D gates D1/D2/D3 verifier
// ============================================================================
//
// WHY
//   Proves shared-memory double-buffered seqlock canvas composite (no DXGI
//   shared handle) keeps the parent process free of GPU drivers (D1),
//   preserves bit-exact pixels inside and outside the canvas (D2), and
//   measures per-frame readback + composite latency at 800x600 & 1920x1080 (D3).
//
// WHERE
//   parent ──spawns──▶ self --helper ──writes──▶ ring shm ──reads──▶ parent CPU fb
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "operating_systems/win32/gpu_canvas_ring.h"

static double now_ms(void) {
    LARGE_INTEGER f = {}, c = {};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

static std::string collect_gpu_modules(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return "";
    MODULEENTRY32W me = {};
    me.dwSize = sizeof(me);
    std::string out;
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
                lower.find("dxgi") != std::string::npos ||
                lower.find("amdvlk") != std::string::npos ||
                lower.find("amdxx") != std::string::npos ||
                lower.find("atidxx") != std::string::npos ||
                lower.find("nvoglv") != std::string::npos ||
                lower.find("nvwgf") != std::string::npos ||
                lower.find("nvldum") != std::string::npos ||
                lower.find("opengl") != std::string::npos) {
                if (!out.empty()) out += ",";
                out += name;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return out;
}

static int run_helper(int argc, char **argv) {
    // --helper <width> <height> <low|high> <shm_name> <iters>
    if (argc < 7) return 2;
    uint32_t width = static_cast<uint32_t>(std::strtoul(argv[2], nullptr, 10));
    uint32_t height = static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10));
    int high_power = (std::strcmp(argv[4], "high") == 0) ? 1 : 0;
    uint32_t iters = static_cast<uint32_t>(std::strtoul(argv[6], nullptr, 10));

    int wlen = MultiByteToWideChar(CP_UTF8, 0, argv[5], -1, nullptr, 0);
    std::wstring shm_name(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, argv[5], -1, &shm_name[0], wlen);

    size_t ring_bytes = hokka_canvas_ring_bytes(width, height);
    HANDLE shm = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, shm_name.c_str());
    void *view = shm ? MapViewOfFile(shm, FILE_MAP_ALL_ACCESS, 0, 0, ring_bytes) : nullptr;
    if (!view) return 3;

    double open_ms = 0.0, readback_ms = 0.0;
    char adapter[128] = {}, err[128] = {};
    int rc = hokka_gpu_canvas_run_readback_pattern(width, height, high_power, view, iters,
                                                   &open_ms, &readback_ms, adapter, sizeof(adapter),
                                                   err, sizeof(err));
    std::string mods = collect_gpu_modules(GetCurrentProcessId());
    std::printf("{\"open_ms\":%.2f,\"readback_ms_median\":%.3f,\"adapter\":\"%s\",\"helper_mods\":\"%s\",\"rc\":%d,\"err\":\"%s\"}\n",
                open_ms, readback_ms, adapter, mods.c_str(), rc, err);
    UnmapViewOfFile(view);
    CloseHandle(shm);
    return rc;
}

int main(int argc, char **argv) {
    if (argc >= 2 && std::strcmp(argv[1], "--helper") == 0) {
        return run_helper(argc, argv);
    }

    uint32_t canvas_w = 800, canvas_h = 600, iters = 9;
    const char *power = "low";
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--w") == 0 && i + 1 < argc) canvas_w = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (std::strcmp(argv[i], "--h") == 0 && i + 1 < argc) canvas_h = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        else if (std::strcmp(argv[i], "--power") == 0 && i + 1 < argc) power = argv[++i];
        else if (std::strcmp(argv[i], "--iters") == 0 && i + 1 < argc) iters = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    }

    uint32_t fb_w = canvas_w + 64u, fb_h = canvas_h + 64u;
    int32_t canvas_x = 32, canvas_y = 32;
    uint32_t fb_stride = fb_w * 4u;
    std::vector<uint8_t> fb(static_cast<size_t>(fb_stride) * fb_h);
    std::vector<uint8_t> fb_bg(static_cast<size_t>(fb_stride) * fb_h);
    for (uint32_t i = 0; i < fb_w * fb_h; i++) {
        fb_bg[i * 4u + 0] = 0x33; fb_bg[i * 4u + 1] = 0x66;
        fb_bg[i * 4u + 2] = 0x99; fb_bg[i * 4u + 3] = 0xFF;
    }
    fb = fb_bg;

    wchar_t shm_name[96] = {};
    std::swprintf(shm_name, 96, L"Local\\HokkaCanvasRing_%lu_%ux%u",
                  static_cast<unsigned long>(GetCurrentProcessId()), canvas_w, canvas_h);
    size_t ring_bytes = hokka_canvas_ring_bytes(canvas_w, canvas_h);
    DWORD hi = static_cast<DWORD>((static_cast<uint64_t>(ring_bytes) >> 32) & 0xFFFFFFFFu);
    DWORD lo = static_cast<DWORD>(ring_bytes & 0xFFFFFFFFu);
    HANDLE shm = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, hi, lo, shm_name);
    void *view = shm ? MapViewOfFile(shm, FILE_MAP_ALL_ACCESS, 0, 0, ring_bytes) : nullptr;
    if (!view) { std::fprintf(stderr, "FAIL: shm\n"); return 1; }
    std::memset(view, 0, sizeof(HokkaCanvasRingHeader));

    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t cmd[1024] = {};
    std::wstring power_w(power, power + std::strlen(power));
    std::swprintf(cmd, 1024, L"\"%s\" --helper %u %u %s %s %u",
                  exe, canvas_w, canvas_h, power_w.c_str(), shm_name, iters);

    STARTUPINFOW si = {}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        std::fprintf(stderr, "FAIL: CreateProcessW\n");
        return 1;
    }
    WaitForSingleObject(pi.hProcess, 30000);
    DWORD exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    // Measure parent CPU integer composite time (3 runs median).
    std::vector<double> comp_times;
    for (int r = 0; r < 3; r++) {
        LONG last_seq = 0;
        fb = fb_bg;
        double t0 = now_ms();
        int ok = hokka_canvas_ring_composite(view, &last_seq, fb.data(), fb_w, fb_h, fb_stride, canvas_x, canvas_y);
        comp_times.push_back(now_ms() - t0);
        if (!ok) { std::fprintf(stderr, "FAIL: composite returned 0 (helper exit=%lu)\n", exit_code); return 1; }
    }
    std::sort(comp_times.begin(), comp_times.end());
    double comp_ms = comp_times[1];

    // Gate D2: verify outside-canvas and inside-canvas bit-exactness.
    std::vector<uint8_t> expected(static_cast<size_t>(canvas_w) * canvas_h * 4u);
    hokka_canvas_expected_pattern(expected.data(), canvas_w, canvas_h);

    size_t outside_diffs = 0, inside_diffs = 0;
    for (uint32_t y = 0; y < fb_h; y++) {
        for (uint32_t x = 0; x < fb_w; x++) {
            const uint8_t *px = &fb[(static_cast<size_t>(y) * fb_w + x) * 4u];
            if (x >= static_cast<uint32_t>(canvas_x) && x < static_cast<uint32_t>(canvas_x) + canvas_w &&
                y >= static_cast<uint32_t>(canvas_y) && y < static_cast<uint32_t>(canvas_y) + canvas_h) {
                uint32_t cx = x - static_cast<uint32_t>(canvas_x);
                uint32_t cy = y - static_cast<uint32_t>(canvas_y);
                const uint8_t *ex = &expected[(static_cast<size_t>(cy) * canvas_w + cx) * 4u];
                if (std::memcmp(px, ex, 4) != 0) inside_diffs++;
            } else {
                const uint8_t *bg = &fb_bg[(static_cast<size_t>(y) * fb_w + x) * 4u];
                if (std::memcmp(px, bg, 4) != 0) outside_diffs++;
            }
        }
    }

    std::string parent_mods = collect_gpu_modules(GetCurrentProcessId());
    std::printf("PARENT canvas=%ux%u power=%s exit=%lu composite_ms_median=%.3f outside_diffs=%zu inside_diffs=%zu parent_gpu_mods=\"%s\"\n",
                canvas_w, canvas_h, power, exit_code, comp_ms, outside_diffs, inside_diffs, parent_mods.c_str());

    UnmapViewOfFile(view);
    CloseHandle(shm);
    return (exit_code == 0 && outside_diffs == 0 && inside_diffs == 0 && parent_mods.empty()) ? 0 : 1;
}
