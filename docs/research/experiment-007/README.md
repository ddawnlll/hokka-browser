# Experiment 007 — Minimal Toolchain

**Status: cproc cannot compile Hokka's core (macOS and Linux). Apple Clang vs GCC on macOS measured below; no production toolchain change proposed.**
Tested source: Hokka `1abcab848d2bf3377ff8d2bba6a57280779b403b`, Goose v2026.5, generated C SHA256 `e083ccb251bb27bb1c427294b6dd31749dea811d924d36b98d5cc2223593a75d` (header `70ab5c1ce9efaad140853f575d0259914ca8708b6a1a74dd02b861deda4f2e57`). Identical frozen `hokka_core.c` was used for every compiler on both machines. V8 reused as-is (`libhokka_v8.a` SHA256 `1612e17aa9eaf005313de5d3d305799906c73368cce7083f101672ce4c811d43`). No Hokka source, runtime semantics, or generated C was changed; no safety check was removed. Full versions in [environment.log](environment.log) and [versions.log](versions.log).

## Answers

1. **Does Hokka compile with cproc?** No. macOS: SDK/ABI blockers below. Linux x86_64: `volatile store is not yet supported` at `hokka_core.c:1595`, with unsupported `__atomic_*` builtins behind it.
2. **Does it render correctly?** Not testable with cproc (no object). With GCC compiling the Goose core on macOS: **byte-identical page renders** vs Clang (3 fixtures) and 99.85% identical native screenshots. See [render-parity.log](render-parity.log).
3. **Fastest at compiling (macOS)?** Apple Clang, by ~2x at `-O2` (11.82 s vs 24.27 s median single-TU).
4. **Fastest browser?** No meaningful difference measured. GCC-binary warm medians were lower, but single-session run-order/warmup effects are at least as large (see caveats). Scroll p95/p99 are indistinguishable.
5. **Least memory?** Compiler: Clang (release TU maxRSS 601 MB vs GCC 792 MB). Browser: same within noise (peak footprint ≈291 MB Clang vs ≈299 MB GCC, single runs). Compiler memory and browser memory are different metrics; both tables below keep them separate.
6. **cproc as default C compiler?** No. Upstream cproc + QBE cannot compile the unchanged core on either OS tested.

## macOS — Apple Clang 17.0.0 vs Homebrew GCC 15.2.0 (native arm64)

Single-TU compile of the frozen generated core, 10 serial repetitions each, Darwin `time -lp` ([raw](compile-raw.log), [stats](compile-stats.log), script [compile.sh](compile.sh)). Default = no optimization flag; release = `-O2` (GCC also `-fno-ipa-sra`, per Makefile). Both used `-isysroot $(xcrun --show-sdk-path)`; without it GCC fails on the baked-in Command Line Tools SDK path ([log](gcc-default-sdk-failure.log)).

| Config | Real median (p95) | User median | Max RSS median | Object size |
| --- | --- | --- | --- | --- |
| clang default | 2.70 s (2.81) | 2.60 s | 379,305,984 B | 6,693,760 B |
| clang release `-O2` | 11.82 s (12.28) | 11.46 s | 601,038,848 B | 951,704 B |
| gcc-15 default | 12.47 s (12.67) | 12.00 s | 640,401,408 B | 5,217,560 B |
| gcc-15 release `-O2 -fno-ipa-sra` | 24.27 s (25.03) | 23.41 s | 792,059,904 B | 1,369,112 B |

Goose code generation (once, shared input): 0.77 s wall, 383,156,224 B max RSS ([log](goose-time.log)).

Build-level timings (Makefile, from generated C, V8 artifact reused):

| Measurement | Apple Clang | GCC 15.2.0 |
| --- | --- | --- |
| Full `make -j4 core cli` | 12.51 s wall ([log](full-build-clang.log)) | **fails**: `make: *** [build/shaper.o] Error 1` — CoreText headers use Apple block syntax GCC cannot parse |
| Core only `make -j4 core` | 12.01 s ([log](core-build-clang.log)) | fails at same `shaper.o`; `hokka_core.o` itself compiles (1,369,112 B) |
| Incremental (delete `hokka_core.o` + archive, `make core`) | 11.92 s ([log](incremental-clang.log)) | 23.50 s for the TU+archive ([log](incremental-gcc.log)); with clang-built `shaper.o` present |
| Linking time | included above | executable linked by Clang (shell/host objects are Clang-only on macOS) |
| `build/hokka` size | 54,709,704 B | 55,226,232 B (GCC core.o + Clang rest) |
| Hokka.app executable | 51,669,888 B | 52,198,832 B (GCC core lib) |
| `libhokka_core.a` | 2,215,032 B | 2,644,720 B (GCC core.o + Clang shaper/image/lexbor) |

