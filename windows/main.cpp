// ============================================================================
// windows/main.cpp — Native Win32 + WebGPU + Direct2D shell for Hokka
// ============================================================================
//
// WHY
//   Drives Hokka's Goose core, host/net_broker.c (WinHTTP + Schannel TLS),
//   real V8 (host/v8-host), DirectWrite @font-face shaper, WIC image decoder,
//   Direct2D Mica chrome (windows/hokka_ui.h), and webgpu.h DX12 draw-on-demand
//   renderer (windows/wgpu_renderer.h) inside a frameless Windows 11 shell.
//
// WHAT
//   - Frameless DPI-aware Win32 main window (1280x800, min 640x420) with
//     Windows 11 Mica backdrop, WM_NCCALCSIZE, WM_NCHITTEST, WM_SETTINGCHANGE
//   - Child canvas HWND covering the client area and hosting HokkaWinRenderer:
//     the Hokka UI chrome document (host/chrome_shell.c) is the window, the
//     page paints in its page rect and docked DevTools in its pane (#148 #201);
//     windows/hokka_ui.cpp keeps chrome state, layout, keys and announcements
//   - Async std::thread fetches (HTML, external CSS, @font-face, <img>, JS)
//     keyed by nav_epoch and posted via WM_APP+1..5 so all Goose exports run
//     strictly on the UI thread [M:EXPORT_CONTRACT]
//   - Tab lifecycle (Active / KeepAlive / Frozen / OnDisk), memory chip &
//     pressure InfoBar, keyboard shortcuts, Semantic IR viewer, Narrator cues
//   - CLI modes: --smoke-check, --screenshot, --capture-devtools, --devtools*,
//     --url, --appearance, --overlay, --width, --height, --js / --no-js,
//     --backend, --probe-backend (E20), --tier-bench (TIER3 judge, E21),
//     --hokka-ui (accepted, no effect: Hokka UI is always on, #148),
//     --bench-panel <file> (E23: native vs Hokka UI memory panel, #198)
//
// WHERE
//   Win32 messages & worker posts (this file)
//     ──calls──▶ hokka_* (build/hokka_core.h, UI thread only [M:Y8])
//     ──calls──▶ hokka_win_ui_* (windows/hokka_ui.h)
//     ──calls──▶ hokka_win_renderer_* (windows/wgpu_renderer.h)
//     ──calls──▶ hokka_net_fetch_ex (host/net_broker.h, worker threads OK)
//     ──calls──▶ hokka_js_* (host/hokka_js_abi.h, UI thread only; none with --no-js)
//
// INVARIANTS
//   - Every Goose export runs exclusively on the UI / goose_init thread.
//   - Remote http(s) pages can never load or navigate to file:// URLs.
//   - Zero idle GPU frames: HokkaWinRenderer draws only on demand [M:I9].
//   - JavaScript defaults to OFF (enable via HOKKA_JS=1 or Ctrl+Shift+J).
//
// MONOGRAPH   [M:Y8] [M:I1] [M:I2] [M:I3] [M:I9] [M:M1c] [M:M2] [M:M3] [M:M4]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <imm.h>
#include <fcntl.h>
#include <io.h>
#include <psapi.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "hokka_core.h"
#include "hokka_theme.h"
#include "hokka_ui.h"
#include "hokka_js_abi.h"
#include "devtools_core.h"
#include "devtools_ui.h"
#include "devtools_win.h"
#include "image.h"
#include "net_broker.h"
#include "scene_painter.h"
#include "page_pointer.h"
#include "devtools_host.h"
#include "shaper.h"
#include "gpu_host.h"
#include "wgpu_renderer.h"
#include "chrome_doc.h"
#include "chrome_shell.h"
#include "devtools_html.h"
#include "chrome_uia.h"
#include "input_win.h"
#include "shell_input.h"
#include "hokka_l10n.h"
#include "hokka_l10n_tables.h"
#include "l10n_settings.h"
#include "l10n_detect_win.h"

// Extended frame-timing entry points implemented in windows/wgpu_renderer.cpp.
bool hokka_win_renderer_draw_ex(HokkaWinRenderer *r, float scroll_y,
                                HokkaFramePlanStats *out_stats,
                                float *out_raster_ms, float *out_upload_ms,
                                float *out_gpu_ms, float *out_total_ms);
int hokka_win_renderer_save_png_ex(HokkaWinRenderer *r, float scroll_y, const wchar_t *png_path,
                                   HokkaFramePlanStats *out_stats, float *out_raster_ms);

static void report_backend_failure(const HokkaWinRenderer *r);

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "ole32.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

// Custom UI-thread completion messages posted by async fetch workers [M:EXPORT_CONTRACT].
enum {
    WM_HOKKA_DOC_READY    = WM_APP + 1,
    WM_HOKKA_CSS_READY    = WM_APP + 2,
    WM_HOKKA_FONT_READY   = WM_APP + 3,
    WM_HOKKA_IMG_READY    = WM_APP + 4,
    WM_HOKKA_SCRIPT_READY = WM_APP + 5,
    WM_HOKKA_NET_EVENT    = WM_APP + 6,
    WM_HOKKA_CHROME_CMD   = WM_APP + 7,   // wParam = HokkaChromeCmd, lParam = its arg, from the UIA bridge (#198)
};

// Goose core lifecycle state/reason values matching core/lifecycle.goose [M:M4].
// Prefixed CORE_* to avoid colliding with HOKKA_TAB_ONDISK in windows/hokka_ui.h.
static constexpr uint8_t CORE_TAB_ACTIVE    = 0;
static constexpr uint8_t CORE_TAB_KEEPALIVE = 1;
static constexpr uint8_t CORE_TAB_FROZEN    = 2;
static constexpr uint8_t CORE_TAB_ONDISK    = 3;
static constexpr uint8_t CORE_TAB_DISCARDED = 4;

static constexpr uint8_t CORE_REASON_SWITCHED      = 2;
static constexpr uint8_t CORE_REASON_OPENED_ASLEEP = 5;

static constexpr uint64_t kDefaultBudgetBytes = 1024ULL * 1024ULL * 1024ULL;
static constexpr float    kWheelScrollStep    = 48.0f;

static const wchar_t kMainWindowClass[]     = L"HokkaMainWindowClass";
static const wchar_t kCanvasWindowClass[]   = L"HokkaCanvasWindowClass";
static const wchar_t kSemIrWindowClass[]    = L"HokkaSemanticIRClass";
static const wchar_t kDevToolsWindowClass[] = L"HokkaDevToolsWindowClass";

// Per-navigation cancellation token shared with background fetch threads.
struct CancelToken {
    volatile int flag = 0;
};

// Shell-side per-tab navigation history and scroll position.
struct ShellTab {
    uint32_t tab_id = 0;
    std::vector<std::string> history;
    int history_index = -1;
    std::string title = "Yeni sekme";
    float scroll_y = 0.0f;
    bool loaded_once = false;
    bool js_disabled = false;
    uint64_t accounted_bytes = 0;
};

// Async payloads posted from std::thread workers back to the UI thread.
struct DocReadyMsg {
    uint64_t epoch = 0;
    std::string requested_url;
    bool push_history = true;
    HokkaFetchResult doc = {};
};

struct CssSheetItem {
    std::vector<uint8_t> bytes;
    std::string base_url;
    std::string url;          // as requested (before redirects)
};

struct CssReadyMsg {
    uint64_t epoch = 0;
    std::string final_url;
    std::vector<CssSheetItem> sheets;
};

struct FontReadyMsg {
    uint64_t epoch = 0;
    std::string family;
    std::string cache_key;
    std::vector<uint8_t> bytes;
};

struct ImgReadyMsg {
    uint64_t epoch = 0;
    uint8_t *rgba = nullptr;
    uint32_t w = 0;
    uint32_t h = 0;
    uint32_t nat_w = 0;
    uint32_t nat_h = 0;
    std::vector<uint32_t> indices;
};

struct ScriptItemBytes {
    uint32_t index = 0;
    std::vector<uint8_t> bytes;
};

struct ScriptReadyMsg {
    uint64_t epoch = 0;
    std::string final_url;
    std::vector<ScriptItemBytes> scripts;
};

struct NetEventMsg {
    std::string method;
    std::string url;
    std::string content_type;
    std::string resp_headers;
    std::string error;
    long status_code = 0;
    size_t transfer_bytes = 0;
    size_t decoded_bytes = 0;
    double dns_us = 0.0;
    double connect_us = 0.0;
    double tls_us = 0.0;
    double ttfb_us = 0.0;
    double total_us = 0.0;
    int blocked = 0;
    int ok = 0;
};

// Global single-window shell state (UI thread owned).
struct AppState {
    // Hokka UI: the chrome document is the whole window (#148).
    bool chrome_loaded = false;
    // Which side owns the current mouse press until its release (#204).
    enum class PointerOwner { None, Chrome, Page };
    PointerOwner ptr_owner = PointerOwner::None;
    HokkaChromeCmd chrome_press_cmd = HOKKA_CHROME_CMD_NONE;   // command under the press
    int32_t chrome_press_arg = -1;      // and its argument
    HokkaChromeUia *chrome_uia = nullptr;  // screen-reader tree of the chrome (#198)
    bool chrome_uia_closed = false;     // canvas destroyed: never recreate the bridge
    std::wstring bench_panel_path;      // --bench-panel: E23 report file (#198)
    HWND main_hwnd = nullptr;
    HWND canvas_hwnd = nullptr;
    HWND ir_hwnd = nullptr;
    HWND ir_edit_hwnd = nullptr;
    HFONT ir_font = nullptr;
    HWND dt_hwnd = nullptr;
    ID2D1HwndRenderTarget *dt_hwnd_rt = nullptr;

    HokkaWinUi *ui = nullptr;
    HokkaWinRenderer *renderer = nullptr;
    HokkaUiState ui_state = {};

    HokkaDevTools *dt = nullptr;
    HokkaDevToolsUI dt_ui = {};
    bool dt_has_focus = false;
    bool dt_mouse_tracking = false;
    DWORD ui_thread_id = 0;
    float last_layout_ms = 0.0f;
    double nav_start_us = 0.0;
    bool v8_console_active = false;
    uint32_t capture_w = 1280;
    uint32_t capture_h = 800;
    bool capture_size_set = false;
    std::string last_v8_console_json;

    float dpi_scale = 1.0f;
    bool headless_mode = false;
    bool js_enabled = false;
    bool no_js = false;          // --no-js: no JS engine for this process [M:JS_ABI]
    HokkaBackendTier backend_want = HOKKA_TIER_CPU;    // low-RAM GDI default; --backend overrides [M:HOKKA_BACKEND]
    HokkaGpuHost *gpu_host = nullptr;                  // single owner of on-demand GPU lifetime
    HokkaGpuHostMode gpu_mode = HOKKA_GPU_MODE_HELPER_PROCESS;
    HokkaGpuPowerPreference gpu_power = HOKKA_GPU_POWER_LOW;
    uint32_t gpu_idle_ms = HOKKA_GPU_DEFAULT_IDLE_MS;
    bool gpu_test_consumer = false;                    // --gpu-test-consumer lifecycle probe
    uint32_t gpu_test_consumer_id = 0;
    bool closing = false;
    bool canvas_mouse_tracking = false;   // TME_LEAVE armed for the page child window
    uint32_t page_cursor = 0;             // CURSOR_* from hokka_pointer_move
    HokkaPagePointer page_pt = {};        // page text selection / drag state
    bool dt_dragging = false;             // left button went down in the DevTools code
    int clicks = 0;                       // quick presses at one spot (word / line select)
    DWORD click_time = 0;
    POINT click_pos = {0, 0};
    LRESULT caption_pressed = HTNOWHERE;  // caption button under a pending left press
    bool was_over_seventy = false;

    uint64_t nav_epoch = 0;
    std::shared_ptr<CancelToken> active_cancel;
    std::unordered_set<std::string> loaded_font_keys;

    std::vector<ShellTab> tabs;
    int active_tab = 0;
    std::string context_link_url;
    std::string context_image_url;
    float context_doc_x = 0.0f;
    float context_doc_y = 0.0f;
    std::string initial_url;
};

static AppState g_app;

// Forward declarations for mutually-referencing shell helpers.
static void navigate_to(const std::string &raw_input, bool push_history);
static void render_page(bool allow_retry = true);
static void refresh_chrome_ui(void);
static void layout_children(void);
static void sync_hokka_shell(void);
static LRESULT caption_button_at(HWND hwnd, int sx, int sy);
static void apply_theme_and_mica(void);
static void show_semantic_ir_window(const char *highlight_url);
static void refresh_devtools_data(const std::string &doc_url);
static void invalidate_devtools(void);
static void note_devtools_resource(const std::string &page_url, bool css, const std::string &url,
                                   const uint8_t *data, size_t len);
static void toggle_devtools(void);
static void close_devtools(void);
static void inspect_element_at(float doc_x, float doc_y);
static void run_page_menu(int cmd);
static void open_page_menu(float doc_x, float doc_y, int client_x, int client_y);
static void execute_devtools_action(const HokkaDevToolsAction &act);

// ---- String & slice helpers -------------------------------------------------

// Builds a Goose slice over caller-owned UTF-8 bytes.
static inline sl_u8 make_slice(const uint8_t *ptr, size_t len) {
    sl_u8 s;
    s.data = const_cast<uint8_t *>(ptr);
    s.len = static_cast<int64_t>(len);
    return s;
}

// Builds a Goose slice from a std::string.
static inline sl_u8 str_slice(const std::string &s) {
    return make_slice(reinterpret_cast<const uint8_t *>(s.data()), s.size());
}

// Hands a fetched document's Content-Type to the core for the next
// hokka_load_html: its charset outranks <meta> in encoding sniffing, and is
// the only label on pages such as Google's ISO-8859-9 reply [M:0.5.2§10d].
// The core clears the hint after each parse, so unfetched pages need no call.
static void set_transport_charset(const char *content_type) {
    size_t n = content_type ? strlen(content_type) : 0;
    hokka_set_doc_charset(make_slice(reinterpret_cast<const uint8_t *>(content_type), n));
}

// Converts UTF-8 bytes of known length to UTF-16.
static std::wstring utf8_to_wide(const char *s, size_t len) {
    if (!s || len == 0) return std::wstring();
    int need = MultiByteToWideChar(CP_UTF8, 0, s, static_cast<int>(len), nullptr, 0);
    if (need <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, static_cast<int>(len), &out[0], need);
    return out;
}

// Converts a NUL-terminated UTF-8 string to UTF-16.
static std::wstring utf8_to_wide(const std::string &s) {
    return utf8_to_wide(s.data(), s.size());
}

// Converts UTF-16 text to UTF-8.
static std::string wide_to_utf8(const wchar_t *w, size_t len) {
    if (!w || len == 0) return std::string();
    int need = WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return std::string();
    std::string out(static_cast<size_t>(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), &out[0], need, nullptr, nullptr);
    return out;
}

// Converts a std::wstring to UTF-8.
static std::string wide_to_utf8(const std::wstring &w) {
    return wide_to_utf8(w.data(), w.size());
}

// Copies UTF-8 text into a fixed-size wchar_t buffer, always NUL-terminating.
static void copy_utf8_to_wbuf(const std::string &src, wchar_t *dst, size_t cap) {
    if (!dst || cap == 0) return;
    std::wstring w = utf8_to_wide(src);
    size_t n = (std::min)(w.size(), cap - 1);
    if (n > 0) wmemcpy(dst, w.data(), n);
    dst[n] = L'\0';
}

// Case-insensitive ASCII prefix test.
static bool starts_with_ci(const std::string &s, const char *prefix) {
    size_t n = strlen(prefix);
    return s.size() >= n && _strnicmp(s.c_str(), prefix, n) == 0;
}

// Trims leading and trailing ASCII whitespace.
static std::string trim_ascii(const std::string &s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}

// Percent-encodes a search query for DuckDuckGo.
static std::string url_encode_query(const std::string &s) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out.push_back('+');
        } else {
            out.push_back('%');
            out.push_back(hex[(c >> 4) & 0xF]);
            out.push_back(hex[c & 0xF]);
        }
    }
    return out;
}

// Converts a Windows filesystem path (e.g. C:\dir\a.html) to file:///C:/dir/a.html.
static std::string path_to_file_url(const std::string &win_path) {
    std::string p = win_path;
    for (char &c : p) {
        if (c == '\\') c = '/';
    }
    if (p.size() >= 2 && std::isalpha(static_cast<unsigned char>(p[0])) && p[1] == ':') {
        return "file:///" + p;
    }
    if (!p.empty() && p[0] == '/') {
        return "file://" + p;
    }
    return "file:///" + p;
}

// Resolves a relative or absolute Windows file path to a canonical file:/// URL.
static std::string local_path_to_file_url(const std::wstring &path_w) {
    wchar_t full[4096] = {};
    DWORD n = GetFullPathNameW(path_w.c_str(), 4096, full, nullptr);
    if (n == 0 || n >= 4096) return path_to_file_url(wide_to_utf8(path_w));
    return path_to_file_url(wide_to_utf8(full, n));
}

// ---- Console / stdio attachment for GUI subsystem --------------------------

// Binds a CRT FILE* stream to an inherited OS handle if MSVC left it unbound.
static void bind_crt_stream_to_handle(FILE *stream, int target_fd, HANDLE h) {
    if (_fileno(stream) >= 0) return;
    FILE *dummy = nullptr;
    if (freopen_s(&dummy, "NUL", "w", stream) != 0) return;
    int fd = _open_osfhandle(reinterpret_cast<intptr_t>(h), _O_TEXT);
    if (fd < 0) return;
    _dup2(fd, target_fd);
    if (fd != target_fd) _close(fd);
    setvbuf(stream, nullptr, _IONBF, 0);
}

// Preserves redirected stdout/stderr pipes for CI and attaches parent console only if missing.
static void init_stdio_handles(void) {
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE h_err = GetStdHandle(STD_ERROR_HANDLE);
    auto is_valid = [](HANDLE h) {
        return h != nullptr && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
    };
    bool out_ok = is_valid(h_out);
    bool err_ok = is_valid(h_err);

    if (out_ok) bind_crt_stream_to_handle(stdout, 1, h_out);
    if (err_ok) bind_crt_stream_to_handle(stderr, 2, h_err);

    if (out_ok && err_ok) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;

    FILE *f = nullptr;
    if (!out_ok) freopen_s(&f, "CONOUT$", "w", stdout);
    if (!err_ok) freopen_s(&f, "CONOUT$", "w", stderr);
}

// ---- V8 network bridge & security gates -------------------------------------

// Bridges V8 ES module and fetch() requests to net_broker [M:M2] [M:M3] [M:Y8].
static void win_v8_fetch(const char *method, const char *url,
                         const char *req_headers, const uint8_t *body, size_t body_len,
                         int32_t redirect_mode, HokkaJsFetchResp *out) {
    memset(out, 0, sizeof(*out));
    HokkaFetchRequest req = {};
    req.url = url;
    req.method = (method && method[0]) ? method : "GET";
    req.req_headers = req_headers;
    req.body = body;
    req.body_len = body_len;
    req.policy = HOKKA_NET_PUBLIC;
    req.redirect = (redirect_mode == 1) ? HOKKA_REDIR_MANUAL
                 : (redirect_mode == 2) ? HOKKA_REDIR_ERROR
                 : HOKKA_REDIR_FOLLOW;
    HokkaFetchResult r = hokka_net_fetch_ex(&req);
    out->ok = r.ok ? 1 : 0;
    out->status_code = static_cast<int32_t>(r.status_code);
    out->body = r.data;
    out->body_len = r.len;
    out->final_url = r.final_url;
    out->content_type = r.content_type;
    out->resp_headers = r.resp_headers;
    memcpy(out->error, r.error, sizeof(out->error));
}

// Releases buffers allocated by win_v8_fetch.
static void win_v8_fetch_free(HokkaJsFetchResp *resp) {
    if (!resp) return;
    free(resp->body);
    free(resp->final_url);
    free(resp->content_type);
    free(resp->resp_headers);
    memset(resp, 0, sizeof(*resp));
}

// Security gate: remote http(s) documents may never load or navigate to file://.
static bool subresource_allowed(const std::string &base_url, const std::string &target_url) {
    if (target_url.empty()) return false;
    bool target_is_file = starts_with_ci(target_url, "file://");
    bool base_is_remote = starts_with_ci(base_url, "http://") || starts_with_ci(base_url, "https://");
    if (base_is_remote && target_is_file) return false;
    return starts_with_ci(target_url, "http://") ||
           starts_with_ci(target_url, "https://") ||
           target_is_file;
}

// Resolves `rel` against `base` using Goose's URL resolver (UI thread only).
static std::string resolve_url(const std::string &rel, const std::string &base) {
    if (rel.empty()) return std::string();
    if (starts_with_ci(rel, "http://") || starts_with_ci(rel, "https://") || starts_with_ci(rel, "file://")) {
        return rel;
    }
    int64_t rlen = 0;
    const uint8_t *res = hokka_url_resolve(str_slice(base), str_slice(rel), &rlen);
    if (res && rlen > 0) {
        return std::string(reinterpret_cast<const char *>(res), static_cast<size_t>(rlen));
    }
    return rel;
}

// Normalizes CLI or address-bar input into a navigable URL.
static std::string normalize_user_url(const std::string &raw) {
    std::string trimmed = trim_ascii(raw);
    if (trimmed.empty()) return std::string();
    if (starts_with_ci(trimmed, "http://") || starts_with_ci(trimmed, "https://") || starts_with_ci(trimmed, "file://")) {
        return trimmed;
    }
    if ((trimmed.size() >= 2 && std::isalpha(static_cast<unsigned char>(trimmed[0])) && trimmed[1] == ':') ||
        (trimmed.size() >= 2 && trimmed[0] == '\\' && trimmed[1] == '\\')) {
        return local_path_to_file_url(utf8_to_wide(trimmed));
    }
    std::wstring wtry = utf8_to_wide(trimmed);
    DWORD attr = wtry.empty() ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(wtry.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return local_path_to_file_url(wtry);
    }
    if (trimmed.find('.') != std::string::npos && trimmed.find(' ') == std::string::npos) {
        return "https://" + trimmed;
    }
    return "https://duckduckgo.com/html/?q=" + url_encode_query(trimmed);
}

// Locates bundled fixtures/welcome.html relative to the executable or CWD.
static std::string bundled_welcome_url(void) {
    wchar_t exe[4096] = {};
    DWORD n = GetModuleFileNameW(nullptr, exe, 4096);
    if (n > 0 && n < 4096) {
        std::wstring dir(exe, n);
        for (int up = 0; up < 3; up++) {
            size_t slash = dir.find_last_of(L"\\/");
            if (slash == std::wstring::npos) break;
            dir.resize(slash);
            const wchar_t *suffixes[] = { L"\\welcome.html", L"\\fixtures\\welcome.html" };
            for (const wchar_t *suf : suffixes) {
                std::wstring cand = dir + suf;
                if (GetFileAttributesW(cand.c_str()) != INVALID_FILE_ATTRIBUTES) {
                    return local_path_to_file_url(cand);
                }
            }
        }
    }
    return local_path_to_file_url(L"fixtures\\welcome.html");
}

// ---- Tab & URL metadata helpers ---------------------------------------------

// Returns the currently active tab pointer, or nullptr if none.
static ShellTab *active_tab_ptr(void) {
    if (g_app.active_tab >= 0 && static_cast<size_t>(g_app.active_tab) < g_app.tabs.size()) {
        return &g_app.tabs[static_cast<size_t>(g_app.active_tab)];
    }
    return nullptr;
}

// Returns the active URL for `t`, or an empty string.
static std::string tab_current_url(const ShellTab &t) {
    if (t.history_index >= 0 && static_cast<size_t>(t.history_index) < t.history.size()) {
        return t.history[static_cast<size_t>(t.history_index)];
    }
    return std::string();
}

// Splits a URL into host and path components for the sidebar tab row.
static void extract_url_host_path(const std::string &url, std::string &host, std::string &path) {
    host.clear();
    path.clear();
    if (url.empty()) return;
    if (starts_with_ci(url, "file://")) {
        host = "local";
        size_t slash = url.find_last_of("/\\");
        path = (slash != std::string::npos) ? url.substr(slash + 1) : url;
        return;
    }
    size_t sep = url.find("://");
    size_t start = (sep != std::string::npos) ? (sep + 3) : 0;
    size_t slash = url.find('/', start);
    if (slash == std::string::npos) {
        host = url.substr(start);
        path = "/";
    } else {
        host = url.substr(start, slash - start);
        path = url.substr(slash);
    }
}

// ---- Window chrome, Mica & layout -------------------------------------------

// Applies Windows 11 Mica backdrop, rounded corners, and dark titlebar attribute.
static void apply_dwm_mica(HWND hwnd, bool dark) {
    if (!hwnd) return;
    BOOL use_dark = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &use_dark, sizeof(use_dark));
    int corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    int backdrop = 2; // DWMSBT_MAINWINDOW (Mica)
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    MARGINS m = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &m);
}

// Returns the physical canvas width/height and logical viewport width.
static void get_canvas_metrics(uint32_t *out_wpx, uint32_t *out_hpx, float *out_vw_dip) {
    RECT rc = { 0, 0, 960, 720 };
    if (g_app.ui) {
        hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &rc);
    } else if (g_app.canvas_hwnd) {
        GetClientRect(g_app.canvas_hwnd, &rc);
    }
    uint32_t wpx = static_cast<uint32_t>((std::max)(1L, rc.right - rc.left));
    uint32_t hpx = static_cast<uint32_t>((std::max)(1L, rc.bottom - rc.top));
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    if (out_wpx) *out_wpx = wpx;
    if (out_hpx) *out_hpx = hpx;
    if (out_vw_dip) *out_vw_dip = (std::max)(320.0f, static_cast<float>(wpx) / scale);
}

// Returns the maximum valid scroll_y in logical DIPs for the current page.
static float max_scroll_y(void) {
    uint32_t hpx = 1;
    get_canvas_metrics(nullptr, &hpx, nullptr);
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    float vh = (std::max)(1.0f, static_cast<float>(hpx) / scale);
    float ms = hokka_content_height() - vh;
    return (ms > 0.0f) ? ms : 0.0f;
}

// Clamps `scroll_y` to [0, max_scroll_y()] and updates the active tab record.
static float clamp_scroll_y(float y) {
    float ms = max_scroll_y();
    if (y < 0.0f) y = 0.0f;
    if (y > ms) y = ms;
    if (ShellTab *t = active_tab_ptr()) t->scroll_y = y;
    return y;
}

