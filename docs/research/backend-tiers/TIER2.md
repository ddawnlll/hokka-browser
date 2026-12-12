# TIER2 · OpenGL presenter — Windows evidence (#145)

Gate: TIER2 [M:TIER2]: the TIER3 fixtures plus the E20 fallback order.

## Implementation (host/hokka_backend.c, Windows)

- `opengl32.dll` is loaded at probe time by its system-directory path. It is
  never a link-time import, so a missing DLL is a probe result.
- The window gets a double-buffered RGBA pixel format and a WGL context.
- The driver must report GL ≥ 2.1. Microsoft "GDI Generic" (GL 1.1) is
  rejected, because Tier 3 does that job without a context.
- Frames are drawn 1:1 with `glDrawPixels(GL_BGRA)` (row length = stride),
  then `SwapBuffers`. No shader, no scaling: exact pixels.

## Pixel gate — Windows: PASS (9/9)

`python judges/tier_pixel_judge.py --out research/backend-tiers/tier2`
(tiers gpu, gl, cpu). On every fixture each tier's capture equals its frame,
and gl equals gpu and cpu with 0 px difference.

This is presentation parity: all three tiers present the same CPU-rasterized frame.
It is not GPU-native rasterization, which is not measured here.

## Cost (same 300-frame scroll workload as E21)

| | Tier 1 gpu | Tier 2 gl | Tier 3 cpu |
|---|---|---|---|
| idle working set | 121–127 MiB | 104–111 MiB | 65–74 MiB |
| frame p50 | ~6.9 ms (144 Hz paced) | ~6.9 ms (paced by SwapBuffers) | 0.5–4.3 ms |
| probe p50 | 223 ms | 145 ms | 0.0 ms |

WGL opens the NVIDIA dGPU on this hybrid laptop. The Optimus profile decides
that, not Hokka. Picking the iGPU would need `WGL_NV_gpu_affinity` or
per-application driver settings. Left as is (`SKIP:`, noted for E20).

## Not covered

- GL 3.3 core profile path: not needed for a 1:1 blit, not built.
- macOS, Linux: **BLOCKED**. The Linux GLX/EGL presenter belongs to the platform layer (#155).
- A host where Tier 2 fails and the probe falls to Tier 3: not run (see E20.md).