So on macOS, GCC can compile the Goose-generated TU but **cannot build the full Makefile/app targets**: `core/shaper.c` (CoreText) and `host/*.c` (CoreGraphics block types) need Clang. The GCC-core binary used for rendering below links that GCC `hokka_core.o` with Clang-built framework objects and the same V8 library.

### Browser behaviour (native app, welcome page, identical conditions)

First frame from CLI `--bench-full fixtures/welcome.html --width 1280 --height 800 --runs 10 --js` ([clang](benchfull-clang.log), [gcc](benchfull-gcc.log)). Tool summary p50: Clang 4.505 ms, GCC 3.154 ms. Warm-run medians (runs 1–9): first-frame Clang 4.31 ms vs GCC 3.09 ms; HTML parse 0.36 vs 0.29 ms; CSS compute 0.05 vs 0.04 ms; layout 1.42 vs 0.95 ms; raster 2.22 vs 1.67 ms. Cold run 0 dominates p95 (22.6 / 18.0 ms). **Caveat:** one session each, GCC second; within-session warmup trend is comparable to the between-compiler delta, so this does not establish GCC as a faster browser.

Scroll from the native app `--scroll-bench 6` on the welcome page (deterministic 120 Hz drive; app-reported frame times):

| Run | Frames Δ | p50 | p95 | p99 | Max |
| --- | --- | --- | --- | --- | --- |
| Clang run 1 ([log](scroll-clang.log)) | 717 | 5.63 ms | 8.50 ms | 8.60 ms | 16.08 ms |
| Clang run 2 ([log](scroll-clang-2.log)) | 718 | 3.35 ms | 7.15 ms | 8.49 ms | 16.51 ms |
| GCC clean run ([log](scroll-gcc.log)) | 721 | 8.28 ms | 8.36 ms | 8.40 ms | 8.47 ms |

Run-to-run variance (Clang p50 5.63 → 3.35 ms) exceeds any compiler effect; p95/p99 are effectively identical. An initial GCC scroll attempt was discarded for concurrent local load (373 frames, 1 s stall) and rerun clean.

Browser memory (app-reported physical footprint / RSS, distinct from compiler memory above): peak footprint Clang 290.77 / 291.86 MB vs GCC 299.45 MB; recovered footprint ≈118.9 vs 128.8 MB; peak RSS 141.31 / 145.28 vs 155.03 MB; engine ledger identical at 24.93 MB. Single runs — treat sub-5% differences as noise. GPU time is inside the app's frame times (Metal/wgpu present); no separate GPU counter was available.

Rendering correctness: `--render-ppm` at 1280×800 for welcome, Wikipedia Wu Wei, and Wikipedia portal are **byte-identical** between Clang-core and GCC-core binaries (MD5s in [render-parity.log](render-parity.log); PNGs: [welcome clang](render-clang-welcome.png)/[gcc](render-gcc-welcome.png), [wu-wei clang](render-clang-wuwei.png)/[gcc](render-gcc-wuwei.png), [portal clang](render-clang-portal.png)/[gcc](render-gcc-portal.png)). Native window screenshots (actual Hokka.app windows):

| Clang-core app | GCC-core app |
| --- | --- |
| <img src="screenshot-clang-welcome.png" width="360"> | <img src="screenshot-gcc-welcome.png" width="360"> |

2,536 of 1,648,000 pixels differ (0.15%, scrollbar/focus-state class differences); OCR of both reads the Hokka v0.6.3 welcome page rendered by Goose. App builds include the script's `--smoke-check` pass ([clang](app-build-clang.log) 7.01 s, [gcc](app-build-gcc.log) 7.46 s; shell always Clang/Xcode, core library varies).

## Linux x86_64 (server-3) — upstream cproc + QBE attempt

Debian, 6 cores, 11.9 GiB RAM; GCC 14.2.0, Clang 19.1.7 ([versions](versions.log)). cproc built **unpatched** at HEAD `d1c53ddf56571573a7025324c8dd5c6d547a4d1f`. Two QBE backends tried: Debian `qbe 1.2-3` and release QBE 1.3 built from `https://c9x.me/compile/release/qbe-1.3.tar.xz` (SHA256 `d587905d620dc5e1d2bfa7c2cc642b9b837aa89a3188c6e37b53d756cf66e320`, verified). Same frozen `hokka_core.c` copied over.

- QBE 1.2: full core fails in codegen with `qbe:-:109: unknown keyword extern` ([log](cproc-linux.log)). This is version skew only: cproc HEAD emits `extern` for external-linkage globals. The `extern` probe passes with QBE 1.3.
- QBE 1.3: full core fails at **`hokka_core.c:1595:20: error: volatile store is not yet supported`** (`gs_nregions = 0;`) ([log](cproc-linux-qbe13.log)). Minimal repro in [linux-probes](linux-probes/): `volatile int v; void setv(int x){ v = x; }` → same error. Volatile *load* compiles.
- Behind it, the core's threading primitives use `__atomic_*` builtins cproc does not implement: `__atomic_fetch_add` in `gs_end_first` (`hokka_core.c:1923`, first-caller-wins shutdown) and `__atomic_add_fetch` (`hokka_core.c:8911`). Probes: `error: undeclared identifier: __atomic_fetch_add` / `__atomic_load_n`; `_Atomic` qualifier likewise rejected. See [linux-probes.log](linux-probes.log).