// Populates a Zaman frame timing sample from Goose stage timings and renderer stats.
static HokkaDtFrameSample make_dt_frame_sample(const HokkaFramePlanStats &pstats,
                                               float raster_ms, float upload_ms,
                                               float gpu_ms, float total_ms,
                                               bool include_stage_timings) {
    HokkaDtFrameSample s = {};
    if (include_stage_timings) {
        StageTimings_g st = hokka_stage_timings();
        float core_layout = static_cast<float>((st.layout_us_g + st.css_compute_us_g) / 1000.0);
        float core_scene = static_cast<float>(st.html_parse_us_g / 1000.0);
        s.layout_ms = (g_app.last_layout_ms > 0.0f) ? g_app.last_layout_ms : core_layout;
        s.scene_ms = core_scene;
    }
    s.frame_plan_ms = 0.14f;
    s.raster_ms = raster_ms;
    uint32_t total_items = pstats.text_items + pstats.image_items + pstats.rect_items;
    if (raster_ms > 0.0f && total_items > 0) {
        float inv = raster_ms / static_cast<float>(total_items);
        s.raster_text_ms = static_cast<float>(pstats.text_items) * inv;
        s.raster_image_ms = static_cast<float>(pstats.image_items) * inv;
        s.raster_rect_ms = static_cast<float>(pstats.rect_items) * inv;
    } else if (raster_ms > 0.0f) {
        s.raster_rect_ms = raster_ms;
    }
    s.upload_ms = upload_ms;
    s.gpu_present_ms = gpu_ms;
    float sum = s.layout_ms + s.scene_ms + s.frame_plan_ms + s.raster_ms + s.upload_ms + s.gpu_present_ms;
    s.total_ms = (total_ms > 0.0f) ? (total_ms + s.layout_ms + s.scene_ms) : sum;
    s.plan_stats = pstats;
    return s;
}

// Converts canvas client pixels to document coordinates (CSS px + scroll).
static void canvas_doc_point(int cx, int cy, float *dx, float *dy) {
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    ShellTab *tab = active_tab_ptr();
    *dx = static_cast<float>(cx) / scale;
    *dy = static_cast<float>(cy) / scale + (tab ? tab->scroll_y : 0.0f);
}

// Copies the core's selected text as UTF-8 (empty when nothing is selected).
static std::string selection_text_utf8(void) {
    int64_t len = 0;
    const uint8_t *p = hokka_selection_text(&len);
    if (!p || len <= 0) return std::string();
    return std::string(reinterpret_cast<const char *>(p), static_cast<size_t>(len));
}

static constexpr UINT_PTR kPagePresentRetryTimer = 1; // owned by the canvas HWND
static constexpr UINT_PTR kGpuIdleTimer          = 2; // one-shot teardown timer while GPU is idle

// Updates the active tab's ledger GPU surface bytes to match the live GPU host.
static void sync_active_tab_gpu_bytes(void) {
    ShellTab *tab = active_tab_ptr();
    if (!tab) return;
    bool gpu_active = g_app.gpu_host && hokka_gpu_host_is_open(g_app.gpu_host);
    uint32_t wpx = 1, hpx = 1;
    get_canvas_metrics(&wpx, &hpx, nullptr);
    hokka_tab_set_gpu_bytes(tab->tab_id,
                            gpu_active ? static_cast<uint64_t>(wpx) * hpx * 4ULL * 2ULL : 0ULL);
}

// Reconciles the idle teardown timer with GpuHost's consumer count.
// Pages always render on CPU; GPU opens only when an explicit consumer acquires it.
static void sync_gpu_demand(void) {
    if (!g_app.gpu_host || !g_app.canvas_hwnd) return;
    sync_active_tab_gpu_bytes();
    if (hokka_gpu_host_consumer_count(g_app.gpu_host) > 0) {
        KillTimer(g_app.canvas_hwnd, kGpuIdleTimer);
    } else if (hokka_gpu_host_is_open(g_app.gpu_host)) {
        SetTimer(g_app.canvas_hwnd, kGpuIdleTimer, g_app.gpu_idle_ms, nullptr);
    }
}

// Presents on demand; an unsuccessful present can schedule one delayed retry [M:I9].
static void render_page(bool allow_retry) {
    if (!g_app.renderer || !g_app.canvas_hwnd) return;
    if (!IsWindowVisible(g_app.canvas_hwnd)) return;
    ShellTab *t = active_tab_ptr();
    float sy = clamp_scroll_y(t ? t->scroll_y : 0.0f);
    HokkaFramePlanStats pstats = {};
    float raster_ms = 0.0f, upload_ms = 0.0f, gpu_ms = 0.0f, total_ms = 0.0f;
    KillTimer(g_app.canvas_hwnd, kPagePresentRetryTimer);
    if (!hokka_win_renderer_draw_ex(g_app.renderer, sy, &pstats,
                                    &raster_ms, &upload_ms, &gpu_ms, &total_ms)) {
        if (allow_retry) SetTimer(g_app.canvas_hwnd, kPagePresentRetryTimer, 16, nullptr);
        return;
    }
    if (g_app.gpu_host && hokka_gpu_host_is_open(g_app.gpu_host)) {
        uint32_t frame_w = 0, frame_h = 0;
        hokka_win_renderer_size(g_app.renderer, &frame_w, &frame_h);
        if (frame_w > 0 && frame_h > 0) {
            uint32_t stride = frame_w * 4u;
            std::vector<uint8_t> pixels(static_cast<size_t>(stride) * frame_h);
            if (hokka_win_renderer_copy_frame(g_app.renderer, pixels.data(), stride)) {
                (void)hokka_gpu_host_present_bgra(g_app.gpu_host, pixels.data(), stride,
                                                  0, 0, frame_w, frame_h, 1);
            }
        }
    }

    if (g_app.dt) {
        HokkaDtFrameSample s = make_dt_frame_sample(
            pstats, raster_ms, upload_ms, gpu_ms, total_ms, true);
        hokka_devtools_record_frame(g_app.dt, &s);
        float lcp_ms = (g_app.nav_start_us > 0.0)
            ? static_cast<float>((hokka_monotonic_us() - g_app.nav_start_us) / 1000.0)
            : s.total_ms;
        hokka_devtools_set_web_vitals(g_app.dt, lcp_ms, 0.0f, 0.0f);
        g_app.last_layout_ms = 0.0f;
        invalidate_devtools();
    }

    // Chrome paints the page holes in the page's canvas color; repaint it on change.
    uint32_t bg = hokka_canvas_bg_color();
    if ((bg >> 24) == 0) bg = 0xFFFFFFFFu;   // same fallback as the renderer
    if (bg != g_app.ui_state.page_bg_argb) {
        g_app.ui_state.page_bg_argb = bg;
        if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
    }
}

// Closes an open flyout / menu / popover. A click on the page while one is open
// only dismisses it, as a WinUI light-dismiss flyout does. Returns true if it did.
static bool dismiss_open_overlay(void) {
    HokkaOverlayKind ov = g_app.ui_state.overlay;
    if (ov == HOKKA_OVERLAY_NONE || ov == HOKKA_OVERLAY_PRESSURE) return false;
    g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
    sync_hokka_shell();
    return true;
}

// Returns the effective layout viewport width (honoring Ortam device override).
static float effective_layout_vw(float canvas_vw) {
    if (g_app.dt && g_app.dt->ortam.device != HOKKA_DT_DEV_DESKTOP && g_app.dt->ortam.viewport_w > 0) {
        return static_cast<float>(g_app.dt->ortam.viewport_w);
    }
    return canvas_vw;
}

// Measures hokka_recompute_and_layout() duration for DevTools Zaman frame samples.
static void run_recompute_and_layout(float canvas_vw) {
    double t0 = hokka_monotonic_us();
    hokka_recompute_and_layout(effective_layout_vw(canvas_vw));
    g_app.last_layout_ms += static_cast<float>((hokka_monotonic_us() - t0) / 1000.0);
}

// Measures hokka_layout() duration for DevTools Zaman frame samples.
static void run_layout_only(float canvas_vw) {
    double t0 = hokka_monotonic_us();
    hokka_layout(effective_layout_vw(canvas_vw));
    g_app.last_layout_ms += static_cast<float>((hokka_monotonic_us() - t0) / 1000.0);
}

// Relayouts and repaints only when the core reports a pointer-driven restyle;
// a plain move changes nothing on screen, so it costs no frame.
static void pointer_refresh_page(void) {
    if (!hokka_pointer_needs_layout()) return;
    float vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &vw);
    run_recompute_and_layout(vw);
    if (g_app.canvas_hwnd) InvalidateRect(g_app.canvas_hwnd, nullptr, FALSE);
}

// Positions canvas_hwnd to hokka_win_ui_canvas_rect and resizes the GPU surface.
static void layout_children(void) {
    if (!g_app.ui || !g_app.canvas_hwnd) return;
    // Full-screen DevTools covers the page; the renderer still draws the pane
    // and the chrome, so the canvas stays shown (#201).
    bool cover_page = g_app.ui_state.devtools_open && g_app.ui_state.devtools_mode == HOKKA_DT_WIN_MAX;
    ShowWindow(g_app.canvas_hwnd, SW_SHOWNA);

    RECT rc = {};
    hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &rc);
    int w = (std::max)(1, static_cast<int>(rc.right - rc.left));
    // The canvas is the whole window; the page is a rect inside it (#148).
    RECT cl = {};
    GetClientRect(g_app.main_hwnd, &cl);
    int cw = (std::max)(1, static_cast<int>(cl.right)), ch = (std::max)(1, static_cast<int>(cl.bottom));
    SetWindowPos(g_app.canvas_hwnd, nullptr, 0, 0, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
    if (g_app.renderer) {
        hokka_win_renderer_resize(g_app.renderer, static_cast<uint32_t>(cw),
                                  static_cast<uint32_t>(ch), g_app.dpi_scale);
    }
    if (g_app.gpu_host) {
        hokka_gpu_host_resize(g_app.gpu_host, static_cast<uint32_t>(cw), static_cast<uint32_t>(ch));
    }
    sync_hokka_shell();
    if (hokka_dom_node_count() > 0 && !cover_page) {
        float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
        float vw = (std::max)(320.0f, static_cast<float>(w) / scale);
        hokka_selection_clear();
        run_recompute_and_layout(vw);
        render_page();
    }
}

// Lightweight theme and process memory helpers (mirroring windows/hokka_theme.h).

// Resolves whether dark mode should be active (-1 follow system, 0 light, 1 dark).
static bool resolve_dark_mode(int theme_override) {
    if (theme_override == 1) return true;
    if (theme_override == 0) return false;
    DWORD light = 1;
    DWORD size = sizeof(DWORD);
    LSTATUS st = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    return (st == ERROR_SUCCESS) && (light == 0);
}

// Queries the current process working set in bytes via PROCESS_MEMORY_COUNTERS_EX.
static uint64_t query_process_working_set(void) {
    PROCESS_MEMORY_COUNTERS_EX pm = {};
    pm.cb = sizeof(pm);
    if (GetProcessMemoryInfo(GetCurrentProcess(),
                             reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pm),
                             sizeof(pm))) {
        return static_cast<uint64_t>(pm.WorkingSetSize);
    }
    return 0;
}

// Refreshes theme, DWM dark titlebar, and Goose prefers-color-scheme [M:I9].
static void apply_theme_and_mica(void) {
    bool dark = resolve_dark_mode(g_app.ui_state.theme);
    apply_dwm_mica(g_app.main_hwnd, dark);
    if (g_app.dt_hwnd) apply_dwm_mica(g_app.dt_hwnd, dark);
    hokka_set_preferred_dark(dark ? 1 : 0);
    if (hokka_dom_node_count() > 0) {
        float vw = 900.0f;
        get_canvas_metrics(nullptr, nullptr, &vw);
        hokka_selection_clear();
        run_recompute_and_layout(vw);
        render_page();
    }
    if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
    if (g_app.dt_hwnd)   InvalidateRect(g_app.dt_hwnd, nullptr, FALSE);
}

// Syncs HokkaUiState from live Goose core tab/ledger state and OS process memory [M:HOKKA_LEDGER].
static void refresh_chrome_ui(void) {
    int64_t tlen = 0;
    const uint8_t *tptr = hokka_doc_title(&tlen);
    std::string doc_title = (tptr && tlen > 0)
        ? std::string(reinterpret_cast<const char *>(tptr), static_cast<size_t>(tlen))
        : "Hokka";

    uint32_t wpx = 1, hpx = 1;
    get_canvas_metrics(&wpx, &hpx, nullptr);
    uint64_t surf_bytes = static_cast<uint64_t>(wpx) * static_cast<uint64_t>(hpx) * 4ULL * 2ULL;

    if (ShellTab *act = active_tab_ptr()) {
        if (act->loaded_once && !doc_title.empty()) act->title = doc_title;
        hokka_tab_set_gpu_bytes(act->tab_id, surf_bytes);
        act->accounted_bytes = hokka_ledger_total_bytes();
    }

    uint64_t ws_bytes = query_process_working_set();
    uint64_t ledger_bytes = hokka_ledger_total_bytes();
    uint64_t used_bytes = (ws_bytes > 0) ? ws_bytes : ledger_bytes;

    g_app.ui_state.budget_bytes = kDefaultBudgetBytes;
    g_app.ui_state.used_bytes = used_bytes;
    g_app.ui_state.js_enabled = g_app.js_enabled;
    g_app.ui_state.maximized = (g_app.main_hwnd && IsZoomed(g_app.main_hwnd) != FALSE);
    g_app.ui_state.active_tab = g_app.active_tab;

    int count = static_cast<int>((std::min)(g_app.tabs.size(), static_cast<size_t>(HOKKA_UI_MAX_TABS)));
    g_app.ui_state.tab_count = count;
    for (int i = 0; i < count; i++) {
        ShellTab &t = g_app.tabs[static_cast<size_t>(i)];
        HokkaUiTabInfo &dst = g_app.ui_state.tabs[i];
        memset(&dst, 0, sizeof(dst));

        uint8_t cst = t.tab_id ? hokka_tab_state(t.tab_id) : CORE_TAB_DISCARDED;
        if (cst == CORE_TAB_ONDISK || cst == CORE_TAB_DISCARDED) {
            t.accounted_bytes = 0;
            dst.state = HOKKA_TAB_ONDISK;
        } else if (cst == CORE_TAB_FROZEN) {
            t.accounted_bytes = hokka_tab_gpu_bytes(t.tab_id);
            dst.state = HOKKA_TAB_ASLEEP;
        } else {
            if (i == g_app.active_tab) t.accounted_bytes = ledger_bytes;
            dst.state = HOKKA_TAB_AWAKE;
            dst.live = (cst == CORE_TAB_KEEPALIVE);
        }

        uint64_t mb_bytes = (i == g_app.active_tab) ? used_bytes : t.accounted_bytes;
        dst.mb = static_cast<uint32_t>((mb_bytes + 524288ULL) / (1024ULL * 1024ULL));

        std::string host, path;
        extract_url_host_path(tab_current_url(t), host, path);
        copy_utf8_to_wbuf(t.title.empty() ? "Yeni sekme" : t.title, dst.title, 128);
        copy_utf8_to_wbuf(host, dst.host, 128);
        copy_utf8_to_wbuf(path, dst.path, 256);

        int64_t rlen = 0;
        const uint8_t *rptr = t.tab_id ? hokka_tab_reason(t.tab_id, &rlen) : nullptr;
        if (rptr && rlen > 0) {
            std::string reason(reinterpret_cast<const char *>(rptr), static_cast<size_t>(rlen));
            copy_utf8_to_wbuf(reason, dst.reason, 128);
        }
    }

    bool over70 = static_cast<double>(used_bytes) >= static_cast<double>(kDefaultBudgetBytes) * 0.70;
    if (over70 && !g_app.was_over_seventy && g_app.ui_state.overlay == HOKKA_OVERLAY_NONE) {
        g_app.ui_state.overlay = HOKKA_OVERLAY_PRESSURE;
        if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Bellek b\u00fct\u00e7esinin y\u00fczde 70\u2019i doldu");
    }
    g_app.was_over_seventy = over70;
    sync_hokka_shell();

    if (g_app.main_hwnd) {
        ShellTab *act = active_tab_ptr();
        std::string wtitle = (act && !act->title.empty()) ? (act->title + " - Hokka") : "Hokka";
        SetWindowTextW(g_app.main_hwnd, utf8_to_wide(wtitle).c_str());
        InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
    }
}

// ---- Async resource & document loading --------------------------------------

// Spawns detached worker threads to fetch newly discovered @font-face entries [M:0.5.2§10b].
static void queue_font_faces(uint32_t start_idx, uint32_t end_idx, const std::string &base_url,
                             uint64_t epoch, const std::shared_ptr<CancelToken> &cancel) {
    uint32_t fcount = hokka_font_face_count();
    if (end_idx > fcount) end_idx = fcount;

    struct FontJob { std::string fam, url, key; };
    std::vector<FontJob> jobs;
    for (uint32_t i = start_idx; i < end_idx; i++) {
        int64_t flen = 0, slen = 0;
        const uint8_t *fam = hokka_font_face_family(i, &flen);
        const uint8_t *src = hokka_font_face_src(i, &slen);
        if (!fam || flen <= 0 || !src || slen <= 0) continue;

        std::string fam_s(reinterpret_cast<const char *>(fam), static_cast<size_t>(flen));
        std::string src_s(reinterpret_cast<const char *>(src), static_cast<size_t>(slen));
        std::string resolved = resolve_url(src_s, base_url);
        if (!subresource_allowed(base_url, resolved)) continue;

        std::string key = fam_s + "|" + resolved;
        for (char &c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (g_app.loaded_font_keys.count(key)) continue;
        g_app.loaded_font_keys.insert(key);
        jobs.push_back({ fam_s, resolved, key });
    }
    if (jobs.empty()) return;

    HWND hwnd = g_app.main_hwnd;
    std::thread([jobs = std::move(jobs), epoch, cancel, hwnd]() {
        for (const FontJob &job : jobs) {
            if (cancel->flag || g_app.closing) return;
            HokkaFetchResult fres = hokka_net_fetch(job.url.c_str(), HOKKA_NET_PUBLIC, &cancel->flag);
            auto *msg = new FontReadyMsg();
            msg->epoch = epoch;
            msg->family = job.fam;
            msg->cache_key = job.key;
            if (fres.ok && fres.len > 0 && fres.data) {
                msg->bytes.assign(fres.data, fres.data + fres.len);
            }
            hokka_net_free(&fres);
            if (!hwnd || g_app.closing || !PostMessageW(hwnd, WM_HOKKA_FONT_READY, 0, reinterpret_cast<LPARAM>(msg))) {
                delete msg;
            }
        }
    }).detach();
}

// Escapes the HTML-significant characters so error text cannot inject markup.
static std::string escape_html_text(const std::string &text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (char ch : text) {
        switch (ch) {
            case '&': escaped += "&amp;"; break;
            case '<': escaped += "&lt;"; break;
            case '>': escaped += "&gt;"; break;
            case '"': escaped += "&quot;"; break;
            case '\'': escaped += "&#39;"; break;
            default: escaped += ch; break;
        }
    }
    return escaped;
}

// Loads the built-in error page shown when a document fetch fails.
// `title` is already localized; `message` is the raw network error, shown as a
// technical detail. The hint text comes from the l10n catalog.
static void load_error_page(const std::string &title, const std::string &message) {
    std::string html =
        "<!doctype html><html lang='" +
        std::string(hokka_l10n_tag_for_locale(hokka_l10n_current_locale())) +
        "'><head><meta charset='utf-8'><title>" + escape_html_text(title) + "</title>"
        "<style>body{margin:0;padding:48px 24px;background:#f3f4f6;color:#111827;font-family:'Segoe UI',sans-serif;}"
        ".card{max-width:560px;margin:0 auto;background:#fff;border:1px solid #e5e7eb;border-radius:12px;padding:28px;}"
        "h1{margin:0 0 12px;color:#991b1b;font-size:22px;font-weight:600;}"
        "p{margin:0 0 16px;color:#4b5563;font-size:15px;line-height:1.5;}"
        "code{display:block;padding:10px 12px;background:#f3f4f6;border-radius:6px;color:#6b7280;font-family:Consolas,monospace;font-size:13px;}"
        "</style></head>"
        "<body><div class='card'><h1>" + escape_html_text(title) + "</h1>"
        "<p>" + std::string(hokka_l10n_text(HOKKA_L10N_ID_PAGE_COULD_NOT_LOAD_HINT)) + "</p>"
        "<code>" + escape_html_text(message) + "</code></div></body></html>";
    float vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &vw);
    hokka_image_clear_all();
    hokka_win_shaper_reset_fonts();
    g_app.loaded_font_keys.clear();
    hokka_selection_clear();
    hokka_load_html(str_slice(html), vw);
    if (g_app.dt) {
        hokka_devtools_set_document_source(g_app.dt, "error.html", "about:error",
                                           html.data(), html.size());
    }
    if (ShellTab *t = active_tab_ptr()) t->scroll_y = 0.0f;
    render_page();
    refresh_chrome_ui();
}

// Starts async subresource fetches (CSS, images, scripts) on background std::threads.
static void start_subresource_fetches(const std::string &final_url, uint64_t epoch,
                                      const std::shared_ptr<CancelToken> &cancel, bool run_js) {
    // 1. Collect all Goose-stored subresource URLs on the UI thread [M:EXPORT_CONTRACT].
    std::vector<std::string> css_urls;
    uint32_t css_n = hokka_ext_css_count();
    for (uint32_t i = 0; i < css_n; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        std::string u = resolve_url(std::string(reinterpret_cast<const char *>(href), static_cast<size_t>(hlen)), final_url);
        if (subresource_allowed(final_url, u)) css_urls.push_back(std::move(u));
    }

    struct ImgGroup { std::string url; std::vector<uint32_t> indices; uint32_t target_w = 0; uint32_t target_h = 0; };
    std::vector<ImgGroup> img_groups;
    std::unordered_map<std::string, size_t> img_map;
    uint32_t img_n = hokka_image_count();
    for (uint32_t i = 0; i < img_n; i++) {
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        std::string u = resolve_url(std::string(reinterpret_cast<const char *>(isrc), static_cast<size_t>(ilen)), final_url);
        if (!subresource_allowed(final_url, u)) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        auto it = img_map.find(u);
        if (it == img_map.end()) {
            img_map[u] = img_groups.size();
            img_groups.push_back({ std::move(u), { i } });
        } else {
            img_groups[it->second].indices.push_back(i);
        }
    }

    // #127: freeze each URL's largest physical display box on the Goose thread.
    // Explicit CSS/HTML sizes need no intrinsic probe; auto-sized images keep
    // intrinsic decode until a later layout-driven pass.
    float layout_vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &layout_vw);
    float decode_scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    for (auto &grp : img_groups) {
        for (uint32_t idx : grp.indices) {
            uint64_t box = hokka_image_target_size(idx, 0, 0, layout_vw, decode_scale);
            uint32_t bw = static_cast<uint32_t>(box >> 32);
            uint32_t bh = static_cast<uint32_t>(box & 0xffffffffu);
            if (bw > grp.target_w) grp.target_w = bw;
            if (bh > grp.target_h) grp.target_h = bh;
        }
    }

    struct ScriptJob { uint32_t index; std::string url; };
    std::vector<ScriptJob> script_jobs;
    uint32_t script_n = hokka_script_count();
    if (run_js) {
        for (uint32_t i = 0; i < script_n; i++) {
            int64_t slen = 0;
            const uint8_t *ssrc = hokka_script_src(i, &slen);
            if (!ssrc || slen <= 0) continue;
            std::string u = resolve_url(std::string(reinterpret_cast<const char *>(ssrc), static_cast<size_t>(slen)), final_url);
            if (subresource_allowed(final_url, u)) script_jobs.push_back({ i, std::move(u) });
        }
    }

    HWND hwnd = g_app.main_hwnd;

    // 2. Bounded concurrent image fetch + WIC decode (max 4 worker threads).
    if (!img_groups.empty()) {
        auto shared_imgs = std::make_shared<std::vector<ImgGroup>>(std::move(img_groups));
        auto next_idx = std::make_shared<std::atomic<size_t>>(0);
        size_t workers = (std::min)(static_cast<size_t>(4), shared_imgs->size());
        for (size_t w = 0; w < workers; w++) {
            std::thread([shared_imgs, next_idx, epoch, cancel, hwnd]() {
                for (;;) {
                    if (cancel->flag || g_app.closing) return;
                    size_t idx = next_idx->fetch_add(1);
                    if (idx >= shared_imgs->size()) return;
                    const ImgGroup &grp = (*shared_imgs)[idx];
                    HokkaFetchResult im = hokka_net_fetch(grp.url.c_str(), HOKKA_NET_PUBLIC, &cancel->flag);
                    uint32_t dw = 0, dh = 0, iw = 0, ih = 0;
                    bool probed = im.ok && im.len > 0 && !cancel->flag &&
                                  hokka_image_probe(im.data, im.len, &iw, &ih);
                    uint8_t *rgba = (im.ok && im.len > 0 && !cancel->flag)
                        ? hokka_image_decode_rgba_sized(im.data, im.len,
                                                        grp.target_w, grp.target_h, &dw, &dh)
                        : nullptr;
                    if (!probed) { iw = dw; ih = dh; }
                    hokka_net_free(&im);

                    auto *msg = new ImgReadyMsg();
                    msg->epoch = epoch;
                    msg->rgba = rgba;
                    msg->w = dw;
                    msg->h = dh;
                    msg->nat_w = iw;
                    msg->nat_h = ih;
                    msg->indices = grp.indices;
                    if (!hwnd || g_app.closing || !PostMessageW(hwnd, WM_HOKKA_IMG_READY, 0, reinterpret_cast<LPARAM>(msg))) {
                        if (msg->rgba) {
                            hokka_image_release_reservation(static_cast<size_t>(msg->w) * msg->h * 4);
                            hokka_image_discard(msg->rgba, msg->w, msg->h);
                        }
                        delete msg;
                    }
                }
            }).detach();
        }
    }

    // 3. Ordered external CSS followed by external <script src> fetches.
    std::thread([css_urls = std::move(css_urls), script_jobs = std::move(script_jobs),
                 final_url, epoch, cancel, hwnd, run_js, script_n]() {
        if (!css_urls.empty()) {
            auto *cmsg = new CssReadyMsg();
            cmsg->epoch = epoch;
            cmsg->final_url = final_url;
            for (const std::string &cu : css_urls) {
                if (cancel->flag || g_app.closing) { delete cmsg; return; }
                HokkaFetchResult css = hokka_net_fetch(cu.c_str(), HOKKA_NET_PUBLIC, &cancel->flag);
                if (css.ok && css.len > 0 && css.data) {
                    CssSheetItem item;
                    item.bytes.assign(css.data, css.data + css.len);
                    item.base_url = css.final_url ? css.final_url : cu;
                    item.url = cu;
                    cmsg->sheets.push_back(std::move(item));
                }
                hokka_net_free(&css);
            }
            if (!hwnd || g_app.closing || !PostMessageW(hwnd, WM_HOKKA_CSS_READY, 0, reinterpret_cast<LPARAM>(cmsg))) {
                delete cmsg;
                return;
            }
        }

        if (run_js && script_n > 0) {
            auto *smsg = new ScriptReadyMsg();
            smsg->epoch = epoch;
            smsg->final_url = final_url;
            for (const ScriptJob &sj : script_jobs) {
                if (cancel->flag || g_app.closing) { delete smsg; return; }
                HokkaFetchResult js = hokka_net_fetch(sj.url.c_str(), HOKKA_NET_PUBLIC, &cancel->flag);
                if (js.ok && js.len > 0 && js.data) {
                    ScriptItemBytes item;
                    item.index = sj.index;
                    item.bytes.assign(js.data, js.data + js.len);
                    smsg->scripts.push_back(std::move(item));
                }
                hokka_net_free(&js);
            }
            if (!hwnd || g_app.closing || !PostMessageW(hwnd, WM_HOKKA_SCRIPT_READY, 0, reinterpret_cast<LPARAM>(smsg))) {
                delete smsg;
            }
        }
    }).detach();
}

