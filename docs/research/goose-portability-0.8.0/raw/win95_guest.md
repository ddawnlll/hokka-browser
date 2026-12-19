# Windows 95 OSR2 guest check (2026-12-19 UTC)

VM: existing persistent QEMU i386 guest at `~/win95-vm` (Windows 95B 4.00.1111
OSR2, 128 MB RAM, `-icount auto`, TCG, `-nic none`, boot from the
`icount-baseline` snapshot; CPU profile at test time: `qemu32,+mmx,+sse,+sse2,+fxsr,+cmov`).

Transfer path: xorriso ISO9660+Joliet ISO mounted at runtime over QMP
(`vm.sh cd-insert`) on the primary-slave CD (drive `D:` in Windows).

## Test 1 — control: modern mingw-w64 C hello (`hello_win32.exe`)

Built with `i686-w64-mingw32-gcc -O2 hello.c -o hello_win32.exe` (PE32,
229,817 bytes; prints `sizeof(void*)`).

Guest DOS prompt: `dir D:` listed `hello_win32.exe`; running
`D:\hello_win32.exe` produced the **Error Starting Program** dialog:

> A required DLL file, MSVCRT.DLL, was not found.

Screenshot: `raw/win95/run_hello.png`.

Result: **FAIL** — a current mingw-w64 PE32 C hello cannot start on this
Windows 95 OSR2 guest because MSVCRT.DLL is absent.

## Test 2 — Goose-generated Hokka core probe (`GPROBE.EXE`)

`GPROBE.EXE` is `probe_windows_i686.exe` (`i686-w64-mingw32-gcc -O2 -w -Ibuild
probe_main.c leaf_stubs.c hokka_core_windows_i686.o -lm`, PE32, 2,490,135
bytes; `objdump -p` imports `KERNEL32.dll` and `msvcrt.dll`, including
`SetThreadStackGuarantee` and `AddVectoredExceptionHandler`).

Guest: running `D:\GPROBE.EXE` at the MS-DOS prompt produced the same dialog:

> A required DLL file, MSVCRT.DLL, was not found.

Screenshot: `raw/win95/run_gprobe.png`.

Result: **FAIL** at the PE loader/CRT before any Goose-generated code runs.

## Separate compile check

`i686-w64-mingw32-gcc -D_WIN32_WINNT=0x0400 -O2 -w -Ibuild -c
build/hokka_core.c` fails in the Goose runtime preprocessor guard (see
`matrix_results.json` → `win95_compile_probe`):

```
build/hokka_core.c:42:2: error: #error "Goose requires Windows Vista or later (_WIN32_WINNT >= 0x0600)"
```

Guest state was restored afterwards (dialog dismissed, original
`iso/transfer.iso` re-inserted).
