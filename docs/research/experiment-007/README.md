# Experiment 007 — Minimal Toolchain

**Status: cproc blocked; performance and native rendering acceptance incomplete.**
Tested on native Apple Silicon using committed Hokka source `1abcab848d2bf3377ff8d2bba6a57280779b403b`. The original worktree had uncommitted changes; none were included. See [versions and hashes](environment.log). No Hokka runtime, shell, V8, or dependency source was changed.

## Answers

1. **Does Hokka compile with cproc?** No, not with cproc `d1c53dd` and QBE 1.3 on this SDK, even with the experimental target-routing patch.
2. **Does it render correctly?** Not testable with cproc: there is no core object to link. The conventional binaries' native rendering is not established by an object compile.
3. **Which compiles fastest?** No three-way comparison: cproc failed. Do not count failed invocations as compile timings.
4. **Which produces the fastest browser?** Not measured.
5. **Which consumes the least memory?** No browser comparison. Compiler process measurements are a different metric.
6. **Should cproc be the default?** No. The tested toolchain cannot compile the unchanged core and the routing patch does not implement the Darwin frontend ABI.

## Reproduce the blockers

In a clean worktree at the tested Hokka SHA, use the repo's pinned compiler and generate the common input once:

```sh
mkdir -p build
GOOSE=$(./scripts/install-goose.sh)
/usr/bin/time -lp "$GOOSE" --standalone --header build/hokka_core.h.new \
  -o build/hokka_core.c.new core/hokka.goose
mv build/hokka_core.c.new build/hokka_core.c
mv build/hokka_core.h.new build/hokka_core.h
touch build/hokka_core.stamp
shasum -a 256 build/hokka_core.c build/hokka_core.h
```

Generation took 0.77 s wall, 0.71 s user, 0.05 s system, and 383,156,224 bytes maximum RSS ([log](goose-time.log)).

Build cproc locally; do not install it as the system C compiler:

```sh
patch_file="$PWD/docs/research/experiment-007/cproc-arm64-apple.patch"
git clone https://github.com/michaelforney/cproc.git /tmp/hokka-007-cproc
git -C /tmp/hokka-007-cproc checkout --detach d1c53ddf56571573a7025324c8dd5c6d547a4d1f
(
  cd /tmp/hokka-007-cproc
  git apply "$patch_file"
  ./configure --host=aarch64-apple-darwin25.1.0 --target=aarch64-apple-darwin25.1.0 \
    --with-cpp='/usr/bin/clang -E' --with-qbe=/opt/homebrew/bin/qbe CC=/usr/bin/clang
  make -j4
)
cproc=/tmp/hokka-007-cproc/cproc
export SDKROOT=$(xcrun --show-sdk-path)
"$cproc" -v -c build/hokka_core.c -o build/cproc.o
```

The upstream `configure` expects `aarch64-*`, not the native Clang spelling `arm64-*`. With the alias, the [three-line patch](cproc-arm64-apple.patch) directs only QBE to `arm64_apple`. Clang builds cproc itself and preprocesses candidate C (`clang -E`); the candidate's code generation is cproc → QBE → Apple assembler, not Clang. A header-free scalar probe emits ARM64 Mach-O, but the full core [fails](cproc-build.log) at the SDK's `sys/cdefs.h:1068` (`Unsupported architecture`), followed by further SDK/frontend errors.

```sh
printf 'int core_probe(int x) { return x + 1; }\n' > build/cproc-probe.c
printf '#include <stddef.h>\n' > build/cproc-sdk-probe.c
printf '_Atomic int counter;\n' > build/cproc-atomic-probe.c
printf 'unsigned long va_list_size(void) { return sizeof(__builtin_va_list); }\n' > build/cproc-va-probe.c
for probe in probe sdk-probe atomic-probe va-probe; do
  "$cproc" -c "build/cproc-$probe.c" -o "build/cproc-$probe.o"
  echo "status=$?"
done
file build/cproc-probe.o
"$cproc" -S build/cproc-va-probe.c -o -
printf '_Static_assert(sizeof(__builtin_va_list) == 8, "Darwin arm64 va_list");\n' \
  | /usr/bin/clang -x c -fsyntax-only -
```

The one-header probe fails in Clang's resource headers at `__stddef_ptrdiff_t.h:18`; the `_Atomic` probe is explicitly rejected. `va_list_size` emits `mov x0, #32`, whereas the Apple Clang 8-byte assertion passes ([probe log](cproc-probes.log)). Thus target routing alone does not supply SDK compatibility or the Darwin variadic ABI. For diagnosis only, setting `-D__arm64__ -D__arm64` exposes the missing ptrdiff declaration ([log](cproc-sdk-macros.log)); `/usr/bin/clang -E build/hokka_core.c | /tmp/hokka-007-cproc/cproc-qbe -t aarch64 -` instead fails parsing a declaration in `_stdio.h` ([log](cproc-native-preprocessing.log)). Neither diagnostic changed Hokka or generated C. No conclusion about correct volatile accesses, alignment, or threading can be drawn from the trivial successful probe.

## Conventional compiler measurement scope

`bash docs/research/experiment-007/compile.sh` runs ten serial attempts per compiler/configuration on the same generated translation unit, removing only the previous object. Both use the explicit installed Xcode SDK: GCC's baked-in Command Line Tools SDK path failed to provide `stdint.h` ([initial log](gcc-default-sdk-failure.log)). Default has no optimization flag; release follows the tested Hokka Makefile (`-O2`, plus `-fno-ipa-sra` for GCC). Raw Darwin `time -lp` records report wall, user/sys, maximum RSS and footprint; those are measurements of the timed tool invocation, not whole-host or browser peaks. This measures a generated-core object compile only, not a clean whole build or a Make-driven incremental rebuild.

## Missing evidence

- **BLOCKED for cproc:** static library, native/CLI linking, V8 runtime interoperability, complete correctness/regression/WPT runs, and all browser workload measurements and screenshots.
- **Not verified for conventional compilers in this checkpoint:** clean full-core/archive and incremental/link distributions, native launch, regression and WPT runs, screenshot pixel parity, and the requested native parsing, cascade, layout, scene, first-frame, scroll, memory and CPU/GPU comparison across all seven fixtures.
- No winner or production toolchain change is proposed.