// Applies a completed main document fetch on the UI thread [M:EXPORT_CONTRACT].
static void handle_doc_ready(std::unique_ptr<DocReadyMsg> msg) {
    if (!msg) return;
    if (msg->epoch != g_app.nav_epoch) {
        hokka_net_free(&msg->doc);
        return;
    }
    if (!msg->doc.ok) {
        std::string err = msg->doc.error[0] ? msg->doc.error : hokka_l10n_text(HOKKA_L10N_ID_PAGE_NETWORK_ERROR);
        hokka_net_free(&msg->doc);
        load_error_page(hokka_l10n_text(HOKKA_L10N_ID_PAGE_COULD_NOT_LOAD), err);
        return;
    }

    std::string final_url = (msg->doc.final_url && msg->doc.final_url[0])
        ? msg->doc.final_url
        : msg->requested_url;
    if (!starts_with_ci(final_url, "http://") && !starts_with_ci(final_url, "https://") &&
        !starts_with_ci(final_url, "file://")) {
        final_url = path_to_file_url(final_url);
    }

    hokka_js_bump_doc_epoch();
    ShellTab *tab = active_tab_ptr();
    if (tab) {
        tab->loaded_once = true;
        if (msg->push_history) {
            while (static_cast<int>(tab->history.size()) > tab->history_index + 1) {
                tab->history.pop_back();
            }
            tab->history.push_back(final_url);
            tab->history_index = static_cast<int>(tab->history.size()) - 1;
        }
    }

    float vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &vw);
    hokka_image_clear_all();
    hokka_win_shaper_reset_fonts();
    g_app.loaded_font_keys.clear();

    sl_u8 src = make_slice(msg->doc.data, msg->doc.len);
    set_transport_charset(msg->doc.content_type);
    hokka_selection_clear();
    hokka_load_html(src, effective_layout_vw(vw));
    if (g_app.dt) {
        hokka_devtools_set_document_source(
            g_app.dt, nullptr, final_url.c_str(),
            reinterpret_cast<const char *>(msg->doc.data), msg->doc.len);
    }
    hokka_net_free(&msg->doc);

    if (tab && msg->push_history) tab->scroll_y = 0.0f;
    sync_gpu_demand();
    render_page();
    refresh_chrome_ui();
    refresh_devtools_data(final_url);

    if (g_app.ui) {
        ShellTab *act = active_tab_ptr();
        std::wstring msg_w = utf8_to_wide(act ? act->title : "Sayfa") + L" y\u00fcklendi";
        hokka_win_ui_announce(g_app.ui, msg_w.c_str());
    }

    uint32_t inline_fonts = hokka_font_face_count();
    if (inline_fonts > 0) {
        queue_font_faces(0, inline_fonts, final_url, msg->epoch, g_app.active_cancel);
    }

    bool run_js = g_app.js_enabled && !(tab && tab->js_disabled);
    start_subresource_fetches(final_url, msg->epoch, g_app.active_cancel, run_js);
}

// Applies fetched external stylesheets and triggers @font-face downloads on UI thread.
static void handle_css_ready(std::unique_ptr<CssReadyMsg> msg) {
    if (!msg || msg->epoch != g_app.nav_epoch || msg->sheets.empty()) return;
    for (const CssSheetItem &sheet : msg->sheets) {
        uint32_t f_start = hokka_font_face_count();
        hokka_css_add(make_slice(sheet.bytes.data(), sheet.bytes.size()));
        if (ShellTab *t = active_tab_ptr())
            note_devtools_resource(tab_current_url(*t), true, sheet.url,
                                   reinterpret_cast<const uint8_t *>(sheet.bytes.data()), sheet.bytes.size());
        queue_font_faces(f_start, hokka_font_face_count(), sheet.base_url, msg->epoch, g_app.active_cancel);
    }
    float vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &vw);
    hokka_selection_clear();
    run_recompute_and_layout(vw);
    sync_gpu_demand();
    render_page();
    if (ShellTab *t = active_tab_ptr()) refresh_devtools_data(tab_current_url(*t));
}

// Registers a fetched @font-face font on the UI thread and relayouts if current.
static void handle_font_ready(std::unique_ptr<FontReadyMsg> msg) {
    if (!msg) return;
    bool ok = !msg->bytes.empty() &&
              hokka_register_font_data(msg->bytes.data(), msg->bytes.size(), msg->family.c_str()) != 0;
    if (!ok) {
        g_app.loaded_font_keys.erase(msg->cache_key);
        return;
    }
    if (msg->epoch == g_app.nav_epoch) {
        float vw = 900.0f;
        get_canvas_metrics(nullptr, nullptr, &vw);
        hokka_selection_clear();
        run_layout_only(vw);
        render_page();
        if (ShellTab *t = active_tab_ptr()) refresh_devtools_data(tab_current_url(*t));
    }
}

// Adopts a decoded RGBA8 image on the UI thread and updates Scene IR [M:M1c].
static void handle_img_ready(std::unique_ptr<ImgReadyMsg> msg) {
    if (!msg) return;
    if (msg->epoch != g_app.nav_epoch) {
        if (msg->rgba) {
            hokka_image_release_reservation(static_cast<size_t>(msg->w) * msg->h * 4);
            hokka_image_discard(msg->rgba, msg->w, msg->h);
        }
        return;
    }
    bool loaded = false;
    uint32_t iid = msg->rgba ? hokka_image_adopt(msg->rgba, msg->w, msg->h) : 0;
    for (uint32_t idx : msg->indices) {
        if (iid > 0) {
            hokka_image_set_meta_decoded(idx, iid, msg->nat_w, msg->nat_h,
                                         msg->w, msg->h, 0);
            loaded = true;
        } else {
            hokka_image_set_meta(idx, 0, 0, 0, 1);
        }
    }
    if (loaded) {
        float vw = 900.0f;
        get_canvas_metrics(nullptr, nullptr, &vw);
        hokka_selection_clear();
        run_layout_only(vw);
        render_page();
        if (ShellTab *t = active_tab_ptr()) refresh_devtools_data(tab_current_url(*t));
    }
}

// Adopts fetched external <script src> bytes and runs document scripts in V8 [M:M3].
static void handle_script_ready(std::unique_ptr<ScriptReadyMsg> msg) {
    if (!msg || msg->epoch != g_app.nav_epoch) return;
    ShellTab *tab = active_tab_ptr();
    bool run_js = g_app.js_enabled && !(tab && tab->js_disabled);
    if (!run_js || hokka_script_count() == 0) return;

    for (const ScriptItemBytes &s : msg->scripts) {
        if (!s.bytes.empty()) {
            hokka_script_set_code(s.index, make_slice(s.bytes.data(), s.bytes.size()));
            int64_t hlen = 0;
            const uint8_t *href = hokka_script_src(s.index, &hlen);
            if (tab && href && hlen > 0) {
                std::string page = tab_current_url(*tab);
                std::string raw(reinterpret_cast<const char *>(href), static_cast<size_t>(hlen));
                note_devtools_resource(page, false, resolve_url(raw, page),
                                       reinterpret_cast<const uint8_t *>(s.bytes.data()), s.bytes.size());
            }
        }
    }

    hokka_js_set_fetch_callback(win_v8_fetch, win_v8_fetch_free);
    hokka_js_set_document_url(msg->final_url.c_str(), msg->final_url.size());
    float vw = 900.0f;
    get_canvas_metrics(nullptr, nullptr, &vw);
    char err[256] = {};
    (void)hokka_js_run_document_scripts(effective_layout_vw(vw), 500, err, sizeof(err));
    sync_gpu_demand();
    render_page();
    refresh_chrome_ui();
    refresh_devtools_data(msg->final_url);
}

// Begins an asynchronous navigation to `raw_input`, cancelling any in-flight fetch.
static void navigate_to(const std::string &raw_input, bool push_history) {
    std::string url = normalize_user_url(raw_input);
    if (url.empty()) return;

    if (ShellTab *act = active_tab_ptr()) {
        std::string cur = tab_current_url(*act);
        if (!subresource_allowed(cur, url)) return;
    }

    g_app.nav_epoch += 1;
    uint64_t epoch = g_app.nav_epoch;
    g_app.nav_start_us = hokka_monotonic_us();
    g_app.v8_console_active = false;
    if (g_app.active_cancel) g_app.active_cancel->flag = 1;
    auto cancel = std::make_shared<CancelToken>();
    g_app.active_cancel = cancel;
    g_app.last_v8_console_json.clear();
    if (g_app.dt) {
        hokka_devtools_reset_document(g_app.dt, url.c_str(),
                                      static_cast<uint32_t>(g_app.active_tab + 1));
    }

    HWND hwnd = g_app.main_hwnd;
    std::thread([url, push_history, epoch, cancel, hwnd]() {
        HokkaFetchResult doc = hokka_net_fetch(url.c_str(), HOKKA_NET_PUBLIC, &cancel->flag);
        auto *msg = new DocReadyMsg();
        msg->epoch = epoch;
        msg->requested_url = url;
        msg->push_history = push_history;
        msg->doc = doc;
        if (!hwnd || g_app.closing || !PostMessageW(hwnd, WM_HOKKA_DOC_READY, 0, reinterpret_cast<LPARAM>(msg))) {
            hokka_net_free(&msg->doc);
            delete msg;
        }
    }).detach();
}

// ---- Tab lifecycle & actions ------------------------------------------------

// Creates a new tab registered in Goose's lifecycle ledger [M:M4].
static int create_tab(const std::string &url, bool asleep) {
    uint32_t wpx = 1, hpx = 1;
    get_canvas_metrics(&wpx, &hpx, nullptr);
    uint64_t surf = asleep ? 0 : (static_cast<uint64_t>(wpx) * static_cast<uint64_t>(hpx) * 4ULL * 2ULL);

    ShellTab t;
    t.tab_id = hokka_tab_register(surf);
    if (!url.empty()) {
        t.history.push_back(url);
        t.history_index = 0;
        std::string host, path;
        extract_url_host_path(url, host, path);
        t.title = !host.empty() ? host : path;
    }
    if (asleep) {
        hokka_tab_transition(t.tab_id, CORE_TAB_FROZEN);
        hokka_tab_set_reason(t.tab_id, CORE_REASON_OPENED_ASLEEP);
    }
    g_app.tabs.push_back(std::move(t));
    return static_cast<int>(g_app.tabs.size()) - 1;
}

// Switches to tab `idx`, freezing the previous active tab and waking the target.
static void select_tab(int idx) {
    if (idx < 0 || static_cast<size_t>(idx) >= g_app.tabs.size()) return;
    if (idx == g_app.active_tab) return;

    if (ShellTab *prev = active_tab_ptr()) {
        if (hokka_tab_state(prev->tab_id) == CORE_TAB_ACTIVE) {
            hokka_tab_transition(prev->tab_id, CORE_TAB_FROZEN);
            hokka_tab_set_reason(prev->tab_id, CORE_REASON_SWITCHED);
        }
    }

    g_app.active_tab = idx;
    ShellTab *next = active_tab_ptr();
    if (!next) return;

    uint32_t wpx = 1, hpx = 1;
    get_canvas_metrics(&wpx, &hpx, nullptr);
    hokka_tab_transition(next->tab_id, CORE_TAB_ACTIVE);
    bool gpu_active = g_app.renderer && hokka_win_renderer_tier(g_app.renderer) < HOKKA_TIER_CPU;
    hokka_tab_set_gpu_bytes(next->tab_id, gpu_active ? static_cast<uint64_t>(wpx) * hpx * 4ULL * 2ULL : 0ULL);

    // Windows has no haptics: wake/sleep is a visual change plus a Narrator cue [SPEC.md].
    if (g_app.ui) {
        std::wstring cue = utf8_to_wide(next->title.empty() ? "Sekme" : next->title) +
                           L" uyand\u0131, \u00f6nceki sekme uyutuldu";
        hokka_win_ui_announce(g_app.ui, cue.c_str());
    }

    std::string url = tab_current_url(*next);
    if (!url.empty()) {
        navigate_to(url, false);
    } else {
        navigate_to(bundled_welcome_url(), true);
    }
}

// Opens a fresh tab on the bundled welcome page.
static void new_tab(void) {
    if (ShellTab *prev = active_tab_ptr()) {
        if (hokka_tab_state(prev->tab_id) == CORE_TAB_ACTIVE) {
            hokka_tab_transition(prev->tab_id, CORE_TAB_FROZEN);
            hokka_tab_set_reason(prev->tab_id, CORE_REASON_SWITCHED);
        }
    }
    g_app.active_tab = create_tab(std::string(), false);
    if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Yeni sekme a\u00e7\u0131ld\u0131");
    navigate_to(bundled_welcome_url(), true);
}

// Closes the active tab, or closes the window if it is the last tab.
static void close_tab(void) {
    if (g_app.tabs.size() <= 1) {
        PostMessageW(g_app.main_hwnd, WM_CLOSE, 0, 0);
        return;
    }
    if (ShellTab *closing = active_tab_ptr()) {
        hokka_tab_transition(closing->tab_id, CORE_TAB_ONDISK);
    }
    g_app.tabs.erase(g_app.tabs.begin() + g_app.active_tab);
    if (g_app.active_tab >= static_cast<int>(g_app.tabs.size())) {
        g_app.active_tab = static_cast<int>(g_app.tabs.size()) - 1;
    }
    if (ShellTab *next = active_tab_ptr()) {
        hokka_tab_transition(next->tab_id, CORE_TAB_ACTIVE);
        std::string url = tab_current_url(*next);
        navigate_to(url.empty() ? bundled_welcome_url() : url, false);
    }
}

// Navigates backward or forward in the active tab's session history.
static void navigate_history(int delta) {
    ShellTab *t = active_tab_ptr();
    if (!t) return;
    int next_idx = t->history_index + delta;
    if (next_idx < 0 || static_cast<size_t>(next_idx) >= t->history.size()) return;
    t->history_index = next_idx;
    navigate_to(t->history[static_cast<size_t>(next_idx)], false);
}

// Reloads the active tab's current URL.
static void reload_current(void) {
    ShellTab *t = active_tab_ptr();
    if (!t) return;
    std::string url = tab_current_url(*t);
    if (!url.empty()) navigate_to(url, false);
}

// Re-snapshots the chrome Semantic IR for the UIA bridge (#198). UI thread only.
static void sync_hokka_chrome_a11y(void) {
    if (!g_app.chrome_loaded || !g_app.canvas_hwnd || g_app.chrome_uia_closed) return;
    if (!g_app.chrome_uia) g_app.chrome_uia = hokka_chrome_uia_create(g_app.canvas_hwnd, WM_HOKKA_CHROME_CMD);
    static HokkaChromeA11yNode nodes[256];
    int n = hokka_chrome_doc_a11y(nodes, 256);
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    hokka_chrome_uia_update(g_app.chrome_uia, nodes, n, scale);
}

// 0xAARRGGBB of a Direct2D color.
static uint32_t colorf_argb(D2D1_COLOR_F c) {
    auto channel = [](float v) {
        return static_cast<uint32_t>((std::min)(1.0f, (std::max)(0.0f, v)) * 255.0f + 0.5f);
    };
    return (channel(c.a) << 24) | (channel(c.r) << 16) | (channel(c.g) << 8) | channel(c.b);
}

// Copies wide `src` (at most `max_chars`) into `dst` as UTF-8, cut at a
// character boundary so a long title never ends mid-sequence.
static void copy_wide_utf8(const wchar_t *src, size_t max_chars, char *dst, size_t cap) {
    std::string text = wide_to_utf8(src, wcsnlen(src, max_chars));
    size_t n = text.size();
    if (n >= cap) {
        n = cap - 1;
        while (n > 0 && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) n--;
    }
    memcpy(dst, text.data(), n);
    dst[n] = 0;
}

// Copies UTF-8 `src` into `dst`, cut at a character boundary.
static void copy_utf8_cut(const char *src, char *dst, size_t cap) {
    size_t n = strnlen(src, cap);
    if (n >= cap) {
        n = cap - 1;
        while (n > 0 && (static_cast<unsigned char>(src[n]) & 0xC0) == 0x80) n--;
    }
    memcpy(dst, src, n);
    dst[n] = 0;
}

static void fill_shell_devtools(HokkaShellView &v);

// Fills the Hokka UI view from the native chrome state for a window of
// win_w x win_h physical px: the same state the native chrome draws (#148).
static void fill_shell_view(HokkaShellView &v, uint32_t win_w, uint32_t win_h) {
    const HokkaUiState &st = g_app.ui_state;
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    memset(&v, 0, sizeof(v));
    v.width = static_cast<float>(win_w) / scale;
    v.height = static_cast<float>(win_h) / scale;

    // 1. The page viewport is where the native layout puts the page card.
    RECT crc = {};
    hokka_win_ui_canvas_rect(g_app.ui, &st, &crc);
    v.page_x = static_cast<float>(crc.left) / scale;
    v.page_y = static_cast<float>(crc.top) / scale;
    v.page_w = static_cast<float>(crc.right - crc.left) / scale;
    v.page_h = static_cast<float>(crc.bottom - crc.top) / scale;

    // 2. Caption buttons where Windows has its own; the page window covers those.
    RECT cb = {};
    if (!g_app.headless_mode && g_app.main_hwnd &&
        SUCCEEDED(DwmGetWindowAttribute(g_app.main_hwnd, DWMWA_CAPTION_BUTTON_BOUNDS, &cb, sizeof(cb))) &&
        cb.right > cb.left) {
        v.caption_w = static_cast<float>(cb.right - cb.left) / scale;
        v.caption_h = static_cast<float>(cb.bottom - cb.top) / scale;
    } else {
        v.caption_w = 46.0f * 3.0f;   // the native stand-ins (kCaptionW, kCaptionH)
        v.caption_h = 48.0f;
    }
    v.caption_x = v.width - v.caption_w;

    // 3. Flags and the resolved theme (dark mode, high contrast).
    v.sidebar_visible = st.sidebar_visible ? 1 : 0;
    v.maximized = st.maximized ? 1 : 0;
    v.js_enabled = st.js_enabled ? 1 : 0;
    v.overlay = static_cast<uint8_t>(st.overlay);
    v.theme_choice = static_cast<int8_t>(st.theme);
    HokkaTheme t = hokka_theme_resolve(st.theme);
    v.dark = t.dark ? 1 : 0;
    v.colors = { colorf_argb(t.mica), colorf_argb(t.page), colorf_argb(t.ink), colorf_argb(t.soft),
                 colorf_argb(t.line), colorf_argb(t.taze), colorf_argb(t.on_taze), colorf_argb(t.acrylic),
                 colorf_argb(t.row_on), colorf_argb(t.row_hover), colorf_argb(t.track), colorf_argb(t.warn_bg),
                 colorf_argb(t.warn_icon), colorf_argb(t.btn), colorf_argb(t.close_hover) };
    v.page_bg = st.page_bg_argb;

    // 4. Tabs and memory.
    v.active_tab = st.active_tab;
    v.tab_count = (std::min)(st.tab_count, HOKKA_SHELL_MAX_TABS);
    for (int i = 0; i < v.tab_count; i++) {
        const HokkaUiTabInfo &src = st.tabs[i];
        HokkaShellTab &dst = v.tabs[i];
        copy_wide_utf8(src.title, 128, dst.title, sizeof(dst.title));
        copy_wide_utf8(src.host, 128, dst.host, sizeof(dst.host));
        copy_wide_utf8(src.path, 256, dst.path, sizeof(dst.path));
        copy_wide_utf8(src.reason, 128, dst.reason, sizeof(dst.reason));
        dst.mb = src.mb;
        dst.state = src.state;
        dst.live = src.live ? 1 : 0;
    }
    v.used_bytes = st.used_bytes;
    v.budget_bytes = st.budget_bytes;
    v.recovered_tabs = st.recovered_tabs;
    v.recovered_bytes = st.recovered_bytes;

    // 5. Command bar text and, when open, its rows.
    copy_wide_utf8(st.command_text, 256, v.command_text, sizeof(v.command_text));
    v.command_selected_all = (st.overlay == HOKKA_OVERLAY_COMMAND && st.command_all_selected) ? 1 : 0;
    if (st.overlay == HOKKA_OVERLAY_COMMAND) {
        static HokkaUiCommandRow rows[HOKKA_SHELL_MAX_ROWS];
        v.row_count = hokka_win_ui_command_rows(g_app.ui, &st, rows, HOKKA_SHELL_MAX_ROWS, &v.row_selected);
        for (int i = 0; i < v.row_count; i++) {
            v.rows[i].header = rows[i].header ? 1 : 0;
            v.rows[i].icon = static_cast<uint8_t>(rows[i].icon);
            copy_wide_utf8(rows[i].title, 256, v.rows[i].title, sizeof(v.rows[i].title));
            copy_wide_utf8(rows[i].sub, 256, v.rows[i].sub, sizeof(v.rows[i].sub));
            copy_wide_utf8(rows[i].kbd, 32, v.rows[i].kbd, sizeof(v.rows[i].kbd));
        }
    }

    // 6. Page context menu.
    if (st.overlay == HOKKA_OVERLAY_CONTEXT) {
        v.menu_x = static_cast<float>(st.context_x) / scale;
        v.menu_y = static_cast<float>(st.context_y) / scale;
        v.menu_selected = hokka_win_ui_menu_selected(g_app.ui);
        v.menu_count = (std::min)(st.ctx_count, HOKKA_SHELL_MAX_MENU);
        for (int i = 0; i < v.menu_count; i++) {
            const HokkaPageMenuItem &it = st.ctx_items[i];
            HokkaShellMenuItem &m = v.menu[i];
            m.cmd = it.cmd == HOKKA_PM_SEPARATOR ? -1 : it.cmd;
            m.enabled = it.enabled ? 1 : 0;
            m.icon = static_cast<uint8_t>(hokka_win_ui_menu_icon(it.cmd));
            copy_utf8_cut(it.label, m.label, sizeof(m.label));
            copy_utf8_cut(it.shortcut, m.kbd, sizeof(m.kbd));
        }
    }

    // 7. Docked DevTools pane.
    fill_shell_devtools(v);
}

// Puts the docked DevTools pane into `view` as Hokka UI markup (#201): the
// shared devtools_ui.c rendered by host/devtools_html.c at the pane's DIP
// size, so its hit boxes match the input the shell forwards to it.
static void fill_shell_devtools(HokkaShellView &view) {
    RECT pane_px = {};
    if (!g_app.ui || !g_app.dt || !hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &pane_px)) return;
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    HokkaTheme theme = hokka_theme_resolve(g_app.ui_state.theme);
    view.devtools_x = static_cast<float>(pane_px.left) / scale;
    view.devtools_y = static_cast<float>(pane_px.top) / scale;
    view.devtools_w = static_cast<float>(pane_px.right - pane_px.left) / scale;
    view.devtools_h = static_cast<float>(pane_px.bottom - pane_px.top) / scale;
    // The side pane has a hairline on its left edge, 1 DIP before the pane.
    view.devtools_divider_x = g_app.ui_state.devtools_mode == HOKKA_DT_WIN_SIDE ? view.devtools_x - 1.0f : -1.0f;
    view.devtools_html = hokka_devtools_html(&g_app.dt_ui, g_app.dt, view.devtools_w, view.devtools_h,
                                             theme.dark ? 1 : 0, &view.devtools_len);
}

// True when (x, y) in main-window client px is on the docked DevTools pane.
static bool shell_point_on_devtools(int x, int y) {
    RECT dt = {};
    POINT p = { x, y };
    return g_app.ui && g_app.dt && hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt) && PtInRect(&dt, p);
}

// Rebuilds the Hokka UI chrome document from the native chrome state when it
// changed and points the renderer at its layers (#148). UI thread only.
static void sync_hokka_shell(void) {
    if (!g_app.ui || !g_app.main_hwnd) return;
    RECT cl = {};
    GetClientRect(g_app.main_hwnd, &cl);
    static HokkaShellView view;   // ~70 KB: kept off the stack
    fill_shell_view(view, static_cast<uint32_t>((std::max)(1L, cl.right)),
                    static_cast<uint32_t>((std::max)(1L, cl.bottom)));
    int reloaded = hokka_chrome_shell_show(&view);
    g_app.chrome_loaded = true;
    if (g_app.renderer) {
        hokka_win_renderer_set_shell(g_app.renderer, true, view.page_x, view.page_y, view.page_w, view.page_h,
                                     hokka_chrome_shell_over_first());
    }
    if (reloaded) {
        sync_hokka_chrome_a11y();
        if (g_app.canvas_hwnd) InvalidateRect(g_app.canvas_hwnd, nullptr, FALSE);
    }
}

// Renders one whole Hokka UI frame (chrome, page, docked DevTools) of
// win_w x win_h physical px into `out_png` without a window (#148 #201).
// Returns 0 on success. Used by --screenshot and --capture-devtools.
static int save_shell_png(uint32_t win_w, uint32_t win_h, float dpi, const wchar_t *out_png) {
    HokkaWinRenderer *frame = hokka_win_renderer_create(nullptr, win_w, win_h, dpi, HOKKA_TIER_AUTO);
    if (!frame) return 1;
    static HokkaShellView view;   // ~70 KB: kept off the stack
    fill_shell_view(view, win_w, win_h);
    hokka_chrome_shell_show(&view);
    hokka_win_renderer_set_shell(frame, true, view.page_x, view.page_y, view.page_w, view.page_h,
                                 hokka_chrome_shell_over_first());
    int rc = hokka_win_renderer_save_png(frame, 0.0f, out_png);
    hokka_win_renderer_destroy(frame);
    return rc;
}

static void sleep_background_tabs(void);
static void execute_ui_action(const HokkaUiAction &act);

// True if the open context menu lists `cmd` as an enabled entry.
static bool page_menu_offers(int cmd) {
    const HokkaUiState &st = g_app.ui_state;
    if (st.overlay != HOKKA_OVERLAY_CONTEXT) return false;
    for (int i = 0; i < st.ctx_count; i++)
        if (st.ctx_items[i].cmd == cmd && st.ctx_items[i].enabled) return true;
    return false;
}

