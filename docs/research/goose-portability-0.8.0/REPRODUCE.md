# Reproduce — Goose Portability Gate (Hokka v0.8.0)

Host used: Debian 13 x86-64 (see `raw/environment.txt`), 6 vCPU. All commands
are as run; scratch worktree paths were `/home/quant/src/hokka-goosegate`
(Hokka base `aab3e98cbd101a5f7fcec2f1903a3a07fec28cfa`) and
`/home/quant/.hermes/profiles/hokka/cache/scratch/goosegate` (`$S`).

## 1. Packages (Debian 13, root/sudo)

```sh
sudo apt-get install -y --no-install-recommends \
  qemu-user gcc-i686-linux-gnu gcc-aarch64-linux-gnu gcc-arm-linux-gnueabihf \
  gcc-riscv64-linux-gnu gcc-powerpc-linux-gnu gcc-powerpc64-linux-gnu \
  gcc-mips-linux-gnu gcc-mingw-w64-x86-64 \
  libc6-dev-i386-cross libc6-dev-arm64-cross libc6-dev-armhf-cross \
  libc6-dev-riscv64-cross libc6-dev-powerpc-cross libc6-dev-ppc64-cross \
  libc6-dev-mips-cross
# (i686-w64-mingw32-gcc was already present as gcc-mingw-w64-i686)
```

Goose v2026.5 is the Hokka-pinned compiler installed by
`scripts/install-goose.sh` into `.toolchain/goose-v2026.5/`; its binary sha256
is `5b70aa8b6304ce4625af89f3038a5b1e85007dd284de13238ae2bae6d1d48b59`,
`goose --version` prints `goose v2026.5 (runtime e5a0f153665a)`.

## 2. Generate the Hokka Goose core C (base `aab3e98`)

```sh
cd /home/quant/src/hokka-browser
git worktree add --detach /home/quant/src/hokka-goosegate aab3e98
ln -sfn /home/quant/src/hokka-browser/.toolchain /home/quant/src/hokka-goosegate/.toolchain
cd /home/quant/src/hokka-goosegate && mkdir -p build
G="$(./scripts/install-goose.sh)"
"$G" --standalone --header build/hokka_core.h -o build/hokka_core.c core/hokka.goose
sha256sum build/hokka_core.c   # 512234cae1a14c15023ee6b42949a02ed9908aa37101ff999afef6a560700e07
```

Pinned facts: 16,672,684 B / 119,646 lines generated C; core has 42 `.goose`
files, 39,602 lines; `gs_rt_init(argc, argv, 14, 100, 0)` (14 stacks, 100
regions, 0 worker regions); `GS_NEED_THREADS 0`.

## 3. Probe host + stubs

`raw/probe_main.c` links against the generated header and exercises actual
Hokka core exports (`hokka_load_html`, `hokka_scene_json`,
`hokka_semantic_json`, `hokka_ledger_json`, `hokka_recompute_and_layout`).
`raw/leaf_stubs.c` provides deterministic C leaves (UTF-8 passthrough,
`hokka_measure_text_px` codepoint-width formula, SVG/l10n no-ops).

## 4. Default-config matrix (12 targets)

For each target compiler `$CC` (as in `raw/run_matrix.py`):

```sh
$CC -O2 -fno-ipa-sra -w -Ibuild -c build/hokka_core.c -o core_$name.o
$CC -O2 -w -Ibuild probe_main.c leaf_stubs.c core_$name.o -lm -o probe_$name
```

Run (twice; identical hashes expected):

- x86-64 and i686: `./probe_$name fixtures/welcome.html` (native)
- aarch64/arm/riscv64/ppc/ppc64/mips: `qemu-<arch> -L /usr/<triple> ./probe_$name fixtures/welcome.html`
- Windows x64/i686: cross-compile PE, then `*-objdump -p` for DLL imports (no Windows host here)

The driver scripts `raw/run_matrix.py` (Linux + mingw matrix, 2 workers) and
`raw/run_smallstack.py` / `raw/run_fp_tests.py` contain the exact commands and
write `raw/*.json`. They used absolute scratch paths; replace `S`/`W` at the
top if re-running elsewhere.