Per instructions, work stopped here: no Goose rewrite, no generated-C edits, no weakened thread safety. Validity baseline on the identical file (single default-flag runs): GCC 45.8 s → 6,640,992 B object; Clang 29.0 s → 8,325,800 B object. The input is valid C; the blockers are cproc frontend/codegen gaps (volatile stores, atomic builtins). No cproc timing comparison is possible without a successful compile, and none is claimed.

## macOS — cproc + QBE (earlier attempt, patching stopped per updated scope)

With cproc HEAD + Homebrew QBE 1.3 and a 3-line experimental driver patch routing `aarch64-apple-*` to QBE `arm64_apple` ([patch](cproc-arm64-apple.patch); Clang used only to build cproc itself and to preprocess, never for candidate codegen), a header-free scalar probe emits ARM64 Mach-O. The unchanged core fails in the macOS SDK headers (`sys/cdefs.h:1068: Unsupported architecture`, then further frontend errors; [log](cproc-build.log)). Probes found: `#include <stddef.h>` fails in Clang's resource headers, `_Atomic` is rejected, and cproc reports `sizeof(__builtin_va_list) == 32` where Darwin arm64 Clang requires 8 ([probes](cproc-probes.log)) — i.e. target routing alone does not provide the Darwin frontend ABI. Native-preprocessing diagnostics also fail ([log](cproc-native-preprocessing.log)). No further Darwin cproc patching was done.

## Reproduce

```sh
# Shared input (once)
GOOSE=$(./scripts/install-goose.sh)
/usr/bin/time -lp "$GOOSE" --standalone --header build/hokka_core.h.new \
  -o build/hokka_core.c.new core/hokka.goose
mv build/hokka_core.c.new build/hokka_core.c; mv build/hokka_core.h.new build/hokka_core.h
touch build/hokka_core.stamp

# macOS compile benchmark (10 reps x clang/gcc x default/release)
bash docs/research/experiment-007/compile.sh

# macOS full + incremental builds (V8 artifact reused)
cp ../hokka-browser/build/libhokka_v8.a build/libhokka_v8.a
/usr/bin/time -lp make -j4 core cli CC=/usr/bin/clang
rm -f build/hokka_core.o build/shaper.o build/image.o build/encoding_lexbor.o build/libhokka_core.a build/hokka; rm -rf build/lexbor build/cli
/usr/bin/time -lp make -j4 core CC="/opt/homebrew/bin/gcc-15 -isysroot $(xcrun --show-sdk-path)"   # fails at shaper.o (CoreText blocks), core TU ok
./build/hokka --bench-full fixtures/welcome.html --width 1280 --height 800 --runs 10 --js
./build/hokka --render-ppm fixtures/wikipedia_portal.html out.ppm --width 1280 --height 800
bash macos/build-macos-app.sh
build/Hokka.app/Contents/MacOS/Hokka --scroll-bench 6

# Linux (server-3): upstream cproc unpatched
ssh server-3 'sudo apt-get install -y qbe; git clone https://github.com/michaelforney/cproc /tmp/exp007/cproc'
scp build/hokka_core.c build/hokka_core.h server-3:/tmp/exp007/
ssh server-3 'cd /tmp/exp007/cproc && ./configure --prefix=/tmp/exp007/cproc-install && make -j4 install'
ssh server-3 '/tmp/exp007/cproc-install/bin/cproc -c /tmp/exp007/hokka_core.c -o /tmp/exp007/cproc-core.o'   # QBE 1.2: extern skew
ssh server-3 'PATH=/tmp/exp007/qbe-1.3:$PATH /tmp/exp007/cproc-install/bin/cproc -c /tmp/exp007/hokka_core.c -o /tmp/exp007/cproc-core.o'  # volatile store
```

## Not run / blocked

- cproc: no library, linking, V8 interop, regression/WPT, or browser measurement on either OS (compile itself blocked).
- macOS GCC: full Makefile/app builds blocked by Clang-only Apple-framework files (`shaper.c`, host sources); GCC measured on the Goose TU + linked executable only.
- Rendering fixtures beyond welcome/Wu Wei/portal (Google Search, Turkish Wikipedia, image-heavy, large document), the full regression gate, and WPT were not run in this continuation; nothing here claims PASS for them.
- No compiler winner for browser speed: compile-time winner on macOS is Clang; browser performance is indistinguishable in these runs.
