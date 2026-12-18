# Hokka: The Browser That Knows How to Let Go

**Research monograph and architecture design document.**
Original monograph: Yusuf Ali Karaca (ddawnlll) · Date: 3 December 2026 · Version: 0.8.0 (architecture revision, 18 December 2026: one text geometry; builds on the 0.7.0 research revision of 7 December 2026: algebraic rendering, compiled composition, adaptive pipeline, and self-hosted UI) · Source repository (at the time of the original monograph): `quill-browser`

> **A resource-budgeted, scene-centred browser for the post-document web.**
>
> Hokka exists for a new browser architecture, not a new browser UI.

**What changed in 0.8.0 (18 December 2026): one text geometry**
- **Where text sits is decided once.** In the current tree, layout estimates the baseline as `0.75·em` plus half-leading, and each backend draws glyphs somewhere else: Cairo at `y + 0.90·em`, CoreText at `y + 0.92·em`, DirectWrite at the font's own ascent. None of them follows `line-height`. 0.8.0 makes the baseline an engine-owned value stored in the Scene IR (§10h).
- **Font metrics have one source.** A portable C reader parses `head`, `hhea`, `OS/2` and `post` from table bytes that each platform supplies. The same font yields the same metrics on every OS by construction, not by tuning (§10h).
- **Backends draw glyphs; they never place them.** The painter receives a face and a baseline origin. No backend computes text geometry from the font size (§10f, §10h).
- **Decorations are scene geometry.** Underline, overline and line-through rectangles come from font metrics, are snapped to device pixels once in `host/scene_painter.c` and are painted in CSS order through the existing rectangle primitive (§10h).
- **Verified like input.** Every shell must emit a byte-identical canonical paint trace for the same Scene IR, as `judges/input_trace` already requires for input (§12.1c, E24).
- **Status.** Design revision only; this change contains no implementation. Native DirectWrite decorations (#261) are an interim fix that TEXT_GEOMETRY supersedes.

**What changed in the 8 December 2026 architecture revision of 0.7.0: portable core and measured reuse**
- **One engine, many target binaries.** Modern and portable build profiles share the Goose core and semantic contracts. Runtime negotiation only selects capabilities actually compiled for a target (§4.2–§4.3).
- **Reuse correctness, invent efficiency.** Prefer maintained, standards-oriented portable C libraries for solved leaf problems. Lexbor Encoding is the first migration candidate (§10g).
- **Portability is a design requirement, not a support claim.** NetBSD, OpenBSD and Windows 95 are explicit porting targets. Legacy support begins with local HTML and a scalar framebuffer, not modern GPU, JS or secure web access (§4.3, E18).

**What changed in the 7 December 2026 revision of 0.7.0: The Algebra of Pixels**
- **Rendering is a mathematical program.** The Spatial Compositing Compiler (SCC) removes eligible intermediate surfaces; Algebraically Reduced SCC (AR-SCC) additionally simplifies the ordered compositing expression. Exact source-over semantics, isolated group opacity, conditional elimination, partial evaluation and ordered monoid reductions are specified in §10b.
- **Formal verification is no longer only a question.** Experiment 003 records a Lean 4.19.0 + Mathlib build and 23 audited declarations (no sorryAx or custom domain axioms). Proofs apply to a reference expression language over exact reals, not to the whole browser, C compiler, shader machine code, or IEEE-754 arithmetic.
- **Measured, not universal, gains.** Selected RGBA32Float fixtures show 1.95–2.30× lower GPU execution times against unreduced SCC; optimized tile-local execution is competitive. Fusion loses against optimized multipass at 1280×800 RGBA8. Dense parametric coefficients consume 125 MiB, so compact spatial representations remain research (§11.3).
- **Implementation status.** PRs #122 and #123 are merged; #114 is a historical open research PR. The opt-in macOS CPU AR-SCC plan is integrated; standalone Metal kernels are not the live presenter. Actual Scene IR is AoS; authoritative SoA, spatial incremental evaluation, portable GPU execution and numerical certification remain goals.
- **No silent correctness downgrade.** Capability fallback and cost-based execution may change how the same result is computed, not web-visible semantics. Any optional approximate rendering profile must be explicit, separately tested and excluded from exact-equivalence claims.

**What changed in 0.7.0: single-binary runtime fluidity, compiled composition, and self-hosted UI**
- **Single-binary runtime capability negotiation.** Hokka does not split into separate engines. Within each target-compatible build profile, a `hokka` binary probes available hardware at startup (~2 ms historical target) through a C vtable ABI (`hokka_backend.h`) and cascades down a deterministic waterfall: Tier 1 Modern GPU (`webgpu.h` via `wgpu-native` on Metal/DX12/Vulkan/DRM-KMS), Tier 2 Legacy GPU (OpenGL 2.1/3.3 or legacy DirectX batching), and Tier 3 Portable CPU Framebuffer (`dlopen`/`LoadLibrary` graceful failure into `PlutoVG`/`Pixman` + `stb_truetype.h` over `MiniFB`/`SDL2`/`SDL1.2`/`/dev/fb0`) (§4.2, §10b).
- **Compiled composition and equivalent fallback.** SCC/AR-SCC may fuse eligible pointwise effects, reduce expressions or materialize intermediate surfaces according to semantics and measured cost. Nonlocal filters require a separate implementation and correctness gate. SDF coverage, Dual Kawase blur, <0.2 ms at 4K and 60 FPS / ~25 MB CPU fallback are historical design candidates or targets, not demonstrated product capabilities (§10b).
- **Adaptive JavaScript engine tiering (`hokka_js_abi.h`).** DOM bindings are decoupled from engine internals behind a unified C ABI (`hokka_js_abi.h`): V8 (`libhokka_v8.a`, `WeakRef`/`FinalizationRegistry`, ES Modules, WASM) remains the default on 64-bit systems, while targets without V8 may use `--no-js`; QuickJS-ng remains a separately gated future candidate (§9.2c).
- **Self-hosted `Hokka UI` & thin platform shell.** Zero external GUI frameworks (no GPUI, Slint, Electron, GTK, or Qt). The platform layer only acquires a raw window handle/surface and input events (`Cocoa`, `Win32`, `Wayland/X11/DRM`, or `MiniFB`/`SDL`), while tabs, the `⌘L` command palette, the memory inspector, and settings are written in clean HTML/CSS/JS and rendered on Hokka's own `Scene IR` pipeline (§10f).

**What changed in 0.5.2: the language gate, and English**
- **Goose is confirmed as the core language, by measurement.** Two benchmark rounds compared Goose, Rust and C on the same browser-shaped workloads, on the same machine, with the same checksums [R6, R7] (§11.2).
  - **Speed:** Goose ran at 0.98–1.26× C, and beat or matched Rust on every workload.
  - **Memory:** Goose returned its memory to the OS (265 → 1 MiB). C and Rust, under macOS libmalloc, did not (337 → 337 MiB).
  - **Agents:** in the hard round (a Y8 dispatch engine with generational handles, compaction and re-entry), both the Goose and the Rust core compiled on the first attempt and produced identical trace hashes. The Goose core was shorter (324 vs 433 lines) and faster (696 vs 1089 ms).
  
  The question "should the core move to Rust?" is closed (§4, §14).
- **The build-time "wall" is a compiler bug, not a language property.** Goose compile time grows with the *number of exports*, not with code size. Profiling put 99.9% of the time in one name-uniquing function, `CodeGen::Unique()`. A fix has been drafted for upstream [61]. Until it lands, Hokka keeps its export surface narrow (§9.2, §11.2).
- **This document is now in English.** Earlier versions were written in Turkish. Section numbers are unchanged.
- **Stable citation tags.** Code cites the monograph by tag (`[M:Y8]`, `[M:E14]`, `[M:0.5.2§9.2]`). Coding rules for agents and humans live in `AGENTS.md` in the repository (Appendix A, §12.2).

**What changed in 0.5.1: one-way flow and the first evidence**
- **Y8 locked: Goose never calls the outside world; the outside world calls Goose.** The Goose specification makes it a runtime error for C, called from Goose, to call back into Goose before it returns [57]. So the 0.5.0 sketch, "Goose calls `qj_eval`, a getter re-enters Goose", cannot work. Control now flows in through a thin trampoline. Goose only returns data or *intents* (§1, §9.2).
- **Event dispatch is a state machine in Goose:** `begin / next / end / abort_to`. Nested dispatch, live listener lists, exceptions and forced termination all work correctly under this model (§9.2).
- **First evidence: the V0 smoke test passed on two platforms.**
  - Linux, with a C mock of V8.
  - Apple M3 Pro, with real `rusty_v8` (`v8 136.0.0`).
  
  Verified: nested dispatch, real `TerminateExecution`, the forbidden path being stopped, a ~14 ns JS→Goose call, and `trim_memory` on `root struct` fields (§11.1).
- **Fixes.**
  - WebGL/WebGPU pages no longer go to the borrowed engine automatically (Y2, §10b).
  - On the public internet, TLS comes from the platform (§10).
  - An exit criterion was added for the Rust toolchain (§9.6).
  - Minor inconsistencies in §2 and §3.4 were removed.

**What changed in 0.5.0: the execution architecture**
- **V8 was chosen.** A three-phase M3 Pro study [R1–R3] reversed the earlier JSC preference. QuickJS-ng, LibJS, JavaScriptCore, Bun and Deno are not the product's execution path. V8 is embedded as a standalone ECMAScript and WebAssembly engine, not as Chromium (§3, §9).
- **Optimising JIT.** Full JIT is the starting configuration. A Maglev top-tier profile competes in real-site tests. Neither is a mode switched per tab at runtime. Baseline-only is no longer a production candidate.
- **Hokka's execution control** goes through V8 memory-pressure notifications, heap statistics, termination and isolate lifetime. 1 GiB is not a JS heap limit. It is the browser's total CPU + GPU resource contract (§6).
- **One WASM engine for web content:** V8's own. The WAMR and Goose WASM interpreter roadmaps are dropped for the web path. Core mods are a separate question of authority and fuel (§8, §10a).
- **Hokka-native runtime.** Module loading, the event loop, microtask checkpoints, networking, Web IDL bindings and DOM lifetime belong to Hokka. Infrastructure starts lazily. Observable web semantics are never made lazy (§9).
- **Security re-assessed.** The old two-process multi-origin pool is only a controlled experiment base. Exposing Hokka to the untrusted internet requires a verified OS sandbox and site isolation. The V8 Sandbox is not a privacy or process boundary (§7).
- **Evidence boundary.** The three reports measure engines and synthetic embedding. They do not validate full Hokka, real sites, cross-platform builds or the total budget. Implementation milestones stay open (§11, §12, §16).

**0.4.0 (historical; its JS/WASM choice is superseded)**
- **0.3.0 was rejected.** 0.3.0 handed internet addresses to the system WebKit and confined the Hokka engine to bundled reading documents. That hid the complexity behind WebKit instead of removing it. 0.4.0 builds on 0.2.0 (§13).
- **Seven direction rules were locked** (§1):
  - never give up our own engine;
  - WebKit is never the foundation;
  - keep compatibility, but don't imitate Chromium's architecture;
  - use libraries, never hand over architectural control;
  - remove needless abstraction;
  - memory, CPU and GPU optimisation are core goals;
  - identity does not change for a one-month target.
- **Two IRs.** Drawing lives in the **Scene IR**, meaning in the **Semantic IR**. Both hang off the same DOM identity, but they have separate consumers, separate invalidation rules and separate lifetimes (§10b, §10d).
- **One needless layer is gone.** There is no separate display list; layout writes straight into the Scene IR (§10b).
- **SEO was designed in:** an SEO inspector, lab Web Vitals and a headless semantic mode, all reading from the Semantic IR (§10e).
- **The borrowed engine is no longer automatic.** The default engine is always Hokka. The system WebView opens only when the user explicitly asks for it on a tab, and it is not tied to the core (§10c).

**0.3.0 (rejected):** a WKWebView hybrid, with the native engine limited to bundled reading documents. The measurement corrections from its evidence audit were kept; its design decisions were not.

**0.2.0 (change of direction)**
- **Rendering was redefined** as GPU-first and scene-centred: display list → Scene IR → rendering-compiler passes → `webgpu.h` (§10b).
- **Judge architecture.** At a time when agents can write code around the clock, every subsystem merges only behind a judge that measures its correctness (§4a).
- **A per-tab escape hatch** opens sites the Hokka engine can't handle yet in the system WebView, under the same budget rules (§10c).
- **Two new locked principles:** I9 and I10.
- **Scope narrowed** to the "evergreen web" (§10).
- **Roadmap** became parallel lanes instead of a single queue; M1c was redefined (§12).
- **More rejections:** direct Vulkan, SDL3 GPU, Skia, a WPE WebKit base, and an in-frame hybrid renderer (§13).
- **External proposals processed.** Four proposal documents were reviewed; unverifiable claims are in §16.

**0.1.3 (in the repository, by an agent):** confirmed that TinyCC cannot run programs that start threads, so the core compiles with clang. Path A no longer depends on goose#63. Questions 1 and 5 in §14 closed.

**0.1.2:** processed counter-arguments from an external review.
- Generational handles became the decision for JS references (§5).
- The "on disk" state was redefined as a DOM sleep without JS (§6).
- The TinyCC thread-local storage limitation was added as a high-priority open question, with two exit paths for the mod system (§8).
- Added QuickJS speed evidence and a pluggable JS engine interface (§9).
- Added a zero-copy MSE video path (§10), a C callback bridge for libdatachannel (§10a) and a fallback plan for networking (§10).
- Noted the name collision.
- Unverifiable claims were moved to their own section (§16).

**0.1.1:** WebRTC and WebAssembly moved from rejected to in scope (§10a). At the time, WAMR was chosen for WASM and libdatachannel for WebRTC. The Goose WASM interpreter goal was retired for web content in 0.5.0. The "what we import, what we write" rule was defined.

> Simplicity is not a goal; it is the result of naturalness.
> Little code, few dependencies, low resource use. Only as much complexity as needed.

---

## Document status and how to read it

> **EVIDENCE-BOUND / PARTIALLY IMPLEMENTED.**
> - **Inherited measurements.** Parser, DOM and style measurements come from 0.4.0 (M0–M1b, §11).
> - **0.5.0 reports.** 0.5.0 added three external engine studies. They are reported M3 Pro experiments; they do not mean production Hokka code changed.
> - **0.5.1 smoke test.** The Goose–V8 boundary of one-way flow was verified by a smoke test on two platforms (§11.1). That does not mean the browser works.
> - **0.5.2 language benchmark.** Two benchmark rounds with shared sources and checksums settled the core language (§11.2).
> - **0.7.0 architecture specification.** Single-binary capability negotiation (`hokka_backend.h`), Halide-style compiled composition, adaptive JS tiering (`hokka_js_abi.h`), and self-hosted `Hokka UI` are `ARCH_DECISION`s whose latency, footprint, and frame-rate targets remain subject to I8 measurement.
> - **Portable-core revision (8 December 2026).** §4.3 and §10g are `ARCH_DECISION`s, not evidence of implemented Lexbor integration or verified legacy ports.
> - **Rendering experiments 001–003.** [R8]–[R10] record investigation, SCC and AR-SCC prototypes, formal audits and limitations (§11.3). They distinguish current native integration from experimental runners and design targets.
>
> It is **not yet proven** that Hokka uses less total memory than Chromium, Firefox or Ladybird. Design decisions, reported measurements and verified integrations are kept apart.

> **Name note.** The browser is now named Hokka. Its former name, "Quill", is also the name of a well-known BSD-3 rich-text editor published on npm as `quill` [27]. The original repository and package were named `quill-browser` to avoid confusion. Historical source links and artifact names are preserved for reproducibility.
>
> **Compiler pin (v0.1.0).** Hokka's official pinned compiler is **Goose `v2026.5`** (`toolchain/goose-version.txt`, verified via `toolchain/SHA256SUMS` and `scripts/install-goose.sh`). Historical V0 and Language Gate measurements in §11.1–§11.2 were recorded on earlier commits (`a4b796d` / `96bc6e2`) and remain preserved as historical provenance.

Every claim carries one of these labels:

| Label | Meaning |
|---|---|
| `LITERATURE` | A bounded claim supported by an external source |
| `DESIGN_INFERENCE` | A testable engineering inference |
| `PROVISIONAL` | A decision that can be reversed |
| `LOCKED` | A rule whose change would change the project's identity |
| `OPEN_QUESTION` | A question with no answer yet |
| `REJECTED` | An option left out of the first version |
| `UNVERIFIED` | An external claim not yet checked against a primary source |
| `REPO_EVIDENCE` | Code or records readable at a specific commit *(0.4.0)* |
| `EXPERIMENT_REPORT` | A reported local measurement (R1–R3, R8–R10); source artifacts may be inspected, but no independent rerun is implied |
| `ARCH_DECISION` | A direction chosen for the implementation line; implementation and acceptance tests may not exist yet |
| `V0_EVIDENCE` | A measurement run in the V0 smoke test, with shared sources (§11.1) *(0.5.1)* |
| `BENCH_EVIDENCE` | A measurement from the language benchmark, with shared sources and checksums (§11.2) *(0.5.2)* |

Historical section and reference numbers are kept. R1–R10 are project research records; numerical reference IDs remain stable. ARSC-R1–ARSC-R10 in §10b denote optimizer rules, not research-record IDs. One test passing never proves that another feature works.

---

## Summary

Modern browsers use a lot of memory. The usual explanations are about language: "they're written in C++", "JavaScript is slow". This monograph argues something else: **most browser memory comes from policy, not language.** What you keep, what you copy, what you preload, and what you never let go of.

Hokka is a browser designed on that thesis. It derives from one principle: **the default state is letting go.** That principle produces:
- an optimising JS engine chosen by measurement;
- tabs that live according to visibility;
- a total memory budget;
- a contiguous, indexed DOM;
- mods managed by Hokka.

Not using a JIT is not a principle; not doing needless work is.

**Goose** is the core language. Not because it is "the safest option", but because its question about memory is the same as Hokka's: *does memory have to be scattered?* *(0.5.2)* That choice is now backed by measurement as well as fit (§11.2).

**0.2.0 widened the thesis.** Like memory, the cost of drawing comes from policy: what is drawn, when it is drawn, and when the drawn pixels are released. Hokka holds web content not as a document but as a **scene**. The scene persists; pixels are disposable. HTML, CSS and the DOM stay, because Discord and YouTube need them. But the renderer doesn't know what HTML is. It knows geometry, text, textures, transforms and effects. **The web is an input format, not an architecture.**

0.2.0 also accepted a fact of its time: writing code with agents became cheap, but knowing what is correct did not. So Hokka's first engineering product is a **judge**: WPT, a Chrome oracle and the memory budget. With a judge in place the engine can be radical, because compatibility is measured. A per-tab escape hatch carries the sites the engine can't pass yet, and how often that hatch is used is measured too.

**0.4.0 completed the thesis.** A page is two things: how it looks and what it means. Hokka keeps them apart.
- The **Scene IR** tells the GPU what to draw.
- The **Semantic IR** tells what the page *is* to its readers: the screen reader, an agent, find-in-page, reader mode, and the developer who wants to know what search engines will see.

Both derive from the DOM, share the same generational identity, and are computed only when someone asks. A colour change does not regenerate meaning; an `aria-label` change does not regenerate pixels.

**0.5.0 extended the thesis to execution.** An engine with little code doesn't necessarily do little work at runtime. Three studies showed that:
- optimisation tiers lower the energy cost of some workloads;
- V8 can keep memory low under sustained object churn;
- embedding control APIs are decisive for Hokka.

Hokka does not rewrite an ECMAScript or WASM compiler; it uses V8. DOM, networking, scheduling, permissions, drawing and meaning stay Hokka's responsibility.

**0.5.1 drew the boundary.** The Goose stack is never lent out: Goose never calls V8, or any C function that could call back. The outside world (V8, AppKit, the GPU) calls Goose from outside, while the Goose stack is empty. Goose only says what should be done. This rule follows from Goose's nature, and was verified on real V8 by a smoke test.

**0.5.2 settled the language.** "Is Goose the right language, or just a beautiful one?" is a fair question to ask before M3. It was answered with numbers, not opinions:
- the same five browser-shaped workloads in C, Goose and Rust;
- then a hard, re-entrant dispatch engine written by an agent in Goose and in Rust.

Goose held its own on speed, won on memory release, and was no harder for an agent to write. The one scaling problem found, export-count-quadratic compile time, is a fixable compiler bug.

**0.7.0 unified deployment, compositing, and UI under the same thesis.** The target-native capability waterfall (§4.2–§4.3), adaptive JS ABI and self-hosted chrome are architecture decisions. The rendering research revision adds a concrete distinction: SCC compiles away eligible intermediate surfaces; AR-SCC compiles away eligible calculations. Its reference algebra has kernel-checked Lean proofs. Geometry, coverage, precision, hardware capabilities and measured resource costs still decide how to execute each region. The opt-in native CPU reduction path and independent Metal runner exist; the portable live GPU renderer is not complete (§10b, §11.3).

Wu wei is not running from hard problems; it is solving them without creating needless complexity. That is why Hokka writes its own browser engine, and does not hide the web behind somebody else's.

---

## Problem statement

### The wrong question

> "Which language should I write it in so the browser uses less RAM?"

This question assumes browser memory comes from the browser's own code. But as `LITERATURE` shows, pages themselves consume most of it: the JavaScript heap is typically a large share of total browser memory, often more than half [1]. Language only affects the engine's own data structures (DOM nodes, styles, layout boxes).

### Hokka's question

> "What **must** the browser keep? Can it let go of everything else, and do Discord and YouTube still work when it does?"

### Criteria for success and failure

Success is not a beautiful architecture diagram. Success shows up when memory, behavioural correctness, latency and security are measured together:

> **Memory contract:** with Discord + YouTube + 10 background tabs open, Hokka's total memory must stay below a set fraction of Chromium's measured value for the same scenario on the same machine.

- **Hokka target: 1 GiB = 1,024 MiB.** This is the CPU + GPU resource contract for the full product. We have not yet proven that we can put a hard limit on every hardware and OS allocation. Measurement uncertainty and temporary overruns are reported openly (§6).
- **The target ratio against Chromium is a separate `OPEN_QUESTION`.** E1 is re-run under the same site, security guarantees, resolution, network and lifecycle conditions.
- **Perceived load time must not get noticeably worse than Chromium.** The threshold is an `OPEN_QUESTION`.
- **Failure is information too.** If the indexed DOM fragments on pages that stay open for hours, like Discord, that is documented and the design changes. If an idea loses to measurement, the idea goes.

---

## 1. Constitution: Hokka's locked principles

The principles below are `LOCKED`. A proposal that changes one of them is not a new version but a new project.

| # | Principle | Meaning |
|---|---|---|
| **I1** | **The default state is letting go.** | Keeping something in memory needs a reason; letting go doesn't. |
| **I2** | **The only thing alive is what is visible.** | Only the foreground tab is fully live. Exceptions are marked explicitly. |
| **I3** | **Memory is a contract, not an outcome.** | The browser has a total budget, and the budget is visible to the user. |
| **I4** | **The fastest code is code that doesn't run.** | Ads, trackers and speculative loading never start. |
| **I5** | **RAM is a workspace, not a warehouse.** | Caches go to disk. RAM holds only what is in use right now. |
| **I6** | **Data is contiguous.** | Indices instead of pointers, arrays instead of scattered objects. |
| **I7** | **Personalisation is code.** | Mods, not extensions: they arrive as source and are compiled into the browser. |
| **I8** | **Every decision is measured.** | No complexity is permanent unless its contribution to the memory contract is measured. |
| **I9** | **The scene persists; pixels are disposable.** | The engine keeps what to draw, not drawn pixels. Off-screen textures are the first to go under memory pressure. *(0.2.0)* |
| **I10** | **Every subsystem has a judge.** | No subsystem merges without a judge measuring its correctness. A judge and its code never change in the same change. *(0.2.0)* |

> 0.2.0 note: "a proposal that changes a principle is a new project" applies to **changing** principles. I9 and I10 change no principle; they apply I1 to rendering and I8 to the agent era.

### Rendering corollary (0.7.0 research revision)

`ARCH_DECISION`: I3, I6, I8, I9, I10 and Y5 jointly imply a proof-aware renderer. The cheapest computation is the one whose absence can be justified. A rewrite must preserve the declared visual semantics and its preconditions; a proof over real numbers is not a proof of the C or GPU implementation. Every retained coefficient, tree node, program, atlas and tile must have an owner, an invalidation event and a measured budget. No optimization may claim a win from omitting required web behavior, disabling security or weakening judges. This is a rendering contract derived from existing locked principles, not a change to them (§10b).

### Text geometry corollary (0.8.0, 18 December 2026)

`ARCH_DECISION`: I6, I8, I10, Y5 and SHELL_CONTRACT imply that text geometry is engine data. Font metrics are read from one portable source, layout computes the baseline, and the portable painter computes decoration geometry. Platform backends select fonts, rasterize glyphs and supply table bytes; they never derive positions from a font size. Antialiasing and hinting stay platform-native; positions do not. This is a contract derived from existing locked principles, not a change to them (§10h).

### Portability and reuse corollary (0.7.0, 8 December 2026)

`ARCH_DECISION`: I3, I8, I10, Y1, Y4, Y5 and Y8 imply a portable core, bounded ownership and evidence-based reuse. Hokka owns the architecture, not every algorithm. Prefer mature leaf libraries to partial local implementations when they pass the semantic, resource and portability gates. C alone does not guarantee correctness, low memory or old-OS compatibility (§4.3, §10g).

### Direction rules (0.4.0)

`LOCKED`. With the rejection of 0.3.0, these rules bind *how* the principles are applied. Y1–Y7 date from 0.4.0, Y8 from 0.5.1. (*Y* is from the Turkish *yön*, "direction"; the tags are kept because code cites them.)

| | Rule | Binding meaning |
|---|---|---|
| **Y1** | **We never give up our own engine.** | HTML, CSS, DOM, layout, scene and semantics are Hokka's. The default engine is Hokka for every tab. |
| **Y2** | **WebKit is never the foundation.** | The borrowed engine is a removable shell feature, opened only at the user's request and not tied to the core (§10c). |
| **Y3** | **Modern web compatibility is kept; Chromium's architecture is not imitated.** | The judge compares behaviour (§4a); we don't copy internals. Decisions like process-per-site or a separate GPU process are made by measurement, for our own reasons. |
| **Y4** | **Use libraries; never hand over architectural control.** | V8, HarfBuzz, wgpu/Dawn, ANGLE and libdatachannel may be used. Data structures, lifetimes and scheduling stay in Hokka. We don't write our own JS engine. |
| **Y5** | **Needless abstraction is removed.** | No intermediate layer may store the same data twice. The separate display list is gone (§10b). The Semantic IR keeps its own record but doesn't copy DOM text (§10d). |
| **Y6** | **Memory, CPU and GPU optimisation are core goals.** | Every new structure shows its lifetime and its release event (I1); every optimisation is measured (I8). |
| **Y7** | **Identity does not change for a one-month target.** | A calendar can narrow scope; it cannot change the architecture. |
| **Y8** | **Goose never calls the outside world; the outside world calls Goose.** *(0.5.1)* | Goose uses `extern fn` only for leaf functions that are certain not to call back (HarfBuzz, hashing, pure computation). V8, AppKit, the GPU and OS events flow in through a trampoline; Goose returns intents. All decisions stay in Goose (§9.2). Evidence: V0 (§11.1), language benchmark round 2 (§11.2). |

> Wu wei is not running from hard problems. It is solving hard problems without creating needless complexity.

How the principles derive from each other:

```mermaid
flowchart TD
    I1["I1 · The default state is letting go"]
    I1 --> I2["I2 · Only what is visible is alive"]
    I1 --> I4["I4 · The fastest code doesn't run"]
    I1 --> I5["I5 · RAM is a workspace"]
    I1 --> I6["I6 · Data is contiguous"]
    I2 --> I3["I3 · Memory is a contract"]
    I5 --> I3
    I4 --> I7["I7 · Personalisation is code"]
    I3 --> I8["I8 · Every decision is measured"]
    I6 --> I8
    I7 --> I8
    I2 --> I9["I9 · The scene persists,<br/>pixels are disposable"]
    I5 --> I9
    I8 --> I10["I10 · Every subsystem<br/>has a judge"]
```

---

## 2. Where does the memory go?

Hokka's design starts from understanding where today's browsers spend memory. There are six layers:

```mermaid
flowchart TB
    subgraph PAGE["The page's decision · the browser can't shrink it"]
        A["1 · JavaScript heap<br/>React tree, chat history, caches"]
    end
    subgraph POLICY["The browser's policy · where Hokka fights"]
        direction LR
        B["2 · Security copies<br/>process per site"]
        C["3 · Execution<br/>bytecode, JIT code, GC space"]
        D["4 · Pixels<br/>decoded images, GPU, video"]
        E["5 · Speculation<br/>preloading, extensions"]
    end
    subgraph LANG["The engine's data · where language matters"]
        F["6 · DOM, style, layout"]
    end
    PAGE ~~~ POLICY ~~~ LANG
```

**Layer 1 is the page's own decision.** `LITERATURE`: in a garbage-collected heap, lowering the limit reduces memory but makes collection run more often. It is a trade-off [1]. The browser can't delete objects the page holds. It can only control the heap limit and the lifetime of background tabs.

**Layer 2 is security copies.** `LITERATURE`: after Spectre, Chrome's Site Isolation restricts each renderer process to the documents of one site, and puts cross-site iframes into separate processes [2]. Because tabs can't share data, the data structures needed for rendering are copied into every tab [3]. A cross-site iframe may need extra renderer resources. Process, site, isolate and frame don't map one-to-one. Security isolation is not pure waste (§7).

**Layer 3 is execution.** `EXPERIMENT_REPORT` [R1–R3]: bytecode, JIT code and compiler workspace cost memory. But better generated code can also reduce temporary objects and CPU cost. V8's compressed references and its generational, compacting GC showed an advantage in the churn test. That effect can't be causally attributed to one data structure: GC policy, allocator and compilation features change together. Turning the JIT off is not an automatic saving (§3).

**Layer 4 is pixels.** `DESIGN_INFERENCE`: a 4000×3000 photo decoded as RGBA takes 4000 × 3000 × 4 = 48 MB, even when it is shown as a 400-pixel thumbnail.

**Layer 5 is speculation.** `LITERATURE`: every extension starts a separate process, Chrome preloads pages aggressively, and many pages leak memory while they stay open [4].

**Conclusion** (`DESIGN_INFERENCE`): the core language matters most directly in the sixth layer. The embedded engine's data representation also affects the first and third. Most of Hokka's gain has to come from policy in layers 2–5. Goose's real contribution is in layer 6, and it matters there (see §5). *(0.5.2)* The language benchmark adds one more contribution that cuts across layers: Goose's data stacks grow in place and return pages to the OS on request, where the platform allocator kept freed memory dirty (§11.2).

---
## 3. Evidence audit: the engine and JIT decision

`ARCH_DECISION`: **V8 + optimising JIT + a Hokka-native host runtime.** Full JIT is the default for the first integration. A Maglev top-tier configuration is measured, and E3 decides between them. This supersedes 0.4.0's interpreter-only QuickJS-ng decision. *(0.7.0)* V8 remains the default 64-bit production engine, while QuickJS-ng remains a future candidate for targets without supported V8; the initial portable alternative is no-JS (§9.2c).

### 3.1. Method and limits of the three studies

R1, R2 and R3 were run on 1 December 2026 on an Apple M3 Pro (5P + 6E cores, 18 GiB unified RAM, macOS 26.1).
- **R1** tried system JSC, jsvu V8 16.1.1 and SpiderMonkey 162.0b4 in eight configurations. Execution numbers are the median of 1 warm-up + 5 runs. Physical footprint, RSS, CPU and energy counters were read through `proc_pid_rusage` and `waitid`.
- **R2–R3** embedded V8 through the Rust `v8` crate 136.0.0, and ran Bun 1.4.4 and Deno 2.0.4.

The CLI V8 and the embedded V8 are not the same version or build. The results are read as separate classes of experiment and are never merged into a single score.

- Physical footprint, RSS, virtual reservation and JS heap are different measures.
- 1,200 frames is not 20 seconds of real use at 60 Hz: the compressed loop in R2/R3 ran for about 0.12–0.23 s. Long-lived real sites are measured separately.
- Bun and Deno are full runtimes; d8 and jsc are engine shells. They are comparable on shared JS work, but they are not equivalent to finished browser infrastructure.
- R1–R3 are `EXPERIMENT_REPORT`s; their raw files were not re-run here.

### 3.2. Phase I: short workloads, JSC's first win

| Configuration | Geomean time (ms) | Geomean peak footprint (MiB) | Total energy (mJ) | 60 Hz power (mW) |
|---|---:|---:|---:|---:|
| JSC Full | 30.02 | 21.06 | 1,045.2 | 10.0 |
| JSC DFG | 31.57 | 18.41 | 1,203.3 | 8.2 |
| V8 Full | 36.49 | 11.40 | 1,425.4 | 13.8 |
| V8 Maglev | 38.83 | 10.88 | 1,597.3 | 15.6 |
| SpiderMonkey Full | 44.31 | 14.97 | 1,733.2 | 19.3 |
| JSC Baseline | 65.78 | 16.86 | 11,732.4 | 8.7 |
| V8 Baseline | 78.37 | 10.56 | 17,586.2 | 14.5 |
| SM Baseline | 84.22 | 14.83 | 10,332.4 | 18.7 |

Source: [R1], §2.
- JSC Full won the short tests.
- Baseline-only was roughly 34–64× slower on heavy computation.
- On the same test set, the total energy ratio was roughly 6–12×, mostly from heavy computation. Generalising that to battery life would be wrong.
- The geomean peak-memory difference between V8 Full and V8 Baseline was 0.84 MiB.

The payoff of an optimising JIT turned out to be a stronger argument than the small-engine idea.

In R1, JSC cost only 0.57 MiB per extra context group. In the 10-tab experiment it dropped from 42.34 → 11.13 → 2.80 MiB. That is a real advantage for a light tab lifecycle, and choosing V8 does not erase it.

### 3.3. Phase II: sustained allocation, the embedding API, and the reversal

| Configuration | Time (ms) | Median footprint (MiB) | Peak (MiB) | p99 frame work (ms) | Energy (mJ) |
|---|---:|---:|---:|---:|---:|
| JSC Full | 230.2 | 165.80 | 323.77 | 0.440 | 789.8 |
| JSC DFG | 163.1 | 143.58 | 317.72 | 0.220 | 782.5 |
| JSC Full, forceRAM 512M | 138.5 | 59.02 | 62.97 | 0.400 | 761.0 |
| JSC Full, gcMaxHeap 32M | 143.6 | 56.70 | 64.23 | 1.180 | 787.7 |
| V8 Full | 172.1 | 20.49 | 30.19 | 0.239 | 744.6 |
| V8 Maglev | 121.9 | 19.41 | 28.33 | 0.191 | 667.2 |
| V8 OptimizeForSize | 147.1 | 14.50 | 19.20 | 0.208 | 872.9 |

Source: [R2], experiment 11. The workload: 4,000 retained entities, 2,000 messages, a 250-message viewport and a VDOM of about 1,500 nodes.
- V8 Maglev's peak footprint was 91.25% lower than default JSC's.
- Against tuned JSC, the gap was about 2.2–2.3× (peak values).
- On this workload Maglev was good on CPU, memory and latency at once. Heavy computation and WASM favour Full.

**Why?**
- With 200k live objects, peaks were: JSC 30.67, V8 Full 26.58, V8 OptimizeForSize 22.80 MiB.
- In the fragmentation test, final footprints were: JSC 70.97, V8 Full 60.33, V8 OptimizeForSize 39.61 MiB.

Plausible mechanisms are V8's pointer compression, copying nursery and compacting GC [55]. The report explains the mechanisms, but the independent contribution of each was not measured with an ablation.

**Embedding was decisive.** R2's audit of the macOS SDK headers found that JSC's public C API lacks the controls Hokka needs:
- ES module loading;
- heap observation and limits;
- explicit microtasks;
- a watchdog;
- host GC tracing.

Binding to private SPI or C++ APIs raises distribution and maintenance cost. This does not mean JSC can't be embedded at all. It means the control surface Hokka wants is not complete in that C API. The corresponding V8 public APIs are documented [51].

| Embedded experiment (R2) | JSC | V8 |
|---|---:|---:|
| Create 50k wrappers | 6.45 ms | 14.31 ms |
| 1M native get/set | 63.81 ms | 44.38 ms |
| Bridge total energy | 404.8 mJ | 131.3 mJ |
| Bridge peak footprint | 8.13 MiB | 11.38 MiB |
| 10 separate VMs/isolates (light tabs) | 42.31 MiB | 86.59 MiB |
| 8 VMs/isolates released | 11.17 MiB | 40.06 MiB |
| All released | 2.77 MiB | 20.97 MiB |

V8 doesn't win every metric here. It is faster over a million calls, but has a larger fixed cost per light VM. Together, these two facts shape tab policy.

### 3.4. Phase III: Bun, Deno, and runtime Hokka control

| Workload | Bun | V8 Full | V8 Maglev | Deno Sandbox |
|---|---:|---:|---:|---:|
| Cold footprint (MiB) | 4.33 | 5.97 | 5.97 | 17.58 |
| SPA start-up peak (MiB) | 29.89 | 16.77 | 16.80 | 35.24 |
| VDOM peak (MiB) | 46.49 | 30.14 | 28.47 | 63.23 |
| VDOM median (MiB) | 38.42 | 19.98 | 23.82 | 43.07 |
| VDOM time (ms) | 156.4 | 125.3 | 140.6 | 170.5 |
| VDOM p99 (ms) | 0.494 | 0.197 | 0.218 | 0.347 |
| VDOM energy (mJ) | 790.2 | 730.3 | 652.4 | 845.2 |
| WASM time (ms) | 63.90 | 78.46 | 122.36 | 99.54 |
| WASM energy (mJ) | 199.0 | 465.7 | 634.7 | 495.1 |

Source: [R3], §1.
- **Bun** can be a low-memory, fast runtime on its own. In a separate R3 measurement, Bun peaked at 46.49 MiB against Apple JSC's 321.8 MiB. (Phase II's JSC Full peak was 323.77 MiB; the two are different runs.) We can't attribute that whole gap to mimalloc or to any single patch.
- **Ranking volatility.** Maglev won on time in Phase II, Full in Phase III. A ranking that flips on a workload with the same name needs more repetitions before a profile is chosen.

