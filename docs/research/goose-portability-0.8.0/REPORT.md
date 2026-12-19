# Goose Portability Gate — Hokka v0.8.0

Investigation report, 19 December 2026. Answers the open gate in the monograph
§4.3 ("Goose code generation and runtime/CRT compatibility remain open gates
even if C libraries compile. A cross-build alone is not a port") and §14
question 46 ("Can the Goose runtime and CRT run on NetBSD/OpenBSD and in the
Windows 95 legacy experiment ... which toolchain builds a Win95-compatible x86
binary ...?"). It does not change production architecture and merges no
speculative code.

- **Hokka base:** `aab3e98cbd101a5f7fcec2f1903a3a07fec28cfa` (`origin/main`,
  19 Dec 2026). The v0.8.0 monograph revision (PR #262, branch tip `edab6f6`)
  was read for §4.3, §12.1b/c and §14 Q46; the findings below apply to both.
- **Goose pin:** `v2026.5` (`toolchain/goose-version.txt`), compiler binary
  `goose v2026.5 (runtime e5a0f153665a)`, sha256
  `5b70aa8b6304ce4625af89f3038a5b1e85007dd284de13238ae2bae6d1d48b59`.
  Upstream tag `v2026.5` = commit
  `3fcfb2fd38d8b96d21d7e6baa32c666ce0d60d22` (released 2026-12-02).
- **Raw evidence:** `raw/` (logs, JSON, harness sources, Win95 guest notes and
  screenshots). **Judge:** `judges/goose_portability_judge.py`
  (`134 checks PASS` against this bundle).
- **Status vocabulary:** PASS, FAIL, BLOCKED, NOT TESTED. A platform that was
  not run is never PASS (§12.1b), and a successful compile is never runtime
  proof.

---

## 1. What was already known — and what this adds

Existing decisions and open work that this report builds on, without
duplicating it:

- **§4.3 PORTABILITY / Target profiles** (0.8.0 branch): Modern, Portable and
  Legacy-experiment profiles; NetBSD, OpenBSD and Windows 95 are explicit
  targets; "Goose code generation and runtime/CRT compatibility remain open
  gates even if C libraries compile. A cross-build alone is not a port."
  Fontconfig is the 0.8.0 font leaf for Linux and the BSDs.
- **§14 Q46** names the suspected runtime blockers: "today it calls `SRWLOCK`
  and `GetTickCount64`, Vista+, and has only Linux/macOS POSIX branches."
- **Open issues #149 (portable profile), #150 (Goose runtime/CRT gate),
  #151 (Win95 win-x86 experiment), #155 (porting kit).** #150's acceptance
  asks for an inventory under `docs/research/`, an upstream issue/PR link and
  a NetBSD/OpenBSD/Win95 smoke record. #150's Hokka snapshot listed
  `SRWLOCK`, `GetTickCount64`, `CreateThread`, `VirtualAlloc`, `mach-o/dyld.h`,
  `sys/syscall.h`, `sys/random.h` as blockers inferred by inspection; this
  report verifies what v2026.5 actually emits and what actually happens at
  runtime, and adds the compiler-portability side.
- **Goose `v2026.5` upstream release notes/source, issue #246 and the
  `mogenson/goose` `32bit` fork** (Section 2).

This report does **not** redo the Goose vs C/Rust language gate (§11.2) or any
rendering research; it only tests portability of the pinned Goose pipeline.

---

## 2. Upstream Goose `v2026.5` and prior art

### 2.1 Compiler host vs generated target

From the pinned tag (`README.md:444-486`, `SHA256SUMS`, and the source tree):

- **Prebuilt compilers exist for four hosts only:** Windows x64, Linux x64,
  macOS arm64 (Apple silicon), macOS x64 (Intel). No 32-bit host build, no
  BSD host build is published in the Hokka-pinned release.
- **Compiler host requirements (README:444-466):** `goose run` (in-process
  TinyCC) needs libc headers on Linux (`libc6-dev`), the Xcode CLT SDK on
  macOS; `goose build` needs a C compiler (VS2022+/clang or gcc). The Linux
  compiler needs **glibc ≥ 2.35**, the macOS compiler **macOS ≥ 13.3**.
- **Compiler source build (README:471-486):** CMake ≥ 3.27, a C++20 compiler,
  Python 3; package builds need git/cmake/C compiler. None of these were
  exercised on a second host here — only the shipped linux-x64 compiler binary
  ran (see the compiler-host row in §4).
- **The compiler does not need to run on a target.** It emits standard C for a
  target and any host-side C compiler builds it. This matches Hokka's Makefile
  (`goose --standalone --header -o build/hokka_core.c core/hokka.goose`, then
  host `cc` builds the C). One Linux x64 compiler invocation produced the
  16.7 MB, 119,646-line `hokka_core.c` used for every target below.

### 2.2 Generated C and runtime, as emitted by v2026.5

The generated `build/hokka_core.c` (sha256
`512234cae1a14c15023ee6b42949a02ed9908aa37101ff999afef6a560700e07`) embeds
the whole Goose runtime in the same translation unit (`--standalone`). The
facts below were read from the pinned tag's runtime source (paths relative to
the Goose tree) and confirmed in the generated C.

| Area | v2026.5 behaviour | Source |
|---|---|---|
| C language | Plain C99 + `#pragma pack` + `aligned(1)` typedefs; intended for MSVC, gcc, clang, tcc | `src/runtime/runtime.h:2-3` |
| Emitted layout | Single C file; data stacks, bounds checks, varints, colour scan inline; `GS_NEED_THREADS` is 0 unless the program uses threads/queues | `src/runtime/runtime.h:1-40`, generated `hokka_core.c:111-112` |
| Hokka core config | `gs_rt_init(argc, argv, 14, 100, 0)` → **14 data stacks, 100 regions, 0 worker regions, `GS_NEED_THREADS 0`** | generated `hokka_core.c:118459` |
| Data-stack address space | `GS_STACK_RESERVE` default **2 GiB per stack**, 1 MiB guard gap, 32 TiB budget, `GS_REGION_MIN` **1 MiB**; `--stack-reserve size` accepts 64 KiB … 2^48 (`-DGS_STACK_RESERVE`) | `src/runtime/runtime.h:119-139`, `runtime_impl.h:641`, `README.md:528` |
| Reservation fallback | `gs_os_reserve` uses `mmap(MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE)` + `mprotect(PROT_NONE)` guard; `gs_reserve_region` halves `usable` on failure, down to `GS_REGION_MIN` | `src/runtime/runtime_impl.h:570-710` |
| Linux specifics | `mmap`/`mprotect`/`madvise(MADV_DONTNEED)`, `sigaltstack`/`sigaction` fault handler, `pthread_getattr_np`, `getrlimit`/`setrlimit(RLIMIT_STACK)` raise to 64 MiB, `syscall(SYS_sched_getaffinity)` when threads | `src/runtime/runtime_impl.h:451-560`, `runtime_threads.h:31-45` |
| macOS specifics | `mach-o/dyld.h`, `pthread_get_stackaddr_np`/`..._size_np`, `mmap(MAP_FIXED)` page discard | `src/runtime/runtime_os.h:13`, `runtime_impl.h:542`, `runtime_inline.h:2182` |
| Windows specifics | `_WIN32_WINNT` **must be ≥ 0x0600** or compilation stops with `#error "Goose requires Windows Vista or later"`; `VirtualAlloc/VirtualFree/VirtualProtect/VirtualQuery`; `SetThreadStackGuarantee` (direct import; looked up dynamically only under TinyCC); `_wfopen`; `MultiByteToWideChar`/`WideCharToMultiByte` with `WC_ERR_INVALID_CHARS`; `MoveFileExW` | `src/runtime/runtime.h:29-36`, `runtime_os.h:33-90`, `runtime_inline.h:1696-1707`, `runtime_inline.h:1815-1891` |
| Windows threads (only if `GS_NEED_THREADS=1`) | `SRWLOCK` + `CONDITION_VARIABLE` (`InitializeSRWLock`, `SleepConditionVariableSRW`, …), `GetTickCount64`, `CreateThread` | `src/runtime/runtime_threads.h:81-90,257,340` |
| POSIX threads (only if `GS_NEED_THREADS=1`) | `pthread_mutex_t`/`pthread_cond_t`, `pthread_create`; non-Linux `gs_os_threads` uses `sysconf(_SC_NPROCESSORS_ONLN)` | `src/runtime/runtime_threads.h` |
| Non-Apple/non-Linux POSIX path | `runtime_os.h:16` only includes `<sys/random.h>` on `__APPLE__ || __linux__`, otherwise `<unistd.h>`; random uses `getentropy(3)` with `/dev/urandom` fallback (`runtime_os.h:799-850`). Native stack-bounds detection (`gs_native_stack_init`) has only `__APPLE__` and `__linux__` branches (`runtime_impl.h:542-558`): on other POSIX systems `gs_native_lo/hi` stay 0. | `src/runtime/runtime_os.h`, `runtime_impl.h` |
| Endianness | `to_bytes`/`bytes_of`/`from_bytes` abort with `GS_E_ENDIAN` on a big-endian host: the serialization image is little-endian "as supported by every compiler target"; a big-endian port would need byte-swapping variants | `docs/design/serialization.md:70-75,234`, `src/codegen_builtins.h:1347`, `runtime.h:1267` |

Observed in the generated Hokka core: only these C leaf functions are
undefined when linking `hokka_core.c` alone:
`hokka_encoding_decode_utf8`, `hokka_encoding_lookup`, `hokka_monotonic_us`,
`hokka_measure_text_px`, `hokka_svg_{begin,finish,path,stroke}`,
`hokka_l10n_{copy,current_locale_i32,set_locale_bytes}`. That confirms the
Y8 boundary is narrow and testable with deterministic stubs.

### 2.3 Issue #246 and the experimental 32-bit fork

- **aardappel/goose issue #246, "32-bit embedded support"** (author
  `mogenson`, opened 2026-11-06T21:30:37Z, **closed 2026-11-24T17:30:08Z**).
  It proposed a `-m32` fork for 32-bit embedded/WASM targets: smaller
  `int32_t` slice/header lengths, static `.bss` stacks carved from one buffer,
  compiler-selected heterogeneous stack sizes, 32-bit codegen widths, gating
  POSIX APIs behind `GS_FREESTANDING`.
- **Maintainer response (issue comments, 2026-11-06):** "Making data stacks 'a
  few KB' has the problem that often a Goose program may have most of its data
  on stack, and the data stack size then needs to be as large as the largest
  stack which is very wasteful, esp without address space reservation... I
  personally don't think we should support 32-bit unless we can do it well."
  And: "its design was made possible specifically by having all that address
  space in 64-bit."
- **Fork:** `github.com/mogenson/goose`, branch `32bit`, single feature commit
  `cf06a4dac4582f7d8a0fdd0dd89702921d42d1cd` (2026-11-05, *before* v2026.5):
  **+1857 / −338 across 27 files** (`src/codegen*.h`, `src/runtime/runtime.h`,
  `src/runtime_inline.h`, `src/runtime/runtime_os.h`, `zephyr/*`, etc.).
  It is not merged; `mogenson/goose` was last pushed 2026-11-06.
- **v2026.5 master contains no `GS_TARGET_32`, no `PtrSize`/`m32` codegen**
  (grep of the v2026.5 tree: only unrelated 32-bit arithmetic/limb comments).
  The pinned compiler therefore has no 32-bit mode; it relies on the 64-bit
  address-space reservation design. That is a design decision to respect, not
  a bug to silently patch around.

---

## 3. Method

All work was done on the Debian 13 x86-64 host (6 vCPU, 11 GiB RAM; details
`raw/environment.txt`). Worktrees: `/home/quant/src/hokka-goosegate` (detached
`aab3e98`, Hokka core) and `/home/quant/src/goose` (v2026.5 tag clone for source
inspection).

1. **Generate the real Hokka core C.** `goose --standalone --header
   build/hokka_core.h -o build/hokka_core.c core/hokka.goose` with the pinned
   binary (7.7 s; 16,672,684 B / 119,646 lines). This exercises the Hokka HTML
   tokenizer/parser, DOM, CSS cascade/style computation, layout arithmetic,
   Scene IR, Semantic IR and resource ledger — 42 `.goose` files, 39,602 lines,
   1,594,629 bytes — not a Hello-World sample.
2. **Probe host + deterministic C leafs** (`raw/probe_main.c`,
   `raw/leaf_stubs.c`):
   - `probe_main.c` implements `main()`: `goose_init`, reads the fixture,
     `hokka_load_html(slice, 1200.0f)`, hashes the full `hokka_scene_json()`,
     `hokka_semantic_json()` and `hokka_ledger_json()` byte streams with
     FNV-1a-64, reads counts (`hokka_scene_count/dom_node_count/style_count/
     semantic_count`) and `hokka_content_height()` bits, runs 10 alternating
     viewport restyles (1200↔1199) plus two at 1200 to exercise the restyle/
     reclaim path, then prints one deterministic `PROBE ok ...` line with
     `ptr_bytes`, `sl_bytes`, `le`, counts, byte lengths, hashes,
     `measure_calls`, peak RSS (`getrusage`) and `/proc/self/status`
     `VmPeak/VmHWM/VmSize`.
   - `leaf_stubs.c` supplies fixed deterministic C implementations of the
     non-Goose leaf functions (UTF-8 label lookup/passthrough, `hokka_measure_text_px`
     width = codepoint count × font_size × fixed advance with weight/italic/
     mono factors, no-op SVG and l10n). **Real HarfBuzz/FreeType/CoreText,
     Lexbor and l10n are out of scope for this gate**; the probe isolates the
     Goose-generated core. Both FFI directions are exercised: Hokka Goose core
     calls the C leaf `hokka_measure_text_px` (4,400 calls on `welcome.html`,
     17,464 on `wikipedia_portal.html`), and the C host calls exported Goose
     functions through the generated header.
   - Fixtures: `fixtures/welcome.html` (9,852 B, sha256
     `2d095c9d…`) for every target; `fixtures/wikipedia_portal.html` (122,259 B,
     sha256 `7f57ca40…`) for 32-bit and big-endian follow-ups.
3. **Cross-compile with toolchain flags matching Hokka's core build:**
   `cc -O2 -fno-ipa-sra -w -Ibuild -c build/hokka_core.c -o core.o`, then link
   `probe_main.c + leaf_stubs.c + core.o -lm` with the same target compiler.
   Toolchains installed from Debian 13 (`gcc-*-linux-gnu` 14.2.0 cross,
   `gcc-mingw-w64` 14-win32, `qemu-user` 10.0.13). Each Linux target run is
   executed twice and required to produce identical hashes.
4. **Runs:** native for x86-64 and i686 (x86-64 kernel runs static/dynamic
   32-bit ELF natively — no QEMU); `qemu-<arch> -L /usr/<triple>` for
   aarch64/arm/riscv64/ppc/ppc64/mips. Windows binaries are cross-compiled
   PE32/PE32+ with import-table inspection; the Win95 guest test used the
   pre-existing real Windows 95B OSR2 QEMU VM at `~/win95-vm` (see
   `raw/win95_guest.md`).
5. **Judge:** `judges/goose_portability_judge.py` re-derives every status and
   hash check from `raw/` (`134 checks PASS`). It fails on an inconsistent
   status, a PASS without two rc=0 runs, a hash mismatch, or a compile-only
   claim being upgraded to runtime PASS.

### What the probe does not measure

- It includes only Goose-generated core + probe + stubs (no HarfBuzz,
  FreeType, Lexbor, png/jpeg, l10n or V8); binary sizes/RSS are for this
  composition and will grow with real leaves.
- Under `qemu-user`, `getrusage`/`/proc/self/status` describe the 64-bit QEMU
  host process (its RSS includes QEMU and its `VmPeak` reflects host mappings),
  so **RSS/VmPeak for foreign-emulated targets are host-process readings,
  not guest-exact**. Only the x86-64 and i686 runs are native process values.
- It does not exercise the serialization builtins (`to_bytes`/`bytes_from`),
  DOM mutation APIs, JS/V8, GPU, networking or threads (`GS_NEED_THREADS=0`).

---

## 4. Results — target-by-target compatibility matrix

Fixture `fixtures/welcome.html` unless stated. Full data:
`raw/gate_matrix.json`, `raw/matrix_results.json`,
`raw/matrix_results_ppc64.json`, `raw/smallstack_results.json`,
`raw/fp_results.json`.

| # | Target (requested) | Build | Runtime | Evidence / exact result |
|---|---|---|---|---|
| 1 | **Linux x86-64** | PASS | **PASS** (native) | `gcc 14.2`: compile 120.8 s, obj 2,215,584 B; probe 1,757,776 B. `scene_hash=7d9eb29ec399772a` (both runs), `sem_hash=b281181ce0199b10`, `led_hash=e4c472f98c8aede2`, `content_h_bits=451a7335`, 104 items / 220 DOM nodes / 24 styles; 4,400 leaf calls. `VmPeak=209,822,764 KiB` ≈ **200.1 GiB virtual** (100 regions × (2 GiB + 1 MiB)). |
| 2 | **Linux i386** | PASS | **FAIL** (default) → **PASS** with fix | `i686-linux-gnu-gcc`: compile 167.5 s, obj 2,215,340 B; probe 2,071,876 B, `ptr_bytes=4`, `sl_bytes=12`. Default run exits 1 in 0.02 s: `goose runtime error: cannot reserve data stack address space` (both runs). With `-DGS_STACK_RESERVE=1048576ull` (`1 MiB`) it runs both fixtures PASS; `VmPeak=210,924 KiB` (~206 MiB). Welcome hash matches baseline; **portal hash `51f05857d346b7f5` vs baseline `92e04446023d6399`** (see §5.2) — fixed by `-msse2 -mfpmath=sse` **or** `-fexcess-precision=standard`, both restore `92e04446023d6399`. |
| 3 | **Linux ARM64** | PASS | **PASS** (qemu-aarch64) | `aarch64-linux-gnu-gcc`: compile 214.3 s, obj 1,650,744 B; probe 1,448,456 B; both runs `rc=0`, `scene_hash=7d9eb…`, `sem_hash=b281…`, `led_hash=e4c4…`, same content height bytes. |
| 4 | **Linux ARM32** | PASS | **FAIL** (default) → **PASS** with fix | `arm-linux-gnueabihf-gcc`: compile 223.8 s, obj 1,347,816 B; probe 1,327,956 B; default exit 1 with same reservation error. 1 MiB reserve: PASS welcome + portal, both hashes equal baseline (`7d9eb29ec399772a`, `92e04446023d6399`). |
| 5 | **NetBSD** | BLOCKED | BLOCKED | No NetBSD cross-toolchain/sysroot or automated NetBSD VM path in this environment; not compiled/run. Static note only: non-Apple/non-Linux POSIX paths exist (`getentropy` fallback, POSIX pthreads), stack-bounds detection is Apple/Linux-only. **Never PASS.** |
| 6 | **OpenBSD** | BLOCKED | BLOCKED | Same cause: no OpenBSD cross-toolchain or automated VM image path; not compiled/run. |
| 7 | **Windows 95 i386** | **FAIL** | **FAIL** (real guest) | `i686-w64-mingw32-gcc -D_WIN32_WINNT=0x0400` fails at `build/hokka_core.c:42`: `#error "Goose requires Windows Vista or later (_WIN32_WINNT >= 0x0600)"` (rc 1). Real Windows 95B OSR2 guest: both the modern-mingw control `hello_win32.exe` and the Goose probe `GPROBE.EXE` fail before main with **Error Starting Program: "A required DLL file, MSVCRT.DLL, was not found."** (`raw/win95/run_hello.png`, `raw/win95/run_gprobe.png`). PE imports include `SetThreadStackGuarantee`, `AddVectoredExceptionHandler` alongside `MSVCRT.DLL`. |
| 8 | **Modern Windows** | PASS (compile) | **BLOCKED** (no Windows host) | `x86_64-w64-mingw32-gcc`: compile 219.2 s, obj 2,214,996 B; PE32+ probe 2,265,093 B. `i686-w64-mingw32-gcc`: compile 188.9 s, obj 2,400,948 B; PE32 probe 2,490,135 B. Both import only **`KERNEL32.dll`, `msvcrt.dll`** (`GS_NEED_THREADS=0`). No Windows 10/11 VM/host was available; MSVC path not tested; runtime is **BLOCKED**, not PASS. |
| 9 | **macOS** | NOT TESTED | BLOCKED | No macOS host or SDK. Upstream publishes `macos-arm64`/`macos-x64` compiler archives (in `SHA256SUMS`), and the runtime has `__APPLE__` branches (`mach-o/dyld.h`, `pthread_get_stackaddr_np`, `mmap MAP_FIXED`), but neither compiler nor core was run here. |
| 10 | **Big-endian PowerPC** | PASS | **PASS** (qemu-ppc64) + **FAIL→PASS** (ppc32) | 64-bit BE `powerpc64-linux-gnu-gcc`: compile 222.9 s, obj 2,462,896 B; probe 1,844,824 B; runs report `le=0`, `scene_hash=7d9eb…`, `sem_hash=b281…`, `led_hash=e4c4…` (identical to x86-64). Portal (manual run): `le=0`, `scene_hash=92e04446023d6399` identical. 32-bit BE `powerpc-linux-gnu-gcc`: default exit 1 (reservation), 1 MiB reserve PASS welcome + portal with baseline hashes. Serialization builtins remain little-endian-only (`GS_E_ENDIAN`, untested here). |
| 11 | **RISC-V 64** | PASS | **PASS** (qemu-riscv64) | `riscv64-linux-gnu-gcc`: compile 342.7 s, obj 5,512,160 B; probe 2,403,288 B; both runs `rc=0`, baseline hashes (`7d9eb…`, `b281…`, `e4c4…`). |
| 12 | **MIPS** | PASS | **FAIL** (default) → **PASS** with fix | 32-bit BE `mips-linux-gnu-gcc`: compile 254.8 s, obj 2,174,408 B; probe 1,965,056 B; default exit 1 (reservation). 1 MiB reserve PASS welcome + portal, `le=0`, both hashes equal baseline (`7d9eb…`, `92e044…`). |
| — | **Goose compiler host** | linux-x64 PASS (native `--version`/`--toolchain`, emitted C for 8 targets) | other hosts NOT TESTED | Compiler binary sha256 above; host requirements glibc ≥2.35 / macOS ≥13.3 / Win x64 only in README:444-486; source build needs CMake 3.27 + C++20 + Python3. Cross-compiling targets never needs the compiler to run there. |

Compiled binary sizes (probe + core + stubs, `-O2`):
x86-64 1.76 MB · i386 2.07 MB · aarch64 1.45 MB · arm32 1.33 MB ·
riscv64 2.40 MB · ppc64 1.84 MB · ppc32 1.96 MB · mips32 1.97 MB ·
Win x64 2.27 MB · Win i686 2.49 MB. Core object 1.35–2.47 MB
(riscv64 5.51 MB). Under 32-bit + 1 MiB reserve, native i686 `VmPeak` is
**~206 MiB** (100 × (1 MiB + 1 MiB gap) plus process) vs ~200 GiB at the
64-bit default; peak RSS for the i686 native probe is 3.8–5.2 MiB
(welcome/portal).

Determinism: every passing searchable target produced identical FNV-1a hashes
for the complete scene, semantic and ledger JSON byte streams across two runs
and across x86-64 / aarch64 / riscv64 / ppc64-BE / arm32 / ppc32-BE / mips32-BE
(portal + welcome). The only outlier is the documented x87 excess-precision
case on i686 without an FP flag (§5.4).

---

## 5. Exact compiler and runtime blockers, root causes, minimal solutions

Ordered by the four levels the brief requires (existing configuration →
upstream solution → portable runtime adaptation → upstream-compatible patch).

### 5.1 32-bit targets: default 2 GiB stack reservation exhausts the address space (Linux i386 / ARM32 / PPC32 / MIPS32)

- **Root cause (primary):** the generated Hokka core asks for `14` data stacks
  in `100` regions (`gs_rt_init(argc, argv, 14, 100, 0)`), and v2026.5's
  `gs_rt_start` reserves `GS_STACK_RESERVE + GS_STACK_GAP` = **2 GiB + 1 MiB
  per region** (`src/runtime/runtime.h:119-139`, `runtime_inline.h` /
  `runtime_impl.h` `gs_os_reserve`/`gs_reserve_region`). `mmap` with
  `MAP_NORESERVE` on a 32-bit user address space (typically ~3 GiB) cannot fit
  that; the runtime halves `usable` on failure down to `GS_REGION_MIN` (1 MiB)
  and then calls `gs_panic("cannot reserve data stack address space")`. The
  generated C itself **compiles and links cleanly** on all four 32-bit targets;
  the failure happens before `main` once `goose_init` reserves regions.
- **Existing solution (verified PASS, no patch):** `--stack-reserve` is an
  existing v2026.5 option (`min 64 KiB`, passed as `-DGS_STACK_RESERVE=<n>`).
  Recompiling the same generated C with `-DGS_STACK_RESERVE=1048576ull` makes
  all four 32-bit targets start and run both fixtures:
  `i686`, `arm32`, `ppc32-BE`, `mips32-BE` → PASS; hashes equal x86-64 for
  arm32/ppc32/mips32 on welcome and portal. Native i686 `VmPeak` drops from
  the default reservation failure to **210,924 KiB (~206 MiB)** for 100 regions.
  This is the *smallest* fix: configuration only, no compiler change, and it is
  target-independent (the compiler's offset-range guards already treat 2 GiB
  and 1 MiB the same since both are ≤2 GiB).
- **Caveats to keep in the gate:** (a) upstream does not officially support
  32-bit targets — issue #246 was closed, maintainer notes the design assumes
  64-bit address space; using `--stack-reserve` reduces capacity per stack
  (the tested fixtures, 122 KB portal included, fit in 1 MiB, but larger
  pages or DOM growth can overflow; a stack-overflow judge is needed before
  claiming 32-bit support). (b) the `--stack-reserve` value must also be
  applied by Hokka's build profile for 32-bit targets (Makefile does not pass
  it today; no code change to Goose needed). (c) `GS_STACK_BUDGET` (32 TiB) is
  still the default budget arithmetic; `--stacks`/`gs_stack_stats` should be
  used to confirm effective region counts per profile.