// Runs an allowlisted chrome command with its argument; commands only ever
// come from the chrome engine or its UIA bridge, and arguments are re-checked.
static void run_chrome_command(HokkaChromeCmd cmd, int32_t arg) {
    HokkaUiAction act = {};
    act.kind = HOKKA_UI_ACTION_NONE;
    act.tab_index = -1;
    switch (cmd) {
        case HOKKA_CHROME_CMD_BACK:    navigate_history(-1); return;
        case HOKKA_CHROME_CMD_FORWARD: navigate_history(1); return;
        case HOKKA_CHROME_CMD_RELOAD:  reload_current(); return;
        case HOKKA_CHROME_CMD_HOME:    navigate_to(bundled_welcome_url(), true); return;
        case HOKKA_CHROME_CMD_MEMORY:           act.kind = HOKKA_UI_ACTION_MEMORY_TOGGLE; break;
        case HOKKA_CHROME_CMD_SLEEP_BACKGROUND: act.kind = HOKKA_UI_ACTION_SLEEP_BACKGROUND; break;
        case HOKKA_CHROME_CMD_NEW_TAB:          act.kind = HOKKA_UI_ACTION_NEW_TAB; break;
        case HOKKA_CHROME_CMD_SETTINGS:         act.kind = HOKKA_UI_ACTION_SETTINGS_TOGGLE; break;
        case HOKKA_CHROME_CMD_COMMAND:          act.kind = HOKKA_UI_ACTION_COMMAND_TOGGLE; break;
        case HOKKA_CHROME_CMD_SHOW_IR:          act.kind = HOKKA_UI_ACTION_SHOW_IR; break;
        case HOKKA_CHROME_CMD_JS_TOGGLE:        act.kind = HOKKA_UI_ACTION_JS_TOGGLE; break;
        case HOKKA_CHROME_CMD_DEVTOOLS:         act.kind = HOKKA_UI_ACTION_DEVTOOLS_TOGGLE; break;
        case HOKKA_CHROME_CMD_INFO_CLOSE:       act.kind = HOKKA_UI_ACTION_OVERLAY_CLOSE; break;
        case HOKKA_CHROME_CMD_MINIMIZE:         act.kind = HOKKA_UI_ACTION_MINIMIZE; break;
        case HOKKA_CHROME_CMD_MAXIMIZE:         act.kind = HOKKA_UI_ACTION_MAXIMIZE; break;
        case HOKKA_CHROME_CMD_CLOSE:            act.kind = HOKKA_UI_ACTION_CLOSE_WINDOW; break;
        case HOKKA_CHROME_CMD_LANGUAGE:         act.kind = HOKKA_UI_ACTION_LANGUAGE_CYCLE; break;
        case HOKKA_CHROME_CMD_TAB:
            if (arg < 0 || arg >= g_app.ui_state.tab_count) return;
            act.kind = HOKKA_UI_ACTION_SELECT_TAB;
            act.tab_index = arg;
            break;
        case HOKKA_CHROME_CMD_COMMAND_ROW:
            if (g_app.ui_state.overlay != HOKKA_OVERLAY_COMMAND) return;
            act = hokka_win_ui_command_row_action(&g_app.ui_state, arg);
            break;
        case HOKKA_CHROME_CMD_MENU:
            if (!page_menu_offers(arg)) return;
            act.kind = HOKKA_UI_ACTION_PAGE_MENU;
            act.value = arg;
            break;
        case HOKKA_CHROME_CMD_THEME:
            if (arg < -1 || arg > 1) return;
            act.kind = HOKKA_UI_ACTION_THEME_SET;
            act.value = arg;
            break;
        case HOKKA_CHROME_CMD_NONE:
            return;
    }
    execute_ui_action(act);
}

// True for the canvas pointer messages whose lParam carries client coordinates.
static bool is_canvas_pointer_msg(UINT msg) {
    return msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
           msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP ||
           msg == WM_MBUTTONDOWN || msg == WM_MBUTTONUP;
}

// Sleeps all background Active tabs via Goose and updates the UI summary [M:I1] [M:M4].
static void sleep_background_tabs(void) {
    ShellTab *act = active_tab_ptr();
    uint32_t active_id = act ? act->tab_id : 0;
    uint64_t before_bytes = hokka_ledger_total_bytes();
    uint32_t slept = hokka_tabs_sleep_background(active_id);
    uint64_t after_bytes = hokka_ledger_total_bytes();

    g_app.ui_state.recovered_tabs = static_cast<int>(slept);
    g_app.ui_state.recovered_bytes = (before_bytes > after_bytes) ? (before_bytes - after_bytes) : 0;
    refresh_chrome_ui();

    if (g_app.ui) {
        wchar_t msg[128];
        swprintf(msg, 128, L"%u arka plan sekmesi uyutuldu", slept);
        hokka_win_ui_announce(g_app.ui, msg);
    }
}

// Toggles JavaScript execution and reloads the current tab.
static void toggle_js(void) {
    if (g_app.no_js) {
        // --no-js: the process has no JS engine, so there is nothing to enable.
        if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"JavaScript --no-js ile kapal\u0131");
        return;
    }
    g_app.js_enabled = !g_app.js_enabled;
    g_app.ui_state.js_enabled = g_app.js_enabled;
    if (g_app.ui) {
        hokka_win_ui_announce(g_app.ui, g_app.js_enabled ? L"JavaScript a\u00e7\u0131ld\u0131" : L"JavaScript kapat\u0131ld\u0131");
    }
    refresh_chrome_ui();
    reload_current();
}

// "Farklı kaydet": asks where, then fetches and writes off the UI thread.
static void save_url_as(const std::string &url, bool is_page) {
    ShellTab *t = active_tab_ptr();
    std::string page = t ? tab_current_url(*t) : std::string();
    if (url.empty() || !subresource_allowed(page, url)) return;
    char name[160];
    hokka_page_save_name(url.c_str(), is_page ? 1 : 0, name, sizeof(name));
    wchar_t path[4096] = {};
    wcsncpy_s(path, utf8_to_wide(name).c_str(), _TRUNCATE);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.main_hwnd;
    ofn.lpstrFilter = L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = 4096;
    ofn.Flags = OFN_NOCHANGEDIR | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    std::string dest = wide_to_utf8(std::wstring(path));
    std::thread([page, url, dest]() {
        if (!hokka_page_save(page.c_str(), url.c_str(), dest.c_str()))
            MessageBoxW(nullptr, L"Dosya kaydedilemedi.", L"Hokka", MB_OK | MB_ICONWARNING);
    }).detach();
}

// Opens a Win32 file picker and navigates to the chosen HTML file.
static void open_local_file_dialog(void) {
    wchar_t path[4096] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.main_hwnd;
    ofn.lpstrFilter = L"HTML Files (*.html;*.htm)\0*.html;*.htm\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = 4096;
    ofn.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        navigate_to(local_path_to_file_url(path), true);
    }
}

// Copies a UTF-8 string to the Windows clipboard as Unicode text.
static void copy_text_to_clipboard(const std::string &text) {
    if (text.empty() || !OpenClipboard(g_app.main_hwnd)) return;
    EmptyClipboard();
    std::wstring w = utf8_to_wide(text);
    size_t bytes = (w.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (mem) {
        void *ptr = GlobalLock(mem);
        if (ptr) {
            memcpy(ptr, w.c_str(), bytes);
            GlobalUnlock(mem);
            SetClipboardData(CF_UNICODETEXT, mem);
        } else {
            GlobalFree(mem);
        }
    }
    CloseClipboard();
}

// ---- DevTools integration, detached window & action dispatch ----------------

// Leaf network observer: forwards worker-thread events to UI thread via PostMessageW [M:Y8].
static void win_net_observer(const HokkaNetEvent *ev, void *ctx) {
    if (!ev || !g_app.dt) return;
    if (GetCurrentThreadId() == g_app.ui_thread_id) {
        hokka_devtools_record_net_event(ev, ctx ? ctx : g_app.dt);
        return;
    }
    if (!g_app.main_hwnd || g_app.closing) return;
    auto *msg = new NetEventMsg();
    if (ev->method)       msg->method       = ev->method;
    if (ev->url)          msg->url          = ev->url;
    if (ev->content_type) msg->content_type = ev->content_type;
    if (ev->resp_headers) msg->resp_headers = ev->resp_headers;
    if (ev->error)        msg->error        = ev->error;
    msg->status_code    = ev->status_code;
    msg->transfer_bytes = ev->transfer_bytes;
    msg->decoded_bytes  = ev->decoded_bytes;
    msg->dns_us         = ev->dns_us;
    msg->connect_us     = ev->connect_us;
    msg->tls_us         = ev->tls_us;
    msg->ttfb_us        = ev->ttfb_us;
    msg->total_us       = ev->total_us;
    msg->blocked        = ev->blocked;
    msg->ok             = ev->ok;
    if (!PostMessageW(g_app.main_hwnd, WM_HOKKA_NET_EVENT, 0, reinterpret_cast<LPARAM>(msg))) {
        delete msg;
    }
}

// Invalidates whichever surface currently hosts DevTools (main window or detached Pencere).
static void invalidate_devtools(void) {
    if (!g_app.ui_state.devtools_open) return;
    if (g_app.ui_state.devtools_mode == HOKKA_DT_WIN_WINDOW) {
        if (g_app.dt_hwnd) InvalidateRect(g_app.dt_hwnd, nullptr, FALSE);
    } else {
        if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
    }
}

// Pulls latest V8 console/heap/storage snapshots and Goose DOM/Scene/Ledger into g_app.dt.
static void refresh_devtools_data(const std::string &doc_url) {
    if (!g_app.dt) return;
    if (g_app.js_enabled || g_app.v8_console_active) {
        std::vector<char> cbuf(65536);
        size_t clen = hokka_js_console_json(cbuf.data(), cbuf.size());
        if (clen > 0) {
            std::string cjson(cbuf.data(), clen);
            if (cjson != g_app.last_v8_console_json) {
                g_app.last_v8_console_json = cjson;
                if (!g_app.dt->console_preserve) g_app.dt->log_count = 0;
                hokka_devtools_ingest_v8_console_json(g_app.dt, cjson.data(), cjson.size());
            }
        }
        HokkaJsHeapStats hs = {};
        if (hokka_js_heap_stats(&hs) == 0) {
            hokka_devtools_ingest_v8_heap_stats(
                g_app.dt, hs.total_heap_bytes, hs.used_heap_bytes, hs.heap_limit_bytes,
                hs.external_memory_bytes, hs.malloced_bytes, hs.peak_malloced_bytes);
        }
        std::vector<char> sbuf(32768);
        size_t slen = hokka_js_storage_json(sbuf.data(), sbuf.size());
        if (slen > 0) {
            hokka_devtools_ingest_v8_storage_json(g_app.dt, sbuf.data(), slen);
        }
    }
    uint64_t rss = query_process_working_set();
    if (rss > 0) g_app.ui_state.used_bytes = rss;
    else rss = g_app.ui_state.used_bytes;
    std::string url = doc_url;
    if (url.empty()) {
        if (ShellTab *t = active_tab_ptr()) url = tab_current_url(*t);
    }
    hokka_devtools_refresh_from_core(
        g_app.dt, url.c_str(), static_cast<uint32_t>(g_app.active_tab + 1), rss);
    // Avoid landing on a 0x0 #document/#text node (e.g. <!DOCTYPE>) when a real element exists.
    if (g_app.dt->dom_count > 0 &&
        (g_app.dt->selected_dom_idx < 0 ||
         static_cast<uint32_t>(g_app.dt->selected_dom_idx) >= g_app.dt->dom_count ||
         g_app.dt->dom_nodes[g_app.dt->selected_dom_idx].kind != 1)) {
        int fallback = -1;
        for (uint32_t i = 0; i < g_app.dt->dom_count; i++) {
            const HokkaDtDomNode &dn = g_app.dt->dom_nodes[i];
            if (dn.kind != 1 || dn.w <= 0.0f || dn.h <= 0.0f) continue;
            if (strcmp(dn.tag, "h1") == 0) { fallback = static_cast<int>(i); break; }
            if (fallback < 0) fallback = static_cast<int>(i);
        }
        if (fallback >= 0) g_app.dt->selected_dom_idx = fallback;
    }
    invalidate_devtools();
}

// Creates or updates the Direct2D render target for the detached Pencere DevTools window.
static void create_detached_dt_target(HWND hwnd) {
    if (g_app.dt_hwnd_rt) { g_app.dt_hwnd_rt->Release(); g_app.dt_hwnd_rt = nullptr; }
    if (!hwnd || !g_app.ui) return;
    ID2D1Factory *d2d = nullptr;
    hokka_win_ui_get_devtools_ctx(g_app.ui, &d2d, nullptr, nullptr);
    if (!d2d) return;

    RECT rc = {};
    GetClientRect(hwnd, &rc);
    UINT w = static_cast<UINT>((std::max)(1L, rc.right - rc.left));
    UINT h = static_cast<UINT>((std::max)(1L, rc.bottom - rc.top));
    UINT dpi = GetDpiForWindow(hwnd);
    float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : g_app.dpi_scale;

    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f * scale, 96.0f * scale);
    D2D1_HWND_RENDER_TARGET_PROPERTIES hrtp = D2D1::HwndRenderTargetProperties(
        hwnd, D2D1::SizeU(w, h), D2D1_PRESENT_OPTIONS_NONE);
    d2d->CreateHwndRenderTarget(rtp, hrtp, &g_app.dt_hwnd_rt);
}

// Creates or focuses the detached native Win32 DevTools window (HOKKA_DT_WIN_WINDOW).
static void ensure_detached_devtools_window(void) {
    bool dark = resolve_dark_mode(g_app.ui_state.theme);
    if (!g_app.dt_hwnd) {
        UINT dpi = g_app.main_hwnd ? GetDpiForWindow(g_app.main_hwnd) : GetDpiForSystem();
        float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
        int w = static_cast<int>(1160.0f * scale);
        int h = static_cast<int>(720.0f * scale);
        g_app.dt_hwnd = CreateWindowExW(
            0, kDevToolsWindowClass, L"Hokka Geli\u015ftirici Ara\u00e7lar\u0131",
            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, w, h,
            g_app.main_hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g_app.dt_hwnd) {
            apply_dwm_mica(g_app.dt_hwnd, dark);
            ShowWindow(g_app.dt_hwnd, SW_SHOW);
            SetForegroundWindow(g_app.dt_hwnd);
            InvalidateRect(g_app.dt_hwnd, nullptr, FALSE);
            UpdateWindow(g_app.dt_hwnd);
        }
    } else {
        apply_dwm_mica(g_app.dt_hwnd, dark);
        ShowWindow(g_app.dt_hwnd, SW_SHOW);
        SetForegroundWindow(g_app.dt_hwnd);
        InvalidateRect(g_app.dt_hwnd, nullptr, FALSE);
        UpdateWindow(g_app.dt_hwnd);
    }
}

// Closes the detached DevTools window if it exists.
static void destroy_detached_devtools_window(void) {
    if (g_app.dt_hwnd) {
        DestroyWindow(g_app.dt_hwnd);
        g_app.dt_hwnd = nullptr;
    }
}

// Closes DevTools cleanly from any window mode and restores full page viewport.
static void close_devtools(void) {
    g_app.ui_state.devtools_open = false;
    g_app.dt_has_focus = false;
    destroy_detached_devtools_window();
    layout_children();
    if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
}

// Opens DevTools in its current mode (Yan, Pencere, or Tam ekran).
static void open_devtools(void) {
    g_app.ui_state.devtools_open = true;
    g_app.ui_state.devtools_mode = static_cast<int>(g_app.dt_ui.window_mode);
    refresh_devtools_data(std::string());
    if (g_app.dt_ui.window_mode == HOKKA_DT_WIN_WINDOW) {
        ensure_detached_devtools_window();
    } else {
        destroy_detached_devtools_window();
    }
    layout_children();
    if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
}

// Toggles DevTools open/closed via F12, Ctrl+Shift+I, or the Settings row.
static void toggle_devtools(void) {
    if (g_app.ui_state.devtools_open) close_devtools();
    else open_devtools();
}

// Selects the DOM node under document-space (doc_x, doc_y) and opens Sayfa panel.
static void inspect_element_at(float doc_x, float doc_y) {
    g_app.dt_ui.panel = HOKKA_DT_PANEL_SAYFA;
    open_devtools();                                  // also refreshes the DOM snapshot
    hokka_devtools_ui_inspect(&g_app.dt_ui, g_app.dt, doc_x, doc_y);
    invalidate_devtools();
}

// True while a DevTools text field or the Kod editor has the keyboard: keys
// then belong to DevTools even when it does not use them (Space must not
// scroll the page, Backspace must not go back).
static bool devtools_text_focus(void) {
    return g_app.dt_ui.code_focused || g_app.dt_ui.query_focused || g_app.dt_ui.repl_focused ||
           g_app.dt_ui.prompt_op || g_app.dt_ui.menu_target;
}

// True for a WM_CHAR that a text field should take: Ctrl-only chords are
// shortcuts, but Ctrl+Alt is AltGr and types characters (#157).
static bool text_char_allowed(void) {
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt  = (GetKeyState(VK_MENU) & 0x8000) != 0;
    return !ctrl || alt;
}

// Opens `url` in a new foreground tab, freezing the one left behind.
static void open_in_new_tab(const std::string &url) {
    ShellTab *prev = active_tab_ptr();
    std::string from = prev ? tab_current_url(*prev) : std::string();
    if (url.empty() || !subresource_allowed(from, url)) return;
    if (prev && hokka_tab_state(prev->tab_id) == CORE_TAB_ACTIVE) {
        hokka_tab_transition(prev->tab_id, CORE_TAB_FROZEN);
        hokka_tab_set_reason(prev->tab_id, CORE_REASON_SWITCHED);
    }
    g_app.active_tab = create_tab(url, false);
    navigate_to(url, false);
}

// Right click on the page: notes what is under the pointer and shows the menu.
static void open_page_menu(float doc_x, float doc_y, int client_x, int client_y) {
    ShellTab *tab = active_tab_ptr();
    std::string base = tab ? tab_current_url(*tab) : std::string();
    int64_t n = 0;
    const uint8_t *p = hokka_hit_test_href(doc_x, doc_y, &n);
    g_app.context_link_url = (p && n > 0)
        ? resolve_url(std::string(reinterpret_cast<const char *>(p), static_cast<size_t>(n)), base) : std::string();
    p = hokka_hit_test_image(doc_x, doc_y, &n);
    g_app.context_image_url = (p && n > 0)
        ? resolve_url(std::string(reinterpret_cast<const char *>(p), static_cast<size_t>(n)), base) : std::string();
    g_app.context_doc_x = doc_x;
    g_app.context_doc_y = doc_y;

    HokkaPageContext ctx = {};
    ctx.has_link = !g_app.context_link_url.empty();
    ctx.has_image = !g_app.context_image_url.empty();
    std::string selection_preview = selection_text_utf8();
    ctx.has_selection = !selection_preview.empty();
    ctx.selection_text = selection_preview.c_str();
    ctx.can_back = tab && tab->history_index > 0;
    ctx.can_forward = tab && static_cast<size_t>(tab->history_index + 1) < tab->history.size();
    g_app.ui_state.ctx_count = hokka_page_menu_build(&ctx, g_app.ui_state.ctx_items, HOKKA_PAGE_MENU_MAX);
    g_app.ui_state.context_x = client_x;
    g_app.ui_state.context_y = client_y;
    g_app.ui_state.overlay = HOKKA_OVERLAY_CONTEXT;
    sync_hokka_shell();
    InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
}

// Runs a page menu command; shortcuts (Ctrl+S, Ctrl+A, Ctrl+U) land here too.
static void run_page_menu(int cmd) {
    ShellTab *tab = active_tab_ptr();
    std::string page = tab ? tab_current_url(*tab) : std::string();
    const std::string link = g_app.context_link_url, image = g_app.context_image_url;
    switch (cmd) {
        case HOKKA_PM_BACK:      navigate_history(-1); break;
        case HOKKA_PM_FORWARD:   navigate_history(1); break;
        case HOKKA_PM_RELOAD:    reload_current(); break;
        case HOKKA_PM_SAVE_PAGE: save_url_as(page, true); break;
        case HOKKA_PM_SELECT_ALL:
            hokka_selection_all();
            render_page();
            break;
        case HOKKA_PM_VIEW_SOURCE:
            open_devtools();
            hokka_devtools_ui_view_source(&g_app.dt_ui, g_app.dt);
            invalidate_devtools();
            break;
        case HOKKA_PM_COPY_PAGE_URL:  copy_text_to_clipboard(page); break;
        case HOKKA_PM_COPY:           copy_text_to_clipboard(selection_text_utf8()); break;
        case HOKKA_PM_SEARCH:
            open_in_new_tab("https://duckduckgo.com/html/?q=" + url_encode_query(selection_text_utf8()));
            break;
        case HOKKA_PM_LINK_NEW_TAB:   open_in_new_tab(link); break;
        case HOKKA_PM_LINK_SLEEPING_TAB:
            if (!link.empty() && subresource_allowed(page, link)) {
                create_tab(link, true);
                refresh_chrome_ui();
                if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Ba\u011flant\u0131 uyuyan bir sekmede a\u00e7\u0131ld\u0131");
            }
            break;
        case HOKKA_PM_LINK_SAVE:      save_url_as(link, true); break;
        case HOKKA_PM_LINK_COPY:      copy_text_to_clipboard(link); break;
        case HOKKA_PM_LINK_AGENT:     show_semantic_ir_window(link.c_str()); break;
        case HOKKA_PM_IMAGE_NEW_TAB:  open_in_new_tab(image); break;
        case HOKKA_PM_IMAGE_SAVE:     save_url_as(image, false); break;
        case HOKKA_PM_IMAGE_COPY_URL: copy_text_to_clipboard(image); break;
        case HOKKA_PM_INSPECT:        inspect_element_at(g_app.context_doc_x, g_app.context_doc_y); break;
        case HOKKA_PM_SHOW_IR:        show_semantic_ir_window(link.empty() ? nullptr : link.c_str()); break;
        default: break;
    }
}

// Reads the clipboard as UTF-8 (empty when it holds no text).
static std::string clipboard_text_utf8(void) {
    std::string out;
    if (!OpenClipboard(g_app.main_hwnd)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *w = h ? static_cast<const wchar_t *>(GlobalLock(h)) : nullptr;
    if (w) {
        out = wide_to_utf8(std::wstring(w));
        GlobalUnlock(h);
    }
    CloseClipboard();
    return out;
}

// HokkaDtResolve over the host's WinHTTP-based resolver.
static int dt_resolve_url(const char *base, const char *href, char *out, size_t cap) {
    std::string abs = resolve_url(href, base);
    if (abs.empty() || abs.size() >= cap) return 0;
    memcpy(out, abs.c_str(), abs.size() + 1);
    return 1;
}

// Kod Ctrl+S: the shared host code saves or overrides, then the tab reloads.
static void apply_devtools_edits(void) {
    ShellTab *t = active_tab_ptr();
    std::string url = t ? tab_current_url(*t) : std::string();
    bool reload = hokka_devtools_host_apply(g_app.dt, url.c_str()) != 0;
    if (g_app.ui && g_app.dt->edit_status[0])
        hokka_win_ui_announce(g_app.ui, utf8_to_wide(std::string(g_app.dt->edit_status)).c_str());
    if (reload) reload_current();
    else invalidate_devtools();
}

// An explorer command (export, new, import, replace, delete): shared host code
// does the files, then the tab reloads if the page changed.
static void run_devtools_file(int cmd, const char *text) {
    ShellTab *t = active_tab_ptr();
    std::string url = t ? tab_current_url(*t) : std::string();
    bool reload = hokka_devtools_host_file(g_app.dt, url.c_str(), cmd, g_app.dt_ui.file_kind,
                                           g_app.dt_ui.file_idx, text, dt_resolve_url) != 0;
    if (g_app.ui && g_app.dt->edit_status[0])
        hokka_win_ui_announce(g_app.ui, utf8_to_wide(std::string(g_app.dt->edit_status)).c_str());
    if (reload) reload_current();
    else invalidate_devtools();
}

// The open dialog for "Sayfaya dosya ekle" and "Dosyayla değiştir".
static void pick_devtools_file(int cmd) {
    wchar_t path[4096] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.dt_hwnd ? g_app.dt_hwnd : g_app.main_hwnd;
    ofn.lpstrFilter = L"All Files (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = 4096;
    ofn.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) run_devtools_file(cmd, wide_to_utf8(std::wstring(path)).c_str());
}

// Hands an external stylesheet or script to DevTools so Kod can edit it. Only
// while DevTools is open: the copy costs memory. `url` is the resolved one.
static void note_devtools_resource(const std::string &page_url, bool css, const std::string &url,
                                   const uint8_t *data, size_t len) {
    if (!g_app.dt || !g_app.ui_state.devtools_open) return;
    hokka_devtools_host_note_resource(g_app.dt, page_url.c_str(), css, url.c_str(), data, len, dt_resolve_url);
}

// Maps Win32 virtual-key code into HokkaDevToolsUI key code and invokes on_key.
static HokkaDevToolsAction dispatch_devtools_key(WPARAM vk) {
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool alt   = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (ctrl && alt) ctrl = alt = false;   // AltGr ({ } [ ] @ on TR/DE layouts): a character, not a shortcut
    int mods = (shift ? HOKKA_DT_MOD_SHIFT : 0) |
               (ctrl  ? HOKKA_DT_MOD_CTRL  : 0) |
               (alt   ? HOKKA_DT_MOD_ALT   : 0);
    int kc = static_cast<int>(vk);
    if (vk == VK_ESCAPE) kc = HOKKA_DT_KEY_ESCAPE;
    else if (vk == VK_RETURN) kc = HOKKA_DT_KEY_RETURN;
    else if (vk == VK_BACK) kc = HOKKA_DT_KEY_BACKSPACE;
    else if (vk == VK_TAB) kc = HOKKA_DT_KEY_TAB;
    else if (vk == VK_UP) kc = HOKKA_DT_KEY_UP;
    else if (vk == VK_DOWN) kc = HOKKA_DT_KEY_DOWN;
    else if (vk == VK_LEFT) kc = HOKKA_DT_KEY_LEFT;
    else if (vk == VK_RIGHT) kc = HOKKA_DT_KEY_RIGHT;
    else if (vk == VK_HOME) kc = HOKKA_DT_KEY_HOME;
    else if (vk == VK_END) kc = HOKKA_DT_KEY_END;
    else if (vk == VK_PRIOR) kc = HOKKA_DT_KEY_PGUP;
    else if (vk == VK_NEXT) kc = HOKKA_DT_KEY_PGDN;
    else if (vk == VK_DELETE) kc = HOKKA_DT_KEY_DELETE;
    return hokka_devtools_ui_on_key(&g_app.dt_ui, g_app.dt, kc, mods);
}

