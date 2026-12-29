# Hokka 0.11 — SDL3 GPU Renderer

**Status:** Draft RFC / architecture proposal  
**Target:** 0.11.0<br>
**Architecture baseline:** 0.9.1 monograph<br>
**Scope:** Modern desktop rendering (Windows, macOS, Linux)  
**Decision state:** Proposed; not yet an implementation or a replacement for the 0.9.1 architecture decision

> Originally proposed for 0.10.0 in [PR #273](https://github.com/ddawnlll/hokka-browser/pull/273).
> Rescheduled to 0.11.0 so [Foundation](010-foundation.md) can establish module boundaries and a reproducible CPU baseline first.

## Summary

Hokka should own its browser renderer, while using SDL3's **GPU API (SDL_GPU)** as the initial cross-platform native GPU interface.

This proposal is deliberately not a proposal to use SDL's high-level **SDL_Renderer** API. SDL_Renderer is not the browser rendering architecture. Hokka owns the Scene IR, damage analysis, paint ordering, geometry, glyph and image handling, compositing, resource budgets, and rendering policy. SDL3 supplies the platform GPU device, command submission, textures, buffers, pipelines, swapchain integration, window creation, and event transport needed by that implementation.

The intended native GPU mapping is:

| Host | SDL3 GPU backend |
|---|---|
| Windows | Direct3D 12 |
| macOS | Metal |
| Linux | Vulkan |

Semantic-only sessions skip rendering. The CPU renderer remains a tested fallback for unsupported hosts, GPU initialization failure, device loss, and features not yet implemented by the GPU path. The GPU path must not be promoted to the default merely because it draws a triangle or because it is faster in a synthetic scene. Promotion is gated by real browser fixtures, pixel correctness, memory accounting, and native validation on all three hosts.

## Why revisit the 0.9.1 decision?

The 0.9.1 monograph records a CPU-first decision in §10b. That decision was evidence-based and must be treated seriously, not quietly edited away.

The Windows memory campaign in §11.6 measured a large cost for the then-current wgpu-native stack: an empty wgpu device with the default allocation hint reached 219.2 MiB private working set; MemoryUsage reduced that empty-device measurement to 32.3 MiB. In the helper-process measurements, DX12 with MemoryUsage still reached 159.68 MiB PWS on the AMD GPU and 62.47 MiB on the RTX 3050. The existing CPU presenter measured 13.3 MiB PWS in the corresponding campaign.

Those numbers reject an unmeasured return to the existing wgpu setup. They do **not** prove that all native GPU paths have the same cost, nor do they establish SDL3 GPU's memory footprint. SDL3 is therefore a hypothesis to test, not a promised memory fix.

Experiment 008 supplies a separate, reusable result: Hokka can compute a conservative damage region from its authoritative Scene IR with bounded metadata and no per-frame heap allocations in the analyzer. Its Mac scrolling and Linux analyzer results demonstrate the value of not redoing work. They do not prove that a GPU renderer is complete: the cited native energy results are from the earlier CoreGraphics path, and the GPU damage integration still needs native validation.

This RFC combines those results without conflating them:

- Keep the Algebra of Damage as a backend-independent planner.
- Build a GPU renderer that consumes its plan.
- Measure SDL3 GPU against the post-Foundation CPU baseline and a small native-API control.
- Retain CPU rendering until the GPU path passes every promotion gate.

## Architecture decision proposed for 0.11

### 1. Hokka owns the renderer

Hokka retains ownership of:

- the authoritative Goose Scene IR and its paint order;
- viewport culling and scene traversal;
- damage analysis and invalidation;
- geometry generation and path tessellation;
- text shaping, glyph placement, and glyph-atlas policy;
- image upload, texture lifetime, and eviction;
- clipping, opacity groups, and compositing semantics;
- resource budgets, device-loss recovery, and fallback policy;
- frame scheduling and the decision whether a frame needs to be submitted.

No second persistent display list or mirrored scene graph is introduced. Short-lived command data may be generated while encoding a frame, but it must have an explicit capacity, owner, and release point. Scene IR remains the source of truth.

### 2. SDL3 is a GPU and host adapter, not the renderer

Use SDL3 **SDL_GPU** for the modern desktop GPU path.

Do not use SDL_Renderer for page content. Do not make browser paint semantics depend on SDL's 2D drawing calls. Do not expose SDL types above the platform/GPU adapter boundary.

A small Hokka GPU HAL should express only the operations Hokka currently needs:

- device create, poll, and destroy;
- swapchain acquire and present;
- texture and buffer create, update, copy, and destroy;
- shader and pipeline create and destroy;
- command-buffer and render-pass begin/end;
- viewport, scissor, and draw/dispatch submission;
- explicit resource-generation and device-loss reporting.

The SDL3 implementation maps this contract to SDL_GPU. The Scene IR walker, damage analyzer, compositor, glyph code, and image policy must not include SDL headers.

SDL3's GPU API requires an SDL window to be claimed by the GPU device. The modern desktop shell should therefore evaluate SDL-owned window creation and event pumping as part of the SDL3 integration. Native bridges remain responsible for OS-specific services that SDL does not replace: accessibility notifications and trees, IME details, native titlebar/Mica integration, window drag regions, file dialogs, and other shell-specific behaviour. Keep these bridges narrow and outside the renderer.

The existing Win32, Cocoa, and X11 shells are not to be deleted in the first step. The first vertical slice should prove the SDL window/GPU lifecycle in a standalone probe before shell migration begins.

### 3. Native backend mapping

SDL3 GPU is expected to select the native backend on each modern desktop host:

- Direct3D 12 on Windows;
- Metal on macOS;
- Vulkan on Linux.

No raw Vulkan dependency should be added to Hokka's renderer in this RFC. If SDL_GPU proves unable to expose a required capability or creates unacceptable overhead, a direct native backend can be evaluated behind the same Hokka GPU HAL. It must not leak into Scene IR or compositor code.

### 4. Shader assets are build-time inputs

Shaders are authored as Hokka renderer sources and compiled into the platform formats required by SDL_GPU. The build must pin the compiler/tooling and record checksums for generated assets. SDL_shadercross may be evaluated as a build-time conversion tool; it must not become a mandatory runtime shader compiler.

Do not ship shader source compilation in the normal browser process. Build outputs must be reproducible offline. Only shader stages and formats used by Hokka should be built.

### 5. Retained GPU surface and swapchain correctness

The swapchain image is not persistent storage. Hokka must not assume that a newly acquired swapchain texture contains the previous frame.

The initial GPU renderer should own one bounded, persistent scene texture. The frame path is:

1. Read the current authoritative Scene IR.
2. Ask the existing damage analyzer for a conservative HokkaDamagePlan.
3. If the backing scene texture is invalid, repaint the full viewport.
4. Otherwise, clear each damaged rectangle and redraw **all** Scene IR contributors intersecting that rectangle, in canonical paint order.
5. Copy/present the completed scene texture to the acquired swapchain texture.
6. Commit the damage snapshot only after successful rendering and presentation.

A full-surface GPU copy to a fresh swapchain image may still be needed on each present. This is a copy, not a full scene rasterization. Measure it separately; do not claim that damage tracking eliminates all per-frame memory bandwidth.

The initial implementation must not enable GPU scroll-copy reuse. First establish correct partial repaint. Then implement an explicit GPU region-copy operation with overlap-safe semantics (separate source/destination or a bounded temporary) and validate it against the existing integer-scroll rules. Never rely on undefined in-place overlapping texture copies.

Invalidate retained contents on resize, device loss/recreation, scale/DPR change, navigation or scene reset, color-space change, resource-generation mismatch, failed present, and any unsupported operation. Uncertainty must fail closed to a full repaint.

### 6. Pixel comparisons by stage

**Stages 2–5 may use native GPU blending and rasterization.** CPU/GPU byte equality and identical output across GPU backends are diagnostic goals during prototyping. The first geometry and text slices can proceed without custom integer compositing. Keep the CPU reference, existing goldens and damage judge unchanged.

Run two independent comparisons.

- **GPU against CPU.** Use identical Scene IR, viewport, DPR, fonts and color space. Save both images, a diff heatmap, changed-pixel count and maximum absolute error per RGBA channel. Review differences on each fixture. Document any accepted rounding or antialiasing difference with its affected region and cause. Unexplained differences block the stage. Missing content, incorrect paint order, clipping, glyph placement or opacity groups always fail. A small global error can hide a missing thin border.
- **Partial against full GPU repaint (Stage 4 onward).** After each transition, compare the retained result with a fresh full redraw on the same backend and device using the same settings. Require zero differing bytes, including after scroll reuse. Test readback is confined to the validation harness. Disable reuse and force a full repaint for any failing case until fixed.

Preserve canonical contributor order and group boundaries throughout. The existing damage proof concerns rounded RGBA8 operations. Record where native blending differs and verify any optimization that depends on those assumptions before enabling it.

**Stage 6 retains the 0.9.1 pixel contract.** Resolve prototype differences before promotion, or obtain a separate reviewed contract change with fixture-specific limits and updated evidence. A prototype exception never changes a release golden.

### 7. Text and images

Text shaping remains shared and upstream of rasterization. Glyph placement and baselines remain engine data. The GPU renderer consumes glyphs through a bounded atlas and draws glyph quads; it must not invoke DirectWrite, CoreText, or Cairo as its page drawing implementation.

The glyph atlas must have:
- a hard byte budget;
- explicit page/document ownership;
- generation-checked entries;
- deterministic eviction;
- a defined release path on navigation, tab parking, memory pressure, and device loss.

Image decoding remains separate from GPU texture storage. Upload only the required display-size resource, account decoded and GPU copies separately, and evict by explicit policy. No unbounded image or glyph cache is allowed.

### 8. Whole-frame CPU fallback

For the first implementation, preflight the visible scene for unsupported operations. If any contributor is unsupported, render the entire frame on the CPU in canonical order. If acquisition, allocation, encoding or presentation fails, invalidate the retained texture and damage history, discard unsubmitted work and schedule a full CPU repaint from Scene IR. Never combine a partially rendered GPU frame with CPU patches.

Allocate the CPU framebuffer only on switching to CPU mode. Report the cause, affected feature, fallback frame count and transition memory peak. Stay on CPU after device loss until explicit recovery or a new session. On GPU re-entry, rebuild resources and complete a full successful frame before reusing damage history. If CPU presentation also fails, report the failure and leave history invalid.

## Memory and process policy

The GPU device must be lazy. Semantic-only/headless agent sessions must not initialize SDL video, create a GPU device, allocate a scene texture, or retain glyph/image GPU resources. A screenshot request may start a GPU session only when the requested output requires it.

The process boundary remains an experiment for 0.11. Measure both:
- an in-process SDL3 GPU device; and
- a killable GPU/render helper process using bounded IPC/shared-memory command and resource channels.

Do not decide in advance that SDL3 makes an in-process device cheap. The Windows 0.9.1 measurements show why the ability to terminate the GPU owner can matter. Conversely, do not add a helper-process protocol without measuring its IPC, startup, and frame latency costs. Measure crash recovery and retained memory after repeated create/destroy cycles for both models. For the helper, terminate it mid-frame and verify that the browser survives and repaints on CPU. Prefer isolation when both models meet the budgets and it demonstrably improves recovery.

Initial resource policy:

- one persistent scene texture per active visible window;
- one frame in flight as the initial setting; compare one versus two before changing it;
- no CPU readback in the normal presentation path;
- no CPU-side full viewport framebuffer in GPU mode;
- explicit, bounded glyph and image atlases;
- explicit device destruction and cache release;
- no background GPU device for semantic agents;
- a visible fallback reason whenever GPU mode cannot run.

A single 1920×1080 BGRA8 scene texture is about 7.9 MiB before backend alignment and driver overhead. This predictable surface cost is acceptable only when measured with the actual swapchain, atlas, and device allocations. It is not permission to allocate multiple unaccounted full-size surfaces.

## 0.11 implementation stages

This is a gated migration, not a single renderer rewrite.

### Stage 0 — Freeze the 0.9.1 baseline

Pin the accepted Foundation commit and retain the historical 0.9.1 measurements separately. Before adding SDL3, capture reproducible baselines on:
- Windows with integrated AMD and discrete NVIDIA paths where available;
- macOS Apple Silicon;
- Linux Vulkan on at least one AMD or Intel GPU.

Record blank idle, first frame, static text page, image-heavy page, long-document scrolling, resize, tab close, device shutdown, and post-shutdown memory. Record PWS/commit on Windows, phys_footprint on macOS, and PSS/USS/RSS on Linux separately. Do not combine unlike memory metrics.

Include 1920×1080 and 3840×2160 physical viewports where supported. Record DPR and visible window count. A single BGRA8 scene surface costs about 7.9 and 31.6 MiB respectively before alignment. Report scene, swapchain, transient targets, atlases and staging allocations separately from process memory. Mark unavailable driver counters as unknown and avoid double-counting shared memory. If surface cost dominates, benchmark bounded tiles before adding a tile cache.

Before collecting GPU results, commit the fixture set, hardware, refresh rate, warm-up, sample count and pass criteria. Replay identical input traces on CPU and GPU with the same presentation settings. Report first paint separately from steady-state scrolling, and record missed refreshes, fallback frequency and CPU time per scroll trace. Keep fallback frames in end-to-end results.

Proposed starting targets for the reference machines are p95 frame production time (frame start through submission, excluding refresh wait) ≤ 16.67 ms at 60 Hz and ≤ 8.33 ms when targeting 120 Hz, plus 30% less process-tree CPU time during scrolling versus CPU rendering. Report presentation latency separately. Freeze applicable targets and first-paint, p99 and memory regression limits per host in Stage 0. Missing limits or missed budgets block promotion pending review.

### Stage 1 — SDL3 GPU admission and lifecycle probe

Add a standalone probe, not yet the browser renderer. It must:
- create an SDL window and SDL_GPU device;
- report the selected backend, adapter, formats, and capabilities;
- create and destroy a small texture, buffer, shader, and pipeline;
- present a single clear colour;
- handle resize, quit, missing adapter, and device failure;
- report memory before init, after init, after first frame, and after teardown.

Pin SDL3 version/source, checksum, licence, build options, and any local patches under DEPENDENCY_CONTRACT. Build offline. Disable unused SDL subsystems where possible.

**Stage 1 does not pass on a cross-compile alone.** It needs native runs on Windows, macOS, and Linux.

### Stage 2 — Hokka GPU HAL and geometry vertical slice

Implement the narrow Hokka GPU HAL and one SDL_GPU backend. Consume a small, deterministic Scene IR fixture and draw:
- solid rectangles;
- rounded rectangles;
- borders;
- clipping/scissors;
- opacity groups.

Do not add a second scene representation. Run the prototype CPU comparison in §6, including overlapping translucent shapes and thin clipped borders. Profile device and allocator overhead. Measure the cost of an exact compositing path separately if needed.

### Stage 3 — Images and text

Add image texture upload and eviction, then shared glyph rasterization/atlas upload and text drawing. Keep text shaping and layout in the existing engine. Validate glyph bounds, descenders, fractional positioning, clipping, and font fallback.

### Stage 4 — Damage integration

Connect the GPU surface to HokkaDamagePlan. Verify full repaint, no-op frame, insertion, deletion, movement, z-order changes, clipping, opacity groups, resize, DPR changes, invalid surface, and fallback threshold.

Enable integer scroll-copy only after the non-copy damage path passes the same differential suite. The analyzer's proof and judge remain separate from renderer changes.

### Stage 5 — Shell integration

Only after the probe and vertical slice pass, integrate SDL window/event handling into the modern desktop shells. Preserve native OS bridges for accessibility, IME, titlebar, Mica, drag regions, and dialogs. Keep the existing CPU path available at every stage.

### Stage 6 — Promotion decision

GPU-first becomes the modern desktop default only after all promotion gates below pass. Until then, it remains opt-in (--renderer gpu or an equivalent explicit setting) and CPU remains the default. If SDL3 fails its gates, keep the Hokka GPU HAL and evaluate a native backend without rewriting the renderer.

## Acceptance gates

A green build or a fast synthetic rectangle is insufficient. Every gate needs a committed reproduction command, raw output, machine/OS/GPU description, and a judge that is not weakened in the same change.

| Gate | Required evidence |
|---|---|
| Dependency | Pinned SDL3 source/version, checksum, licence, offline build, minimal enabled subsystems, no unreviewed patches |
| Native support | Native build and window/GPU smoke on Windows D3D12, macOS Metal, and Linux Vulkan |
| Correctness | Stage 6 pixel contract in §6 met for every implemented primitive on each host, with CPU diffs and reviewed evidence |
| Text | Identical glyph placement and bounds with bundled fonts, plus release goldens under the Stage 6 contract |
| Damage | Partial repaint matches a fresh full GPU redraw byte for byte on the same backend; full fallback is correct; invalid swapchain/device state never reuses stale pixels |
| Memory | Before/after idle and peak process memory plus GPU allocation reporting; compare the SDL3 path to the post-Foundation CPU baseline on the same machine |
| Lifecycle | Tab close and GPU shutdown release bounded resources; helper exit releases its resources and returns the parent to its measured baseline; in-process path is evaluated for retained driver memory |
| Latency | Meet the frozen Stage 0 budgets and report first paint, p50/p95/p99 frame times, scroll CPU time, resize, missed refreshes and present latency |
| Idle work | No submitted frames when the scene is unchanged; no GPU startup for semantic-only sessions |
| Failure | Missing device, unsupported feature, device loss, failed acquire/present, and allocation failure all fail closed to CPU or a documented unsupported state |

**Memory decision rule:** the GPU path must show its complete incremental cost, not just SDL's own heap. The existing 0.9.1 40 MiB GPU-helper gate is the initial comparison target for an idle, initialized GPU owner, not a claim that SDL3 will meet it. If SDL3 exceeds that target, the PR must record the attribution and choose among (a) helper isolation, (b) a tighter resource profile, or (c) keeping GPU rendering opt-in. No unexplained allocation is waived.

**Default-promotion rule:** all three modern desktop hosts must pass every applicable gate, including the frozen performance budgets. A platform not run is BLOCKED, never PASS. Portable/legacy hosts may continue using the CPU renderer.

## Explicit non-goals

- Replacing Goose, DOM, CSS, layout, Scene IR, or Semantic IR.
- Writing a JavaScript engine or a GPU driver.
- Importing Skia or WebRender as Hokka's renderer.
- Using SDL's high-level SDL_Renderer for page drawing.
- Reintroducing a second persistent display list or a general pixel cache.
- Enabling GPU work in semantic-only agent sessions.
- Removing the CPU renderer before the GPU path passes its gates.
- Claiming SDL3 is lower-memory than wgpu before comparable measurements exist.
- Shipping a new GPU renderer solely on the strength of a triangle demo or synthetic benchmark.

## Decision requested

Approve the 0.11 direction as a **staged SDL3 GPU renderer investigation**:

1. admit SDL3 under the repository's dependency contract;
2. build the cross-platform SDL3 GPU lifecycle probe;
3. implement Hokka's own renderer and narrow GPU HAL above SDL_GPU;
4. keep Scene IR and the Algebra of Damage authoritative;
5. retain CPU rendering until native correctness, memory, and lifecycle evidence justifies promotion.

This proposal changes no 0.9.1 implementation claim. The monograph's CPU_RENDERER decision is superseded only by a later, evidence-backed architecture decision after the acceptance gates pass.

## References

- [Hokka 0.9.1 monograph](../monograph.md), especially §10b, §11.6, and DEPENDENCY_CONTRACT.
- [The Algebra of Damage](https://ddawnlll.github.io/hokka-browser/blog/the-algebra-of-damage.html?lang=en).
- [Experiment 008 results](../research/rendering-008/RESULTS.md) and [Damage v2](../research/rendering-008/DAMAGE_V2.md).
- [SDL3 GPU API](https://wiki.libsdl.org/SDL3/CategoryGPU).
- [SDL3 GPU guide](https://wiki.libsdl.org/SDL3/README-gpu).
- [SDL3 GPU window claiming](https://wiki.libsdl.org/SDL3/SDL_ClaimWindowForGPUDevice).
- [SDL3 shadercross](https://github.com/libsdl-org/SDL_shadercross).
