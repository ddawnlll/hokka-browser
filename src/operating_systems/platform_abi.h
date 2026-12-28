// ============================================================================
// src/operating_systems/platform_abi.h — The only thing a port implements (§4.3 contract)
// ============================================================================
//
// WHY
//   Monograph §4.3 (PORTABILITY): one core, many hosts — a port changes the
//   host, not the engine. OS-facing surfaces, input, clocks, files and
//   sockets belong to platform adapters. Today each shell (windows/main.cpp
//   ~3.9k lines, macos/main.m ~2.6k, linux/hokka_linux.c ~1.9k) re-implements
//   surface creation, input routing and the event pump per OS, so a new OS
//   means writing a whole browser shell (#155). This header is the boundary:
//   the port implements exactly these six groups and nothing else; everything
//   above them is shared C (hokka_backend, scene_painter, net_broker, JS abi).
//
// WHAT
//   1. Surface create/resize + BGRA8 blit — the presentation adapter.
//   2. Input event pump — keyboard + pointer events to the shared shell core.
//   3. Clock — monotonic nanoseconds for frame deadlines.
//   4. File read — bytes for a path (resources, local pages).
//   5. Sockets — connect/read/write/close for the network broker.
//   6. Dynamic loading — dlopen/LoadLibrary + dlsym/GetProcAddress (optional;
//      the engine/backend probes use it; a port may return NULL and the
//      probe simply skips that tier).
//   7. Shell services — clipboard, cursor shape, IME caret rect, window drag
//      regions, file-open dialog, accessibility notify. The thin shell owns
//      these and nothing else of the chrome (#196, [M:SHELL_CONTRACT]).
//
//   Everything else — tabs, palette, panels, menus, focus, caret, editing —
//   is Hokka UI, not the port (#148). Shell-side translation of native input
//   into group 2 lives in <shell>/input_*.c; the shared trace that proves all
//   shells emit the same stream is host/shell_input.c.
//
// WHERE
//   port (windows/ macos/ linux/ <new-os>/) ──implements──▶ this contract
//   host/hokka_backend.c, host/net_broker.c, host/scene_painter.c
//     ──calls──▶ this contract (never OS headers directly, once migrated)
//   Goose core ──reads──▶ Scene IR only; never this layer [M:Y8].
//
// INVARIANTS
//   - Leaf C; a platform function never calls a Goose export [M:Y8].
//   - Optional groups (6, and 5 where sockets are absent) return a NULL/0
//     "not available" and the caller degrades — never crashes, never aborts.
//   - All buffers are caller-provided; the port takes no ownership.
//   - Draw on demand: the port presents only when the core asks [M:I9].
//
// MONOGRAPH   [M:PORTABILITY] [M:HOKKA_BACKEND] [M:Y8] [M:I9]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ---------------------------------------------------------------------------
// 1. Surface + BGRA8 blit
// ---------------------------------------------------------------------------
// The port owns its native window/surface. The core hands it premultiplied
// BGRA8 frames; the port blits them. Exactly the shape hokka_backend's
// Tier 3 already consumes (host/hokka_backend.h: HokkaBackendOps).

typedef struct HokkaSurface HokkaSurface;

// Creates or resizes the port's surface to w×h device pixels.
// Returns NULL with a short cause in `why` on failure.
HokkaSurface *hokka_surface_create(uint32_t w, uint32_t h, char *why, size_t why_len);
void hokka_surface_resize(HokkaSurface *s, uint32_t w, uint32_t h);
uint32_t hokka_surface_stride(const HokkaSurface *s);   // preferred BGRA8 row bytes
// Blits one premultiplied BGRA8 frame (`stride` bytes per row, >= w*4).
// Returns 1 if presented, 0 if the port could not.
int hokka_surface_present(HokkaSurface *s, const void *px, uint32_t stride);
void hokka_surface_destroy(HokkaSurface *s);

// ---------------------------------------------------------------------------
// 2. Input event pump
// ---------------------------------------------------------------------------
// The port translates its native events into this neutral shape and the
// shared shell core routes them to Goose. Key codes are USB HID usage IDs of
// the *physical* key (layout-independent, the same on every OS); what the
// layout produced arrives separately as TEXT. Buttons are bit 0 left /
// 1 right / 2 middle. Coordinates are device pixels relative to the window's
// client surface. Every shell must produce the same stream for the same user
// action — judges/input_trace checks this (#196).

typedef enum {
    HOKKA_EV_NONE = 0,
    HOKKA_EV_KEY_DOWN,      // code = HID usage; repeats arrive as more KEY_DOWNs
    HOKKA_EV_KEY_UP,        // code = HID usage
    HOKKA_EV_POINTER_MOVE,  // code = buttons held
    HOKKA_EV_POINTER_DOWN,  // code = button that went down
    HOKKA_EV_POINTER_UP,    // code = button that went up
    HOKKA_EV_SCROLL,        // dx/dy = delta in device pixels (positive = content moves up/left)
    HOKKA_EV_RESIZE,        // x/y = new client size
    HOKKA_EV_QUIT,
    HOKKA_EV_TEXT,          // code = one committed Unicode scalar (after layout, dead keys, AltGr, IME); text = its UTF-8
    HOKKA_EV_PREEDIT,       // IME composition in progress: text = UTF-8 preedit ("" ends it), code = caret in code points
    HOKKA_EV_FOCUS          // code = 1 gained, 0 lost
} HokkaEventKind;