// Counts quick presses at one spot (2 = double, 3 = triple). The window
// classes have no CS_DBLCLKS, and Win32 never reports a triple click anyway.
static int click_count_at(int px, int py) {
    DWORD now = static_cast<DWORD>(GetMessageTime());
    bool again = now - g_app.click_time <= GetDoubleClickTime() &&
                 abs(px - g_app.click_pos.x) <= GetSystemMetrics(SM_CXDOUBLECLK) &&
                 abs(py - g_app.click_pos.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
    g_app.clicks = again ? g_app.clicks + 1 : 1;
    g_app.click_time = now;
    g_app.click_pos = { px, py };
    return g_app.clicks;
}

constexpr UINT_PTR kBlinkTimer = 0xB11;

// Runs the caret blink timer only while the Kod editor has the keyboard, so an
// idle browser is not woken twice a second.
static void sync_blink_timer(void) {
    if (!g_app.main_hwnd) return;
    if (g_app.ui_state.devtools_open && g_app.dt_ui.code_focused) SetTimer(g_app.main_hwnd, kBlinkTimer, 530, nullptr);
    else KillTimer(g_app.main_hwnd, kBlinkTimer);
}

// Forwards a left press at client pixel (px, py), DevTools point (x, y). On a
// press in the code editor or the tree edge captures the mouse for the drag.
static void devtools_press(HWND hwnd, int px, int py, float x, float y) {
    int mods = (GetKeyState(VK_SHIFT) & 0x8000) ? HOKKA_DT_MOD_SHIFT : 0;
    if (!hokka_devtools_ui_on_press(&g_app.dt_ui, g_app.dt, x, y, mods, click_count_at(px, py))) return;
    g_app.dt_dragging = true;
    SetCapture(hwnd);
    sync_blink_timer();
    InvalidateRect(hwnd, nullptr, FALSE);
}

// Executes a HokkaDevToolsAction returned by hokka_devtools_ui_on_* [M:Y8].
static void execute_devtools_action(const HokkaDevToolsAction &act) {
    sync_blink_timer();   // focus may have moved into or out of the editor
    if (!g_app.dt) return;
    switch (act.kind) {
        case HOKKA_DT_ACT_NONE:
            break;
        case HOKKA_DT_ACT_REDRAW:
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_COPY_AGENT: {
            std::vector<char> buf(8192);
            size_t n = hokka_devtools_format_agent_bundle(
                g_app.dt, g_app.dt_ui.panel, buf.data(), buf.size());
            copy_text_to_clipboard(std::string(buf.data(), n));
            if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Ajan paketi kopyaland\u0131");
            invalidate_devtools();
            break;
        }
        case HOKKA_DT_ACT_COPY_TEXT: {
            std::vector<char> buf(8192);
            size_t n = hokka_devtools_format_panel_text(
                g_app.dt, g_app.dt_ui.panel, buf.data(), buf.size());
            copy_text_to_clipboard(std::string(buf.data(), n));
            if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Panel metni kopyaland\u0131");
            invalidate_devtools();
            break;
        }
        case HOKKA_DT_ACT_RECLAIM_MEMORY:
            hokka_compact();
            hokka_trim();
            hokka_js_low_memory_notification();
            refresh_chrome_ui();
            refresh_devtools_data(std::string());
            if (g_app.ui) hokka_win_ui_announce(g_app.ui, L"Bellek temizlendi");
            break;
        case HOKKA_DT_ACT_EVAL_CONSOLE: {
            if (!g_app.js_enabled && !g_app.v8_console_active) {
                hokka_js_set_fetch_callback(win_v8_fetch, win_v8_fetch_free);
                std::string cur_url;
                if (ShellTab *t = active_tab_ptr()) cur_url = tab_current_url(*t);
                if (!cur_url.empty()) {
                    hokka_js_set_document_url(cur_url.c_str(), cur_url.size());
                }
            }
            g_app.v8_console_active = true;
            std::vector<char> out(4096);
            int is_err = 0;
            int rc = hokka_js_eval_console(act.text, strlen(act.text), out.data(), out.size(), &is_err);
            if (rc != 0 && out[0] == '\0') {
                snprintf(out.data(), out.size(), "JS calistirici hazir degil");
                is_err = 1;
            }
            hokka_devtools_add_repl(g_app.dt, act.text, out.data(), is_err);
            render_page();
            refresh_devtools_data(std::string());
            break;
        }
        case HOKKA_DT_ACT_CLEAR_OVERRIDES:
            hokka_devtools_host_clear_overrides(g_app.dt);
            reload_current();
            break;
        case HOKKA_DT_ACT_CLEAR_CONSOLE:
            hokka_js_console_clear();
            hokka_devtools_clear_console(g_app.dt);
            g_app.last_v8_console_json.clear();
            hokka_devtools_rebuild_issues(g_app.dt);
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_CLEAR_STORAGE: {
            if (g_app.js_enabled) {
                char dummy[256] = {};
                int is_err = 0;
                const char *clr = "localStorage.clear();sessionStorage.clear();";
                hokka_js_eval_console(clr, strlen(clr), dummy, sizeof(dummy), &is_err);
            }
            g_app.dt->storage_count = 0;
            refresh_devtools_data(std::string());
            break;
        }
        case HOKKA_DT_ACT_SET_WINDOW_MODE:
            g_app.ui_state.devtools_mode = act.int_arg;
            if (act.int_arg == HOKKA_DT_WIN_WINDOW) {
                ensure_detached_devtools_window();
            } else {
                destroy_detached_devtools_window();
                g_app.dt_has_focus = true;
                if (g_app.main_hwnd) SetFocus(g_app.main_hwnd);
            }
            layout_children();
            if (g_app.main_hwnd) InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_TOGGLE_DARK:
            if (g_app.dt->ortam.color_scheme == HOKKA_DT_SCHEME_DARK) g_app.ui_state.theme = 1;
            else if (g_app.dt->ortam.color_scheme == HOKKA_DT_SCHEME_LIGHT) g_app.ui_state.theme = 0;
            else g_app.ui_state.theme = -1;
            apply_theme_and_mica();
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_APPLY_ORTAM: {
            hokka_net_set_throttle_ms(g_app.dt->ortam.added_latency_ms, g_app.dt->ortam.offline);
            hokka_net_set_block_pattern(g_app.dt->net_block_pattern[0] ? g_app.dt->net_block_pattern : nullptr);
            float vw = 900.0f;
            get_canvas_metrics(nullptr, nullptr, &vw);
            if (hokka_dom_node_count() > 0) {
                run_recompute_and_layout(vw);
                render_page();
            }
            refresh_devtools_data(std::string());
            break;
        }
        case HOKKA_DT_ACT_BLOCK_NET_REQ:
            if (strcmp(g_app.dt->net_block_pattern, act.text) == 0) {
                g_app.dt->net_block_pattern[0] = '\0';
            } else {
                snprintf(g_app.dt->net_block_pattern, sizeof(g_app.dt->net_block_pattern), "%s", act.text);
            }
            hokka_net_set_block_pattern(g_app.dt->net_block_pattern[0] ? g_app.dt->net_block_pattern : nullptr);
            hokka_devtools_rebuild_issues(g_app.dt);
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_REPLAY_NET_REQ:
            if (act.text[0]) {
                std::string replay_url = act.text;
                std::thread([replay_url]() {
                    HokkaFetchResult res = hokka_net_fetch(replay_url.c_str(), HOKKA_NET_PUBLIC, nullptr);
                    hokka_net_free(&res);
                }).detach();
            }
            break;
        case HOKKA_DT_ACT_RUN_SCROLL_BENCH: {
            g_app.dt->scroll_bench_running = 1;
            ShellTab *tab = active_tab_ptr();
            float orig_y = tab ? tab->scroll_y : 0.0f;
            float ms = max_scroll_y();
            for (int step = 0; step < 12; step++) {
                float sy = (ms > 0.0f) ? (ms * static_cast<float>(step % 6) / 5.0f) : 0.0f;
                if (tab) tab->scroll_y = sy;
                render_page();
            }
            if (tab) tab->scroll_y = orig_y;
            render_page();
            g_app.dt->scroll_bench_running = 0;
            invalidate_devtools();
            break;
        }
        case HOKKA_DT_ACT_CLOSE:
            close_devtools();
            break;
        case HOKKA_DT_ACT_APPLY_EDITS:
            apply_devtools_edits();
            break;
        case HOKKA_DT_ACT_FILE:
            run_devtools_file(act.int_arg, act.text);
            break;
        case HOKKA_DT_ACT_PICK_FILE:
            invalidate_devtools();                       // close the menu before the dialog
            pick_devtools_file(act.int_arg);
            break;
        case HOKKA_DT_ACT_SCROLL_PAGE:
            if (g_app.ui_state.devtools_mode == HOKKA_DT_WIN_MAX) {     // the page is hidden
                HokkaDevToolsAction side = { HOKKA_DT_ACT_SET_WINDOW_MODE, HOKKA_DT_WIN_SIDE, {0} };
                g_app.dt_ui.window_mode = HOKKA_DT_WIN_SIDE;
                execute_devtools_action(side);
            }
            clamp_scroll_y(static_cast<float>(act.int_arg));
            render_page();
            invalidate_devtools();
            break;
        case HOKKA_DT_ACT_COPY_SELECTION: {
            size_t n = 0;
            const char *sel = hokka_devtools_edit_selection(g_app.dt, &n);
            if (sel && n) {
                copy_text_to_clipboard(std::string(sel, n));
                if (act.int_arg == 1) hokka_devtools_ui_on_paste(&g_app.dt_ui, g_app.dt, "", 0);   // cut
            }
            invalidate_devtools();
            break;
        }
        case HOKKA_DT_ACT_PASTE: {
            std::string clip = clipboard_text_utf8();
            if (!clip.empty()) hokka_devtools_ui_on_paste(&g_app.dt_ui, g_app.dt, clip.data(), clip.size());
            invalidate_devtools();
            break;
        }
    }
}

// Window procedure for the detached Pencere DevTools window (HOKKA_DT_WIN_WINDOW).
// The Win32 cursor for what the DevTools pointer is on.
static LPCWSTR devtools_cursor_id(void) {
    switch (hokka_devtools_ui_cursor(&g_app.dt_ui)) {
        case HOKKA_DT_CURSOR_COL:  return IDC_SIZEWE;
        case HOKKA_DT_CURSOR_ROW:  return IDC_SIZENS;
        case HOKKA_DT_CURSOR_TEXT: return IDC_IBEAM;
        default:                   return IDC_ARROW;
    }
}

static LRESULT CALLBACK DevToolsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            create_detached_dt_target(hwnd);
            return 0;
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            if (g_app.dt_hwnd_rt) {
                UINT w = static_cast<UINT>((std::max)(1, static_cast<int>(LOWORD(lParam))));
                UINT h = static_cast<UINT>((std::max)(1, static_cast<int>(HIWORD(lParam))));
                if (FAILED(g_app.dt_hwnd_rt->Resize(D2D1::SizeU(w, h)))) {
                    create_detached_dt_target(hwnd);
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_DPICHANGED: {
            float scale = static_cast<float>(HIWORD(wParam)) / 96.0f;
            if (g_app.dt_hwnd_rt) g_app.dt_hwnd_rt->SetDpi(96.0f * scale, 96.0f * scale);
            const auto *suggested = reinterpret_cast<const RECT *>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            if (!g_app.dt_hwnd_rt) create_detached_dt_target(hwnd);
            if (g_app.dt_hwnd_rt && g_app.ui && g_app.dt) {
                HokkaDevToolsWin *painter = nullptr;
                hokka_win_ui_get_devtools_ctx(g_app.ui, nullptr, nullptr, &painter);
                RECT rc = {};
                GetClientRect(hwnd, &rc);
                UINT dpi = GetDpiForWindow(hwnd);
                float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
                float w_dip = static_cast<float>(rc.right - rc.left) / scale;
                float h_dip = static_cast<float>(rc.bottom - rc.top) / scale;
                bool dark = resolve_dark_mode(g_app.ui_state.theme);
                HokkaDevToolsPalette pal = hokka_devtools_palette(dark ? 1 : 0);

                g_app.dt_hwnd_rt->BeginDraw();
                if (hokka_win_is_high_contrast()) {
                    g_app.dt_hwnd_rt->Clear(hokka_syscolor(COLOR_WINDOW));
                } else {
                    g_app.dt_hwnd_rt->Clear(D2D1::ColorF(
                        ((pal.pane >> 16) & 0xFFu) / 255.0f,
                        ((pal.pane >> 8) & 0xFFu) / 255.0f,
                        (pal.pane & 0xFFu) / 255.0f, 1.0f));
                }
                if (painter) {
                    hokka_devtools_win_render(painter, &g_app.dt_ui, g_app.dt,
                                              g_app.dt_hwnd_rt, 0.0f, 0.0f, w_dip, h_dip,
                                              dark ? 1 : 0);
                }
                HRESULT hr = g_app.dt_hwnd_rt->EndDraw();
                if (hr == D2DERR_RECREATE_TARGET) create_detached_dt_target(hwnd);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!g_app.dt_mouse_tracking) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g_app.dt_mouse_tracking = true;
            }
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            float x = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
            float y = static_cast<float>(GET_Y_LPARAM(lParam)) / scale;
            if (g_app.dt_dragging && (wParam & MK_LBUTTON)) {
                if (hokka_devtools_ui_on_drag(&g_app.dt_ui, g_app.dt, x, y)) InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (hokka_devtools_ui_on_mouse_move(&g_app.dt_ui, x, y)) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            int px = GET_X_LPARAM(lParam), py = GET_Y_LPARAM(lParam);
            devtools_press(hwnd, px, py, static_cast<float>(px) / scale, static_cast<float>(py) / scale);
            return 0;
        }
        case WM_CAPTURECHANGED:
            g_app.dt_dragging = false;
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) != HTCLIENT) break;
            SetCursor(LoadCursorW(nullptr, devtools_cursor_id()));
            return TRUE;
        case WM_MOUSEHWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            float dx = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA * 48.0f;
            if (hokka_devtools_ui_on_hwheel(&g_app.dt_ui, pt.x / scale, pt.y / scale, dx))
                InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSELEAVE:
            g_app.dt_mouse_tracking = false;
            if (hokka_devtools_ui_on_mouse_move(&g_app.dt_ui, -1.0f, -1.0f)) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_RBUTTONUP: {
            SetFocus(hwnd);
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            execute_devtools_action(hokka_devtools_ui_on_context(&g_app.dt_ui, g_app.dt,
                static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                static_cast<float>(GET_Y_LPARAM(lParam)) / scale));
            return 0;
        }
        case WM_LBUTTONUP: {
            SetFocus(hwnd);
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            HokkaDevToolsAction act = hokka_devtools_ui_on_click(
                &g_app.dt_ui, g_app.dt,
                static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                static_cast<float>(GET_Y_LPARAM(lParam)) / scale);
            if (g_app.dt_dragging) ReleaseCapture();   // after on_click ended the selection
            execute_devtools_action(act);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            UINT dpi = GetDpiForWindow(hwnd);
            float scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<float>(WHEEL_DELTA) * 48.0f;
            if (GET_KEYSTATE_WPARAM(wParam) & MK_SHIFT) {             // Shift+wheel: sideways
                if (hokka_devtools_ui_on_hwheel(&g_app.dt_ui, pt.x / scale, pt.y / scale, -delta))
                    InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (hokka_devtools_ui_on_wheel(&g_app.dt_ui,
                    static_cast<float>(pt.x) / scale,
                    static_cast<float>(pt.y) / scale, delta)) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wParam == VK_F12 || (ctrl && shift && wParam == 'I')) {
                close_devtools();
                return 0;
            }
            bool typing = devtools_text_focus();
            HokkaDevToolsAction act = dispatch_devtools_key(wParam);
            if (act.kind != HOKKA_DT_ACT_NONE) {
                execute_devtools_action(act);
                return 0;
            }
            if (typing && !(wParam >= VK_F1 && wParam <= VK_F24)) return 0;
            break;
        }
        case WM_CHAR:
            if (text_char_allowed()) {
                HokkaDevToolsAction act = hokka_devtools_ui_on_char(
                    &g_app.dt_ui, g_app.dt, static_cast<uint32_t>(wParam));
                if (act.kind != HOKKA_DT_ACT_NONE) {
                    execute_devtools_action(act);
                    return 0;
                }
            }
            break;
        case WM_CLOSE:
            close_devtools();
            return 0;
        case WM_DESTROY:
            if (g_app.dt_hwnd_rt) { g_app.dt_hwnd_rt->Release(); g_app.dt_hwnd_rt = nullptr; }
            g_app.dt_hwnd = nullptr;
            g_app.dt_mouse_tracking = false;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---- Semantic IR viewer window ----------------------------------------------

// Window procedure for the scrollable monospace Semantic IR inspector window.
static LRESULT CALLBACK SemIrWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            if (g_app.ir_edit_hwnd) {
                MoveWindow(g_app.ir_edit_hwnd, 0, 0, LOWORD(lParam), HIWORD(lParam), TRUE);
            }
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_DESTROY:
            g_app.ir_hwnd = nullptr;
            g_app.ir_edit_hwnd = nullptr;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Opens or updates a scrollable monospace window displaying hokka_semantic_json().
static void show_semantic_ir_window(const char *highlight_url) {
    int64_t slen = 0;
    const uint8_t *sjson = hokka_semantic_json(&slen);
    std::string raw = (sjson && slen > 0)
        ? std::string(reinterpret_cast<const char *>(sjson), static_cast<size_t>(slen))
        : "{}";
    if (highlight_url && highlight_url[0]) {
        raw = std::string("// Focused link: ") + highlight_url + "\n\n" + raw;
    }

    // Win32 multiline EDIT controls expect CRLF line endings.
    std::string crlf;
    crlf.reserve(raw.size() + 128);
    for (size_t i = 0; i < raw.size(); i++) {
        if (raw[i] == '\n' && (i == 0 || raw[i - 1] != '\r')) crlf.push_back('\r');
        crlf.push_back(raw[i]);
    }

    if (!g_app.ir_hwnd) {
        int w = static_cast<int>(640.0f * g_app.dpi_scale);
        int h = static_cast<int>(480.0f * g_app.dpi_scale);
        g_app.ir_hwnd = CreateWindowExW(
            0, kSemIrWindowClass, L"Hokka Semantic IR",
            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, w, h,
            g_app.main_hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (!g_app.ir_hwnd) return;

        RECT cr = {};
        GetClientRect(g_app.ir_hwnd, &cr);
        g_app.ir_edit_hwnd = CreateWindowExW(
            0, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL |
            ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
            0, 0, cr.right, cr.bottom,
            g_app.ir_hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g_app.ir_edit_hwnd) {
            if (!g_app.ir_font) {
                int fh = -MulDiv(10, static_cast<int>(96.0f * g_app.dpi_scale), 72);
                g_app.ir_font = CreateFontW(fh, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
            }
            if (g_app.ir_font) {
                SendMessageW(g_app.ir_edit_hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.ir_font), TRUE);
            }
            SendMessageW(g_app.ir_edit_hwnd, EM_SETLIMITTEXT, 0, 0);
        }
    } else {
        ShowWindow(g_app.ir_hwnd, SW_SHOWNORMAL);
        SetForegroundWindow(g_app.ir_hwnd);
    }

    if (g_app.ir_edit_hwnd) {
        SetWindowTextW(g_app.ir_edit_hwnd, utf8_to_wide(crlf).c_str());
    }
}

// ---- Action dispatch & keyboard / scroll handling ---------------------------

// Executes a HokkaUiAction from a chrome command or hokka_win_ui_on_key/on_char.
static void execute_ui_action(const HokkaUiAction &act) {
    RECT before = {};
    if (g_app.ui) hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &before);

    switch (act.kind) {
        case HOKKA_UI_ACTION_NONE:
        case HOKKA_UI_ACTION_CONSUMED:
            break;
        case HOKKA_UI_ACTION_SELECT_TAB:
        case HOKKA_UI_ACTION_WAKE_TAB:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            select_tab(act.tab_index);
            break;
        case HOKKA_UI_ACTION_NEW_TAB:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            new_tab();
            break;
        case HOKKA_UI_ACTION_SETTINGS_TOGGLE:
            g_app.ui_state.overlay = (g_app.ui_state.overlay == HOKKA_OVERLAY_SETTINGS)
                ? HOKKA_OVERLAY_NONE : HOKKA_OVERLAY_SETTINGS;
            break;
        case HOKKA_UI_ACTION_MINIMIZE:
            ShowWindow(g_app.main_hwnd, SW_MINIMIZE);
            break;
        case HOKKA_UI_ACTION_MAXIMIZE:
            ShowWindow(g_app.main_hwnd, IsZoomed(g_app.main_hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            break;
        case HOKKA_UI_ACTION_CLOSE_WINDOW:
            PostMessageW(g_app.main_hwnd, WM_CLOSE, 0, 0);
            break;
        case HOKKA_UI_ACTION_COMMAND_TOGGLE:
            g_app.ui_state.command_all_selected = false;
            if (g_app.ui_state.overlay == HOKKA_OVERLAY_COMMAND) {
                g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            } else {
                g_app.ui_state.command_text[0] = L'\0';
                g_app.ui_state.overlay = HOKKA_OVERLAY_COMMAND;
            }
            break;
        case HOKKA_UI_ACTION_MEMORY_TOGGLE:
            g_app.ui_state.overlay = (g_app.ui_state.overlay == HOKKA_OVERLAY_MEMORY)
                ? HOKKA_OVERLAY_NONE : HOKKA_OVERLAY_MEMORY;
            if (g_app.ui_state.overlay == HOKKA_OVERLAY_MEMORY) refresh_chrome_ui();
            break;
        case HOKKA_UI_ACTION_OVERLAY_CLOSE:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            break;
        case HOKKA_UI_ACTION_NAVIGATE:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            navigate_to(wide_to_utf8(act.text, wcslen(act.text)), true);
            break;
        case HOKKA_UI_ACTION_SEARCH: {
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            std::string q = wide_to_utf8(act.text, wcslen(act.text));
            navigate_to("https://duckduckgo.com/html/?q=" + url_encode_query(q), true);
            break;
        }
        case HOKKA_UI_ACTION_SLEEP_BACKGROUND:
            sleep_background_tabs();
            break;
        case HOKKA_UI_ACTION_AGENT_OPEN:
        case HOKKA_UI_ACTION_SHOW_IR:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            show_semantic_ir_window(nullptr);
            break;
        case HOKKA_UI_ACTION_JS_TOGGLE:
            toggle_js();
            break;
        case HOKKA_UI_ACTION_PAGE_MENU:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            run_page_menu(act.value);
            break;
        case HOKKA_UI_ACTION_DEVTOOLS_TOGGLE:
            g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
            toggle_devtools();
            break;
        case HOKKA_UI_ACTION_THEME_SET:
            g_app.ui_state.theme = act.value;
            apply_theme_and_mica();
            break;
        case HOKKA_UI_ACTION_LANGUAGE_CYCLE: {
            // Runtime switch (#238): cycle en -> tr -> de, persist, then
            // sync_hokka_shell() below rebuilds the chrome document from
            // the new catalog. Page/tab state is untouched.
            int next_locale = (hokka_l10n_current_locale() + 1) % HOKKA_L10N_LOCALE_COUNT;
            hokka_ui_locale_set(sl_u8{ (uint8_t *)hokka_l10n_tag_for_locale(next_locale),
                                       (int64_t)strlen(hokka_l10n_tag_for_locale(next_locale)) });
            hokka_l10n_settings_save(NULL);
            hokka_chrome_shell_reset();
            break;
        }
    }

    // Typing in the command bar must not re-run page layout per keystroke:
    // relayout only when the page card actually moved, else just re-cut holes.
    RECT after = {};
    if (g_app.ui) hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &after);
    if (!EqualRect(&before, &after)) layout_children();
    else sync_hokka_shell();
}

// Scrolls the active page by `delta_dip` logical pixels and repaints if moved.
static void scroll_page_by(float delta_dip) {
    ShellTab *t = active_tab_ptr();
    if (!t) return;
    float prev = t->scroll_y;
    float next = clamp_scroll_y(prev + delta_dip);
    if (std::fabs(next - prev) > 0.01f) render_page();
}

// Handles page-level arrow/page/home/end/space scrolling when no modal overlay is open.
static bool handle_scroll_key(WPARAM vk, bool shift) {
    uint32_t hpx = 1;
    get_canvas_metrics(nullptr, &hpx, nullptr);
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    float page_step = (std::max)(120.0f, (static_cast<float>(hpx) / scale) * 0.85f);

    ShellTab *t = active_tab_ptr();
    float cur = t ? t->scroll_y : 0.0f;
    if (vk == VK_DOWN)      { scroll_page_by(kWheelScrollStep); return true; }
    if (vk == VK_UP)        { scroll_page_by(-kWheelScrollStep); return true; }
    if (vk == VK_NEXT)      { scroll_page_by(page_step); return true; }
    if (vk == VK_PRIOR)     { scroll_page_by(-page_step); return true; }
    if (vk == VK_SPACE)     { scroll_page_by(shift ? -page_step : page_step); return true; }
    if (vk == VK_HOME)      { scroll_page_by(-cur); return true; }
    if (vk == VK_END)       { scroll_page_by(max_scroll_y() - cur); return true; }
    return false;
}

// Dispatches browser keyboard shortcuts and UI overlay key handling.
static bool handle_keydown(WPARAM vk) {
    bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    bool alt   = (GetKeyState(VK_MENU) & 0x8000) != 0;
    // AltGr reports as Ctrl+Alt on Windows; it types a character, not a chord.
    bool shortcut_ctrl = ctrl && !alt;

    // DevTools text focus (Kod editor, search, REPL) gets every key first,
    // before page selection copy, chrome shortcuts and page scrolling.
    bool dt_docked = g_app.ui_state.devtools_open && g_app.dt && g_app.dt_has_focus &&
                     g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
                     (g_app.ui_state.devtools_mode == HOKKA_DT_WIN_SIDE ||
                      g_app.ui_state.devtools_mode == HOKKA_DT_WIN_MAX);
    if (dt_docked && devtools_text_focus() && vk != VK_F12 && !(ctrl && shift && vk == 'I')) {
        HokkaDevToolsAction dact = dispatch_devtools_key(vk);
        if (dact.kind != HOKKA_DT_ACT_NONE) { execute_devtools_action(dact); return true; }
        if (!(vk >= VK_F1 && vk <= VK_F24) && !(ctrl && !alt)) return true;   // typed keys stay in DevTools
    }

    if (alt && vk == VK_LEFT)  { navigate_history(-1); return true; }
    if (alt && vk == VK_RIGHT) { navigate_history(1); return true; }

    // Page shortcuts, when no overlay or command bar is open.
    if (ctrl && !shift && !alt && g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
        (vk == 'S' || vk == 'A' || vk == 'U')) {
        run_page_menu(vk == 'S' ? HOKKA_PM_SAVE_PAGE : vk == 'A' ? HOKKA_PM_SELECT_ALL : HOKKA_PM_VIEW_SOURCE);
        return true;
    }

    // Ctrl+C copies the page selection when no overlay or command bar is open.
    if (ctrl && !shift && !alt && vk == 'C' && g_app.ui_state.overlay == HOKKA_OVERLAY_NONE) {
        std::string sel = selection_text_utf8();
        if (!sel.empty()) {
            copy_text_to_clipboard(sel);
            return true;
        }
    }

    HokkaOverlayKind before_ov = g_app.ui_state.overlay;
    wchar_t prev_cmd[256] = {};
    wcscpy_s(prev_cmd, g_app.ui_state.command_text);
    if (g_app.ui) {
        HokkaUiAction act = hokka_win_ui_on_key(g_app.ui, &g_app.ui_state, vk, shortcut_ctrl, shift);
        bool cmd_changed = wcscmp(prev_cmd, g_app.ui_state.command_text) != 0;
        if (act.kind != HOKKA_UI_ACTION_NONE || g_app.ui_state.overlay != before_ov || cmd_changed) {
            execute_ui_action(act);
            return true;
        }
    }

    if (ctrl && shift && !alt) {
        if (vk == 'S') { sleep_background_tabs(); return true; }
        if (vk == 'M') {
            g_app.ui_state.overlay = (g_app.ui_state.overlay == HOKKA_OVERLAY_MEMORY)
                ? HOKKA_OVERLAY_NONE : HOKKA_OVERLAY_MEMORY;
            if (g_app.ui_state.overlay == HOKKA_OVERLAY_MEMORY) refresh_chrome_ui();
            sync_hokka_shell();
            InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
            return true;
        }
        if (vk == 'I') { toggle_devtools(); return true; }
        if (vk == 'J') { toggle_js(); return true; }
        if (vk == VK_TAB && g_app.tabs.size() > 1) {
            int n = static_cast<int>(g_app.tabs.size());
            select_tab((g_app.active_tab + n - 1) % n);
            return true;
        }
    }

    if (vk == VK_F12) { toggle_devtools(); return true; }

    if (g_app.ui_state.devtools_open && g_app.dt_has_focus &&
        g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
        (g_app.ui_state.devtools_mode == HOKKA_DT_WIN_SIDE ||
         g_app.ui_state.devtools_mode == HOKKA_DT_WIN_MAX)) {
        HokkaDevToolsAction dact = dispatch_devtools_key(vk);
        if (dact.kind != HOKKA_DT_ACT_NONE) {
            execute_devtools_action(dact);
            return true;
        }
    }

    if (ctrl && !shift && !alt) {
        if (vk == 'T') { new_tab(); return true; }
        if (vk == 'W') { close_tab(); return true; }
        if (vk == 'L') {
            g_app.ui_state.command_text[0] = L'\0';
            g_app.ui_state.command_all_selected = false;
            g_app.ui_state.overlay = (g_app.ui_state.overlay == HOKKA_OVERLAY_COMMAND)
                ? HOKKA_OVERLAY_NONE : HOKKA_OVERLAY_COMMAND;
            sync_hokka_shell();
            InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
            return true;
        }
        if (vk == 'R') { reload_current(); return true; }
        if (vk == 'O') { open_local_file_dialog(); return true; }
        if (vk == '0') { navigate_to(bundled_welcome_url(), true); return true; }
        if (vk == VK_OEM_5) { // Ctrl+\ toggles sidebar
            g_app.ui_state.sidebar_visible = !g_app.ui_state.sidebar_visible;
            layout_children();
            InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
            return true;
        }
        if (vk == VK_OEM_4) { navigate_history(-1); return true; } // Ctrl+[
        if (vk == VK_OEM_6) { navigate_history(1); return true; }  // Ctrl+]
        if (vk == VK_TAB && g_app.tabs.size() > 1) {
            select_tab((g_app.active_tab + 1) % static_cast<int>(g_app.tabs.size()));
            return true;
        }
    }

    if (vk == VK_F5) { reload_current(); return true; }
    // A focused page control owns Backspace/Enter before scrolling keys.
    if (!ctrl && !alt && g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
        (vk == VK_BACK || vk == VK_RETURN || vk == VK_LEFT || vk == VK_UP || vk == VK_RIGHT || vk == VK_DOWN)) {
        const uint8_t *submit_url = nullptr;
        int64_t submit_len = 0;
        uint32_t form_code = (vk == VK_BACK) ? 8u : (vk == VK_RETURN) ? 13u
            : (vk == VK_LEFT) ? 37u : (vk == VK_UP) ? 38u : (vk == VK_RIGHT) ? 39u : 40u;
        if (hokka_page_form_key(form_code, 0, &submit_url, &submit_len)) {
            if (submit_url && submit_len > 0) {
                ShellTab *tab = active_tab_ptr();
                std::string resolved = resolve_url(
                    std::string(reinterpret_cast<const char *>(submit_url), static_cast<size_t>(submit_len)),
                    tab ? tab_current_url(*tab) : std::string());
                navigate_to(resolved, true);
            }
            InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
            return true;
        }
    }
    if (vk == VK_ESCAPE && g_app.ui_state.overlay != HOKKA_OVERLAY_NONE) {
        g_app.ui_state.overlay = HOKKA_OVERLAY_NONE;
        sync_hokka_shell();
        InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
        return true;
    }

    if (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE || g_app.ui_state.overlay == HOKKA_OVERLAY_PRESSURE) {
        return handle_scroll_key(vk, shift);
    }
    if (g_app.ui_state.overlay == HOKKA_OVERLAY_COMMAND && !ctrl && !alt) {
        InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
        return true;
    }
    return false;
}

// ---- Canvas & Main window procedures ----------------------------------------

// Handles mouse wheel, link clicks, right-click context menu, and on-demand paint
// for the child WebGPU page HWND.
// True while the next page click selects an element instead of acting on it.
static bool picking_element(void) {
    return g_app.dt && g_app.ui_state.devtools_open && g_app.dt_ui.pick_mode;
}

// Win32 input state for the shell input contract; only fed while a trace runs.
static HokkaWinInput g_input_state;

// Appends one window message to the --trace-input file as HokkaEvents (#196).
// Observes only: existing handlers still act on the native message. Pointer
// coordinates are mapped into the main window's client space.
static void trace_input(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!hokka_input_trace_active()) return;
    bool main = (hwnd == g_app.main_hwnd);
    if (!main && (msg == WM_SIZE || msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == WM_CLOSE)) return;

    // 1. IME: the preedit string needs the window's input context.
    if (msg == WM_IME_COMPOSITION && (lParam & GCS_COMPSTR)) {
        HIMC imc = ImmGetContext(hwnd);
        if (!imc) return;
        uint16_t buf[64];
        LONG bytes = ImmGetCompositionStringW(imc, GCS_COMPSTR, buf, sizeof(buf));
        LONG caret = ImmGetCompositionStringW(imc, GCS_CURSORPOS, nullptr, 0);
        ImmReleaseContext(hwnd, imc);
        HokkaEvent pe;
        size_t units = bytes > 0 ? static_cast<size_t>(bytes) / 2 : 0;
        hokka_input_preedit_event(buf, units, caret > 0 ? static_cast<size_t>(caret) : 0, &pe);
        hokka_input_trace_event(&pe);
        return;   // the committed text arrives later as WM_CHAR
    }
    if (msg == WM_IME_ENDCOMPOSITION) {
        HokkaEvent pe;
        hokka_input_preedit_event(nullptr, 0, 0, &pe);
        hokka_input_trace_event(&pe);
        return;
    }

    // 2. Everything else goes through the pure translator.
    POINT o = { 0, 0 };
    if (!main) MapWindowPoints(hwnd, g_app.main_hwnd, &o, 1);
    float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
    g_input_state.scroll_px_per_notch = kWheelScrollStep * scale;
    HokkaEvent ev[2];
    int n = hokka_win_input_translate(&g_input_state, msg, wParam, lParam,
                                      static_cast<uint32_t>(GetMessageTime()), o.x, o.y, ev);
    for (int i = 0; i < n; i++) hokka_input_trace_event(&ev[i]);
}

// The page viewport inside the Hokka UI canvas, in canvas px (#148).
static RECT shell_page_rect(void) {
    RECT rc = {};
    if (g_app.ui) hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &rc);
    return rc;
}