Bun was not eliminated on RAM alone. According to the report:
- it has no public embedding API;
- exposing Node/FFI/file-system authority directly to web content is unsafe;
- DOM/CSSOM and browser security algorithms are still missing.

Deno's capability model is more meaningful, but it doesn't give Hokka a ready browser host. Deno's snapshot cost can't be attributed entirely to eager APIs. The lesson from Bun is **start infrastructure lazily and keep resource lifetimes explicit**, not to carry the runtime.

### 3.5. How does V8 execute?

```mermaid
flowchart TD
    A[JS source] --> B[Ignition bytecode]
    B --> C[Sparkplug baseline machine code]
    C --> D[Maglev optimisation]
    D --> E[TurboFan top tier]
    E -.->|deopt if an assumption breaks| B
    D -.->|deopt| B
```

This conceptual pipeline doesn't mean every function goes through every stage; V8 chooses using feedback and heuristics. Full JIT doesn't mean compiling everything ahead of time. It means the optimising tiers are allowed. WASM tiering is separate.

`--maglev-as-top-tier` and `--optimize-for-size` are start-up flags, not Hokka's live tab profile. Requests like memory-saver/efficiency also appear in the current V8 API [51]. No architectural dependency is built on them until their existence and behaviour are measured in the pinned version.

The historical Edge and Apple Lockdown Mode data [5–10] are separate evidence of the security benefit of restricting the JIT; the new experiments don't refute them. The attack surface of the optimising JIT is managed by the OS sandbox, an up-to-date engine, site boundaries and security tests (§7). A hardened mode for users who want one may become a separate product decision later. It is not the default performance path.

> Less mechanism doesn't mean less work. Hokka saves on the code it doesn't run, and runs the code it must run efficiently.

---

## 4. Architecture

![Historical 0.7.0 single-binary architecture proposal](charts/architecture-0.7.0.jpg)

The historical illustration predates AR-SCC. The following diagram is the target architecture, not a claim that all tiers or self-hosted UI are implemented.

```mermaid
flowchart TB
    subgraph MOD["Mods · Goose source"]
        M1["Ad mod<br/>on_request"]
        M2["Key mod<br/>on_key"]
        M3["Theme mod<br/>on_page_ready"]
    end
    subgraph UI["Self-hosted Hokka UI · §10f"]
        U1["Tabs · ⌘L palette · Memory inspector · Settings<br/>HTML / CSS / JS on Scene IR"]
    end
    subgraph CORE["Hokka core · Goose"]
        C4["HTML and CSS parsers"]
        C1["Indexed DOM"]
        C2["Style and layout"]
        C6["Scene · Scene IR"]
        C8["Meaning · Semantic IR"]
        C7["Rendering compiler<br/>SCC / AR-SCC semantics + intents"]
        C3["Tab lifecycle"]
        C5["Hokka<br/>CPU + GPU"]
        C9["Hokka runtime<br/>Web API · modules · event loop"]
    end
    subgraph NET["Network · gslib (from M2)"]
        N1["HTTP, TLS, WebSocket, QUIC"]
    end
    subgraph C["C layer · hokka_js_abi.h & leaf libs"]
        X1["JS ABI · hokka_js_abi.h<br/>V8 where supported · --no-js · future candidate tier"]
        X2["Portable leaf libraries<br/>encoding · HarfBuzz · font/image decoders"]
        X4["libdatachannel<br/>WebRTC · loaded lazily"]
        X5["ANGLE<br/>WebGL · loaded lazily"]
    end
    P["Bounded frame plan · semantic checks<br/>Host execution selection"]
    J["Lean reference proofs · WPT · independent oracle<br/>build/test only"]
    C6 --> C7 --> P
    J -.-> C7
    subgraph GPU["Display & graphics · hokka_backend.h waterfall"]
        G1["Tier 1 · Modern GPU<br/>webgpu.h / wgpu-native"]
        G2["Tier 2 · Legacy GPU<br/>OpenGL 2.1/3.3 · Legacy DX"]
        G3["Tier 3 · CPU Framebuffer<br/>PlutoVG/Pixman + stb_truetype.h"]
    end
    subgraph ESC["Escape hatch · per tab"]
        W1["Borrowed engine<br/>WKWebView · WebView2 · WebKitGTK"]
    end
    OS["Thin OS shell · Cocoa · Win32 · Wayland/X11/DRM · MiniFB/SDL/fb0"]
    MOD -->|"compiled as one program"| CORE
    UI -->|"chrome document"| CORE
    CORE --> NET
    TR["Trampoline · C/Rust<br/>blind driver · Y8"] -->|"exports: hokka_step, DOM, dispatch"| CORE
    CORE -.->|"returns intents"| TR
    TR --> X1
    X1 -->|"bindings · exports"| CORE
    CORE -->|"extern fn"| C
    P -->|"host trampoline · C vtable"| GPU
    CORE -.->|"only if the user asks"| ESC
    C --> OS
    GPU --> OS
    NET --> OS
```

### 4.1. Ownership boundaries (0.5.0; updated 0.7.0)

| Layer | Owner | Data / authority held |
|---|---|---|
| Thin platform shell and separate broker | Hokka + `Cocoa` / `Win32` / `Wayland/X11/DRM` / `MiniFB`/`SDL` adapter | Raw window handles/surfaces, input events, user permissions, tab registry, profile data (zero external GUI frameworks) |
| Self-hosted `Hokka UI` *(0.7.0)* | Hokka HTML/CSS/JS chrome on `Scene IR` | Tabs, `⌘L` command palette, memory inspector, settings; privileged shell surface isolated from untrusted origins |
| Trampoline *(0.5.1)* | Thin C/Rust driver | No decisions. It carries out the intent Goose returns (run JS via `hokka_js_abi.h`, microtasks, backend submit, wait on OS) and cleans up dispatch on every exit path. |
| Content core | Goose | HTML/CSS, DOM, layout, document epoch, Scene IR, Semantic IR; encoding decision and input ownership (§10g) |
| Portable leaf dependencies | C ABI, independently gated | Standards-oriented decoding/shaping/codecs; bounded state, no host authority (§4.3) |
| Execution | `hokka_js_abi.h` (`V8` default where supported; `--no-js` portable; QuickJS-ng future candidate) | JS objects, bytecode, JIT (V8) / C99 interpreter (QuickJS-ng), Promises, WASM; no OS authority |
| Host runtime | Hokka | Web API behaviour, event loop, module fetch, bindings, origin checks |
| Network | Hokka/gslib or a platform adapter | Fetch policy, cookies, cache, TLS, connections; under broker control |
| Display & graphics | Hokka SCC/AR-SCC + backend bridge (target: `hokka_backend.h` tiers) + platform codecs | Transient frame plan, GPU/CPU resources and fence-retired lifetimes; current CPU CoreGraphics path and experimental Metal runner distinguished in §10b |
| Rendering correctness | Independent judges; Lean/Mathlib reference model at build/test time | Algebraic rule registry, proof and numerical obligations, WPT and unreduced reference comparison; no Lean runtime in shipping browser |

Same-origin policy, network and semantic access are bound through a central authority registry in the native shell; the renderer's own claims are not trusted. Neither V8 nor QuickJS-ng ever receives broker authority directly. The step from the Goose core to the C ABI is the one ownership boundary that keeps JS engine internals out of the rest of the project.

*(0.5.1)* The boundary has one direction: the outside world calls Goose's exports; Goose does not call the outside world (Y8, §9.2). The V0 and language measurements are historical evidence; current integration status for graphics is separately recorded in §10b. The complete ownership table remains an architectural target.

### 4.2. Target-native runtime fluidity ("Wu Wei" adaptive pipeline) (0.7.0)

`ARCH_DECISION` (revised 8 December 2026): **One core, not one universal executable.** A target-native `hokka` binary links only supported backends and adapts at startup via the C vtable ABI (`hokka_backend.h`). The ~2 ms probe is a historical, unverified target. Portable builds may contain only the scalar framebuffer path. The waterfall selects among available compiled capabilities:

1. **Tier 1 — Modern GPU Path:** `webgpu.h` (`wgpu-native`) targeting native Metal (macOS), DirectX 12 (Windows), and Vulkan / DRM-KMS (Linux).
2. **Tier 2 — Legacy GPU Path:** OpenGL 2.1 / 3.3 or legacy DirectX batching for older GPUs without Vulkan, Metal, or DX12.
3. **Tier 3 — Portable CPU Framebuffer Path (Zero-GPU / BSD / Legacy OS):** Falls back without crashing (`dlopen`/`LoadLibrary` graceful failure) to SIMD-accelerated or scalar C 2D rasterization (`PlutoVG` / `Pixman` + `stb_truetype.h`) blitting directly into a cross-platform raw framebuffer (`MiniFB` / `SDL2` / `SDL1.2` / `/dev/fb0`).

```mermaid
flowchart TD
    B["Target-native hokka binary · compiled capabilities"] --> P{"Modern GPU via dlopen/LoadLibrary?<br/>(Metal · DX12 · Vulkan/DRM-KMS)"}
    P -->|"yes"| T1["Tier 1 · webgpu.h (wgpu-native)<br/>direct / fused / tile / materialized"]
    P -->|"no"| P2{"Legacy GPU available?<br/>(OpenGL 2.1/3.3 · Legacy DX)"}
    P2 -->|"yes"| T2["Tier 2 · Legacy GPU batching"]
    P2 -->|"no (graceful fallback)"| T3["Tier 3 · CPU Framebuffer<br/>PlutoVG/Pixman + stb_truetype.h → MiniFB/SDL/fb0"]
```

All three proposed backend tiers sit behind the host ABI on the trampoline/leaf C side of the boundary. Hardware capability negotiation and per-region execution planning are separate decisions: availability of a GPU does not establish that fusion is cheapest. A backend must preserve the declared semantics or report unsupported behavior; no silent visual degradation. Startup probe and legacy targets remain unverified (§9.2, §10b).

### 4.3. Portable core and dependency contract (0.7.0, 8 December 2026)

`ARCH_DECISION` — **one core, many hosts; reuse correctness, invent efficiency, minimise ownership.**

A port changes the host, not HTML semantics or Hokka's authoritative data structures. Goose remains the core language (v2026.5 compiler pin). Portable C is preferred for leaf dependencies because it simplifies the existing ABI and avoids new mandatory language toolchains. Existing violations of the following boundaries are migration debt, not completed work.

```mermaid
flowchart TD
    H["Shared Goose core · DOM · HTML/CSS · layout · IRs · memory policy"]
    L["Portable C leaves · encoding · shaping · codecs · scalar math"]
    T["C ABI / Y8 trampoline"]
    P["Platform adapters · allocation · files · clock · input · display · network"]
    H -->|"non-reentrant leaf calls"| L
    T -->|"events / exports"| H
    H -.->|"intents"| T
    T --> P
    P --> M["Modern OS · GPU / V8 where supported"]
    P --> B["NetBSD / OpenBSD · target-native backend"]
    P --> W["Windows 95 candidate · Win32/GDI + scalar framebuffer"]
```

#### PORTABILITY — boundary rules

- Core algorithms must not depend directly on POSIX, Win32, Cocoa, DRM, dynamic loaders, system fonts or graphics APIs. OS-facing allocation, files, clocks, events, windows, display, networking and entropy belong to adapters; policies, scheduling, authority and budgets remain Hokka's.
- Preserve Y8: Goose calls only non-reentrant leaf functions. Callback-capable or OS-facing operations execute through the trampoline and return results/events. No second scheduler, retained scene tree, DOM or authority registry.
- Use explicit integer widths, checked size conversions, explicit byte order and defined alignment. Test 32/64-bit and little/big-endian independently; never assume SIMD, unaligned access or pointer width.
- Require a scalar CPU reference path, bounded viewport/band work and explicit lifetimes; SIMD is optional and compared against scalar output. No retained full-document surface. Capability selection is separate from SCC/AR-SCC cost selection; fallback cannot silently weaken exact semantics.
- Portable builds can omit unsupported threads, atomics, dynamic loaders, JS and GPU dependencies. Missing mandatory imports cannot be repaired by runtime probing. Unsupported features are explicit; never ship public-internet mode without §7.1 security gates.

#### Target profiles

| Profile | Capabilities | Verification |
|---|---|---|
| Modern | V8 and modern GPU where supported; available fallback backends | Native build, ABI, WPT, resource and security gates |
| Portable | Same Goose core, portable C leaves, scalar framebuffer, optional verified SIMD, initially no JS where V8 unavailable | Native/guest local HTML, rendering and encoding tests; no mandatory Rust/Cargo or modern GPU runtime |
| Legacy experiment | Portable profile on Windows 95; local documents and Win32/GDI presentation first | Actual Win95 guest/hardware run, toolchain/runtime/CRT/import checks, 32-bit ABI and multilingual scalar fixtures |

Linux, macOS and modern Windows remain modern targets. NetBSD and OpenBSD are explicit porting targets, not synonyms for 32-bit or obsolete systems. Modern features may be enabled there only when verified. Windows 95 is a portability stress target, not a promise of evergreen web access. No modern V8, WebGPU, TLS, sandbox or internet safety is presumed. Goose code generation and runtime/CRT compatibility remain open gates even if C libraries compile. A cross-build alone is not a port.

Profiles are configurations of the same engine, not forks. Retain V8 as the modern default; no new JS implementation is authorised here.

#### DEPENDENCY_CONTRACT — admission rules

| Criterion | Requirement |
|---|---|
| Correctness | Relevant standards, upstream maintenance and tests; independent fixtures/fuzzing |
| Language / ABI | Portable C preferred, C99 baseline and C89 where feasible; narrow C ABI, no new mandatory toolchain in portable builds |
| Portability | Verify compiler, CRT, imports, widths, endian/alignment and scalar baseline; no unconditional modern OS calls |
| Ownership | Caller-controlled or explicitly released buffers; bounded allocations and lifetimes; no hidden unbounded cache or mandatory background thread |
| Build | Pin source/version/checksum/licence/patches; offline reproducible build, only required modules, static linking where supported; unchanged vendor code is not rebuilt on every edit |
| Cost | Before/after idle RSS/PSS where available, private/peak memory, allocations, throughput, mapped/touched tables, binary size and clean/incremental build times |
| Security | Provenance, licence obligations, advisories, update path, malformed input and fail-closed behavior |

A larger archive does not prove higher RSS, and read-only tables are not free. Measure cold/warm working sets on equal workloads and charge all library resources to I3. Prefer upstream fixes to permanent forks. Do not import another browser under the guise of a leaf library.

