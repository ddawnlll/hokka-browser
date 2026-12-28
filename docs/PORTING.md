# Porting Hokka to a new host

Monograph §4.3 (PORTABILITY, DEPENDENCY_CONTRACT): **one core, many hosts.**
A port changes the host, not HTML semantics or Hokka's data structures.
Linux, macOS and modern Windows are the *modern* profile; NetBSD and OpenBSD
are explicit porting targets (*portable* profile); Windows 95 is a
*legacy experiment* (local documents and Win32/GDI first), not a promise of
web access. This guide is the porting contract of `#155`; the contract itself
is `src/operating_systems/platform_abi.h`. Parent issue: `#149`.

## 1. Profiles — what a target gets

| Profile | Gets | Verified by |
|---|---|---|
| Modern | V8 and modern GPU where supported; fallback backends | Native build, ABI, WPT, resource and security gates |
| Portable | Same Goose core, portable C leaves, scalar framebuffer, optional verified SIMD; no JS where V8 is unavailable | Native/guest local HTML, rendering and encoding tests |
| Legacy experiment | Portable profile on Windows 95; local documents, Win32/GDI | Actual Win95 guest/hardware run, CRT/import checks, 32-bit ABI |

Profiles are build configurations of the same engine, not forks. A portable
build links only what the target supports: **missing mandatory imports
cannot be repaired by runtime probing.** Runtime probing only chooses among
capabilities the build actually contains (§4.2). Unsupported features are
reported, never silently approximated. A cross-build alone is not a port.

## 2. What a port implements — and nothing else

Implement the six groups in `src/operating_systems/platform_abi.h`. The Goose core, Scene
IR, the scalar rasteriser and portable C leaves are shared and do not change
per host. Every new leaf library passes DEPENDENCY_CONTRACT first (pin,
licence, C ABI, bounded ownership, measured cost).

| # | Group | What to write | If it does not exist |
|---|---|---|---|
| 1 | Surface + BGRA8 blit | Create/resize a surface; blit premultiplied BGRA8 frames | — (required) |
| 2 | Input pump | Translate native events into `HokkaEvent` (HID key codes, pointer, scroll, resize, quit); non-blocking poll | — (required) |
| 3 | Clock | Monotonic ns (`QueryPerformanceCounter`, `clock_gettime`, …) + sleep | — (required) |
| 4 | File read | Read bytes of a UTF-8 path into a caller buffer | Return 0 (no local pages/resources) |
| 5 | Sockets | TCP connect/read/write/close for the network broker (`#153`) | Return -1 everywhere (no remote pages) |
| 6 | Dynamic loading | `dlopen`/`LoadLibrary` + `dlsym`/`GetProcAddress` | Return NULL (optional modules skipped) |

Keep it small: **a few hundred lines, not thousands.** If reaching your OS
needs changes outside this layer, the shared code has a hidden platform
dependency — fix that, don't fork (monograph §4.3, PORTABILITY).

## 3. Existing ports — where they stand

| Port | Surface/blit | Input | Optional | Notes |
|---|---|---|---|---|
| Windows (`windows/`) | `hokka_backend.h` Tier 1 (wgpu) → Tier 3 (GDI `SetDIBitsToDevice`, Win95 API) | Win32 message loop | Delay-loaded `wgpu_native.dll` | win-x86 build is `#151` |
| macOS (`macos/`) | Tier 1 (Metal via wgpu) | AppKit event loop | Bundled `libwgpu_native.dylib` | Tier 3 not built; `--backend cpu` → `tier=none` |
| Linux (`linux/`) | Cairo/X11 rasteriser (not yet on `hokka_backend.h`) | X11 event loop | — | Migration to the backend vtable is `#144` |

NetBSD/OpenBSD and other POSIX-like hosts start from the **generic-POSIX
reference port** (`#155` §3): window + framebuffer blit, `poll` input,
`clock_gettime`, BSD sockets. The Goose runtime and CRT are an open gate on
each target (`#150`, `docs/research/goose-floor-150/INVENTORY.md`): the C
code compiling is not evidence that the runtime runs.

## 4. Build steps (new port)

1. Build the shared core: `make core v8-lib` on modern targets, or the
   V8-free core for the portable profile (see `#150`).
2. Compile `host/hokka_backend.c`, `host/scene_painter.c`, `host/net_broker.c`,
   `host/devtools_*.c`, `host/page_menu.c`, `host/page_pointer.c` plus your
   port's platform file(s) implementing `hokka_platform.h`.
3. Link against the host's windowing kit (X11, GDI, …).
4. Run the smoke judge (§5). Record the run.

## 5. Recording a smoke run (#149)

A platform counts as supported only with a recorded run: **start, load a
fixture page, render, scroll, quit** — on the OS in a VM or on hardware.

1. `hokka --smoke-check fixtures/welcome.html` (headless; no window needed).
2. Start the windowed shell against the same fixture; scroll; quit cleanly.
3. Record: exact SHA, OS name + version, VM image/steps, commands, and the
   output above — in the per-OS support record linked from `#149`.

Without a record the target is `BLOCKED` with the cause (Goose runtime/CRT,
missing V8, …). "Runs on X" is evidence, not a claim.

## References

- Monograph §4.3 (PORTABILITY, DEPENDENCY_CONTRACT) and §4.2 (backend tiers).
- `#149` (parent), `#150` (Goose runtime floor), `#151` (win-x86),
  `#152` (portable text/images), `#153` (sockets + TLS),
  `#155` (this kit), `#144` (Tier 3), `#147` (JS ABI; QuickJS-ng is a future candidate).
- `docs/research/goose-floor-150/INVENTORY.md` — every OS call in the
  generated Goose runtime and its minimum OS version.