static LRESULT CALLBACK CanvasWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    trace_input(hwnd, msg, wParam, lParam);
    // Docked DevTools under Hokka UI (#201): the main window's DevTools input
    // code owns the pane. The canvas sits at the main window's client origin,
    // so client coordinates pass through unchanged; wheel and cursor messages
    // carry screen coordinates or none and are checked at the cursor.
    if (g_app.ui_state.devtools_open) {
        bool pointer = is_canvas_pointer_msg(msg) || msg == WM_RBUTTONUP || msg == WM_RBUTTONDOWN ||
                       msg == WM_LBUTTONDBLCLK;
        bool at_cursor = msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL || msg == WM_SETCURSOR;
        POINT at = {};
        if (pointer) {
            at.x = GET_X_LPARAM(lParam);
            at.y = GET_Y_LPARAM(lParam);
        } else if (at_cursor) {
            GetCursorPos(&at);
            ScreenToClient(g_app.main_hwnd, &at);
        }
        if ((pointer || at_cursor) && (g_app.dt_dragging || shell_point_on_devtools(at.x, at.y))) {
            if (msg == WM_SETCURSOR) wParam = reinterpret_cast<WPARAM>(g_app.main_hwnd);
            return SendMessageW(g_app.main_hwnd, msg, wParam, lParam);
        }
    }
    // Hokka UI input routing (#148, #204). The canvas is the whole window: a
    // point belongs to the page inside the page rect unless the chrome's
    // floating layer is painted there. The press decides the owner until its
    // release. A chrome press runs its command only when the release is on the
    // same command; a chrome click on nothing closes an open flyout. A page
    // press keeps the page even if the pointer crosses the chrome, and its
    // release over the chrome never clicks a link.
    if (g_app.chrome_loaded && msg == WM_NCHITTEST) {
        // Empty titlebar, resize borders and the caption buttons are Windows':
        // let them through to the main window (drag, Snap Layouts, buttons).
        POINT sp = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (caption_button_at(g_app.main_hwnd, sp.x, sp.y) != HTNOWHERE) return HTTRANSPARENT;
        POINT cp = sp;
        ScreenToClient(g_app.main_hwnd, &cp);
        if (hokka_win_ui_nchittest(g_app.ui, &g_app.ui_state, cp.x, cp.y) != HTCLIENT) return HTTRANSPARENT;
        return HTCLIENT;
    }
    if (msg == WM_MOUSEMOVE && !g_app.canvas_mouse_tracking) {
        // Leaving the window from chrome or DevTools must clear their hover too.
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        g_app.canvas_mouse_tracking = true;
    }
    if (g_app.chrome_loaded && (is_canvas_pointer_msg(msg) || msg == WM_RBUTTONUP)) {
        float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
        int px = GET_X_LPARAM(lParam), py = GET_Y_LPARAM(lParam);
        float dx = static_cast<float>(px) / scale, dy = static_cast<float>(py) / scale;
        RECT page = shell_page_rect();
        POINT p = { px, py };
        bool in_page = PtInRect(&page, p) && !hokka_chrome_shell_over_hit(dx, dy);
        int32_t arg = -1;
        HokkaChromeCmd here = in_page ? HOKKA_CHROME_CMD_NONE : hokka_chrome_shell_command_at(dx, dy, &arg);
        if (msg == WM_LBUTTONDOWN) {
            g_app.ptr_owner = in_page ? AppState::PointerOwner::Page : AppState::PointerOwner::Chrome;
            g_app.chrome_press_cmd = here;
            g_app.chrome_press_arg = arg;
        } else if (msg == WM_LBUTTONUP) {
            AppState::PointerOwner owner = g_app.ptr_owner;
            HokkaChromeCmd pressed = g_app.chrome_press_cmd;
            int32_t pressed_arg = g_app.chrome_press_arg;
            g_app.ptr_owner = AppState::PointerOwner::None;
            g_app.chrome_press_cmd = HOKKA_CHROME_CMD_NONE;
            if (owner == AppState::PointerOwner::Chrome) {
                if (pressed != HOKKA_CHROME_CMD_NONE && here == pressed && arg == pressed_arg) {
                    run_chrome_command(pressed, pressed_arg);
                } else if (pressed == HOKKA_CHROME_CMD_NONE && dismiss_open_overlay()) {
                    sync_hokka_shell();
                }
                return 0;
            }
            if (owner != AppState::PointerOwner::Page) return 0;   // no press we own
            if (!in_page) {
                // Page press released over the chrome: end the drag, no click.
                (void)hokka_page_pointer_up(&g_app.page_pt);
                ReleaseCapture();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
        } else if (msg == WM_RBUTTONUP && !in_page) {
            return 0;   // no page menu over the chrome
        }
        // A page click while a flyout is open only closes it (light dismiss).
        if (in_page && msg == WM_LBUTTONDOWN && dismiss_open_overlay()) {
            g_app.ptr_owner = AppState::PointerOwner::None;
            sync_hokka_shell();
            return 0;
        }
        if (!in_page && g_app.ptr_owner != AppState::PointerOwner::Page) {
            // Hover over the chrome: :hover styles, and the page loses its hover.
            if (msg == WM_MOUSEMOVE && hokka_chrome_shell_hover(dx, dy) && g_app.renderer) {
                hokka_win_renderer_set_shell(g_app.renderer, true, page.left / scale, page.top / scale,
                                             (page.right - page.left) / scale, (page.bottom - page.top) / scale,
                                             hokka_chrome_shell_over_first());
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (msg == WM_MOUSEMOVE && hokka_chrome_shell_hover(-1.0f, -1.0f)) InvalidateRect(hwnd, nullptr, FALSE);
        lParam = MAKELPARAM(px - page.left, py - page.top);
    }
    if (g_app.chrome_uia) {
        LRESULT uia = 0;
        if (msg == WM_GETOBJECT && hokka_chrome_uia_get_object(g_app.chrome_uia, wParam, lParam, &uia)) return uia;
        if (msg == WM_HOKKA_CHROME_CMD) {
            // Screen-reader Invoke: re-checked against the allowlist enum range.
            HokkaChromeCmd cmd = static_cast<HokkaChromeCmd>(wParam);
            if (cmd > HOKKA_CHROME_CMD_NONE && cmd <= HOKKA_CHROME_CMD_LAST)
                run_chrome_command(cmd, static_cast<int32_t>(lParam));
            return 0;
        }
        if (msg == WM_DESTROY) {
            hokka_chrome_uia_destroy(g_app.chrome_uia);
            g_app.chrome_uia = nullptr;
            g_app.chrome_uia_closed = true;
        }
    }
    switch (msg) {
        case WM_TIMER:
            if (wParam == kPagePresentRetryTimer) {
                KillTimer(hwnd, kPagePresentRetryTimer);
                render_page(false);
                return 0;
            }
            if (wParam == kGpuIdleTimer) {
                KillTimer(hwnd, kGpuIdleTimer);
                if (g_app.gpu_host && hokka_gpu_host_reclaim_if_idle(g_app.gpu_host, UINT64_MAX)) {
                    sync_active_tab_gpu_bytes();
                    render_page(false);
                } else if (g_app.gpu_host && hokka_gpu_host_is_open(g_app.gpu_host) &&
                           hokka_gpu_host_consumer_count(g_app.gpu_host) == 0) {
                    SetTimer(hwnd, kGpuIdleTimer, g_app.gpu_idle_ms, nullptr);
                }
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            EndPaint(hwnd, &ps);
            render_page();
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            scroll_page_by(-static_cast<float>(delta) / static_cast<float>(WHEEL_DELTA) * kWheelScrollStep);
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!g_app.canvas_mouse_tracking) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g_app.canvas_mouse_tracking = true;
            }
            float dx = 0.0f, dy = 0.0f;
            canvas_doc_point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), &dx, &dy);
            float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
            if (picking_element()) {
                if (hokka_devtools_ui_pick_move(&g_app.dt_ui, g_app.dt, dx, dy)) invalidate_devtools();
                return 0;
            }
            HokkaPointerResult r = hokka_page_pointer_move(&g_app.page_pt, dx, dy,
                GET_X_LPARAM(lParam) / scale, GET_Y_LPARAM(lParam) / scale);
            g_app.page_cursor = r.cursor;
            if (r.needs_layout) pointer_refresh_page();
            else if (r.needs_redraw) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSELEAVE:
            g_app.canvas_mouse_tracking = false;
            g_app.page_cursor = hokka_page_pointer_leave(&g_app.page_pt).cursor;
            if (hokka_chrome_shell_hover(-1.0f, -1.0f)) InvalidateRect(hwnd, nullptr, FALSE);
            if (g_app.ui_state.devtools_open && hokka_devtools_ui_on_mouse_move(&g_app.dt_ui, -1.0f, -1.0f))
                InvalidateRect(hwnd, nullptr, FALSE);
            pointer_refresh_page();
            return 0;
        case WM_SETCURSOR: {
            if (LOWORD(lParam) != HTCLIENT) break;
            LPCWSTR id = IDC_ARROW;
            if (picking_element()) id = IDC_CROSS;
            else if (g_app.page_cursor == 1) id = IDC_HAND;
            else if (g_app.page_cursor == 2) id = IDC_IBEAM;
            SetCursor(LoadCursorW(nullptr, id));
            return TRUE;
        }
        case WM_LBUTTONDOWN: {
            SetFocus(g_app.main_hwnd);
            if (picking_element()) return 0;          // the release picks; no selection starts
            float dx = 0.0f, dy = 0.0f;
            canvas_doc_point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), &dx, &dy);
            float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
            int px = GET_X_LPARAM(lParam), py = GET_Y_LPARAM(lParam);
            {
                // Press only focuses + starts selection tracking; the
                // trusted JS click fires on release (browser order).
                (void)hokka_input_at(dx, dy);
            }
            (void)hokka_page_pointer_down_click(&g_app.page_pt, dx, dy, px / scale, py / scale,
                                                static_cast<uint32_t>(click_count_at(px, py)));
            SetCapture(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            SetFocus(g_app.main_hwnd);
            g_app.dt_has_focus = false;
            ReleaseCapture();
            if (picking_element()) {
                float px = 0.0f, py = 0.0f;
                canvas_doc_point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), &px, &py);
                execute_devtools_action(hokka_devtools_ui_pick_click(&g_app.dt_ui, g_app.dt, px, py));
                invalidate_devtools();
                return 0;
            }
            if (hokka_page_pointer_up(&g_app.page_pt)) return 0;   // selected text, no link
            if (dismiss_open_overlay()) return 0;
            {
                float uscale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                float udx = 0.0f, udy = 0.0f;
                canvas_doc_point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), &udx, &udy);
                uint32_t cw = 0, ch = 0;
                float vw = 0.0f;
                get_canvas_metrics(&cw, &ch, &vw);
                if (vw <= 0.0f) vw = static_cast<float>(cw) / uscale;
                if (hokka_js_ready() && hokka_page_click_js(udx, udy, vw)) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
            ShellTab *tab = active_tab_ptr();
            float doc_x = static_cast<float>(GET_X_LPARAM(lParam)) / scale;
            float doc_y = static_cast<float>(GET_Y_LPARAM(lParam)) / scale + (tab ? tab->scroll_y : 0.0f);
            int64_t hlen = 0;
            const uint8_t *href = hokka_hit_test_href(doc_x, doc_y, &hlen);
            if (!href || hlen <= 0) return 0;

            std::string base = tab ? tab_current_url(*tab) : std::string();
            std::string resolved = resolve_url(
                std::string(reinterpret_cast<const char *>(href), static_cast<size_t>(hlen)), base);
            if (!subresource_allowed(base, resolved)) return 0;

            bool ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (ctrl && shift) {
                create_tab(resolved, true);
                refresh_chrome_ui();
            } else if (ctrl) {
                if (ShellTab *prev = active_tab_ptr()) {
                    if (hokka_tab_state(prev->tab_id) == CORE_TAB_ACTIVE) {
                        hokka_tab_transition(prev->tab_id, CORE_TAB_FROZEN);
                        hokka_tab_set_reason(prev->tab_id, CORE_REASON_SWITCHED);
                    }
                }
                g_app.active_tab = create_tab(resolved, false);
                navigate_to(resolved, false);
            } else {
                navigate_to(resolved, true);
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            SetFocus(g_app.main_hwnd);
            float doc_x = 0.0f, doc_y = 0.0f;
            canvas_doc_point(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), &doc_x, &doc_y);
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            {   // lParam was made page-local by the routing above
                RECT page = shell_page_rect();
                pt.x += page.left;
                pt.y += page.top;
            }
            MapWindowPoints(hwnd, g_app.main_hwnd, &pt, 1);
            open_page_menu(doc_x, doc_y, pt.x, pt.y);
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (handle_keydown(wParam)) return 0;
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// Returns HTMINBUTTON / HTMAXBUTTON / HTCLOSE when screen point (sx, sy) lies on
// the caption buttons DWM draws, else HTNOWHERE. Uses their drawn bounds, so it
// holds when maximized too: there WM_NCCALCSIZE pins the client to the work
// area and DwmDefWindowProc's own hit-test misses the buttons.
static LRESULT caption_button_at(HWND hwnd, int sx, int sy) {
    RECT wr = {}, cb = {};
    if (!GetWindowRect(hwnd, &wr) ||
        FAILED(DwmGetWindowAttribute(hwnd, DWMWA_CAPTION_BUTTON_BOUNDS, &cb, sizeof(cb))) ||
        cb.right - cb.left < 3) {
        return HTNOWHERE;
    }
    int x = sx - wr.left, y = sy - wr.top;   // bounds are window-relative
    if (x < cb.left || x >= cb.right || y < cb.top || y >= cb.bottom) return HTNOWHERE;
    int i = (x - cb.left) * 3 / (cb.right - cb.left);   // three equal-width buttons
    return i == 0 ? HTMINBUTTON : (i == 1 ? HTMAXBUTTON : HTCLOSE);
}