Key results to reproduce: `linux_x86_64`, `linux_aarch64`, `linux_riscv64`,
`linux_ppc64_be` PASS (welcome `scene_hash=7d9eb29ec399772a`); the four 32-bit
Linux targets compile+link but exit 1 `goose runtime error: cannot reserve data
stack address space` (`default` status FAIL_RUNTIME in `matrix_results.json`);
Win95 compile probe fails `#error "Goose requires Windows Vista or later
(_WIN32_WINNT >= 0x0600)"`.

## 5. 32-bit minimal-solution runs (1 MiB reserve)

```sh
RESERVE=1M python3 raw/run_smallstack.py     # adds -DGS_STACK_RESERVE=1048576ull
```

- i686, arm32, ppc32-BE, mips32-BE → PASS on `welcome.html` **and**
  `wikipedia_portal.html`.
- i686 portal `scene_hash=51f05857d346b7f5` differs from baseline
  `92e04446023d6399` (first diff: rect `h` 43 vs 44); arm32/ppc32/mips32 match
  baseline on both fixtures.

## 6. i686 FP-flag follow-up

Compile the i686 core with either flag plus 1 MiB reserve, link probe with the
same flags:

```sh
i686-linux-gnu-gcc -O2 -fno-ipa-sra -w -msse2 -mfpmath=sse \
  -DGS_STACK_RESERVE=1048576ull -Ibuild -c build/hokka_core.c -o core_i686_sse2.o
i686-linux-gnu-gcc -O2 -w -msse2 -mfpmath=sse -DGS_STACK_RESERVE=1048576ull \
  -Ibuild probe_main.c leaf_stubs.c core_i686_sse2.o -lm -o probe_i686_sse2
./probe_i686_sse2 fixtures/wikipedia_portal.html   # scene_hash=92e04446023d6399
# same with -fexcess-precision=standard (x87, no SSE2) gives the same hash
```

## 7. Windows 95 guest check (real Windows 95B OSR2 VM)

The persistent headless guest used here lives outside the repo at
`~/win95-vm` (see its README): Windows 95B 4.00.1111 OSR2, 128 MB, QEMU
i386 `-icount auto`, TCG, `-nic none`, VNC `127.0.0.1:5910`, QMP unix socket.
Host→guest transfer is a generated ISO9660+Joliet CD mounted over QMP.

```sh
S=<scratch>
# control: modern mingw-w64 C hello
i686-w64-mingw32-gcc -O2 hello.c -o $S/out/hello_win32.exe
WIN95_TRANSFER_ISO=$S/win95/our_transfer.iso \
  ~/win95-vm/bin/make-transfer-iso.sh $S/out/hello_win32.exe
~/win95-vm/bin/vm.sh cd-insert $S/win95/our_transfer.iso
python3 ~/win95-vm/bin/mcp_drive.py typeq "D:\\hello_win32.exe"
python3 ~/win95-vm/bin/mcp_drive.py key Enter
python3 ~/win95-vm/bin/mcp_drive.py shot $S/win95/run_hello.png --ocr
# Goose probe (rename to DOS 8.3 GPROBE.EXE on the ISO)
cp $S/out/probe_windows_i686.exe $S/win95/GPROBE.EXE
# ... build ISO, cd-insert, run `D:\GPROBE.EXE`, screenshot run_gprobe.png
```

Observed in the guest for **both** binaries: **Error Starting Program: "A
required DLL file, MSVCRT.DLL, was not found."** Guest state was restored
afterwards (dialog dismissed, original `iso/transfer.iso` re-inserted). The
modern PE import table is `KERNEL32.dll` + `msvcrt.dll`, including
`SetThreadStackGuarantee`, `AddVectoredExceptionHandler`.

## 8. Judge

```sh
python3 judges/goose_portability_judge.py \
  docs/research/goose-portability-0.8.0/raw
# expects: GOOSE-PORTABILITY: 134 checks PASS
```

## 9. Notes / non-goals

- Real HarfBuzz/CoreText, Lexbor, l10n, V8 and image codecs are replaced by
  deterministic stubs; sizes/RSS are core+probe only.
- Under `qemu-user`, `getrusage`/`VmPeak` describe the QEMU host process;
  only native x86-64 and i686 values are process-exact.
- NetBSD/OpenBSD/macOS run and native Windows runtime were not executed and
  are marked BLOCKED/NOT TESTED in `gate_matrix.json`.
- No production code, generated C, or monograph text is hand-patched in this
  investigation.
