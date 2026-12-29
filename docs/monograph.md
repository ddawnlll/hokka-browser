# Hokka: Because Memory Matters

**One engine for people and agents. Research monograph and architecture design document.**
Author: Yusuf Ali Karaca (ddawnlll) · Version: **0.9.1** · Date: 19 December 2026 · Repository: `ddawnlll/hokka-browser` (baseline `main` at `b3e9db5`; Windows measurements from `perf/gpu-host-on-demand` at `ce259b2`)

> **Hokka is a browser whose engine treats memory as the product.**
>
> People run one browser. Agents run thousands. The same engine should serve both, and it should cost a small fraction of the memory that today's engines cost.

**About this version.** 0.9.0 is a rewrite from scratch, not a patch on 0.7.0. The 0.7.0 text, with its full historical evidence tables and change log, is preserved unchanged in [`docs/monograph-0.7.0.md`](monograph-0.7.0.md). The 0.8.0 text-geometry revision (branch `docs/080-text-geometry`, commit `edab6f6`) is folded in here as §10h with the owner's later decisions applied. **Section numbers and stable tags are kept** wherever code already cites them; what a number means has been rewritten for 0.9.0. Appendix B maps what moved and what was retired.

**What 0.9.0 decides, in one screen**
- **Two users, one engine.** Hokka serves people (a desktop browser) and agents (a headless engine that reads meaning instead of pixels). Both use the same DOM, layout, Scene IR and Semantic IR (§10i, AGENT_MODE).
- **Compute, don't keep.** Anything that can be recomputed is held only inside one shared budget: no pixel cache, images decoded at display size, one framebuffer, per-document storage released in one move (§6.3, §10b).
- **The CPU draws the page; the GPU is a peripheral.** Pages render on the CPU with damage tracking. The GPU starts only for consumers that need it (WebGL, WebGPU, hardware video) in a separate, killable helper process, and leaves no trace in the browser process when it stops (§10b, GPU_HOST). Measured on Windows: a GPU-free page costs 13.8 MB private working set; with the GPU stack in the browser process it cost 236 MB, and 221 MB of that stayed after the GPU was released, until the process ended.
- **Agents read the Semantic IR.** An agent receives a compact accessibility-tree snapshot with stable references, layout facts and diffs, and acts through about ten verbs. It never needs a screenshot; when it asks for one, the bytes are identical on every machine (§10d, SEMANTIC_PROTOCOL).
- **Agents say who they are.** Hokka never impersonates a person or another browser. Agent traffic carries an explicit token and can be signed with the operator's key under the IETF Web Bot Auth draft (§10i, BOT_IDENTITY).
- **NetBSD's discipline, in this repository.** A machine-independent core and thin machine-dependent ports. The repository is not restarted; the boundary is drawn and enforced where the code already is (§4.3).
- **Looking forward.** Windows 95 and Windows XP are no longer targets. The first new port is Linux headless, where agents live (§4.3, §13).

> Simplicity is not a goal; it is the result of naturalness.
> Little code, few dependencies, low resource use. Only as much complexity as needed.

---

## Document status and how to read it

> **EVIDENCE-BOUND / PARTIALLY IMPLEMENTED.**
> - **Inherited evidence.** Parser, DOM and style measurements (M0–M1b), the JS engine study (R1–R3), the V0 smoke test (§11.1), the language gate (§11.2), rendering experiments 001–004 and 008 (§11.3) and experiments 006–007 (§11.4–§11.5) are carried forward. Their full tables are in `docs/monograph-0.7.0.md` and in `docs/research/`.
> - **New evidence in 0.9.0.** The Windows memory campaign of 19 December 2026 (§11.6, [R15]) measured the CPU presenter, the GPU stack, a GPU helper process and Chrome's JavaScript heap on the same machine. Its raw files are committed on branch `perf/gpu-host-on-demand` under `bench/results/`.
> - **Decisions, not results.** Agent mode, the semantic protocol, agent identity and the density benchmark are `ARCH_DECISION`s. None of them is implemented at the baseline commit.
>
> It is **not yet proven** that Hokka uses less total memory than Chromium, Firefox or Ladybird on the same real sites with the same security guarantees. Decisions, reported measurements and verified integrations are kept apart.

Every claim carries one of these labels:

| Label | Meaning |
|---|---|
| `LITERATURE` | A bounded claim supported by an external source |
| `DESIGN_INFERENCE` | A testable engineering inference |
| `PROVISIONAL` | A decision that can be reversed |
| `LOCKED` | A rule whose change would change the project's identity |
| `OPEN_QUESTION` | A question with no answer yet |
| `REJECTED` | An option left out on purpose |
| `UNVERIFIED` | An external claim not yet checked against a primary source |
| `REPO_EVIDENCE` | Code or records readable at a specific commit |
| `EXPERIMENT_REPORT` | A reported local measurement; source artifacts may be inspected, but no independent rerun is implied |
| `ARCH_DECISION` | A direction chosen for the implementation line; implementation and acceptance tests may not exist yet |
| `V0_EVIDENCE` | A measurement from the V0 smoke test, with shared sources (§11.1) |
| `BENCH_EVIDENCE` | A measurement from the language benchmark, with shared sources and checksums (§11.2) |

**Rules for reading.**
- Section numbers that code cites (`[M:0.5.2§9.2]` and similar) still exist and still describe the same subject. A versioned citation means "this subject, as written in that version"; the archived text answers exactly what that version said.
- Reference numbers 1–63 and research records R1–R10 keep their numbers. New references start at 64; new research records start at R11.
- Measurements on different operating systems are never merged. Windows private working set, Windows commit, Linux PSS/USS and macOS `phys_footprint` are different columns (§6.3).
- One test passing never proves that another feature works. A platform that was not run is BLOCKED, never PASS.

> **Name note.** The browser was called Quill until December 2026; that name collides with the Quill rich-text editor on npm [27]. Historical paths such as `quill-browser` are kept for reproducibility.
>
> **Compiler pin.** Goose `v2026.5` (`toolchain/goose-version.txt`, verified by `toolchain/SHA256SUMS` and `scripts/install-goose.sh`).

---

## Summary

Browsers use a lot of memory, and the usual explanations are about language. This monograph argues, as every version has, that **most browser memory comes from policy, not language**: what is kept, copied, preloaded and never let go.

0.9.0 adds two facts that change what that thesis is for.

**Memory became expensive again.** `LITERATURE`: industry trackers expected DRAM contract prices to rise by roughly 55–60% in the first quarter of 2026 alone, as AI data centres absorbed supply [65]; a Deloitte analysis reported that AI-server DRAM roughly doubled in cost over the same quarter [66]. A browser that needs a tenth of the memory is no longer only a nicer browser. It is a cheaper machine.

**The web gained a second kind of user.** People open one browser. Agent operators open hundreds or thousands of them, one per task. `UNVERIFIED` vendor claim: a hosted-browser provider states that each headless Chrome instance takes more than 500 MB of RAM [67]. Whatever the exact figure, the per-session fixed cost is multiplied by the number of sessions, and that multiplication is where Hokka's design pays off most.

So 0.9.0 serves both users with one engine:
- **People** get a desktop browser whose page rendering runs on the CPU with damage tracking, inside a single budget, with the GPU started only when a page truly needs it.
- **Agents** get the same engine without paint: they read the page's meaning from the Semantic IR, act through a small set of verbs, and receive byte-identical screenshots when they ask for one.

The engine is the same one 0.2.0–0.8.0 built: an indexed DOM in Goose, V8 for JavaScript, a Scene IR for drawing, a Semantic IR for meaning, one-way control flow, and a judge for every subsystem. What 0.9.0 removes is as important as what it adds: the GPU-first tier waterfall, the Windows 95 portability target, and any assumption that pixels deserve to be kept.

> The scene persists; pixels are disposable. For an agent, even the scene's pixels are optional.

---

## Problem statement

### The wrong question

> "Which language should I write it in so the browser uses less RAM?"

Language affects the engine's own data (DOM, styles, layout boxes). `LITERATURE`: the JavaScript heap of the pages themselves is typically a large share of total browser memory [1]. The 0.9.0 measurements agree: on Discord's login page and a YouTube watch page, Chrome's live JavaScript heap after garbage collection was 53.0 and 50.0 MiB respectively (§11.6). No renderer, however light, makes that number go away.

### Hokka's question

> "What **must** the engine keep? Can it let go of everything else, for a person and for a thousand agents, and do Discord and YouTube still work when it does?"

### Criteria for success and failure

Memory, correctness, latency and security are measured together, on the same machine, against the same sites.

- **People: the 1 GiB contract.** Hokka's full product stays within 1,024 MiB of CPU + GPU memory with Discord, YouTube and ten background tabs open (§6.3). The target ratio against Chromium remains an `OPEN_QUESTION`, re-measured under equal security guarantees (E1).
- **Agents: density.** On the same server, with the same task set and the same model, Hokka sustains at least ten times as many concurrent sessions as headless Chrome, with the same task success rate (§10i, E26). This is a claim to prove, not a result.
- **Determinism.** The same page with the same fonts produces the same Semantic IR and the same screenshot bytes on Windows and Linux (E27, E28).
- **Failure is information.** If an idea loses to measurement, the idea goes. The 0.9.0 campaign already removed two: the GPU-first default and the expectation that an allocator setting alone would make the GPU cheap (§11.6).

---

## 1. Constitution: Hokka's locked principles

The principles below are `LOCKED`. A proposal that changes one of them is not a new version but a new project. 0.9.0 changes none of them; it applies them to a second kind of user.

| # | Principle | Meaning |
|---|---|---|
| **I1** | **The default state is letting go.** | Keeping something in memory needs a reason; letting go doesn't. |
| **I2** | **The only thing alive is what is visible.** | Only the foreground tab is fully live. Exceptions are marked explicitly. For an agent session, "visible" means the document the agent is observing. |
| **I3** | **Memory is a contract, not an outcome.** | The browser has a total budget, and the budget is visible to the user or the operator. |
| **I4** | **The fastest code is code that doesn't run.** | Ads, trackers and speculative loading never start. In agent mode, paint never starts unless asked. |
| **I5** | **RAM is a workspace, not a warehouse.** | Caches go to disk. RAM holds only what is in use right now. |
| **I6** | **Data is contiguous.** | Indices instead of pointers, arrays instead of scattered objects. |
| **I7** | **Personalisation is code.** | Mods, not extensions: they arrive as source and are compiled into the browser. |
| **I8** | **Every decision is measured.** | No complexity is permanent unless its contribution to the memory contract is measured. |
| **I9** | **The scene persists; pixels are disposable.** | The engine keeps what to draw, not drawn pixels. Off-screen textures are the first to go under memory pressure. |
| **I10** | **Every subsystem has a judge.** | No subsystem merges without a judge measuring its correctness. A judge and its code never change in the same change. |

### Direction rules

`LOCKED`. These bind *how* the principles are applied. Y1–Y7 date from 0.4.0, Y8 from 0.5.1. (*Y* is from the Turkish *yön*, "direction"; the tags are kept because code cites them.)

| | Rule | Binding meaning |
|---|---|---|
| **Y1** | **We never give up our own engine.** | HTML, CSS, DOM, layout, scene and semantics are Hokka's. The default engine is Hokka for every tab and every agent session. |
| **Y2** | **WebKit is never the foundation.** | The borrowed engine is a removable shell feature, opened only at the user's request and not tied to the core (§10c). |
| **Y3** | **Modern web compatibility is kept; Chromium's architecture is not imitated.** | Behaviour is compared (§4a); internals are not copied. Process boundaries are decided by measurement, for our own reasons. The 0.9.0 GPU helper process is such a decision (§7, §11.6). |
| **Y4** | **Use libraries; never hand over architectural control.** | V8, HarfBuzz, wgpu, libdatachannel and other leaves may be used. Data structures, lifetimes and scheduling stay in Hokka. We don't write our own JS engine. |
| **Y5** | **Needless abstraction is removed.** | No intermediate layer may store the same data twice. No display list; no pixel cache; the agent protocol is a view of the Semantic IR, not a second tree (§10b, §10d). |
| **Y6** | **Memory, CPU and GPU optimisation are core goals.** | Every new structure shows its lifetime and its release event (I1); every optimisation is measured (I8). |
| **Y7** | **Identity does not change for a one-month target.** | A calendar can narrow scope; it cannot change the architecture. |
| **Y8** | **Goose never calls the outside world; the outside world calls Goose.** | Goose uses `extern fn` only for leaf functions that are certain not to call back. V8, the OS, the GPU helper and the agent protocol flow in through a trampoline; Goose returns intents (§9.2). |

### Rendering corollary (0.7.0, revised in 0.9.0)

`ARCH_DECISION`: I1, I3, I5, I8 and I9 imply that the renderer keeps no pixel that can be recomputed within the frame budget. The authoritative state is the Scene IR. A frame is produced by recomputing only what changed (damage) into one output surface. A cache, retained region or GPU texture exists only with an owner, an invalidation event and a budget entry, and the budget may evict it at any time. Exact visual semantics are never weakened to save memory (§10b).

### Portability corollary (0.7.0, revised in 0.9.0)

`ARCH_DECISION`: I3, I8, I10, Y1, Y4, Y5 and Y8 imply a machine-independent core with thin machine-dependent ports. Logic that does not depend on an operating system lives in the core, even when only one port needs it today. A port supplies windows, input, files, clocks, network, fonts and presentation; it decides nothing (§4.3).

### Text geometry corollary (0.8.0, revised in 0.9.0)

`ARCH_DECISION`: I6, I8, I10, Y5 and SHELL_CONTRACT imply that text geometry is engine data. Font metrics come from one portable reader, layout computes the baseline, the portable painter computes decorations, and, since the owner chose identical pixels over native text appearance, glyphs are shaped and rasterized by the same portable leaves on every platform (§10h).

### Agent corollary (0.9.0)

`ARCH_DECISION`: I1, I2, I4, I9, Y1 and Y5 imply that an agent is a first-class reader of the page and costs only what it reads. It observes the Semantic IR, never a second tree; it starts no paint, no GPU and no textures unless it asks; it acts through the same activation paths a person uses; and it carries the same authority as the user or operator who started it, never more (§10d, §10i).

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

> Wu wei is not running from hard problems. It is solving hard problems without creating needless complexity.

---

## 2. Where does the memory go?

Hokka's design starts from where today's browsers spend memory. There are six layers, and 0.9.0 adds a seventh that only appears when many sessions run at once.

```mermaid
flowchart TB
    subgraph PAGE["The page's decision · the browser can't shrink it"]
        A["1 · JavaScript heap<br/>app state, caches, frameworks"]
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
    subgraph MULT["The multiplier · 0.9.0"]
        G["7 · Per-session fixed cost<br/>× number of sessions"]
    end
    PAGE ~~~ POLICY ~~~ LANG ~~~ MULT
```

- **Layer 1 is the page's own decision.** `LITERATURE`: lowering a GC heap limit reduces memory but makes collection run more often [1]. The browser cannot delete objects a page holds; it controls heap limits and the lifetime of background work.
- **Layer 2 is security copies.** `LITERATURE`: Site Isolation puts documents of different sites in different processes [2], and rendering data is duplicated per process [3]. Isolation is not waste (§7).
- **Layer 3 is execution.** `EXPERIMENT_REPORT` [R1–R3]: JIT code and compiler workspace cost memory, but better code can reduce temporary objects and energy. Turning the JIT off is not an automatic saving (§3).
- **Layer 4 is pixels.** `DESIGN_INFERENCE`: a 4000 × 3000 photo decoded as RGBA takes 48 MB even when shown as a thumbnail. `REPO_EVIDENCE` [R15]: on Windows, the GPU stack alone cost about 220 MiB of private working set before a single page pixel was drawn (§11.6).
- **Layer 5 is speculation.** `LITERATURE`: extensions run in separate processes, and browsers preload pages aggressively [4].
- **Layer 6 is the engine's data**, where the core language matters most directly (§5, §11.2).
- **Layer 7 is the multiplier.** `DESIGN_INFERENCE`: an agent operator pays layers 2–6 once per session. A fixed cost of 300 MB is a nuisance for a person and a server bill for an operator running a thousand sessions.

**What the 0.9.0 campaign showed** (`REPO_EVIDENCE` [R15], Windows 11, 1280 × 720, 3-run medians, private working set / commit in MiB):

| Page | Hokka today (CPU presenter) | Chrome 159: live JS heap after GC |
|---|---:|---:|
| Blank | 14.6 / 37.6 | 0.4 |
| Wikipedia article | 39.9 / 71.0 | 5.0 |
| Wikimedia Commons (image-heavy) | 39.2 / 68.0 | 6.1 |
| YouTube watch page | 33.4 / 74.2 | 50.0 |
| Discord login | 22.1 / 44.7 | 53.0 |

Two readings follow. On document-like pages, Hokka's largest active cost is decoded images (layer 4), which is policy and can shrink (§10b). On application pages, Chrome's JavaScript heap alone is larger than Hokka's whole process today, because Hokka does not yet run those applications' full JavaScript. When it does, layer 1 will dominate, and V8 pointer compression, which the current build lacks, will matter (§9.6).

**Conclusion** (`DESIGN_INFERENCE`): most of Hokka's gain still has to come from policy in layers 2–5 and from the multiplier in layer 7. Goose's contribution is in layer 6, plus its ability to return pages to the operating system on request (§11.2).

---

## 3. Evidence audit: the engine and JIT decision

`ARCH_DECISION` (0.5.0, unchanged): **V8 with an optimising JIT, embedded behind a Hokka-native host runtime.** Hokka does not write an ECMAScript or WebAssembly compiler. DOM, networking, scheduling, permissions, drawing and meaning stay Hokka's (§9).

### 3.1. Method and limits of the three studies

R1–R3 were run on 1 December 2026 on an Apple M3 Pro (18 GiB, macOS 26.1). R1 compared system JSC, V8 16.1.1 and SpiderMonkey in eight configurations; R2–R3 embedded V8 through the Rust `v8` crate 136.0.0 and ran Bun 1.4.4 and Deno 2.0.4. CLI engines and the embedded engine are different builds and are never merged into one score. The 1,200-frame workloads ran for about 0.12–0.23 s; they are synthetic, not long-lived real sites. R1–R3 are `EXPERIMENT_REPORT`s transcribed from the reports; their raw files were not re-run.

### 3.2. Phase I: short workloads

JSC's full JIT won the short tests (geomean 30.02 ms against V8 Full's 36.49 ms), and baseline-only configurations were roughly 34–64× slower on heavy computation for a peak-memory difference of under 1 MiB [R1]. The lesson kept from Phase I: an optimising JIT pays for itself; "small engine" is not an argument on its own. Full table: 0.7.0 §3.2.

### 3.3. Phase II: sustained allocation, the embedding API, and the reversal

The decisive run kept 4,000 entities, 2,000 messages and a ~1,500-node virtual DOM alive under churn [R2, experiment 11]:

| Configuration | Time (ms) | Median footprint (MiB) | Peak (MiB) | p99 frame work (ms) | Energy (mJ) |
|---|---:|---:|---:|---:|---:|
| JSC Full | 230.2 | 165.80 | 323.77 | 0.440 | 789.8 |
| JSC Full, gcMaxHeap 32M | 143.6 | 56.70 | 64.23 | 1.180 | 787.7 |
| V8 Full | 172.1 | 20.49 | 30.19 | 0.239 | 744.6 |
| V8 Maglev | 121.9 | 19.41 | 28.33 | 0.191 | 667.2 |
| V8 OptimizeForSize | 147.1 | 14.50 | 19.20 | 0.208 | 872.9 |

- V8 Maglev's peak was 91.25% below default JSC's, and about 2.2–2.3× below tuned JSC's.
- Plausible mechanisms are pointer compression, a copying nursery and a compacting GC [55]; no ablation separated them. **0.9.0 note:** Hokka's current V8 build does not enable pointer compression (§9.6), so one of these mechanisms is absent from the shipping engine today.
- **Embedding was decisive.** JSC's public C API lacks ES module loading, heap observation and limits, explicit microtasks, a watchdog and host GC tracing; the corresponding V8 APIs are public [51].
- V8 is not better on every axis: ten light isolates cost 86.59 MiB against JSC's 42.31 MiB. That fixed cost per isolate shapes tab and session policy (§6.1).

### 3.4. Phase III: runtimes and live pressure control

Bun can be a small, fast runtime (VDOM peak 46.49 MiB), but it has no public embedding API and exposing Node/FFI authority to web content is unsafe; Deno adds cost without giving Hokka a browser host [R3]. The lesson kept: **start infrastructure lazily and keep resource lifetimes explicit.** Live memory-pressure notifications, not start-up flags, are Hokka's runtime control (§6.4).

### 3.5. How V8 executes, and what 0.9.0 keeps

V8 runs JavaScript through Ignition bytecode, Sparkplug baseline code, Maglev and TurboFan, deoptimising when assumptions break. Full JIT means the optimising tiers are allowed, not that everything is compiled ahead of time.

- **The JIT stays on.** `LITERATURE`: V8's `--jitless` mode does not expose WebAssembly at all [79]. Hokka requires WebAssembly (§10a), so an interpreter-only production engine is not an option.
- **Hardening without a JIT** remains a possible separate product mode, managed by the OS sandbox, an up-to-date engine and site boundaries (§7), not the default.

> Less mechanism doesn't mean less work. Hokka saves on the code it doesn't run, and runs the code it must run efficiently.

---

## 4. Architecture

The target architecture of 0.9.0. It is a direction, not a claim that every box exists at the baseline commit; §10b and §11.6 record what exists.

```mermaid
flowchart TB
    subgraph CORE["Machine-independent core · Goose + portable C"]
        C1["HTML / CSS parsers · indexed DOM"]
        C2["Style · layout · text geometry"]
        C3["Scene IR · what to draw"]
        C4["Semantic IR · what it means"]
        C5["Damage analysis · CPU raster"]
        C6["Lifecycle · memory governor · ledger"]
        C7["Host runtime · Web APIs · event loop"]
    end
    subgraph USERS["Two users"]
        U1["Desktop · Hokka UI chrome<br/>HTML/CSS/JS on Scene IR"]
        U2["Agents · semantic protocol<br/>native · CDP subset · MCP"]
    end
    subgraph MD["Machine-dependent ports · thin"]
        P1["Windows desktop · Win32 + GDI present"]
        P2["macOS desktop · Cocoa"]
        P3["Linux desktop · Wayland/X11"]
        P4["Linux headless · agents, no window"]
    end
    subgraph EXT["Separate processes and leaves"]
        V["V8 · JS + WASM · hokka_js_abi.h"]
        G["GPU helper process · on demand<br/>WebGL · WebGPU · video"]
        N["Network broker · platform TLS"]
    end
    TR["Trampoline · blind driver · Y8"] -->|"exports"| CORE
    CORE -.->|"intents"| TR
    TR --> V
    TR --> N
    TR -->|"command ring"| G
    G -->|"pixel ring · shared memory"| C5
    U1 --> CORE
    U2 --> CORE
    CORE --> MD
```

### 4.1. Ownership boundaries (0.5.0; updated 0.9.0)

| Layer | Owner | Data / authority held |
|---|---|---|
| Platform port (MD) | Hokka adapter per OS: `Win32`, `Cocoa`, `Wayland/X11`, headless | Window or no window, surface, input, clipboard, fonts, files, clock, presentation of the CPU framebuffer. No decisions (§4.3). |
| Hokka UI | Privileged chrome document on the Scene IR | Tabs, address bar, command palette, memory inspector, settings; isolated from web origins (§10f) |
| Agent host *(0.9.0)* | Hokka | Semantic snapshots, diffs, action verbs, deterministic screenshots, agent identity and signing (§10i) |
| Trampoline | Thin C/Rust driver | Carries out the intent Goose returns: run JS, microtasks, network, GPU helper commands, OS waits; cleans up dispatch on every exit path (§9.2) |
| Content core (MI) | Goose + portable C leaves | HTML/CSS, DOM, layout, text geometry, Scene IR, Semantic IR, damage, budget policy, encoding decision |
| Execution | V8 behind `hokka_js_abi.h` | JS objects, bytecode, JIT, Promises, WASM; no OS authority |
| Network | Hokka broker + platform TLS | Fetch policy, cookies, cache, connections |
| GPU helper *(0.9.0)* | Separate killable process | WebGL/WebGPU/video device, its driver and its memory. The browser process never loads a GPU driver (§7, §10b). |
| Rendering correctness | Independent judges | Pixel, paint-trace, semantic and determinism judges; Lean reference proofs at build time only |

Same-origin policy, network and semantic access bind through one authority registry in the broker; a renderer's or an agent's own claims are never trusted. The boundary has one direction: the outside world calls Goose's exports, and Goose does not call the outside world (Y8, §9.2).

### 4.2. Execution profiles (0.9.0; replaces the 0.7.0 tier waterfall)

`ARCH_DECISION`: there is one renderer, not a waterfall of renderers. Page pixels are always produced by the CPU raster path from the Scene IR, with damage tracking (§10b). What varies between profiles is what else is started.

| Profile | Started | Never started |
|---|---|---|
| **Desktop** | Window, CPU raster, framebuffer presentation; GPU helper only while a GPU consumer exists | GPU driver in the browser process |
| **Agent** | DOM, style, layout, Semantic IR, V8; CPU raster only for a requested screenshot | Window, framebuffer, GPU, textures |
| **Semantic dump** (`hokka --semantic`) | DOM, style, layout, Semantic IR | Scene raster, GPU, V8 unless JS is requested |

**The 0.7.0 tiers, retired.** The tags stay so old citations resolve (Appendix B):
- **TIER1** (modern GPU over `webgpu.h`) is no longer a page renderer. Its code becomes the GPU helper's device layer (§10b).
- **TIER2** (OpenGL presenter) is retired. Its measured cost (97.7 MiB private working set for a blank page, §11.6) exceeds the CPU path's, and it adds a second set of pixels to keep identical.
- **TIER3** (CPU framebuffer) is now simply the renderer.
- **HOKKA_BACKEND** (`hokka_backend.h`, the probe) remains as the place where a port declares which profile and which presenter it offers.

Why one renderer: the CPU path is measured to be both the cheapest (13.8 MiB private working set for a blank page on Windows against 236 MiB with the GPU stack, §11.6) and, with damage tracking, fast on real web pages (Experiment 008: 36.5–96.3% lower critical-path latency on low-damage workloads, §11.3). A single renderer also makes "identical pixels on every platform" a property of one code path instead of a negotiation between several.

### 4.3. Portable core and dependency contract (0.7.0; revised 0.9.0)

`ARCH_DECISION` — **one core, many thin hosts; reuse correctness, invent efficiency, minimise ownership.** This is NetBSD's discipline: almost everything is machine-independent (MI) and written once; a machine-dependent (MD) port is small enough that adding one takes days, not months. 0.9.0 applies it inside the existing repository. The repository is not restarted (§13).

```mermaid
flowchart TD
    H["MI core · Goose · DOM · HTML/CSS · layout · text geometry · IRs · damage · budget"]
    L["MI portable C leaves · encoding · shaping · font tables · rasterization · codecs · integer blend"]
    T["C ABI / Y8 trampoline"]
    P["MD ports · window/no window · input · files · clock · network · fonts · present"]
    H -->|"non-reentrant leaf calls"| L
    T -->|"events / exports"| H
    H -.->|"intents"| T
    T --> P
    P --> W["Windows desktop"]
    P --> M["macOS desktop"]
    P --> X["Linux desktop"]
    P --> S["Linux headless · first new port"]
```

#### PORTABILITY — boundary rules

- MI code must not include platform headers (`<windows.h>`, Cocoa, POSIX-only, DRM, graphics APIs) or call the OS directly. A CI check enforces this (W1, §12.1d).
- Logic that does not depend on the OS is MI even when only one port uses it today. `REPO_EVIDENCE` of the current gap: URL normalisation (`normalize_user_url`, which turns `about:blank` into a search) lives in `windows/main.cpp` (§11.6), and the integer canvas blend formula lives in `windows/gpu_canvas_ring.cpp` on the GpuHost branch. Both are MI logic in an MD file; W1 moves them.
- Preserve Y8: Goose calls only non-reentrant leaf functions. Callback-capable or OS-facing operations execute through the trampoline.
- Use explicit integer widths, checked size conversions, explicit byte order and defined alignment. Never assume SIMD or pointer width; SIMD paths are compared against a scalar reference.
- No retained full-document surface. Viewport or band work only, with explicit lifetimes.
- A port that was not built and run on its target is BLOCKED. A cross-build alone is not a port.

#### Targets (0.9.0)

| Target | Profiles | Status |
|---|---|---|
| Windows x64 | Desktop | Shipping preview; CPU presenter default on the GpuHost branch (§11.6) |
| macOS arm64 | Desktop | Shipping preview; native verification per release |
| Linux x64 / arm64 | Desktop, Agent, Semantic dump | Desktop exists (`linux/`); headless agent port is W4 |
| NetBSD, OpenBSD, FreeBSD | Desktop, Agent | After Linux headless; the MI/MD boundary is what makes them cheap |
| Windows 95, Windows XP | — | **No longer targets** (§13). The 0.7.0 Win95 experiment and its records are archived. |

`REJECTED` for 0.9.0: profiles as forks. Profiles are configurations of one engine.

#### DEPENDENCY_CONTRACT — admission rules

| Criterion | Requirement |
|---|---|
| Correctness | Relevant standards, upstream maintenance and tests; independent fixtures or fuzzing |
| Language / ABI | Portable C preferred, C99 baseline; narrow C ABI; no new mandatory toolchain |
| Portability | Verify compiler, CRT, imports, widths, endianness and the scalar baseline; no unconditional modern-OS calls |
| Ownership | Caller-controlled or explicitly released buffers; bounded allocations; no hidden unbounded cache or mandatory background thread |
| Build | Pin source, version, checksum, licence and patches; offline reproducible build; only required modules |
| Cost | Before/after idle and peak private memory, allocations, throughput, binary size, build time |
| Security | Provenance, licence obligations, advisories, update path, malformed input, fail-closed behaviour |

A larger archive does not prove higher RSS, and read-only tables are not free: measure on equal workloads and charge every library resource to I3. Prefer upstream fixes to forks. Do not import another browser under the guise of a leaf library. `REPO_EVIDENCE` of the rule at work: wgpu-native is pinned from a trunk commit (`418b61e8`) with only the `dx12` and `wgsl` features, its DLL, import library, headers and SHA-256 committed (§11.6).

### Why Goose

`LITERATURE` [11]: Goose has no heap; every dynamic value lives on compiler-managed data stacks and is released when its scope ends. It is memory-safe without lifetime annotations, compiles to a single C file and calls C through `extern fn`.

`BENCH_EVIDENCE` (§11.2): on five browser-core workloads Goose ran at 0.98–1.26× C and was ahead of or level with Rust on every one; it returned 256 MiB to the OS after release where C and Rust under macOS libmalloc kept freed memory dirty; and an agent wrote a re-entrant dispatch core in Goose on the first attempt, shorter and faster than the Rust version with the same trace hash.

`OPEN_QUESTION`: Goose is young and has one principal author; it compiles only whole programs; and compile time is quadratic in the number of `export fn`s, from a known compiler bug with a drafted fix [61] (§9.2, §14).

### Why not Zig, why not Rust

`REJECTED`. Zig's explicit allocators fit Hokka's arenas, but Goose's question ("does memory have to be scattered?") is Hokka's question, and in a years-long project liking the language is an engineering requirement. Rust was rejected by measurement in 0.5.2: it won none of the language gate's four questions (§11.2). Rust stays only as the optional binding layer for V8, with its own exit criterion (§9.6).

---

## 4a. The judge architecture: engineering in the agent era

`LOCKED`: the application of I10.

Agents can write code around the clock. What they cannot do is know what is correct. An agent without a judge produces code that looks plausible but is wrong. Hokka's first engineering product is therefore not the engine; it is the judge, and with judges in place the engine can be radical because compatibility and cost are measured.

### Judges