### 5.2 32-bit x86 FP excess precision changes layout output (i686, 1 MiB reserve)

- **Root cause (confirmed):** after the 1 MiB fix, i686 produced
  `scene_hash=51f05857d346b7f5` for `wikipedia_portal.html` while x86-64,
  aarch64, riscv64, ppc64-BE, arm32, ppc32-BE and mips32-BE all produced
  `92e04446023d6399`. The first differing byte (offset 4611, line 40 of
  `raw/scene_*.json` byte comparison) is a rect `"h": 43` (x86-64) vs
  `"h": 44` (i686); `content_h_bits`, `sem_hash` and `led_hash` are identical.
  Recompiling the same source with **`-msse2 -mfpmath=sse`** or
  **`-fexcess-precision=standard`** makes i686 match the baseline on both
  welcome (`7d9eb…`) and portal (`92e044…`) — i.e. GCC's default 32-bit x87
  extended-precision intermediate causes double rounding in layout arithmetic,
  not a Goose/64-bit-dependent semantic.
- **Minimal fix:** add `-fexcess-precision=standard` (works on plain x87,
  so also relevant to SSE-less x86 targets) or `-msse2 -mfpmath=sse` (SSE2
  targets) to the 32-bit x86 Hokka build profile; no Goose change. This is a
  direct instance of PORTABILITY's "identical pixels" requirement: the same
  Scene IR must not change with compiler FP mode.