Encoding, Unicode algorithms, shaping, TLS/cryptography and image codecs are reuse candidates. Hokka retains HTML/CSS/DOM ownership, layout, Scene/Semantic IR, lifecycle, rendering planner, Algebra of Pixels and authority policy. [NetSurf](https://www.netsurf-browser.org/) is a useful portable-frontend design reference, not an imported engine or proof of Win95 compatibility.

**Fonts on portable targets (0.8.0).** Font discovery on Linux and the BSDs goes through fontconfig, which is the same leaf on every one of them. Hard-coded distribution paths such as `/usr/share/fonts/truetype/...` are not a port: pkgsrc and ports install fonts elsewhere, and a missing face currently aborts at the first measured word. The Tier 3 `stb_truetype.h` path obtains metrics from the same TEXT_GEOMETRY reader as every other backend; otherwise the portable profile becomes another source of text geometry (§10h).

### Why Goose?

`LITERATURE` (the project's own statements) [11]:

- Goose has no heap. Every dynamic value lives on compiler-managed data stacks and is released when its scope ends. There is no allocator, garbage collector, reference counting or destructor.
- It is memory-safe. Without lifetime annotations or `unsafe` blocks, the compiler prevents references from outliving the data they point to. Array accesses are bounds-checked.
- It compiles to a single C file, can call C through `extern fn`, and contains an embedded TinyCC backend.
- The project's benchmark summary reports geomean peak memory about 1.95× lower than idiomatic C++ and about 1.25× lower than the best safe Rust.

`BENCH_EVIDENCE` *(0.5.2)*. The language gate tested these claims against Hokka-shaped work, rather than taking them on trust (§11.2):
- **Speed.** On five browser-core workloads Goose ran at 0.98–1.26× C. It was ahead of or level with Rust on every workload.
- **Memory release.** Goose returned 256 MiB to the OS after release. C and Rust, under macOS libmalloc, kept it dirty.
- **Agent writing.** In the hard round, an agent wrote the re-entrant dispatch core in Goose with zero compile errors on the first attempt. It was shorter and faster than the Rust version, with the same trace hash.

`OPEN_QUESTION` (known limits):
- **Goose is young** and has a single principal author (§14).
- **Whole-program compilation.** Goose compiles only the whole program at once.
- **Callbacks.** Goose doesn't support escaping closures or function pointers. *(0.5.2: to be re-verified against the current reference.)*
- **Compile time and exports.** Compile time is currently quadratic in the number of `export fn`s. The cause is a known compiler bug with a drafted fix [61] (§11.2).

These limits shape Hokka's design directly (see §5, §8 and §9.2).

### Why not Zig?

`REJECTED`: Zig's explicit allocators fit Hokka's arena design well, and its C interop is flawless. It was still rejected:

1. Goose's question ("does memory have to be scattered?") is Hokka's question.
2. In a project that will take years, liking the language is an engineering requirement.
3. The escape hatch already exists: because Goose compiles to C, any part that fights back can be written in C and moved back into Goose later.

### Why not Rust? *(0.5.2)*

`REJECTED`, by measurement rather than taste. Before M3, the question "should the core move to Rust?" was raised and tested. The arguments for Rust were:
- a mature compiler;
- tooling;
- broad agent training data.

The arguments against were not about safety; both languages are safe. Rust did not win any of the four questions of the language gate (§11.2):
- **Speed:** Goose was faster or equal.
- **Memory return:** Goose was better.
- **Build time:** linear in code size for both. Goose's export-count quadratic is a fixable bug.
- **Agent writing:** both compiled first time in the hard round.

Rust stays where it already is: an optional toolchain for the V8 binding layer, with its own exit criterion (§9.6). It does not replace the core.

---

## 4a. The judge architecture: engineering in the agent era

`LOCKED`: the application of I10. *(0.2.0)*

What slowed Ladybird down was human hours: CSS layout, Web API bindings and thousands of small behaviours. In 2026 this work can run in parallel with agents. That weakens the assumption that "we can't write the web platform from scratch" (`DESIGN_INFERENCE`). What doesn't change is this: **an agent doesn't know what is correct.** An agent without a judge produces code that looks plausible but is wrong.

`LITERATURE`: the Windfoil paper is a strong example (§10b). The author writes plainly that the algorithm's core formula was suggested by an LLM. The suggestion appeared in a setup where the model could test its ideas autonomously against an existing set of visual checks, performance measurements and numerical validators [33]. The agent found the radical idea because it had a judge.

**Conclusion:** Hokka's first engineering product is not the engine. It is the judge.

### Judges

For rendering, proof and execution evidence are complementary. Lean checks the exact reference semantics and permitted rewrites; independent tests must check geometry/preconditions, numerical error, backend lowering and full-image output against an unreduced oracle. A test that evaluates the same already-reduced plan on CPU and GPU does not establish rewrite soundness. Keep the proof/manifest gate and implementation changes independently reviewed (I10); see §10b and §11.3.

| Judge | What it measures | Lane | Status |
|---|---|---|---|
| html5lib tokenizer, WPT tree-construction | Parser correctness | K1 | In the repo |
| css-parsing-tests | CSS parser correctness | K2 | In the repo |
| **WPT** [42] | Standard behaviour | K1, K2, K4, K6 | Partial; full runner in H0 |
| **Chrome oracle** | Computed style, layout boxes, pixel diff | K2, K3 | `compare_chrome.py` started |
| **Budget gate** | Physical footprint, RSS, GPU, JS heap, uncertainty, idle CPU | All | H0 |
| **Execution judge** | Test262, WPT event loop/DOM, GC lifetime, host fuzzing, runaways, limits | K4, K7 | H0/M3 |
| **Security gate** | OS sandbox, origin IPC, JIT build, worker/iframe boundaries | K4, K5, K7 | Before internet exposure |
| **Frame time** | p50 / p99 frame time, scrolling, idle frame count | K3 | H0 |
| **Site report card** | Real-site scenarios: login, messaging, video, scrolling | All | H0; warns the user, never picks the engine (§10c) |
| **Semantic oracle** *(0.4.0)* | Accessibility tree and extracted meta/link set, compared with headless Chrome | K8 | H0 |
| **Language gate** *(0.5.2)* | Same workloads and checksums in Goose/Rust/C; agent attempt log | Core | Passed (§11.2); re-run on compiler upgrades |
| **Text geometry** *(0.8.0)* | Font metrics against table golden values; canonical paint trace identical on every shell; no font-size arithmetic in platform draw code | K2, K3, K7 | Proposed (§10h, §12.1c) |

### Lanes and contracts

The agent fleet is divided into lanes. Lanes connect to each other only through **contracts**, so many agents can work at once without trampling each other.

```mermaid
flowchart LR
    K1["K1 · Parse + DOM"] -->|"DOM API"| K2["K2 · Style + Layout"]
    K1 -->|"DOM API"| K4["K4 · JS + Web API bindings"]
    K2 -->|"Scene IR writes"| K3["K3 · Scene + Render"]
    K2 -->|"style + DOM identity"| K8["K8 · Semantics: AX, agents, SEO"]
    K5["K5 · Network"] -->|"Fetch interface"| K1
    K6["K6 · Media, WASM, WebRTC"] -->|"Surface / texture"| K3
    K7["K7 · Shell: UI, lifecycle,<br/>mods, escape hatch"] -->|"Tab API"| K1
    K4 -->|"Engine interface"| K6
```

### Rules

`PROVISIONAL` (0.2.0):

1. **Ratchet.** A change that lowers a judge's score doesn't merge. Scores only go up.
2. **A judge and its code change separately.** Expected test results can't be edited in the same change as the code. Adding to an XFAIL list needs human approval.
3. **The unseen set.** A set of sites the agents have never seen is kept and measured weekly. It is the only honest defence against code that memorises its judge (Goodhart's law).
4. **Contract changes need human approval.** The human's real job is not writing code but approving contracts and judges, and making decisions.
5. **Every lane comes with its budget.** If the memory or time budget is exceeded, the gate is red.
6. **Every lane follows `AGENTS.md`.** *(0.5.2)* File headers, function comments, `[M:…]` citations and the Ponytail ladder (Appendix A).

### Simplification (v0.6.3)

`LOCKED` (0.6.3): Hokka does not carry its own agent coordination. The judge-queue coordinator, release planner, merge guard, issue-dedupe planner, manifest validator and Pi adapter were retired. Agent orchestration belongs to OpenCode, source control to git, issues to GitHub, and project memory to AvenoxBeyin. The judges that remain are the ones that test the browser: WPT and regression runners, the html5lib and CSS parsing tests, the screenshot comparison in `judges/discovery.py`, and the memory and performance judges. The lanes above describe how the work is divided; they are not running infrastructure. Releases are verified locally with `make test` and published by hand.

### Costs

- **The oracle isn't perfect.** The Chrome oracle counts Chrome's bugs as correct too. Where the spec and Chrome disagree, WPT takes precedence.
- **Pixel comparison is noisy.** Because of font rasterisation and anti-aliasing differences, comparison is thresholded and regional.
- **The judge is code too.** It needs maintenance; the infrastructure is itself a lane (H0).

---
## 5. Memory model: the indexed DOM

This section is the reason to believe in Goose.

### A classic engine vs Hokka

```mermaid
flowchart TB
    subgraph CLASSIC["Classic engine · scattered heap"]
        direction TB
        k1(("node")) -->|"8 bytes"| k2(("node"))
        k2 -->|"8 bytes"| k3(("node"))
        k1 -->|"8 bytes"| k4(("node"))
        k4 -->|"8 bytes"| k5(("node"))
    end
    subgraph HOKKA["Hokka · one contiguous array"]
        direction LR
        q0["0"] --- q1["1"] --- q2["2"] --- q3["3"] --- q4["4"] --- q5["5"]
    end
    CLASSIC ~~~ HOKKA
```

| Property | Classic engine | Hokka |
|---|---|---|
| Where a node lives | Somewhere random in the heap | A slot in an array |
| Link size | 8-byte pointer | 4-byte index (`u32`) |
| Allocations | One per node | One per document |
| CPU cache | The next node is far away | The next node is next door |
| When the page closes | Nodes are freed one by one | The array goes in one move |

`DESIGN_INFERENCE`: this model fits Goose's nature. Goose works by the rule "at most one growable value per data stack" [11]. All of a document's nodes form one growable array.

### Node layout

```text
Node (target: 32 bytes)
┌──────────┬──────────┬──────────┬──────────┬──────────┬──────────┐
│ parent   │ first    │ next     │ tag      │ style    │ text/    │
│ u32      │ child u32│ sibl u32 │ u16      │ u32      │ attr u32 │
└──────────┴──────────┴──────────┴──────────┴──────────┴──────────┘
  Strings live in a separate interned pool; styles in a shared table.
```

`PROVISIONAL`: the target is 32 bytes per node. Tag and attribute names are interned. Elements with the same computed style share one style record.

### Compact data representation

`DESIGN_INFERENCE`: minimize persistent record widths, not the machine word size. Keep 32-bit tree indices, text offsets and lengths, and the existing 64-bit generational handle across the JS/native boundary (§5.1). Use 8- or 16-bit fields only when the complete value domain fits, including sentinels. Do not impose a 65,535-node or 64 KiB text limit. Avoid dual-width DOM storage unless representative measurements justify the extra complexity.

Measure actual generated record sizes and alignment for Node, Slot, Attr, Style and SceneItem with the pinned Goose compiler. Measure live versus retained array bytes, allocation growth, peak RSS and mutation/layout time before proposing narrower fields. Reuse existing contiguous storage first: extend an attribute range in place when it owns the array tail, relocate only when necessary. Reclaim abandoned attribute and text ranges only after auditing all offset owners and live references; do not invalidate detached nodes, JS wrappers or derived IR. Smaller theoretical records are not proof of lower RSS.

### The real hard problem: long-lived pages

A Discord tab stays open for hours and keeps adding and removing nodes. If the array isn't kept clean, holes pile up.

```mermaid
flowchart LR
    A["A node is removed"] --> B["Its index goes on the free list"]
    B --> C["A new node is taken from the free list"]
    C --> D{"Hole ratio<br/>over threshold?"}
    D -->|"no"| A
    D -->|"yes, while the tab is idle"| E["Compaction<br/>repack the array,<br/>update indices"]
    E --> A
```

### JS references: generational handles

`PROVISIONAL` (0.1.2): the JS side refers to a DOM node not by a raw array index but by a 64-bit **generational handle**. This is a solved technique, widely used in game-engine ECS systems and in arena libraries such as Rust's SlotMap.

```text
JS wrapper (V8 internal fields)           Stable slot table              Contiguous DOM array
┌──────────────────────────────┐        ┌────────┬────────────┐       ┌───┬───┬───┬───┐
│ slot_id: u32 │ generation: u32│ ─────▶ │ gen    │ dense_index│ ────▶ │ 0 │ 1 │ 2 │ 3 │
└──────────────────────────────┘        └────────┴────────────┘       └───┴───┴───┴───┘
```

```mermaid
flowchart LR
    A["Compaction<br/>node 7 moved to 3"] --> B["One 4-byte update<br/>in slot_to_dense"]
    B --> C["JS objects<br/>are never touched"]
    D["A removed node's slot<br/>is reused"] --> E["generation increments"]
    E --> F["Old handle<br/>generation mismatch → invalid"]
```

- During compaction only the target index in the table changes; JS objects stay as they are.
- The ABA bug, where a new node lands in a removed node's slot, is caught by comparing generations.
- The cost is one indirection on every JS→DOM access. E2 measures it.
- *(0.5.2)* `BENCH_EVIDENCE`: round 2 of the language benchmark implemented exactly this `Slot { gen, dense }` indirection with compaction, in both Goose and Rust. Over 50,000 dispatches with periodic compaction, the two cores agreed on every stale-handle return (42,443) and every compacted node (6,091) (§11.2).

`REJECTED`: moving only the nodes that have no JS reference. On pages like Discord, the share of nodes held by JS can be high, and the array would still fragment.

**Detaching and killing are separate operations (0.4.0).** `REPO_EVIDENCE`: today's `remove_subtree` walks the descendants, bumps slot generations and puts records on the free list [43]. But on the web, `removeChild` only **detaches** a node from the tree: the page can keep holding, reading and re-inserting the same object [44].

`PROVISIONAL`: before M3, the two operations are split:
- `unlink`: the node and its subtree leave the tree; identity and generation are kept.
- `destroy`: the node's life ends. Only for nodes held by no JS wrapper, live collection, pending mutation record or event listener.

A generation only catches access to the wrong object; it doesn't protect an object that has the right to live. V8 bindings don't attach to the DOM until this split is in place.

### 5.1. V8 wrapper lifetime and two-way reachability (0.5.0)

`ARCH_DECISION`: a wrapper carries slot + generation + the document/realm authority context. Two 32-bit internal fields, or an equivalent safe V8 representation, are verified in M3. Using V8's compressed pointer as a native pointer is forbidden. Every access checks the right document, generation, type and authority. If a slot's counter overflows, the slot is retired; it never wraps onto the wrong object.

- **Identity.** Within one realm, a live DOM object keeps its JS identity (`node === node`). The wrapper cache is weak; the cache alone never grants the right to live. Cross-realm access follows origin and Web IDL rules.
- **What stays alive.** Nodes detached from the tree but held by JS live on. So do event listeners, live collections, observer records and pending tasks. A wrapper being collected does not by itself destroy the native node.
- **Cycles.** The cycle native listener → JS callback → DOM wrapper → native node needs cross-heap tracing.
  - V8 `CppHeap`/`TracedReference` is a candidate. It doesn't trace the Goose array automatically.
  - K4 proves a solution with a small reachability prototype and weak-reference cleanup.
  - Until a production design is proven, holding `Persistent`s as unbounded strong roots is forbidden.
- **Finalizers** only produce a cleanup record. During GC there is no re-entrant DOM change and no JS call. The real cleanup runs on the document's thread, re-checking the generation.
- **External allocations.** All native-side external allocations are registered with Hokka. Reporting external memory to V8 can steer its GC, but native resource lifetime is never handed to V8.

**Acceptance:** detach/reinsert, adopt/import node, wrapper identity, listener cycles, MutationObserver, detached subtrees, navigation, GC + compaction, and stale-callback tests. R2's 50k-wrapper / 1M get-set prototype is throughput evidence. It is not evidence of Web IDL semantics or GC-cycle correctness.

---

## 6. Tab lifecycle and Hokka

`LOCKED`: I1, I2, I3, I5, I9. Tab state manages the JS heap, network work, the native DOM and GPU surfaces together. A tab being invisible doesn't mean we can safely destroy all its state.

```mermaid
stateDiagram-v2
    [*] --> Active
    Active --> Frozen: invisible / eligible
    Active --> KeepAlive: allowed background work
    KeepAlive --> Active: visible
    KeepAlive --> Frozen: permission ended
    Frozen --> Active: return
    Frozen --> OnDisk: budget / safe release
    OnDisk --> Active: rebuild
    OnDisk --> Discarded: snapshot deleted
    Discarded --> Active: navigate again
```

| State | JS | Native state | GPU / network |
|---|---|---|---|
| Active | Context + isolate running | DOM, needed style/layout, Semantic IR if it has a consumer | Visible surfaces; network allowed |
| Keep alive | Limited scheduling; valid permission | DOM and JS heap | Video/audio/RTC exception; needless pixels go |
| Frozen | Context and heap kept; no page tasks run | DOM + observable state kept | Reproducible surfaces/caches go; network tasks stop per policy |
| On disk | No isolate/context; live JS doesn't continue | Versioned, bounded snapshot on disk | No GPU; page network work cancelled |
| Discarded | None | URL, title, permitted session history | None |

**Constraints.**
- **Freezing isn't zero CPU.** The browser event loop and V8's background JIT/GC work are different things. A frozen page doesn't guarantee that all of the engine's work drops to zero at that moment. Thread CPU time is measured.
- **Discarding has consequences.** Discarding active audio, RTC, a download, a login form, a payment, a file upload, Web Locks or explicit user protection all cost something.
- **User protection is not licence to exceed the budget.** Hokka explains the state and asks for an explicit decision; loss never happens silently.
- **Non-document work** like a permitted service worker has its own owner and budget. If it isn't implemented in the first version, that is shown openly.

### 6.1. Isolates, realms and lifecycle

`ARCH_DECISION`: the simple starting policy is an independent isolate for every live top-level document/tab. The required site/origin process boundaries come from §7.
- An isolate is a V8 heap; a `Context` is a JS global/realm. Neither maps one-to-one to a tab, document, origin or process.
- The semantics of same-origin iframes, openers, workers and navigation set the details of that mapping. Synchronous web behaviours are verified with WPT.
- One isolate may need several realms. Tab ownership, document epoch and realm ID are kept explicit.

**R2's light-tab experiment:**
- 10 isolates: 86.59 MiB footprint.
- After disposing eight of them: 40.06 MiB.
- After disposing all: 20.97 MiB.
- A shared isolate went 71.26 → 61.79 → 17.97 MiB.

Per-isolate cost, reclamation and user latency are measured together.

R3 suggested a separate isolate for the active tab and a shared one for frozen/KeepAlive tabs. That model is **not applied directly**: a live JS heap/context can't be moved to another isolate, and freeze/unfreeze has to happen without losing state. A shared isolate can only be set up from the start, for a suitable single security group, with correct web behaviour. Different security domains are never merged to save RAM. This is the next experiment, not a mandatory product design.

Dispose protocol:
1. Close acceptance of new tasks; invalidate the document epoch; cancel IO/worker callbacks.
2. Write permitted snapshot/session state within budget. If that fails, explicitly choose Discarded behaviour.
3. Stop V8 execution; wait for stack unwinding and host calls to finish on the relevant thread. An endless native call needs a separate watchdog and, if necessary, process termination.
4. Release global/persistent handles, the module registry, callbacks and external backing-store roots; dispose the context/isolate.
5. Release DOM, style, scene, semantic records and GPU surfaces after their fences. The broker rejects IPC that arrives for the old epoch.
6. Re-measure allocation counters and the OS footprint. Don't count a `dispose` call as physical memory returned.

### 6.2. On disk: the image is a contract; JS means navigating again

A live JS heap (closures, Promises, host references, JIT state, workers) is never turned into a general-purpose disk session. V8 startup snapshots, code cache and structured clone are not equivalent to this problem. 0.4.0's JS-free DOM sleep is kept, but restore is defined to be safe and observable.

```mermaid
sequenceDiagram
    participant U as User
    participant Q as Hokka
    participant D as Disk
    participant V as New V8 isolate
    Q->>D: Permitted snapshot / URL / scroll
    Q->>Q: Release document and isolate
    U->>Q: Return to the tab
    D->>Q: Bounded, versioned inert view
    Q->>U: Old view · interaction off
    Q->>V: New document and normal navigation
    V->>Q: First safe interactive state
    Q->>U: New view, valid scroll restored
```

The default candidate is an inert snapshot + normal re-navigation; the old DOM is never handed straight to new JS.
- **Fresh identity.** While the page is rebuilt, DOM identity, origin and security state are all new.
- **History rules.** POST resubmission, idempotency, logins, forms and user input follow browser history rules.
- **What may be stored.** Form values are kept only for permitted types. Passwords, payments, tokens and secret sessions never enter the snapshot.
- **Data on disk** must be tied to origin/profile, length-checked, versioned, and covered by a secure deletion policy.
- **Honesty.** The user can see that the old view is not current.

E4 measures snapshot cost and time-to-interactive separately. A real BFCache is a separate optimisation that needs compatibility with the Frozen state, which keeps live state; On disk is not BFCache.

### 6.3. The 1 GiB resource ledger

`ARCH_DECISION`: Hokka is a total contract of 1,024 MiB. It is not a V8 old-space flag. A single ledger combines the allocations its sub-owners can account for with OS observation; the same physical page is never counted twice.

| Area | Tracked |
|---|---|
| JS | Heap used/total, JIT code/metadata, V8 external allocations, backing stores/WASM, workers, process overhead |
| Core | DOM/style/layout/both IRs, buffers, parser, mods, native allocator capacity |
| CPU media/network | Decode buffers, TLS, socket buffers, caches, fonts, audio, IPC |
| GPU | Textures, buffers, surfaces, transient passes, resources awaiting fences, video imports, coefficient textures and tile-local backing where observable |
| Rendering compiler | Authoritative Scene IR capacity (core-owned, counted once), transient frame plans, region indices, symbolic coefficients, reduction trees, cache residency and invalidation metadata |
| Shell and broker | UI, services, per-process base costs, the borrowed engine and its child processes |

The conceptual formula is `B = P_private + P_shared_unique + G_not_in_P + external_unobserved_estimate`.
- **P** is the platform-specific physical footprint observation.
- **G** is GPU allocation known not to be inside P. On unified-memory devices, GPU and video surfaces may already be included in the physical CPU count.
- **Uncertainty.** When sharing identity or the measurement class is unknown, the uncertainty is written separately, and the conservative upper estimate is used at the acceptance gate.
- **Metrics are not interchangeable.** A virtual address cage or reservation is not physical RAM. RSS, private/physical footprint, commit, GPU allocation and peak go into the same table as different columns. Windows working set/commit, Linux PSS/smaps and macOS phys_footprint are never compared as if they were equal.

`DESIGN_INFERENCE`: admission before allocation, accounting after allocation, and OS pressure events are all needed together.
- Independent of the JS heap limit, these sizes are bounded with checked arithmetic: ArrayBuffer/WASM linear memory, network bodies, GPU textures, surfaces and decoders.
- Running OS and driver allocations can't always be known in advance, so the 1 GiB target needs a reserve and fail-closed admission.

Suggested initial policy thresholds (not a measured product setting):

| Hokka level | Initial threshold | Action |
|---|---|---|
| Normal | <70% (716.8 MiB) | Normal scheduling; release invisible resources with no consumer |
| Elevated | 70–85% | No new speculation; trim caches/textures; limit background admission; V8 Moderate if needed |
| Critical | ≥85% (870.4 MiB) | V8 Critical; move an eligible frozen tab to disk/discarded; defer or refuse large new allocations |
| Limit | 1,024 MiB target | Safety/active-work reserve; cut the owner growing out of control, admit no new load; report the overrun and its cause |

The percentages are a starting point for experiments and may change with measurement. Rendering admission must include live output, scratch, retained data, staging, in-flight resources and driver reserve. A reduction of operation count is not a reduction in physical memory; distinguish logical bytes requested, process physical-footprint delta, and peak live allocations (§10b, §11.3).
- **Avoiding GC storms.** Hysteresis, cooldown and a recovery interval prevent them; E14 sets their durations.
- **GC on the active tab** isn't the last resort, but it is bound by the latency/energy budget.
- **LRU isn't the only measure.** Rebuild cost, user protection, origin and background work are all considered.
- **Exceptions** need their own budget and reason.
- **No double counting.** Budget-class limits and the total limit never count the same memory twice.

### 6.4. Evidence of live V8 control

| Native V8, 1,200 frames (R3) | Final footprint (MiB) | Peak (MiB) | Heap used / total (MiB) | Energy (mJ) |
|---|---:|---:|---:|---:|
| Default | 50.26 | 50.26 | 16.17 / 39.84 | 650.4 |
| Moderate, every 200 frames | 19.56 | 34.08 | 5.52 / 9.59 | 918.9 |
| Critical, every 200 frames | 18.73 | 35.06 | 5.57 / 7.59 | 899.9 |
| Static optimize-for-size | 22.92 | 25.01 | 12.30 / 18.33 | 1,659.3 |

What the table shows:
- Final footprint fell by 62.7%; **peak** footprint fell by 30.2% under Critical.
- Energy was about 38% above normal, and about 46% below static optimize-for-size.
- So real pressure notifications are event-triggered; forcing them every 200 frames is not a product policy.

The near-heap-limit callback, with a 32 MiB heap target, fired around 29 MiB and terminated in 15.77 ms (R2).
- One experiment doesn't prove that every OOM path is caught.
- When needed, the callback uses a controlled reserve. Native OOM, backing stores, the JIT and process crashes need separate limits.
- Termination, error cleanup, the semantics of the cancelled operation, and page reload are each tested separately.

What the user sees:
- total, reserve and uncertainty;
- an explainable cost per tab;
- why a tab was frozen or discarded;
- keep-alive exceptions;
- time to return.

An estimated per-tab share of shared cost is never shown as if it were exact.

---

## 7. Process model: the cost, guarantee and limit of isolation

0.4.0 proposed two fixed content processes: sensitive and general. R2/R3 examined the cost of that prototype.

**0.5.0 security correction:** the two-process multi-origin model is a hypothesis for controlled testing. The V8 Sandbox existing doesn't prove that unrelated sites can safely share a process. The acceptance boundary for a product exposed to the internet is the OS sandbox and appropriate site isolation. A fixed count of two processes is not part of the constitution.

`ARCH_DECISION` (a security-focused revision proposal):

```mermaid
flowchart TB
    UI[Native shell / Hokka / privileged broker]
    N[Network and profile broker]
    A[OS sandboxed renderer A · site A]
    B[OS sandboxed renderer B · site B]
    G[GPU / media isolation boundary]
    UI -->|validated IPC| A
    UI -->|validated IPC| B
    UI --> N
    A -->|origin checked requests| N
    B -->|origin checked requests| N
    A -->|validated render commands| G
    B -->|validated render commands| G
```

- **Privileged broker:** decides profile, file picker, permissions, credentials, network and user gestures. A renderer's own claim of origin/site identity is never taken as proof; the broker binds to the connection's authority and the navigation epoch.
- **OS-sandboxed content worker:** runs code that processes hostile input (HTML/CSS/JS/the native bridge). Access is denied by default: no free file system, no child processes, no general FFI, no keychain, no raw network. The native bridge and the GPU/codec boundaries are inside the same threat model.
- **Site and origin are different concepts.** Site-based process boundaries are applied separately from origin-based DOM, storage, CORS and permission checks. Cross-site iframes, COOP/COEP, agent clusters and opaque origins need dedicated tests. Being a different origin under the same site never grants automatic DOM access.
- **A V8 isolate/context is a JS heap/realm boundary, not a security sandbox.** The V8 Sandbox tries to limit the impact of in-process memory corruption; it doesn't keep all process data confidential [52]. The build's sandbox/pointer-compression options are proven per platform, never assumed from the name V8.
- **The GPU** opens an attack surface: untrusted commands/shaders, decoding and drivers. Before page WebGPU/WebGL is enabled in production, the process/broker boundary and resource validation are completed. The cost of separating the GPU is measured; we don't dogmatically reject a separate process.

**What the pool now means:** reusing idle sandboxed workers within a suitable security group.
- **Reset before reuse.** A worker is reassigned only after:
  - its old document/isolate and all origin state are destroyed;
  - its IPC tokens are revoked;
  - a new security context is set up.
  
  If that reset can't be proven, the process is recreated.
- **No forced sharing.** Unrelated live sites are never forced into one process to save RAM.
- **Budget pressure changes lifecycle, not security.** When the budget tightens, the process security boundary is not lowered; tab lifecycle state changes instead.
- **The experimental two-process pool** may be flagged only in a local/trusted workload mode. It doesn't pass the public-internet acceptance gate.

### 7.1. Threat model and release gate

| Risk | Defence / evidence |
|---|---|
| JS/JIT exploit or native parser bug | OS sandbox, patch SLA, V8 Sandbox build audit, fuzzing |
| Cross-site / Spectre-class reads | Proper site process separation, timer/SAB policy, COOP/COEP, IPC authority validation |
| Forged handle / stale-document callback | Generation + epoch, bounds and origin checks, fuzzing |
| OOM, infinite loop, microtask storm | Hokka, watchdog, external supervisor, termination/recovery |
| Privilege escalation through a mod or agent | Separate capabilities, explicit user authority, broker, audit |
| IPC/GPU/codec attack | Length and type validation, shared-memory ownership, OS boundary |

- **Platform sandboxes.** The macOS, Linux and Windows sandbox designs are prototyped in E16; this document does not claim an implemented OS policy.
- **No privileged JS APIs in the shell.** That alone is not security.
- **The security gate** must pass before production is exposed to the internet, except for restricted test pages.
- **Isolation wins over the budget.** If the 1 GiB contract conflicts with isolation, scope or the number of tabs is reduced; the security gate is not removed.
- **Cost of site isolation.** It is measured against Chromium, with the same security guarantees, in E1 [56].

---

## 8. Mod system

`LOCKED` I7: Hokka has no extensions, it has mods. In Chrome an extension is a guest attached from outside: it lives in a separate process and talks by messaging. In Hokka a mod is part of the browser itself.

### Three layers

| Layer | Language | Example | Cost |
|---|---|---|---|
| **Style mod** | CSS | Dark theme, site appearance | Near zero |
| **Page mod** | JS | Userscript | Runs in the page's own engine; no extra engine |
| **Core mod** | Goose | Ad blocking, key bindings, UI | Compiled in; direct calls |

### Build flow

> ✓ **Verified (0.1.3).** TinyCC doesn't support the thread-local storage that Goose's worker threads use, and `goose run` doesn't run programs that start threads [28]. So the core, which has network, audio and drawing threads, is **pre-compiled with clang.** The 0.1.1 flow below is kept as a historical record.

The 0.1.1 flow (compile at start-up with TinyCC; no longer valid):

```mermaid
sequenceDiagram
    participant U as User
    participant Q as Hokka
    participant G as Goose compiler
    participant T as TinyCC
    U->>Q: Starts Hokka
    Q->>Q: Did mods change?
    alt unchanged
        Q->>Q: Use the cached build
    else changed
        Q->>G: Core and mods, one program
        G->>T: One C file
        T->>Q: Machine code running in memory
    end
    Q->>U: Browser ready
```

### 8.1. 0.5.0 mod execution paths

With V8 chosen, the WAMR dependency goes away for the web. That doesn't mean host mods automatically move to V8: page code and the browser's customised authority are different security domains.

| Path | Model | Authority and cost |
|---|---|---|
| A | Goose → C → clang; pre-compiled core / trusted shared mod | Native code trusted by the user; fast, but full-authority native code; crash and infinite-loop risk |
| B1 | Goose → C → WASM; separate V8 mod isolate / process | Explicit capability imports; no page API; wall-clock watchdog candidate |
| B2 | A separate small fuel-metered WASM runtime, WAMR if needed | Only if deterministic fuel counting is really needed; only for host mods, not the web path |

`PROVISIONAL`:
- **Which path for which mod.** Path A is only for trusted local mods; B is the target for untrusted or restricted mods. The choice between B1 and B2 is made in M4, E17.
- **Watchdog limits.** V8's wall-clock termination is not deterministic instruction fuel, and it doesn't interrupt a native host callback.
- **Mod authority** is defined by a separate broker and manifest.
- **Budgets.** Hook time, memory and external allocation each have their own budget. Infinite loops and traps are reported as the mod's fault.
- **WAMR** is kept only if this experiment justifies it. Rewriting web WASM is not on the roadmap.

For Goose's callback constraint: hooks known at compile time use direct calls; others use a native C trampoline or a bounded event queue. *(0.5.1: the trampoline is the general model, Y8.)* When a hook call exceeds its time budget, reliable process separation and supervision take over. We never assume native code can be stopped safely by a timeout value alone.

### Hooks

`PROVISIONAL`: the number of hooks is kept small and explicit.

| Hook | What it does |
|---|---|
| `on_request` | Block or modify a request |
| `on_page_ready` | Inject CSS or JS into the page |
| `on_key` | Key bindings |
| `on_tab_state` | Take part in the tab lifecycle |
| `ui_panel` | Add a piece to the UI |

### Costs

- **Trust model:** a core mod has full authority. As with Vim and Emacs plugins, you read the source and trust it. Because mods arrive as source, everything can be audited.
- **Fault isolation:** Goose aims for memory safety at the source level; C FFI and native mods don't extend that guarantee. It also doesn't prevent infinite loops. Every hook needs a budget and appropriate isolation.
- **Compatibility:** Chrome extensions don't work. `REJECTED`: WebExtensions compatibility.

`OPEN_QUESTION`: as the browser grows, how long does recompiling the whole program on every mod change take? Goose only compiles the whole program at once [11], so the caching strategy is critical.

*(0.5.2)* `BENCH_EVIDENCE` narrows the question (§11.2):
- Goose's compile time grows **linearly with code size**; the C compile of its output is linear too.
- The only quadratic term is in the **number of `export fn`s**, from a compiler bug.

Mods that add hooks without adding exports don't hit it.

---
## 9. The JavaScript engine: V8 and a Hokka-native host

`ARCH_DECISION`: V8 is the default 64-bit production JS/WASM engine; in `0.7.0`, the unified `hokka_js_abi.h` C ABI permits a future separately verified QuickJS-ng integration; `--no-js` is the initial portable scope where V8 is unavailable (§9.2c).
- *(0.5.1)* **The JS engine is not embedded in Goose.** Both sit at the ends of a thin trampoline, and Goose is entered only through exports, while the Goose stack is empty (Y8, §9.2).
- **Packaging.** The preferred 64-bit candidate is prebuilt `rusty_v8` (the Rust crate `v8` + a static native archive, packaged as `libhokka_v8.a`). A C++ shim only if it has a measured distribution advantage.
- **What the product doesn't contain:** Node.js, Bun, Deno, Chromium, WebKit or a JS compiler of our own. The optional system WebView is a separate shell feature.
- **No framework.** This choice is not a reason to write a new engine-abstraction framework; `hokka_js_abi.h` is a narrow C boundary that keeps DOM bindings independent of engine internals.

### 9.1. One engine, three separate ownerships

```mermaid
flowchart LR
    T["Trampoline · C/Rust<br/>blind driver"] -->|"hokka_step, exports"| G["Goose core<br/>DOM · layout · IR · scheduling decisions"]
    G -->|"returns intents"| T
    T -->|"public embedder API"| V["V8 · JS / JIT / WASM"]
    V --> R["Bindings · Rust<br/>getters, setters, listeners"]
    R -->|"export · Goose stack empty"| G
    T --> N["Network / broker"]
    N -->|"events"| T
```

V8 provides JS syntax and execution, module instantiate/evaluate, Promises, typed arrays, the JIT and WASM.

The engine does not provide any of these:
- HTML parsing, the DOM and Web APIs;
- `fetch`, timers and event dispatch;
- navigation, CSP, storage and origin management.

They are Hokka's own work. V8 and Chrome running the same language doesn't mean using the same browser architecture.

### 9.2. One-way flow and the export contract (0.5.1)

`ARCH_DECISION` (Y8). Evidence: the V0 smoke test on two platforms (§11.1); language benchmark round 2 (§11.2).

#### Why

`LITERATURE`, Goose specification §7.11: if a C function called by Goose (`extern fn`) calls one of the program's `export fn`s before it returns, that is a runtime error, because the export would run on top of the data stacks of Goose code that is still running [57]. Goose's own test suite checks this prohibition [59], and the documentation's advice is clear: if Goose and C must interleave, C should return to Goose rather than call back [58].

So the 0.5.0 sketch doesn't work:

```
Goose → qj_eval → V8 → JS getter → Rust → Goose DOM          ✗ runtime error
```

Reversing the ABI direction alone isn't enough either. On the web, the DOM calls JS synchronously:

```
Driver → V8 (el.click()) → Goose (dispatch) → V8 (listener) → Goose (get)   ✗ the same error again
```

The same chain appears in:
- `focus()`/`blur()`;
- synchronous `<script>` and `document.write`;
- TreeWalker/NodeIterator filters;
- custom element reactions.

AppKit, GTK4 and Win32 also deliver events through callbacks.

#### The rule

> **Goose never calls V8, or any C function that could run JS or call back. Control always flows from outside in; Goose only returns data or intents.**

```mermaid
flowchart LR
    OS["OS events<br/>AppKit · GTK · Win32"] --> T["Trampoline<br/>C/Rust · blind"]
    T -->|"hokka_step(event)"| G["Goose core<br/>all decisions"]
    G -->|"intent: RUN_SCRIPT, MICROTASKS,<br/>DISPATCH, SUBMIT_GPU, WAIT_OS"| T
    T --> V["V8"]
    V --> B["Bindings · Rust"]
    B -->|"export · stack empty"| G
    G -.->|"leaf extern fn only"| L["HarfBuzz, hashing,<br/>pure computation"]
```

- **Leaf `extern fn`s are free:** functions certain never to call back (HarfBuzz, hashing, page allocation, pure computation).
- **Everything that touches the outside world goes through the trampoline:** V8, AppKit, GPU submit, network, audio.
- **The rule is about Goose's stack, not about who owns the loop.** On macOS, window resizing, menu tracking and modal windows run their own nested loops and call the application from there.
  - This is not a problem: every OS callback is a `hokka_step` call, and at that moment there is no Goose on the stack.
  - The danger is an OS or GPU function, called from Goose through `extern fn`, that triggers a synchronous delegate callback and re-enters Goose.
  - That is why those calls live in the trampoline, not in Goose.

#### The trampoline

```c
/* Conceptual. It makes no decisions: it carries out the intent Goose returns. */
for (;;) {
    hokka_action a = hokka_step(&ev);               /* every decision is in Goose */
    switch (a.kind) {
    case ACT_RUN_SCRIPT:  run_js(&a);         break; /* exports are free from inside JS */
    case ACT_MICROTASKS:  v8_checkpoint(&a);  break;
    case ACT_DISPATCH:    run_dispatch(&a);   break; /* the state machine below */
    case ACT_SUBMIT_GPU:  gpu_submit(&a);     break;
    case ACT_WAIT_OS:     os_wait(&ev);       break;
    case ACT_EXIT:        return;
    }
}
```

The trampoline knows nothing about tab lifecycle, Hokka, task priority or layout (Y4). `DESIGN_INFERENCE`: target size 50–100 lines, to be measured.

A side benefit: the core can be driven deterministically through the same `hokka_step` entry, with no window and no GPU. The judge tests (§4a) and the headless semantic mode (§10e) use this.

#### Event dispatch: a state machine in Goose

The dispatch algorithm *is* the standard: `stopPropagation`, `once`, `passive`, phases, default actions. If it moved into the binding layer, the trampoline would stop being blind. So the algorithm runs in Goose, on a dispatch stack:

```c
int64_t depth = hokka_dispatch_depth();
int64_t id = hokka_dispatch_begin(target, type);      /* the path is built before any listener */
uint64_t l;
while ((l = hokka_dispatch_next(id)) != 0) {          /* id of the next listener */
    int r = call_js_listener(l, id);                  /* nested dispatch is free inside */
    if (r == JS_THROW) { report_exception(); continue; }   /* standard: move to the next */
    if (r == JS_TERMINATED) { hokka_dispatch_abort_to(depth); return r; }
}
hokka_dispatch_end(id);                               /* default action runs in Goose */
```

- **The path is built first** (WHATWG DOM): capture → target → bubble [44].
- **The live list is correct by construction.** Because Goose is asked at every step, a listener removed by another listener is never called. On entering a node, the list length is recorded, so a listener added during dispatch isn't called in that dispatch.
- **An exception doesn't stop dispatch.** It is reported, and the next listener runs.
- **Forced termination** (`TerminateExecution`, Hokka, a watchdog): **every exit path** of the trampoline calls `hokka_dispatch_abort_to(depth)`. Teardown doesn't run the default action. A forgotten teardown shows up in a counter; `next` on the wrong frame returns a protocol error.
- **The same pattern** covers TreeWalker/NodeIterator filters (`begin / next / report`), `focus()`/`blur()` events and the custom element reaction queue.
- *(0.5.2)* `BENCH_EVIDENCE`: round 2 of the language benchmark implemented this machine in Goose and in Rust. That covered capture/target/bubble, live lists, limit snapshots, nested dispatch to depth 8, throws, terminations with `abort_to`, and compaction under live handles. Both passed six invariant tests and produced the same trace hash over 31,505 listener calls (§11.2).

#### Other hazardous APIs

| API | Solution |
|---|---|
| Synchronous `<script>`, `document.write` | The parser is a pausable state machine. At a `<script>` it leaves the open-element stack and cursor in the document and returns `YIELD_RUN_SCRIPT`. The driver runs the script and resumes with `hokka_parse_resume`. Goose has no coroutines (a design note, not implemented [60]), so an explicit state machine is needed. This lines up with the streaming-parse goal. |
| `innerHTML` + custom elements | Fragment parsing doesn't call constructors synchronously. Upgrades go into the reaction queue and are processed before the API call returns to JS ([CEReactions]). The queue lives in Goose; processing happens in the trampoline. |
| Forced layout (`offsetWidth`, `getBoundingClientRect`) | Doesn't call JS; it is one-way. The export computes dirty layout and returns the result. |
| `MutationObserver`, `ResizeObserver` | Not synchronous. Goose collects records; the driver hands them to V8 at a microtask or rendering opportunity. |
| Exceptions | Goose never throws a V8 exception; it returns a fixed-size status code. The bindings turn it into a `TypeError` or `DOMException`. |
| GC finalizers | Never enter Goose; a cleanup record is queued (§5.1). |

#### The export contract (Goose's constraints)

`LITERATURE` [57], [58]:
- **Shape.** Exports are top-level, non-generic functions with at most one typed return value. Parameters are fixed-size C shapes.
- **Borrowed returns.** A `const u8[:]` return is borrowed and tied to the Goose function's lifetime, so the bindings copy it into a V8 string immediately.
- **One thread.** All exports run on the thread where `goose_init` was called. That thread is the document thread that owns V8.
- **Persistent state lives in globals.** Goose's stacks empty between export calls. The DOM, slot table, text, styles, Scene IR and Semantic IR are fields of one global `root struct`, and each field grows independently.
- **A root struct can't be an array element.** *(0.7.0, #206)* Fixed documents — the page and the privileged chrome document (§10f) — each own a whole `Engine` root struct; exports act on the one the host selects (`hokka_doc_select`), internal code receives it as `eng: Engine&`. Separate storage means no index from one document is valid in another (I9), and closing a document resets its engine and trims its pages. A variable number of documents (iframes, `DOMParser`) cannot be root structs and will be records in shared arrays, separated by `doc_id`; when one closes, its slots go back on the free list. The array doesn't shrink by itself (see compaction + trim below).
- **Static linking.** The C generated with `--header` links straight into the driver, without `main`. No `--shared` and no dynamic loading are needed.

The conceptual export family (production names are fixed in H0): `hokka_step`, `hokka_node_*`, `hokka_dispatch_begin/next/end/abort_to/depth`, `hokka_event_stop/cancel`, `hokka_parse_feed/resume`, `hokka_layout_query`, `hokka_take_mutation_records`, `hokka_compact`, `hokka_trim`.

**Export budget (0.5.2).** `BENCH_EVIDENCE` + `PROVISIONAL`.
- **What we measured.** In the pinned Goose compiler, compile time is quadratic in the number of `export fn`s. 5,000 exports take 6.26 s; the same program with no exports takes 0.30 s.
- **The cause.** `CodeGen::EmitExports()` asks `CodeGen::Unique()` for the same base names for every export, and `Unique()` rescans from suffix 2 each time [61].
- **The rule until an upstream fix lands:** the export surface stays narrow and family-shaped (as above), not one export per Web IDL attribute.
- **Shared setters and getters.** Bindings multiplex through a small number of exports (`hokka_node_get(handle, prop_id)`) where the semantics allow it.
- **Checked at each compiler upgrade.** The budget is re-measured whenever the compiler pin moves.

#### Memory: compaction and trim

`V0_EVIDENCE`: `trim_memory()` returns the freed pages of global `root struct` fields to the system. On macOS it took the footprint from 133 MiB to 5 MiB, with V8 alive (§11.1). But it only returns pages at the **end** of an array.

On long-lived pages like Discord, holes open in the middle. So:
1. Compact: move live records down, update the generational-handle table, shorten the array.
2. Then trim.

The strongest release of all is the process itself: with a process per site, when the tab closes, every array goes in one move (§7).

*(0.5.2)* `BENCH_EVIDENCE`: the language benchmark's W5 confirmed the same property in a fresh program. Goose's array grew to 265 MiB and fell to 1 MiB after release + `trim_memory()`. On the same machine, C `free` and Rust `drop` left 337 MiB dirty in libmalloc's `MALLOC_LARGE (empty)` and `MALLOC_REALLOC (empty)` regions (§11.2).

### 9.2b. The V8 side: the `qj_*` interface (inside the trampoline)

**Goose never calls** the interface below; the trampoline and the binding layer use it. In `0.7.0`, this conceptual `qj_*` boundary is formalised into the unified `hokka_js_abi.h` C ABI (§9.2c) so DOM bindings remain decoupled from engine internals.
- The narrow interface uses fixed-width types, opaque handles and an explicit error model.
- A contract change needs K1/K4/K5/K7 approval.
- The names below are conceptual; the production ABI is fixed in H0.

```c
/* hokka_js.h — conceptual, not a linkable header */
#include <stdint.h>
typedef uint64_t qj_id;
typedef struct { const uint8_t *ptr; uint64_t len; } qj_bytes;
typedef enum { QJ_OK, QJ_EXCEPTION, QJ_TERMINATED,
               QJ_LIMIT, QJ_STALE, QJ_UNSUPPORTED, QJ_INTERNAL } qj_status;
/* qj_id: registry key + generation, never a native address */
qj_status qj_isolate_create(uint64_t heap_target, qj_id *out);
qj_status qj_realm_create(qj_id isolate, qj_id doc_epoch, qj_id *out);
qj_status qj_eval(qj_id realm, qj_bytes source, qj_id *result);
qj_status qj_module_compile(qj_id realm, qj_bytes src, qj_id *module);
qj_status qj_module_instantiate(qj_id module);
qj_status qj_module_evaluate(qj_id module, qj_id *promise);
qj_status qj_call(qj_id realm, qj_id function, qj_id receiver,
                  const qj_id *args, uint32_t argc, qj_id *result);
qj_status qj_microtasks_checkpoint(qj_id realm);
qj_status qj_memory_pressure(qj_id isolate, uint32_t level);
qj_status qj_terminate(qj_id isolate);
qj_status qj_release(qj_id value);
qj_status qj_realm_dispose(qj_id realm);
qj_status qj_isolate_dispose(qj_id isolate);
/* stats, host callbacks, exception extraction, async completion and backing
   store contracts are added in M3; ownership is documented. */
```

- **Handles.** A V8 local handle lives only inside its valid handle scope/realm/thread. No raw V8 pointer, Rust reference, C++ exception or panic crosses the ABI. The persistent handle registry's cost counts toward Hokka; temporary roots are cleared at the end of every task.
- **Buffers.** An input slice is borrowed for the duration of the call; to live longer, its owner makes an explicit copy or transfer. The release API for output strings or buffers matches their allocator. Behaviour is defined for empty data, embedded NULs, UTF-16/UTF-8 conversion, 64-bit lengths and invalid bytes.
- **Isolate ownership.** Each isolate has an owner thread, explicit enter/exit and context scopes. In R2, `OwnedIsolate`'s LIFO enter/dispose order caused problems; it gets an arbitrary-tab-close test. Because of Goose's copy-based worker data model (§11), the mutable DOM never moves to another thread.
- **Synchronous calls.** JS→native synchronous getters/setters run on the same document owner thread. A ring buffer is used only for asynchronous network/media/platform events.
  - Calls that need a layout flush, like `offsetWidth` and `getBoundingClientRect`, are not deferred to the end of the task; forced layout is measured.
  - The limits on re-entrant calls and mutation are explicit.
- **Termination.** `qj_terminate` is the one special operation that may be called from another watchdog thread through the right V8 handle. Every other ABI function follows the owner-thread rule. No new task starts until V8's termination unwind completes. An infinite loop inside a native callback needs a process supervisor.

### 9.2c. Adaptive JavaScript engine tiering (`hokka_js_abi.h`) (0.7.0)

`ARCH_DECISION`: The Goose core and DOM bindings communicate with JavaScript runtimes through a unified C ABI (`hokka_js_abi.h`), decoupling DOM bindings from engine internals while preserving Y8 one-way flow and generational handles:

| Target class | Runtime | Characteristics |
|---|---|---|
| Default / 64-bit systems | **V8** (`libhokka_v8.a`) | Optimising JIT, `WeakRef` + `FinalizationRegistry` GC reclamation, ES Modules, WASM (§3, §9.1–§9.2b). |
| Targets without verified V8 support | **QuickJS-ng (future candidate only)** | C99 candidate; ~1–2 MB RAM remains a historical unverified target. Compiler, OS, ABI, semantics and resource gates must pass before adoption. |
| Ultra-constrained environments | **Disabled JS (`--no-js`)** | Zero JS runtime allocation; HTML/CSS parsing, layout, `Scene IR`, and `Semantic IR` only. |

This tiering does **not** reverse the 0.5.0 desktop V8 decision (§3): supported modern builds retain V8. The initial portable/legacy profile is explicitly no-JS where V8 cannot run; QuickJS-ng remains a separately gated future candidate, not a claim of BSD or Win95 support. Because `hokka_js_abi.h` sits entirely behind the trampoline, Goose exports (`hokka_*`) and DOM handle semantics do not change across JS tiers.

*(8 December 2026)* A probed **V8 → QuickJS-ng → `--no-js`** waterfall (#147) is a proposal under this gate, not a decision. Until QuickJS-ng passes the gates above and §4.3's DEPENDENCY_CONTRACT, the only authorised steps change no engine: move the `__hk_*` primitive bodies, CORS/origin checks and module-specifier resolution into shared C (`host/js_prims.c`), and put the shells behind `hokka_js_abi.h` with `--no-js` on every target.

### 9.3. The event loop: one owner, many task sources

`DESIGN_INFERENCE`: V8's platform background tasks and JS microtask queue work together with Hokka's HTML event loop. A Promise callback is never called on a native IO thread. Task sources and the document epoch are kept.

```mermaid
flowchart TD
    W[OS input / timer / IO / worker / V8 foreground task] --> Q[Bounded queues · realm / epoch / owner]
    Q --> T[Chosen HTML task · owner thread]
    T --> M[Microtask checkpoint]
    M --> R{Rendering opportunity?}
    R -->|yes| A[rAF and standard render steps]
    A --> S[Style / layout / Scene IR / present]
    R -->|no| I[Idle / deadline wait]
    S --> I
    I --> Q
```

This diagram doesn't show the full ordering of the HTML standard; WPT is the judge [54].
- *(0.5.1)* **Who decides.** The body of the loop turns in the trampoline, but Goose decides inside `hokka_step` which task runs, when there is a rendering opportunity, and the queue policy (Y8).
- **Standard ordering.** Microtask checkpoints, DOM mutation observers, custom element reactions, Promise rejections, rAF, timer nesting/clamping, task-source ordering, ResizeObserver and layout observation are applied at the right points in the standard.
- **Full queues.** If a queue fills up, events are never dropped at random. Backpressure, cancellation or a controlled resource error is applied instead.
- **Runaways.** There is a watchdog for infinite microtask loops.
- **No busy-waiting.** V8 GC/JIT background work is needed, but Hokka never spins or polls while idle; platform scheduler wakeups are measured.
- **Workers.** Worker event loops are defined with a separate execution owner and origin authority.
- **Hidden tabs.** Timer throttling for hidden tabs needs compatibility measurement.

### 9.4. Module loader and network

V8 offers `ScriptCompiler::CompileModule` and dynamic-import hooks [51]; it doesn't offer the browser's module map. Hokka:

1. Resolves the script URL/specifier, base URL, import map, referrer, CSP, CORS, MIME and credentials rules.
2. Asks the broker for a permitted fetch, applying `on_request` and cache rules on the same network path. `file:`, privileged schemes and native modules are reachable only through explicit browser policy.
3. Builds the module graph per document/realm, with tests for cycles, top-level await, dynamic import, error caching, redirects and cancellation. The network is never awaited inside a synchronous JS resolve callback; dependencies are loaded first.
4. Completes instantiate/evaluate and the Promise/microtask flow on the owner thread. When navigation or the epoch changes, the old graph and its callbacks are cancelled.
5. Keys the on-disk code cache by engine build/flags, source hash, format and origin/profile policy. V8's code cache is not live state; a corrupt or stale entry is a safe miss.

### 9.5. Lazy Web APIs, correct web semantics

The lesson from Bun: nothing starts until it is needed.
- **Observable behaviour matches the standard:** `typeof fetch`, property descriptors, prototypes, function identity, exceptions and realm behaviour.
- **Visible is not loaded.** An API being visible is not the same as its large native infrastructure being loaded.
- **No behaviour change for laziness.** Changing observable behaviour by adding a lazy getter is forbidden.

| Family | First job | Owner |
|---|---|---|
| Core Web IDL | Realm, prototype/brand, conversions, exceptions, `Window`/`Document`/`Node`, EventTarget | K4/K1 |
| Scheduler | timers, queueMicrotask, rAF, observers, AbortController | K4/K3 |
| Data | URL, TextEncoder/Decoder, Blob, FormData, Headers, Streams | K4/K5 |
| Network | Request/Response/fetch, WebSocket, CORS, credentials, CSP | K5 broker + K4 |
| Platform | storage/session, history/navigation, workers, messaging, permissions | K4/K7 |
| Crypto | Web Crypto; OS/audited library; random source | K4/K5 |
| Media/GPU | Canvas, MSE, WebRTC, WebGL/WebGPU | K6/K3; separate resources and authority |

R3's roughly 15 API families are the first vertical slice, not a quantified percentage of the modern browser platform. `fetch` existing as a function name doesn't prove it implements the full standard.
- **Bindings code.** Small shared helpers handle Web IDL conversions and exceptions. A large binding generator comes early only if repeated work is measured.
- **Scope shown openly.** The site report card shows the scope of the extra work: CORS, cookies, service workers, structured clone, IDB, storage partitioning, Shadow DOM, event retargeting and so on.
- **No fake success.** An unimplemented API never returns fake success.

### 9.6. Dependencies and distribution

`ARCH_DECISION`: the first vertical slice consumes the prebuilt archive through a Rust `staticlib` + the `v8` crate [53]. Rust does not replace the browser core.
- **Provenance.** `rusty_v8` is a third-party bindings project; it is not presented as Google's official binary SDK.
- **The C++ alternative** needs direct V8 header/build compatibility. We don't use the Rust crate's archive as an arbitrary C++ SDK.

| Platform | Candidate distribution | Closing condition |
|---|---|---|
| macOS arm64, x64 if needed | Prebuilt static archive (`libhokka_v8.a`); thin `Cocoa` shell; hardened runtime/JIT entitlement | A signed, working artifact; JIT/sandbox build evidence |
| Linux x64, arm64 | Supported ABI archive (`libhokka_v8.a`); thin `Wayland/X11/DRM` shell (or `MiniFB`/`SDL` fallback) | glibc/musl target verified per release; sandbox and library dependencies |
| Windows x64, arm64 if needed | Compatible prebuilt archive (`libhokka_v8.a`); thin `Win32` shell | MSVC/CRT, import libs, sandbox, signing, CI smoke |
| Constrained / unsupported V8 targets *(0.7.0)* | Portable profile, initially `--no-js`; scalar framebuffer through target adapter; QuickJS-ng separately gated | Toolchain, runtime/CRT and native/guest execution (§4.3); JS ABI tests only if included |

- **Lock manifest.** It records the library version, crate, V8 commit, flags, target triple, checksum, licence/NOTICE and build features. The prebuilt archive's pointer-compression and V8 Sandbox support are checked separately.
- **Missing artifacts.** If no artifact exists for a target, the packaging blocker is reported. Forcing every developer through a GN/Ninja source build is not the default.
- **Cross-platform smoke test.** Before M3, the cross-platform matrix runs a small link/eval/terminate/WASM test.
- **Updates** are periodic, and prioritised on security events. We don't assume the prebuilt archive follows Chrome's patch calendar automatically. With a known critical vulnerability, an old release is never shipped; an unsupported target is turned off.
- **Licences.** The BSD licence text and ICU/third-party licences are reviewed separately.

**Exit criterion for Rust (0.5.1).** The Rust toolchain is accepted for the binding layer only. If the `rusty_v8` artifact falls behind on a target in E18, or the bindings create a Rust-specific maintenance burden, we switch to a small C++ shim against the V8 headers directly. Because the bindings make no decisions (Y8), that switch doesn't affect Goose. *(0.5.2: the language gate confirmed that Rust's role stays here, §4.)*

Some sizes are often confused with RAM:
- R2's 35 MiB embed binary, R3's 85 MiB Bun CLI and R1's 56 MiB d8 package are disk sizes, not production package or RAM estimates.
- The 500–800-line C ABI shim target is also an estimate; we don't claim the whole browser runtime will be that size.

Build times and disk size are measured separately in E18.

### 9.7. Acceptance criterion

In M3, K4 completes this slice with the real Hokka DOM: `eval + DOM get/set + ES module + Promise checkpoint + fetch cancellation + GC identity + pressure + termination + WASM`.
- **Configurations.** JIT Full is the starting configuration; Maglev is an experimental configuration only.
- **Separate judges.** Test262 language behaviour, WPT host behaviour, IPC/ABI fuzzing, Hokka measurements and real-site fixtures are each a separate judge.
- **Failure is never hidden.**
- **Engine choice later.** The narrow `hokka_js_abi.h` ABI keeps DOM bindings decoupled from engine internals: V8 (`libhokka_v8.a`) remains the supported-modern default, while `--no-js` is the initial portable scope; any future QuickJS-ng integration must be separately verified without duplicating bindings.

---
## 10. The web platform: an honest scope

Saying "Discord and YouTube work" means implementing a large part of the web platform:

| Feature | Sites that need it | Source in Hokka | Status |
|---|---|---|---|
| Modern JS | All | V8 + Hokka host (§9) | `ARCH_DECISION`; integration in M3 |
| WebAssembly | Some sites | V8 Liftoff / optimising WASM | `ARCH_DECISION`; web API tests §10a |
| ES modules, event loop, microtasks | Modern SPAs | V8 + Hokka host scheduler and loader | M3, WPT |
| Fetch, CORS, CSP, storage, workers | Modern SPAs | Hokka broker / Web API | Piecewise M2–M5; support report card |
| CSS grid, flexbox | All | Hokka core | To be written |
| WebSocket | Discord | gslib `websocket` [15] | M2 |
| HTTP/3, QUIC | YouTube | gslib `quic` [15] | M2 |
| Media Source Extensions | YouTube | VideoToolbox + IOSurface + Metal | `PROVISIONAL` (§10) |
| WebRTC | Discord voice chat | libdatachannel + macOS media | `PROVISIONAL` (§10a) |
| Canvas 2D | Charts, editors | Hokka scene primitives | `PROVISIONAL` (§10b) |
| WebGL | Maps, 3D, some UIs | ANGLE → into the scene as a texture | `PROVISIONAL` (§10b) |
| WebGPU (page API) | Local inference, new apps | The same `webgpu.h` implementation as rendering | Off until the GPU process is designed; borrowed engine if the user asks (§10b) |
| HTML-in-Canvas | Still experimental | Cheap in a scene architecture | Later (§10b) |
| DRM (Widevine) | Netflix, paid films | Requires a licence | `REJECTED`; the borrowed engine can use the system's DRM (§10c) |

### Scope: the evergreen web

`PROVISIONAL` (0.2.0): the Hokka engine targets today's web, not the web of twenty years ago. Priority is set by real-site usage, not by WPT weight:

1. **First:** flexbox, grid, modern selectors, custom properties (CSS variables), `position: sticky`, transforms, transitions and animations, `IntersectionObserver`, `ResizeObserver`, Shadow DOM, ES modules.
2. **Later:** complex float-based layouts, edge cases of table layout, writing-mode combinations.
3. **Only as much as WPT requires:** quirks mode.
4. **Never:** `frameset`, legacy plugin interfaces.

This narrowing is a compatibility risk, not a security guarantee. Missing behaviour may show up in the Hokka engine; its report card warns, and the user can open the borrowed engine if they want (§10c).

### Web security and data contract (0.5.0)

Choosing V8 doesn't bring browser security algorithms with it. All of these decisions stay in Hokka:
- HTTP requests, cross-origin iframes, module fetches;
- credentials, storage partitions, cache keys;
- history, redirects, CSP, secure contexts.

How the rest is handled:
- **Response streams.** The network broker carries response streams under a byte budget. They are cancelled by AbortSignal, navigation, tab disposal and deadlines.
- **Platform pieces.** Certificate validation, DNS/TLS and proxy behaviour are measured per platform. We don't write our own crypto.
- **Cross-origin data** reaches the renderer only through permitted, WPT-defined behaviour.
- **One permission record.** JS, mods and agents all go through the same user permission records; none can pick its own origin.
- **Partial APIs** don't count as real-site success.

### YouTube: a zero-copy video path

`DESIGN_INFERENCE` (0.1.2): on Apple Silicon, a video frame can travel from MSE to the screen without being copied.

```mermaid
flowchart LR
    A["SourceBuffer.appendBuffer<br/>fMP4 / WebM segments"] --> B["Demux<br/>compressed frames"]
    B --> C["VTDecompressionSession<br/>hardware media engine"]
    C --> D["IOSurface-backed<br/>CVPixelBuffer · NV12"]
    D --> E["CVMetalTextureCache<br/>Y and UV planes"]
    E --> F["Metal shader<br/>NV12 → RGB, to screen"]
```

IOSurface shares the same physical pages between CPU, GPU and media engine in Apple Silicon's unified memory. A 4K frame is about 12 MB as NV12 and about 33 MB as RGBA; this path copies neither.

**Memory warning.** Active IOSurface pages are locked as wired memory and never enter macOS's memory compressor. So the moment a tab becomes **Frozen**, its pixel-buffer pool and Metal texture cache are emptied. This rule is a direct application of I1.

**0.2.0 note.** The path's last step is now Hokka's `webgpu.h` layer, not a Metal shader directly (§10b). Importing an IOSurface as a `webgpu.h` texture without copying needs an implementation-specific extension outside the standard's core. That question is in §10b and E10.

### Network layer and fallback plan

`PROVISIONAL` (0.1.2): according to an external review of gslib [31] (`UNVERIFIED`), two problems exist:
- the library doesn't yet have a basic network transport layer (IP types, socket abstraction);
- its HTTP client does O(N²) copying, because its read buffer is shifted from the start on every read.

So the whole network layer, not just TLS, is kept behind an interface. If gslib isn't mature by M2, macOS Network.framework is the fallback.

**TLS on the public internet (0.5.1).** The rule "we don't write our own crypto" applies to gslib too: gslib's TLS is a new implementation written in Goose and not independently audited.
- **Public internet.** On the path exposed to the public internet (the E16 gate), TLS and certificate validation come from the platform:
  - Network.framework/Security on macOS;
  - SChannel on Windows;
  - an audited library on Linux.
- **gslib's TLS** stays on the experiment and local-test path only.
- **Out of scope of this decision:** HTTP, WebSocket and QUIC framing logic.

**About the network layer.** `LITERATURE`: gslib is a library bundle written for Goose. It contains HTTP, TLS, WebSocket, QUIC/HTTP3 and DNS modules [15]. The modules are tested against standard test vectors, with live interop tests against other implementations, and with coverage-guided fuzzing [15].

`PROVISIONAL`: gslib comes in at M2; the early stages work without a network. TLS is kept behind an interface, so we can switch to macOS's own TLS if needed.

---

## 10a. WebAssembly and WebRTC

`ARCH_DECISION`: WebRTC and WebAssembly stay in scope. Both are taken from solved execution/protocol infrastructure:
- V8 provides WASM;
- libdatachannel provides the WebRTC protocol.

The browser APIs and resource lifetimes are implemented by Hokka.

### What do we import, and what do we write?

The rule, proposed as `LOCKED`:

| Piece | Decision | Why |
|---|---|---|
| Cryptography, DTLS, ICE/TURN | **Import** | Security-critical, largely solved problems |
| Codecs, echo cancellation | **Take from the OS** | Hardware-accelerated; system allocations still count toward Hokka |
| Web-page WASM | **Take from V8** | Same engine, JS↔WASM integration, spec/fuzz infrastructure; no second engine |
| Host-mod WASM | **Separate runtime, conditionally** | Only if E17 proves a need for deterministic fuel or authority |
| DOM, layout, tab lifecycle | **Write it yourself** | Hokka's memory thesis lives here |
| JS API bridges | **Write it yourself** | Nobody can write them for you |
| Scene, rendering compiler, GPU renderer | **Write it yourself** *(0.2.0)* | Hokka's rendering thesis lives here (§10b) |
| GPU driver abstraction (a WebGPU implementation) | **Import** *(0.2.0)* | Two large teams already solve driver differences (§10b) |
| Sites we can't pass yet | **Borrow, and shrink by measuring** *(0.2.0)* | Per tab, temporary (§10c) |

### WebAssembly

`ARCH_DECISION`: page `WebAssembly.*` runs inside V8. The Liftoff and optimising WASM tiers belong to V8. We don't assume the JS Maglev/Full flag automatically sets the WASM configuration. The WAMR web path and the M7 Goose WASM interpreter goal are removed; WAMR stays in §8 as a separate decision for host mods.

```mermaid
flowchart LR
    N[Hokka fetch / broker] --> B[WebAssembly bytes · budget]
    B --> V[V8 validate / compile / instantiate]
    V --> I[JS imports and exports · realm]
    I --> M[Linear memory / tables / code · Hokka]
```

The microbenchmark numbers:

| WASM run | Time | Energy |
|---|---:|---:|
| R1, JSC | 61.80 ms | 199.6 mJ |
| R1, V8 | 81.29 ms | 418.8 mJ |
| R3, Bun | 63.90 ms | 199 mJ |
| R3, V8 Full | 78.46 ms | 465.7 mJ |

V8 loses this microbenchmark. Still, for the whole browser integration a single engine with its control APIs is preferred. There is no evidence for rewriting the same JS↔WASM semantics on top of a separate WAMR.

Hokka's responsibilities:
- correct Response/stream/MIME, origin/CSP and error semantics for `compileStreaming` and `instantiateStreaming`;
- isolation policy for workers/SAB;
- external-memory accounting for WASM memory/ArrayBuffer;
- linear `memory.grow`, module/code cache, compilation concurrency and cancellation.

Limits we keep in mind:
- **Virtual is not physical.** A virtual memory guard reservation is not a physical allocation.
- **The heap target doesn't cover WASM.** V8's heap target doesn't fully bound WASM linear memory.
- **Admission.** Large memory growth and compilation requests need a separate admission/OS process-limit experiment.

What is verified: WASM spec tests, WPT, JS↔WASM import/export, traps, exceptions, SIMD and streaming. 64-bit memory, threads and newer proposals are offered through the pinned build and a compatibility matrix; there is no promise of automatic support.

### WebRTC

```mermaid
flowchart TB
    JS["JS API · RTCPeerConnection, getUserMedia<br/>Hokka writes this"]
    subgraph LDC["libdatachannel · imported"]
        L1["ICE, STUN, TURN"]
        L2["DTLS, SRTP"]
        L3["SCTP data channels"]
    end
    subgraph MAC["macOS · operating system"]
        O1["Audio processing<br/>echo cancellation, noise suppression"]
        O2["VideoToolbox<br/>hardware H.264"]
    end
    OPUS["libopus · audio codec"]
    JS --> LDC
    JS --> MAC
    JS --> OPUS
```

`LITERATURE`: libdatachannel aims to be simple and light, with minimal external dependencies, explicitly avoiding Google's bloated reference library [21].
- **Implementation.** It is written in C++17 with C bindings, and implements SRTP media transport, DTLS/UDP and ICE with TURN extensions [22].
- **Interop.** It is compatible with Firefox, Chromium and Safari [23].
- **Licence:** Mozilla Public License 2.0 [24].

Thanks to its C bindings, Goose's `extern fn` can call it directly.

### The bridge between Goose and libdatachannel

`DESIGN_INFERENCE` (0.1.2): libdatachannel's C API (`rtc/rtc.h`) works almost entirely through callbacks: a C function is called when a message arrives, when a media channel opens, and so on. Goose can't take this API directly because it has no function pointers (§4). A thin **C bridge** (shim) is needed in between. *(0.5.1: this is the same pattern as the trampoline, Y8.)*

```mermaid
flowchart LR
    L["libdatachannel<br/>callbacks"] --> S["C bridge<br/>catches the callback"]
    S --> R["Lock-free event queue<br/>ring buffer"]
    R --> G["Goose event loop<br/>reads the queue"]
```

This pattern fits Goose's callback-free design naturally: events aren't pushed, Goose pulls them. The same bridge is used for macOS real-time audio callbacks.

**The audio path is not zero-copy, and doesn't need to be.** PCM data from the audio unit is copied while it is compressed to Opus and encrypted with SRTP in libdatachannel. But a 20 ms Opus packet is only a few hundred bytes. The real priority is not zero-copy; it is never taking a lock or allocating on the real-time audio thread.

`REJECTED`: Google's libwebrtc. It is part of Chromium, enormous, and against Hokka's philosophy.

`REJECTED`: writing WebRTC from scratch. WebRTC is not one protocol but a stack (ICE, STUN, TURN, DTLS, SRTP, SCTP, SDP, jitter buffer, congestion control), and it processes the most hostile packets on the internet.

### Memory: lazy loading

`LOCKED`, an application of I1:
- **libdatachannel** is loaded dynamically on first use (a platform-specific loader). In a session that doesn't use WebRTC, that stack never starts.
- **WASM** is part of the V8 binary. When unused, no module/instance/linear memory starts. We don't promise it can be loaded and unloaded like a separate library.
- *(0.2.0)* **ANGLE** follows the same rule for WebGL.

**Limit** (0.1.2): libdatachannel loads as a single `.dylib` with its sub-dependencies (libjuice, usrsctp, libsrtp, TLS) embedded. On macOS, C++ libraries can't always be fully unloaded from a process with `dlclose`. So the promise is: **if it isn't used, it is never loaded.** We don't promise "after use it goes away completely".

---

## 10b. Graphics: a GPU-first scene and the algebra of pixels

`LOCKED`, the application of I9: the authoritative scene persists; pixels are disposable. `ARCH_DECISION`: rendering is a compiler problem as well as a graphics problem. Hokka retains visual meaning in its Scene IR, removes work only when equivalence is justified, and selects the least costly admissible execution strategy. The 0.2.0 GPU-first direction is retained; the 0.7.0 research revision replaces unconditional fusion with SCC/AR-SCC and explicit fallback.

### Using the GPU is not a difference by itself

Modern Chromium RenderingNG/Skia, Firefox WebRender, WebKit and GPU vector renderers already optimize compositing, caching and surface lifetimes. Porter–Duff source-over, opacity flattening, pixel-local/tile-local evaluation, segment trees and partial evaluation are prior art. Kulkarni, Whiting and Panchekha's µSkia work [32] is a direct precedent for Lean-based graphics translation validation. Hokka claims a particular integration of known ideas into a resource-budgeted browser, not the invention of GPU rendering or compositing algebra. See [R10]'s PRIOR_ART.md. No first-in-the-world claim is made.

### The pipeline

```mermaid
flowchart TD
    D["DOM + style"] --> L["Layout · K2"]
    L --> IR["Single authoritative Scene IR"]
    D -.-> SEM["Semantic IR · on demand"]
    IR --> S["Spatial analysis and dependency validation"]
    S --> A["AR-SCC · ordered expression reduction"]
    F["Lean reference semantics<br/>rule proofs + counterexamples"] -.-> A
    A --> P["Bounded transient frame plan"]
    P --> C["Capability + resource + cost checks"]
    C --> X["Direct / fused SCC / reduced SCC"]
    C --> T["Tile-local / materialized / retained"]
    C --> K["Parametric or incremental, if admitted"]
    X --> O["Output / presentation"]
    T --> O
    K --> O
    J["Independent unreduced oracle · WPT · numerical gate"] -.-> O
```

This is the target pipeline. The actual code at the revision baseline is:

| Component | Current evidence / status |
|---|---|
| Layout → Scene IR | Goose `core/layout.goose`, `eng.scene` is a contiguous array of SceneItem records (AoS), not the final SoA design. |
| SCC | `host/scc_compiler.{h,c}`; Experiment 002 standalone Metal execution and opacity-group representation. |
| AR-SCC | `host/ar_scc.{h,c}`, `ar_scc_compile_scene`, bounded transient `ArSccPlan`; host calls Goose exports under Y8. |
| Native macOS | `HOKKA_AR_SCC=1` opt-in CPU reduction; eligible plans execute through CoreGraphics in `macos/wgpu_renderer.m` and upload through `host/wgpu_present.c`. Unsupported items or paths use the existing painter. Default path remains available. |
| Experimental GPU | `research/rendering-003/engine/ar_scc_exec.metal` and `ar_scc_runner.m` implement offscreen fused, fragment/tile-local, parametric and early-exit paths. Not wired to the live swapchain. |
| Formal | `research/rendering-003/formal/` contains Lean reference models, proofs and audit script. |
| Tier 2 — OpenGL presenter, Tier 3 — CPU framebuffer presenter | The backend waterfall exists in `hokka_backend.h` (#143, §12.1b); until a tier is compiled and probed on a target, presenting through it is unsupported and reported as such. A silently approximated effect is never substituted: blur, shadow and image filters that a tier cannot do exactly are either omitted with an explicit unsupported signal or, only under an explicit opt-in profile (§10b), approximated and measured as such. The same rule is in §12.1b (TIER2/TIER3 rows) |
| Future | Authoritative SoA, spatial programs, portable WGSL lowering, live GPU rendering, sparse coefficients, spatial incremental tree, numerical certification and validated planner. |

There is no second persistent display list (Y5). Scratch plans are permitted only with a declared capacity, owner and release event. The scene is authoritative for rendering, not the temporary bytecode. Video, Canvas and external GPU outputs enter as resources with explicit lifetimes; they are not automatically eligible for algebraic reduction.

### Scene IR

`PROVISIONAL`: migrate the single authoritative AoS representation to compact component arrays where independent measurements justify it. The target is SoA or a measured hot/cold hybrid, not AoS plus a permanent mirrored SoA.

```text
Scene (target)
  kind[]       : u8     rect · glyph run · texture · path · gradient · effect · group
  bounds[]     : f32x4  conservative scene-space ink/support bounds
  transform[]  : u32    shared transform table
  clip[]       : u32    shared clip/mask chain
  layer[]      : u32    paint order, stacking context, isolation, blend
  payload[]    : u32    typed payload reference
  dom_slot[]   : u32    DOM identity for damage and hit testing
  dom_gen[]    : u32    generation, validated with document epoch
```

Keep group begin/end or explicit hierarchy with validated nesting, paint order, resource generation and dependency versions. Spatial indices point to existing scene records. Tile lists are bounded scratch or versioned, admitted caches, never a second authoritative scene. Bounds queries must include transformed ink, antialiasing, shadows, filters, clips and masks. A layout box is not necessarily a proof of zero coverage. Scroll and transform can alter membership and support; a uniform update alone is not a universal invalidation rule.

`ARCH_DECISION` (0.8.0): a glyph-run record carries its baseline origin and a reference into a shared face table, in the same way transforms and clips reference shared tables. Family, size, weight, style and metrics live once per face, not once per text record. Text `bounds[]` are ink bounds computed from face metrics and decoration extents, not a fixed fraction of the font size (§10h). In the current AoS record this begins as a `baseline` field on text items.

### The mathematical pixel contract

`ARCH_DECISION` (reference semantics [R10]): let p=(x,y) be an output sample position and θ the complete relevant environment (time, opacity, scroll/transform, geometry, clip, material, backdrop, resource versions, output format). A pure semantic function evaluates a scene expression E at (p, θ); side effects, allocation, GPU dispatch and scheduling are outside this definition.

For normalized SDR in a declared compositing color space, an operator is L=(c,τ), with c a three-component premultiplied color and τ=1−α. Its valid domain is 0≤τ≤1 and 0≤cᵢ≤1−τ. This bounded domain is not automatically valid for HDR or extended-gamut values.

The action on a premultiplied backdrop x is T_L(x)=c+τx. The front-over-back composition is:

$$
A\circ B=(c_A+\tau_Ac_B,\tau_A\tau_B).
$$

This is an affine transmittance monoid in exact real arithmetic: identity I=(0,1); associativity (A∘B)∘C=A∘(B∘C); opaque left absorption τ_A=0 ⇒ A∘B=A. Composition is **not commutative**. The alpha is recoverable from transmittance; RGBA composition follows the same action. For a front-to-back sequence indexed from 1:

$$
E_c=\sum_{i=1}^{N}c_i\prod_{j<i}\tau_j,\qquad E_\tau=\prod_{i=1}^{N}\tau_i.
$$

Over an opaque backdrop b, C=E_c+E_τ b. For a transparent backdrop with alpha α_b, output alpha is 1−E_τ(1−α_b). Output encoding, unpremultiplication when required, color conversion, clamp, rounding and dithering are separate explicit operations; define Q for the actual target. Do not assume all CSS color operations use linear RGB or that a real-number identity guarantees identical output bytes.

An isolated opacity group is evaluated internally, then scaled:

$$
G_a(c,\tau)=(ac,1-a(1-\tau)).
$$

For a single nested child group with no intervening operation, G_a(G_b(X))=G_{ab}(X). In general G_a(A∘B)≠G_a(A)∘G_a(B). The latter is valid pointwise when one child is identity; geometric disjointness must imply that condition including antialiasing.

#### Geometry, sampling and nonlocal boundaries

For a supported invertible transform M_i(θ), a device point maps to a local coordinate q_i=π(M_i⁻¹[x,y,1]ᵀ). This is a specification sketch, not a complete CSS 3D or singular-transform implementation. Let coverage γ and clip/mask coverage χ be defined by the correct sampling semantics and material have straight color u and alpha a. For a primitive whose declared coverage composition is multiplicative, its sampled transfer is (aγχu, 1−aγχ). Do not replace exact joint coverage by a product of independently averaged masks unless equivalence is established. SDF approximations, glyph atlases, gradients, images and color conversion belong to the sampling contract, not to the algebra proof.

A candidate rounded-rectangle SDF in local coordinates q, with half-extents b and radius r, is d=length(max(abs(q)−b+r,0))+min(max(v_x,v_y),0)−r, where v=abs(q)−b+r. A clamped ramp 0.5−d/w is only a coverage approximation; correct device-space footprint, transformed edges and CSS radius rules require a judge. Vector winding/fill rules and antialias integration, glyph sampling and image interpolation require independent specifications. They are not implied by affine compositing.

Reference expression operators are identity/constant, primitive sample, ordered over, isolated opacity, parameterized opacity and explicit unsupported boundaries. Blend modes dependent on the backdrop cannot generally be represented by a single affine transfer. Spatial filters depend on neighboring positions, not just p; e.g. a normalized convolution kernel acts on premultiplied color and alpha with the specified boundary rules. Preserve the required dependency halo and isolation. For a backdrop-dependent blend function B(s,d) in the appropriate color space, source-over premultiplied output has color τ_d c_s + τ_s c_d + α_s α_d B(c_s/α_s,c_d/α_d) and transmittance τ_s τ_d; zero-alpha cases must avoid undefined division and follow the normative blend behavior. This general operator is not part of the verified affine fragment. A filter may be fused, tiled or materialized only when the full semantics are preserved. Arbitrary CSS effects, nonnormal blend, text and images are outside the current AR-SCC proof/runner fragment.

### SCC and AR-SCC: the rendering compiler

SCC reduces surface traffic by evaluating eligible compositing locally. AR-SCC first reduces the **expression** using the semantics above, then lets the executor choose direct rendering, fused compute, a fragment/tile-local path, retained compositing or tight multipass materialization. The two optimizations are distinct and independently ablatable.

| Rule (stable name within this section) | Transformation / precondition | Status and obligation |
|---|---|---|
| ARSC-R1 spatial pruning | Replace a sample by I only if its entire support is absent from the region/environment. | Conditional Lean theorem prune_empty_sample; geometry predicate and overflow/AA support not end-to-end proved. |
| ARSC-R2 identity elimination | I∘X=X; X∘I=X; G₀(X)=I; G₁(X)=X. | Exact real model; validate clamped inputs, scope and isolation. |
| ARSC-R3 exact occlusion | τ_A=0 everywhere relevant ⇒ A∘B=A. | opaque_absorbs, region_occlusion; coverage and dependencies must be established, not inferred from alpha alone. |
| ARSC-R4 group reduction | G_a(G_b(X))=G_ab(X); disjoint flatten only if each point has at most one nonidentity child. | opacity_nested, flatten_disjoint, region_flatten; overlap counterexample. Preserve group order, boundaries and isolation. |
| ARSC-R5 constant folding | Fold adjacent compatible constant transfers by composition. | foldOver_sound, reduce_sound; geometry, coverage, clips and scope must agree. Equal rectangles alone do not justify folding fractional coverage. |
| ARSC-R6 adaptive execution | Select a semantically legal method under memory/time/capability constraints. | Empirical, not a theorem of optimality. Current heuristic not validated on genuine held-out workloads. |
| ARSC-R7 certified skip | Equal output codes over a conservative interval; reuse only a valid retained result. | certified_early_exit, quantized_interval; numerical error and output encoding still require certification. |
| ARSC-R8 partial evaluation | Single varying isolated opacity ⇒ F(a)=K+aV. | parametric_exact; dense K/V experimental, sparse spatial form open. |
| ARSC-R9 ordered incremental tree | Reassociate without reordering; update affected ancestors only. | treeEval_eq_evalStack; pointwise C tree tested, spatial scalability open. |
| ARSC-R10 numerical soundness | Relate exact semantics to finite precision, conversion and quantization. | Open; empirical errors are not a machine-level proof. |

The current C compiler exposes separate AR_SCC_* ablation flags; `ArSccPlan` has maximum 1024 ops and 64 group depth. It emits rect and group begin/end operations, tracks counts/reasons and returns a materialized/fallback mode on unsupported input. This is not a verified general bytecode implementation. Validate group balance, all match indices after rewrites, bounds/overflow and resource handles; if a limit is exceeded or validation fails, use the original unreduced painter, not a truncated plan. Text/image and unsupported effects must not disappear. Use conservative support at AA boundaries; same-geometry folding and offscreen group pruning need independent tests against original input, including overflow and fractional geometry. Any suspected implementation mismatch blocks enabling the affected rewrite by default.

Batching, damage tracking, resource lifetime analysis and direct hardware rendering remain useful; they are not replaced by algebra. Paint order, hit testing, layout observables and semantic IR must not change when a visual optimization removes a contribution.

#### Certified early exit and invalidation

For a front-to-back prefix with accumulated scalar channel c, remaining transmittance t≥0 and unknown normalized tail u∈[0,1], the final channel lies in [c,c+t]. If the actual scalar encoding Q is monotone and Q(c)=Q(c+t), every intermediate value has the same code. Lean's certified_early_exit proves this under its assumptions. Test every relevant channel including alpha; if encoding couples channels, use an appropriate conservative multidimensional bound or do not skip. Floating-point error must enlarge the interval safely.

The naive rule t<1/512 is **rejected**: c=0.4995, t=0.001 crosses the UNORM8 midpoint, 127→128. A small error is not proof of identical quantized output. Approximate modes are separate, explicit and never called exact.

A region whose complete dependencies did not change may reuse a retained result; a new swapchain image is not guaranteed to contain previous pixels. Reuse requires buffer age/content validity, damage propagation and fence-safe ownership, otherwise redraw. A skipped internal calculation is not necessarily a skipped presentation.

#### Parametric partial evaluation

For a single varying opacity a of an isolated group G, with static composition A above and static backdrop B below, let α_G=1−τ_G. Then

$$
F(p,a)=c_A+\tau_A[a c_G+(1-a\alpha_G)B]=K(p)+aV(p),
$$

$$
K=c_A+\tau_AB,\qquad V=\tau_A(c_G-\alpha_G B).
$$

All quantities may depend on p; only a varies across the certified reuse interval. The result follows from parametric_exact. This yields constant arithmetic work per sample after coefficients are ready, not constant total frame cost. For multiple independently occurring opacity variables, expressions may be multilinear; repeated variables, geometry or backdrop changes need another analysis. Avoid exponential polynomial expansion by retaining bounded factored expressions and falling back when cheaper.

The experimental hot path is a vector multiply-add; a portable WGSL sketch (not the live shader):

```wgsl
fn eval_parametric(k: vec4<f32>, v: vec4<f32>, a: f32) -> vec4<f32> {
    return fma(vec4<f32>(a), v, k);
}
```

Two dense RGBA32Float coefficient textures at 2560×1600 cost 125 MiB logical payload (32 bytes per pixel). Experiment 003 records +129.1 MiB footprint delta. Target: share constant coefficients across exact regions, use analytic/factored functions for supported gradients/geometry, and selectively allocate dense edge/complex tiles only under admission. A region map has its own cost: coefficients + geometry + indices + boundary samples + metadata + transient construction. Invalidation must include scroll/transform, clip, group content, paint order, color space, backdrop and resource generations. No claimed compression ratio before measuring this total. Sparse representation is not implemented yet.

For n frames with unchanged coefficients, the model breaks even only if n(C_base−C_eval)>C_prepass+C_other, where C_other includes compile, upload, retention/invalidation and any additional costs. If the denominator is nonpositive or budget is insufficient, do not use it. The reported GPU-only estimate of four frames is exploratory; the measured baseline did not run the same opacity trajectory.

#### Ordered incremental monoid tree

A balanced tree stores composed transfers in original front-to-back order. Its root equals the sequential fold by associativity (treeEval_eq_evalStack). One leaf update recomputes only ancestors: O(log N) for a balanced tree with cached children. For N=512 the C test records 9 recombinations rather than 511 for full sequential reduction; this is operation count, not a frame speedup. A pointwise tree of 2×512 16-byte transfers occupies 16 KiB excluding metadata; per-pixel copies of the tree would be unacceptable.

Target a bounded per-region or symbolic representation with dirty dependency versions, stable ordering and explicit group boundaries. Rebuild on structure change or when many leaves are dirty and a fresh fold is cheaper. Reassociation can change floating-point rounding. The reported FP32 drift below 1e-5 over 50 random updates is test evidence, not a global bound.

#### Adaptive planner and backend selection

Separate hardware capability tier (which APIs exist) from execution strategy (which valid algorithm costs least). For each region, build a candidate set satisfying semantic, precision, backend and resource preconditions. Choose a measured cost estimate of compilation + invalidation + CPU submission + GPU + presentation subject to peak/retained byte budget; do not blindly prefer fusion. Track expected reuse, format, overlap, group depth, bounds, register pressure, bandwidth and memory retirement. Candidates: direct/fixed-function, original SCC, reduced SCC, tile-local, tight multipass, retained/cache and parametric/incremental. Unknown features and failed checks take a valid fallback or a truthful unsupported result.

A materialized surface is sometimes the cheapest representation. The RGBA8 negative control in §11.3 is binding evidence against a universal fused shader. The current select_exec_mode heuristic and offline comparison are not a validated predictor: eval_planner.py hardcodes four strategy choices and reports 3/4 agreement and 8.3% maximum regret. Evaluate actual planner decisions and overhead against the strongest valid strategy on unseen fixtures before claiming accuracy.

Fallback must not silently replace CSS blur or change blending, text or other page semantics. SDF shaders, Dual Kawase blur and legacy CPU paths remain candidates whose quality, latency and support require verification. Explicit approximation experiments may measure quality separately. No change to #19 security or page GPU exposure follows from this renderer.

### Formal verification and the proof-to-code contract

`REPO_EVIDENCE` [R10]: Lean v4.19.0 + Mathlib, files ARSC/Core.lean, Compiler.lean, Quantization.lean, VectorAndTree.lean. The recorded audit of 23 declarations lists only propext, Classical.choice and Quot.sound, no sorryAx/custom axioms. Formal verification is now a measured part of the reference compiler, not an assertion of end-to-end verified rendering.

| Layer | Required evidence |
|---|---|
| Exact algebra | compose_assoc / composeRGBA_assoc, identity and opacity laws, opaque_absorbs, flatten_disjoint, parametric_exact, counterexamples. |
| Reference compiler | reduce_sound: eval s p (reduce e) = eval s p e; exec_compileExpr: bytecode execution equals reference evaluation. |
| Incremental and output | treeEval_eq_evalStack, remaining_bounds, quantized_interval, certified_early_exit, half_step_counterexample. |
| Actual compiler | Conservative executable precondition checker, matching source rule, valid paint order and fallback, independent original-IR oracle. Geometry and implementation equivalence not yet formally verified. |
| Numerical and backend | FP16/FP32 roundoff bounds, output encoding, FMA/reassociation/quantization and shader lowering; currently empirical, R10 open. |
| Web behavior | Pinned upstream WPT + independent match/mismatch and full-image tests including dynamic traces; local WPT-style fixtures are not upstream WPT. |

Each rule has a registry entry [R10] with theorem, exact preconditions, code path, positive and adversarial tests and numerical scope. Build proof artifacts with pinned Lean/Mathlib (`lake build`, `bash check.sh`, Audit.lean); reject sorry/admit, sorryAx or undocumented domain axioms. Bind evidence to exact source SHA, theorem assumptions and fixture hashes. An independent reviewer checks preconditions and counterexamples, not merely a successful build. Lean is a research/build-time dependency only; no theorem prover or benchmark agent belongs in the shipped runtime.

No enabled algebraic rule may gain correctness credit from comparing GPU output with CPU evaluation of the same reduced plan. Compare against the unreduced reference across the entire output, all tested dynamic parameter values, original CSS behavior and actual native presentation. Fail closed on unverified eligibility, invalidation or numerical uncertainty. Reference-model theorems do not establish every C rewrite or shader output; keep the distinction visible in every release and article.

### Draw on demand

`PROVISIONAL`: no rendering submission when nothing relevant changed. The scene and document state may still be needed for web semantics.

| Event | Required work (target) |
|---|---|
| Color/opacity changes | Invalidate dependent contribution; use valid reduced/parametric plan if eligible. |
| Scroll or transform | Update parameters, visibility, support, region lists and damage as needed; reuse only verified valid regions. |
| Text changes | Shaping and affected layout/scene; atlas and dependent regions invalidated. |
| Window/DPR/format changes | Revalidate geometry, coverage, output resources and coefficient keys. |
| Video frame/resource generation changes | Update resource handle, dependents and presentation. |
| Nothing relevant changed | No needless GPU submissions. |

### Visibility and memory policy

I3/I5/I6/I9 govern scene and transient plans. Decode images near needed display size when semantics permit; release unneeded outputs under pressure. Keep geometry needed for layout/JS. A frozen/discarded tab releases reconstructible GPU data, coefficients, tree nodes and tile caches; reconstruct lazily on thaw. Never retain raw GPU handles across device loss or epoch changes. Count all allocated capacities, not only used element counts, and account separately for allocated logical payload versus observed physical memory. Use checked arithmetic and fence-based retirement; unknown driver residency requires reserve. Zero intermediate targets is not zero GPU memory. Current live CPU raster plus staging path does not yet achieve the target of transform-only or newly-visible-strip rendering.

### GPU layer: `webgpu.h`

`PROVISIONAL`: In `0.7.0`, Hokka's backend abstraction is a C vtable (`hokka_backend.h`, §4.2) whose **Tier 1** modern GPU path is written against the standard `webgpu.h` C header, with deterministic fallback to **Tier 2** (OpenGL 2.1 / 3.3 or legacy DirectX batching) and **Tier 3** (`dlopen`/`LoadLibrary` graceful failure to `PlutoVG` / `Pixman` + `stb_truetype.h` blitting directly into `MiniFB` / `SDL2` / `SDL1.2` / `/dev/fb0`).

`LITERATURE`: the standard `webgpu.h` header, which defines the WebGPU C API, was declared stable with Chrome 141.
- Stability covers only the core API, not implementations' own extensions.
- Unwanted differences between implementations can still occur [37].

The header is a portable interface for implementations such as Dawn, wgpu-native and Emdawnwebgpu [38].

```mermaid
flowchart TB
    R["Hokka renderer · Goose"] --> H["webgpu.h · core API"]
    R --> S["C bridge · implementation-specific extensions<br/>init differences, IOSurface import"]
    H --> WG["wgpu-native<br/>starting point"]
    H -.-> DW["Dawn<br/>pluggable fallback"]
    S --> WG
    S -.-> DW
    WG --> M["Metal · Vulkan · D3D12"]
    DW --> M
```

- **Start: wgpu-native** [39]. Light, and proven in Firefox and Servo. By the project's own note, it doesn't yet fully implement the stable header; the differences are mostly in initialisation. Those differences are kept in the C bridge.
- **Fallback: Dawn** [40]. Ahead on features, with more detailed error messages. Its biggest drawback, a heavy build, is lighter now: since Chrome 141, prebuilt binaries are published, including an .XCFramework package for Apple [37].
- **A finding that could change the decision.** Dawn can import an IOSurface as a zero-copy texture through its `SharedTextureMemory` extension, and its macOS video tests use that path [40]. The wgpu-native equivalent is an `OPEN_QUESTION`. Because YouTube's zero-copy path (§10) is a core feature for Hokka, **E10 decides the default implementation on Mac.** If wgpu-native can't deliver zero-copy video, Dawn becomes the Mac default.
- **Portable host bridge *(0.6.2)*:** Native shells (macOS, Windows, Linux) share two pure-C modules under `host/` so neither Scene IR traversal nor WebGPU staging/retirement logic is duplicated across OS shells:
  - `host/scene_painter.{h,c}` translates visible Scene IR items (viewport culling, dead-draw empty-clip elimination, scroll-Y offset) into seven leaf rasterizer callbacks (`clear_canvas`, `push_clip`, `pop_clip`, `draw_rect`, `draw_text`, `draw_image`) with zero duplicate IR storage (Y5).
  - `host/wgpu_present.{h,c}` owns `WGPUDevice`, `WGPUQueue`, swapchain presentation, a bounded 2-slot `MapWrite | CopySrc` staging ring (`CopyBufferToTexture` instead of unbounded per-frame `wgpuQueueWriteTexture`), and non-blocking `wgpuDevicePoll` retirement (callbacks never call back into Goose, Y8). OS shells only create their native `WGPUSurface` (`CAMetalLayer`, `HWND`, etc.) and implement the 7 leaf rasterizer callbacks.

### Text, vectors and images

- **Text.** Preserve correct native shaping (CoreText on macOS, DirectWrite on Windows, HarfBuzz on Linux and the BSDs). Positions are engine-owned and decorations are scene geometry (§10h). A bounded, evictable GPU glyph atlas is a target (#50), not a completed part of AR-SCC. Rasterisation and upload costs, shaping, color glyphs, fallback and clipping must be measured. Text and decoded images currently take the unreduced native path when unsupported by AR-SCC.
- **Vectors.** `LITERATURE`: Windfoil computes the box-filtered winding number of quadratic Bézier contours in closed form, implemented with WebGPU. Reported results: reference coverage closer than Skia's and Slug's, with performance comparable to Slug [33].

  `PROVISIONAL`: as a single WGSL shader, it fits straight into the `webgpu.h` pipeline, so it is the first candidate for SVG paths, CSS shapes and large text. A library like ThorVG or Vello is added only if E9 finds Windfoil insufficient.
- **Canvas 2D.** No separate graphics library is used; it is built on the same scene primitives.

### WebGL, page WebGPU and security

- **WebGL:** through ANGLE (Metal back end). Its output enters the scene as a texture via IOSurface. Loaded lazily.
- **Page WebGPU:** exposed to V8 host Web API bindings through the same `webgpu.h` implementation as rendering.
- `OPEN_QUESTION` **The GPU process.** Opening WebGL and WebGPU to pages means opening the GPU driver to code from the internet. That is why Chrome keeps the GPU in a separate process. Hokka's process security (§7) ties this to the release gate; the cost of GPU isolation is measured by E16.
- `PROVISIONAL` *(0.5.1 correction)*: until GPU-process isolation is designed and measured, **WebGL and WebGPU are off in Hokka.**
  - The page sees the standard "not supported" result for `getContext('webgl')` and `navigator.gpu`.
  - The shell offers the user the option of opening that tab in the system engine (§10c). There is no automatic redirection (Y2).
  - Hokka's own renderer runs no page code, it only draws the scene, so it is not affected by this restriction.

### GPU memory counts toward the budget

`LOCKED`, an extension of I3: textures, atlases, intermediate render targets and buffers count toward the tab's memory budget (**Hokka** in the UI). When a tab becomes **Frozen**, its scene stays and reconstructible GPU data go (I9). This includes any retained K/V coefficients, reduction-tree summaries, atlas allocations and tile output belonging solely to that tab; shared resources retain explicit consumers. When the user returns, pixels are regenerated from the scene. Actual GPU lifetime/reclamation must be verified per backend.

### Deferred

- **HTML-in-Canvas.** `LITERATURE`: not a standard yet; in Chrome it runs as an origin trial until Chrome 160 [35]. It defines marking canvas elements with a `layoutsubtree` attribute, one drawing method each for 2D, WebGL and WebGPU, and a paint event [34].

  `DESIGN_INFERENCE`: in Hokka an element is already a scene subtree, and turning it into a texture is cheap. If it becomes a standard, it is added.
- **Native Metal fast paths** (such as memoryless attachments), only if measurement shows `webgpu.h` isn't enough, and only in the C bridge.

---
## 10c. Escape hatch: the borrowed engine

*(0.2.0)* `PROVISIONAL`.

### The problem

The Hokka engine won't open Discord on day one. But the user needs a browser that works today, and the judge needs real use. Both easy answers kill Hokka:

- **"Don't use it until it's finished"** → no product for years.
- **"A shell on top of WebKit"** → Hokka's question is never asked (§13).

### The decision

> **0.4.0 change (Y1, Y2).** Automatic redirection was removed.
> - **The default engine is Hokka for every tab.**
> - **The site report card doesn't pick an engine.** It only shows a warning: "this site hasn't passed its report card in Hokka yet".
> - **The borrowed engine opens only when the user explicitly says "open in the system engine"** for a tab.
> - **It isn't tied to the core.** It is a removable feature living in the shell, and no architectural decision depends on it.

The borrowed engine is the system WebView, where one exists: WKWebView on macOS, WebView2 on Windows, WebKitGTK on Linux. It is not embedded in the Hokka core. Its shell adapter, packaging dependency and extra process cost are counted separately.

```mermaid
flowchart LR
    U["URL"] --> Q["Hokka engine<br/>always the default"]
    K["Site report card §4a"] -.->|"warning if not passed yet"| Q
    USR["User"] -->|"explicit request<br/>for this tab"| B["Borrowed engine<br/>system WebView"]
```

### Why per tab?

The fourth external proposal suggested drawing some things in a frame with Hokka's renderer and others with Skia. It was rejected (§13):
- Draw order, clip and blend rules don't allow a frame to be split arbitrarily.
- That path needs a WebKit or Chromium fork.
- The result would be the worst of both worlds: fork maintenance, and not owning the DOM.

The tab boundary is clean: a tab is either entirely Hokka or entirely borrowed.

### Rules for the borrowed engine

| Rule | Application |
|---|---|
| Same lifecycle (§6) | Destroying the WebView corresponds to the "On disk" or "Discarded" state. Navigation history is kept and rebuilt. |
| Same budget (I3) | All measurable process and GPU resources associated with the WebView count toward Hokka. If full accounting isn't possible, the uncertainty and an upper estimate are disclosed. |
| Visibility | The tab is marked "borrowed engine" in the UI. It is never hidden from the user. |
| Mods | Style and page mods work through the system's script injection. `on_request` works only as far as the system allows (content rule lists on macOS). |
| Honesty | The memory contract and Chromium comparisons (E1) are made **only with tabs running the Hokka engine**. The borrowed engine's low memory doesn't prove Hokka's thesis. |

### Metric: Hokka engine share

> **Hokka engine share** = active tab time spent in the Hokka engine / total active tab time.

It is reported in every release. The escape hatch is a crutch, not an engine, and the measure of how we get rid of it is fixed from the start. The share is expected to rise from release to release.

### Costs

- **Risk of a permanent crutch.** Because it's easy, the borrowed engine may never shrink. Defence (0.4.0): the borrowed engine never opens automatically, and its share is reported every release.
- **WebView2 is Chromium-based.** On Windows, the borrowed engine is exactly the engine we are escaping. It is accepted because it is temporary.
- **WebKitGTK isn't installed on every Linux.** Without it there is no escape hatch.
- **The borrowed engine's memory isn't under Hokka's control.** Hokka only controls when the engine exists.

---

## 10d. Semantic IR: what the page means

*(0.4.0)* `PROVISIONAL`. An application of Y1, Y5 and I1.

### Why a second IR?

The Scene IR answers "what should be drawn?". But the GPU isn't the only reader of a page. All of these want the same page's **meaning**:
- the screen reader;
- the keyboard;
- an agent;
- find-in-page;
- reader mode;
- copy-paste;
- the developer who wants to know what search engines will see.

These two questions need different data, different invalidation and different lifetimes. Putting both into one IR bloats both: the GPU path carries role and name fields, and the screen reader is woken on every colour change.

```mermaid
flowchart LR
    DOM["Indexed DOM<br/>+ shared styles"] --> LAY["Layout"]
    LAY --> SC["Scene IR<br/>what to draw"]
    DOM --> SE["Semantic IR<br/>what it means"]
    SC --> GPU["webgpu.h"]
    SE --> AX["Platform accessibility<br/>VoiceOver"]
    SE --> AG["Agent query"]
    SE --> FIND["Find-in-page,<br/>reader mode, copy"]
    SE --> SEO["SEO inspector,<br/>headless semantic mode"]
    SC <-.->|"joined on dom_slot<br/>(hit-testing, coordinates)"| SE
```

Neither IR stores the other's data. Their common language is the DOM's generational identity (`dom_slot`, §5).
- If a screen reader wants an item's on-screen box, the box comes from the Scene IR.
- If a click asks which link it landed on, the answer comes from the Semantic IR.

The two are joined through `dom_slot`.

### Layout

Like the scene, it is contiguous arrays, not an object tree (I6). **Not every DOM node is a semantic node:** meaningless `div`s and `span`s are folded away. Only these get records:
- landmarks and headings;
- links, buttons and form controls;
- images, lists and tables;
- paragraph-level text blocks;
- elements given meaning by ARIA;
- live regions.

```text
Semantic IR (conceptual)
  role[]        : u8    landmark · heading(1–6) · link · button · textbox · img · list · listitem
                        table · cell · paragraph · live · …
  flags[]       : u8    focusable · hidden · expanded · checked · disabled · lang/dir change
  dom_slot[]    : u32   source DOM identity (generational handle)
  parent[]      : u32
  first_child[] : u32
  next[]        : u32
  name[]        : u32   → name table: zero-copy range into DOM text, or a computed-name buffer
  target[]      : u32   → link table: resolved URL, rel (nofollow, ugc, sponsored), hreflang

Document record (one per document)
  title · lang · dir · description · canonical · robots · viewport
  hreflang[] · og/twitter fields · JSON-LD blocks (raw range; parsed when needed)
```

`DESIGN_INFERENCE`: about 22 bytes per record. The ratio of semantic nodes to DOM nodes varies by page. On a page where it is 10–30%, that comes to a few bytes per DOM node. This is an estimate; E11 measures it.

### When is it computed?

- **The document record is filled during parsing.** It is cheap, and the tab strip, history and bookmarks already need it.
- **The rest doesn't exist until someone asks** (I1). It is built when a consumer attaches:
  - a screen reader turns on;
  - an agent makes a query;
  - find-in-page starts;
  - the SEO inspector opens;
  - headless mode runs.
- **Accessible-name computation is lazy too.** The AccName algorithm [47] runs only for the node whose name is requested, and writes the result into the name table. Because `aria-labelledby` can point at a hidden node, reading the visible text isn't enough; the name is computed with the full algorithm.
- **Changes leave a dirty mark.** A DOM mutation dirties the relevant semantic subtree; recomputation happens on the next query (demand-driven computation, [48]).

### Separate invalidation

| Change | Scene IR | Semantic IR |
|---|---|---|
| Colour, background, shadow | The relevant record updates | Untouched |
| Scroll, transform | The transform updates | Untouched |
| `aria-label`, `alt`, `role` | Untouched | Name or role recomputed |
| Text changed | Glyph run and affected layout | Length of the name range; nothing else if zero-copy |
| `display: none` | Records removed | `hidden` flag; the subtree leaves queries |
| `<title>`, `<meta>`, `<link rel=canonical>` | Untouched | Document record |
| Focus changed | Focus ring drawing | Focus notification to the platform |

### Lifetime and sleeping tabs

- **Open tab:** the Semantic IR lives as long as a consumer is attached.
- **Frozen tab:** the Scene IR's textures go first (I9). The Semantic IR is small; it stays unless there is memory pressure.
- **On disk (§6):** a compressed copy of the document record and the semantic arrays is written along with the DOM sleep. So **sleeping tabs can be searched without waking JS**.
  - A question like "which page did I open last week that mentioned X?" is answered from semantic data alone.
  - The content is limited to how the tab was when it went to sleep, and is shown to the user that way.
  - In a private session, nothing is written to disk.

### Security and privacy

- The value of password fields never enters the name table.
- Every origin's frame has its own Semantic IR; an agent query can't read another origin's frame without the user's permission.
- Agent authority is granted to the tab the user chose, not to the page. Read-only and action are separate permissions.
- No agent identity or attribute is written into the page; no trace the page could observe is left behind.
- An agent action invokes the same activation path a human uses. If a navigation happened in between, the result is "stale target", never a wrong click.

---

## 10e. SEO: Hokka and search engines

*(0.4.0)* `PROVISIONAL`.

### Facts first

`LITERATURE`
- Google Search runs JavaScript with an evergreen version of Chromium [45]. When resources allow, a headless Chromium renders the page and runs its JavaScript. Googlebot crawls the links in the rendered HTML and indexes the page with that HTML [45].
- CrUX, the field data for Core Web Vitals, is collected from real Chrome users' experience and used by Google Search in its page-experience ranking signal [46]. Other Chromium browsers (Edge, for example), Chrome on iOS and Android apps using WebView don't contribute to this dataset [46].

`DESIGN_INFERENCE`
- Hokka users' visits don't enter CrUX. Hokka **can't change any site's ranking** and shouldn't try.
- Google sees the page with Chromium, so what Hokka "sees as a browser" doesn't have to match what Google sees. Hokka's SEO output is always verified against Chrome (the semantic oracle, §4a).

So Hokka's role in SEO has three parts. All three read from the Semantic IR. There is no separate engine state, and the cost is zero when they're off.

### 1 · SEO inspector

A mod (I7) that reads the Semantic IR's document record and link table:

| Check | Source |
|---|---|
| Are `title` and `description` present; their lengths | Document record |
| Consistency of `canonical`, `robots` / `noindex`, `hreflang` | Document record |
| Heading hierarchy: a single `h1`, skipped levels | Semantic IR roles |
| Link graph: internal/external, `nofollow`/`ugc`/`sponsored`, broken anchors | Link table |
| `alt` coverage on images | Semantic IR |
| Structured data: JSON-LD block syntax and schema.org type [49] | Document record |
| `lang`, `viewport` | Document record |
| **Source HTML vs rendered content:** text and links that appear only after JS runs | The difference between the Semantic IR at parse time and now |

The last row is unique to Hokka. Because the Semantic IR can be read twice, at parse time and after JS runs, it shows directly the content a search engine won't see until its render stage.

The inspector **gives no ranking score**. We don't know Google's ranking decisions; the inspector only lists observable facts.

### 2 · Lab Web Vitals

Hokka's own engine measures with its own timestamps:
- **LCP candidate:** the largest text block or image in the viewport, at the frame where it was first drawn in the Scene IR.
- **CLS:** scene records whose position changed between two frames, and their share of the viewport.
- **INP:** time from user input to the presented frame.

These are **lab** values. They don't replace Chrome's field data, and they don't have to match Chrome DevTools. They are labelled that way in the UI and in reports. E13 measures the difference from Chrome.

### 3 · Headless semantic mode

`hokka --semantic URL` does the following, **without ever starting the Scene IR, textures or the GPU**:
1. parses the page;
2. styles it;
3. runs its JavaScript (after M3);
4. lays it out.

It produces the rendered HTML, a JSON dump of the Semantic IR, the link set and the document record.

Uses:
- A quick answer for a developer about their own site: "what's there after JS?"
- A light prerender, or an on-site search index, for their own site.
- A local search index for their own browsing history, in the same format as sleeping tabs.

`DESIGN_INFERENCE`: with no GPU, textures or scene, it is expected to use much less memory than a headless Chromium. This is an estimate; E12 measures it. It doesn't replace what Google sees: its output is always presented next to headless Chrome's output.

### What we won't do

- No ranking predictions or "SEO score".
- No rewriting pages for search engines.
- No sending data about visited pages anywhere.

---

## 10f. Self-hosted `Hokka UI` and thin platform shell (0.7.0)

`ARCH_DECISION` (closes Open Question 6 in §14).

- **Zero external GUI frameworks:** Hokka takes no GPUI, Slint, Electron, GTK, or Qt dependencies (Y4, Y5, I1).
- **Thin OS shell:** The platform layer acquires only a raw window handle/surface and forwards input events:
  - `Cocoa` on macOS
  - `Win32` on Windows
  - `Wayland` / `X11` / `DRM` on Linux
  - `MiniFB` / `SDL` fallback on zero-GPU, BSD, or legacy OS targets (§4.2)
- **Self-hosted browser chrome:** Tabs, the `⌘L` command palette, memory inspector, and settings are written in clean HTML/CSS/JS and rendered on top of the web viewport using Hokka's own `Scene IR` pipeline (§10b).
- **Unified effects and isolation (target):** browser chrome may use the same semantics-preserving SCC/AR-SCC execution strategies (§10b), with privileged shell authority separated from untrusted web origins (§4.1, §7). No silent CSS degradation; any explicitly chosen shell theme approximation is distinct from web-content semantics. OS accessibility reads Semantic IR (§10d).

#### HOKKA_UI — one UI path (owner decision, 10 December 2026)

`ARCH_DECISION`: Hokka UI is the **only** path for browser chrome. New chrome features (tabs, address bar, command palette, memory inspector, settings, downloads, history, context menus, DevTools) are built once in Hokka UI. Native per-OS chrome (`macos/Hokka*.m`, `windows/hokka_ui.cpp`, the Linux shell's chrome) receives bug fixes only and is deleted surface by surface as each Hokka UI replacement passes E23. Until that happens the native chrome stays the shipped UI; the decision does not claim the migration is done.

#### L10N — one catalog, one core, every shell (#238)

`ARCH_DECISION`: user-visible chrome text is never a literal in Goose or host code. It is a semantic ID (`chrome.settings`, `menu.inspect`, `reason.idle`) resolved by the portable C99 core in `core/hokka_l10n.{h,c}` from immutable UTF-8 tables generated at build time from human-readable JSON (`i18n/catalogs/{en-US,tr-TR,de-DE}.json`, via `scripts/gen-l10n-tables.py`). There is no runtime JSON parsing, ICU, or gettext. Ordinary lookup by numeric ID is O(1) and allocation-free (borrowed pointers into read-only tables); name lookup is a binary search. Messages support `{name}` parameters and `{name, plural, one {...} other {...}}` with `#` (en/de: `one` iff n == 1; tr: always `other`, per CLDR cardinals). Unknown placeholders stay visible; truncation never splits a UTF-8 sequence.

Switching is process-wide and instant: the Settings popover's Language row cycles en → tr → de, the shell calls `hokka_ui_locale_set`, persists the tag (`host/l10n_settings.c`: `$XDG_CONFIG_HOME/hokka/language.txt` or `~/.config/hokka/language.txt`, `%APPDATA%\Hokka\language.txt` on Windows), resets the chrome document fingerprint, and redraws. The page document, URL, scroll, and JS state are untouched — no reload, no restart. Startup order is persisted choice → system detection (`host/l10n_detect_posix.c` for Linux/macOS/BSDs, `windows/l10n_detect_win.cpp` for modern Windows, whose legacy ANSI path also covers the Windows 95 shape) → English fallback. The core stays UTF-8 everywhere; legacy Windows presentation converts at the edge (`hokka_l10n_utf8_to_ansi`). Goose reaches the catalog only through leaf `extern fn`s (`core/l10n.goose`, `core/hokka_l10n.c`) [M:Y8]; concurrency is safe because readers load one volatile locale byte per call over immutable tables. `scripts/check-hardcoded-strings.py` (in `make test`) fails when human-language literals reappear in migrated files. Verification in #238 is Linux x86_64 only; Windows 95, modern Windows, macOS, OpenBSD, NetBSD, and FreeBSD adapters are written and compile-guarded but **untested** until run natively.

#### SHELL_CONTRACT — what a shell owns

The shell side is declared in `host/hokka_platform.h` (shared with the porting kit, §4.3); there is no second header. A shell owns only:

- window, surface and device-pixel ratio; resize and close;
- input translated to `HokkaEvent`: keys as HID usages of the physical key, committed text as Unicode scalars (`TEXT`), IME composition (`PREEDIT`), pointer, wheel, focus; AltGr is its own modifier, never Ctrl+Alt;
- OS services Hokka UI asks for by intent: clipboard, cursor shape, IME caret rectangle, window drag/button regions, file dialogs, accessibility notifications from Semantic IR (§10d).

Everything else (layout, painting, text geometry, focus order, text editing, menus) is Hokka UI. A shell's painter draws glyphs at the baseline origin it is given and never derives positions itself (§10h). Acceptance: every shell emits the byte-identical canonical input trace for the same scripted action (`judges/input_trace/script.golden`), the byte-identical canonical paint trace for the same Scene IR (PAINT_TRACE, §12.1c), and the privileged chrome document is unreachable from web origins (§7, #19).

---

## 10g. Character encoding: reuse a conformant decoder

`ARCH_DECISION` — first application of DEPENDENCY_CONTRACT (§4.3). The existing hand-written `core/encoding.goose` is a partial decoder, not the specification. Adding individual language patches is not the migration strategy.

The reviewed implementation recognises a limited label set, lacks Shift_JIS, EUC-JP, ISO-2022-JP, GBK, GB18030, Big5 and EUC-KR, maps ISO-8859-9 separately from Windows-1254, has an incomplete Windows-1251 table and consumes malformed UTF-8 byte-by-byte. Its meta scan can misread arbitrary content attributes as charset declarations. These are inspection findings, not a passing test.

**Preferred candidate:** [Lexbor Encoding](https://github.com/lexbor/lexbor) (C). Evaluate only its encoding module and necessary common/port sources, pinned and reviewed. Do not import its HTML, DOM or CSS engine. encoding_rs is an independent test oracle, not a new shipping Rust dependency. Existing V8 bindings are unaffected. If Lexbor fails the gates, report that and evaluate a conformant alternative.

```
raw bytes -> HTML encoding decision -> canonical encoding ID
             | selected, valid UTF-8 -> borrowed UTF-8 view
             | otherwise             -> bounded C decoder -> UTF-8
          -> Hokka tokenizer -> DOM
```

Hokka owns HTML sniffing, confidence, parser restart policy and input lifetimes. Implement [WHATWG HTML](https://html.spec.whatwg.org/multipage/parsing.html) sniffing (BOM, transport MIME parameters, meta prescan with attribute/pragma rules, applicable fallback and confidence transitions); use [WHATWG Encoding](https://encoding.spec.whatwg.org/) for canonical labels, state machines, indexes and error semantics. Valid UTF-8 bytes alone do not prove UTF-8 was selected. No universal hard-coded fallback is claimed as conformance.

The adapter must be a narrow non-reentrant C leaf or run through the trampoline (Y8). Borrow selected valid UTF-8 only while the input owner guarantees its lifetime and BOM handling; otherwise use caller-controlled bounded output/chunk buffers and persistent decoder state. Preserve state across chunks and flush end-of-stream. Bound and account for retained raw bytes needed for sniffing/restart and tokenizer retention. Do not copy the whole document merely to cross the ABI. No global mutable decoder cache or mandatory threads. OOM must be observable, not silent truncation.

#### ENCODING_GATE — acceptance

- Relevant upstream WHATWG/WPT tests pass without altered expectations. Cover every canonical label and alias, all single-byte tables, multibyte/stateful encodings, conflicting BOM/HTTP/meta, pragma/duplicate attributes, late declarations, malformed and truncated input, every streaming split point in fixtures. Differential-test with an established independent oracle; fuzz bytes and chunk boundaries.
- Include Turkish, Japanese, simplified/traditional Chinese, Korean, Cyrillic, Arabic, Hebrew, emoji and combining marks. Verify decoded code points separately from font fallback, BiDi, shaping and line breaking. Malformed UTF-8 E2 82 41 must produce one U+FFFD then A; ISO-8859-9 label plus byte 80 must produce the euro sign. Screenshots do not replace byte tests.
- Compare base/head on the same target and equivalent UTF-8/legacy workloads. Proposed budgets, not measurements: no extra document-sized allocation on the validated borrowed path; no mandatory threads; aim for at most 64 KiB transient decoder scratch per active stream (input/output/shared tables separately accounted) and 512 KiB incremental idle resident footprint where measurable. Report peak allocations, RSS, table costs, throughput, binary size and build times. Budget deviations require explicit measured review.
- Verify modern and portable targets when available; report blocked targets individually. Linux results do not certify NetBSD, OpenBSD or Windows 95. An encoding pass does not certify rendering.
- Keep independent judges and implementation changes separate (I10). Attach exact base/head, reproducible before/after logs and compiler flags; visual multilingual integration evidence is separate.

This gate belongs to the HTML foundation workstream. No library integration, issue closure or release status is implied by this design revision.

---

## 10h. Text: one geometry (0.8.0)

`ARCH_DECISION` — TEXT_GEOMETRY. A browser that runs on every system cannot have a baseline per system.

### The problem, measured from the tree

| Party | Where the baseline goes today |
|---|---|
| `core/layout.goose`, `font_ascent()` | `0.75·em + (line-height − em) / 2`: assumes ascent plus descent equals 1 em, split 3:1, for every font |
| Linux/BSD painter | `y + 0.90·em`, through Cairo's toy text API with a fixed `"Sans"` face; `font-family` ignored, no shaping |
| macOS painter | `y + 0.92·em`, through CoreText |
| Windows painter | the font's own ascent, through `DrawTextLayout` at the line-box top |

No painter follows `line-height`. Linux measures with HarfBuzz and FreeType but paints with a different face, so line breaks are computed for glyphs that are not drawn. Decorations were placed with hard-coded per-platform offsets (Windows now uses native DirectWrite decorations, #261); lines are 1 px wide whatever the device-pixel ratio, Cairo strokes them across pixel boundaries, and the underline is painted after the glyphs. The cull and damage margin `0.40·em` is a guess for the same reason. These are inspection findings; the numbers that depend on specific font tables are to be confirmed by E24.

### Three stages, one owner each

```text
font-family list ─▶ font selection ─▶ shaping ─▶ rasterization
                    (platform)        (platform)  (platform, native AA)
                         │                │
                         ▼                ▼
                    table bytes      glyph IDs + advances
                         │                │
                         ▼                ▼
                 font table reader ─▶ layout: baseline, ink bounds ─▶ Scene IR
                    (portable C)       (Goose)
                                                   │
                                                   ▼
                                  scene_painter.c: decoration rects, pixel snapping
                                                   │
                                                   ▼
                                  backend: draw glyphs at (x, baseline)
```

Platforms keep what is genuinely theirs: finding fonts, shaping with their native engine, and antialiasing. Everything that decides *where* something goes is portable.

### Font metrics

Each backend supplies raw table bytes (`CTFontCopyTable`, `IDWriteFontFace::TryGetFontTable`, `FT_Load_Sfnt_Table`). One portable, non-reentrant C leaf (Y8) parses `head`, `hhea`, `OS/2` and `post` into:

```c
typedef struct {            // logical px at the requested size
    float ascent, descent, line_gap;
    float x_height, cap_height;
    float underline_offset, underline_thickness;
    float strikeout_offset, strikeout_thickness;
} HokkaFontMetrics;
```

The ascent/descent selection rule and every fallback for missing or zero values live in this one file. Native APIs do not agree on which tables they report, so their summaries are not used. Metrics are cached per face, bounded, and charged to I3.

### Baseline (CSS 2.1 §10.8.1)

- content height: `A + D` from the face;
- half-leading: `(line-height − (A + D)) / 2`, which may be negative;
- baseline offset from the line-box top: half-leading `+ A`;
- `line-height: normal`: `A + D + line_gap`;
- `vertical-align: middle` uses the face's x-height, not `0.25·em`.

Mixed faces on one line align on their real baselines. Layout stores the baseline in the Scene IR; no later stage recomputes it.

### Decorations

Computed once in `host/scene_painter.c` from the face metrics and the stored baseline:

| Line | Position | Thickness |
|---|---|---|
| underline | `baseline + underline_offset` | `underline_thickness` |
| overline | `baseline − ascent` | `underline_thickness` |
| line-through | `baseline − strikeout_offset` | `strikeout_thickness` |

The painter needs the device-pixel ratio. Position snaps to a device pixel; thickness is `max(1 device px, round(thickness · dpr)) / dpr`. Underline and overline are painted before the glyphs and line-through after them, through the existing `draw_rect` primitive, so no backend needs decoration code. Decorations propagated across a decorating box with its own face (CSS Text Decoration 3 §2), `text-decoration-color`, `-style`, `-thickness` and `text-underline-offset` follow in 0.8.x as portable code in the same place.

### Painter contract

`draw_text(context, face, x, baseline_y, utf8, length, color)`. No width or height hints and no decoration flags.

- **macOS:** `CGContextSetTextPosition(x, baseline)`.
- **Windows:** `DrawTextLayout` offset by the layout's first-line baseline, or `DrawGlyphRun` at the baseline. Native `SetUnderline`/`SetStrikethrough` (#261) is removed.
- **Linux/BSD:** shape with the same HarfBuzz/FreeType face used for measurement and draw with `cairo_show_glyphs` on a `cairo_ft_font_face_create_for_ft_face` face; faces come from fontconfig (§4.3).
- **Tier 3:** `stb_truetype.h` rasterizes; metrics still come from the reader.

### Generic families and the default face

`serif`, `sans-serif`, `monospace`, `system-ui` and the initial family are resolved through one portable table. A platform answers only "which installed face is the system sans-serif?". Hokka's own documents (welcome page, chrome) declare `font-family` explicitly instead of inheriting the initial face, which differs between the platforms today.

### What TEXT_GEOMETRY does not decide

Pixels need not be identical across platforms: antialiasing, hinting and subpixel positioning are native. Glyph *origins*, line metrics and decoration rectangles must be identical. Whether HarfBuzz shapes on every platform, so that glyph advances are identical too, is an open question (§14, item 48).

### Acceptance

See §12.1c and E24.

---

## 11. Experiments

Every experiment answers a question, and its result is written back into this document.
- **Done:** the R1–R3 engine-selection study, the V0 smoke test (§11.1) and the language gate (§11.2).
- **Still open:** E3, real Hokka integration.
- **Reported numbers aren't new-build performance.**
- **What H0 adds to every experiment:** the same build manifest, fixture hashes, environment, repetition count, distribution, raw data and failed runs.

```mermaid
flowchart LR
    subgraph MEM["Memory and engine"]
        E1["E1 · Chromium<br/>baseline"] --> E2["E2 · Indexed DOM<br/>load test"]
        E2 --> E3["E3 · V8<br/>real bundle + DOM"]
        E3 --> E4["E4 · Freeze and<br/>restore"]
        E5["E5 · Style speed<br/>vs Chrome"]
    end
    subgraph RENDER["Render · 0.2.0"]
        E6["E6 · First paint"] --> E7["E7 · Rendering<br/>compiler"]
        E9["E9 · Vectors<br/>Windfoil"]
        E10["E10 · Zero-copy<br/>video, webgpu.h"]
    end
    subgraph HATCH["Escape hatch · 0.2.0"]
        E8["E8 · Cost of the<br/>borrowed engine"]
    end
    subgraph LANG["Language · 0.5.1–0.5.2"]
        V0["V0 · One-way<br/>flow smoke test"] --> LG["Language gate<br/>Goose · Rust · C"]
    end
    MEM ~~~ RENDER ~~~ HATCH ~~~ LANG
```

### So far

Detailed numbers are in the repository, in `docs/m0-olcumler.md`. Only results that affect decisions are written here:

- **E1 done.** On ten public addresses, default Chrome used 2,117.54 MiB and a policy-tuned profile 1,204.41 MiB total RSS [43]. *(0.4.0 correction)* In the policy row, four variables change together, and the three consecutive samples aren't three independent launches, so the 913 MiB difference can't be pinned on one setting. The next E1 run separates the variables one by one.
- **E2 redesigned as v2.** The first version was too easy. On the DOM side, lazy slots and zero-copy text ranges cut memory by **24.5%**, and a trim policy was added to return freed pages to the system.
- **The style layer (M1b) works.** But at about 10 µs per element on Wikipedia, it is probably slow. The big gain from shared style records was measured against a naive baseline, not against Chrome; the Chrome comparison is in E5.

  *(0.4.0 correction)* Two numbers here have different denominators:
  - 83–90% of style time goes into **all of selector matching**;
  - 96% of the candidates entering the ancestor walk are rejected.
  
  The ancestor walk's own time is measured separately before a Bloom filter. The 99.6% agreement with Chrome is a comparison over 32 defined properties and tags that could be aligned.
- **Tree construction** *(0.4.0 correction)*: in WPT tree-construction, 1,688 of 1,973 cases pass. There are 65 in-scope failures, and the runner doesn't produce a failing exit code for them [43]. H0's first job: runners produce case IDs and failing exit codes.
- **Goose thread model** *(0.4.0 note)*: in the pinned Goose version, a `thread_fn` runs as a separate program instance, with its own data stacks and copies of the globals it touches. Only plain values with no references travel through queues [50]. Sending the DOM to a style worker goes against this model. Parallelism is sought through division of work (GPU command recording, image decoding, network), not through data sharing.

### 11.1. V0 smoke test: one-way flow (0.5.1)

`V0_EVIDENCE`. The goal was to test §9.2's riskiest assumption before writing it down (I8). The source and driver were shared [R4]; the Mac half is in a separate report [R5].

| | Linux half | Mac half |
|---|---|---|
| Environment | Linux x86-64, GCC 13.3, `-O2` | Apple M3 Pro, macOS, release |
| Goose | `a4b796d` (30 November 2026) | `96bc6e2` (the project's pinned version) |
| JS side | V8 mock: listeners are C functions | Real `rusty_v8` (`v8 136.0.0`); listeners are real JS |
| Memory measure | RSS (`/proc/self/statm`) | `phys_footprint` (`task_info`) |

The Goose side was the same on both platforms:
- one global `root struct` with six growable fields;
- the DOM and listeners;
- the dispatch state machine;
- trim exports.

The driver is a blind trampoline.

| What was tried | Result (both platforms) |
|---|---|
| Nested dispatch: a second dispatch (`focus`) and a DOM mutation inside an outer `click` listener | Correct order: `L1 F10 canceled:focus L2! (reported) L4 L6 default:click`; no error on re-entry into Goose |
| Removing / adding listeners during dispatch | The removed one wasn't called; the added one wasn't called in this dispatch |
| A listener throws | Reported, and the next listener ran (Mac: a real `throw`, `v8::TryCatch`) |
| Forced termination, outer listener | One frame torn down; the dispatch stack is empty |
| Forced termination, nested listener | Both levels tore down their own frames; no default action ran (Mac: a real `TerminateExecution` from a watchdog thread interrupted `while (true) {}`) |
| Teardown forgotten | The orphan frame shows up in a counter; `next` on the wrong frame returns a protocol error |
| Leaf `extern fn` | Allowed, works |
| Forbidden path: Goose → C → export | Goose stopped with a runtime error, exit code 1 |
| Call cost, 1M calls | Linux: ~2.05 ns (C → Goose export). Mac: 1.09 ns (Rust → export), **14.07 ns (real JS → bindings → Goose)** |

Trim (`root struct` fields, `trim_memory()` after filling ~125 MiB and shrinking):

| Stage | Linux RSS | Mac `phys_footprint`, C driver | Mac, with V8 alive |
|---|---:|---:|---:|
| Start | 1,880 KiB | 1,168 KiB | 5,073 KiB |
| Two fields filled | 129,980 KiB | 129,280 KiB | 133,185 KiB |
| Shrunk (before trim) | 129,980 KiB | 129,280 KiB | 133,185 KiB |
| After `trim_memory()` | 1,944 KiB | 1,200 KiB | 5,105 KiB |

After trimming, the fields went on growing normally.

**What it showed:**
- one-way flow works with real V8;
- nested dispatch and a real `TerminateExecution` leave the dispatch stack clean;
- the boundary cost is small;
- several growable fields live in one global `root struct` and return their freed pages to the system.

**What it didn't show** (V0's next steps):
- wrapper identity and GC (`node === node`, listener ↔ DOM cycles, E15);
- UTF-8 → V8 string copying;
- Promise/microtask ordering;
- ES modules;
- the pausable parser;
- multiple isolates and arbitrary close order;
- compaction + trim for holes in the middle of an array (E2 v3) *(0.5.2: partly covered by round 2, §11.2)*;
- real V8 on Linux and Windows.

### 11.2. The language gate: Goose vs Rust vs C (0.5.2)

`BENCH_EVIDENCE`.

**The question.** Before M3 (live web, V8, a large codebase), a fair worry was raised: is Goose a beautiful choice that will hurt at scale? The concerns were:
- a young, single-author compiler;
- whole-program compilation;
- agents that have little Goose in their training data;
- the Y8 rule spreading through the Web API surface.

The alternative on the table was rewriting the core in Rust.

**The method (I8).** Measure, don't argue. One shared kit [R6]:
- five browser-shaped workloads, with a C reference whose checksums are normative;
- the same shim for time and memory in all three languages;
- the same `-O2` everywhere;
- idiomatic code, single-threaded, no crates, no `unsafe` beyond the shim calls in Rust.

An agent on the target machine wrote the Goose version first, then the Rust version, logging every compile attempt. A second, harder round [R7] tested a module shaped like Hokka's real core.

#### Round 1: five workloads

Environment: Apple M3 Pro, Apple clang 17, rustc 1.89 stable, Goose `96bc6e2`. Median of 5 runs after 1 warm-up. All checksums matched in all three languages.

| Workload | What it imitates | C | Goose | Rust | Goose / C |
|---|---|---:|---:|---:|---:|
| W1 tree | Build a 2M-node index-arena DOM, DFS, 1M event-path walks | 158.1 ms | 198.7 ms | 218.9 ms | 1.26 |
| W2 tokenize | Generate + tokenize 32 MiB of HTML-like input with a state machine | 99.8 ms | 99.1 ms | 116.0 ms | 0.99 |
| W3 intern | 8M operations on an open-addressing atom table | 34.9 ms | 34.2 ms | 35.1 ms | 0.98 |
| W4 layout | 30 rounds of fixed-point (1/64 px) block layout over 500k boxes | 76.6 ms | 79.4 ms | 79.5 ms | 1.04 |
| W5 memory | Grow a 256 MiB array by pushing, then release | 22.5 ms | 22.9 ms | 42.1 ms | 1.02 |

| Other measure | C | Goose | Rust |
|---|---:|---:|---:|
| Peak RSS | 338 MiB | **265 MiB** | 338 MiB |
| W5: before → filled → after release | 82 → 337 → **337** MiB | 41 → 265 → **1** MiB | 82 → 337 → **337** MiB |
| Clean build | 0.11 s | 0.58 s | 0.17 s |
| Binary, stripped | 33 KiB | 103 KiB | 362 KiB |
| Source lines | 229 | 331 | 381 |
| Agent: compile errors until it built | (reference) | 2 (a bare enum match arm; a global constant array size) | 0 |
| Agent: runs until all checksums matched | (reference) | 1 | 1 |

**Memory release, explained.** C and Rust stayed at 337 MiB after `free`/`drop` and `malloc_zone_pressure_relief(NULL, 0)`. Inspecting with `footprint` and `vmmap` showed why: all 256 MiB stayed **dirty, with 0 B reclaimable**, split between two regions:
- 128 MiB `MALLOC_LARGE (empty)`;
- 128 MiB `MALLOC_REALLOC (empty)`.

This is macOS libmalloc keeping freed large blocks, not a property of C or Rust as languages; another allocator, or `mmap` directly, would behave differently. The finding that matters for Hokka is the other half: **Goose's data stacks grow in place, reuse pages from earlier work, and return them on `trim_memory()`.** The lower peak (265 vs 338 MiB) comes from the same property: no realloc copy holding the old and new block at once, and W1–W4's pages reused rather than retained.

#### Build-time scaling

Synthetic programs were generated in two shapes, because the shapes stress compilers differently:
- **tree:** one entry point and a call tree, which invites inlining;
- **flat:** every function is an `export`.

| Shape / size | C | Goose (goose + cc) | Rust |
|---|---:|---:|---:|
| tree 1000 / 2000 / 4000 functions | 0.8 / 1.4 / 2.5 s | 2.2 / 2.9 / 25.5 s (2.4 + 23.2) | 1.8 / 3.8 / 13.8 s |
| flat 2k / 10k / 20k functions (10k → 100k lines) | 2.2 / 11.0 / 21.9 s | 4.1 / 38.0 / 123.4 s (94.2 + 29.1) | 2.5 / 11.5 / 22.9 s |

The `cc` step on Goose's output is linear (29.1 s at 100k lines). The `goose` step was quadratic in the flat shape: 0.9 → 23.3 → 94.2 s.

**Profiling found one cause.** 99.92% of samples (9,163 of 9,170) were in `CodeGen::EmitExports()` → `CodeGen::Unique()` (`src/codegen_types.h`, lines 375–381 at `96bc6e2`; 369–375 at upstream `3fcfb2fd`). Here is why it is quadratic:
- every `export fn` asks for the same base names (`gs_export_arg*`, `gs_export_len`, `gs_export_result`);
- `Unique(base)` restarts at suffix 2 and probes a `std::set` each time;
- the total is O(E² log E) in the number of exports E.

Isolation experiments confirmed it:

| Variation | Result |
|---|---|
| 5,000 functions, 0 exports vs 5,000 exports | 0.30 s vs 6.26 s |
| Function body length | Linear |
| Same code split across 10 imported files | No change in the curve |

A minimal reproduction and a fix suggestion (a per-base next-suffix counter, O(1) amortised) were drafted for upstream [61]. The tree shape's large `cc` time is inlining blow-up in one huge generated function. It was 5 minutes with Ubuntu clang 18 on Linux, 23 s with Apple clang 17, and Rust shows the same tendency. It is a property of that synthetic shape.

**What it means for Hokka:** compile time grows linearly with code size. The only quadratic term is the export count, which Hokka keeps small by design (§9.2, export budget).

#### Round 2: a Hokka-shaped core

The harder test was a re-entrant event-dispatch engine with the real §9.2 ABI, implemented twice: `core.goose` and `core.rs` (a Rust staticlib). One `host.c`, acting as a V8 mock, drove both.

The core had to provide:
- generational handles (`gen << 32 | index`) with stale detection;
- capture/target/bubble dispatch with live listener lists and limit snapshots;
- `stopPropagation`, nested dispatch to depth 8, listener throws, and terminations with `abort_to`;
- `q_compact()` that removes unreachable nodes and dead listeners and bumps generations, plus `q_trim()`.

The scenario was 5,000 nodes and 50,000 outer dispatches, with sixteen deterministic listener behaviours. Listeners added and removed listeners, removed nodes, appended new ones, nested dispatches, threw and terminated, with compaction and trim every 5,000 dispatches. Six invariant tests ran with both cores.

| | Goose core | Rust core |
|---|---:|---:|
| Compile attempts until it built | **1** (0 Goose errors; one fix in `host.c`'s `goose_init` signature) | **1** (0 warnings) |
| Runs until the trace hash matched | 1 | 1 |
| Invariant tests | ok | ok |
| Result | `trace_hash=9c24c38c88eeba75 calls=31505 stale=42443 compacted_nodes=6091` | identical |
| Source lines | **324** | 433 |
| Run time (median of 3) | **696.0 ms** | 1,088.9 ms |
| Memory at end | **1,504 KiB** | 2,016 KiB |
| Hardest part | Writing dispatch as a `Frame` state machine (Y8); managing `Slot { gen, dense }` by hand in compaction | `thread_local!` + `RefCell` borrow discipline across every export; `as usize` conversions on every index |

#### What the gate decided, and its limits

`ARCH_DECISION`: **the core stays in Goose.**

| Question | Answer |
|---|---|
| 1. Fast enough? | Yes: 0.98–1.26× C; equal to or ahead of Rust everywhere |
| 2. Gives memory back? | Yes, better than the platform allocator under C/Rust |
| 3. Build stays fast? | Linear in code size; the export-count quadratic is a known, fixable bug |
| 4. Can agents write it? | Yes, at the scale tested; no worse than Rust in the hard round |

Limits, stated plainly:
- **n = 1.** One agent wrote both languages, on one machine, with one Goose version. A second model and a second author would strengthen the result.
- **Order effect.** Goose was written first both times, and the agent had the specification and `AGENTS.md`. Rust may have benefited from the second pass in round 2; Goose from the C reference in round 1.
- **Round 2's speed gap** probably reflects `RefCell` overhead and design choices more than code generation. It is not a general claim that Goose is 1.5× faster than Rust.
- **Program size.** Programs of 300–450 lines are not a 100k-line browser. Agent difficulty at scale (cross-module refactors, compiler errors in large files, debugging generated C) is still an open question (§14).
- **Bus factor.** The compiler's maturity and single-author risk are not measured by any benchmark; they are managed (§14).

**Re-run rule.** The kit is kept in the repository (`experiments/langbench/`). It is re-run when:
- the Goose compiler pin moves;
- a new agent model joins the fleet;
- before M3 and M5.

A regression of more than 1.5× against C on any of W1–W4, or a checksum mismatch, reopens the gate.

### 11.3. The Algebra of Pixels — Rendering experiments 001–003 (0.7.0)

`REPO_EVIDENCE` / `EXPERIMENT_REPORT`: reported local measurements and source audit, not a new independent rerun for this monograph. Preserve original raw artifacts under docs/research/rendering-001/ on the historical #114 branch and docs/research/rendering-002/ and -003/ on the merged research tree. PR #114 head cf524287 is historical; #122 (head b463d3a) and #123 (head 3b6c5da) are merged at this revision. Reported Experiment 003 results were first recorded at 20ea01d; later merge/head changes require fresh exact-SHA acceptance before any release claim.

#### Experiment 001 — Rendering investigation [R8]

The initial investigation recorded 101.47 MiB physical footprint for an empty Hokka window and roughly 287–291 MB peak in short active-scroll tests; the different original units/metrics must not be interchanged. R05 text scroll (8 s) reported 103.20 MB baseline → 288.69 MB peak → 116.52 MB recovery; raster p50 4.95 ms, present p50 11.93 ms. Reported 178 MB unmapped graphics ownership, 25.2–37.9 MB IOSurface and 12.5 MB pixel buffer are attribution observations, not additive categories or an unavoidable driver minimum. The ledger (58–70 MB in the report) did not fully account for GPU/driver allocations. The actual flat scene records were 104 bytes/item, not the proposed persistent SoA; the historic ledger charged 76 bytes/item. The reported 100k-rectangle CLI case used 9.92 MiB scene payload and 239.64 ms layout; these are historical observations, not current guarantees. CPU rasterization, upload staging, native graphics resource attribution and scroll retirement were open costs. Initial cross-browser observations used incomplete feature coverage, unequal security/process architecture and non-equivalent active work. They motivated research, not a product advantage.

#### Experiment 002 — Pixels as Programs [R9]

Apple M3 Pro, 18 GiB, macOS 26.1, battery/Low Power Mode enabled. Seven launches × 30 frames for the stronger Metal comparisons. Selected original SCC runner results (RGBA32Float private, 2560×1600):

| Workload | Multipass GPU ms | Fused GPU ms | Scratch MiB (MP → fused) | Physical-footprint delta MiB (MP → fused) |
|---|---:|---:|---:|---:|
| Nested depth 8 | 6.3896 | 2.5890 | 338.17 → 0 | 595.3 → 281.1 |
| Nested depth 16 | 11.2373 | 4.6340 | 551.39 → 0 | 808.5 → 281.0 |

The reported 314.2/527.5 MiB footprint savings apply to this multipass runner, not a universal baseline or the browser. Stronger two-surface tight multipass at 2560×1600 depth 8 RGBA32Float uses 125 MiB scratch and runs at 7.5043 ms; fused 3.7728 ms and tile-local 3.6983 ms. At 1280×800 depth 8 RGBA8, tight multipass is **faster** (0.2918 vs 0.9380 ms fused); scratch 8.12→0 MiB. RGBA16Float also shows cases where fusion loses. A cache-residency explanation is a hypothesis, not measured bandwidth/energy evidence. SoA compile micro-ablation reports 5.4–7.1 µs AoS vs 3.2–4.6 µs SoA, not an end-to-end authoritative IR migration.

#### Experiment 003 — The Algebra of Pixels [R10]

Apple M3 Pro Mac15,6, 18 GiB, macOS 26.1 (25B78), AC, Low Power Mode disabled. Seven independent launches × 30 measured GPU frames per configuration, rotated order, sampled CPU parity check. Old battery timing and new AC timing are not directly comparable. AC reproduction retains the RGBA8 multipass advantage (0.4151 vs 0.9867 ms fused); depth-8 2560×1600 SCC runner reports 8.6270 vs 3.2601 ms. The 640×400 result flips under changed conditions, a warning about generalization.

| RGBA32Float workload | Original SCC median ms | AR-SCC median ms | Fragment/tile-local ms | Operations before → after | AR-SCC vs original |
|---|---:|---:|---:|---:|---:|
| W02 depth 8, 2560×1600 | 5.6211 | 2.8785 | 2.8673 | 48 → 32 | 1.95× |
| W02 depth 16, 2560×1600 | 11.3226 | 4.9148 | 5.0528 | 96 → 64 | 2.30× |
| W02 depth 32, 2560×1600 | 7.0797 | 7.1804 | 6.9566 | 128 → 108 | slight regression |
| W07 occlusion 100, 1280×800 | 5.0000 | 0.1341 | not measured | 101 → 1 | 37.3× |
| W12 overlap 100, 1280×800 | 4.1416 | 2.7366 | 2.5265 | 102 → 74 | 1.51× |

W02 depths 8/16 deliberately contain reducible nested groups. W07 combines folding and occlusion; it is not a comparison with mature browser occlusion. Tile-local is competitive; depth-16 medians are too close to infer universal superiority. Raw summary includes IQR and p95; for depth 16 AR-SCC median 4.9148 (IQR 0.4010) and tile-local 5.0528 (IQR 0.1848), with reported p95 8.4687 vs 6.2493 ms. Lower median is not necessarily better frame pacing. AR-SCC and original SCC report the same footprint delta at each of these resolutions (305.1 MiB at 2560×1600, 164.2 MiB at 1280×800). Do not attribute Experiment 002's scratch savings to the new algebraic reductions.

Parametric W03: 7.0453→2.1654 ms, 16.553 ms prepass, 125 MiB coefficient payload, +129.1 MiB footprint delta. GPU-only break-even estimate ceil(16.553/(7.0453−2.1654))=4 frames. This is **exploratory**: the conventional path used a constant opacity while parametric varied it; no matched retained-compositor baseline. Spatial coefficient compression remains unimplemented.

Formal proof audit: 23 audited declarations, standard foundational axioms only, exact reals/rational counterexample. Reported 10/10 local WPT-style reftests, 1/1 parametric test, 20/20 seeded differential cases and R7/R9 C tests; 17/17 engine judges and build passed in the research report. These are not full WPT or a verified production GPU renderer. Runner's CPU parity check uses 129 sampled pixels of its compiled plan at the initial opacity; independently compare original input and complete outputs at every dynamic state to close that gap.

#### Browser comparison — exploratory only

| Fixture | Hokka MiB | Safari MiB | Chrome MiB | Firefox MiB |
|---|---:|---:|---:|---:|
| Nested opacity | 102.64 | 244.88 | 459.79 | 918.65 |
| Scrollable opacity page | 103.81 | 409.32 | 481.54 | 836.70 |

Reported seven rotated launches with JS and CPU AR-SCC opt-in. Hokka one process; competitors multi-process with stronger isolation. Source audit of run_browsers_003.py shows no actual controlled scroll injection or equivalent viewport/visual-output gate, different wait times, Safari profile/process attribution limitations and measurement failures representable as zero. These are load/settled footprint observations, not active scroll performance, equivalent-work or security-parity results; do not attribute the difference to GPU AR-SCC. Live shader integration is absent.

#### Evidence limits and next gate

- R1–R5 real-model laws and selected C implementation exist; prove/check real predicates, numerical bridge and original-scene correctness before default enablement.
- R7 interval theorem exists; exact GPU skip remains conditional on conservative finite precision and output pipeline.
- R8 factorization proved; dense coefficient experiment is a memory/time tradeoff, not a low-memory victory.
- R9 pointwise tree validated in model and unit tests; spatial invalidation and cost remain unmeasured.
- R6 oracle comparison uses hand-selected strategies; no genuine held-out planner validation.
- Energy, GPU traffic and full native frame times were not established. The research reviewer approved a research-in-progress PR, not a production release. Reported numerical errors (NUMERICAL_ERROR.md): FP32 up to 1.19e-7 within the 1e-4 gate, FP16 0.000486–0.000644 within 5e-3, RGBA8 fused ~0.001960 vs multipass ~0.004062–0.004399. These are sampled empirical observations, not conservative global error bounds.

Primary artifacts: [R8]–[R10]. The research record is complete enough to document the architecture and limits; E7 production gate stays open.

### E1 · Chromium baseline
**Question:** does memory really come from policy?

**Method:**
- Measure Hokka against default Chromium under the same conditions:
  - the same scenario (Discord + YouTube + 10 background tabs) and the same user interaction;
  - the same site isolation, codecs, resolution, extension state, cache and network profile.
- In a separate controlled experiment, change one at a time the variables used in the past: JIT off, process limit, site isolation and content blocking.
- Reduced security is explored only on local test fixtures. Without equivalent security, it doesn't count as a product comparison.

**Output:** two memory values and the difference. A large difference supports the thesis. This value sets the feasibility of the 1 GiB contract and the target ratio against Chromium.

**Note** (0.1.2): in current Chromium versions, `--disable-site-isolation-trials` alone may not turn off all site isolation. During the test, `chrome://process-internals` must confirm that isolation really is off.

**A hypothesis, not a target:** the external review suggests 35–50% of Chromium's total memory (a 50–65% saving) as a target. That is an estimate, not a measurement. Per I8, no success against Chromium is declared before measuring. The 1 GiB target is separate; this ratio is E1's hypothesis.

### E2 · Indexed DOM load test
**Question:** does a DOM held in a single array stay clean under hours of insertions and deletions?

**Method:** a minimal indexed DOM in Goose, with a Discord-like load generator: keep adding messages, delete old ones, run for hours.

**Output:** a memory curve over time, the hole ratio, compaction time.

### E3 · V8: real Hokka, real bundle, and JIT profile

**Status:**
- The engine was chosen through R1–R3; product integration is open.
- R2/R3 used different V8 builds and short synthetic workloads.
- Hokka's performance is unknown until the real DOM bridge, layout, script loader and event loop are in place.

**Question:** does full V8 or Maglev-top-tier give the better overall result for real modern web apps?

**Method:**
- **Setup:** the same pinned prebuilt V8, the same Hokka host ABI, and the same real bundle/capture. Two separate process start-ups, Full and Maglev.
- **What is measured:** Web API and layout cost, on top of JavaScript work.
- **Workload:** real-time interaction at 60/120 Hz; 30–60 minutes of message churn/scrolling, video, and background/restore. Correctness is checked through test output, checksums and the DOM.
- **Sites:** fixtures first, then live sites that have passed the security gate.
- **Repetitions:** at least 5 independent runs are suggested, with distributions of time, p95/p99, peak/final footprint and energy.
- **WASM:** record WASM tiering under the same profile.

**Output:**
- Measures: cold start-up, time-to-interactive, long tasks, CPU+GPU, JIT/heap/native memory, GC pauses, throughput, JS→DOM call cost, energy and Hokka violations.
- A Pareto assessment.
- Changing the Full start-up default needs this evidence. R1's Baseline-only does not become a production candidate again.

### E4 · Freeze and restore
**Question:** can writing a tab to disk and bringing it back be fast enough that the user doesn't notice?

**Method:**
- Serialise the indexed DOM/inert view and the permitted state (§6).
- Write and read on the M3 Pro SSD, then rebuild through a new navigation with no live state.
- Test compatibility for forms, POST, passwords, private sessions, epochs and restore.

**Output:** disk size per tab and time to return.

### E5 · Style speed and memory vs Chrome
**Question:** on the same page, how much slower is Hokka's style layer than Chrome, and how much less memory does it use?

**Method:** the same page set; Chrome's style recalc time (from a trace) against Hokka's. Selector matching before and after a Bloom filter.

**Output:** time per element, total style memory.

### E6 · First paint
**Question:** on the same static pages, how much GPU memory and frame time does the scene + `webgpu.h` pipeline use compared with Chrome?

**Method:** M1c's fixed page set (including a Wikipedia snapshot). A scrolling scenario and idle waiting.

**Output:** p50 and p99 frame time, GPU memory, idle CPU, **the number of frames produced while idle** (target: zero), and pixel difference against Chrome.

### E7 · Rendering compiler
**Question:** does each legal pass improve total rendering cost while preserving required output?

**Method:** §11.3 records Experiments 001–003 as partial evidence. Independently toggle R1–R10 as applicable; compare the same original scene, output format, parameter sequence, viewport and frame count with an independent unreduced reference. Include optimized multipass, retained compositor-only animation, fixed-function hardware and tile-local baselines; select the strongest valid competitor. Run actual native presentation separately from offscreen kernels.

**Output:** proof audit and rule preconditions, upstream WPT IDs, full-image differences, operation counts, compile/index/invalidation times, GPU time, p95/p99 native frame delivery, resource peaks/recovery and uncertainty. Fail unsupported/invalid work explicitly. R10 and end-to-end E7 remain open. See [R8]–[R10].

### E8 · Cost of the borrowed engine
**Question:** how much memory does destroying and rebuilding the system WebView recover, and how long does it take?

**Method:** Discord and YouTube in the borrowed engine; the tab drops to "On disk" and comes back.

**Output:** memory recovered, time to return, state lost.

### E9 · Vectors: Windfoil
**Question:** is Windfoil good enough for SVG icons, CSS shapes and large text?

**Method:** an SVG set collected from real sites, against rasterising on the CPU and putting the result in an atlas.

**Output:** frame time, GPU memory, pixel difference against Chrome.

### E10 · Zero-copy video through `webgpu.h`
**Question:** can an IOSurface from VideoToolbox become a `webgpu.h` texture without copying?

**Method:** the same NV12 stream, with wgpu-native and with Dawn (`SharedTextureMemory`).

**Output:** whether there is a copy; CPU and memory per frame. **This experiment decides the default WebGPU implementation on Mac** (§10b).

### E11 · Cost of the Semantic IR *(0.4.0)*
**Question:** on real pages, what is the ratio of semantic nodes to DOM nodes, and how many bytes per record?

**Method:** a fixed page set (Wikipedia, the HTML standard, an SPA snapshot). Full build, the first 10 link queries, and a heading list, each separately. AccName only for requested nodes.

**Output:** the semantic/DOM node ratio, total bytes, build time, nodes visited per query, and role and name mismatches against Chrome's accessibility tree.

### E12 · Headless semantic mode vs headless Chrome *(0.4.0)*
**Question:** how cheap and how accurate is extracting a page's meaning without starting the Scene IR and GPU?

**Method:** the same addresses; `hokka --semantic` against headless Chrome's rendered HTML. Pages that don't need JS in M2; those that do, after M3.

**Output:** peak RSS and time; differences in rendered text, link set, and document record (title, canonical, robots).

### E13 · Lab Web Vitals *(0.4.0)*
**Question:** how far do Hokka's LCP, CLS and INP values deviate from Chrome's lab measurements?

**Method:** the same page, window size and network profile; a Chrome DevTools performance recording against Hokka's own timestamps.

**Output:** the distribution of differences per metric. If the difference is large, the UI labels Hokka's values as "Hokka-specific".

### E14 · Hokka: real memory pressure (0.5.0)
**Question:** do the V8 pressure API and resource release make the 1 GiB total target sustainable?

**Method:**
- Compare normal/moderate/critical and static optimize-for-size with the same build.
- Run with 1, 5, 10 and 20 tabs: active churn, frozen and KeepAlive.
- Include external backing stores, WASM growth, decoding, GPU and network.
- Change thresholds gradually, and trigger GC only on measurable events.
- Try the OOM and overrun scenarios inside a child process.

*(0.5.1)* It runs together with E16's process-per-site mapping. Every renderer process has its own V8 base (R2: 10 isolates 86.59 MiB, still 20.97 MiB with all released). Measured separately, both could pass while the total budget is exceeded.

**Output:**
- A budget time series; peak/end/reclamation latency; energy and p99.
- GC call counts, drop reasons, and the uncertainty in resource accounting.
- Allocations that don't fit the target are blocked, or fail explicitly.
- The 32 MiB heap test is never labelled a total engine cap.

### E15 · Native lifecycle, GC and the bridge (0.5.0)
**Question:** do the Goose DOM and the V8 heap live together correctly?

**Method:**
- Repeat the R2 bridge prototype with the real slot/epoch registry and wrapper cache.
- Cover detached nodes, listener cycles, WeakRefs, wrapper identity, iframes/realms, arbitrary close order, re-entrant getters, 1M get/set and native GC tracing.
- Run 30–60 minutes of churn, with repeated tab close/reopen.

**Output:**
- Leaks, retained roots, UAF, stale-handle rejection, p99, CPU, fragmentation and process floor.
- A shared-isolate experiment within one security domain, against a separate-isolate baseline. Moving live state is not assumed.

### E16 · Security gate and process cost (0.5.0)
**Question:** what resource cost does the site/origin security guarantee require?

**Method:**
- **Tests:** sandbox policy, IPC capabilities, cross-site iframes, workers, denied FS/FFI/shell, credentials/CORS/storage, a malicious renderer, and GPU input.
- **Baseline:** compare the secure site-process mapping with the experimental two-process local baseline.
- **Engine:** V8 build hardening features and pinned CVE tracking.
- **Review:** an independent security review of the secure default.

**Output:** fail-closed behaviour, a list of security invariants, a negative test/fuzz report, RSS/footprint and latency. A critical vulnerability or uncontrolled authority blocks production.

### E17 · Host mod execution (0.5.0)
**Question:** is a separate V8 mod isolate + watchdog enough, or is deterministic fuel needed?

**Method:**
- Cover a limited import set, loops, traps, large WASM allocations, host callbacks and mod fault isolation.
- Include the WAMR fuel alternative if one exists.
- Measure under the same authority conditions.

**Output:** authority, fault isolation, worst-case termination, start-up and dependency cost. Without evidence, no second engine is added to the web runtime.

### E18 · Cross-platform release and maintenance (0.5.0)
**Question:** can three secure modern platforms be produced from prebuilt V8 without source builds, and can the same core run on portable targets without V8? (§4.3)

**Method:**
- Pinned crate + artifact checksum; native macOS/Linux/Windows builds.
- ABI smoke, WASM, watchdog, sandbox, signing, ICU/licences and update rollback.
- An ARM64/x64 support matrix, in which only targets that actually ran pass.
- Portable evidence: native/guest NetBSD and OpenBSD runs, 32-bit and big-endian checks where available, Win95 guest local-document smoke, runtime/CRT/import checks, scalar and encoding fixtures, memory/build logs. Distinguish compile-only, runtime-verified, feature-verified, security-approved and blocked. No public-internet support claim for legacy systems.

**Output:**
- artifact size and clean/incremental build time;
- disk footprint and runtime baseline;
- required SDKs/entitlements, upgrade cost, and failed targets.

The 500–800 LOC shim estimate is measured.

### E19 · Web host semantics and the real-site judge (0.5.0)
**Question:** how much does using V8 translate into modern web compatibility?

**Method:**
- **Conformance:** Test262 subset/full; WPT Web IDL, modules, Promise/task order, DOM/events/observers, Fetch/CORS, WASM streaming, storage/workers.
- **Fixture scenarios:** Discord messaging/scrolling, YouTube playback/seek, GitHub navigation.
- **Live sites** only after E16.
- **Status per API:** unsupported, partial or pass.

**Output:** API and scenario coverage; console errors, visual/semantic differences, user latency, resource use. Escape-hatch results are reported separately and never added to the success rate as if they were the native engine.

### E20 · Startup probe and tier fallback *(0.7.0)*
**Question:** what does the `hokka_backend.h` probe cost, and does every missing dependency fall through to the next tier without a crash? (open question 38)

**Method:** 20 cold starts per platform with `--probe-backend`; runs with the Tier 1 library removed, corrupted and planted in the working directory; forced `--backend` per tier.

**Output:** p50/p95 probe time against the ~2 ms historical target, chosen tier and reason per run, failure modes. First Windows evidence: probe ≈ 0.7–1.4 s, far above target.

### E21 · Tier 3 cost *(0.7.0)*
**Question:** what do RSS and frame time cost on the CPU framebuffer tier compared with Tier 1 on the same workload?

**Method:** the rendering fixtures and the #60 scroll test on Tier 1 and Tier 3, same machine, same build; scalar and SIMD paths separately.

**Output:** idle and peak RSS, frame time distribution, list of effects reported unsupported.

### E22 · QuickJS-ng parity *(0.7.0, only if separately approved)*
**Question:** does QuickJS-ng behind `hokka_js_abi.h` meet its ~1–2 MB RAM target and DOM-binding parity with V8? (open question 39)

**Method:** the V0 judge and DOM binding tests on both engines; Test262 subset; memory on equal workloads. Not scheduled: QuickJS-ng is a future gated candidate (§9.2c).

**Output:** RAM, pass/fail per binding, performance ratio.

### E23 · Hokka UI versus native chrome *(0.7.0)*
**Question:** does a Hokka UI surface match the native surface it replaces?

**Method:** per migrated surface (first: the memory inspector, #198), same workload on native and Hokka UI builds; screen reader walk-through on every OS; input latency from `HokkaEvent` to presented frame.

**Output:** RSS delta, open/close latency, input latency, accessibility parity, and same numbers shown. A surface whose E23 fails keeps its native implementation.

### E24 · Text geometry parity *(0.8.0)*
**Question:** does the same font and Scene IR produce the same text geometry on every platform?

**Method:** bundle Ahem and one subset of a real font with known `hhea`, `OS/2` and `post` values in `fixtures/`. On Linux, macOS, Windows and NetBSD: compare `HokkaFontMetrics` with the table values; run `host/scene_painter.c` against a recording backend and compare the canonical paint trace (glyph origins, decoration rectangles); run WPT `css/css-text-decor` with Ahem; pixel-diff a decoration fixture, allowing glyph antialiasing differences but none in decoration rectangles.

**Output:** per-platform metric deltas (expected zero), paint-trace hashes, WPT results, pixel-diff report. A platform that was not run is BLOCKED.

### Evidence registry and reproduction

R1–R10 are defined in the references. Rendering research is archived in research/rendering-002/, research/rendering-003/ and docs/research/rendering-002/, -003/ on main; Experiment 001 remains in the #114 research branch. The records contain scripts, raw summaries, proof audit and limitations. Preserve these files; new verification runs create new manifests instead of overwriting historical evidence. The suggested repository layout, independent of the source reports' local scratch paths:

```text
experiments/js-engine/
  phase-1/       # report, harness, versions, raw, workload hashes
  phase-2/       # sustained workload, embed probes, raw
  phase-3/       # runtime & pressure, raw
  integration/   # E3, E14–E19, scripts, results
  README.md      # exact reproduction steps and limitations
experiments/v0-smoke/     # R4/R5 sources and outputs (0.5.1)
experiments/langbench/    # R6/R7: BENCH.md, SPEC.md, run.py, scale.py, round2/, results/ (0.5.2)
```

This is a layout proposal, not a claim that these files exist in the repository. The first job is to collect the reports' raw files and archive them with a manifest and hashes.
- **Comparability.** H0 automatically separates measurements that aren't comparable.
- **Privacy.** Test fixtures and real user content follow privacy/packaging rules; personal tokens and session cookies are never reported.

---

## 12. Roadmap

*(0.2.0)* The roadmap is no longer a single queue. Lanes (§4a) run in parallel; milestones are the points where lanes **meet**.

```mermaid
flowchart TB
    DONE["✓ M0 – M1b<br/>tokenizer, indexed DOM, tree construction,<br/>CSS parser, selectors, shared styles"]
    H0["H0 · Judge<br/>WPT runner, Chrome oracle,<br/>budget gate, frame time, site report card"]
    M1c["M1c · First paint<br/>block + inline layout → Scene IR →<br/>webgpu.h, Mac window; Semantic IR v0"]
    M2["M2 · First daily use<br/>network, native shell, optional borrowed engine,<br/>headless semantic mode (no JS)"]
    M3["M3 · Live page<br/>V8 + host runtime, unlink/destroy, DOM API,<br/>modules, microtasks, flex/grid, AX and agents"]
    M4["M4 · The browser that lets go<br/>lifecycle, CPU + GPU budget, mods,<br/>search in sleeping tabs, SEO inspector"]
    M5["M5 · Real time<br/>video path, WASM, WebRTC,<br/>Discord and YouTube in the Hokka engine"]
    M6["M6 · GPU web<br/>Canvas 2D, WebGL via ANGLE,<br/>GPU process, page WebGPU"]
    M7["M7 · Product hardening<br/>cross-platform, security and resource validation"]
    DONE --> H0 --> M1c --> M2 --> M3 --> M4 --> M5 --> M6 --> M7
    V0["✓ V0 · one-way flow smoke test<br/>(remaining: V8 vertical slice / ABI / platforms)"] --> M3
    LG["✓ Language gate · Goose<br/>re-run on compiler pin, before M3 and M5"] --> M3
    H0 --> V0
```

### M1c, redefined

In 0.1.2, M1 said "draw on the CPU, hand it to Metal". M1c is instead the first slice of the render pipeline:

| Lane | Work |
|---|---|
| K2 | Block and inline layout; output written straight into the Scene IR (dirty ranges) |
| K3 | Scene IR → `webgpu.h` (wgpu-native) in an AppKit window. Primitives: plain and bordered boxes, background colour, text (HarfBuzz + glyph atlas). A draw-on-demand loop. |
| K8 | Semantic IR v0: document record (title, lang, canonical, robots, description), headings, links; a JSON dump via `hokka --semantic` |
| H0 | Pixel and semantic comparison against Chrome on a fixed page set (including a Wikipedia snapshot); GPU memory and frame-time report; runners produce case IDs and failing exit codes |

**Done when:**
- pixel difference is below the threshold on the fixed page set
- zero frames while idle
- GPU memory is reported
- Semantic IR v0's heading and link lists agree with Chrome's accessibility tree
- E6 and E11 results are written into this document

### First jobs per lane

| Lane | Until M1c | After |
|---|---|---|
| K1 Parse + DOM | Streaming parse, DOM API contract | `MutationObserver`, Shadow DOM |
| K2 Style + Layout | E5, block and inline layout | Flexbox, grid |
| K3 Scene + Render | M1c | SCC/AR-SCC integration, proof/precondition and numerical gates, bounded GPU resources, spatial partial evaluation (E7), Windfoil (E9) |
| K4 JS + bindings | V0: prebuilt V8 embedding, narrow ABI, E18 smoke | E3/E15/E19, the real DOM after unlink/destroy, modules/event loop/GC |
| K5 Network | Fetch interface; gslib or Network.framework behind it (§10) | HTTP/3, WebSocket |
| K6 Media | E10, V8 WASM smoke | MSE path, V8 WASM Web API, libdatachannel |
| K7 Shell | Native window, tab model | Optional borrowed engine, lifecycle, Hokka, mods |
| K8 Semantics *(0.4.0)* | Semantic IR v0, document record, `--semantic` dump | AccName, VoiceOver bridge, agent queries, sleeping-tab search, SEO inspector, E11–E13 |

### 12.1. 0.5.0 implementation order and gates

| Gate | Minimum vertical slice | Evidence to pass |
|---|---|---|
| H0 | Existing runners, failure exit codes, fixture manifest, CPU/GPU budget, security tests | Correct reports without loosening old tests; R1–R3 raw data archived or marked missing |
| V0 (in parallel with H0) | Prebuilt V8 + trampoline + Goose exports, JS eval, exceptions, contexts, WASM, terminate | ✓ *(0.5.1)* One-way flow, nested dispatch, real terminate, trim passed on Linux + M3 Pro (§11.1). Remaining: wrapper identity/GC, strings, Promise/microtasks, modules, multiple isolates, WASM; real-V8 CI on Linux/Windows; build/sandbox flags and licence records |
| Language gate *(0.5.2)* | Goose vs Rust vs C on browser-shaped workloads; an agent-written re-entrant core | ✓ Passed (§11.2). Re-run on compiler pin moves, new agent models, and before M3 and M5 |
| M1c | Static layout → Scene IR → GPU; Semantic IR v0 | E5/E6/E11; zero needless idle frames, WPT/Chrome oracle |
| M2 | Secure network broker + native shell, static URLs; optional WebView | Fetch/TLS/security tests; headless semantics, budget; the relevant E16 before the public internet |
| M3 | V8 + real DOM + ES modules + event loop + Web API vertical slice | E3/E15/E19; identity, unlink/destroy, GC, worker/iframe support matrix; Full/Maglev decision |
| M4 | Hokka, lifecycle, mods, SEO/agents | E4/E14/E17; live pressure and restore; the security boundary is kept |
| M5 | Video/MSE, WASM, WebRTC; real apps | E10/E19; video and Discord scenarios; unsupported features shown openly |
| M6 | Canvas/WebGL/WebGPU | GPU security boundary E16, correctness/perf |
| M7 | Product hardening | E1/E16/E18, a signed artifact per platform, a patch plan, the 1 GiB target and the site report card |

How to read the gates:
- **Inherited ≠ passing.** The inherited measurement state of M0–M1b doesn't mean every test passes.
- **V0** is the smallest workable test of the engine decision. The static renderer lane doesn't wait for it to finish.
- **M3's precondition** for V8 coming in stays: unlink/destroy.
- **M7** is no longer about writing a WASM interpreter.
- **The calendar narrows scope, not evidence.** For a one-month calendar, every lane can move in parallel, but no unproven milestone is marked complete; delivery scope can narrow instead.
- **The first release never skips the security gate.**
- **This document doesn't change the repository.** None of these stages is accomplished in the repo just because it is written here.

### 12.1a. Rendering research-to-production gates (0.7.0 revision)

`ARCH_DECISION`: maintain independent correctness and rendering workstreams. The Anser-derived HTML/CSS/layout migration (#93) may reuse compatible algorithms and tests with provenance; it must preserve Hokka's authoritative DOM, Scene IR and rendering semantics, not import a second retained paint tree or replace AR-SCC wholesale. Existing standards work, native gates and #19 are not displaced by research.

| Proposed release wave | Rendering acceptance |
|---|---|
| 0.6.2/0.7.0–0.7.4 correctness | Preserve existing release contracts, #60 scroll peak test, #50 typography prerequisites, #65/#68 WPT/gates; keep experimental flags opt-in. |
| 0.7.5 integration | Verify rewrite preconditions and fail-closed plan; independent upstream CSS compositing/full-image reference; live WebGPU/Metal presentation vertical slice; bounded resources; independently measure SoA versus AoS. |
| 0.7.6 incremental | Compact spatial K/V representation; dependency-aware scroll/transform invalidation; region tree with measured overhead; actual adaptive planner on held-out data. Each optional and independently ablatable. |
| 0.8.0 validation | Numerical bridge and backend equivalence, same-machine equivalent-work Chrome/Firefox/Safari comparison, GPU traffic/energy if available, long-running stability, #113 integrated profile. |

These are proposed version groupings, not completed milestones or a change to issue state. Use dependency ordering rather than calendar pressure. A minimum slice can ship only when its own gates pass and unsupported features are explicit. Never trade correctness, accessibility or security for RAM. For new rendering PRs require exact base/head, rule/proof registry and precondition mapping, negative tests, unchanged upstream expectations, full-image original-versus-optimized output, same native workload and memory/time series; separate independent judge and implementation review (I10).

### 12.1b. 0.7.0 architecture gates

Each row names its independent judge (I10). A gate passes per platform; a platform that was not run is BLOCKED, never PASS.

| Gate | Minimum vertical slice | Judge / evidence to pass |
|---|---|---|
| HOKKA_BACKEND / TIER1 (#143) | `hokka_backend.h` vtable, startup probe, Tier 1 over `webgpu.h` | `--probe-backend` record per platform; missing library → next tier without crash; E20 |
| TIER3 (#144) | CPU framebuffer presenter, scalar reference path | Pixel equality against Tier 1 on the rendering fixtures; E21; unsupported effects reported, never approximated silently (§10b) |
| TIER2 (#145) | OpenGL presenter | Same fixtures as TIER3; E20 fallback order |
| JS_ABI (#147) | `host/js_prims.c`, `hokka_js_abi.h`, `--no-js` on every shell | V0 judge and smoke checks unchanged with V8; `--no-js` smoke run with no JS allocation; E22 only if QuickJS-ng is separately approved |
| SHELL_CONTRACT (#196) | `HokkaEvent` text/IME/focus, shell services | `judges/input_trace`: identical trace and hash on every shell |
| HOKKA_UI (#148, #197–#201) | Privileged chrome document, then one migrated surface at a time | E23 per surface; #19 security review of the chrome origin; native surface deleted only after parity |
| PORTABILITY (#149, #150–#155) | Portable profile per §4.3 | E18 portable evidence; per-target records (NetBSD, OpenBSD, Win95 experiment) |
| L10N (#238) | C99 catalog core, generated UTF-8 tables, runtime switching | `tests/l10n_test.c`, `judges/shell_frame`, hardcoded-string gate; Linux-verified, other targets BLOCKED |

### 12.1c. 0.8.0 text geometry gates

Order: font table reader with its tests → layout baseline → painter contract and backends, with fontconfig → central decorations → ink bounds. Decoration features beyond position and thickness are 0.8.x.

| Gate | Minimum vertical slice | Judge / evidence to pass |
|---|---|---|
| TEXT_GEOMETRY / metrics | Portable reader, `HokkaFontMetrics`, per-face cache | Table golden values on every platform; E24 |
| TEXT_GEOMETRY / baseline | `font_ascent()` replaced; `baseline` in Scene IR | Layout goldens re-baselined with before/after evidence; WPT pass counts do not drop |
| PAINT_TRACE | New `draw_text` contract on every backend; recording backend | Byte-identical canonical paint trace and hash on Linux, macOS, Windows and NetBSD |
| TEXT_GEOMETRY / decorations | Decoration rects in `scene_painter.c`; #261 native decorations removed | WPT `css/css-text-decor` (Ahem); exact decoration pixels in E24 |
| PORTABILITY / fonts | fontconfig on Linux and the BSDs | Hokka starts and renders text on NetBSD; no hard-coded font paths |
| Platform-math lint | Judge rejects font-size arithmetic in platform draw code | Lint passes on the integrated candidate |

### 12.2. The implementation contract for agents

- **Start small.** First the relevant section and its judge; then the smallest working vertical slice. Don't lose existing measurements. For a new dependency, show a reason and its release event.
- **Dependency and portability changes** follow PORTABILITY and DEPENDENCY_CONTRACT (§4.3); encoding changes follow ENCODING_GATE (§10g). Evidence is target-specific; documentation changes do not prove savings.
- **Every PR explains:**
  - what it owns;
  - when it allocates and disposes;
  - its boundary/ABI;
  - its correctness test;
  - its memory/CPU/GPU delta.
  
  If there is no measurement, it is left as an `OPEN_QUESTION`.
- **Settled questions stay settled.** V8 remains the default on supported modern targets; `--no-js` is the initial portable scope and QuickJS-ng a future gated candidate (§9.2c). Our own JS/WASM compiler, a Bun/Node runtime, an automatic WebView, separate Modern/Classic/Minimal engine forks (target-specific profiles are permitted by §4.3), external GUI frameworks, and a dual-engine architecture come back only with new evidence. Changing the Full/Maglev start-up config is an experiment decision; live Hokka control uses supported APIs only.
- *(0.5.1)* **Every `extern fn` added to Goose** comes with a written reason why it "doesn't call back". A call that touches the outside world moves to the trampoline (Y8). Every new exit path of the trampoline includes dispatch teardown.
- *(0.5.2)* **The core is Goose.** Moving a core subsystem to another language needs a failing language gate, not a preference. New `export fn`s count against the export budget (§9.2).
- *(0.5.2)* **Code follows `AGENTS.md`** (Appendix A):
  - every file opens with a WHY/WHAT/WHERE/INVARIANTS/MONOGRAPH header;
  - every function has a comment saying what it does;
  - the monograph is cited by stable tag (`[M:Y8]`), or by versioned section (`[M:0.5.2§9.2]`);
  - CI fails on a citation that doesn't resolve;
  - Ponytail is loaded at the start of every task.
- **Judges stay independent.** The judge, the security boundary, the budget ledger and the site report card are reviewed in separate changes. An agent can't turn a failure into success by adding an XFAIL. Routing a broken site to the WebView and calling the native engine successful is not allowed.

At the end of every milestone, memory is measured and written into this document (I8).

---
## 13. Rejected options

| Option | Why it was rejected |
|---|---|
| Our own JIT | V8's optimising tiers are a solved problem; our own compiler would be a maintenance and security burden (§3) |
| QuickJS-ng / interpreter-only | Remains rejected as the default production engine (0.5.0); in `0.7.0` a future, separately gated candidate behind `hokka_js_abi.h` for targets without verified V8 support (§3, §9.2c). V8 remains the default engine on supported modern targets and `--no-js` is the initial portable scope where V8 is unavailable; no new JS runtime is authorised until QuickJS-ng passes the §9.2c gates (§9.2c, §4.3) |
| A Baseline-only production path | In R1, a heavy compute/energy penalty in exchange for a small memory advantage |
| JavaScriptCore / SpiderMonkey | R1–R3. JSC has a light-tab/WASM advantage, but lacks public host controls and has the churn problem. SpiderMonkey: R1's overall results |
| Bun as a complete runtime | CLI/embedding, privileged APIs, and conflict over event loop/network ownership; performance isn't the only reason |
| Bun's patched JSC / the Deno runtime | Private JSC APIs and maintenance; Deno's runtime adds cost and isn't a ready browser host |
| WAMR or a Goose interpreter for the web | V8's WASM is integrated, and a second engine is unnecessary; the host-mod exception is in §8 |
| Switching Maglev/Full flags at runtime | R3: they are start-up flags; live Hokka pressure is a separate API |
| Moving a live context to another isolate | Moving a live heap/realm and native identity hasn't been shown; freeze keeps state |
| WebExtensions compatibility | Separate processes and messaging cost; mods are simpler (§8) |
| A fixed multi-origin pool that weakens isolation (in production) | The V8 Sandbox doesn't provide process confidentiality; the old model is a local experiment only, and site isolation is the security gate (§7) |
| A Zig core | Technically suitable; aesthetically not. Goose's question is Hokka's question (§4) |
| **A Rust core** *(0.5.2)* | The language gate measured it: no advantage on speed, memory return, build scaling or agent writing at the tested scale. Rust stays optional for the V8 binding layer (§4, §11.2) |
| A shell on top of Chromium | Valuable as a measuring tool (E1); as a product, it never asks Hokka's question |
| DRM (Widevine) | Requires a licence (§10) |
| Google's libwebrtc | Enormous, tied to Chromium (§10a) |
| Writing WebRTC from scratch | A security-critical protocol stack (§10a) |
| wasm3 | Entered a minimal-maintenance period (§10a) |
| Full JS heap snapshots (quickjs-wasi, Moddable XS) | Gives up the speed or simplicity of the whole JS layer for one feature (§6) |
| Moving only nodes with no JS reference | On pages like Discord the array still fragments (§5) |
| Declaring a ratio over Chromium before measuring | Violates I8; the 1 GiB engineering target is not a result (§11) |
| Direct Vulkan *(0.2.0)* | macOS has no native Vulkan, only MoltenVK translation, and pages already need WebGPU. It would rewrite what `webgpu.h` gives for free (§10b) |
| A direct Metal + Vulkan dual back end *(0.2.0)* | `webgpu.h` already provides that abstraction; native paths only if measurement demands (§10b) |
| SDL3 GPU *(0.2.0)* | Modern and simple, but not WebGPU: pages would need a second GPU stack (§10b). Using SDL only for window and input on Tier 3 targets is not this rejection; it still needs a DEPENDENCY_CONTRACT record (§4.3). The admission records for the Tier 3 leaf candidates (PlutoVG, Pixman, `stb_truetype`, MiniFB, SDL2, SDL1.2) are not yet written: each library needs its pin, licence, cost and portability record under DEPENDENCY_CONTRACT (§4.3) before adoption — naming a library in §4.2 is a candidate, never an admission |
| Skia *(0.2.0)* | Heavy; its opaque semantics conflict with the rendering-compiler idea [32] (§10b) |
| Building our renderer on WebGL *(0.2.0)* | Limited access to modern GPU features (§10b) |
| A WPE WebKit base *(0.2.0)* | The result would be another WebKit browser, and Hokka's question would never be asked. WPE is for embedded Linux; development happens on Mac |
| An in-frame hybrid renderer with a WebKit or Chromium fork *(0.2.0)* | Fork maintenance plus not owning the DOM; draw order and clipping don't allow a frame to be split arbitrarily (§10c) |
| Reversing the roadmap: renderer first, HTML later *(0.2.0)* | Unnecessary with agents; lanes move in parallel (§12) |
| Editing the judge and the code in the same change *(0.2.0)* | Produces code that memorises; violates I10 (§4a) |
| The 0.3.0 hybrid: internet addresses in WKWebView, native engine only for bundled documents *(0.4.0)* | It doesn't remove complexity; it hides it behind WebKit. It violates Y1 and Y2, and removes the project's reason to exist, a new browser architecture |
| Automatic redirection to the borrowed engine *(0.4.0)* | Letting the site report card pick the engine makes WebKit the de facto default (Y2). The borrowed engine opens only at the user's request (§10c) |
| Writing our own JS engine *(0.4.0)* | An existing engine is enough; architectural control stays in the bindings, event loop and budget around it (Y4) |
| A separate display-list layer *(0.4.0)* | Represents the same items twice (Y5); layout writes straight into the Scene IR (§10b) |
| Embedding meaning in the Scene IR (one IR) *(0.4.0)* | The GPU path would carry roles and names, and the screen reader would wake on every colour change; consumers and invalidation differ (§10d) |
| Keeping a full accessibility tree always live *(0.4.0)* | Violates I1; the Semantic IR is built only while a consumer is attached (§10d) |
| SEO scores and ranking predictions *(0.4.0)* | We don't know Google's ranking decisions, and Hokka users don't enter CrUX [46] (§10e) |
| An ABI where Goose calls V8 (the 0.5.0 sketch) *(0.5.1)* | A getter re-enters Goose; Goose itself treats that as a runtime error [57] (§9.2) |
| Only a reversed-direction ABI *(0.5.1)* | Dispatch, `focus()`, synchronous scripts and TreeWalker chains still produce re-entry (§9.2) |
| Keeping the listener loop in the binding layer *(0.5.1)* | The standard's dispatch algorithm would leave Goose, and the trampoline would stop being blind (Y4, Y8) |
| Running V8 on a separate thread and answering getters by message *(0.5.1)* | `thread_fn` copies data; every getter becomes a wait on a lock |
| Keeping a shadow copy of the DOM on the binding side *(0.5.1)* | Stores the same data twice (Y5) |
| Waiting for a Goose language change (allowing re-entry) *(0.5.1)* | The rule is the essence of Goose's stack model; the design doesn't depend on a language change. It can go upstream as a proposal |
| A dynamic Goose library via `--shared` *(0.5.1)* | Static linking via `--header` is enough; no extra loading and distribution complexity is needed |
| Sending WebGL/WebGPU pages to the borrowed engine automatically *(0.5.1)* | Violates Y2; the API is off, and the borrowed engine opens at the user's request (§10b) |
| gslib's TLS on the public internet *(0.5.1)* | New, unaudited crypto; TLS comes from the platform (§10) |
| One `export fn` per Web IDL attribute *(0.5.2)* | Hits the export-count-quadratic compile time today [61], and spreads ABI surface for no gain; bindings multiplex through family exports (§9.2) |
| Separate "Modern", "Classic", or "Minimal" builds *(0.7.0)* | Replaced by one `hokka` binary that probes hardware at startup (~2 ms) and cascades down `hokka_backend.h` and `hokka_js_abi.h` (§4.2, §9.2c) |
| External GUI frameworks (GPUI, Slint, Electron, GTK, Qt) *(0.7.0)* | Violates Y4/Y5/I1; replaced by a thin OS window/input shell and self-hosted HTML/CSS/JS chrome on `Scene IR` (§10f) |
| Unconditional per-layer offscreen targets **or** unconditional fusion *(0.7.0 research revision)* | Both can waste resources. Use legal algebraic reductions and cost-based direct, fused, tile-local or materialized execution. RGBA8 negative control rejects universal fusion; nonlocal effects remain separate (§10b, §11.3). |

> WebRTC and WebAssembly, rejected in 0.1, were brought into scope in 0.1.1.
>
> 0.2.0 note: the rejection of "a shell on top of Chromium" still stands. The borrowed engine (§10c) is not a shell but a per-tab, temporary hatch that shrinks as it is measured.
>
> 0.4.0 note: the measurement corrections from 0.3.0's evidence audit were accepted (§5, §11); its design decisions were not.

---

## 14. Open questions

**Closed in 0.1.2:**
- ~~How are JS references preserved during compaction of the indexed DOM?~~ → Generational handles (§5).
- ~~Can a tab be written to disk and brought back?~~ → Partly: the DOM yes, the JS heap no. A JS-free DOM sleep (§6).
- ~~Can the macOS audio unit connect to the media stream without copying?~~ → No, but it doesn't need to (§10a).
- ~~How does MSE connect to the hardware video decoder without copying?~~ → VideoToolbox, IOSurface, Metal (§10).

**Closed in 0.1.3:**
- ~~Does TinyCC really not support Goose's thread-local storage?~~ → Verified; the core compiles with clang, and Path B is the default for mods (§8).
- ~~When will goose#63 mature?~~ → Path A no longer depends on it (§8).

**Closed in 0.2.0:**
- ~~Which graphics API?~~ → `webgpu.h`; start with wgpu-native, Dawn is pluggable (§10b).
- ~~How is the product used while the Hokka engine can't open sites?~~ → A per-tab borrowed engine (§10c).

**Closed in 0.4.0:**
- ~~How is the borrowed engine chosen?~~ → Only at the user's request; no automatic redirection (§10c).
- ~~Where do accessibility and agent data live?~~ → The Semantic IR (§10d).

**Decided in 0.5.0 (integration open):**
- ~~Which JS engine?~~ → V8, R1–R3 (§3/§9).
- ~~Interpreter-only?~~ → An optimising JIT; Full is the first candidate, and the Maglev comparison is open.
- ~~A separate engine for web WASM?~~ → No, V8 (§10a). Host-mod fuel is separate.
- ~~Will the Bun/Deno runtime be used?~~ → No; the required Web APIs are Hokka's.
- ~~Is a static JIT flag a live pressure profile?~~ → No; the supported runtime pressure APIs were measured.

**Closed in 0.5.1:**
- ~~Is a synchronous callback from V8 into Goose possible?~~ → No, and it isn't needed: one-way flow (Y8, §9.2). Verified on two platforms in V0 (§11.1).
- ~~Can several growable fields be held globally?~~ → Yes, in one global `root struct` (§9.2).
- ~~Does `trim_memory` work on global fields?~~ → Yes, for pages at the end of an array; holes in the middle need compaction (§9.2, §11.1).

**Closed in 0.5.2:**
- ~~Goose or Rust for the core?~~ → Goose, by measurement (§4, §11.2).
- ~~Does Goose's compile time hit a wall at browser scale?~~ → Not with code size: linear. Only the export count is quadratic, from a known bug with a drafted fix (§11.2, [61]).
- ~~Can agents write Goose well enough for a 24/7 agent fleet?~~ → Yes at the tested scale: first-attempt compiles and identical trace hashes in the hard round (§11.2). Scale is question 34.
- ~~Does Goose return memory to the OS in practice?~~ → Yes: 265 → 1 MiB after release + `trim_memory()`, where the platform allocator kept freed C/Rust memory dirty (§11.2).

**Closed in 0.7.0:**
- ~~How is the UI drawn: the native toolkit, Hokka's own GPU renderer, or a mix?~~ → Self-hosted HTML/CSS/JS chrome rendered via `Scene IR` over a thin OS shell (`Cocoa`, `Win32`, `Wayland/X11/DRM`, or `MiniFB`/`SDL`), with zero external GUI frameworks (§10f).
- ~~Separate "Modern", "Classic", or "Minimal" builds for modern GPUs vs legacy/zero-GPU targets?~~ → Single `hokka` binary with ~2 ms runtime capability negotiation through `hokka_backend.h` (§4.2) and `hokka_js_abi.h` (§9.2c).

**Still open** (in priority order):

1. Is pinned V8 + the real Hokka DOM/host runtime fast and compatible enough for Discord and YouTube? Full or Maglev? (E3/E19)
2. Can wgpu-native take an IOSurface without copying, or should Dawn be the Mac default? (E10)
3. How is a separate GPU process designed so that WebGL and WebGPU can be opened to pages, and what does it cost in memory? (§10b)
4. Can the judge be gamed? Is the unseen site set a sufficient defence? (§4a)
5. Does the borrowed engine's share really shrink, or does it become a permanent crutch? (§10c)
6. ~~How is the UI drawn: the native toolkit, Hokka's own GPU renderer, or a mix (native windows, menus and accessibility; Hokka-specific surfaces in the Hokka renderer)?~~ → Closed in 0.7.0 (§10f: thin OS window/input shell + self-hosted HTML/CSS/JS chrome on `Scene IR`; OS accessibility reads Semantic IR §10d).
7. What should the memory contract's target ratio be? E1 was done (policy-tuned Chromium ~1,204 MiB); the ratio is still open.
8. When JS restarts, can the DOM read from disk be handed to the page, or only the image? (§6, E4)
9. How much slower is the style layer than Chrome? (E5)
10. Is Windfoil enough for vectors and text? (E9)
11. Partly answered: a Lean exact compositing/reference compiler semantics now exists; how do we certify actual geometry predicates, finite precision and shader execution, with independent full-image tests? (§10b, E7, R10)
12. Is the indirection cost of generational handles measurable on pages that access the DOM heavily? (E2)
13. How do Hokka's dynamic pressure thresholds/hysteresis balance energy and p99 loss in real-time apps? (E14)
14. Are V8 WASM streaming and linear-memory accounting correct? Do host mods need a separate fuel runtime? (§10a, E17)
15. Will gslib mature by M2, or will Network.framework be used? (§10) *(0.4.0 note: gslib's client has a pattern that shifts remaining bytes forward on partial consumption; for large streams read in pieces, total copying can grow quadratically. Measured before M2.)*
16. *(0.4.0)* What is the ratio of semantic nodes to DOM nodes, and the cost per record, on real pages? (E11)
17. *(0.4.0)* How close is the headless semantic mode's rendered HTML to headless Chrome's? Which features cause the difference? (E12)
18. *(0.4.0)* Is writing sleeping tabs' semantic data to disk small enough to be worth searching? Which fields should never be written, for privacy? (§10d)
19. *(0.4.0)* Should lab Web Vitals converge on Chrome's values, or be presented as Hokka-specific? (E13)
20. *(0.4.0)* How does the `unlink`/`destroy` split work with DOM compaction: where do detached but living nodes move during compaction? (§5)
21. *(0.5.0)* How is correct native reachability achieved for V8 cross-heap tracing, the Goose DOM and detached wrapper cycles? (E15)
22. *(0.5.0)* Does the ~20 MiB per-isolate process floor and arbitrary dispose order reproduce in a real build? Does a custom allocator really reduce it? (E15)
23. *(0.5.0)* Can the 1 GiB CPU+GPU ledger manage shared surfaces, OS memory and V8 external allocations without double counting? (E14)
24. *(0.5.0)* At what cost do site isolation and the native sandbox pass the security gate on three OSes? (E16)
25. *(0.5.0)* Are pinned `rusty_v8` artifacts current and distributable on macOS/Linux/Windows targets, with sandbox and pointer compression? (E18)
26. *(0.5.0)* Can the cold-start gain from lazy Web API initialisation be measured without breaking semantics? (E19)
27. *(0.5.0)* Can R1–R3's raw data and build manifests be collected, and the Phase II/III ranking difference explained? (§3)
28. *(0.5.1)* How are wrapper identity and V8 GC tracing built under the one-way rule? GC callbacks can't enter Goose. Is native reachability read from Goose in advance, or carried through a queue? (E15)
29. *(0.5.1)* The cost of the pausable parser state machine and its interaction with `document.write` (WPT parsing + scripting).
30. *(0.5.1)* Compaction + trim on global `root struct` fields under a long Discord-like load: pause time, gain and frequency (E2 v3). *(0.5.2: round 2 showed compaction with live handles is correct at small scale; pause time at scale is still open.)*
31. *(0.5.1)* Do `hokka_step` calls during AppKit's nested loops (resize, menus, modals) break the frame budget or event order?
32. *(0.5.1)* Does the trampoline really stay at 50–100 lines, or does the binding layer leak decisions? (review rule §12.2)
33. *(0.5.2)* **The compiler's bus factor.** Goose has one principal author. Pin and vendor the compiler, and confirm we can build, patch and bisect it ourselves. Track the upstream response to the `Unique()` fix [61]. What is the plan if upstream stalls for months?
34. *(0.5.2)* **Agent productivity at scale.** The gate tested 300–450-line programs written by one agent. Do Goose's error messages, missing LSP/debugger, and debugging through generated C slow a fleet down on 10k+ line modules and cross-module refactors? Measure with a second model and on real M1c/M3 work, and log attempts the way `AGENT_LOG.md` does.
35. *(0.5.2)* **Callbacks in the current Goose.** Re-verify whether the current Goose version has function values or escaping closures. If it does, mod hooks and parser/layout visitors may be simpler than §8 and §10a assume.
36. *(0.5.2)* **The platform allocator inside Hokka.** The language gate showed macOS libmalloc keeping freed large blocks dirty. V8, HarfBuzz, wgpu/Dawn, the Rust bindings and other C/C++ components in Hokka all allocate through it. How much of Hokka's ledger is "freed but dirty" malloc memory, and does a zone choice, `madvise`, or a custom allocator for those components fix it? (E14)
37. *(0.7.0 revision)* **Compiled composition and shader budgets.** SCC/AR-SCC runner evidence exists; complete live GPU execution, measure GPU traffic/energy and compare precision-aware strong baselines. Blur latency and CPU fallback targets are unverified. (§10b, E7)
38. *(0.7.0)* **Startup probe and Tier 2/Tier 3 fallback targets. (E20, E21)** Verify the ~2 ms `hokka_backend.h` hardware probe, graceful `dlopen`/`LoadLibrary` fallback without crashing, and Tier 3 CPU framebuffer performance (60 FPS under ~25 MB total RSS target) on legacy and zero-GPU hosts.
39. *(0.7.0)* **`hokka_js_abi.h` parity on QuickJS-ng. (E22)** If separately approved, measure QuickJS-ng's ~1–2 MB RAM overhead target and DOM-binding parity against V8 where comparable. NetBSD, OpenBSD and Win95 are independent porting gates; no JS runtime is presumed.
47. *(0.7.0)* **Hokka UI versus native chrome cost. (E23)** Does each migrated Hokka UI surface match the native surface it replaces on RSS, open/close and input latency, and accessibility — and where E23 fails, does the native surface stay? (§10f, §12.1b)
40. **Spatial coefficients:** can K/V remain compact including region metadata, boundary coverage, dynamic invalidation and construction cost?
41. **Incremental monoid tree:** can pointwise logarithmic updates scale to spatial scenes without dense retained images or unacceptable FP drift?
42. **Proof-to-code:** are geometry/coverage, group boundaries, unsupported paths, precision and output quantization conservatively enforced in the actual compiler and backend?
43. **Planner:** can measured choices beat a strong retained/tile-local baseline on genuinely held-out workloads, including compilation and memory?
44. **Live integration:** do portable GPU kernels reduce active-scroll peak and native frame latency without incomplete painting or weakening #19? (#60, E7)
45. **Authoritative SoA:** does migrating the actual scene, without a duplicate persistent representation, improve whole-pipeline time and memory?
46. *(0.7.0)* **The portable profile in practice (§4.3).** Can the Goose runtime and CRT run on NetBSD/OpenBSD and in the Windows 95 legacy experiment (today it calls `SRWLOCK` and `GetTickCount64`, Vista+, and has only Linux/macOS POSIX branches)? How small can the platform adapters stay, which toolchain builds a Win95-compatible x86 binary, and what is the portable profile's RSS (scalar framebuffer, no GPU, no JS)?
48. *(0.8.0)* **Shaping everywhere with HarfBuzz.** Native shapers keep platform behaviour but may produce different advances for the same font. HarfBuzz on every platform, with native rasterization, would make advances identical and testable through PAINT_TRACE. Does that belong in 0.8.0 or 0.8.x, and what does it cost in binary size and RSS on macOS and Windows? (§10h, E24)
49. *(0.8.0)* **Ascent/descent table rule.** `hhea`, `OS/2` typo (when `USE_TYPO_METRICS` is set) or `OS/2` win metrics? The choice changes line heights for many fonts; compare it with the other engines on the WPT line-height tests before locking it. (§10h)
50. *(0.8.0)* **Default face for Hokka's own documents.** `system-ui` (native look) or a bundled face loaded with `@font-face` (identical look)? (§10h)

---

## 15. Conclusion

Hokka's claim is small and testable: **browser memory is largely policy, and policy can be changed.** A new language isn't at the centre of that claim but at its edge. But at that edge, in the engine's own data, Goose really does say something different: memory doesn't have to be scattered.

0.2.0 extended the same claim to drawing: **the cost of drawing is policy too.** What is drawn, when it is drawn, and when the pixel is released. The scene persists; pixels are disposable.

And it accepted one thing: code is cheap now; correctness isn't. Hokka's engine can be radical because every subsystem has a judge. The borrowed engine carries the tabs the engine can't carry yet, and how long that lasts is measured too.

> We write the engine. The judge says what is correct. We borrow what is missing, and give it back by measuring.

0.4.0 made one thing clear: a page is two things, how it looks and what it means. Hokka keeps them apart, computes neither until asked, and measures both. The borrowed engine is a door, not a foundation.

> Hokka exists for a new browser architecture, not a new browser UI.

0.5.0 was the thesis's third test: in execution, too, cost is policy.
- Baseline-only can consume more CPU and energy with less optimisation.
- JSC won the short tests, but V8 won the overall architectural decision through churn behaviour and embedder control.
- Bun's success shows a runtime can start small, not that Hokka should be a server runtime.
- Using V8 doesn't make Hokka Chromium. The same engine is tried with a different model of ownership, data and lifetime.
- Security is not a policy to save on; it is a precondition of the design.

The first steps are taken: tokenizer, array, styles. The next step is small too: a window, a box, a line of text, on the GPU, with zero frames while idle. Beside it, a small Semantic IR that knows the same page's headings and links. Everything else grows only as far as measurement allows. At the same time, V0 sets the execution boundary with prebuilt V8 + a narrow ABI + a watchdog/WASM smoke test. Hokka 0.5.0 is an architectural decision; a working release and a 1 GiB advantage are not declared yet.

0.5.1 drew the boundary, and for the first time brought evidence before paper. Goose lends its stack to no one: the outside world calls Goose, and Goose tells the outside world only what to do. This rule comes from Goose's own nature and creates no needless struggle. It worked correctly on real V8, under a real `TerminateExecution`.

0.5.2 asked the question a careful engineer must ask before building on a young language, and answered it with numbers instead of loyalty.
- On browser-shaped work, Goose kept pace with C.
- It gave memory back where the platform allocator under C and Rust did not.
- It was no harder for an agent to write, even for a re-entrant, handle-juggling dispatch core.
- The one wall found turned out to be a single quadratic loop in the compiler, with a fix already written.

The language is no longer an assumption of the project. It is one of its measurements.

0.7.0 proposes the same economy for deployment, JS tiering and browser chrome. The rendering revision adds a measured direction: the algebra of pixels. SCC removes eligible intermediate surfaces; AR-SCC removes eligible computations; partial evaluation and ordered reduction trees explore reuse. Lean checks the modeled exact semantics. Measurements also show fusion losses, dense-coefficient costs and open integration gaps. No single execution path is sacred; only correctness and the resource contract are.

> Compose algebraically. Compile spatially. Evaluate incrementally. Verify formally.

The implementation must earn each of those verbs. Prove what can be proven; measure what must be measured.

> Know what you won't do. The rest stays simple by itself.

---

## 16. Unverifiable claims

Some claims in the external review processed in 0.1.2 couldn't be verified against a primary source. They don't enter the monograph as measured values:

| Claim | Status |
|---|---|
| TinyCC doesn't support Goose's thread-local storage | ✓ Verified in 0.1.3 (§8). |
| gslib Issue #1: missing network layer, O(N²) copying | Plausible; to be verified from the repo. A fallback plan already exists. |
| The Richards scores in QuickJS-ng Issue #1172 | Couldn't be verified; but the direction is consistent with Bellard's own table [29]. |
| QuickJS CVE numbers dated 2026 | Couldn't be verified; historical record, and QuickJS-ng isn't a production option in 0.5.0. |
| "The Edge team's Lockdown Mode report, a 58% drop" | Doubtful: Lockdown Mode is Apple's feature, not Edge's. Not used. |
| "WAMR is 30–46× slower than native", "a clang build takes tens of seconds" | Unsourced estimates; to be measured. *(0.5.2: clang on Goose output was measured, 29 s at 100k synthetic lines, §11.2.)* |
| Two browser and extension projects with the former name | Not found; the former name’s quilljs collision, however, was verified [27]. |

**Claims in the four external proposal documents processed in 0.2.0:**

| Claim | Status |
|---|---|
| µSkia: "18.7% speedup on 99 draw programs, at most 32 µs of optimisation" | The paper is real and its main finding was verified [32]. These numbers weren't read from the primary source in this version; not used. |
| Windfoil: more accurate than Skia and Slug, at Slug's speed | Verified [33]. |
| "Google announced HTML-in-Canvas for Chrome 157" | Corrected: not a standard or a permanent feature but an origin trial, running until Chrome 160 [35]. |
| "The WPEPlatform API was announced on 6 October 2026" | Partly: the API arrived in 2.50, and became stable and the default in 2.54 [36]. The decision (§13) is unaffected. |
| "WebKit 2.54 moved to a Skia compositor and deferred display lists on Linux" | Not verified. Doesn't affect the rejected option's rationale. |
| Asadi (DOM-driven particle effects), Lu et al. (terascale queries in the browser), WebLLM measurements | Not verified; results for specific workloads. Not used. |
| "Metal memoryless attachments keep intermediate render targets from being written to system memory" | Consistent with Apple's documentation, but not verified here. Deferred (§10b). |
| "A browser running YouTube, Discord and GitHub in a month" | Rejected as a goal; the same document says itself that it is an MVP target and not verified. |

**Claims whose status changed in 0.4.0 (from 0.3.0's evidence audit):**

| Claim | Status |
|---|---|
| "The parser streams" | Narrowed: no token list is built, but the CLI reads its whole input into `source_buf`. Piecewise input from the network is separate work [43]. |
| "32 B per DOM node" | The node is 32 B, correct. For the HTML standard, the DOM total is ~44 B/node, ~66 B/node with the input [43]. |
| "Policy-tuned Chromium ~1,204 MiB" | The file arithmetic is right; four variables changed together, so it can't be pinned on one setting (§11). |
| "Style 99.6% in agreement with Chrome" | Over 32 defined properties and alignable tags (§11). |
| µSkia "18.7% speedup, 32 µs" | The numbers belong to the paper's March v1; draw-program time, not total navigation time. |

---

**Evidence audit of the 0.5.0 research reports:**

| Report claim / assumption | Status in this revision |
|---|---|
| The 1,200-frame workload is long-lived real Discord | A wrong generalisation; synthetic, 0.12–0.23 s bursts; real sites in E3/E19 |
| V8 has a 32 MiB hard per-tab cap | R2 succeeded against a single heap allocation bomb; not a total footprint or native/WASM cap |
| Hokka's live profile is `--maglev-as-top-tier` / `--optimize-for-size` | R3 corrected this: they are start-up flags. MemoryPressureNotification is dynamic; other APIs are tested in the pinned build |
| Critical pressure saves 63% of RAM | That is final footprint; peak fell 30.2%. Energy was higher than normal. R3 is a single class of experiment |
| The V8 Sandbox is enough for two multi-origin processes | Rejected: an in-process write mitigation, not cross-site confidentiality or OS isolation [52], [56] |
| Active isolate → shared frozen isolate | Live heap transfer not proven; initial mapping / freeze or destroy-reload are separate |
| The whole JSC/Bun memory gap is mimalloc | No causal ablation; patches, allocator and GC policy change together |
| Bun covers 15–20% of Web APIs | No defined denominator; the percentages weren't used as decision evidence |
| Deno's start-up gap comes only from its eager snapshot | No causal evidence; lazy start-up is a design hypothesis |
| JSC can only be used through a private WebKit fork | R2 shows gaps in the public C API; an SPI/C++ path is possible but not preferred, for maintenance reasons |
| JSC static linking has LGPL obligations; V8 is BSD | R3's assessment; a licence/NOTICE review against the real artifact's components is needed, not a definitive legal ruling |
| Prebuilt rusty_v8 exists for every OS/ABI and follows Chrome patches on time | Release/target/build features to be verified; the bindings project isn't a Google SDK [53] |
| A 500–800 LOC shim, 6–8 MiB cold tab | A design target; production Web API/host cost and a real tab haven't been measured |
| The 14 MiB MALLOC_SMALL goes away with a custom ArrayBuffer allocator | An R2 observation; the mechanism and the effect of a custom allocator weren't verified, and general malloc differs from ArrayBuffer |
| Full vs Maglev | Maglev ahead on speed in R2, Full in R3. Decided in real integration (E3) |
| The V8 integration proved the 1 GiB limit | No; there is no full-browser measurement. E1/E14/E16 |

This table is not there to weaken 0.5.0's decisions, but to protect what is really known.

**0.5.1 measurement notes:**

| Observation | Status |
|---|---|
| "Raw FFI" on Mac: 4.63 ns in the C driver, 1.09 ns in Rust | The C driver's measurement loop does extra work (modulo, accumulation); the gap is not the FFI itself. Doesn't affect any decision. |
| JS → Goose 14.07 ns; V8 native get/set ~44 ns in R2 | Not the same measurement: one is a single export call, the other R2's bridge prototype. It shows the boundary cost is small; it is not a one-to-one comparison. |
| Different Goose commits on the two platforms (`a4b796d`, `96bc6e2`) | Same result on both. The project pin is unified in H0. |
| Trim returning system memory | Shown only for pages at the end of an array, not for holes in the middle. |

**0.5.2 measurement notes:**

| Observation | Status |
|---|---|
| "Goose beat Rust on all five workloads" (agent summary) | Overstated. Goose was ahead on W1, W2 and W5, level on W3 (34.2 vs 35.1 ms) and W4 (79.4 vs 79.5 ms). The table in §11.2 is the source. |
| "C and Rust don't return memory" | Wrong as a language claim. macOS libmalloc kept the freed blocks dirty (`MALLOC_LARGE`/`MALLOC_REALLOC (empty)`); it is a platform-allocator behaviour, re-measured on Linux with glibc + `malloc_trim` in the kit's C reference (289 → 1 MiB). |
| "Goose is 1.56× faster than Rust" (round 2) | Not a general claim: one program, one design, `RefCell` overhead included. |
| The 310 s clang time for the 4,000-function tree shape | Ubuntu clang 18 on Linux; Apple clang 17 took 23 s. Inlining blow-up in a synthetic shape, not a Goose property. |
| "Agents can't write Goose" | Not supported at the tested scale. Scale remains question 34. |
| Rust 1.89 on the Mac vs 1.97 in the kit's sandbox | The Mac numbers come from rustc 1.89. A newer rustc may change the Rust column slightly; it wouldn't change the gate's outcome. |

---

## References

1. Kirisame, M. et al. *Optimal heap limits for reducing browser memory use.* arXiv:2204.10455. https://arxiv.org/abs/2204.10455
2. PC Gamer. *Chrome's method of protecting against Spectre uses more RAM.* https://www.pcgamer.com/uk/chromes-method-of-protecting-against-spectre-uses-more-ram
3. Chromium Blog. *Google Chrome memory usage, good and bad* (2008). https://blog.chromium.org/2008/09/google-chrome-memory-usage-good-and-bad.html
4. Android Central. *Why does Chrome use so much memory?* https://androidcentral.com/why-does-chrome-use-so-much-memory
5. Malwarebytes. *Edge's Super Duper Secure Mode benchmarked* (August 2021). https://www.malwarebytes.com/blog/news/2021/08/edges-super-duper-secure-mode-benchmarked-how-much-speed-would-you-trade-for-security
6. gHacks. *Microsoft Edge's Super Duper Secure Mode lands in Settings.* https://www.ghacks.net/?p=172760
7. Malwarebytes, op. cit. [5].
8. PortSwigger Daily Swig. *Microsoft unveils Super Duper Secure Mode in latest version of Edge.* https://portswigger.net/daily-swig/microsoft-unveils-super-duper-secure-mode-in-latest-version-of-edge
9. Apple. *Harden your devices with Lockdown Mode.* https://support.apple.com/en-lb/guide/personal-safety/ipsd5baf79d0/web
10. 9to5Mac. *Lockdown Mode in iOS 16 restricts web browsing* (July 2022). https://9to5mac.com/2022/07/25/lockdown-mode-ios-16-restricts-web-browsing/
11. The Goose programming language, README. https://github.com/aardappel/goose
12. Bellard, F. *QuickJS Javascript Engine, documentation.* https://bellard.org/quickjs/quickjs.html
13. Bellard, F. *QuickJS Javascript Engine.* https://bellard.org/quickjs/
14. QuickJS-ng. https://github.com/quickjs-ng/quickjs
15. gslib, README. https://github.com/SorinS/gslib
16. Espressif. *WebAssembly Micro Runtime* component, README. https://components.espressif.com/components/espressif/wasm-micro-runtime
17. SourceForge. *WebAssembly Micro Runtime (mirror).* https://sourceforge.net/projects/webassembly-micro-run.mirror/
18. Xu, J., He, L., Wang, X. *A fast WebAssembly Interpreter design in WASM-Micro-Runtime.* Intel. https://www.intel.com/content/www/us/en/developer/articles/technical/webassembly-interpreter-design-wasm-micro-runtime.html
19. wasm3, README (fork). https://github.com/jjykh/wasm3
20. wasm3, README (maintenance announcement). https://github.com/pfgithub/wasm3
21. libdatachannel, README. https://github.com/achingbrain/libdatachannel/blob/master/README.md
22. libdatachannel, README (fork). https://github.com/techie-guy/libdatachannel
23. libdatachannel.org. https://libdatachannel.org/
24. LinuxLinks. *libdatachannel – WebRTC network library.* https://www.linuxlinks.com/libdatachannel-webrtc-network-library/
25. libdatachannel, main repository. https://github.com/paullouisageneau/libdatachannel
26. WAMR, main repository. https://github.com/bytecodealliance/wasm-micro-runtime
27. The Quill rich-text editor, npm and libraries.io. https://libraries.io/npm/quill
28. Goose, command-line documentation (verified by an agent in 0.1.3). https://github.com/aardappel/goose/blob/main/docs/command_line.md
29. Bellard, F. *QuickJS Benchmark.* https://bellard.org/quickjs/bench.html
30. QuickJS-ng, Issue #876: *NG is slower compared to Bellard version.* https://github.com/quickjs-ng/quickjs/issues/876
31. gslib, Issue #1 (via an external review; not verified). https://github.com/SorinS/gslib/issues/1
32. Kulkarni, B., Whiting, H., Panchekha, P. *Semantics for 2D Rasterization.* arXiv:2603.23696 (March 2026). https://arxiv.org/abs/2603.23696
33. DesLauriers, M. *Windfoil: Closed-Form Coverage for Real-Time and Differentiable Vector Graphics.* arXiv:2610.02468 (October 2026). https://arxiv.org/abs/2610.02468
34. Chrome for Developers. *Introducing the HTML-in-Canvas API origin trial.* https://developer.chrome.com/blog/html-in-canvas-origin-trial
35. Chrome for Developers. *HTML-in-Canvas: changes in Chrome 150 and 155.* https://developer.chrome.com/blog/html-in-canvas-ot-changes
36. Berton, L. *WPE WebKit's New WPEPlatform API: A Migration Guide.* https://lucaberton.com/blog/wpe-webkit-wpeplatform-api-migration-embedded/
37. Chrome for Developers. *What's New in WebGPU (Chrome 141).* https://developer.chrome.com/blog/new-in-webgpu-141
38. webgpu-native. *webgpu-headers.* https://github.com/webgpu-native/webgpu-headers
39. gfx-rs. *wgpu-native.* https://github.com/gfx-rs/wgpu-native
40. Dawn. *Shared Texture Memory* documentation and macOS video tests. https://dawn.googlesource.com/dawn/+/HEAD/docs/dawn/features/shared_texture_memory.md · https://dawn.googlesource.com/dawn/+/HEAD/src/dawn/tests/end2end/VideoViewsTests_mac.cpp
41. Ludwig, M., Sachanandani, S. *Introducing Skia Graphite: Chrome's rasterization backend for the future* (July 2025). https://blog.chromium.org/2025/07/introducing-skia-graphite-chromes.html
42. web-platform-tests. https://github.com/web-platform-tests/wpt
43. Quill repository, commit `114cac7b5c974b94b7f98e33dbd3ee934e719fe4` (29 November 2026): `core/dom/dom.goose`, `tests/run_tree_tests.goose`, `bench/e1-chromium/results_static10.csv`, `docs/m0-olcumler.md`. https://github.com/ddawnlll/quill-browser/tree/114cac7b5c974b94b7f98e33dbd3ee934e719fe4
44. WHATWG. *DOM Standard.* https://dom.spec.whatwg.org/
45. Google Search Central. *Understand the JavaScript SEO basics.* https://developers.google.com/search/docs/crawling-indexing/javascript/javascript-seo-basics · *The new evergreen Googlebot* (2019). https://developers.google.com/search/blog/2019/05/the-new-evergreen-googlebot
46. Chrome for Developers. *Overview of CrUX* and *CrUX methodology.* https://developer.chrome.com/docs/crux · https://developer.chrome.com/docs/crux/methodology
47. W3C. *Accessible Name and Description Computation 1.2* and *HTML Accessibility API Mappings.* https://www.w3.org/TR/accname-1.2/ · https://www.w3.org/TR/html-aam-1.0/
48. Hammer, M. A., Phang, K. Y., Hicks, M., Foster, J. S. *Adapton: Composable, Demand-Driven Incremental Computation.* PLDI 2014. https://matthewhammer.org/adapton/adapton-pldi2014.pdf
49. schema.org and W3C *JSON-LD 1.1.* https://schema.org/ · https://www.w3.org/TR/json-ld11/
50. Goose, language reference (pinned version `96bc6e2`). https://github.com/aardappel/goose/blob/96bc6e2d0efaa1dd87ec1b645d9f6a799590c242/docs/reference.md

### Project research records (primary reports)

- **[R1]** *Hokka Browser — JavaScript Engine Research Report*, 1 December 2026. Supplied by the user as `Pasted text(9).txt` (same content as `Pasted text(10).txt`), Phase I. §1–§6: M3 Pro measurements, JIT tiers, lifecycle, native JSC.
- **[R2]** *Hokka Browser — JavaScript Engine Research, Phase II*, 1 December 2026. `Pasted text(20261201-160713).txt`. §1–§5: public API audit, sustained VDOM, native embedding, watchdog, heap cap.
- **[R3]** *Hokka 0.5.0 — Final JavaScript Runtime Decision (Phase III: Bun vs. V8)*, 1 December 2026. `Pasted text(20261201-162928).txt`. §1–§4: Bun/Deno, dynamic pressure, final decision.

R1–R3 are texts shared by the user. The harness/JSON sources behind their `file:///Users/...` paths weren't accessible in this revision; the measurement tables were transcribed from the reports and not re-run.

- **[R4]** *Quill V0 smoke test, Goose half*, 1 December 2026. `quill-v0-smoke.zip`: `smoke.goose`, `host.c`, `smoke_c.h`, README. Linux x86-64, Goose `a4b796d`.
- **[R5]** *V0 smoke test, Mac + rusty_v8 half*, agent report, 1 December 2026. Apple M3 Pro, Goose `96bc6e2`, `v8 136.0.0`; a `v8-host` (Rust) driver. Raw output on the user's Mac, under `quill-browser/quill-v0-smoke/`.
- **[R6]** *Quill language benchmark, round 1: Goose vs Rust vs C*, 2–3 December 2026.
  - **Kit:** `quill-langbench.zip`, with `BENCH.md`, `SPEC.md`, `EXPECTED.txt`, `c/bench.c` (normative reference), `shim/`, `run.py`, `scale.py` and the `AGENT_LOG.md` template. The C reference and scaling script were also run on Linux x86-64 (2 cores, Ubuntu clang 18, rustc 1.97, Goose `a4b796d`).
  - **Mac run:** Apple M3 Pro, Apple clang 17, rustc 1.89, Goose `96bc6e2`.
  - **Agent report and files:** `goose/bench.goose`, `rust/bench.rs`, `results/results.md`, `results/results-before-shimfix.md`, `results/scale.md`, `results/goose-compile-profile.md`, `results/ISSUE_DRAFT.md`, `AGENT_LOG.md`. Raw output is on the user's Mac, under `quill-browser/quill-langbench/`.
- **[R7]** *Quill language benchmark, round 2: a re-entrant dispatch core*, 3 December 2026. `quill-langbench/round2/`: `host.c`, `core.goose` (324 lines), `core.rs` (433 lines), `AGENT_LOG.md`, plus the `footprint`/`vmmap` investigation of W5. Same Mac environment as R6.

- **[R8]** *Rendering Investigation (Experiment 001)*, PR [#114](https://github.com/ddawnlll/hokka-browser/pull/114), head cf5242878647229547a1c51e78e43a64a83401ac. [Results](https://github.com/ddawnlll/hokka-browser/blob/cf5242878647229547a1c51e78e43a64a83401ac/docs/research/rendering-001/RESULTS.md), raw measurements and limitations in that research tree.
- **[R9]** *Pixels as Programs (Experiment 002)*, PR [#122](https://github.com/ddawnlll/hokka-browser/pull/122), head b463d3a3be9808f08189458f4fd6337c1b505843. [RESULTS](research/rendering-002/RESULTS.md), [LIMITATIONS](research/rendering-002/LIMITATIONS.md), [REVIEW](research/rendering-002/REVIEW.md).
- **[R10]** *The Algebra of Pixels (Experiment 003)*, PR [#123](https://github.com/ddawnlll/hokka-browser/pull/123), first report head 20ea01de50db378c933751ebe766a193a3aeb5d0; merged head 3b6c5dab1913ccd660010803b9335b2ba97fba4a. [Mathematical specification](research/rendering-003/MATHEMATICAL_SPECIFICATION.md), [rule registry](research/rendering-003/RULE_REGISTRY.md), [theorems](research/rendering-003/THEOREMS.md), [proof audit](research/rendering-003/PROOF_AUDIT.md), [raw proof log](research/rendering-003/raw/proof-audit.txt), [results](research/rendering-003/RESULTS.md), [raw benchmark summary](research/rendering-003/raw/bench_003_summary.txt), [numerical error](research/rendering-003/NUMERICAL_ERROR.md), [prior art](research/rendering-003/PRIOR_ART.md), [limitations](research/rendering-003/LIMITATIONS.md), [independent review](research/rendering-003/INDEPENDENT_REVIEW.md), [reproduction](research/rendering-003/REPRODUCE.md). Reference proofs: [formal source](../research/rendering-003/formal/ARSC/). Implementation: [C compiler](../host/ar_scc.c), [Metal runner](../research/rendering-003/engine/ar_scc_runner.m), [browser harness](../research/rendering-003/browser/run_browsers_003.py), [planner evaluation](../research/rendering-003/benchmarks/eval_planner.py). Raw source records are authoritative for historic measurements; this revision did not independently rerun them.

### Technical references (0.5.0 onwards)

51. V8, the `v8::Isolate` API reference. https://v8.github.io/api/head/classv8_1_1Isolate.html (for API existence; the pinned crate version is verified separately).
52. V8 Sandbox, upstream description and security guidance. https://chromium.googlesource.com/v8/v8.git/+/main/src/sandbox/ · https://chromium.googlesource.com/v8/v8.git/+/a7db3ea846a0de02cf30c7e0c35dddb5041afae6/SECURITY.md (the limit of in-process mitigation).
53. Deno, rusty_v8 prebuilt releases. https://github.com/denoland/rusty_v8/releases · https://github.com/denoland/rusty_v8/blob/main/build.rs (targets and build options are verified per release).
54. WHATWG HTML living standard, event loops and scripting. https://html.spec.whatwg.org/multipage/webappapis.html (the normative reference for implementation; WPT is the judge).
55. V8 technical references: pointer compression, Orinoco GC. https://v8.dev/blog/pointer-compression · https://v8.dev/blog/trash-talk (references for R2's mechanism explanations; not causal measurement).
56. V8, untrusted code mitigations. https://chromium.googlesource.com/v8/v8/+/9b369f97c824958e7c821c1f0fccaebe0a7562f0/docs/untrusted-code-mitigations.md (the threat model related to process isolation).
57. Goose specification, §7.11 *Exporting Goose functions to C* (commit `a4b796d`). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/goose_spec.md
58. Goose language reference, §24 *Calling C and being called from C*, `export fn` (commit `a4b796d`). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/reference.md
59. Goose test suite, `test/codegen/export_callback.goose` and its expected error output (commit `a4b796d`). https://github.com/aardappel/goose/tree/a4b796d3b284458ce64167df5b876eb619a426cb/test/codegen
60. Goose design note, *Coroutines: stackless, value-typed, scheduled by libraries* (October 2026; not implemented). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/design/coroutines.md
61. Goose compiler source, `src/codegen_types.h`: `CodeGen::Unique()`, called from `CodeGen::EmitExports()` (lines 375–381 at `96bc6e2`; 369–375 at upstream `3fcfb2fd`). The profiling evidence, minimal reproduction and suggested fix are in [R6] `results/goose-compile-profile.md` and `results/ISSUE_DRAFT.md`; at the time of writing, the issue had not been filed upstream. https://github.com/aardappel/goose
62. Goose language reference (HTML), used for the syntax in `AGENTS.md`. https://aardappel.github.io/goose/docs/reference.html
63. Ponytail, a ruleset for AI coding agents that pushes toward the least code that works; `AGENTS.md` loads it at the start of every task. https://ponytail.dev/

---

## Appendix A. Citing this monograph from code (0.5.2)

Code cites the monograph so any reader, human or agent, can find out **why**. The rules live in `AGENTS.md` at the repository root (with `CLAUDE.md` pointing to it); this appendix is the monograph side of that contract.

### Citation format

| Form | Example | When |
|---|---|---|
| Stable tag | `[M:Y8]`, `[M:I1]`, `[M:E14]`, `[M:V0_EVIDENCE]` | Preferred. Tags survive renumbering. |
| Versioned section | `[M:0.5.2§9.2]` | When no stable tag fits. A bare `§9.2` is not allowed: sections move. |
| Reference | `[M:ref57]`, `[M:R6]` | When the code depends on an external fact (a spec rule, a measurement). |

CI checks that every `[M:…]` in the code resolves against this document. A broken citation breaks the build. If code needs a rule that the monograph doesn't have, the monograph is missing something: propose the addition, don't invent the rule in a comment.

### Stable tags

| Family | Tags | Defined in |
|---|---|---|
| Locked principles | I1–I10 | §1 |
| Direction rules | Y1–Y8 | §1 |
| Experiments | E1–E24 | §11 |
| Gates | H0, V0, LANG_GATE, M1c, M2–M7 | §12.1 |
| 0.7.0 architecture | HOKKA_BACKEND, TIER1–TIER3, JS_ABI, SHELL_CONTRACT, HOKKA_UI | §12.1b, §4.2, §9.2c, §10f |
| 0.8.0 architecture | TEXT_GEOMETRY, PAINT_TRACE | §10h, §12.1c |
| Lanes | K1–K8 | §4a |
| Research records | R1–R10 | References |
| Evidence labels | LITERATURE, DESIGN_INFERENCE, PROVISIONAL, LOCKED, OPEN_QUESTION, REJECTED, UNVERIFIED, REPO_EVIDENCE, EXPERIMENT_REPORT, ARCH_DECISION, V0_EVIDENCE, BENCH_EVIDENCE | Document status |
| Rendering rule registry | ARSC-R1–ARSC-R10 | §10b (rule IDs, distinct from R1–R10 research records) |
| Named contracts | EXPORT_CONTRACT (§9.2), EXPORT_BUDGET (§9.2), TRAMPOLINE (§9.2), DISPATCH_SM (§9.2), HANDLE (§5), HOKKA_LEDGER (§6.3), PORTABILITY (§4.3), DEPENDENCY_CONTRACT (§4.3), ENCODING_GATE (§10g) | as listed |

Tags are never reused. A retired rule keeps its tag, marked retired, so old citations still resolve to an explanation.

### What `AGENTS.md` asks of code, in one screen

- **Before writing:** load Ponytail (`full` mode) and walk its ladder: does it need to exist, is it already here, does the standard library, the platform or an existing dependency do it, can it be one line? Only then, the least code that works. Simplicity never removes validation, error handling, security or accessibility.
- **Every file** opens with a header: WHY it exists, WHAT it does, WHERE it sits (a small ASCII map of who calls whom), its INVARIANTS, and the MONOGRAPH tags it depends on. A commit that changes a file's responsibility updates its header in the same commit.
- **Every function** has a comment saying what it does. Exports and non-trivial functions add the contract: called by, returns, fails, cost, see. Inside, comment steps and reasons, not single lines that already read as English. Deliberate shortcuts are marked `SKIP:` and logged.
- **Goose function shape:**
  - it fits on one screen;
  - guards first (`guard … else { return …; }`), at most three levels of nesting;
  - the last expression is the result.
- **Goose names:** exports are `hokka_<area>_<verb>`; names are unique and greppable.
- **Goose data:** plain structs and arrays (`T[>..]` by default); indices instead of long-lived references.
- **Goose errors:** `bool`, `T?` or a status `enum`; a status code at every export.
- **The architecture rules** in §1 (Y8 above all) are not code-level choices. Breaking one is a design change: stop and ask.

---

*Write less. Make it obvious. Leave it true.*
