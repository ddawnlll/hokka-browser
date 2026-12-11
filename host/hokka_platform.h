// ============================================================================
// host/hokka_platform.h — The only thing a port implements (§4.3 contract)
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
// MONOGRAPH   [M:0.7.0§4.3] [M:HOKKA_BACKEND] [M:Y8] [M:I9]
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
// shared shell core routes them to Goose. Key codes are USB HID usage IDs
// (portable across every OS); buttons are bit 0 left / 1 right / 2 middle.

typedef enum {
    HOKKA_EV_NONE = 0,
    HOKKA_EV_KEY_DOWN,
    HOKKA_EV_KEY_UP,
    HOKKA_EV_POINTER_MOVE,
    HOKKA_EV_POINTER_DOWN,
    HOKKA_EV_POINTER_UP,
    HOKKA_EV_SCROLL,
    HOKKA_EV_RESIZE,
    HOKKA_EV_QUIT
} HokkaEventKind;

typedef struct {
    HokkaEventKind kind;
    uint32_t code;        // HID usage (key) or button bits (pointer)
    int32_t x, y;         // device pixels, pointer/resize
    int32_t dx, dy;       // scroll delta, device pixels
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

#ifdef __cplusplus
}
#endif