// Main frameless window procedure: Mica chrome, hit-testing, input, and worker posts.
static LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    trace_input(hwnd, msg, wParam, lParam);
    // The caption buttons are Windows' own, drawn by DWM on the extended frame;
    // DWM must see hit-tests and mouse input first so they hover, press and
    // offer Snap Layouts like any other window.
    LRESULT dwm_result = 0;
    if (!g_app.headless_mode && DwmDefWindowProc(hwnd, msg, wParam, lParam, &dwm_result)) {
        return dwm_result;
    }
    switch (msg) {
        case WM_CREATE: {
            if (g_app.headless_mode) return 0;
            UINT dpi = GetDpiForWindow(hwnd);
            g_app.dpi_scale = dpi ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
            RECT rc = {};
            GetClientRect(hwnd, &rc);
            uint32_t wpx = static_cast<uint32_t>((std::max)(1L, rc.right - rc.left));
            uint32_t hpx = static_cast<uint32_t>((std::max)(1L, rc.bottom - rc.top));

            bool dark = resolve_dark_mode(g_app.ui_state.theme);
            apply_dwm_mica(hwnd, dark);
            hokka_set_preferred_dark(dark ? 1 : 0);

            g_app.ui = hokka_win_ui_create(hwnd, wpx, hpx, g_app.dpi_scale);
            if (g_app.ui && g_app.dt) {
                hokka_win_ui_set_devtools(g_app.ui, g_app.dt, &g_app.dt_ui);
            }
            g_app.canvas_hwnd = CreateWindowExW(
                0, kCanvasWindowClass, nullptr, WS_CHILD | WS_VISIBLE,
                0, 0, 100, 100, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);

            RECT crc = {};
            if (g_app.ui) hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &crc);
            uint32_t cw = static_cast<uint32_t>((std::max)(1L, crc.right - crc.left));
            uint32_t ch = static_cast<uint32_t>((std::max)(1L, crc.bottom - crc.top));
            if (g_app.canvas_hwnd) {
                g_app.renderer = hokka_win_renderer_create(g_app.canvas_hwnd, cw, ch, g_app.dpi_scale,
                                                           g_app.backend_want);
                report_backend_failure(g_app.renderer);
                if (!g_app.gpu_host) {
                    g_app.gpu_host = hokka_gpu_host_create(g_app.canvas_hwnd, cw, ch,
                                                           g_app.gpu_mode, g_app.gpu_idle_ms);
                }
                if (g_app.gpu_host && g_app.gpu_test_consumer && g_app.gpu_test_consumer_id == 0) {
                    g_app.gpu_test_consumer_id = hokka_gpu_host_acquire(
                        g_app.gpu_host, HOKKA_GPU_CONSUMER_TEST, g_app.gpu_power, nullptr, nullptr);
                }
            }
            layout_children();
            if (g_app.ui_state.devtools_open && g_app.ui_state.devtools_mode == HOKKA_DT_WIN_WINDOW) {
                ensure_detached_devtools_window();
            }
            return 0;
        }
        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                auto *nc = reinterpret_cast<NCCALCSIZE_PARAMS *>(lParam);
                if (IsZoomed(hwnd)) {
                    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO mi = {};
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(mon, &mi)) nc->rgrc[0] = mi.rcWork;
                }
                return 0;
            }
            break;
        case WM_NCHITTEST: {
            if (!g_app.ui) break;
            // HTMAXBUTTON here is also what makes Windows 11 offer Snap Layouts.
            LRESULT btn = caption_button_at(hwnd, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            if (btn != HTNOWHERE) return btn;
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            return hokka_win_ui_nchittest(g_app.ui, &g_app.ui_state, pt.x, pt.y);
        }
        // Caption buttons DwmDefWindowProc let through: act on release over the
        // same button, like a real button. DefWindowProc is kept out because it
        // would paint classic (pre-DWM) buttons over our client area.
        case WM_NCLBUTTONDOWN:
            if (wParam == HTMINBUTTON || wParam == HTMAXBUTTON || wParam == HTCLOSE) {
                g_app.caption_pressed = static_cast<LRESULT>(wParam);
                return 0;
            }
            g_app.caption_pressed = HTNOWHERE;
            break;
        case WM_NCLBUTTONUP: {
            LRESULT pressed = g_app.caption_pressed;
            g_app.caption_pressed = HTNOWHERE;
            if (pressed == HTNOWHERE) break;
            if (static_cast<LRESULT>(wParam) != pressed) return 0;   // dragged off: cancel
            if (pressed == HTMINBUTTON)      ShowWindow(hwnd, SW_MINIMIZE);
            else if (pressed == HTMAXBUTTON) ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            else                             PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto *mmi = reinterpret_cast<MINMAXINFO *>(lParam);
            float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
            mmi->ptMinTrackSize.x = static_cast<LONG>(640.0f * scale);
            mmi->ptMinTrackSize.y = static_cast<LONG>(420.0f * scale);
            return 0;
        }
        case WM_SIZE: {
            if (wParam == SIZE_MINIMIZED) return 0;
            uint32_t w = static_cast<uint32_t>((std::max)(1, static_cast<int>(LOWORD(lParam))));
            uint32_t h = static_cast<uint32_t>((std::max)(1, static_cast<int>(HIWORD(lParam))));
            g_app.ui_state.maximized = (wParam == SIZE_MAXIMIZED);
            if (g_app.ui) hokka_win_ui_resize(g_app.ui, w, h, g_app.dpi_scale);
            layout_children();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_DPICHANGED: {
            g_app.dpi_scale = static_cast<float>(HIWORD(wParam)) / 96.0f;
            const auto *suggested = reinterpret_cast<const RECT *>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
            apply_theme_and_mica();
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            // The chrome document on the canvas draws the window (#148).
            sync_hokka_shell();
            // DevTools code invalidates the main window; the pane is drawn on
            // the canvas, so pass the repaint on (#201).
            if (g_app.ui_state.devtools_open && g_app.canvas_hwnd) InvalidateRect(g_app.canvas_hwnd, nullptr, FALSE);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE: {
            // Reached only through the canvas, which tracks the leave (#201).
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);
            bool need_redraw = false;
            RECT drag_rc = {};
            if (g_app.dt_dragging && (wParam & MK_LBUTTON) && g_app.ui && g_app.dt &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &drag_rc)) {
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                int moved = hokka_devtools_ui_on_drag(&g_app.dt_ui, g_app.dt,
                        static_cast<float>(mx - drag_rc.left) / scale,
                        static_cast<float>(my - drag_rc.top) / scale);
                if (moved == 2) layout_children();      // side panel width: the page moves too
                if (moved) InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            RECT dt_rc = {};
            POINT pt = { mx, my };
            if (g_app.ui && g_app.dt &&
                (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE ||
                 g_app.ui_state.overlay == HOKKA_OVERLAY_PRESSURE) &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) &&
                PtInRect(&dt_rc, pt)) {
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                if (hokka_devtools_ui_on_mouse_move(&g_app.dt_ui,
                        static_cast<float>(mx - dt_rc.left) / scale,
                        static_cast<float>(my - dt_rc.top) / scale)) {
                    need_redraw = true;
                }
            } else if (g_app.ui_state.devtools_open &&
                       hokka_devtools_ui_on_mouse_move(&g_app.dt_ui, -1.0f, -1.0f)) {
                need_redraw = true;
            }
            if (need_redraw) InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSELEAVE:
            if (g_app.ui_state.devtools_open &&
                hokka_devtools_ui_on_mouse_move(&g_app.dt_ui, -1.0f, -1.0f)) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            RECT dt_rc = {};
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (g_app.ui && g_app.dt && g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) &&
                PtInRect(&dt_rc, pt)) {
                SetFocus(hwnd);
                g_app.dt_has_focus = true;
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                devtools_press(hwnd, pt.x, pt.y, static_cast<float>(pt.x - dt_rc.left) / scale,
                               static_cast<float>(pt.y - dt_rc.top) / scale);
            }
            break;
        }
        case WM_CAPTURECHANGED:
            g_app.dt_dragging = false;
            break;
        case WM_RBUTTONUP: {
            RECT dt_rc = {};
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (!g_app.ui || !g_app.dt || g_app.ui_state.overlay != HOKKA_OVERLAY_NONE ||
                !hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) || !PtInRect(&dt_rc, pt)) break;
            SetFocus(hwnd);
            g_app.dt_has_focus = true;
            float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
            execute_devtools_action(hokka_devtools_ui_on_context(&g_app.dt_ui, g_app.dt,
                static_cast<float>(pt.x - dt_rc.left) / scale, static_cast<float>(pt.y - dt_rc.top) / scale));
            return 0;
        }
        case WM_SETCURSOR: {
            if (LOWORD(lParam) != HTCLIENT || reinterpret_cast<HWND>(wParam) != hwnd) break;
            RECT rc = {};
            POINT at = {};
            if (g_app.ui && g_app.ui_state.devtools_open && GetCursorPos(&at) && ScreenToClient(hwnd, &at) &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &rc) && (g_app.dt_dragging || PtInRect(&rc, at))) {
                SetCursor(LoadCursorW(nullptr, devtools_cursor_id()));
                return TRUE;
            }
            break;
        }
        case WM_TIMER:
            if (wParam != kBlinkTimer) break;
            if (g_app.ui_state.devtools_open && hokka_devtools_ui_on_blink(&g_app.dt_ui)) invalidate_devtools();
            else KillTimer(hwnd, kBlinkTimer);
            return 0;
        case WM_MOUSEHWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            RECT dt_rc = {};
            if (g_app.ui && g_app.dt && hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) &&
                PtInRect(&dt_rc, pt)) {
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                float dx = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA * kWheelScrollStep;
                if (hokka_devtools_ui_on_hwheel(&g_app.dt_ui, (pt.x - dt_rc.left) / scale,
                                                (pt.y - dt_rc.top) / scale, dx)) invalidate_devtools();
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            SetFocus(hwnd);
            if (!g_app.ui) return 0;
            int mx = GET_X_LPARAM(lParam);
            int my = GET_Y_LPARAM(lParam);
            if (g_app.dt_dragging) {      // end of a code selection, wherever it was released
                HokkaDevToolsAction dact = hokka_devtools_ui_on_click(&g_app.dt_ui, g_app.dt, -1.0f, -1.0f);
                ReleaseCapture();
                execute_devtools_action(dact);
                return 0;
            }
            RECT dt_rc = {};
            POINT pt = { mx, my };
            if (g_app.dt &&
                (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE ||
                 g_app.ui_state.overlay == HOKKA_OVERLAY_PRESSURE) &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) &&
                PtInRect(&dt_rc, pt)) {
                g_app.dt_has_focus = true;
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                HokkaDevToolsAction dact = hokka_devtools_ui_on_click(
                    &g_app.dt_ui, g_app.dt,
                    static_cast<float>(mx - dt_rc.left) / scale,
                    static_cast<float>(my - dt_rc.top) / scale);
                execute_devtools_action(dact);
                return 0;
            }
            g_app.dt_has_focus = false;
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            RECT dt_rc = {};
            if (g_app.ui && g_app.dt &&
                (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE ||
                 g_app.ui_state.overlay == HOKKA_OVERLAY_PRESSURE) &&
                hokka_win_ui_devtools_rect(g_app.ui, &g_app.ui_state, &dt_rc) &&
                PtInRect(&dt_rc, pt)) {
                float scale = (g_app.dpi_scale > 0.0f) ? g_app.dpi_scale : 1.0f;
                float delta_dip = static_cast<float>(delta) / static_cast<float>(WHEEL_DELTA) * kWheelScrollStep;
                if (GET_KEYSTATE_WPARAM(wParam) & MK_SHIFT) {         // Shift+wheel: sideways
                    if (hokka_devtools_ui_on_hwheel(&g_app.dt_ui, (pt.x - dt_rc.left) / scale,
                                                    (pt.y - dt_rc.top) / scale, -delta_dip)) invalidate_devtools();
                    return 0;
                }
                if (hokka_devtools_ui_on_wheel(&g_app.dt_ui,
                        static_cast<float>(pt.x - dt_rc.left) / scale,
                        static_cast<float>(pt.y - dt_rc.top) / scale, delta_dip)) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE ||
                g_app.ui_state.overlay == HOKKA_OVERLAY_PRESSURE) {
                scroll_page_by(-static_cast<float>(delta) / static_cast<float>(WHEEL_DELTA) * kWheelScrollStep);
            }
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (handle_keydown(wParam)) return 0;
            break;
        case WM_CHAR:
            if (g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
                (GetKeyState(VK_CONTROL) & 0x8000) == 0) {
                const uint8_t *submit_url = nullptr;
                int64_t submit_len = 0;
                if (hokka_page_form_key(0, static_cast<uint32_t>(wParam), &submit_url, &submit_len)) {
                    InvalidateRect(g_app.main_hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            if (g_app.ui && g_app.ui_state.overlay == HOKKA_OVERLAY_COMMAND &&
                text_char_allowed()) {
                HokkaUiAction act = hokka_win_ui_on_char(g_app.ui, &g_app.ui_state,
                                                         static_cast<wchar_t>(wParam));
                execute_ui_action(act);
                return 0;
            }
            if (g_app.ui_state.devtools_open && g_app.dt && g_app.dt_has_focus &&
                g_app.ui_state.overlay == HOKKA_OVERLAY_NONE &&
                (g_app.ui_state.devtools_mode == HOKKA_DT_WIN_SIDE ||
                 g_app.ui_state.devtools_mode == HOKKA_DT_WIN_MAX) &&
                text_char_allowed()) {
                HokkaDevToolsAction dact = hokka_devtools_ui_on_char(
                    &g_app.dt_ui, g_app.dt, static_cast<uint32_t>(wParam));
                if (dact.kind != HOKKA_DT_ACT_NONE) {
                    execute_devtools_action(dact);
                    return 0;
                }
            }
            break;
        case WM_HOKKA_DOC_READY:
            handle_doc_ready(std::unique_ptr<DocReadyMsg>(reinterpret_cast<DocReadyMsg *>(lParam)));
            return 0;
        case WM_HOKKA_CSS_READY:
            handle_css_ready(std::unique_ptr<CssReadyMsg>(reinterpret_cast<CssReadyMsg *>(lParam)));
            return 0;
        case WM_HOKKA_FONT_READY:
            handle_font_ready(std::unique_ptr<FontReadyMsg>(reinterpret_cast<FontReadyMsg *>(lParam)));
            return 0;
        case WM_HOKKA_IMG_READY:
            handle_img_ready(std::unique_ptr<ImgReadyMsg>(reinterpret_cast<ImgReadyMsg *>(lParam)));
            return 0;
        case WM_HOKKA_SCRIPT_READY:
            handle_script_ready(std::unique_ptr<ScriptReadyMsg>(reinterpret_cast<ScriptReadyMsg *>(lParam)));
            return 0;
        case WM_HOKKA_NET_EVENT: {
            std::unique_ptr<NetEventMsg> nm(reinterpret_cast<NetEventMsg *>(lParam));
            if (nm && g_app.dt) {
                HokkaNetEvent ev = {};
                ev.method         = nm->method.c_str();
                ev.url            = nm->url.c_str();
                ev.content_type   = nm->content_type.c_str();
                ev.resp_headers   = nm->resp_headers.c_str();
                ev.error          = nm->error.c_str();
                ev.status_code    = nm->status_code;
                ev.transfer_bytes = nm->transfer_bytes;
                ev.decoded_bytes  = nm->decoded_bytes;
                ev.dns_us         = nm->dns_us;
                ev.connect_us     = nm->connect_us;
                ev.tls_us         = nm->tls_us;
                ev.ttfb_us        = nm->ttfb_us;
                ev.total_us       = nm->total_us;
                ev.blocked        = nm->blocked;
                ev.ok             = nm->ok;
                hokka_devtools_record_net_event(&ev, g_app.dt);
                hokka_devtools_rebuild_issues(g_app.dt);
                invalidate_devtools();
            }
            return 0;
        }
        case WM_DESTROY:
            g_app.closing = true;
            if (g_app.active_cancel) g_app.active_cancel->flag = 1;
            destroy_detached_devtools_window();
            if (g_app.gpu_host) { hokka_gpu_host_destroy(g_app.gpu_host); g_app.gpu_host = nullptr; }
            if (g_app.renderer) { hokka_win_renderer_destroy(g_app.renderer); g_app.renderer = nullptr; }
            if (g_app.ui)       { hokka_win_ui_destroy(g_app.ui); g_app.ui = nullptr; }
            if (g_app.ir_font)  { DeleteObject(g_app.ir_font); g_app.ir_font = nullptr; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---- CLI --smoke-check & --screenshot headless modes ------------------------

// Runs headless HTML + Scene + Semantic IR + V8 DOM mutation validation for CI.
// With --no-js, checks instead that no JS engine was created [M:JS_ABI].
static int run_smoke_check(const std::wstring &html_path_w) {
    std::string url = starts_with_ci(wide_to_utf8(html_path_w), "file://")
        ? wide_to_utf8(html_path_w)
        : local_path_to_file_url(html_path_w);

    HokkaFetchResult doc = hokka_net_fetch(url.c_str(), HOKKA_NET_LOCAL_ONLY, nullptr);
    if (!doc.ok) {
        fprintf(stderr, "smoke-check failed: %s\n", doc.error);
        fflush(stderr);
        hokka_net_free(&doc);
        return 1;
    }

    set_transport_charset(doc.content_type);
    hokka_selection_clear();
    uint32_t scene_n = hokka_load_html(make_slice(doc.data, doc.len), 900.0f);
    uint32_t sem_n = hokka_semantic_count();
    uint32_t nodes = hokka_dom_node_count();
    int64_t tlen = 0;
    const uint8_t *title = hokka_doc_title(&tlen);
    hokka_net_free(&doc);

    if (nodes == 0 || scene_n == 0 || sem_n == 0 || tlen <= 0) {
        fprintf(stderr, "smoke-check failed: nodes=%u scene=%u sem=%u tlen=%lld\n",
                nodes, scene_n, sem_n, static_cast<long long>(tlen));
        fflush(stderr);
        return 1;
    }
    printf("Hokka Win32 smoke-check PASS: title=\"%.*s\" nodes=%u scene=%u semantic=%u content_h=%.1f\n",
           static_cast<int>(tlen), reinterpret_cast<const char *>(title),
           nodes, scene_n, sem_n, static_cast<double>(hokka_content_height()));

    if (g_app.no_js) {
        if (hokka_js_ready()) {
            fprintf(stderr, "Hokka Win32 --no-js smoke-check FAILED: JS engine initialised\n");
            fflush(stderr);
            return 1;
        }
        printf("Hokka Win32 --no-js smoke-check PASS: js_engine=%s working_set_kib=%llu\n",
               hokka_js_engine_name(),
               static_cast<unsigned long long>(query_process_working_set() / 1024));
        fflush(stdout);
        return 0;
    }

    const char *js_doc = "<!doctype html><html><body><p id='t'>Before</p>"
                         "<script>document.getElementById('t').textContent='V8InHokkaApp';</script></body></html>";
    hokka_selection_clear();
    hokka_load_html(make_slice(reinterpret_cast<const uint8_t *>(js_doc), strlen(js_doc)), 800.0f);
    hokka_js_set_fetch_callback(win_v8_fetch, win_v8_fetch_free);
    char jerr[256] = {};
    if (hokka_js_run_document_scripts(800.0f, 500, jerr, sizeof(jerr)) != 0) {
        fprintf(stderr, "Hokka Win32 V8 smoke-check FAILED: %s\n", jerr);
        fflush(stderr);
        return 1;
    }
    int64_t slen = 0;
    const uint8_t *sjson = hokka_semantic_json(&slen);
    if (!sjson || slen <= 0) {
        fprintf(stderr, "Hokka Win32 V8 DOM mutation missing from Semantic IR\n");
        fflush(stderr);
        return 1;
    }
    std::string sem_str(reinterpret_cast<const char *>(sjson), static_cast<size_t>(slen));
    if (sem_str.find("V8InHokkaApp") == std::string::npos) {
        fprintf(stderr, "Hokka Win32 V8 DOM mutation missing from Semantic IR\n");
        fflush(stderr);
        return 1;
    }

    printf("Hokka Win32 integrated V8 DOM smoke-check PASS: js_engine=%s working_set_kib=%llu\n",
           hokka_js_engine_name(),
           static_cast<unsigned long long>(query_process_working_set() / 1024));
    fflush(stdout);
    return 0;
}

// Synchronously loads a page and its subresources for offscreen --screenshot capture.
static bool load_page_sync_for_screenshot(const std::string &url, float vw_dip) {
    HokkaFetchResult doc = hokka_net_fetch(url.c_str(), HOKKA_NET_PUBLIC, nullptr);
    if (!doc.ok) {
        fprintf(stderr, "screenshot fetch failed (%s): %s\n", url.c_str(), doc.error);
        fflush(stderr);
        hokka_net_free(&doc);
        return false;
    }

    std::string final_url = (doc.final_url && doc.final_url[0]) ? doc.final_url : url;
    if (!starts_with_ci(final_url, "http://") && !starts_with_ci(final_url, "https://") &&
        !starts_with_ci(final_url, "file://")) {
        final_url = path_to_file_url(final_url);
    }

    set_transport_charset(doc.content_type);
    hokka_selection_clear();
    hokka_load_html(make_slice(doc.data, doc.len), vw_dip);
    if (g_app.dt) {
        hokka_devtools_set_document_source(
            g_app.dt, nullptr, final_url.c_str(),
            reinterpret_cast<const char *>(doc.data), doc.len);
    }
    hokka_net_free(&doc);

    // Fetch external CSS synchronously.
    uint32_t css_n = hokka_ext_css_count();
    for (uint32_t i = 0; i < css_n; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        std::string u = resolve_url(std::string(reinterpret_cast<const char *>(href), static_cast<size_t>(hlen)), final_url);
        if (!subresource_allowed(final_url, u)) continue;
        HokkaFetchResult css = hokka_net_fetch(u.c_str(), HOKKA_NET_PUBLIC, nullptr);
        if (css.ok && css.len > 0 && css.data) {
            hokka_css_add(make_slice(css.data, css.len));
            note_devtools_resource(final_url, true, u, css.data, css.len);
        }
        hokka_net_free(&css);
    }

    // Register @font-face declarations.
    uint32_t f_n = hokka_font_face_count();
    for (uint32_t i = 0; i < f_n; i++) {
        int64_t flen = 0, slen = 0;
        const uint8_t *fam = hokka_font_face_family(i, &flen);
        const uint8_t *src = hokka_font_face_src(i, &slen);
        if (!fam || flen <= 0 || !src || slen <= 0) continue;
        std::string fam_s(reinterpret_cast<const char *>(fam), static_cast<size_t>(flen));
        std::string u = resolve_url(std::string(reinterpret_cast<const char *>(src), static_cast<size_t>(slen)), final_url);
        if (!subresource_allowed(final_url, u)) continue;
        HokkaFetchResult fr = hokka_net_fetch(u.c_str(), HOKKA_NET_PUBLIC, nullptr);
        if (fr.ok && fr.len > 0 && fr.data) hokka_register_font_data(fr.data, fr.len, fam_s.c_str());
        hokka_net_free(&fr);
    }

    // Decode <img> resources synchronously.
    uint32_t img_n = hokka_image_count();
    for (uint32_t i = 0; i < img_n; i++) {
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) continue;
        std::string u = resolve_url(std::string(reinterpret_cast<const char *>(isrc), static_cast<size_t>(ilen)), final_url);
        if (!subresource_allowed(final_url, u)) continue;
        HokkaFetchResult im = hokka_net_fetch(u.c_str(), HOKKA_NET_PUBLIC, nullptr);
        if (im.ok && im.len > 0 && im.data) {
            uint32_t dw = 0, dh = 0;
            uint8_t *rgba = hokka_image_decode_rgba(im.data, im.len, &dw, &dh);
            if (rgba) {
                uint32_t iid = hokka_image_adopt(rgba, dw, dh);
                if (iid > 0) hokka_image_set_meta(i, iid, dw, dh, 0);
            }
        }
        hokka_net_free(&im);
    }

    hokka_selection_clear();
    run_recompute_and_layout(vw_dip);

    if (g_app.js_enabled && hokka_script_count() > 0) {
        uint32_t sc_n = hokka_script_count();
        for (uint32_t i = 0; i < sc_n; i++) {
            int64_t slen = 0;
            const uint8_t *ssrc = hokka_script_src(i, &slen);
            if (!ssrc || slen <= 0) continue;
            std::string u = resolve_url(std::string(reinterpret_cast<const char *>(ssrc), static_cast<size_t>(slen)), final_url);
            if (!subresource_allowed(final_url, u)) continue;
            HokkaFetchResult js = hokka_net_fetch(u.c_str(), HOKKA_NET_PUBLIC, nullptr);
            if (js.ok && js.len > 0 && js.data) {
                hokka_script_set_code(i, make_slice(js.data, js.len));
                note_devtools_resource(final_url, false, u, js.data, js.len);
            }
            hokka_net_free(&js);
        }
        hokka_js_set_document_url(final_url.c_str(), final_url.size());
        char err[256] = {};
        (void)hokka_js_run_document_scripts(vw_dip, 500, err, sizeof(err));
    }

    if (ShellTab *t = active_tab_ptr()) {
        t->loaded_once = true;
        t->history.push_back(final_url);
        t->history_index = 0;
    }
    return true;
}

// Tells the user why no presentation tier opened instead of showing a blank
// page [M:HOKKA_BACKEND]. Silent when a tier opened.
static void report_backend_failure(const HokkaWinRenderer *r) {
    HokkaBackendProbe p = {};
    hokka_win_renderer_probe(r, &p);
    if (p.tier != HOKKA_TIER_NONE) return;
    std::wstring msg = L"Hokka sayfayı gösteremiyor: kullanılabilir bir çizim katmanı yok.\n\n";
    msg += utf8_to_wide(p.reason);
    MessageBoxW(nullptr, msg.c_str(), L"Hokka", MB_OK | MB_ICONERROR);
}

// --probe-backend <out.txt>: opens a hidden window, runs the startup probe
// once and writes "tier=<name> probe_ms=<ms> reason=<text>". Exit 0 when a
// tier opened, 2 when none did. Used to measure the probe cost (#143).
static int run_probe_backend(HINSTANCE hinst, const std::wstring &out_path) {
    HWND hwnd = CreateWindowExW(0, kCanvasWindowClass, nullptr, WS_POPUP,
                                0, 0, 640, 480, nullptr, nullptr, hinst, nullptr);
    if (!hwnd) return 1;
    HokkaWinRenderer *r = hokka_win_renderer_create(hwnd, 640, 480, 1.0f, g_app.backend_want);
    HokkaBackendProbe p = {};
    hokka_win_renderer_probe(r, &p);
    hokka_win_renderer_destroy(r);
    DestroyWindow(hwnd);

    FILE *f = _wfopen(out_path.c_str(), L"w");
    if (!f) return 1;
    fprintf(f, "tier=%s probe_ms=%.3f reason=%s detail=%s\n",
            hokka_backend_tier_name(p.tier), p.probe_ms, p.reason, p.detail);
    fclose(f);
    return p.tier == HOKKA_TIER_NONE ? 2 : 0;
}

// Writes a top-down 32-bit BGRA buffer as a bottom-up 24-bit BMP.
static bool write_bmp24(const std::wstring &path, const uint8_t *px, uint32_t w, uint32_t h,
                        uint32_t stride) {
    FILE *f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    uint32_t row = (w * 3u + 3u) & ~3u;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + row * h;
    ih.biSize = sizeof(ih);
    ih.biWidth = (LONG)w;
    ih.biHeight = (LONG)h;
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    fwrite(&fh, sizeof(fh), 1, f);
    fwrite(&ih, sizeof(ih), 1, f);
    std::vector<uint8_t> line(row, 0);
    for (uint32_t y = h; y-- > 0;) {
        const uint8_t *src = px + (size_t)y * stride;
        for (uint32_t x = 0; x < w; x++) memcpy(&line[x * 3u], src + x * 4u, 3);
        fwrite(line.data(), 1, row, f);
    }
    fclose(f);
    return true;
}

// Working set, peak working set and private bytes of this process, in KiB.
static void tier_bench_memory(uint64_t *ws, uint64_t *peak, uint64_t *priv) {
    PROCESS_MEMORY_COUNTERS_EX pmc = {};
    pmc.cb = sizeof(pmc);
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pmc, sizeof(pmc));
    *ws = pmc.WorkingSetSize / 1024;
    *peak = pmc.PeakWorkingSetSize / 1024;
    *priv = pmc.PrivateUsage / 1024;
}

// Nearest-rank percentile `q` (0..1) of `v` (sorted in place).
static double tier_bench_pct(std::vector<double> &v, double q) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    size_t i = (size_t)std::ceil(q * (double)v.size());
    return v[i ? i - 1 : 0];
}

// --tier-bench <prefix>: the #144 judge and E21 workload [M:TIER3].
//
// WHAT    Loads --url at 1024x768, presents it on the --backend tier in a
//         visible topmost window and screen-captures what reached the glass
//         (<prefix>.capture.bmp) next to the CPU frame that was handed to the
//         tier (<prefix>.frame.bmp). Then scrolls the page through 300
//         frames and writes tier, frame times, idle/peak RSS to <prefix>.txt.
// Returns 0 when a tier presented, 2 when none opened, 1 on other failure.
// See     judges/tier_pixel_judge.py, docs/research/backend-tiers/E21.md
static int run_tier_bench(HINSTANCE hinst, const std::wstring &prefix) {
    const uint32_t cw = 1024, ch = 768;

    // 1. Page: the same synchronous load path as --screenshot.
    g_app.headless_mode = true;
    HWND ui_hwnd = CreateWindowExW(0, kMainWindowClass, L"Hokka", WS_POPUP, 0, 0,
                                   (int)cw, (int)ch, nullptr, nullptr, hinst, nullptr);
    if (!ui_hwnd) return 1;
    g_app.ui = hokka_win_ui_create(ui_hwnd, cw, ch, 1.0f);
    if (!g_app.ui) { DestroyWindow(ui_hwnd); return 1; }
    g_app.dpi_scale = 1.0f;
    std::string url = g_app.initial_url.empty() ? bundled_welcome_url()
                                                : normalize_user_url(g_app.initial_url);
    g_app.active_tab = create_tab(url, false);
    if (!load_page_sync_for_screenshot(url, (float)cw)) return 1;

    // 2. A bare window: no background brush, so nothing but the tier paints it.
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = hinst;
    wc.lpszClassName = L"HokkaTierBench";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"Hokka tier bench",
                                WS_POPUP | WS_VISIBLE, 0, 0, (int)cw, (int)ch,
                                nullptr, nullptr, hinst, nullptr);
    if (!hwnd) return 1;
    SetForegroundWindow(hwnd);
    auto pump = [](DWORD ms) {
        DWORD end = GetTickCount() + ms;
        do {
            MSG m;
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
            DwmFlush();
        } while (GetTickCount() < end);
    };
    pump(200);

    HokkaWinRenderer *r = hokka_win_renderer_create(hwnd, cw, ch, 1.0f, g_app.backend_want);
    HokkaBackendProbe p = {};
    hokka_win_renderer_probe(r, &p);
    if (!r || p.tier == HOKKA_TIER_NONE) { hokka_win_renderer_destroy(r); DestroyWindow(hwnd); return 2; }

    // Process start → backend open, the startup cost the prewarm overlaps (E20).
    FILETIME created, unused1, unused2, unused3, now_ft;
    GetProcessTimes(GetCurrentProcess(), &created, &unused1, &unused2, &unused3);
    GetSystemTimePreciseAsFileTime(&now_ft);
    ULARGE_INTEGER c0, c1;
    c0.LowPart = created.dwLowDateTime; c0.HighPart = created.dwHighDateTime;
    c1.LowPart = now_ft.dwLowDateTime;  c1.HighPart = now_ft.dwHighDateTime;
    double since_start_ms = (double)(c1.QuadPart - c0.QuadPart) / 10000.0;

    // 3. First frame, then capture the screen under the window once DWM shows it.
    hokka_win_renderer_draw(r, 0.0f);
    pump(400);
    std::vector<uint8_t> frame((size_t)cw * ch * 4u), shot((size_t)cw * ch * 4u);
    hokka_win_renderer_copy_frame(r, frame.data(), cw * 4u);
    POINT org = { 0, 0 };
    ClientToScreen(hwnd, &org);
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = (LONG)cw;
    bi.bmiHeader.biHeight = -(LONG)ch;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HBITMAP dib = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(mem, dib);
    BitBlt(mem, 0, 0, (int)cw, (int)ch, screen, org.x, org.y, SRCCOPY);
    GdiFlush();
    if (bits) memcpy(shot.data(), bits, shot.size());
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
    write_bmp24(prefix + L".capture.bmp", shot.data(), cw, ch, cw * 4u);
    write_bmp24(prefix + L".frame.bmp", frame.data(), cw, ch, cw * 4u);

    // 4. Idle RSS with the page on screen, then the scroll workload (E21).
    uint64_t idle_ws = 0, idle_peak = 0, idle_priv = 0;
    tier_bench_memory(&idle_ws, &idle_peak, &idle_priv);
    float max_scroll = (std::max)(0.0f, hokka_content_height() - (float)ch);
    std::vector<double> total, raster, present;
    const int kFrames = 300;
    for (int i = 0; i < kFrames; i++) {
        float y = max_scroll > 0.0f ? std::fmod(16.0f * (float)i, max_scroll) : 0.0f;
        HokkaFramePlanStats st = {};
        float r_ms = 0, u_ms = 0, g_ms = 0, t_ms = 0;
        hokka_win_renderer_draw_ex(r, y, &st, &r_ms, &u_ms, &g_ms, &t_ms);
        total.push_back(t_ms);
        raster.push_back(r_ms);
        present.push_back(u_ms);
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
    }
    uint64_t ws = 0, peak = 0, priv = 0;
    tier_bench_memory(&ws, &peak, &priv);

    FILE *f = _wfopen((prefix + L".txt").c_str(), L"w");
    if (f) {
        fprintf(f, "tier=%s\nreason=%s\ndetail=%s\npage=%s\nsize=%ux%u\nframes=%d presented=%llu\n",
                hokka_backend_tier_name(p.tier), p.reason, p.detail,
                url.substr(url.find_last_of('/') + 1).c_str(), cw, ch, kFrames,
                (unsigned long long)hokka_win_renderer_frame_count(r));
        fprintf(f, "content_h=%.1f max_scroll=%.1f\n", (double)hokka_content_height(), (double)max_scroll);
        fprintf(f, "probe_ms=%.3f backend_ready_since_start_ms=%.1f\n", p.probe_ms, since_start_ms);
        double f50 = tier_bench_pct(total, 0.5), f95 = tier_bench_pct(total, 0.95);
        double fmax = total.empty() ? 0.0 : total.back();   // sorted by tier_bench_pct
        fprintf(f, "frame_ms p50=%.3f p95=%.3f max=%.3f\n", f50, f95, fmax);
        fprintf(f, "raster_ms p50=%.3f p95=%.3f\n", tier_bench_pct(raster, 0.5), tier_bench_pct(raster, 0.95));
        fprintf(f, "present_ms p50=%.3f p95=%.3f\n", tier_bench_pct(present, 0.5), tier_bench_pct(present, 0.95));
        fprintf(f, "idle_ws_kib=%llu idle_private_kib=%llu\n", (unsigned long long)idle_ws,
                (unsigned long long)idle_priv);
        fprintf(f, "peak_ws_kib=%llu end_ws_kib=%llu end_private_kib=%llu\n", (unsigned long long)peak,
                (unsigned long long)ws, (unsigned long long)priv);
        fclose(f);
    }
    hokka_win_renderer_destroy(r);
    DestroyWindow(hwnd);
    hokka_win_ui_destroy(g_app.ui);
    g_app.ui = nullptr;
    DestroyWindow(ui_hwnd);
    return 0;
}