- **Residual note:** SSE2-limited Win95 Pentium profile cannot use the SSE
  option; `-fexcess-precision=standard` works with x87. Validate all 32-bit
  compilers/flags in the gate.

### 5.3 Big-endian: core is neutral in this workload; serialization is explicitly little-endian

- **Measured:** 64-bit big-endian PowerPC (`powerpc64-linux-gnu-gcc`,
  `qemu-ppc64`, `le=0`) compiles and runs both fixtures PASS with byte-identical
  scene, semantic and ledger JSON hashes to x86-64. 32-bit BE ppc32/mips32
  likewise PASS with the 1 MiB reserve and identical hashes. Big-endian is
  therefore **not** a blocker for Hokka's Goose core as exercised here.
- **Exact source constraint:** the serialization builtins `to_bytes` /
  `bytes_of` / `from_bytes` deliberately check the host and abort with
  `GS_E_ENDIAN` on a big-endian host because the image layout is little-endian
  (`docs/design/serialization.md:70-75,234`; `src/codegen_builtins.h:1347`;
  `gs_is_le()` at `runtime.h:1267`). Hokka core does not call these builtins in
  this probe. A big-endian port that later uses serialization needs either a
  documented restriction or byte-swapping variants (upstream design work, no
  evidence for a fork now).