| Judge | What it measures | Lane | Status |
|---|---|---|---|
| html5lib tokenizer, WPT tree-construction | Parser correctness | K1 | In the repository |
| css-parsing-tests | CSS parser correctness | K2 | In the repository |
| **WPT** [42] | Standard behaviour | K1, K2, K4, K6 | Pinned baseline; pass counts only rise |
| **Chrome oracle** | Computed style, layout boxes, pixel diff | K2, K3 | Partial |
| **Budget gate** | Private working set, commit, PSS/USS, peak, GPU, JS heap, idle CPU | All | Partial; ledger correction in W3 (§6.3) |
| **Frame time** | p50 / p95 / p99 frame time, scrolling, idle frames | K3 | In the repository (`--tier-bench`) |
| **Pixel and paint trace** *(0.8.0)* | Byte-identical canonical paint trace and pixels for the same Scene IR on every port | K3, K7 | Proposed (PAINT_TRACE, E24) |
| **Input trace** | Byte-identical canonical input trace on every shell | K7 | In the repository (`judges/input_trace`) |
| **GPU helper gates** *(0.9.0)* | Modules loaded per process, helper memory, memory after close, open latency, composite pixels | K3, K7 | On the GpuHost branch (`judges/gpu_host_bench.cpp`, `gpu_composite_test.cpp`, `gpu_cmd_ring_test.cpp`) |
| **Semantic oracle** | Accessibility tree and extracted meta/link set against headless Chrome | K8 | Partial |
| **Semantic determinism** *(0.9.0)* | Same page → same Semantic IR snapshot bytes on every port | K8 | Proposed (E27) |
| **Screenshot determinism** *(0.9.0)* | Same page and fonts → same screenshot bytes on Windows and Linux | K3, K8 | Proposed (E28) |
| **Agent density** *(0.9.0)* | Concurrent sessions and task success on WebArena, against headless Chrome | K8 | Proposed (DENSITY_BENCH, E26) |
| **Security gate** | OS sandbox, origin IPC, site isolation (#19) | K4, K5, K7 | Before public-internet release |
| **Language gate** | Same workloads in Goose, Rust and C | Core | Passed (§11.2); re-run on compiler moves |

### Lanes and contracts

Lanes connect only through contracts, so many agents can work at once without trampling each other.

```mermaid
flowchart LR
    K1["K1 · Parse + DOM"] -->|"DOM API"| K2["K2 · Style + Layout"]
    K1 -->|"DOM API"| K4["K4 · JS + Web API bindings"]
    K2 -->|"Scene IR writes"| K3["K3 · Scene + Render"]
    K2 -->|"style + DOM identity"| K8["K8 · Semantics · agents · AX · SEO"]
    K5["K5 · Network"] -->|"Fetch interface"| K1
    K6["K6 · Media · WASM · WebRTC · GPU consumers"] -->|"pixel ring"| K3
    K7["K7 · Shell · ports · lifecycle · mods"] -->|"Tab / session API"| K1
    K4 -->|"Engine interface"| K6
```

### Rules

1. **Ratchet.** A change that lowers a judge's score doesn't merge.
2. **A judge and its code change separately.** Expected results are never edited in the same change as the code; adding to an XFAIL list needs human approval.
3. **The unseen set.** Sites and agent tasks the agents have never seen are kept and measured, the only honest defence against code that memorises its judge.
4. **Contract changes need human approval.** The human's job is approving contracts and judges and making decisions.
5. **Every lane comes with its budget.** Exceeding the memory or time budget turns the gate red.
6. **Every lane follows `AGENTS.md`** (Appendix A).

`LOCKED` (0.6.3): Hokka carries no agent-coordination machinery of its own. Orchestration belongs to the agent tools, source control to git, issues to GitHub, project memory to AvenoxBeyin. Releases are verified locally with `make test`.

**Costs.** The Chrome oracle counts Chrome's bugs as correct; where the specification and Chrome disagree, WPT wins. Judges are code too and need maintenance.

---

## 5. Memory model: the indexed DOM

This section is the reason to believe in Goose.

| Property | Classic engine | Hokka |
|---|---|---|
| Where a node lives | Somewhere in the heap | A slot in an array |
| Link size | 8-byte pointer | 4-byte index (`u32`) |
| Allocations | One per node | One per document array |
| CPU cache | The next node is far away | The next node is next door |
| When the page closes | Nodes are freed one by one | The arrays go in one move |

`DESIGN_INFERENCE`: this fits Goose's rule of at most one growable value per data stack [11]: a document's nodes form one growable array.

```text
Node (target: 32 bytes)
┌──────────┬──────────┬──────────┬──────────┬──────────┬──────────┐
│ parent   │ first    │ next     │ tag      │ style    │ text/    │
│ u32      │ child u32│ sibl u32 │ u16      │ u32      │ attr u32 │
└──────────┴──────────┴──────────┴──────────┴──────────┴──────────┘
  Strings live in an interned pool; styles in a shared table.
```

- **Compact representation.** Minimise persistent record widths, not machine words. Keep 32-bit tree indices and text offsets and the 64-bit generational handle at the JS boundary. Narrower fields only when the whole value domain fits, sentinels included. Measure generated record sizes, live versus retained bytes and peak private memory before narrowing anything; smaller theoretical records are not proof of lower RSS.
- **Long-lived pages.** A Discord tab adds and removes nodes for hours. Removed slots go on a free list; when the hole ratio crosses a threshold while the tab is idle, the array is compacted and indices updated (§9.2).

### HANDLE — generational handles

`PROVISIONAL` (0.1.2): JS refers to a DOM node by a 64-bit **generational handle** (`slot_id: u32`, `generation: u32`), resolved through a stable slot table to the dense array index. Compaction changes one 4-byte entry in the table; JS objects are never touched. A reused slot increments its generation, so a stale handle fails instead of reaching the wrong node. `BENCH_EVIDENCE`: round 2 of the language benchmark implemented exactly this indirection with compaction in Goose and Rust; both agreed on all 42,443 stale-handle returns and 6,091 compacted nodes (§11.2).

**Detaching and destroying are separate.** On the web, `removeChild` only detaches: the page may keep, read and re-insert the node [44]. `unlink` removes a subtree from the tree and keeps identity; `destroy` ends a node's life only when no wrapper, live collection, pending mutation record or listener holds it. A generation catches access to the wrong object; it does not protect an object that has the right to live.

### 5.1. V8 wrapper lifetime and two-way reachability (0.5.0)

`ARCH_DECISION`: a wrapper carries slot, generation and the document/realm authority context; using V8's compressed pointer as a native pointer is forbidden; every access checks document, generation, type and authority.

- **Identity.** Within a realm, a live DOM object keeps its JS identity. The wrapper cache is weak and never grants life by itself.
- **What stays alive.** Detached nodes held by JS, listeners, live collections, observer records and pending tasks.
- **Cycles.** Native listener → JS callback → wrapper → native node needs cross-heap tracing (`CppHeap`/`TracedReference` are candidates). Unbounded strong `Persistent` roots are forbidden until a production design is proven.
- **Finalizers** only queue a cleanup record; the cleanup runs later on the document thread and re-checks the generation.
- **External allocations** are registered with Hokka. Reporting them to V8 may steer its GC; native lifetime is never handed to V8.

**Acceptance:** detach/reinsert, adopt/import, wrapper identity, listener cycles, MutationObserver, detached subtrees, navigation, GC + compaction and stale-callback tests.

### 5.2. Per-document storage, released in one move (0.9.0)

`ARCH_DECISION`: a document's DOM, text, styles, layout records, Scene IR and Semantic IR live in that document's storage and are released together when the document goes away. In Goose terms (§9.2):

- **Fixed documents** (the page and the privileged chrome document) each own a whole `Engine` root struct. Navigation resets the page `Engine` and calls `trim_memory()`; nothing of the old document survives in the arrays.
- **Variable documents** (iframes, `DOMParser`) are records in shared arrays, separated by `doc_id` (#206). Closing one puts its slots on the free list; compaction + trim return the pages.
- **Per-frame scratch.** Temporary layout and raster data live in bounded scratch arrays that are reset at the end of every frame, never in the document's persistent arrays.

`REPO_EVIDENCE` of why this matters: before #263, every restyle appended derived CSS text to `text_buf`, stranding about 30.8 KB per restyle on `fixtures/wikipedia_portal.html` until navigation. The fix reclaims derived text before a restyle; one case still strands a pass and is logged in `docs/DEBT.md`.

**Gate (W3, E30):** after 50 navigations across the site set, Hokka-native memory (V8 excluded and reported separately) is within 5 MB of its starting value.

---

## 6. Tab and session lifecycle

`LOCKED`: I1, I2, I3, I5, I9. A tab's state governs its JS heap, network work, native DOM and GPU resources together. Invisible does not mean safe to destroy.

```mermaid
stateDiagram-v2
    [*] --> Active
    Active --> Frozen: invisible / eligible
    Active --> KeepAlive: allowed background work
    KeepAlive --> Active: visible
    KeepAlive --> Frozen: permission ended
    Frozen --> Active: return
    Frozen --> OnDisk: budget / safe release
    OnDisk --> Active: re-navigate
    OnDisk --> Discarded: snapshot deleted
    Discarded --> Active: navigate again
```

| State | JS | Native state | GPU / network |
|---|---|---|---|
| Active | Isolate and context running | DOM, needed style/layout; Semantic IR if it has a consumer | Visible surfaces; network allowed |
| Keep alive | Limited scheduling, valid permission | DOM and JS heap | Audio/video/RTC exception; needless pixels go |
| Frozen | Heap kept; no page tasks | DOM and observable state kept; derived semantic text released (Experiment 006) | Reconstructible resources go |
| On disk | No isolate; live JS doesn't continue | Bounded, versioned inert snapshot | None |
| Discarded | None | URL, title, permitted history | None |

**Agent sessions** have a simpler life: Active while the agent works, then disposed. An operator may keep a session alive between tasks; it then follows the Frozen rules. Agent sessions are never written to disk.

- **Freezing isn't zero CPU.** V8 background JIT and GC are separate from the page's event loop; thread CPU time is measured.
- **Discarding has consequences** for audio, RTC, downloads, forms, payments and uploads. Loss never happens silently.
- **Out of scope (unchanged):** live JS heap hibernation and V8 heap serialization. `EXPERIMENT_REPORT` [R12]: the public API of V8 136 / `rusty_v8` 136 offers no live-isolate checkpoint; startup snapshots and value serialization do not cover live state (§11.4).

### 6.1. Isolates, realms and sessions

`ARCH_DECISION`: one independent isolate per live top-level document, tab or agent session. Required site and process boundaries come from §7.
- An isolate is a V8 heap; a context is a realm. Neither maps one-to-one to a tab, origin or process. Tab ownership, document epoch and realm ID are explicit.
- `EXPERIMENT_REPORT` [R2]: ten isolates took 86.59 MiB; after disposing eight, 40.06 MiB; after disposing all, 20.97 MiB. Per-isolate floor, reclamation and latency are measured together; a `dispose` call is not counted as memory returned until the OS footprint confirms it.
- Different security domains are never merged into one isolate to save memory. A live heap cannot be moved to another isolate.

**Dispose protocol.** (1) stop accepting tasks, invalidate the epoch, cancel IO; (2) write permitted session state or explicitly choose Discarded; (3) stop V8 and let host calls unwind, with a watchdog and process termination for a native call that never returns; (4) release handles, the module registry and backing stores, then the context and isolate; (5) release DOM, style, scene, semantic records and resources after their fences; (6) re-measure the OS footprint. For agent sessions in separate processes (§7), ending the process is step 6's strongest form.

### 6.2. On disk: an inert snapshot, then a fresh navigation

A live JS heap is never turned into a disk session. The default is an inert, bounded, versioned snapshot plus a normal re-navigation: DOM identity, origin and security state are all new; history rules govern POST, logins and forms; passwords, payments and tokens never enter the snapshot; data on disk is tied to origin and profile and securely deletable; and the user can see that the restored view is not current. Real BFCache is a separate optimisation.

### 6.3. One ledger, one governor (HOKKA_LEDGER, MEMORY_GOVERNOR)

`ARCH_DECISION`: Hokka has one memory ledger and one governor for everything it can recompute.

**The contracts.**
- **Desktop:** 1,024 MiB of CPU + GPU memory for the full product, not a V8 flag.
- **Agent session:** a per-session budget set by the operator. The 0.9.0 target for a Wikipedia-class page is ≤ 25 MB (Linux USS/PSS, §12.1d).

**The ledger.** Allocations its owners can account for are combined with OS observation, and the same physical page is never counted twice:

`B = P_private + P_shared_unique + G_not_in_P + external_unobserved_estimate`

| Area | Tracked |
|---|---|
| JS | Heap used/total, JIT code, external allocations, backing stores, WASM memory, workers |
| Core | DOM, styles, layout, Scene IR, Semantic IR, parser buffers, scratch, mods |
| Pixels | The one framebuffer, decoded images, glyph cache, retained regions, media buffers |
| Network | Response streams, TLS, socket buffers, caches |
| GPU helper | The helper process's private memory and commit, as a separate process line |
| Shell | Hokka UI, broker, per-process base costs, the borrowed engine |

**Metrics are not interchangeable.** Private working set, commit, RSS, PSS/USS, `phys_footprint`, virtual reservations and GPU allocations are separate columns. A virtual reservation is not RAM.

**The governor.** Every reconstructible holding (decoded images, glyph cache, retained damage regions, Semantic IR text, media buffers, GPU textures in the helper) registers with the governor with its byte size and its cost to recompute. Over budget, the governor evicts the cheapest-to-recompute bytes first. Memory pressure is treated as the normal state, not an emergency. A tab or session that cannot fit is frozen or refused; security boundaries are never lowered to make it fit (§7).

| Level | Initial threshold | Action |
|---|---|---|
| Normal | < 70% | Normal scheduling; release invisible resources with no consumer |
| Elevated | 70–85% | No new speculation; evict reconstructible holdings; limit background admission; V8 Moderate if needed |
| Critical | ≥ 85% | V8 Critical; freeze or discard an eligible tab; refuse large new allocations |
| Limit | 100% | Safety reserve only; cut the owner growing out of control; report the overrun and its cause |

The percentages are starting points for experiments. Hysteresis and cooldowns prevent GC storms; an active tab's GC is bound by the latency and energy budget.

**A correction the ledger needs first.** `REPO_EVIDENCE` [R15]: when the accounted total exceeds the measured working set, the current Windows ledger (`host/devtools_core.c`, `collect_memory_ledger()`) silently subtracts the difference from the network-cache, GPU-surface and font lines. Several lines are estimates (fonts as a fixed size per face) or simulated. The ledger must report uncertainty openly instead of reconciling it away (W3). **Gate (E31, W3):** with the budget set to 25% of normal, the whole site set renders correctly, more slowly, and memory never exceeds the budget.

### 6.4. Evidence of live V8 control

| Native V8, 1,200 frames [R3] | Final footprint (MiB) | Peak (MiB) | Heap used / total (MiB) | Energy (mJ) |
|---|---:|---:|---:|---:|
| Default | 50.26 | 50.26 | 16.17 / 39.84 | 650.4 |
| Moderate, every 200 frames | 19.56 | 34.08 | 5.52 / 9.59 | 918.9 |
| Critical, every 200 frames | 18.73 | 35.06 | 5.57 / 7.59 | 899.9 |
| Static optimize-for-size | 22.92 | 25.01 | 12.30 / 18.33 | 1,659.3 |

Critical pressure cut final footprint by 62.7% and peak by 30.2%, at about 38% more energy than default. Real pressure notifications are event-triggered; forcing them every 200 frames is not a product policy. The near-heap-limit callback with a 32 MiB target fired around 29 MiB and terminated in 15.77 ms [R2]; one experiment does not prove every OOM path is caught.

What the user or operator sees: total, reserve and uncertainty; an explainable cost per tab or session; why something was frozen or discarded; and time to return. An estimated share of a shared cost is never shown as exact.

---

## 7. Process model: the cost, guarantee and limit of isolation

`ARCH_DECISION`: the public-internet security boundary is the OS sandbox plus appropriate site isolation (#19). The V8 Sandbox mitigates in-process memory corruption; it is not a confidentiality boundary between sites [52].

```mermaid
flowchart TB
    UI["Broker · Hokka UI · authority registry"]
    N["Network and profile broker"]
    A["Sandboxed content process · site A"]
    B["Sandboxed content process · site B"]
    S["Agent session process · one per session"]
    G["GPU helper process · on demand, killable"]
    UI -->|validated IPC| A
    UI -->|validated IPC| B
    UI -->|validated IPC| S
    UI --> N
    A -->|origin-checked requests| N
    S -->|origin-checked, signed requests| N
    A -->|command ring| G
    G -->|pixel ring| A
```

- **The broker** decides profile, permissions, credentials, network and user gestures, and binds identity to the connection and navigation epoch, never to a process's own claim.
- **Content processes** run hostile input with access denied by default: no free file system, no child processes, no general FFI, no raw network.
- **The GPU helper** (0.9.0) runs the GPU driver and nothing else. It loads no Goose core and no V8. `REPO_EVIDENCE` [R15], why it is a separate process: on Windows, an in-process GPU stack left +207.50 MiB of private working set behind after the device and instance were released (AMD iGPU; +70.72 MiB on the RTX 3050), because the driver stays loaded until the process ends. In a helper process, ending the helper returned the browser to +0.29 MiB of its baseline. This is Y3 applied: a separate GPU process chosen by measurement, for our own reason.
- **Agent sessions** run one per process. `LITERATURE`: a hosted-browser provider recommends one browser per sandbox so that a renderer exploit cannot reach neighbouring sessions [68]. Hokka's small per-process cost is what makes that affordable (§10i).
- **Pools** reuse idle sandboxed processes only within a suitable security group, after the old document, isolate, origin state and IPC tokens are destroyed and revoked. If the reset cannot be proven, the process is recreated. Unrelated live sites are never forced into one process to save memory.

### 7.1. Threat model and release gate

| Risk | Defence / evidence |
|---|---|
| JS/JIT exploit or native parser bug | OS sandbox, patch SLA, V8 Sandbox build audit, fuzzing |
| Cross-site / Spectre-class reads | Site process separation, timer/SAB policy, COOP/COEP, IPC authority validation |
| Forged handle / stale-document callback | Generation + epoch, bounds and origin checks |
| OOM, infinite loop, microtask storm | Governor, watchdog, supervisor, termination and recovery |
| GPU driver or shader attack | GPU helper process, length- and type-checked command ring, shared-memory ownership |
| Agent with excess authority | Session authority equals the user's or operator's grant; read and act are separate permissions (§10d) |
| Page text steering an agent | Page content is marked as untrusted data in every snapshot; it never becomes a Hokka instruction (§10d) |
| Agent impersonation | Hokka never presents agent traffic as a person or another browser; optional request signing (§10i) |

- The security gate must pass before production is exposed to the public internet, except for restricted test pages.
- Isolation wins over the budget. If the 1 GiB contract conflicts with isolation, scope or tab count is reduced; the gate is not removed.

---

## 8. Mod system

`LOCKED` I7: Hokka has mods, not extensions. A mod is part of the browser, not a guest in another process.

| Layer | Language | Example | Cost |
|---|---|---|---|
| Style mod | CSS | Dark theme, site appearance | Near zero |
| Page mod | JS | Userscript | Runs in the page's engine |
| Core mod | Goose | Ad blocking, key bindings, UI | Compiled in; direct calls |

- The core is pre-compiled with clang; TinyCC cannot run programs that start threads [28].
- **Execution paths** (`PROVISIONAL`): path A, trusted local mods compiled into the core; path B, untrusted mods as Goose → C → WASM in a separate V8 isolate or process with explicit capability imports. B1 versus a fuel-metered runtime is decided by E17.
- **Hooks** stay few and explicit: `on_request`, `on_page_ready`, `on_key`, `on_tab_state`, `ui_panel`. Each has a time and memory budget; native code is never assumed stoppable by a timeout alone.
- `REJECTED`: WebExtensions compatibility.
- `BENCH_EVIDENCE`: Goose compile time grows linearly with code size; only the export count is quadratic, so mods that add hooks without exports avoid the compiler bug (§11.2).

---

## 9. The JavaScript engine: V8 and a Hokka-native host

`ARCH_DECISION`: V8 is the production JS and WebAssembly engine on every supported target. The JS engine is not embedded in Goose: both sit at the ends of a thin trampoline, and Goose is entered only through exports while its stack is empty (Y8). The product contains no Node.js, Bun, Deno, Chromium, WebKit or JS compiler of our own.

### 9.1. One engine, three separate ownerships

V8 provides JS syntax and execution, modules, Promises, typed arrays, the JIT and WASM. It does not provide HTML parsing, the DOM, Web APIs, `fetch`, timers, event dispatch, navigation, CSP, storage or origin management. Those are Hokka's work. Running the same language as Chrome does not mean using Chrome's architecture.

```mermaid
flowchart LR
    T["Trampoline · blind driver"] -->|"hokka_step, exports"| G["Goose core · all decisions"]
    G -->|"returns intents"| T
    T -->|"public embedder API"| V["V8 · JS / JIT / WASM"]
    V --> R["Bindings · getters, setters, listeners"]
    R -->|"export · Goose stack empty"| G
```

### 9.2. One-way flow and the export contract (0.5.1)

`ARCH_DECISION` (Y8). Evidence: the V0 smoke test on two platforms (§11.1) and round 2 of the language benchmark (§11.2).

#### Why

`LITERATURE`, Goose specification §7.11: if a C function called by Goose calls one of the program's `export fn`s before it returns, that is a runtime error, because the export would run on top of the data stacks of Goose code that is still running [57]; Goose's test suite checks this [59], and its documentation advises C to return to Goose rather than call back [58]. On the web the DOM calls JS synchronously (`el.click()` → dispatch → listener → DOM getter), as do `focus()`, synchronous `<script>`, `document.write`, TreeWalker filters and custom-element reactions. So control must flow from outside in.

#### The rule

> **Goose never calls V8, or any C function that could run JS or call back. Control always flows from outside in; Goose only returns data or intents.**

- **Leaf `extern fn`s are free:** functions certain never to call back (HarfBuzz, font tables, hashing, pure computation).
- **Everything that touches the outside world goes through the trampoline:** V8, the OS, network, audio, the GPU helper, the agent protocol.
- **The rule is about Goose's stack, not about who owns the loop.** Nested OS loops (resize, menus, modals) call `hokka_step` while no Goose is on the stack; that is safe. The danger is an OS or GPU call made from Goose that triggers a synchronous callback, which is why such calls live in the trampoline.

#### TRAMPOLINE

```c
/* Conceptual. It makes no decisions: it carries out the intent Goose returns. */
for (;;) {
    hokka_action a = hokka_step(&ev);               /* every decision is in Goose */
    switch (a.kind) {
    case ACT_RUN_SCRIPT:  run_js(&a);         break; /* exports are free from inside JS */
    case ACT_MICROTASKS:  v8_checkpoint(&a);  break;
    case ACT_DISPATCH:    run_dispatch(&a);   break; /* the state machine below */
    case ACT_GPU_COMMAND: gpu_ring_push(&a);  break; /* GPU helper, asynchronous (§10b) */
    case ACT_WAIT_OS:     os_wait(&ev);       break;
    case ACT_EXIT:        return;
    }
}
```

The trampoline knows nothing about lifecycle, budgets, task priority or layout. The same entry point drives the core deterministically with no window and no GPU, which is what the judges and agent mode use.

#### DISPATCH_SM — event dispatch as a state machine in Goose

```c
int64_t depth = hokka_dispatch_depth();
int64_t id = hokka_dispatch_begin(target, type);      /* the path is built before any listener */
uint64_t l;
while ((l = hokka_dispatch_next(id)) != 0) {
    int r = call_js_listener(l, id);                  /* nested dispatch is free inside */
    if (r == JS_THROW) { report_exception(); continue; }
    if (r == JS_TERMINATED) { hokka_dispatch_abort_to(depth); return r; }
}
hokka_dispatch_end(id);                               /* default action runs in Goose */
```

The path is frozen at begin (capture → target → bubble [44]); a listener removed mid-dispatch is skipped and one added is not called; an exception moves on to the next listener; every trampoline exit path calls `abort_to(depth)`. The same pattern covers TreeWalker/NodeIterator filters, `focus()`/`blur()` and the custom-element reaction queue. `BENCH_EVIDENCE`: implemented in Goose and in Rust with identical trace hashes over 31,505 listener calls (§11.2).

| Hazardous API | Solution |
|---|---|
| Synchronous `<script>`, `document.write` | The parser is a pausable state machine that returns `YIELD_RUN_SCRIPT`; the driver runs the script and resumes |
| `innerHTML` + custom elements | Upgrades go into a reaction queue in Goose, processed before the API returns to JS |
| Forced layout (`offsetWidth`) | One-way: the export computes dirty layout and returns |
| `MutationObserver`, `ResizeObserver` | Goose collects records; the driver delivers them at a microtask or rendering opportunity |
| Exceptions | Goose returns status codes; bindings convert them to `TypeError` or `DOMException` |
| GC finalizers | Never enter Goose; a cleanup record is queued (§5.1) |

#### EXPORT_CONTRACT

`LITERATURE` [57], [58]: exports are top-level, non-generic functions with fixed-size C parameters and at most one return value; a `const u8[:]` return is borrowed and must be copied immediately; all exports run on the thread that called `goose_init`; persistent state lives in global `root struct`s; a root struct cannot be an array element, so fixed documents each own an `Engine` and variable documents are `doc_id` records in shared arrays (§5.2, #206); and the generated C links statically through `--header`.

#### EXPORT_BUDGET

`BENCH_EVIDENCE` + `PROVISIONAL`: compile time is quadratic in the number of `export fn`s (5,000 exports: 6.26 s; none: 0.30 s), because `CodeGen::EmitExports()` asks `CodeGen::Unique()` for the same base names and `Unique()` rescans from suffix 2 each time [61]. Until upstream fixes it, the export surface stays narrow and family-shaped (`hokka_node_get(handle, prop_id)` rather than one export per Web IDL attribute), and the budget is re-measured whenever the compiler pin moves.

#### Memory: compaction and trim

`V0_EVIDENCE`: `trim_memory()` returns the freed pages of global root-struct fields to the OS (133 → 5 MiB on macOS with V8 alive), but only pages at the end of an array. Holes in the middle need compaction first: move live records down, update the handle table, shorten the array, then trim. The strongest release is the process itself; this is why agent sessions and the GPU helper are processes (§7). `BENCH_EVIDENCE`: a Goose array grew to 265 MiB and fell to 1 MiB after release + trim, where macOS libmalloc kept C and Rust memory dirty (§11.2).

### 9.2b. The V8 side, behind the trampoline

Goose never calls the JS interface; the trampoline and bindings do. The conceptual `qj_*` interface of 0.5.0 is formalised as `host/hokka_js_abi.h`, implemented for V8 in `host/hokka_js_v8.c` and the Rust `host/v8-host` crate. Its rules: fixed-width types, opaque handles that are registry keys plus generations (never native addresses), an explicit status model (`OK`, `EXCEPTION`, `TERMINATED`, `LIMIT`, `STALE`, `UNSUPPORTED`, `INTERNAL`), borrowed input slices, matched release functions, one owner thread per isolate, and termination as the only call allowed from a watchdog thread. No raw V8 pointer, Rust reference, C++ exception or panic crosses the ABI.

### 9.2c. JS_ABI (0.7.0; revised 0.9.0)

`ARCH_DECISION`: DOM bindings talk to JavaScript only through `hokka_js_abi.h`. Two configurations exist:

| Configuration | Runtime | Use |
|---|---|---|
| Default | V8 (`libhokka_v8.a`) | Every supported target, desktop and agent |
| `--no-js` | None | Semantic dumps, tests, and pages run without scripts on request |

QuickJS-ng remains a candidate only if a future target cannot run V8 and the candidate passes §4.3's gates; with Windows 95 out of scope (§13), no such target is planned. `REPO_EVIDENCE`: shared primitives (`__hk_*` bodies, CORS/origin checks, module specifier resolution) live in `host/js_prims.c` (#147).

### 9.3. The event loop: one owner, many task sources

V8's background tasks and microtask queue work with Hokka's HTML event loop. Goose decides inside `hokka_step` which task runs, when there is a rendering opportunity, and queue policy (Y8). Microtask checkpoints, observers, custom-element reactions, rAF, timer clamping and task-source ordering follow the HTML standard [54], with WPT as the judge. Full queues apply backpressure, never random drops; a watchdog catches runaway microtasks; Hokka never busy-waits.

### 9.4. Module loader and network

V8 compiles modules [51] but does not provide the browser's module map. Hokka resolves specifiers, import maps, CSP, CORS, MIME and credentials; fetches through the broker; builds the module graph per realm (cycles, top-level await, dynamic import, error caching, cancellation); completes evaluation on the owner thread; and keys any code cache by engine build, flags, source hash and origin policy, treating a stale entry as a safe miss.

### 9.5. Lazy Web APIs, correct web semantics

Nothing starts until it is needed, and laziness never changes observable behaviour: `typeof fetch`, descriptors, prototypes, identity and exceptions match the standard. An unimplemented API never returns fake success. Partial APIs do not count as real-site success.

### 9.6. Dependencies and distribution

`ARCH_DECISION`: V8 comes from prebuilt `rusty_v8` archives through a Rust `staticlib` [53]; `rusty_v8` is a third-party bindings project, not Google's official SDK.

**Pointer compression (0.9.0).** `REPO_EVIDENCE` [R15]: `host/v8-host/Cargo.toml` pins `v8 = "=136.0.0"` with default features, and `scripts/install-v8.ps1` downloads the non-`_ptrcomp` archive, so the shipping engine runs with full 64-bit tagged pointers. `LITERATURE`: pointer compression is one of the mechanisms behind V8's small heaps [55]. **Decision:** enable it on 64-bit targets (the crate's `v8_enable_pointer_compression` feature and the matching prebuilt archive), and measure the JS heap on the site set before and after (E33). It must be verified together with the V8 Sandbox configuration, never assumed from the version name.

| Platform | Distribution | Closing condition |
|---|---|---|
| Windows x64 | Prebuilt archive, thin `Win32` port | MSVC/CRT, import libraries, sandbox, signing |
| macOS arm64 | Prebuilt archive, thin `Cocoa` port, JIT entitlement | Signed working artifact |
| Linux x64 / arm64 | Prebuilt archive, desktop and headless ports | glibc/musl target per release, sandbox, library dependencies |

A lock manifest records crate, V8 commit, flags, target, checksum, licences and build features. A target without an artifact is reported as a packaging blocker. With a known critical vulnerability, an old release is never shipped.

**Exit criterion for Rust (0.5.1).** Rust is accepted for the binding layer only. If `rusty_v8` falls behind on a target or creates a Rust-specific maintenance burden, Hokka switches to a small C++ shim against the V8 headers. Because the bindings make no decisions (Y8), the switch does not affect Goose.

### 9.7. Acceptance criterion

K4 completes the slice with the real Hokka DOM: eval, DOM get/set, ES modules, Promise checkpoints, fetch cancellation, GC identity, pressure, termination and WASM. Test262, WPT host behaviour, ABI fuzzing, memory measurements and real-site fixtures are separate judges. Failure is never hidden.

---

## 10. The web platform: an honest scope

Saying "Discord and YouTube work" means implementing a large part of the web platform, and saying "agents can use it" means the same platform plus a stable, honest view of it.

| Feature | Needed by | Source in Hokka | Status |
|---|---|---|---|
| Modern JS, WASM | All | V8 + Hokka host (§9) | Integrating |
| ES modules, event loop, microtasks | SPAs | V8 + Hokka scheduler and loader | WPT-driven |
| Fetch, CORS, CSP, storage, workers | SPAs | Hokka broker and Web APIs | Piecewise |
| CSS grid, flexbox, custom properties | All | Hokka core | Partial; WPT ratchet |
| WebSocket, HTTP/3 | Discord, YouTube | Broker; gslib or platform | Open |
| Media Source Extensions | YouTube | Hokka demux + platform decode; video frames as GPU-helper or CPU resources | Not started; memory policy below |
| WebRTC | Discord voice | libdatachannel + platform media (§10a) | `PROVISIONAL` |
| Canvas 2D | Charts, editors | Scene primitives on the CPU raster | `PROVISIONAL` |
| WebGL, page WebGPU | Maps, 3D, new apps | GPU helper consumers (§10b) | Off for pages until the helper passes the security gate (§7) |
| Agent semantic protocol | Agents | Semantic IR view (§10d) | `ARCH_DECISION` |
| DRM (Widevine) | Paid video | Requires a licence | `REJECTED`; borrowed engine on user request (§10c) |

**Scope: the evergreen web.** Priority is set by real-site and real-task usage, not WPT weight: flexbox, grid, modern selectors, custom properties, sticky positioning, transforms, transitions, observers, Shadow DOM and ES modules first; complex floats, table edge cases and writing-mode combinations later; quirks mode only as far as WPT requires; framesets and plugins never.

**Web security and data.** Requests, cross-origin frames, credentials, storage partitions, cache keys, history, redirects, CSP and secure contexts are Hokka's decisions. Response streams run under a byte budget and are cancelled by AbortSignal, navigation, disposal and deadlines. On the public internet, TLS and certificate validation come from the platform (SChannel, Security/Network.framework, an audited library on Linux); gslib's own TLS stays on the experiment path. JS, mods and agents all go through the same permission records; none can pick its own origin.

### Media memory policy (0.9.0)

`ARCH_DECISION` for when the media pipeline arrives (`REPO_EVIDENCE` [R15]: Hokka has no MSE or media elements today, so its media cost is currently zero).

- **Small buffers.** `LITERATURE`: Chrome lets a SourceBuffer hold up to 150 MB of video and 12 MB of audio on desktop, and its Chromecast builds limit this to 30 MB and 2 MB [72]. Hokka starts from the smaller limits: 30 MB video, 2 MB audio, with eviction that preserves the playback position.
- **Resolution follows the element.** Media capability answers report configurations larger than the element's physical pixel size as neither smooth nor power-efficient, so players choose a stream that fits. The two rules go together: `LITERATURE`, Firefox's 100 MiB limit made some 8K YouTube videos fill the buffer and force a player reload [73].
- **Frames are resources, not caches.** A decoded frame pool has a fixed size and is emptied when the tab freezes (I1).
- **Gate (E32):** ten minutes of YouTube playback with no stall or reload and media bytes within the quota.

---

## 10a. WebAssembly and WebRTC

`ARCH_DECISION`: both stay in scope, taken from solved infrastructure. V8 provides WASM; libdatachannel provides the WebRTC protocol stack; Hokka writes the browser APIs and owns their resource lifetimes.

| Piece | Decision | Why |
|---|---|---|
| Cryptography, DTLS, ICE/TURN | Import | Security-critical, solved |
| Codecs, echo cancellation | Take from the OS | Hardware-accelerated; allocations still count toward the budget |
| Web-page WASM | Take from V8 | One engine, JS↔WASM integration, its test and fuzz infrastructure |
| Host-mod WASM | Separate runtime only if E17 proves a need | Deterministic fuel or authority |
| DOM, layout, lifecycle, rendering, semantics | Write it ourselves | Hokka's thesis lives here |
| JS API bridges | Write it ourselves | Nobody else can |

- **WASM.** Hokka owns `compileStreaming` semantics, worker/SAB isolation policy, external-memory accounting and admission for large `memory.grow` requests. A virtual guard reservation is not physical memory, and V8's heap target does not bound WASM linear memory. WASM requires the JIT in V8 (§3.5).
- **WebRTC.** libdatachannel is a light C++17 library with C bindings, interoperable with Firefox, Chromium and Safari, under MPL 2.0 [21–25]. Its callbacks reach Goose through a C shim and a lock-free queue that Goose pulls from, the same pattern as the trampoline (Y8). The real-time audio thread never locks or allocates.
- `REJECTED`: Google's libwebrtc (enormous, tied to Chromium) and writing WebRTC from scratch (a security-critical stack).
- **Lazy loading** (`LOCKED`, I1): libdatachannel loads on first use; a session that never uses WebRTC never starts it. The promise is "never loaded if unused", not "fully unloaded after use".

---

## 10b. Graphics: compute, don't keep

`LOCKED`, the application of I9: the authoritative scene persists; pixels are disposable. `ARCH_DECISION` (0.9.0, CPU_RENDERER): **the page is drawn by the CPU from the Scene IR, recomputing only what changed, into one output surface.** The GPU is a peripheral for consumers that need it, in a separate process (GPU_HOST). The 0.2.0 GPU-first direction and the 0.7.0 tier waterfall are retired (§4.2).

### Why the direction changed

Three measured results, not a preference, moved rendering to the CPU:

1. **Cost of starting the GPU.** `REPO_EVIDENCE` [R15]: on Windows, the same blank page took 13.8 MiB of private working set with the CPU presenter and 235–236 MiB with the default GPU stack (wgpu over Vulkan on the AMD iGPU). wgpu's default allocator hint (`MemoryHints::Performance`) opens blocks of at least 128 MiB for device memory and 64 MiB for host memory [64]; on an empty wgpu device, switching to `MemoryHints::MemoryUsage` lowered private working set from 219.2 to 32.3 MiB. Inside a real helper process with DX12 only and `MemoryUsage`, the GPU still took 159.7 MiB (AMD) and 62.5 MiB (RTX 3050) (§11.6).
2. **Real pages did not benefit from the GPU path.** `EXPERIMENT_REPORT` [R11]: on realistic text-and-image pages, 0.0% of operations were algebraically reducible and 100% of frames fell back to the CPU path, because text and images (71–97% of items) were not GPU-rasterized.
3. **The CPU path got fast where it matters.** `EXPERIMENT_REPORT` [R14]: formally justified damage propagation removed 96.9–97.0% of repainted pixels on 60-second scroll traces and cut live rendering critical-path latency by 36.5–96.3% on 10 of 11 low- and moderate-damage workloads, within 56.3 KiB of fixed metadata and zero per-frame heap allocations.

Using the GPU is not a difference by itself, and neither is avoiding it. Modern engines already optimise compositing; Hokka claims an integration under a memory contract, not an invention. No first-in-the-world claim is made.

### The pipeline

```mermaid
flowchart TD
    D["DOM + style"] --> L["Layout · text geometry (§10h)"]
    L --> IR["Scene IR · authoritative"]
    D -.-> SEM["Semantic IR · on demand"]
    IR --> DMG["Damage analysis · host/damage.c<br/>16-rect region · scroll reuse · fallback reason"]
    DMG --> R["CPU raster of damaged rects<br/>scene_painter.c · portable leaves"]
    R --> FB["One framebuffer"]
    GPU["GPU helper · WebGL / WebGPU / video"] -->|"pixel ring · shared memory"| BL["Integer source-over blend"]
    BL --> FB
    FB --> P["MD present · GDI / Cocoa / Wayland · or screenshot bytes"]
```

| Component | Status at the baseline |
|---|---|
| Layout → Scene IR | `core/layout.goose`; `eng.scene` is a contiguous AoS array of `SceneItem` records |
| Damage | `host/damage.{h,c}`: conservative damage set in fixed memory (< 64 KiB, zero heap allocations), order-preserving token diff, integer scroll reuse, explicit fallback; shipped in 0.7.0 |
| Painter | `host/scene_painter.{h,c}`: viewport culling, clip handling, leaf rasterizer callbacks shared by every port |
| Windows presenter | CPU/GDI presenter is the default on the GpuHost branch (`b7400ba`); `--backend gpu`, `gl` and `auto` remain for measurement |
| GPU helper | `windows/gpu_host.{h,cpp}`, `gpu_canvas_ring`, `gpu_cmd_ring` on `perf/gpu-host-on-demand` (§11.6) |
| AR-SCC / SCC | `host/ar_scc.{h,c}`, `host/scc_compiler.{h,c}`; opt-in research paths, not the default |
| Glyph rasterization | Native per platform today; portable leaves are the 0.9.0 target (§10h) |

### Scene IR

`PROVISIONAL`: migrate the single AoS representation to compact component arrays only where measurement justifies it, never AoS plus a mirrored SoA. 0.8.0 adds a baseline origin and a face reference to glyph-run records (§10h).

```text
Scene (target)
  kind[]       : u8     rect · glyph run · image · path · gradient · effect · group
  bounds[]     : f32x4  conservative ink bounds, from real face metrics for text
  transform[]  : u32    shared transform table
  clip[]       : u32    shared clip/mask chain
  layer[]      : u32    paint order, stacking context, isolation, blend
  payload[]    : u32    typed payload reference (glyph run → face table + baseline)
  dom_slot[]   : u32    DOM identity for damage, hit testing and the Semantic IR join
  dom_gen[]    : u32    generation, validated with the document epoch
```

No second persistent display list exists (Y5). Scratch plans have a declared capacity, owner and release event.

### The pixel contract

`ARCH_DECISION` (reference semantics [R10]): a pixel is a pure function of the scene expression at a sample position and its environment. For normalized SDR in a declared compositing space, an operator is L = (c, τ) with premultiplied color c and transmittance τ = 1 − α, and front-over-back composition is

$$
A\circ B=(c_A+\tau_Ac_B,\ \tau_A\tau_B),
$$

an associative, non-commutative monoid with identity (0, 1) and opaque left absorption. An isolated opacity group scales as G_a(c, τ) = (ac, 1 − a(1 − τ)). Output encoding, clamping and rounding are separate, explicit operations; a real-number identity does not guarantee identical bytes.

**One integer formula, everywhere (0.9.0).** Because the owner chose identical pixels on every platform (§10h), the bytes are defined by integer code in the MI core, not by a backend's floating-point unit. The first such rule exists for GPU-consumer pixels: for premultiplied 8-bit source s over destination d,

`out_c = min(255, s_c + ⌊(d_c · (255 − s_a) + 127) / 255⌋)` for each channel including alpha,

with s_a = 0 leaving d unchanged and s_a = 255 copying s. `REPO_EVIDENCE` [R15]: it is implemented in `windows/gpu_canvas_ring.cpp` and matched the GPU's own source-over output with zero differing pixels at 800 × 600 and 1920 × 1080 on both GPUs. It is MI logic and moves to the core in W1 (§4.3).

### Damage: the Algebra of Damage in production

`EXPERIMENT_REPORT` [R14], Experiment 008, now the production path:
- **Soundness first.** 29 Lean 4.19.0 declarations kernel-verified, and zero byte mismatches over 14,126 differential transitions (randomized, adversarial under ASan/UBSan, and live WPT reftest steps).
- **Bounded.** 56.3 KiB of fixed metadata; a 16-rectangle region beat a single bounding box and a coarse bitset; zero heap allocations per frame; one reused viewport surface.
- **Where it loses.** Partial redraw becomes slower than a full repaint above a damaged fraction of about 0.40–0.64, so plans fall back to a full repaint at 0.40. Global reflows (+9.4%) and full-screen animations (+4.1%) cost a little. On two large text documents, per-scroll text hashing exceeded the 100 µs analysis target until the core exposes a monotonic scene revision counter.
- **Energy.** 60 seconds of continuous scrolling used 67.3–79.6% less process energy on Apple Silicon. Windows and Linux validation of these numbers is BLOCKED until run natively.

### AR-SCC and SCC: kept as research

The rendering compiler of 0.7.0 remains valid mathematics and a research line, not the page renderer. SCC evaluates eligible compositing without intermediate surfaces; AR-SCC first reduces the expression with the rules below, each tied to a Lean theorem and preconditions [R10]:

| Rule | Transformation | Status |
|---|---|---|
| ARSC-R1 spatial pruning | Drop a sample whose support is absent | Conditional theorem; geometry predicate not proved end to end |
| ARSC-R2 identity elimination | I∘X = X, G₀ = I, G₁ = X | Exact model |
| ARSC-R3 exact occlusion | τ_A = 0 ⇒ A∘B = A | Theorem; coverage must be established |
| ARSC-R4 group reduction | G_a(G_b(X)) = G_ab(X); disjoint flatten | Theorem; overlap counterexample recorded |
| ARSC-R5 constant folding | Fold compatible constant transfers | Theorem; geometry and coverage must agree |
| ARSC-R6 adaptive execution | Choose a legal method under budgets | Empirical, not a theorem |
| ARSC-R7 certified skip | Skip when the quantized interval is constant | Theorem; numerical certification open |
| ARSC-R8 partial evaluation | One varying opacity ⇒ K + aV | Theorem; dense coefficients cost 125 MiB at 2560 × 1600 |
| ARSC-R9 ordered incremental tree | Reassociate without reordering | Theorem; spatial scaling open |
| ARSC-R10 numerical soundness | Relate exact semantics to finite precision | Open |

`EXPERIMENT_REPORT` [R11]: stateless AR-SCC compiles in 6.7–34.0 µs and speeds up eligible compositing scenes 1.8–6.3× against unreduced GPU execution, but realistic pages offer no reducible operations (above). AR-SCC is enabled only by explicit opt-in, and never gains correctness credit from comparing two executions of the same reduced plan. **Formal verification** stays a build-time dependency (Lean 4.19.0 + Mathlib, audited declarations without `sorryAx` or custom axioms); no prover ships in the browser.

### Draw on demand

`PROVISIONAL`: no raster when nothing relevant changed. Scroll reuses moved pixels by an integer offset and rasterizes only the new strip; color, text, image and resource changes damage only their dependents; a window or device-pixel-ratio change revalidates geometry; and an idle page submits nothing.

### IMAGE_DIET — images, the largest active cost (0.9.0)

`REPO_EVIDENCE` [R15]: on the Wikipedia and Wikimedia Commons fixtures, images were Hokka's largest active cost on the CPU path (+25.3 and +24.6 MiB over the blank page). `windows/image_win.cpp` keeps up to 64 MiB of decoded RGBA8, with no off-screen eviction and no retained compressed bytes, and the screenshot path decodes at full size. Decisions:

- **Decode at display size.** JPEG decoders can scale during the inverse DCT by 1/2, 1/4 or 1/8; a photo shown at one eighth of its width costs one sixty-fourth of the memory.
- **Keep JPEG as YUV 4:2:0** (1.5 bytes per pixel instead of 4). The YUV → RGB conversion is integer code with one rounding rule, identical in every path that touches pixels.
- **Evict off-screen pixels, keep compressed bytes.** A decoded image is a reconstructible holding registered with the governor (§6.3); it is re-decoded when it becomes visible again.
- **Pixel identity is preserved by having one decode path.** Scaled decoding changes reference pixels; references are regenerated deliberately, with the diff reviewed, never silently.
- **Gate (E29):** decoded-image bytes before and after on the image-heavy fixture, with tier-pixel and screenshot-determinism judges green.

### GPU_HOST — the GPU as an on-demand peripheral (0.9.0)

`ARCH_DECISION`, with `REPO_EVIDENCE` [R15] from the Windows implementation on `perf/gpu-host-on-demand`:

- **Consumers.** WebGL/WebGPU contexts and hardware video decode open the GPU; nothing else does. The former automatic upgrades (a bare `<canvas>` or `opacity` switching the page to the GPU) were removed. A test consumer (`--gpu-test-consumer`) exercises the lifecycle until real consumers exist.
- **One owner, reference-counted.** `GpuHost` opens the instance, adapter and device when the consumer count goes from 0 to 1, and closes everything 30 seconds after it returns to 0. Adapter choice follows the page's power preference; battery saver forces low power.
- **A separate, killable process.** `hokka.exe --gpu-process` loads no Goose core and no V8. The browser process loads no GPU driver: across all measured sites its graphics modules were only `DWrite.dll`, `d2d1.dll`, `d3d11.dll` and `dxgi.dll`, the same as with the GPU disabled.
- **One driver, one backend.** The helper requests only DX12 on Windows. With every backend enabled, the Vulkan loader had loaded every vendor's driver in the machine, including NVIDIA's in a session that used only the AMD iGPU. wgpu-native is pinned from trunk `418b61e8` with only `dx12` and `wgsl`, which also removed its static `opengl32.dll` import.
- **Pixels travel through shared memory, never a shared GPU handle.** Opening a shared texture would require a hardware device, and therefore a driver, in the browser process, bringing back the in-process cost that cannot be returned. The helper reads its canvas back into a double-buffered, seqlocked shared-memory ring; the browser blends dirty rectangles with the integer rule above. Readback plus composite cost 0.6–1.2 ms + about 1.0 ms at 800 × 600 and 2.2–4.4 ms + 4.2–4.6 ms at 1920 × 1080.
- **Commands travel asynchronously.** A lock-free single-producer, single-consumer command ring lets a page's GPU calls return immediately (enqueue ≈ 200 ns) while the device opens in parallel with page loading. An idle helper with no device costs 0.64 MiB private working set.
- **Memory returns.** After the helper ends, the browser is within +0.22–0.29 MiB of its baseline.

| Gate | Target | Result on Windows [R15] |
|---|---|---|
| GPU-free pages | Memory equals the CPU baseline; no GPU modules | PASS: interleaved A/B on YouTube and Discord within 1.2 MiB private working set; zero GPU modules on all runs |
| Active helper | ≤ +40 MiB private working set; commit ≤ 100 MiB | **FAIL**: 159.7 / 171.9 MiB (AMD), 62.5 / 165.1 MiB (RTX) |
| After close | ≤ +5 MiB | PASS: +0.22 to +0.29 MiB |
| First canvas frame | ≤ 100 ms after page load | PASS when the device opens during a 500 ms load; 355–374 ms if a page asks with zero overlap |
| Composite pixels | Byte-identical | PASS: zero differing pixels inside and outside the canvas |

**The open problem: the active helper's size.** A memory map of the helper shows three to four slabs of about 30 MB of private commit (124 MiB on AMD, 89 MiB on the RTX 3050). `DESIGN_INFERENCE`, unmeasured: wgpu's DX12 backend sizes its shader-visible CBV/SRV/UAV descriptor heap by the device limit `max_non_sampler_bindings`, whose default is 1,000,000 descriptors [75]; at tens of bytes per descriptor that is tens of MiB, the same order as one slab. wgpu-native exposes the limit as `WGPUNativeLimits.maxNonSamplerBindings` [74].

DX12 is also not settled as the cheapest backend. Under the default hint it was worse than Vulkan (329.2 against 223.9 MiB on AMD), and an empty Vulkan device with `MemoryUsage` measured 32.3 MiB (§11.6). Vulkan was dropped because its loader loaded every vendor's driver; the loader can instead be restricted to the selected driver with `VK_LOADER_DRIVERS_SELECT`, a filter its documentation describes for debugging [80], which the browser can set for the helper process alone.

**Next experiment (E25):** attribute every slab; then compare DX12 with a small descriptor limit against Vulkan restricted to one driver, both with `MemoryUsage`, before changing anything else.

**VRAM (PROVISIONAL).** On a discrete GPU, a consumer's textures live in VRAM and leave system RAM; the CPU copy is released after upload and the compressed source is kept for re-decode after device loss. On an integrated GPU there is no separate VRAM, so moving data "to the GPU" saves nothing and is not claimed. Reports always list RAM and VRAM in separate columns.

### WebGL, page WebGPU and security

WebGL and page WebGPU become GPU-helper consumers. Until the helper process passes the security gate (§7.1), they stay off for pages: `getContext('webgl')` and `navigator.gpu` return the standard "not supported" result, and the user may open the tab in the borrowed engine (§10c). There is no automatic redirection (Y2).

### GPU memory counts toward the budget

`LOCKED`, an extension of I3: the helper's private memory and commit, and any VRAM attributable to Hokka, count toward the ledger as their own lines. When a tab freezes, its GPU consumers are released and the helper may end.

---

## 10c. Escape hatch: the borrowed engine

`PROVISIONAL` (0.2.0, unchanged in substance). The default engine is Hokka for every tab and every agent session. The site report card warns when a site has not passed in Hokka yet; it never picks an engine. The system WebView (WKWebView, WebView2, WebKitGTK) opens only when the user explicitly asks for a tab. It lives in the shell, is never tied to the core, follows the same lifecycle and budget rules, and is marked in the UI. Agent sessions never use the borrowed engine. Memory comparisons are made only with tabs running the Hokka engine, and the **Hokka engine share** (active tab time in the Hokka engine divided by total active tab time) is reported every release, because a crutch that is easy to use may never be removed.

---

## 10d. Semantic IR: what the page means, and the agent's view of it

`PROVISIONAL` (0.4.0); the agent protocol is an `ARCH_DECISION` of 0.9.0.

### Why a second IR

The Scene IR answers "what should be drawn?". The screen reader, the keyboard, find-in-page, reader mode, copy-paste, SEO tools and agents all ask a different question: "what does this page mean?". The two need different data, invalidation and lifetimes; putting both in one IR bloats both. Neither IR stores the other's data. They join through the DOM's generational identity (`dom_slot`): a box comes from the Scene IR, a role or name from the Semantic IR.

### Layout

Contiguous arrays, not an object tree (I6). Meaningless `div`s and `span`s are folded away; records exist for landmarks, headings, links, buttons, form controls, images, lists, tables, paragraph-level text blocks, ARIA-meaningful elements and live regions.

```text
Semantic IR (conceptual)
  role[]        : u8    landmark · heading(1–6) · link · button · textbox · img · list · table · paragraph · live · …
  flags[]       : u8    focusable · hidden · expanded · checked · disabled · lang/dir change
  dom_slot[]    : u32   source DOM identity (generational handle)
  parent[] first_child[] next[] : u32
  name[]        : u32   → name table: zero-copy range into DOM text, or a computed name
  target[]      : u32   → link table: resolved URL, rel, hreflang

Document record: title · lang · dir · description · canonical · robots · viewport · hreflang · og/twitter · JSON-LD ranges
```

### When it is computed

The document record is filled during parsing. Everything else exists only while a consumer is attached (I1): a screen reader, an agent, find-in-page, the SEO inspector or a semantic dump. Accessible names are computed lazily with the full AccName algorithm [47]. A DOM mutation dirties the affected subtree; recomputation happens on the next query [48].

| Change | Scene IR | Semantic IR |
|---|---|---|
| Colour, background, shadow | Record updates | Untouched |
| Scroll, transform | Transform updates | Untouched; viewport facts in the next snapshot change |
| `aria-label`, `alt`, `role` | Untouched | Name or role recomputed |
| Text changed | Glyph run and affected layout | Name range length |
| `display: none` | Records removed | `hidden`; subtree leaves queries |
| `<title>`, `<meta>`, canonical | Untouched | Document record |

### SEMANTIC_PROTOCOL — the agent snapshot (0.9.0)

`ARCH_DECISION`: an agent sees the page as an **accessibility tree plus four facts only a browser engine can add**. The accessibility tree is chosen because sites already maintain it for screen readers, so an accessible site is an agent-friendly site, and because agent browser tools already present pages this way; Hokka does not invent a parallel vocabulary.

The four additions, all read from data Hokka already has:
1. **Visibility.** Whether a node is inside the viewport, and whether another box covers it (from the Scene IR).
2. **Boxes.** The node's box in CSS pixels, so an agent can relate a reference to a screenshot when it asks for one.
3. **Stable references.** A reference (`e17`) is derived from the generational handle and stays the same while the node lives, across mutations and scrolling. A removed node's reference is never reused within the session.
4. **Diffs.** After the first snapshot, Hokka sends only what changed, tagged with a generation counter. This is where most of the agent's token and memory savings come from.

```text
page "Istanbul - Wikipedia" url=https://en.wikipedia.org/wiki/Istanbul gen=17 viewport=0,0,1280,720
e3 searchbox "Search Wikipedia" focused box=212,8,320,32
e5 heading[1] "Istanbul" box=24,96,280,40
e6 paragraph "Istanbul is the largest city in Turkey…" [+2.1k] box=24,152,760,180
e7 link "Byzantium" box=301,176,74,18
---
gen=18  +e9 dialog "Cookie consent" box=0,560,1280,160 covers=e6,e7   ~e3 value="Galata"
```

- **Two encodings, one data set:** this compact text for language models, and JSON with the same fields for programs.
- **About ten verbs:** `navigate`, `click`, `type`, `select`, `scroll`, `wait` (for a condition, never a fixed sleep), `expand` (fetch truncated text), `screenshot` (region or viewport), `back`, `observe` (snapshot or diff). Each verb acts through the same activation path a person uses. If the target changed generation in between, the result is "stale reference", never a click on something else.
- **Text is truncated, never invented.** Long text shows its length; `expand` returns the rest.
- **Untrusted content is marked.** Every page-originated string is data. Hokka never merges page text into protocol instructions, and the agent host presents page text as untrusted to the model.
- **Determinism (E27).** The same page, fonts and viewport produce the same snapshot bytes on every port. This is a judge, like pixels.
- **Versioned.** The schema starts at v0; a field never changes meaning within a version.

### Lifetime, privacy and authority

- Password field values never enter the name table. Every origin's frame has its own Semantic IR; an agent cannot read another origin's frame without the user's or operator's grant.
- Agent authority is granted to a tab or session by the user or operator, not by the page. Read and act are separate permissions.
- No agent identity is written into the page's DOM; whatever the agent reveals about itself happens at the network layer, honestly (§10i).
- For sleeping desktop tabs, a compressed copy of the document record and semantic arrays may be written with the inert snapshot, so tabs can be searched without waking JS; nothing is written in a private session.

---

## 10e. SEO: Hokka and search engines

`PROVISIONAL` (0.4.0). `LITERATURE`: Google Search renders pages with an evergreen Chromium [45], and field Core Web Vitals come only from Chrome users [46]. Hokka therefore cannot change a site's ranking and does not try. Its SEO role reads the Semantic IR and costs nothing when unused:

1. **SEO inspector** (a mod): title and description, canonical and robots consistency, heading hierarchy, link graph, `alt` coverage, structured data, and the content that appears only after JavaScript runs, read from the Semantic IR at parse time and now. No ranking score.
2. **Lab Web Vitals** from Hokka's own timestamps, labelled as lab values.
3. **Semantic dump** (`hokka --semantic URL`): parse, style, run JavaScript if requested, lay out, and emit the Semantic IR, link set and document record, with no raster and no GPU. Agent mode (§10i) is its interactive successor.

---

## 10f. Hokka UI and the thin platform port (0.7.0)

`ARCH_DECISION`: zero external GUI frameworks. A port acquires a window and surface and forwards input; tabs, the command palette, the memory inspector and settings are HTML/CSS/JS rendered by Hokka on the Scene IR.

#### HOKKA_UI — one UI path

`ARCH_DECISION` (owner decision, 10 December 2026): Hokka UI is the only path for new browser chrome. Native per-OS chrome receives fixes only and is deleted surface by surface as each replacement passes E23.

#### L10N — one catalog, every port (#238)

User-visible text is a semantic ID resolved by the portable C99 core `core/hokka_l10n.{h,c}` from UTF-8 tables generated from `i18n/catalogs/{en-US,tr-TR,de-DE}.json`. Lookup by ID is O(1) and allocation-free; messages support `{name}` parameters and plurals; switching language is instant and never reloads the page. Goose reaches the tables only through leaf `extern fn`s [M:Y8]. `make hardcoded-strings-check` keeps literals out of migrated files.

#### SHELL_CONTRACT — what a port owns

Declared in `host/hokka_platform.h`. A port owns only: window, surface and device-pixel ratio (or none, for headless); input translated to `HokkaEvent` (HID usages, committed text, IME composition, pointer, wheel, focus; AltGr is its own modifier); and OS services requested by intent (clipboard, cursor, IME caret, window regions, file dialogs, accessibility notifications from the Semantic IR). Everything else, including layout, painting, text geometry, focus order and text editing, is Hokka's. A port's painter draws glyphs at the origin it is given and never derives positions itself (§10h).

**Acceptance:** every port emits the byte-identical canonical input trace for the same scripted action (`judges/input_trace/script.golden`) and the byte-identical canonical paint trace for the same Scene IR (PAINT_TRACE), and the privileged chrome document is unreachable from web origins (#19).

---

## 10g. Character encoding: reuse a conformant decoder

`ARCH_DECISION` — the first application of DEPENDENCY_CONTRACT. The hand-written `core/encoding.goose` is a partial decoder (limited labels; no Shift_JIS, EUC-JP, ISO-2022-JP, GBK, GB18030, Big5 or EUC-KR; ISO-8859-9 mapped apart from Windows-1254). The preferred candidate is the encoding module of Lexbor (C), pinned and reviewed, with encoding_rs as an independent test oracle only. Hokka owns HTML sniffing, confidence, restart policy and input lifetimes per WHATWG HTML and Encoding. The adapter is a non-reentrant C leaf (Y8) with caller-controlled buffers, persistent decoder state across chunks and observable OOM.

#### ENCODING_GATE

Upstream WHATWG/WPT tests pass without altered expectations across every label, single-byte table, multibyte and stateful encoding, BOM/HTTP/meta conflict, malformed and truncated input and streaming split point; Turkish, Japanese, Chinese, Korean, Cyrillic, Arabic, Hebrew, emoji and combining marks are covered; malformed UTF-8 `E2 82 41` produces one U+FFFD then `A`; ISO-8859-9 byte `80` produces the euro sign; and the cost is reported (no document-sized copy on the validated UTF-8 path, no mandatory threads, about 64 KiB transient scratch per stream as a proposed budget).

---

## 10h. Text: one geometry (0.8.0; owner decisions applied in 0.9.0)

`ARCH_DECISION` — TEXT_GEOMETRY. A browser that promises the same behaviour everywhere cannot have a baseline per platform.

### The problem, measured from the tree

| Party | Where the baseline goes today |
|---|---|
| `core/layout.goose`, `font_ascent()` | `0.75·em + (line-height − em) / 2`, for every font |
| Linux/BSD painter | `y + 0.90·em` through Cairo's toy text API with a fixed `"Sans"` face; `font-family` ignored |
| macOS painter | `y + 0.92·em` through CoreText |
| Windows painter | The font's own ascent through `DrawTextLayout`; decorations native since #261 |

No painter follows `line-height`. Linux measures with HarfBuzz and FreeType but paints another face, so line breaks are computed for glyphs that are not drawn. These are inspection findings; table-dependent numbers are confirmed by E24.

### One owner per stage

```text
font-family list ─▶ font discovery ─▶ shaping ──────▶ rasterization
                    (MD port)          (MI: HarfBuzz)   (MI: portable rasterizer)
                         │                  │
                    table bytes        glyph IDs + advances
                         ▼                  ▼
                 font table reader ─▶ layout: baseline, ink bounds ─▶ Scene IR
                    (MI, portable C)    (Goose)
                                                  ▼
                              scene_painter.c: decoration rects, pixel snapping
```

**Owner decisions (December 2026), which settle 0.8.0's open questions:**
- **Identical pixels over native appearance.** Hokka chose byte-identical text pixels on every platform over the native macOS/CoreText look. Shaping and rasterization therefore move into MI leaves; ports only find fonts and supply table bytes.
- **HarfBuzz everywhere, in a minimal build.** HarfBuzz shapes on every platform, compiled in its tiny configuration with only the features the web needs; native shapers are no longer used for page text.
- **Metrics from the OS/2 table.** Ascent, descent and line gap come from `OS/2`. The exact field rule (typo or win metrics) lives in one file in the reader and is fixed by E24's golden values.
- **`system-ui` for Hokka's own documents.** The welcome page and chrome declare `font-family: system-ui` explicitly instead of inheriting an initial face that differs between platforms.

Identical pixels require identical inputs: the same font bytes. `system-ui` resolves to different installed faces on different systems, so chrome text differs by font while still following one geometry. Determinism fixtures (E24, E28) use bundled fonts (Ahem and a subset of a real font).

### Font metrics

Each port supplies raw table bytes (`IDWriteFontFace::TryGetFontTable`, `CTFontCopyTable`, `FT_Load_Sfnt_Table`). One portable, non-reentrant C leaf parses `head`, `hhea`, `OS/2` and `post` into ascent, descent, line gap, x-height, cap height, and underline and strikeout offsets and thicknesses, in logical pixels at the requested size. Metrics are cached per face, bounded, and charged to I3.

### Baseline (CSS 2.1 §10.8.1)

Content height is ascent + descent; half-leading is `(line-height − (A + D)) / 2` and may be negative; the baseline sits half-leading + A below the line-box top; `line-height: normal` is `A + D + line_gap`; `vertical-align: middle` uses the face's x-height. Layout stores the baseline in the Scene IR and no later stage recomputes it.

### Decorations

Computed once in `host/scene_painter.c` from face metrics and the stored baseline: underline at `baseline + underline_offset`, overline at `baseline − ascent`, line-through at `baseline − strikeout_offset`. Position snaps to a device pixel; thickness is `max(1 device px, round(thickness · dpr)) / dpr`. Underline and overline are painted before the glyphs, line-through after, through the existing rectangle primitive. Native decorations (#261) are an interim fix that TEXT_GEOMETRY removes.

### PAINT_TRACE — the painter contract

`draw_text(context, face, x, baseline_y, glyphs, color)`: no width or height hints, no decoration flags. A recording backend writes a canonical trace of glyph origins and decoration rectangles; every port must produce the byte-identical trace for the same Scene IR. Font discovery on Linux and the BSDs goes through fontconfig, never hard-coded distribution paths.

---

## 10i. Agent mode (0.9.0)

`ARCH_DECISION` — AGENT_MODE. The same engine, run for an agent instead of a person.

### Why now

- **Memory is the bill.** `LITERATURE`: DRAM contract prices were expected to rise about 55–60% in one quarter of 2026 [65], and AI-server DRAM roughly doubled in cost in that quarter [66].
- **Agents multiply the per-session cost.** `UNVERIFIED` vendor claims: one hosted-browser provider states that each headless Chrome instance takes more than 500 MB [67]. A lighter headless engine already exists: Obscura, written in Rust, is reported to use six to seven times less memory than headless Chrome [69]. The field is not empty.
- **What Hokka adds that headless-only engines lack:** a full renderer, so an agent can see exactly what a person would; byte-identical screenshots on every machine, so agent runs and evaluations are reproducible; and the Semantic IR, so an agent reads a compact, structured page instead of a screenshot or a DOM dump.

### What agent mode is

- **No paint.** Parse, style, lay out, run JavaScript, maintain the Semantic IR. No window, framebuffer, GPU or texture. A screenshot request rasterizes once into a temporary buffer through the same CPU path and frees it.
- **One small process per session** (§7), with its own V8 isolate and its own budget (§6.3).
- **Interfaces:** the native semantic protocol (§10d); a subset of the Chrome DevTools Protocol, so existing Playwright and Puppeteer stacks can attach; and an MCP server, so agent frameworks can use Hokka directly. All three are views of the same session; none keeps its own copy of the page.
- **Linux first.** Agent infrastructure runs on Linux servers. The Linux headless port is the first new MD port and the real test of the MI/MD boundary (§4.3).

### BOT_IDENTITY — honest by default

`ARCH_DECISION`: Hokka never presents agent traffic as a person or as another browser.
- **Desktop mode** sends an ordinary browser User-Agent with the compatibility tokens every new browser uses, plus a Hokka token.
- **Agent mode** adds an explicit agent token.
- **Signing.** `LITERATURE`: the IETF Web Bot Auth working-group draft, by authors from Cloudflare and Google, identifies automated traffic with HTTP Message Signatures and defines a `Signature-Agent` header for key discovery and a JWKS-based key directory [70]; it expects each bot's requests to be signed with a private key owned by its provider. Hokka supplies the signing engine; the **agent operator** configures the key and the `Signature-Agent` URL. Hokka holds no operator's key by default.
- Gaining access by hiding identity is an arms race Hokka does not enter. An identified agent can be allowed or rate-limited by a site instead of blocked. The draft is work in progress and tracked as such.

### Compatibility order: WebArena first

`LITERATURE`: WebArena is a self-hostable, reproducible environment of four real web-application categories (e-commerce, a Reddit-like forum, GitLab and a content-management system) plus a map and an offline Wikipedia, with 812 long-horizon tasks graded programmatically [71]. It has no bot protection and runs real software (Magento, GitLab), so compatibility work there carries over to the live web, and it is also the fixed task set the density benchmark needs.

Order: Wikipedia (static) → the forum (server-rendered) → shopping (heavier JavaScript) → GitLab (the heaviest) → the map. The live web follows: documentation sites, GitHub and news first; heavy applications such as Gmail and Discord last.

### DENSITY_BENCH — the claim to prove

On one server, with one task set (WebArena) and one agent model:

| Measured per engine | Headless Chrome | Obscura | Hokka |
|---|---|---|---|
| Task success rate | ✓ | ✓ | ✓ |
| Memory per session (USS/PSS, private) | ✓ | ✓ | ✓ |
| Maximum concurrent sessions within a fixed RAM limit | ✓ | ✓ | ✓ |
| Tokens per task (snapshot + diffs vs. the engine's usual view) | ✓ | ✓ | ✓ |

The headline is two numbers together: **the same task success rate, and a fraction of the memory per session**. The 0.9.0 target is at least ten times Chrome's concurrent sessions (E26). Until it is measured, it is a target.

### Risks

- **Web compatibility is the long road.** YouTube's and Discord's JavaScript does not fully run in Hokka yet; agents and people share that bottleneck.
- **A new engine has a new fingerprint.** Some sites may block it. The answer is honest identity, not disguise.
- **Scope.** The owner kept Hokka's research identity on rendering. Agent mode is not a new research area: it is a product layer over the Semantic IR, the renderer and the budget that already exist.

---

## 11. Experiments

Every experiment answers a question, and its result is written back into this document (I8). Every run records its build, fixture hashes, environment, repetitions, distribution, raw data and failed runs. Reported numbers are not new-build performance unless stated.

**So far, carried forward** (details in `docs/monograph-0.7.0.md` §11):
- **E1** measured Chrome on ten public addresses at 2,117.54 MiB default and 1,204.41 MiB policy-tuned total RSS; four variables changed together, so the difference is not attributed to one setting [43].
- **E2 v2** cut DOM memory by 24.5% with lazy slots and zero-copy text ranges, and added trim.
- **Style** runs at about 10 µs per element on Wikipedia, probably slow; the Chrome comparison is E5.
- **Tree construction** passed 1,688 of 1,973 WPT tree-construction cases at the time of measurement [43]; WPT pass counts have since been rebased (`CHANGELOG.md`).
- **Goose threads** run as separate program instances with copied globals [50]; parallelism comes from dividing work, not sharing the DOM.

### 11.1. V0 smoke test: one-way flow (0.5.1)

`V0_EVIDENCE` [R4, R5]: on Linux with a C mock of V8 and on an Apple M3 Pro with real `rusty_v8` (`v8 136.0.0`), the Y8 trampoline ran nested dispatch, a real `TerminateExecution`, and a deliberately forbidden re-entry path that Goose stopped. A JS → Goose export call cost about 14 ns. `trim_memory()` on global root-struct fields took the macOS footprint from 133 MiB to 5 MiB with V8 alive. V0 proves the boundary, not the browser.

### 11.2. LANG_GATE — the language gate: Goose vs Rust vs C (0.5.2)

`BENCH_EVIDENCE` [R6, R7], Apple M3 Pro, shared sources and checksums.

| Question | Result |
|---|---|
| Speed, five browser-shaped workloads | Goose at 0.98–1.26× C; ahead of Rust on three, level on two |
| Memory return | Goose 265 → 1 MiB after release + trim; C and Rust under macOS libmalloc stayed at 337 MiB (a platform-allocator behaviour; glibc + `malloc_trim` returned 289 → 1 MiB in the C reference) |
| Build scaling | Linear in code size for both; Goose compile time quadratic only in `export fn` count (5,000 exports: 6.26 s vs 0.30 s with none), from `CodeGen::Unique()` [61] |
| Agent writing, round 2 | A re-entrant Y8 dispatch core with generational handles and compaction compiled first time in both languages; Goose 324 lines and 696 ms, Rust 433 lines and 1,089 ms; identical trace hashes over 31,505 listener calls and 50,000 dispatches |

The question "should the core move to Rust?" is closed. The gate is re-run when the compiler pin moves and before M3 and M5. Its limits: programs of 300–450 lines by one agent; fleet-scale productivity is an open question (§14).

### 11.3. Rendering experiments 001–008

| Experiment | Question | Verdict |
|---|---|---|
| 001 [R8] | What does Hokka's renderer actually do? | Most "rendering compiler" claims were unimplemented roadmap; only viewport and clip culling existed |
| 002 [R9] | Can compositing be compiled (SCC)? | Standalone Metal execution and opacity-group representation work |
| 003 [R10] | Can the expression be reduced first (AR-SCC)? | Lean-checked reference algebra (23 audited declarations); 1.95–2.30× lower GPU time on selected RGBA32Float fixtures; fusion loses to optimized multipass at 1280 × 800 RGBA8; dense coefficients cost 125 MiB |
| 004 [R11] | Does AR-SCC survive live scrolling and real pages? | Partially: stateless compilation is cheap (6.7–34.0 µs) and wins on eligible compositing scenes, band caching loses, and **realistic pages offer 0.0% reducible operations with 100% CPU fallback**. Memory 25–35% below Safari's peak, confounded by Hokka's single-process preview (#19); scroll frame rate below other browsers on the GPU path |
| 008 [R14] | Can damage be proven sound and cheap? | **Yes, with bounds:** 29 Lean declarations, zero mismatches in 14,126 transitions, 96.9–97.0% fewer repainted pixels, 36.5–96.3% lower latency on 10 of 11 workloads, 56.3 KiB metadata, fall back above 40% damage. Shipped in 0.7.0 |

Together, 004 and 008 are why 0.9.0 renders on the CPU with damage and keeps AR-SCC as research (§10b).

### 11.4. Experiment 006: state representations (`state-006`)

`EXPERIMENT_REPORT` [R12]: a large tracked page's Goose logical core is at most 0.54 MB; the process is about 9.9 MiB without JS and about 92.4 MiB with a JS-heavy workload on the same DOM, so the JS heap dominates. A minimal PARKED state (release the derived semantic tree on freeze, rebuild on demand) saved 34,600 logical bytes with zero RSS growth over 100 cycles: correct, and small. **Negative result:** V8 136's public API offers no live-isolate checkpoint or suspension; low-memory GC reclaims only unreachable objects. Live JS heap hibernation is therefore out of scope (§6).

### 11.5. Experiment 007: minimal toolchain

`EXPERIMENT_REPORT` [R13]: cproc cannot compile Hokka's generated core on macOS or Linux. GCC can compile the Goose core on macOS with byte-identical page renders, but cannot build the full app (CoreText and CoreGraphics headers need Clang); Apple Clang compiles about twice as fast at `-O2`. No toolchain change follows.

### 11.6. The Windows memory campaign (19 December 2026)

`REPO_EVIDENCE` [R15]. Machine: Windows 11 Pro 10.0.26200, AMD Ryzen 5 5600H, AMD Radeon integrated GPU and NVIDIA RTX 3050 Laptop GPU. Release builds; private working set (PWS) and private commit from `PROCESS_MEMORY_COUNTERS_EX2`; 3-run medians unless noted. Raw files: `bench/results/` on `perf/gpu-host-on-demand`.

**1. What the default backend cost** (first measurement, working set as first reported, before the campaign's protocol was fixed):

| Backend | Working set |
|---|---:|
| wgpu over Vulkan (default at the time) | 279 MB (258 MB private) |
| Same, `--no-js` | 276 MB (V8 ≈ 2.5 MB of it) |
| wgpu over DX12 | 399 MB |
| NVIDIA discrete GPU | 231 MB (428 MB private) |
| OpenGL | 143 MB |
| CPU / GDI | 39 MB |

This led to the CPU presenter becoming the Windows default (`b7400ba`).

**2. Where it went** (protocol measurements): Hokka CPU 13.3 / 30.7 MiB, GPU 234.4 / 260.7 MiB, OpenGL 97.7 / 131.2 MiB (PWS / commit). An empty wgpu device: `Performance` 219.2 / 230.7 MiB, `MemoryUsage` 32.3 / 47.2 MiB, manual 4–16 MiB blocks 28.4 / 43.3 MiB. Switching instance flags from default to empty changed nothing (no validation layer in release). The pinned wgpu-native release (`v29.0.1.1`) had no `memoryHints` field; it was added upstream later (PR #619).

**3. The site set, CPU presenter** (1280 × 720; PWS / commit MiB; Chrome 159 live JS heap after GC via CDP `Runtime.getHeapUsage`):

| Site | Hokka | Chrome JS heap | Chrome DOM nodes / images |
|---|---:|---:|---|
| Blank (local file) | 14.61 / 37.61 | 0.40 | 3 / 0 |
| Wikipedia, *Operating system* | 39.94 / 71.04 | 4.96 | 6,080 / 25 |
| YouTube watch page | 33.44 / 74.17 | 49.99 | 5,369 / 65 |
| Discord login | 22.09 / 44.65 | 52.98 | 1,131 / 3 |
| Wikimedia Commons | 39.18 / 68.04 | 6.11 | 3,330 / 20 |

Findings recorded with it: V8 pointer compression is off (§9.6); the Windows ledger reconciles over-accounting silently (§6.3); decoded images have no eviction (§10b); there is no media pipeline yet; the CPU path has one 3.52 MiB viewport bitmap and no tile cache; and `about:blank` is normalised into a search in `windows/main.cpp`, so the blank fixture was a local file.

**4. GPU helper** (1024 × 768; PWS / commit MiB):

| Configuration | Before | GPU active | After close |
|---|---:|---:|---:|
| In-process, AMD, low power | 13.78 / 46.96 | 236.18 / 280.83 | 221.23 / 265.36 (+207.50) |
| In-process, RTX, high performance | 13.77 / 47.11 | 110.11 / 415.08 | 84.49 / 354.09 (+70.72) |
| Helper process, AMD | 13.80 / 47.07 | 237.69 / 283.98 | 14.10 / 47.45 (+0.29) |
| Helper process, RTX | 13.90 / 47.16 | 111.29 / 418.99 | 14.13 / 47.44 (+0.27) |

| Helper memory, active (PWS / commit MiB) | AMD | RTX 3050 |
|---|---:|---:|
| Vulkan, all backends, `Performance` | 223.86 / 236.90 | 97.48 / 371.82 |
| DX12 only, `Performance` | 329.20 / 339.59 | 114.80 / 337.14 |
| DX12 only, `MemoryUsage` (wgpu-native `418b61e8`) | 159.68 / 171.93 | 62.47 / 165.13 |

DX12 alone was worse than Vulkan under the default hint; together with `MemoryUsage` it was the best measured configuration, but still above the 40 MiB gate. The remaining commit sits in three to four slabs of about 30 MB (§10b, E25).

| Further gates | Result |
|---|---|
| Interleaved A/B, YouTube 12 s (PWS / commit) | `b7400ba` 39.93 / 61.32, GpuHost 38.76 / 64.00 |
| Interleaved A/B, Discord 10 s | `b7400ba` 24.51 / 54.58, GpuHost 24.53 / 45.01 |
| Composite readback + blend, 800 × 600 | AMD 0.635 + 0.964 ms; RTX 1.207 + 0.974 ms; 0 differing pixels |
| Composite readback + blend, 1920 × 1080 | AMD 2.228 + 4.155 ms; RTX 4.386 + 4.556 ms; 0 differing pixels |
| Idle helper without a device | 0.64 / 0.92 MiB |
| First frame, device opened during a 500 ms page load | 0.00 ms after load on both GPUs |
| First frame, zero overlap | AMD 355.15 ms (cold 370.13); RTX 373.60 ms (cold 386.95) |
| Device open latency, process mode: Vulkan (all backends) → DX12 only | AMD 234.98 → 407.08 ms; RTX 536.37 → 459.08 ms |

**Limits.** One machine; YouTube and Discord change between runs; Hokka does not yet run those applications' full JavaScript, so their Hokka numbers understate a complete implementation. Linux and macOS were not measured in this campaign.

### Experiment registry

`OPEN` means no result has been written into this document yet; definitions of E1–E23 are in `docs/monograph-0.7.0.md` §11.

| Tag | Question | 0.9.0 status |
|---|---|---|
| E1 | Chromium memory baseline under equal conditions | Done once; re-run with variables separated |
| E2 | Indexed DOM under long-lived load | v2 done; compaction at scale open |
| E3 | V8 with a real bundle and the real DOM; Full or Maglev | OPEN |
| E4 | Freeze and inert-snapshot restore | OPEN |
| E5 | Style speed and memory against Chrome | OPEN |
| E6 | First paint | OPEN |
| E7 | Rendering compiler | Research (§11.3) |
| E8 | Cost of the borrowed engine | OPEN |
| E9 | Vectors (Windfoil [33]) | OPEN |
| E10 | Zero-copy video | OPEN; now a GPU-helper consumer |
| E11 | Cost of the Semantic IR on real pages | OPEN |
| E12 | Semantic dump against headless Chrome | OPEN; extended by E26 |
| E13 | Lab Web Vitals | OPEN |
| E14 | Real memory pressure and hysteresis | OPEN |
| E15 | Lifecycle, GC and the bridge | OPEN |
| E16 | Security gate and process cost | OPEN; blocks public release (#19) |
| E17 | Host-mod execution | OPEN |
| E18 | Cross-platform release and maintenance | Partial |
| E19 | Web host semantics and the real-site judge | OPEN |
| E20 | Startup probe and tier fallback | Retired with the tiers (record: `docs/research/backend-tiers/E20.md`) |
| E21 | Tier 3 cost | Superseded by §11.6 (record: `docs/research/backend-tiers/E21.md`) |
| E22 | QuickJS-ng parity | Dormant (§9.2c) |
| E23 | Hokka UI against native chrome, per surface | OPEN |
| E24 | Text geometry parity *(0.8.0)* | Proposed |
| E25 | GPU helper memory: attribute every slab; descriptor-limit experiment *(0.9.0)* | Open, first in W2 |
| E26 | Agent density on WebArena against headless Chrome and Obscura *(0.9.0)* | Proposed (W6) |
| E27 | Semantic snapshot determinism across ports *(0.9.0)* | Proposed (W4) |
| E28 | Screenshot byte determinism, Windows and Linux *(0.9.0)* | Proposed (W4) |
| E29 | Image diet: decoded bytes before and after *(0.9.0)* | Proposed (W3) |
| E30 | Per-document release over 50 navigations *(0.9.0)* | Proposed (W3) |
| E31 | Governor under a 25% budget *(0.9.0)* | Proposed (W3) |
| E32 | Media quota on YouTube *(0.9.0)* | Proposed (after media) |
| E33 | V8 pointer compression: JS heap before and after *(0.9.0)* | Proposed (W3) |

#### E24 · Text geometry parity *(0.8.0)*
**Question:** does the same font and Scene IR produce the same text geometry and pixels on every port? **Method:** bundle Ahem and a subset of a real font with known `hhea`, `OS/2` and `post` values; on Windows, macOS and Linux (NetBSD when ported) compare metrics with the table values, compare the canonical paint trace, run WPT `css/css-text-decor` with Ahem, and pixel-diff a fixture. **Output:** per-port metric deltas (expected zero), paint-trace hashes, WPT results and pixel diffs (expected zero, since rasterization is portable, §10h). A port that was not run is BLOCKED.

#### E26 · Agent density *(0.9.0)*
**Question:** how many concurrent agent sessions fit on one server with the same task success? **Method:** self-hosted WebArena [71]; one agent model and prompt; headless Chrome (Playwright), Obscura and Hokka; fixed RAM limit; per-session USS/PSS, peak, task success, tokens per task, wall time. **Output:** sessions per server and memory per session at equal success, raw logs, failed tasks. Target: at least ten times Chrome's sessions.

---

## 12. Roadmap

Lanes (§4a) run in parallel; milestones and waves are where lanes meet. The calendar narrows scope, never evidence: no unproven milestone is marked complete, and the first public release never skips the security gate (#19). This document changes no repository state; issue status lives on GitHub (the #134 release train).

### 12.1. Milestones and gates (0.5.0; tags kept)

These milestone tags are cited throughout the code and keep their meaning. 0.9.0's waves (§12.1d) cut across them.

| Gate | Minimum vertical slice | Evidence to pass |
|---|---|---|
| H0 | Judge infrastructure: runners with case IDs and failing exit codes, fixture manifests, budget gate, security tests | Correct reports without loosening old tests |
| V0 | Prebuilt V8 + trampoline + exports | ✓ One-way flow, nested dispatch, real terminate, trim (§11.1). Remaining: wrapper identity/GC, modules, multiple isolates, WASM, per-platform CI |
| LANG_GATE | Goose vs Rust vs C | ✓ Passed (§11.2); re-run on compiler moves and before M3 and M5 |
| M1c | Static layout → Scene IR → presented pixels; Semantic IR v0 | Pixel and semantic comparison on a fixed page set; zero idle frames; memory reported |
| M2 | First daily use: secure network broker, native shell, semantic dump, optional borrowed engine | Fetch/TLS/security tests; budget |
| M3 | Live page: V8 + real DOM + ES modules + event loop + Web API slice; flex/grid; accessibility and agents | E3, E15, E19; identity, unlink/destroy, GC |
| M4 | The browser that lets go: lifecycle, budget and governor, mods, SEO and agent queries | E4, E14, E17, E29–E31 |
| M5 | Real time: video/MSE, WASM, WebRTC; Discord and YouTube in the Hokka engine | E10, E19, E32 |
| M6 | GPU web: Canvas 2D, WebGL and page WebGPU through the GPU helper | E16 security boundary, E25 |
| M7 | Product hardening: cross-platform, security and resource validation | E1, E16, E18; signed artifacts; the 1 GiB contract; site report card |

### 12.1a. Rendering gates (0.7.0; revised 0.9.0)

`ARCH_DECISION`: the production renderer is the CPU damage path (§10b); AR-SCC and SCC are opt-in research. Every rendering PR states exact base and head, unchanged upstream expectations, negative tests, full-image original-versus-changed output on the same native workload, and memory and time series; an independent judge reviews it separately from the implementation (I10). Never trade correctness, accessibility or security for memory.

### 12.1b. 0.7.0 architecture gates, with their 0.9.0 status

| Gate | 0.7.0 slice | 0.9.0 status |
|---|---|---|
| HOKKA_BACKEND / TIER1 (#143) | Backend vtable, probe, Tier 1 over `webgpu.h` | Tier 1 retired as a page renderer; its device code serves the GPU helper; the vtable declares a port's profile |
| TIER3 (#144) | CPU framebuffer presenter | Now the renderer; judged by pixel identity across ports (E24, E28) |
| TIER2 (#145) | OpenGL presenter | Retired (§4.2) |
| JS_ABI (#147) | `host/js_prims.c`, `hokka_js_abi.h`, `--no-js` | Kept (§9.2c) |
| SHELL_CONTRACT (#196) | `HokkaEvent`, port services | Kept; adds the paint trace (§10f) |
| HOKKA_UI (#148, #197–#201) | Chrome document, one surface at a time | Kept (§10f) |
| PORTABILITY (#149–#155) | Portable profile | Revised: MI/MD boundary, Linux headless first, Windows 95 removed (§4.3) |
| L10N (#238) | Catalog core, runtime switching | Kept (§10f) |

### 12.1c. 0.8.0 text geometry gates (owner decisions applied)

Order: font table reader with tests → layout baseline → HarfBuzz minimal build and portable rasterizer on every port, with fontconfig on Linux → central decorations → ink bounds.

| Gate | Minimum vertical slice | Judge / evidence to pass |
|---|---|---|
| TEXT_GEOMETRY / metrics | Portable reader, per-face cache | Table golden values on every port (E24) |
| TEXT_GEOMETRY / baseline | `font_ascent()` replaced; baseline in Scene IR | Layout goldens re-baselined with before/after evidence; WPT pass counts do not drop |
| TEXT_GEOMETRY / shaping and rasterization | HarfBuzz minimal build and one portable rasterizer on every port | Identical glyph advances and identical text pixels on Ahem and the bundled subset |
| PAINT_TRACE | New `draw_text` contract; recording backend | Byte-identical canonical paint trace and hash on every port |
| TEXT_GEOMETRY / decorations | Decoration rectangles in `scene_painter.c`; #261 native decorations removed | WPT `css/css-text-decor` with Ahem; exact decoration pixels |
| Platform-math lint | Judge rejects font-size arithmetic in port draw code | Passes on the integrated candidate |

### 12.1d. 0.9.0 waves

The 0.9.0 waves are tagged W1–W6 so that they never collide with the milestone tags M1c and M2–M7, which code already cites.

| Wave | Content | Gate |
|---|---|---|
| **W1 · Boundary** | MI/MD audit of every file; CI rule that MI code includes no platform header; move MI logic out of port files (URL normalisation, the integer blend, others the audit finds); skeleton of the Linux headless port | Audit table committed; CI rule green; behaviour unchanged (judges green) |
| **W2 · GPU helper, round 2** | E25: attribute every helper slab; request a small descriptor limit; compare with Vulkan restricted to one driver; wire real consumers to the command and pixel rings; VRAM policy on discrete GPUs | Active helper ≤ +40 MiB PWS and ≤ 100 MiB commit, or a written attribution of what cannot shrink; browser process loads no GPU driver |
| **W3 · Memory architecture** | Image diet; per-document release and frame scratch; governor with honest ledger; V8 pointer compression; media quota design | E29, E30, E31, E33 |
| **W4 · Agent mode** | Linux headless session process; no paint; semantic protocol v0 with diffs and verbs; deterministic screenshots; agent token and Web Bot Auth signer | E27, E28; per-session memory measured |
| **W5 · Interfaces** | CDP subset sufficient for Playwright's core flows; MCP server | Playwright smoke suite; MCP conformance smoke |
| **W6 · Proof** | Density benchmark on WebArena; engineering blog post with raw data | E26 published with raw logs, including failures |

**0.9.0 exit criteria** (all must pass on the platforms named; others are BLOCKED, not PASS):
1. **Agent session memory:** ≤ 25 MB on a Wikipedia-class page, Linux USS and PSS reported.
2. **Density:** at least ten times headless Chrome's concurrent sessions on the WebArena task set at the same task success rate.
3. **Desktop:** GPU-free pages stay at the CPU baseline with no GPU module in the browser process; an active GPU helper stays within +40 MiB PWS; after the helper ends, the browser is within +5 MiB of its baseline.
4. **Determinism:** the same page with the same fonts yields byte-identical screenshots on Windows and Linux, and byte-identical semantic snapshots on every port.
5. **No regressions:** WPT pass counts, tier-pixel and input-trace judges stay green.

### 12.2. The implementation contract for agents

- **Start small.** First the relevant section and its judge, then the smallest working vertical slice. Don't lose existing measurements.
- **Every PR explains** what it owns, when it allocates and disposes, its boundary or ABI, its correctness test, and its memory, CPU and GPU delta. Without a measurement, it is an `OPEN_QUESTION`.
- **Settled questions stay settled.** V8 on every supported target; one renderer on the CPU; the GPU only through the helper; no shared GPU handle in the browser process; Goose as the core language (a move needs a failing language gate); no WebExtensions, no automatic WebView, no external GUI framework, no own JS engine. They come back only with new evidence.
- **Every `extern fn` added to Goose** carries a written reason why it does not call back (Y8). Every new trampoline exit path includes dispatch teardown.
- **New `export fn`s** count against the export budget (§9.2).
- **Ports decide nothing.** Logic that is not about the operating system goes in the MI core (§4.3).
- **Code follows `AGENTS.md`** (Appendix A): file headers, function comments, `[M:…]` citations that resolve, and the Ponytail ladder.
- **Judges stay independent.** A judge, a security boundary, the ledger and the report card are changed in separate changes. Routing a broken site to the WebView and calling the native engine successful is not allowed. Calling a smoke test PASS is not allowed.

At the end of every wave, memory is measured and written into this document (I8).

---

## 13. Rejected options

Carried forward from 0.7.0 (full table and reasons in `docs/monograph-0.7.0.md` §13): our own JIT or JS engine; interpreter-only or baseline-only production; JavaScriptCore, SpiderMonkey, Bun or Deno as the engine or runtime; WAMR or a Goose interpreter for web WASM; WebExtensions; a weakened multi-origin process pool in production; a Zig or Rust core; a shell on Chromium; DRM; libwebrtc; WebRTC from scratch; a separate display list; one IR for drawing and meaning; an always-live accessibility tree; SEO scores; Goose calling V8; a reversed-only ABI; dispatch in the binding layer; V8 on another thread answering getters by message; a shadow DOM copy in the bindings; one `export fn` per Web IDL attribute; external GUI frameworks; the 0.3.0 WebKit hybrid; automatic redirection to the borrowed engine; Skia; direct Vulkan; a direct Metal + Vulkan dual back end; SDL3 GPU.

New in 0.9.0:

| Option | Why it was rejected |
|---|---|
| **GPU-first page rendering and the tier waterfall** | Measured: 236 MiB in-process GPU cost against 13.8 MiB for the CPU path; real pages gained nothing from the GPU path (0% reducible, 100% CPU fallback); the CPU damage path is fast where it matters (§10b, §11.3, §11.6) |
| **Rewriting the GPU layer directly on Vulkan** | The remaining cost is the driver, which raw Vulkan loads just the same; MoltenVK would add a layer on macOS; several times the code. With the GPU on demand, the API's cost matters only while a consumer exists. Which wgpu backend is cheapest on Windows is a measurement (E25), not a rewrite (§10b) |
| **An in-process GPU device** | Measured: +207.50 MiB (AMD) and +70.72 MiB (RTX) stayed in the process after the device was released; only process exit returns it (§7) |
| **A shared GPU handle composited in the browser process** | Opening it needs a hardware device and therefore a driver in the browser process, which brings back the in-process cost (§10b) |
| **Enabling every wgpu backend** | The Vulkan loader then loads every vendor's driver in the machine, including a GPU the session does not use (§10b) |
| **Restarting the repository from scratch** | The measured problems were local (allocator settings, driver loading, image cache), not architectural; NetBSD itself grew its MI/MD split by separating existing code. The boundary is drawn in place (§4.3) |
| **Windows 95 as a target** | `LITERATURE`: V8's IA-32 port has required SSE2 since 2014 [76], and Windows 95 does not support SSE [77]: SSE instructions fault unless the OS enables them. Running V8 there would mean reviving a removed x87 back end in today's V8, a JS-engine project of its own |
| **Old machines (Windows XP/7) as the 0.9.0 focus** | Possible: a Chromium fork already runs on Windows XP with SSE2 processors [78]. 0.9.0 looks forward instead, to the people and agents of the coming years |
| **Impersonating a person or another browser for agent traffic** | Dishonest, and an arms race against sites; identified, optionally signed traffic is the durable path (§10i) |
| **A parallel agent vocabulary instead of the accessibility tree** | Sites already maintain accessibility semantics; agent tools already read them; a second vocabulary would be a second tree (Y5) |
| **Live JS heap hibernation / V8 heap serialization** | No public V8 API checkpoints a live isolate (Experiment 006); out of scope (§6) |
| **CPU-only with no GPU at all** | WebGL, WebGPU and hardware video need a GPU; software emulation is slow and not cheap in memory. The GPU stays, on demand (§10b) |

> 0.2.0 note, still true: the rejection of "a shell on top of Chromium" stands. The borrowed engine is a per-tab, temporary hatch that shrinks as it is measured.

---

## 14. Open questions

Numbering restarts in 0.9.0; the 0.7.0 list and its closures are in `docs/monograph-0.7.0.md` §14.

**Closed in 0.9.0:**
- ~~How is the GPU started without paying for it on every page?~~ → On demand, in a killable helper process; measured on Windows (§10b, §11.6).
- ~~Does a fixed GPU memory setting make the GPU path cheap?~~ → No. `MemoryUsage` helps, but a DX12 helper still takes 62–160 MiB (§11.6).
- ~~How is the page drawn: GPU tiers or one renderer?~~ → One CPU renderer with damage (§4.2, §10b).
- ~~0.8.0's text questions: native shapers or HarfBuzz; which metrics table; which face for Hokka's documents?~~ → HarfBuzz minimal build everywhere with portable rasterization; OS/2; `system-ui` (§10h).
- ~~Can a live JS heap be suspended to disk?~~ → Not with V8's public API (Experiment 006).
- ~~Should the repository restart?~~ → No (§13).

**Still open** (priority order):

1. What are the three to four ~30 MB slabs in an active DX12 helper, does a small `max_non_sampler_bindings` remove one of them, and is Vulkan restricted to one driver cheaper still? (E25)
2. Can pinned V8 with the real DOM and host runtime run Discord and YouTube fast and correctly enough? Full or Maglev? (E3, E19)
3. How large is the JS heap with pointer compression on, on the same site set? (E33)
4. Can agent mode stay within 25 MB per session on Wikipedia-class pages on Linux, and what does a JS-heavy application cost per session? (E26)
5. Does Hokka reach headless Chrome's task success on WebArena, and at what density? (E26)
6. Is the semantic protocol's token cost per task lower than a DOM or screenshot view, at equal success? (E26)
7. Which CDP subset is enough for Playwright's core flows, without keeping a second page model? (W5)
8. Can the portable rasterizer reach native text quality and speed, and what does it cost in binary size and memory on macOS and Windows? (E24)
9. Which OS/2 fields (typo or win) give the best agreement with other engines on WPT line-height tests? (E24)
10. Where exactly does the MI/MD audit find platform logic in the core, and platform-free logic in ports? (W1)
11. How should the WebGL/WebGPU command ring be validated so that the helper passes the security gate? (§7.1, E16)
12. Can the governor evict and re-decode images without visible flicker or frame-time regressions? (E29, E31)
13. Does per-document release hold under iframes and `DOMParser` documents once `doc_id` records exist (#206)? (E30)
14. How do sites respond to an explicit Hokka agent token, and how mature is Web Bot Auth adoption at release time? (§10i)
15. Can the judges be gamed? Is the unseen set, now including agent tasks, a sufficient defence? (§4a)
16. Does the borrowed engine's share shrink, or does it become a permanent crutch? (§10c)
17. Can the 1 GiB ledger handle shared surfaces, OS memory, V8 external allocations and a separate GPU helper without double counting? (E14)
18. At what cost do site isolation and the native sandbox pass the security gate on three operating systems? (E16)
19. The compiler's bus factor: can Hokka build, patch and bisect Goose itself if upstream stalls, including the `Unique()` fix [61]? 
20. Agent productivity at fleet scale on 10k+ line Goose modules. (§11.2)

---

## 15. Conclusion

Hokka's claim is still small and testable: **browser memory is largely policy, and policy can be changed.** 0.9.0 asks who pays for that policy, and answers: people, once each, and agent operators, once per session, at a time when memory has become expensive again.

The answer is one engine with two users. For people, the page is drawn by the CPU from the scene, recomputing only what changed, while the GPU waits outside the process until a page truly needs it and leaves nothing behind when it goes. For agents, the page is not drawn at all: they read its meaning from the Semantic IR, act through the same paths a person uses, say honestly who they are, and receive identical pixels on every machine when they ask to see.

The measurements of 19 December 2026 decided more than any argument could. The GPU-first default cost seventeen times the memory of the CPU path on a blank page. Freeing the GPU inside the process returned almost nothing; ending a helper process returned everything. A tuned allocator helped and was not enough. Each of those results removed an idea, and each removal made the design simpler.

> Keep the scene. Compute the pixels. Start the GPU only when asked. Let agents read meaning, not pixels. Measure everything, and keep only what earns its bytes.

> Know what you won't do. The rest stays simple by itself.

---

## 16. Unverifiable claims

Claims processed in 0.1.2–0.7.0 and their status are tabulated in `docs/monograph-0.7.0.md` §16. Claims that enter 0.9.0 without independent verification:

| Claim | Status |
|---|---|
| "Each headless Chrome instance takes 500 MB+ of RAM" [67] | A vendor's marketing statement; no workload stated. Used only as motivation; E26 measures it |
| "Obscura uses six to seven times less memory than headless Chrome" [69] | Reported in a news summary of the project; not reproduced. E26 includes Obscura |
| DRAM price forecasts for 2026 [65], [66] | Analyst forecasts and reports, not Hokka measurements; they motivate, they do not prove |
| "A shared-memory canvas costs 0.6–4.4 ms per frame" | Measured on one Windows machine for one test pattern (§11.6); real WebGL workloads are not measured |
| "A ~30 MB slab is the DX12 descriptor heap" | A `DESIGN_INFERENCE` from wgpu's source [75]; unmeasured (E25) |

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
51. V8, the `v8::Isolate` API reference. https://v8.github.io/api/head/classv8_1_1Isolate.html
52. V8 Sandbox, upstream description and security guidance. https://chromium.googlesource.com/v8/v8.git/+/main/src/sandbox/ · https://chromium.googlesource.com/v8/v8.git/+/a7db3ea846a0de02cf30c7e0c35dddb5041afae6/SECURITY.md
53. Deno, rusty_v8 prebuilt releases. https://github.com/denoland/rusty_v8/releases · https://github.com/denoland/rusty_v8/blob/main/build.rs
54. WHATWG HTML living standard, event loops and scripting. https://html.spec.whatwg.org/multipage/webappapis.html
55. V8 technical references: pointer compression, Orinoco GC. https://v8.dev/blog/pointer-compression · https://v8.dev/blog/trash-talk
56. V8, untrusted code mitigations. https://chromium.googlesource.com/v8/v8/+/9b369f97c824958e7c821c1f0fccaebe0a7562f0/docs/untrusted-code-mitigations.md
57. Goose specification, §7.11 *Exporting Goose functions to C* (commit `a4b796d`). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/goose_spec.md
58. Goose language reference, §24 *Calling C and being called from C*, `export fn` (commit `a4b796d`). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/reference.md
59. Goose test suite, `test/codegen/export_callback.goose` and its expected error output (commit `a4b796d`). https://github.com/aardappel/goose/tree/a4b796d3b284458ce64167df5b876eb619a426cb/test/codegen
60. Goose design note, *Coroutines: stackless, value-typed, scheduled by libraries* (October 2026; not implemented). https://github.com/aardappel/goose/blob/a4b796d3b284458ce64167df5b876eb619a426cb/docs/design/coroutines.md
61. Goose compiler source, `src/codegen_types.h`: `CodeGen::Unique()`, called from `CodeGen::EmitExports()`. Profiling evidence, minimal reproduction and suggested fix in [R6] `results/goose-compile-profile.md` and `results/ISSUE_DRAFT.md`. https://github.com/aardappel/goose
62. Goose language reference (HTML), used for the syntax in `AGENTS.md`. https://aardappel.github.io/goose/docs/reference.html
63. Ponytail, a ruleset for AI coding agents that pushes toward the least code that works. https://ponytail.dev/

### References added in 0.9.0

64. gfx-rs/wgpu source, `wgpu-hal/src/lib.rs` (`AllocationSizes::from_memory_hints`: `Performance` 128–256 MiB device and 64–128 MiB host blocks; `MemoryUsage` 8–64 and 4–32 MiB) and `wgpu-hal/src/vulkan/memory.rs`, read at trunk `cf742e1` (18 December 2026). https://github.com/gfx-rs/wgpu/blob/trunk/wgpu-hal/src/lib.rs
65. The Register. *DRAM prices expected to double in Q1 as AI ambitions push memory fabs to their limit* (2 February 2026), citing TrendForce's forecast of a 55–60% sequential rise in DRAM contract prices. https://www.theregister.com/2026/02/02/dram_prices_expected_to_double/
66. GamesBeat. *RAMageddon: Why the memory chip crisis is worse than expected, lasting to 2029 or 2030 | Deloitte.* https://gamesbeat.com/ramageddon-why-the-memory-chip-crisis-is-worse-than-expected
67. Browserless. *AI agent browser automation* (vendor page). https://browserless.io/ai-agent-browser-automation
68. Browserbase. *Build vs. buy agent infrastructure.* https://browserbase.com/blog/build-vs-buy-agent-infrastructure
69. AlphaSignal. *Obscura replaces headless Chrome with 7x less memory for AI agents* (June 2026). https://alphasignal.ai/news/obscura-replaces-headless-chrome-with-7x-less-memory-for-ai-agents
70. Meunier, T., Major, S. *HTTP Message Signatures for automated traffic*, draft-ietf-webbotauth-httpsig-protocol-01 (IETF Web Bot Auth WG, October 2026; work in progress). https://datatracker.ietf.org/doc/draft-ietf-webbotauth-httpsig-protocol/
71. Zhou, S. et al. *WebArena: A Realistic Web Environment for Building Autonomous Agents.* ICLR 2024. https://arxiv.org/abs/2307.13854 · https://github.com/web-arena-x/webarena
72. Chrome for Developers. *Exceeding the buffering quota* (SourceBuffer limits by browser). https://developer.chrome.com/blog/quotaexceedederror
73. Mozilla Bugzilla, Bug 1760529: *Some 4320p60 (8K 60fps) videos on YouTube will always fill the video SourceBuffer and cause the player to reload once.* https://bugzilla.mozilla.org/show_bug.cgi?id=1760529
74. gfx-rs/wgpu-native, `ffi/wgpu.h`: `WGPUInstanceExtras.backends`, `WGPUDeviceExtras.memoryHints`, `WGPUNativeLimits.maxNonSamplerBindings`. https://github.com/gfx-rs/wgpu-native/blob/trunk/ffi/wgpu.h
75. gfx-rs/wgpu source, `wgpu-hal/src/dx12/device.rs` (shader-visible CBV/SRV/UAV heap sized by `limits.max_non_sampler_bindings`) and `wgpu-types/src/limits.rs` (default 1,000,000). https://github.com/gfx-rs/wgpu/blob/trunk/wgpu-hal/src/dx12/device.rs
76. v8-users. *Discontinuation of V8 support for Intel chips without SSE2/CMOV* (May 2014). https://groups.google.com/g/v8-users/c/cIVgTxcDrNI
77. VOGONS forum. *Windows 95, 3DNow, and SSE* (discussion of OS support for SSE state). https://www.vogons.org/viewtopic.php?p=504960
78. Wikipedia. *Supermium.* https://en.wikipedia.org/wiki/Supermium
79. chromium-dev. *Is it possible to have JITless with WASM on?* (May 2024). https://groups.google.com/a/chromium.org/g/chromium-dev/c/HDVGsHrhWCY
80. Khronos. *Driver interface to the Vulkan loader* (driver select and disable filters, `VK_LOADER_DRIVERS_SELECT`, loader 1.3.234 and later). https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderDriverInterface.md

### Project research records (primary reports)

- **[R1]–[R3]** *Hokka Browser — JavaScript Engine Research*, Phases I–III, 1 December 2026. Texts supplied by the user; measurement tables transcribed, not re-run. Details: `docs/monograph-0.7.0.md`, References.
- **[R4]** *Quill V0 smoke test, Goose half*, 1 December 2026. Linux x86-64, Goose `a4b796d`.
- **[R5]** *V0 smoke test, Mac + rusty_v8 half*, 1 December 2026. Apple M3 Pro, Goose `96bc6e2`, `v8 136.0.0`.
- **[R6]** *Quill language benchmark, round 1: Goose vs Rust vs C*, 2–3 December 2026.
- **[R7]** *Quill language benchmark, round 2: a re-entrant dispatch core*, 3 December 2026.
- **[R8]** *Rendering Investigation (Experiment 001)*, PR [#114](https://github.com/ddawnlll/hokka-browser/pull/114).
- **[R9]** *Pixels as Programs (Experiment 002)*, PR [#122](https://github.com/ddawnlll/hokka-browser/pull/122); [results](research/rendering-002/RESULTS.md).
- **[R10]** *The Algebra of Pixels (Experiment 003)*, PR [#123](https://github.com/ddawnlll/hokka-browser/pull/123); [rule registry](research/rendering-003/RULE_REGISTRY.md), [proof audit](research/rendering-003/PROOF_AUDIT.md), [results](research/rendering-003/RESULTS.md), [limitations](research/rendering-003/LIMITATIONS.md).
- **[R11]** *Experiment 004 — AR-SCC under live scrolling and real pages*, baseline `35a1524`. [Results](research/rendering-004/RESULTS.md), [negative results](research/rendering-004/NEGATIVE_RESULTS.md).
- **[R12]** *Experiment 006 — State representations*, baseline `d541c3c`. [Results](research/state-006/RESULTS.md), [V8 feasibility](research/state-006/V8_FEASIBILITY.md).
- **[R13]** *Experiment 007 — Minimal toolchain*, tested source `1abcab8`. [README](research/experiment-007/README.md).
- **[R14]** *Experiment 008 — The Algebra of Damage*, baseline `d541c3c`. [Results](research/rendering-008/RESULTS.md), [limitations](research/rendering-008/LIMITATIONS.md), [proof audit](research/rendering-008/PROOF_AUDIT.md).
- **[R15]** *Windows memory campaign*, 19 December 2026. Branch `perf/gpu-host-on-demand`, commits `b7400ba` (CPU presenter default), `3c03452` (GpuHost and helper), `a85ebf3` (DX12 only), `9cbb4af` (wgpu-native `418b61e8`, `MemoryUsage`), `9357f42` (interleaved A/B), `82c2108` (pixel ring), `ce259b2` (command ring). Raw data in `bench/results/` on that branch; the first backend measurement and the site-set audit were reported by the implementation agent with the same raw files.

---

## Appendix A. Citing this monograph from code

Code cites the monograph so any reader, human or agent, can find out **why**. The rules live in `AGENTS.md` (with `CLAUDE.md` pointing to it); this appendix is the monograph side of that contract.

| Form | Example | When |
|---|---|---|
| Stable tag | `[M:Y8]`, `[M:I1]`, `[M:GPU_HOST]`, `[M:E25]` | Preferred. Tags survive renumbering. |
| Versioned section | `[M:0.9.0§10b]` | When no tag fits. A bare `§10b` is not allowed. Accepted versions: 0.5.0–0.5.2, 0.7.0, 0.8.0, 0.9.0, 0.9.1. |
| Reference | `[M:ref57]`, `[M:R15]` | When code depends on an external fact or a measurement. |

`make citations` checks every `[M:…]` in tracked source. A broken citation blocks integration. If code needs a rule the monograph lacks, propose the addition; don't invent the rule in a comment.

| Family | Tags | Defined in |
|---|---|---|
| Locked principles | I1–I10 | §1 |
| Direction rules | Y1–Y8 | §1 |
| Experiments | E1–E33 | §11 |
| Milestone gates | H0, V0, LANG_GATE, M1c, M2–M7 | §12.1 |
| 0.9.0 waves | W1–W6 | §12.1d |
| Lanes | K1–K8 | §4a |
| Research records | R1–R15 | References |
| Evidence labels | LITERATURE, DESIGN_INFERENCE, PROVISIONAL, LOCKED, OPEN_QUESTION, REJECTED, UNVERIFIED, REPO_EVIDENCE, EXPERIMENT_REPORT, ARCH_DECISION, V0_EVIDENCE, BENCH_EVIDENCE | Document status |
| Rendering rule registry | ARSC-R1–ARSC-R10 | §10b |
| Named contracts | EXPORT_CONTRACT, EXPORT_BUDGET, TRAMPOLINE, DISPATCH_SM (§9.2); HANDLE (§5); HOKKA_LEDGER (§6.3); PORTABILITY, DEPENDENCY_CONTRACT (§4.3); ENCODING_GATE (§10g) | as listed |
| 0.7.0 architecture | HOKKA_BACKEND, TIER1–TIER3, JS_ABI, SHELL_CONTRACT, HOKKA_UI | §4.2, §9.2c, §10f, §12.1b |
| 0.8.0 architecture | TEXT_GEOMETRY, PAINT_TRACE | §10h, §12.1c |
| 0.9.0 architecture | CPU_RENDERER, GPU_HOST, IMAGE_DIET, MEMORY_GOVERNOR, SEMANTIC_PROTOCOL, AGENT_MODE, BOT_IDENTITY, DENSITY_BENCH | §10b, §6.3, §10d, §10i |

Tags are never reused. A retired rule keeps its tag, marked retired, so old citations still resolve to an explanation (Appendix B).

**What `AGENTS.md` asks of code, in one screen.** Load Ponytail and walk its ladder before writing; simplicity never removes validation, error handling, security or accessibility. Every file opens with a WHY / WHAT / WHERE / INVARIANTS / MONOGRAPH header, kept true. Every function has a comment; exports state their contract. Goose functions fit one screen, check preconditions first, use plain structs and arrays and indices instead of long-lived references, and return status codes at exports. Names are descriptive, unique and greppable. The architecture rules in §1, Y8 above all, are not code-level choices: breaking one is a design change.

## Appendix B. What moved and what was retired in 0.9.0

| 0.7.0 | 0.9.0 |
|---|---|
| Title "The Browser That Knows How to Let Go" | "Because Memory Matters"; I1's wording is unchanged |
| §4.2 tier waterfall (Tier 1 GPU → Tier 2 GL → Tier 3 CPU) | §4.2 execution profiles; one CPU renderer; GPU helper |
| TIER1 | Retired as a renderer; device code serves GPU_HOST |
| TIER2 | Retired |
| TIER3 | Now the renderer (CPU_RENDERER) |
| HOKKA_BACKEND | A port's profile declaration |
| §4.3 Windows 95 legacy experiment | Removed; Linux headless is the first new port |
| §10b "GPU-first scene" | §10b "Compute, don't keep"; AR-SCC kept as research |
| §6.3 "The 1 GiB resource ledger" | §6.3 "One ledger, one governor"; agent session budgets |
| §10d Semantic IR | Adds the agent snapshot protocol |
| — | §10h text geometry (from the 0.8.0 branch), §10i agent mode, §11.4–§11.6, E24–E33, W1–W6, R11–R15, refs 64–80 |
| §14 open questions 1–50 | Renumbered from 1; the old list stays in the archive |
| Change log at the top of the document | In git history and `docs/monograph-0.7.0.md` |


## Appendix C. Repository architecture in 0.9.1

The v0.9.1 repository reorganization eliminates catch-all top-level directories (`core/`, `host/`, `cli/`, `linux/`, `macos/`, `windows/`, `third_party/`, `fixtures/`, `bench/`, `judges/`, `scripts/`, `i18n/`, `ui/`, `hokka-site/`) and maps every existing source file to an explicit domain owner. See [`docs/v091_migration_manifest.md`](v091_migration_manifest.md) for the complete 1,748-file accounting.

```text
hokka-browser/
├── src/
│   ├── app.goose                   (implemented — Goose core root & C ABI entry)
│   ├── base/character_encoding/    (implemented — UTF-8, sniffing, Lexbor bridge)
│   ├── base/localization/          (implemented — C99 l10n core, generated tables, settings)
│   ├── base/url.goose              (implemented)
│   ├── base/limits.goose           (implemented)
│   ├── apps/cli.c                  (implemented — headless CLI host)
│   ├── engine/document/            (implemented — Engine root state, atoms, lifecycle)
│   ├── engine/dom/                 (implemented — indexed DOM & generational handles)
│   ├── engine/html/                (implemented — tokenizer, tree builder, entities, forms)
│   ├── engine/css/                 (implemented — tokenizer, parser, selectors, cascade)
│   ├── engine/layout/              (implemented — block/inline/flex/grid/table -> Scene IR)
│   ├── engine/events/              (implemented — resumable Y8 dispatch state machine)
│   ├── engine/semantics/           (implemented — on-demand Semantic IR & names)
│   ├── engine/accessibility/       (implemented — ARIA/HTML roles, tree, format)
│   ├── engine/text/                (implemented — shaping & @font-face leaf C)
│   ├── engine/images/              (implemented — bounded image decoder leaf C)
│   ├── render/rasterization/cpu/   (implemented — portable Scene IR painter)
│   ├── render/compositing/         (implemented — damage.c; ar_scc/scc_compiler experimental)
│   ├── render/gpu/                 (implemented — backend probe & wgpu_present)
│   ├── browser/ui/                 (implemented — browser UI document, shell, page menu)
│   ├── browser/input/              (implemented — pointer, selection, shell input)
│   ├── services/networking/        (implemented — HTTP/HTTPS & local broker)
│   ├── services/javascript/        (implemented — JS ABI, primitives, V8 host crate)
│   ├── devtools/                   (implemented — portable DevTools model, host, UI)
│   └── platform/                   (implemented — platform_abi.h, posix/, linux/, cocoa/, win32/)
├── resources/                      (implemented — localization catalogs, browser UI document)
├── dependencies/                   (implemented — anser metadata, lexbor, wgpu_native)
├── tests/                          (implemented — unit/, integration/, web_platform/, judges/, fixtures/)
├── benchmarks/                     (implemented — raw benchmark results)
├── research/                       (implemented — experiment code & raw data; see research/README.md)
├── docs/                           (implemented — monograph, evidence/, research/ reports, manifest)
├── tools/                          (implemented — build, check, codegen, fuzz, UCD scripts)
├── toolchain/                      (implemented — pinned Goose & V8 versions + SHA256SUMS)
├── website/                        (implemented — static site & research blog)
└── .github/                        (implemented — manual-only CI & Pages workflows)
```

### Status boundary (0.9.1)

- **Implemented:** Domain-organized `src/`, `dependencies/`, `resources/`, `tests/{unit,integration,web_platform,judges,fixtures}/`, `benchmarks/`, `tools/`, `website/`, updated `Makefile`, `src/services/javascript/v8_host/build.rs`, platform build scripts, and CI workflows.
- **Partially implemented:** `src/app.goose` is the Goose core root compilation unit, while `main()` still resides in `src/apps/cli.c` and `src/platform/{linux/main.c,cocoa/main.m,win32/main.cpp}`. `src/engine/document/types.goose` retains the unified `Engine` root struct and shared POD types to avoid layout/ABI changes. Oversized platform and DevTools files were moved intact.
- **Planned (not scaffolded as empty dirs):** `scheduling/`, `workers/`, `scene/`, `rasterization/gpu/shaders/`, `agent/`, `storage/`, `security/`, `media/`, `canvas/`, `svg/`, `webgl/`, `webgpu/`, `mods/`, `processes/`, `operating_systems/{freedesktop,x11,wayland}/`, `src/memory_budget.goose`, `src/geometry.goose`, `src/command_line.goose`, `src/platform/platform_abi.goose`.
- **Retired:** Windows 95 and Windows XP compatibility targets; inactive BSD adapters are not scaffolded.

---

*Write less. Make it obvious. Leave it true.*
