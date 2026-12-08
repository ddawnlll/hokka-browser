# Porting Hokka to a new OS

Monograph §4.3: "does it run Hokka?" must be **yes** on any OS meeting the
floor — Windows 95 → 11, macOS, Linux and every Linux distro, Haiku,
OpenBSD, FreeBSD, NetBSD, Redox OS … (`#149`). This guide is the porting
contract of `#155`. The contract itself is `host/hokka_platform.h`.

## 1. The floor — what your OS must provide

- A **C compiler** (or cross-compiler) for it.
- **32-bit flat memory** (a single address space; no segments).
- A way to put a **pixel buffer on screen** (window blit or framebuffer).
- **Keyboard + pointer input.**
- A **clock**.

That is the entire floor. Sockets are only needed to load *remote* pages.
Threads, dynamic loading, a GPU, a font system and an HTTP stack are all
**optional** — when absent, the probe degrades (Tier 3 CPU blit, `--no-js`,
no remote pages) and Hokka still starts. No OS is excluded by design; an
unproven one is `BLOCKED` only until a smoke run is recorded (§5).

## 2. What a port implements — and nothing else

Implement the six groups in `host/hokka_platform.h`. The Goose core, Scene
IR, the rasteriser, text, images, TLS and the JS floor are shared C and do
not change per OS.

| # | Group | What to write | If it does not exist |
|---|---|---|---|
| 1 | Surface + BGRA8 blit | Create/resize a surface; blit premultiplied BGRA8 frames | — (floor requires it) |
| 2 | Input pump | Translate native events into `HokkaEvent` (HID key codes, pointer, scroll, resize, quit); non-blocking poll | — (floor requires it) |
| 3 | Clock | Monotonic ns (`QueryPerformanceCounter`, `clock_gettime`, …) + sleep | — (floor requires it) |
| 4 | File read | Read bytes of a UTF-8 path into a caller buffer | Return 0 (no local pages/resources) |
| 5 | Sockets | TCP connect/read/write/close for the `#153` floor | Return -1 everywhere (no remote pages) |
| 6 | Dynamic loading | `dlopen`/`LoadLibrary` + `dlsym`/`GetProcAddress` | Return NULL (optional modules skipped) |

Keep it small: **a few hundred lines, not thousands.** If reaching your OS
needs changes outside this layer, the shared code has a hidden platform
dependency — fix that, don't fork (monograph §4.3, last rule).

## 3. Existing ports — where they stand

| Port | Surface/blit | Input | Optional | Notes |
|---|---|---|---|---|
| Windows (`windows/`) | `hokka_backend.h` Tier 1 (wgpu) → Tier 3 (GDI `SetDIBitsToDevice`, Win95 API) | Win32 message loop | Delay-loaded `wgpu_native.dll` | win-x86 build is `#151` |
| macOS (`macos/`) | Tier 1 (Metal via wgpu) | AppKit event loop | Bundled `libwgpu_native.dylib` | Tier 3 not built; `--backend cpu` → `tier=none` |
| Linux (`linux/`) | Cairo/X11 rasteriser (not yet on `hokka_backend.h`) | X11 event loop | — | Migration to the backend vtable is `#144` |

New POSIX-like systems start from the **generic-POSIX reference port**
(`#155` §3): window + framebuffer blit, `poll`/`epoll` input, `clock_gettime`,
BSD sockets. The Goose runtime's POSIX branch is already generic (see
`docs/research/goose-floor-150/INVENTORY.md`); three things degrade on a new
POSIX OS rather than crash — resource_dir, native-stack bounds, main-stack
raise.

## 4. Build steps (new port)

1. Build the shared core: `make core v8-lib` (or the V8-free core where the
   Goose floor allows; see `#150`).
2. Compile `host/hokka_backend.c`, `host/scene_painter.c`, `host/net_broker.c`,
   `host/devtools_*.c`, `host/page_menu.c`, `host/page_pointer.c` plus your
   port's platform file(s) implementing `hokka_platform.h`.
3. Link against the port's windowing kit (X11, SDL, `BBitmap`, GDI, …).
4. Run the smoke judge (§5). Record the run.

## 5. Recording a smoke run (#149)

A platform counts as supported only with a recorded run: **start, load a
fixture page, render, scroll, quit** — on the OS in a VM or on hardware.

1. `hokka --smoke-check fixtures/welcome.html` (headless; no window needed).
2. Start the windowed shell against the same fixture; scroll; quit cleanly.
3. Record: exact SHA, OS name + version, VM image/steps, commands, and the
   output above — in the per-OS support record linked from `#149`.

Without a record the platform is `BLOCKED` with the cause (missing Goose
floor, missing V8, …). "Runs on X" is evidence, not a claim.

## References

- Monograph §4.3 (portability floor) and §4.2 (backend waterfall).
- `#149` (parent), `#150` (Goose runtime floor), `#151` (win-x86),
  `#152` (portable text/images), `#153` (sockets + bundled TLS),
  `#155` (this kit), `#144` (Tier 3), `#147` (JS tiering).
- `docs/research/goose-floor-150/INVENTORY.md` — every OS call in the
  generated Goose runtime and its minimum OS version.