// Modifier bits, held *after* the event. A layout's AltGr is ALTGR alone
// (never CTRL|ALT), so text shortcuts and editing agree across OSes.
enum {
    HOKKA_MOD_SHIFT = 1u << 0,
    HOKKA_MOD_CTRL  = 1u << 1,
    HOKKA_MOD_ALT   = 1u << 2,   // Option on macOS
    HOKKA_MOD_META  = 1u << 3,   // Command / Windows / Super
    HOKKA_MOD_ALTGR = 1u << 4
};

#define HOKKA_EVENT_TEXT_CAP 32   // UTF-8 bytes incl. NUL; longer preedit is cut at a code point

typedef struct {
    HokkaEventKind kind;
    uint32_t code;        // see HokkaEventKind
    uint32_t mods;        // HOKKA_MOD_* bits
    int32_t x, y;         // device pixels, pointer/resize
    int32_t dx, dy;       // scroll delta, device pixels
    char text[HOKKA_EVENT_TEXT_CAP];   // TEXT / PREEDIT only; NUL-terminated
} HokkaEvent;

// Pumps at most one event into `out`. Returns 1 if `out` was filled.
// Must not block when no event is pending (the core drives the loop).
int hokka_event_poll(HokkaEvent *out);

// ---------------------------------------------------------------------------
// 3. Clock
// ---------------------------------------------------------------------------
// Monotonic nanoseconds, any epoch. The core only measures intervals.

uint64_t hokka_clock_ns(void);
void hokka_sleep_ms(uint32_t ms);   // yields the thread; ms may be 0

// ---------------------------------------------------------------------------
// 4. File read
// ---------------------------------------------------------------------------
// Reads up to `cap` bytes of `path` (UTF-8) into `buf`. Returns the byte
// count, or 0 on error/not-found. Paths are owned by the caller.

size_t hokka_file_read(const char *path, uint8_t *buf, size_t cap);

// ---------------------------------------------------------------------------
// 5. Sockets (optional — some portable targets have none)
// ---------------------------------------------------------------------------
// Minimal TCP for the portable network path (#153). The port returns -1
// everywhere when sockets are unavailable; the target then cannot load
// remote pages (local/file:// still works).

typedef struct HokkaSocket HokkaSocket;

HokkaSocket *hokka_socket_connect(const char *host, uint16_t port);
int hokka_socket_read(HokkaSocket *s, uint8_t *buf, size_t cap);
int hokka_socket_write(HokkaSocket *s, const uint8_t *buf, size_t len);
void hokka_socket_close(HokkaSocket *s);

// ---------------------------------------------------------------------------
// 6. Dynamic loading (optional)
// ---------------------------------------------------------------------------
// Used by the JS/backend probes to try an optional module. `path` is a
// port-supplied absolute or resource-relative spelling. Returns NULL when
// the module is absent or dynamic loading is unavailable.

typedef struct HokkaModule HokkaModule;

HokkaModule *hokka_module_open(const char *path);
void *hokka_module_symbol(HokkaModule *m, const char *name);
void hokka_module_close(HokkaModule *m);

// ---------------------------------------------------------------------------
// 7. Shell services (called by the trampoline to carry out intents)
// ---------------------------------------------------------------------------
// Goose never calls these: it returns an intent and the trampoline calls the
// port [M:Y8]. Each is a leaf; none calls back into the core.
// SKIP: no shell implements group 7 yet — the first consumer is the chrome
// document (#197); each shell adds its implementation with that consumer.

// Copies clipboard text as UTF-8 into `buf`. Returns its byte length
// (may exceed `cap`: then nothing useful was written), 0 when empty/absent.
size_t hokka_clipboard_get(char *buf, size_t cap);
// Replaces the clipboard with `len` bytes of UTF-8. Returns 1 on success.
int hokka_clipboard_set(const char *utf8, size_t len);

// Cursor kinds. 0–2 are the values core/pointer.goose returns; the same
// token-identical defines live in host/page_pointer.h. 3+ are shell-only.
#define HOKKA_CURSOR_ARROW   0u
#define HOKKA_CURSOR_POINTER 1u
#define HOKKA_CURSOR_TEXT    2u
#define HOKKA_CURSOR_CROSS     3u
#define HOKKA_CURSOR_RESIZE_EW 4u
#define HOKKA_CURSOR_RESIZE_NS 5u
#define HOKKA_CURSOR_WAIT      6u

// Sets the pointer shape (a HOKKA_CURSOR_* value) over the client surface.
void hokka_cursor_set(uint32_t cursor);
// Tells the OS IME where the caret is (device pixels), so candidate windows
// appear next to the text being composed.
void hokka_ime_set_caret_rect(int32_t x, int32_t y, int32_t w, int32_t h);

typedef enum {
    HOKKA_REGION_DRAG = 1,     // moves the window (title-bar area)
    HOKKA_REGION_MINIMIZE,
    HOKKA_REGION_MAXIMIZE,     // also where Windows 11 offers Snap Layouts
    HOKKA_REGION_CLOSE
} HokkaRegionKind;

typedef struct {
    HokkaRegionKind kind;
    int32_t x, y, w, h;        // device pixels, client coordinates
} HokkaRegion;

// Replaces the set of window-control regions Hokka UI draws itself. Areas not
// covered are ordinary client area (input goes to group 2).
void hokka_window_set_regions(const HokkaRegion *r, uint32_t n);
// Shows a native file-open dialog. Writes a UTF-8 path and returns 1 if the
// user chose a file, 0 if cancelled or unavailable.
int hokka_file_dialog_open(char *path_out, size_t cap);
// Tells the OS accessibility bridge that `doc_id`'s Semantic IR changed; the
// bridge re-reads it on its own schedule [M:SHELL_CONTRACT].
void hokka_a11y_changed(uint32_t doc_id);

#ifdef __cplusplus
}
#endif