### 5.4 Windows 95: source gate + CRT/toolchain gate (two separate blockers)

1. **Compile-time gate in Goose runtime (upstream code):** `runtime.h:29-36`
   sets `_WIN32_WINNT` to `0x0600` if undefined and emits
   `#error "Goose requires Windows Vista or later (_WIN32_WINNT >= 0x0600)"`
   for anything smaller. Observed with `i686-w64-mingw32-gcc
   -D_WIN32_WINNT=0x0400`: FAIL at `build/hokka_core.c:42`. The single
   `_WIN32_WINNT` gate is unconditional even though Hokka's core has
   `GS_NEED_THREADS=0`.
2. **Modern mingw-w64 CRT/runtime imports cannot run on Win95 (measured):**
   with the gate bypassed by modern headers (`_WIN32_WINNT >= 0x0600`
   default), both PE32 binaries import `KERNEL32.dll` and `msvcrt.dll`.
   In the real Windows 95B OSR2 guest, both the control `hello_win32.exe` and
   the Goose probe `GPROBE.EXE` fail before `main`:
   **"Error Starting Program: A required DLL file, MSVCRT.DLL, was not
   found."** `KERNEL32.dll` import list also includes Vista/XP-era
   `SetThreadStackGuarantee` (direct call in Goose runtime;
   `runtime_inline.h:1696-1707` looks it up dynamically only under TinyCC) and
   `AddVectoredExceptionHandler` (contributed by modern mingw-w64 CRT/SEH
   startup). So Win95 requires (a) a Win9x-capable toolchain/CRT (per #151:
   old MinGW/OpenWatcom/clang+custom CRT) and (b) an upstream or owner-approved
   old-Win32 runtime branch (conditional `CriticalSection` instead of SRWLOCK,
   `GetTickCount` instead of `GetTickCount64` when threads are present,
   `SetThreadStackGuarantee` best-effort/`GetProcAddress`, ANSI `*A` path
   fallbacks instead of `_wfopen`/`W` APIs, no `WC_ERR_INVALID_CHARS`).
   **Do not hand-patch generated C** (#150 rule). Until that lands, Win95 is
   FAIL/BLOCKED — not a Hokka toolchain knob.
- **Nuance to #150's inventory:** the Hokka core standalone C has
  `GS_NEED_THREADS 0`, so `SRWLOCK`, `CONDITION_VARIABLE`, `CreateThread`
  and `GetTickCount64` are *not* in its PE imports today; the runtime's
  `#error` gate, `_wfopen`/wide APIs and `SetThreadStackGuarantee` are the
  actual Windows-95 blockers in the current binary. `GetTickCount64`/SRWLOCK
  become blockers as soon as Goose threads/queues are used
  (`GS_NEED_THREADS=1`, `runtime_threads.h:81-90,340`).

### 5.5 NetBSD / OpenBSD: static picture, runtime BLOCKED

- **Status:** BLOCKED (no BSD cross-toolchain/sysroot and no automated BSD
  guest run in this environment; OpenBSD/NetBSD release images are install
  ISOs, not runnable cloud images in the available time; no PASS claimed).
- **What the source already supports and where the risk lies (read-only):**
  - Generic POSIX paths exist: `runtime_os.h` falls back to `<unistd.h>` and
    `getentropy(3)` with `/dev/urandom` fallback when not Apple/Linux
    (`runtime_os.h:16,799-850`), threads use standard pthread mutex/cond
    (`runtime_threads.h`), `gs_os_threads` uses `sysconf(_SC_NPROCESSORS_ONLN)`
    on non-Linux.
  - Linux-specific pieces are guarded or avoided: `pthread_getattr_np` is
    declared only `#ifdef __linux__` (`runtime_impl.h:521`); `sys/resource.h`
    stack raising is Linux-only; `sys/syscall.h` sched affinity is Linux-only.
  - `gs_native_stack_init` only knows `__APPLE__` and `__linux__`
    (`runtime_impl.h:542-558`); on other POSIX systems stack bounds remain 0
    (safe fallback path, but overflow diagnostics/guards need a BSD run to
    verify).
  - macOS `mach-o/dyld.h` and `mmap(MAP_FIXED)` discard are guarded by
    `__APPLE__`; NetBSD/OpenBSD should take the `mmap(MAP_NORESERVE)` +
    `madvise(MADV_DONTNEED)` path. No NetBSD/OpenBSD compilation was run, so
    this is a hypothesis for the gate, not a PASS.
- **Minimal next step:** a NetBSD/OpenBSD sysroot or VM with a C compiler,
  then run the same `probe_main.c` recipe; per §12.1b/Q46 this remains
  BLOCKED until a native/guest record exists.

### 5.6 macOS: BLOCKED

No macOS host/SDK here. The pinned release does ship `macos-arm64` and
`macos-x64` compiler archives and the runtime has explicit `__APPLE__`
branches (`pthread_get_stackaddr_np`/size, `mmap(MAP_FIXED)` page discard,
`mach-o/dyld.h`, `sys/random.h`), but none was executed. Mark NOT TESTED /
BLOCKED, never PASS.

### 5.7 Compiler host portability

- Only **Linux x64** was verified as a compiler host here (`goose --version`,
  `goose toolchain`, generated 16.7 MB C in 7.7 s). The other published hosts
  (Windows x64, macOS arm64/x64) are NOT TESTED; no 32-bit or BSD compiler
  host binary is published in the pinned release, and building the compiler
  from source has harder requirements (CMake 3.27, C++20, Python 3).
- The gate does **not need** the compiler on every target: cross-compilation
  from one host compiler to 10 target C toolchains succeeded (all Linux
  targets + two mingw PE targets). This is the practical compiler-portability
  answer: compiler host = small supported set; generated C = portable C99
  (with the runtime caveats above).

---

## 6. Minimal solutions — summary and recommendation

1. **Existing configuration (verified):** for 32-bit Linux targets pass an
   explicit small data-stack reserve (`--stack-reserve 1M`, i.e.
   `-DGS_STACK_RESERVE=1048576ull`; raise after measuring large pages) and
   `-fexcess-precision=standard` (or `-msse2 -mfpmath=sse` where SSE2 is
   available) for x86-32. No Goose source change, no fork.
2. **Existing upstream work (for context):** issue #246's `mogenson/goose`
   `32bit` fork (+1857/−338, 27 files) shows what a real 32-bit/embedded port
   costs and offers a static-stack alternative; it was closed as not planned
   upstream and is older than v2026.5. It is not required for the tested
   32-bit Linux runs, and adopting it is an owner-level decision, not a
   portability gate prerequisite.
3. **Minimal portable runtime adaptations (upstream proposals, not applied):**
   - Small upstream-compatible patch proposal for old Win32: guard
     `SetThreadStackGuarantee` via `GetProcAddress` (as the TinyCC path
     already does), add `_WIN32_WINNT < 0x0600` fallbacks for
     `_wfopen`/wide paths and thread primitives; a generic-POSIX branch is
     mostly present but needs a NetBSD/OpenBSD compile/run record and a
     stack-bounds detection fallback.
   - Big-endian: keep the serialization `GS_E_ENDIAN` abort documented or add
     byte-swapped image variants upstream; no change needed for the rendering
     core.
4. **Fork policy:** do not fork Goose for this gate. The only measured blockers
   are fixed by existing compiler configuration options (1) or by an upstream
   runtime/toolchain decision (Win95, BSD verification) that belongs to the
   maintainer; issue #246's upstream position already documents why 32-bit is
   not an upstream promise.

---

## 7. Goose-first, C-at-the-boundary — evaluation

**Principle tested:** "Keep Hokka-owned engine logic in Goose where practical;
retain mature external libraries and minimal platform/FFI bindings in C or
C++; do not migrate working C implementations merely for language uniformity."

What the evidence supports:

- **Goose core is genuinely portable C emission:** 42 Goose files (39,602
  lines) compiled unchanged on 8 Linux/architecture C toolchains + 2 mingw PE
  toolchains, including 64-bit little-endian, 64-bit big-endian, and (with
  the two documented config flags) 32-bit little/big-endian, with identical
  Scene/Semantic/Ledger output hashes for every passing target. The Goose/
  Hokka FFI boundary is narrow: the core calls only 11 C leaf functions in
  this build (2 in the original Hokka core: `hokka_monotonic_us`,
  `hokka_measure_text_px`; 9 via stdlib/os leaves), and both directions work.
- **But Goose is not uniformly "more portable" than C at every target:**
  - Win95 fails today **inside the Goose runtime/toolchain pair** (`#error`
    Vista gate, `SetThreadStackGuarantee`, `MSVCRT.DLL` absence), while
    Hokka's C leaf code could be built with a Win9x toolchain independently.
  - 32-bit Linux/ARM/PPC/MIPS needs a Goose-specific runtime configuration
    (`--stack-reserve`) and an x87 FP flag to preserve identical pixels;
    upstream does not test 32-bit.
  - Big-endian core works but structural serialization is little-endian-only
    by Goose design.
- **Recommendation on further C→Goose migration:** **not justified by this
  investigation.** Keep Hokka-owned engine logic already in Goose in Goose,
  keep mature leaf/platform code in C/C++ at the boundary, and require any
  proposed migration to pass this gate on its target matrix first (including
  the 32-bit reserve + FP flags and a Win95/BSD plan where relevant). Migrating
  more working C would add Goose-runtime dependencies on the very targets
  where the gate is weakest (Win95 CRT, 32-bit stacks) and yields no
  portability evidence gain. This is a recommendation; the owner decides.

---

## 8. Implications for the v0.8.0 monograph

Proposed (do not silently edit the monograph; owner decides wording):

1. **§4.3** — replace the sentence "Goose code generation and runtime/CRT
   compatibility remain open gates even if C libraries compile" with a
   measured status paragraph:
   - "`GOOSE_PORTABILITY_GATE` (evidence: `docs/research/goose-portability-0.8.0`):
     on Goose v2026.5 the Hokka core's generated C compiles on Linux x86-64,
     i386, ARM64, ARM32, RISC-V 64, PowerPC 32/64 (BE) and MIPS 32 (BE) and on
     mingw-w64 PE32/PE32+; it runs PASS on x86-64, ARM64, RISC-V 64, PPC64-BE
     and 32-bit ARM/PPC/MIPS with `--stack-reserve 1M` (the default 2 GiB
     per-stack reservation fails on 32-bit); i386 additionally needs
     `-fexcess-precision=standard` (or `-msse2 -mfpmath=sse`) to keep Scene
     JSON identical. Windows 95 fails today at the Goose runtime's Vista
     guard and at the modern-mingw CRT (`MSVCRT.DLL` not found in a real
     Win95B guest); NetBSD/OpenBSD/macOS and native Windows runtime remain
     BLOCKED."
2. **§12.1b PORTABILITY row (#149/#150):** attach this report as the
   inventory table (#150 acceptance item 1); keep the gate BLOCKED for
   NetBSD/OpenBSD/Win95/macOS (never PASS) and add the measured Linux column.
   Note the runtime inventory corrections from §5.4 (Hokka's standalone core
   has `GS_NEED_THREADS=0`, so SRWLOCK/GetTickCount64 are not in today's PE
   imports; `_WIN32_WINNT`/`SetThreadStackGuarantee` are).
3. **§14 Q46:** partially answered — update to state Linux 32/64 and
   big-endian results, the exact Win95 blockers (runtime Vista gate + CRT
   `MSVCRT.DLL` + toolchain needed), and the still-open BSD/macOS question.
4. **§12.1c / TEXT_GEOMETRY:** the FP-mode finding (§5.2) strengthens the
   PAINT_TRACE/identical-pixels gate: compiler FP flags (x87 excess precision)
   are part of the per-platform evidence, not just engine code.
5. **Issues:** link this report in #150/#149/#151; the upstream issue/PR
   proposal text in §5.4 remains for owner filing (not filed by this
   investigation).

---

## 9. Limitations / what remains BLOCKED or NOT TESTED

| Item | State | Reason |
|---|---|---|
| NetBSD, OpenBSD runtime | BLOCKED | no BSD cross-toolchain/sysroot and no automated BSD guest path (the official OpenBSD images are interactive install ISOs; no cloud image run was attempted here); no compile/run. |
| macOS compile/runtime | NOT TESTED / BLOCKED | no macOS host/SDK; `__APPLE__` paths read only. |
| Modern Windows runtime | BLOCKED | no Windows 10/11 host/VM; only cross-compile + PE import inspection; not Wine-tested (Wine is not Windows). MSVC toolchain not tested (mingw only). |
| Windows 95 | FAIL (measured) | Vista `#error` compile gate; real Win95B guest rejects modern-mingw PE32 (`MSVCRT.DLL` missing) and `hello_win32.exe` control also fails. |
| Goose compiler on Windows/macOS hosts | NOT TESTED | only linux-x64 compiler binary ran. |
| Real leaves (HarfBuzz/CoreText, Lexbor, l10n, V8, image codecs) | excluded | deterministic stubs in probe; memory/size figures are core+probe only. |
| Serialization (`to_bytes`/`bytes_from`) on BE | NOT TESTED | core probe does not call those builtins; source says `GS_E_ENDIAN` abort. |
| Threads/queues (`GS_NEED_THREADS=1`) | NOT TESTED | Hokka core standalone has `GS_NEED_THREADS=0`. |
| Full `make test`/WPT/real-site on targets | not run | this is a portability gate investigation, not a browser acceptance run. |
| Large pages / stack-overflow stress at 1 MiB reserve | open | 122 KB portal fits; bounds/overflow behavior on bigger documents must be measured before claiming 32-bit support; stack-overflow judge needed. |
| Wine/subsystems | not used | would be a compatibility proxy, not Windows evidence. |

---

## 10. Reproduction and artifacts

- Raw JSON/logs: `raw/matrix_results.json`, `raw/matrix_results_ppc64.json`,
  `raw/smallstack_results.json`, `raw/fp_results.json`,
  `raw/gate_matrix.json`, `raw/environment.txt`, `raw/logs/`,
  `raw/manual_x86_64_portal.txt`, `raw/manual_ppc64_portal.txt`,
  `raw/win95_guest.md`, `raw/win95/*.png`.
- Harness sources: `raw/probe_main.c`, `raw/leaf_stubs.c`,
  `raw/run_matrix.py`, `raw/run_smallstack.py`, `raw/run_fp_tests.py`.
- Judge: `python3 judges/goose_portability_judge.py` (defaults to
  `docs/research/goose-portability-0.8.0/raw`) — `134 checks PASS`.
- Step-by-step reproduction commands and package list: `REPRODUCE.md`.

*All numeric claims above are backed by the raw logs and re-checked by the
judge; a target without a run is marked BLOCKED/NOT TESTED and never PASS.
Nothing in production code or the monograph was modified by this
investigation.*