// Captures a full composite PNG (chrome + page card) without showing a window.
static int run_screenshot(const std::wstring &out_png_w, const std::string &target_url) {
    const uint32_t win_w = 1280, win_h = 800;
    const float dpi = 1.0f;

    g_app.headless_mode = true;
    HWND offscreen_hwnd = CreateWindowExW(
        0, kMainWindowClass, L"Hokka", WS_POPUP,
        0, 0, static_cast<int>(win_w), static_cast<int>(win_h),
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!offscreen_hwnd) return 1;

    g_app.ui = hokka_win_ui_create(offscreen_hwnd, win_w, win_h, dpi);
    if (!g_app.ui) { DestroyWindow(offscreen_hwnd); return 1; }

    g_app.dpi_scale = dpi;
    g_app.ui_state.sidebar_visible = true;
    g_app.ui_state.budget_bytes = kDefaultBudgetBytes;
    if (g_app.ui_state.overlay == HOKKA_OVERLAY_CONTEXT &&
        g_app.ui_state.context_x == 0 && g_app.ui_state.context_y == 0) {
        g_app.ui_state.context_x = 480;
        g_app.ui_state.context_y = 260;
        HokkaPageContext demo = {};
        demo.has_link = 1;                        // the design frame shows the link menu
        g_app.ui_state.ctx_count = hokka_page_menu_build(&demo, g_app.ui_state.ctx_items, HOKKA_PAGE_MENU_MAX);
    }
    bool dark = resolve_dark_mode(g_app.ui_state.theme);
    hokka_set_preferred_dark(dark ? 1 : 0);

    std::string url = target_url.empty() ? bundled_welcome_url() : normalize_user_url(target_url);
    g_app.active_tab = create_tab(url, false);

    RECT crc = {};
    hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &crc);
    uint32_t cw = static_cast<uint32_t>((std::max)(1L, crc.right - crc.left));
    uint32_t ch = static_cast<uint32_t>((std::max)(1L, crc.bottom - crc.top));
    if (!load_page_sync_for_screenshot(url, static_cast<float>(cw))) {
        hokka_win_ui_destroy(g_app.ui);
        g_app.ui = nullptr;
        DestroyWindow(offscreen_hwnd);
        return 1;
    }
    refresh_chrome_ui();
    uint32_t page_bg = hokka_canvas_bg_color();
    g_app.ui_state.page_bg_argb = (page_bg >> 24) ? page_bg : 0xFFFFFFFFu;

    HokkaWinRenderer *hr = hokka_win_renderer_create(nullptr, cw, ch, dpi, HOKKA_TIER_AUTO);
    if (!hr) {
        hokka_win_ui_destroy(g_app.ui);
        g_app.ui = nullptr;
        DestroyWindow(offscreen_hwnd);
        return 1;
    }
    // The chrome document is the whole frame, page inside it (#148).
    hokka_win_renderer_destroy(hr);
    int rc = save_shell_png(win_w, win_h, dpi, out_png_w.c_str());
    hokka_win_ui_destroy(g_app.ui);
    g_app.ui = nullptr;
    DestroyWindow(offscreen_hwnd);
    return (rc == 0) ? 0 : 1;
}

// Captures a full composite PNG (chrome + page card + live DevTools) via WIC.
static int run_capture_devtools(const std::wstring &out_png_w, const std::string &target_url) {
    const uint32_t win_w = g_app.capture_w;
    const uint32_t win_h = g_app.capture_h;
    const float dpi = 1.0f;

    g_app.headless_mode = true;
    HWND offscreen_hwnd = CreateWindowExW(
        0, kMainWindowClass, L"Hokka", WS_POPUP,
        0, 0, static_cast<int>(win_w), static_cast<int>(win_h),
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!offscreen_hwnd) return 1;

    g_app.ui = hokka_win_ui_create(offscreen_hwnd, win_w, win_h, dpi);
    if (!g_app.ui) { DestroyWindow(offscreen_hwnd); return 1; }

    g_app.dpi_scale = dpi;
    g_app.ui_state.js_enabled = g_app.js_enabled;
    g_app.ui_state.sidebar_visible = true;
    g_app.ui_state.budget_bytes = kDefaultBudgetBytes;
    g_app.ui_state.devtools_open = true;
    g_app.ui_state.devtools_mode = static_cast<int>(g_app.dt_ui.window_mode);
    hokka_win_ui_set_devtools(g_app.ui, g_app.dt, &g_app.dt_ui);

    bool dark = resolve_dark_mode(g_app.ui_state.theme);
    hokka_set_preferred_dark(dark ? 1 : 0);
    if (g_app.dt) {
        if (g_app.ui_state.theme == 1) g_app.dt->ortam.color_scheme = HOKKA_DT_SCHEME_DARK;
        else if (g_app.ui_state.theme == 0) g_app.dt->ortam.color_scheme = HOKKA_DT_SCHEME_LIGHT;
        else g_app.dt->ortam.color_scheme = HOKKA_DT_SCHEME_SYSTEM;
        hokka_devtools_recompute_ortam_overrides(g_app.dt);
    }

    std::string url = target_url.empty() ? bundled_welcome_url() : normalize_user_url(target_url);
    if (g_app.dt) {
        hokka_devtools_reset_document(g_app.dt, url.c_str(), 1);
        hokka_net_set_observer(hokka_devtools_record_net_event, g_app.dt);
    }
    g_app.active_tab = create_tab(url, false);

    RECT crc = {};
    hokka_win_ui_canvas_rect(g_app.ui, &g_app.ui_state, &crc);
    uint32_t cw = static_cast<uint32_t>((std::max)(1L, crc.right - crc.left));
    uint32_t ch = static_cast<uint32_t>((std::max)(1L, crc.bottom - crc.top));
    g_app.nav_start_us = hokka_monotonic_us();
    if (!load_page_sync_for_screenshot(url, static_cast<float>(cw))) {
        hokka_win_ui_destroy(g_app.ui);
        g_app.ui = nullptr;
        DestroyWindow(offscreen_hwnd);
        return 1;
    }
    refresh_chrome_ui();
    uint32_t page_bg = hokka_canvas_bg_color();
    g_app.ui_state.page_bg_argb = (page_bg >> 24) ? page_bg : 0xFFFFFFFFu;

    HokkaWinRenderer *hr = hokka_win_renderer_create(nullptr, cw, ch, dpi, HOKKA_TIER_AUTO);
    if (!hr) {
        hokka_win_ui_destroy(g_app.ui);
        g_app.ui = nullptr;
        DestroyWindow(offscreen_hwnd);
        return 1;
    }

    wchar_t temp_dir[MAX_PATH] = {};
    wchar_t temp_png[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, temp_dir);
    swprintf(temp_png, MAX_PATH, L"%shokka_dt_page_%lu.png", temp_dir, GetCurrentProcessId());

    HokkaFramePlanStats pstats = {};
    float raster_ms = 0.0f;
    int rc = hokka_win_renderer_save_png_ex(hr, 0.0f, temp_png, &pstats, &raster_ms);
    if (rc == 0 && g_app.dt) {
        float first_lcp = static_cast<float>((hokka_monotonic_us() - g_app.nav_start_us) / 1000.0);
        int sample_count = (g_app.dt_ui.panel == HOKKA_DT_PANEL_ZAMAN) ? 12 : 3;
        for (int i = 0; i < sample_count; i++) {
            HokkaFramePlanStats cur_stats = pstats;
            float cur_ms = raster_ms;
            if (i > 0) {
                float sy = static_cast<float>((i % 4) * 48);
                hokka_win_renderer_save_png_ex(hr, sy, temp_png, &cur_stats, &cur_ms);
            }
            HokkaDtFrameSample s = make_dt_frame_sample(
                cur_stats, cur_ms, 0.0f, 0.0f, 0.0f, i == 0);
            hokka_devtools_record_frame(g_app.dt, &s);
        }
        hokka_devtools_set_web_vitals(g_app.dt, first_lcp, 0.0f, 0.0f);
        if (g_app.dt_ui.panel == HOKKA_DT_PANEL_ZAMAN && g_app.dt->frame_count > 0) {
            g_app.dt->selected_frame_pos = 0;
        }
        // Restore scroll_y = 0 page PNG for compositing.
        hokka_win_renderer_save_png_ex(hr, 0.0f, temp_png, nullptr, nullptr);
        g_app.last_layout_ms = 0.0f;
        refresh_devtools_data(url);
        g_app.dt->ortam.viewport_w = cw;
        g_app.dt->ortam.viewport_h = ch;
    }

    if (rc == 0) {
        if (g_app.dt_ui.window_mode == HOKKA_DT_WIN_WINDOW) {
            ID2D1Factory *d2d = nullptr;
            HokkaDevToolsWin *painter = nullptr;
            hokka_win_ui_get_devtools_ctx(g_app.ui, &d2d, nullptr, &painter);
            IWICImagingFactory *wic = nullptr;
            HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            HRESULT wic_hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                              CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
            if (SUCCEEDED(wic_hr) && wic && d2d && painter) {
                uint32_t dt_w = g_app.capture_size_set ? win_w : 1160;
                uint32_t dt_h = g_app.capture_size_set ? win_h : 720;
                rc = hokka_devtools_win_save_png(painter, &g_app.dt_ui, g_app.dt, wic,
                                                 d2d, dt_w, dt_h, dpi, dark ? 1 : 0,
                                                 out_png_w.c_str());
            } else {
                rc = 1;
            }
            if (wic) wic->Release();
            if (SUCCEEDED(co_hr)) CoUninitialize();
        } else {
            rc = save_shell_png(win_w, win_h, dpi, out_png_w.c_str());
        }
    }
    DeleteFileW(temp_png);

    hokka_win_renderer_destroy(hr);
    hokka_win_ui_destroy(g_app.ui);
    g_app.ui = nullptr;
    DestroyWindow(offscreen_hwnd);
    return (rc == 0) ? 0 : 1;
}

// ---- Entry point & class registration ---------------------------------------

// Parses --devtools-mode value into HokkaDevToolsWindowMode.
static HokkaDevToolsWindowMode parse_devtools_mode(const std::string &s) {
    if (s == "window" || s == "pencere" || s == "pen") return HOKKA_DT_WIN_WINDOW;
    if (s == "max" || s == "tam" || s == "full") return HOKKA_DT_WIN_MAX;
    return HOKKA_DT_WIN_SIDE;
}

// Parses --devtools-panel value into HokkaDevToolsPanel.
static HokkaDevToolsPanel parse_devtools_panel(const std::string &s) {
    if (s == "sayfa")   return HOKKA_DT_PANEL_SAYFA;
    if (s == "konsol")  return HOKKA_DT_PANEL_KONSOL;
    if (s == "kod")     return HOKKA_DT_PANEL_KOD;
    if (s == "ag" || s == "a\xc4\x9f") return HOKKA_DT_PANEL_AG;
    if (s == "zaman")   return HOKKA_DT_PANEL_ZAMAN;
    if (s == "bellek")  return HOKKA_DT_PANEL_BELLEK;
    if (s == "sahne")   return HOKKA_DT_PANEL_SAHNE;
    if (s == "denetim") return HOKKA_DT_PANEL_DENETIM;
    if (s == "depo")    return HOKKA_DT_PANEL_DEPO;
    return HOKKA_DT_PANEL_SAYFA;
}

// Parses --overlay value into HokkaOverlayKind.
static HokkaOverlayKind parse_overlay_arg(const std::string &s) {
    if (s == "command")  return HOKKA_OVERLAY_COMMAND;
    if (s == "memory")   return HOKKA_OVERLAY_MEMORY;
    if (s == "context")  return HOKKA_OVERLAY_CONTEXT;
    if (s == "pressure") return HOKKA_OVERLAY_PRESSURE;
    if (s == "settings") return HOKKA_OVERLAY_SETTINGS;
    return HOKKA_OVERLAY_NONE;
}

// Registers the main, canvas, Semantic IR, and detached DevTools window classes.
static bool register_window_classes(HINSTANCE hinst) {
    WNDCLASSEXW main_wc = {};
    main_wc.cbSize = sizeof(main_wc);
    main_wc.lpfnWndProc = MainWndProc;
    main_wc.hInstance = hinst;
    main_wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    main_wc.lpszClassName = kMainWindowClass;
    if (!RegisterClassExW(&main_wc)) return false;

    WNDCLASSEXW canvas_wc = {};
    canvas_wc.cbSize = sizeof(canvas_wc);
    canvas_wc.lpfnWndProc = CanvasWndProc;
    canvas_wc.hInstance = hinst;
    canvas_wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    canvas_wc.lpszClassName = kCanvasWindowClass;
    if (!RegisterClassExW(&canvas_wc)) return false;

    WNDCLASSEXW ir_wc = {};
    ir_wc.cbSize = sizeof(ir_wc);
    ir_wc.lpfnWndProc = SemIrWndProc;
    ir_wc.hInstance = hinst;
    ir_wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    ir_wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    ir_wc.lpszClassName = kSemIrWindowClass;
    if (!RegisterClassExW(&ir_wc)) return false;

    WNDCLASSEXW dt_wc = {};
    dt_wc.cbSize = sizeof(dt_wc);
    dt_wc.lpfnWndProc = DevToolsWndProc;
    dt_wc.hInstance = hinst;
    dt_wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    dt_wc.lpszClassName = kDevToolsWindowClass;
    return RegisterClassExW(&dt_wc) != 0;
}

// Win32 GUI entry point: initializes Goose, V8, CLI modes, or interactive window.
// Times `cycles` open/close pairs of the memory panel in the live window and
// returns {open ms, close ms, working-set bytes open minus closed}.
struct PanelBench { double open_ms, close_ms; int64_t open_ws_delta; };
static PanelBench bench_panel(int cycles) {
    LARGE_INTEGER f, t0, t1, t2;
    QueryPerformanceFrequency(&f);
    auto ms = [&](LARGE_INTEGER a, LARGE_INTEGER b) {
        return static_cast<double>(b.QuadPart - a.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
    };
    // The chrome command path: refresh, rebuild the chrome document, render now.
    auto toggle = [&](bool) {
        run_chrome_command(HOKKA_CHROME_CMD_MEMORY, -1);
        render_page();
    };
    PanelBench b = {};
    toggle(true); toggle(false);            // warm caches and lazily built objects
    for (int i = 0; i < cycles; i++) {
        QueryPerformanceCounter(&t0);
        toggle(true);
        QueryPerformanceCounter(&t1);
        toggle(false);
        QueryPerformanceCounter(&t2);
        b.open_ms += ms(t0, t1);
        b.close_ms += ms(t1, t2);
    }
    b.open_ms /= cycles;
    b.close_ms /= cycles;
    uint64_t closed_ws = query_process_working_set();
    toggle(true);
    b.open_ws_delta = static_cast<int64_t>(query_process_working_set()) - static_cast<int64_t>(closed_ws);
    toggle(false);
    return b;
}

// --bench-panel: measures native vs Hokka UI memory panel (E23, #198), writes
// the report and closes the app. Runs from a timer once the page has loaded.
static void CALLBACK run_panel_bench(HWND, UINT, UINT_PTR id, DWORD) {
    KillTimer(nullptr, id);
    const int cycles = 50;
    uint64_t ws_start = query_process_working_set();
    PanelBench hok = bench_panel(cycles);
    uint64_t ws_end = query_process_working_set();
    FILE *out = _wfopen(g_app.bench_panel_path.c_str(), L"w");
    if (out) {
        // The native panel was removed with the native chrome (#148); the
        // native row of the #198 evidence stays in its manifest.
        fprintf(out, "E23 memory panel, Windows, %d open/close cycles, live window\n", cycles);
        fprintf(out, "hokka-ui open %.3f ms  close %.3f ms  ws(open-closed) %lld KiB\n",
                hok.open_ms, hok.close_ms, static_cast<long long>(hok.open_ws_delta / 1024));
        fprintf(out, "working set growth: hokka-ui run %+lld KiB\n",
                static_cast<long long>((static_cast<int64_t>(ws_end) - static_cast<int64_t>(ws_start)) / 1024));
        fclose(out);
    }
    PostMessageW(g_app.main_hwnd, WM_CLOSE, 0, 0);
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    init_stdio_handles();

    int wargc = 0;
    LPWSTR *wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    std::vector<std::string> utf8_args;
    std::vector<char *> argv_ptrs;
    if (wargv) {
        utf8_args.reserve(static_cast<size_t>(wargc));
        argv_ptrs.reserve(static_cast<size_t>(wargc));
        for (int i = 0; i < wargc; i++) {
            utf8_args.push_back(wide_to_utf8(wargv[i], wcslen(wargv[i])));
            argv_ptrs.push_back(&utf8_args.back()[0]);
        }
        LocalFree(wargv);
    }
    if (argv_ptrs.empty()) {
        utf8_args.push_back("hokka");
        argv_ptrs.push_back(&utf8_args.back()[0]);
    }

    // Dedicated killable GPU helper process: skips Goose, V8, WinHTTP, and DevTools.
    if (argv_ptrs.size() >= 2 && std::strcmp(argv_ptrs[1], "--gpu-process") == 0) {
        int rc = hokka_gpu_host_run_helper_process(static_cast<int>(argv_ptrs.size()), argv_ptrs.data());
        if (wargv) LocalFree(wargv);
        return rc;
    }

    // Tier 1's runtime + first instance build on a worker while Goose, V8
    // and the first page start (E20). Only in modes that open a windowed
    // backend; --no-prewarm keeps the old serial order for measurement.
    {
        bool windowed = true, prewarm = true;
        HokkaBackendTier want = g_app.backend_want;
        for (size_t i = 1; i < utf8_args.size(); i++) {
            const std::string &a = utf8_args[i];
            if (a == "--smoke-check" || a == "--screenshot" || a == "--capture-devtools" ||
                a == "--probe-backend") windowed = false;
            if (a == "--no-prewarm") prewarm = false;
            if (a == "--backend" && i + 1 < utf8_args.size()) want = hokka_backend_parse_tier(utf8_args[i + 1].c_str());
        }
        if (windowed && prewarm) hokka_backend_prewarm(want);
    }

    goose_init(static_cast<int>(argv_ptrs.size()), argv_ptrs.data());
    // UI language (#238): persisted choice, then system tag, then English.
    if (!hokka_l10n_settings_load(NULL)) hokka_l10n_init_from_system();

    g_app.ui_thread_id = GetCurrentThreadId();
    g_app.dt = hokka_devtools_create();
    hokka_devtools_ui_init(&g_app.dt_ui);
    g_app.dt_ui.native_picker = 1;
    if (g_app.dt) hokka_net_set_observer(win_net_observer, g_app.dt);

    // JavaScript is OFF by default; HOKKA_JS=1 or Ctrl+Shift+J enables it.
    wchar_t js_env[8] = {};
    if (GetEnvironmentVariableW(L"HOKKA_JS", js_env, 8) > 0 && js_env[0] == L'1') {
        g_app.js_enabled = true;
    }

    g_app.ui_state.theme = -1;
    g_app.ui_state.sidebar_visible = true;
    g_app.ui_state.js_enabled = g_app.js_enabled;
    g_app.ui_state.budget_bytes = kDefaultBudgetBytes;
    g_app.ui_state.devtools_mode = HOKKA_DT_WIN_SIDE;

    std::wstring smoke_path;
    std::wstring screenshot_path;
    std::wstring capture_devtools_path;
    std::wstring probe_backend_path;
    std::wstring tier_bench_prefix;
    for (size_t i = 1; i < utf8_args.size(); i++) {
        const std::string &a = utf8_args[i];
        if (a == "--smoke-check" && i + 1 < utf8_args.size()) {
            smoke_path = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--screenshot" && i + 1 < utf8_args.size()) {
            screenshot_path = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--capture-devtools" && i + 1 < utf8_args.size()) {
            capture_devtools_path = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--devtools") {
            g_app.ui_state.devtools_open = true;
        } else if (a == "--devtools-panel" && i + 1 < utf8_args.size()) {
            g_app.dt_ui.panel = parse_devtools_panel(utf8_args[++i]);
        } else if (a == "--devtools-mode" && i + 1 < utf8_args.size()) {
            HokkaDevToolsWindowMode m = parse_devtools_mode(utf8_args[++i]);
            g_app.dt_ui.window_mode = m;
            g_app.ui_state.devtools_mode = static_cast<int>(m);
            g_app.ui_state.devtools_open = true;
        } else if (a == "--devtools-dock") {
            g_app.dt_ui.dock_open = 1;
        } else if (a == "--devtools-ortam") {
            g_app.dt_ui.ortam_open = 1;
        } else if (a == "--devtools-text") {
            g_app.dt_ui.text_mode = 1;
        } else if (a == "--devtools-dark") {
            g_app.ui_state.theme = 1;
        } else if (a == "--js") {
            g_app.js_enabled = true;
            g_app.ui_state.js_enabled = true;
        } else if (a == "--no-js") {
            g_app.no_js = true;
        } else if (a == "--width" && i + 1 < utf8_args.size()) {
            int v = atoi(utf8_args[++i].c_str());
            if (v >= 480 && v <= 4096) {
                g_app.capture_w = static_cast<uint32_t>(v);
                g_app.capture_size_set = true;
            }
        } else if (a == "--height" && i + 1 < utf8_args.size()) {
            int v = atoi(utf8_args[++i].c_str());
            if (v >= 360 && v <= 4096) {
                g_app.capture_h = static_cast<uint32_t>(v);
                g_app.capture_size_set = true;
            }
        } else if (a == "--url" && i + 1 < utf8_args.size()) {
            g_app.initial_url = utf8_args[++i];
        } else if (a == "--appearance" && i + 1 < utf8_args.size()) {
            const std::string &ap = utf8_args[++i];
            if (ap == "light") g_app.ui_state.theme = 0;
            else if (ap == "dark") g_app.ui_state.theme = 1;
        } else if (a == "--backend" && i + 1 < utf8_args.size()) {
            g_app.backend_want = hokka_backend_parse_tier(utf8_args[++i].c_str());
        } else if (a == "--gpu-test-consumer") {
            g_app.gpu_test_consumer = true;
        } else if (a == "--gpu-power" && i + 1 < utf8_args.size()) {
            const std::string &pw = utf8_args[++i];
            g_app.gpu_power = (pw == "high" || pw == "high-performance")
                ? HOKKA_GPU_POWER_HIGH_PERFORMANCE : HOKKA_GPU_POWER_LOW;
        } else if (a == "--gpu-mode" && i + 1 < utf8_args.size()) {
            const std::string &md = utf8_args[++i];
            g_app.gpu_mode = (md == "inproc" || md == "in-process")
                ? HOKKA_GPU_MODE_IN_PROCESS : HOKKA_GPU_MODE_HELPER_PROCESS;
        } else if (a == "--gpu-idle-ms" && i + 1 < utf8_args.size()) {
            int ms = atoi(utf8_args[++i].c_str());
            if (ms >= 0) g_app.gpu_idle_ms = static_cast<uint32_t>(ms);
        } else if (a == "--probe-backend" && i + 1 < utf8_args.size()) {
            probe_backend_path = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--tier-bench" && i + 1 < utf8_args.size()) {
            tier_bench_prefix = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--bench-panel" && i + 1 < utf8_args.size()) {
            // E23 measurement for #198: the Hokka UI memory panel.
            g_app.bench_panel_path = utf8_to_wide(utf8_args[++i]);
        } else if (a == "--hokka-ui") {
            // Accepted for old scripts: Hokka UI is always on now (#148).
        } else if (a == "--trace-input" && i + 1 < utf8_args.size()) {
            // Writes every input event as a canonical HokkaEvent line (#196).
            if (!hokka_input_trace_open(utf8_args[++i].c_str())) {
                std::fprintf(stderr, "hokka: cannot open --trace-input file\n");
            }
        } else if (a == "--overlay" && i + 1 < utf8_args.size()) {
            g_app.ui_state.overlay = parse_overlay_arg(utf8_args[++i]);
        }
    }

    // The JS engine starts only without --no-js; --no-js wins over --js and
    // HOKKA_JS=1 and keeps HTML/CSS/layout/Scene/Semantic IR running [M:JS_ABI].
    if (g_app.no_js) {
        g_app.js_enabled = false;
        g_app.ui_state.js_enabled = false;
    } else {
        hokka_js_init();
        hokka_js_set_fetch_callback(win_v8_fetch, win_v8_fetch_free);
    }

    if (!smoke_path.empty()) {
        int rc = run_smoke_check(smoke_path);
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return rc;
    }

    if (!register_window_classes(hinst)) {
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return 1;
    }

    if (!tier_bench_prefix.empty()) {
        int rc = run_tier_bench(hinst, tier_bench_prefix);
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return rc;
    }

    if (!probe_backend_path.empty()) {
        int rc = run_probe_backend(hinst, probe_backend_path);
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return rc;
    }

    if (!capture_devtools_path.empty()) {
        int rc = run_capture_devtools(capture_devtools_path, g_app.initial_url);
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return rc;
    }

    if (!screenshot_path.empty()) {
        int rc = run_screenshot(screenshot_path, g_app.initial_url);
        hokka_net_set_observer(nullptr, nullptr);
        hokka_devtools_destroy(g_app.dt);
        g_app.dt = nullptr;
        goose_exit();
        return rc;
    }

    UINT sys_dpi = GetDpiForSystem();
    float init_scale = sys_dpi ? (static_cast<float>(sys_dpi) / 96.0f) : 1.0f;
    int init_w = static_cast<int>(1280.0f * init_scale);
    int init_h = static_cast<int>(800.0f * init_scale);

    g_app.main_hwnd = CreateWindowExW(
        0, kMainWindowClass, L"Hokka",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, init_w, init_h,
        nullptr, nullptr, hinst, nullptr);
    if (!g_app.main_hwnd) {
        goose_exit();
        return 1;
    }

    g_app.active_tab = create_tab(std::string(), false);
    SetWindowPos(g_app.main_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    ShowWindow(g_app.main_hwnd, nCmdShow);
    UpdateWindow(g_app.main_hwnd);
    sync_hokka_shell();

    std::string start_url = g_app.initial_url.empty() ? bundled_welcome_url() : g_app.initial_url;
    navigate_to(start_url, true);
    if (!g_app.bench_panel_path.empty()) SetTimer(nullptr, 0, 3000, run_panel_bench);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (g_app.dt && hokka_devtools_ui_sync_highlight(&g_app.dt_ui, g_app.dt, g_app.ui_state.devtools_open))
            render_page();
    }

    hokka_input_trace_close();
    hokka_net_set_observer(nullptr, nullptr);
    hokka_devtools_destroy(g_app.dt);
    g_app.dt = nullptr;
    goose_exit();
    return static_cast<int>(msg.wParam);
}
