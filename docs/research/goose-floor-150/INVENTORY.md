# #150 — Goose runtime OS-call inventory

**Issue:** #150 (child of #149, monograph §4.3) · **Date:** 2026-12-08
**Source:** `build/hokka_core.c` generated from Goose `v2026.5`
(`toolchain/goose-version.txt`, `scripts/install-goose.sh`). Line numbers are
from that generated file on branch `feat/hokka-backend-143` @ `79d4767`.
Generated C is never hand-patched (per #150 scope §3) — this table is the
upstream input.

## 1. Hard gate: _WIN32_WINNT >= Vista

`build/hokka_core.c:38-44`

```c
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#elif _WIN32_WINNT < 0x0600
#error "Goose requires Windows Vista or later (_WIN32_WINNT >= 0x0600)"
#endif
#endif
```

Comment at L36-37 names the reason: SRW locks, condition variables and
`GetTickCount64` require Windows Vista. This is a compile-time `#error`, not a
runtime probe, so even a win-x86 build cannot start below Vista (#151 floor).

## 2. Windows branch — every OS call

| Call / type | Min Windows | Line(s) | Notes |
|---|---|---|---|
| `windows.h`, `io.h`, `fcntl.h` | — | 1619-1621 | Guarded by `#ifdef _WIN32` |
| `WriteFile`, `GetStdHandle`, `ExitProcess` | 95 | 1638-1639, 1667-1675 | Fault-handler error path only |
| `VirtualAlloc` (commit / reserve) | 95 | 1660, 1715 | Stack-region commit-on-fault |
| `VirtualFree` (release / decommit) | 95 | 1719, 1997 | `MEM_RELEASE`, `MEM_DECOMMIT` |
| `AddVectoredExceptionHandler` / `RemoveVectoredExceptionHandler` | XP | 1691, 1729-1733 | `SetThreadStackGuarantee` / `RemoveVectoredExceptionHandler` looked up via `GetProcAddress` for TinyCC only (1701-1705, 1729) |
| `GetSystemInfo` | 95 | 1684, 3302 | Page size, processor count |
| `GetProcessAffinityMask` | 95 (98?) | 3296 | `gs_os_threads` |
| `Sleep` | 95 | 1745, 5577, + `gs_os_sleep_ms` | Park / replace retry / sleep |
| `InterlockedExchange`, `InterlockedCompareExchangePointer`, `InterlockedIncrement64` | 95/XP? | 1742, 6308-6314, 6383 | `InterlockedIncrement64` is XP+ (Win2K lacks it); used only in entropy fallback counter |
| `SRWLOCK` + `InitializeSRWLock` / `AcquireSRWLockExclusive` / `ReleaseSRWLockExclusive` | **Vista** | 3358-3364 | Primary blocker; `GS_NEED_THREADS` only (L3354) |
| `CONDITION_VARIABLE` + `InitializeConditionVariable` / `SleepConditionVariableSRW` / `WakeConditionVariable` / `WakeAllConditionVariable` | **Vista** | 3359, 3365-3368, 3633 | Queue deadline wait; `gs_cond_wait_until` |
| `CreateThread`, `CloseHandle` | 95 | 3534-3538 | `STACK_SIZE_PARAM_IS_A_RESERVATION` (XP+ flag; Win9x ignores unknown? needs check) |
| `GetTickCount64` | **Vista** | 3617 | `gs_qclock_ns` monotonic clock; fallback `GetTickCount` exists since Win95 |
| `QueryPerformanceFrequency` / `QueryPerformanceCounter` | 95 | `gs_os_clock_ns` | Monotonic clock (POSIX: `clock_gettime`) |
| `GetSystemTimeAsFileTime` | 95 | `gs_os_time_ns` | Wall clock |
| `_setmode`, `_O_BINARY` | — (CRT) | 2967-2969 | stdin/stdout/stderr binary mode |
| `_wfopen` + `MultiByteToWideChar` / `WideCharToMultiByte` (UTF-16 path conversion) | 95/98 | 5520, 5539, 5555-5557, `gs_os_native` | UTF-8 internal, UTF-16 native; `WC_ERR_INVALID_CHARS` (0x80) guarded at 5524 |
| `MoveFileExW` (`MOVEFILE_REPLACE_EXISTING` \| `MOVEFILE_WRITE_THROUGH`), `GetFileAttributesW` | 98/XP? | 5572-5577 | Atomic-replace retry loop; `MOVEFILE_WRITE_THROUGH` is XP+ |
| `FindFirstFileW` / `FindNextFileW` / `FindClose`, `WIN32_FIND_DATAW` | 95 | `gs_os_list_dir` | Wide directory listing |
| `CreateFileW` / `WriteFile` (atomic write) | 95 | 5747-5752 | `gs_os_write_file_atomic` |
| `RemoveDirectoryW` | 95 | `gs_os_remove_dir` | POSIX: `rmdir` |
| `GetEnvironmentVariableW` | 95 | `gs_os_getenv` | UTF-16 env |
| `GetModuleFileNameW` | 95 (98?) | `gs_os_resource_native` | resource_dir; POSIX: `_NSGetExecutablePath` (macOS) / `/proc/self/exe` (Linux) / **0 elsewhere** |
| `GetModuleHandleW` / `LoadLibraryExW`, `LoadLibraryW`, `GetProcAddress` | 95 | 6151-6170, `gs_os_system_proc` | Dynamic externs; `LOAD_LIBRARY_SEARCH_SYSTEM32` (Win8+) avoided — absolute System32 load via `gs_os_system_proc` |
| `MultiByteToWideChar(CP_ACP, ...)` argv conversion | 95 | `gs_os_arg` | ANSI argv → UTF-8 |
| `ProcessPrng` (bcryptprimitives.dll, Win10+) else `SystemFunction036` (advapi32) | Win10 / 95 | 6290-6332 | Entropy; already probed, no hard import |
| `InterlockedIncrement64` | XP | entropy fallback | See above |

### Windows floor summary

- **Vista+ hard requirement** comes from exactly three APIs: `SRWLOCK`
  (mutex), `CONDITION_VARIABLE` (condvar), `GetTickCount64` (clock).
- Everything else is Win95/98/XP-era, and most already degrades by probing
  (`SystemFunction036` fallback, TinyCC `GetProcAddress` lookups).
- Hokka's own `host/net_broker.c` also uses `SRWLOCK` (override lock) — same
  Vista+ floor, separate from Goose.

## 3. POSIX branch — platform calls and OS-specific branches

The POSIX branch is the **generic fallback**: `#else /* posix */` at L1751.
OS-specific sub-branches exist only where an OS has a strictly better way.

| Call / branch | Scope | Line(s) | Notes |
|---|---|---|---|
| `mmap` / `munmap` / `mprotect` (`MAP_PRIVATE`\|`MAP_ANONYMOUS`, `PROT_NONE` guard gap), `madvise` (`MADV_NOHUGEPAGE` if defined) | generic POSIX | 1883-1901, `gs_release_region` | Region reserve; `MAP_NORESERVE` optional (guarded) |
| `sigaction` (`SIGSEGV`, `SIGBUS` if defined) + `sigaltstack` | generic POSIX | 1810-1828 | Fault handler; `SIGBUS` guarded |
| `sysconf(_SC_PAGESIZE/_SC_NPROCESSORS_ONLN)` | generic POSIX | 1801, 3321 | Portable |
| `pthread_*` (mutex, cond, create/detach, attr stack) | generic POSIX | 3372-3388, 3534 ff. | Threading; new OS needs pthreads |
| `clock_gettime(CLOCK_REALTIME/CLOCK_MONOTONIC)` | generic POSIX | 3620, 6245, 6259 | Wall + monotonic |
| `nanosleep`, `pause` | generic POSIX | `gs_os_sleep_ms`, `gs_park` | |
| `write(2, ...)`, `_exit` | generic POSIX | fault handler | |
| `getentropy(3)` (256 B/call) else `/dev/urandom` | generic POSIX | 6329-6344 | Haiku/BSDs: `getentropy` present on Haiku+BSD; `/dev/urandom` universal |
| `dlopen` / `dlsym` / `dlerror` | generic POSIX | 6159-6172 | Dynamic externs |
| `pthread_getattr_np` | **Linux only** (`#ifdef __linux__`, declared at 1825) | 1848-1858 | Stack bounds for native-overflow reporting; other OS → `lo=hi=0`, reporting disabled, no crash |
| `pthread_get_stackaddr_np` / `pthread_get_stacksize_np` | **`__APPLE__` only** | 1845-1847 | macOS stack bounds |
| `pthread_cond_timedwait_relative_np` | **`__APPLE__` only** | 3636 | macOS relative wait; Linux/BSD use absolute `pthread_cond_timedwait` + `CLOCK_MONOTONIC` condattr (3650-3657) |
| `syscall(SYS_sched_getaffinity)` | **Linux only** | 3308, 3314 | CPU count; others fall to `sysconf` |
| `getrlimit`/`setrlimit(RLIMIT_STACK)` | **Linux only** (`gs_raise_main_stack`, 2909) | 2909-2922 | Raise main stack to 64 MB; missing elsewhere = no-op |
| `_NSGetExecutablePath` + `realpath` | **`__APPLE__` only** | `gs_os_resource_native` | resource_dir |
| `readlink("/proc/self/exe")` | **Linux only** | `gs_os_resource_native` | resource_dir; **BSD/Haiku/Redox → returns 0** (no resource_dir) |
| `#include <mach-o/dyld.h>` | `__APPLE__` only | 5501 | |
| `#include <sys/random.h>` | `__APPLE__` or `__linux__` only | 5504 | Other POSIX gets `<unistd.h>` (which is where `getentropy`/etc. resolve on BSD/Haiku) |
| `MADV_DONTNEED` (Linux/BSD) vs fresh mmap (macOS) | `gs_discard_pages` | 1996-2010 | Trim path |

### POSIX floor summary

- **Generic-POSIX branch already covers any POSIX-like OS for the core
  mechanisms**: `mmap` guard regions, `sigaction` fault handler, pthreads,
  `clock_gettime`, `getentropy`/`/dev/urandom`, `dlopen`.
- Three things return "unknown" on a new POSIX OS (degraded, not fatal):
  1. **resource_dir** — only macOS/Linux implemented; elsewhere `0`.
  2. **Native stack bounds** — `lo=hi=0`, overflow reporting off.
  3. **Main-stack raise** — Linux-only no-op elsewhere.
- Gaps to verify per target (#151/#154/#155): pthreads present? `SIGBUS`
  defined? `pthread_condattr_setclock(CLOCK_MONOTONIC)` available? (BSDs
  yes; Haiku pthreads exist via POSIX layer; Redox relibc — open.)
- `SIGSTKSZ` is used as a value (L1829) — on some libcs (glibc 2.34+) it's
  a runtime `sysconf` expression, still compiles.

## 4. Suggested upstream Goose proposal (for #150 §2)

File against `aardappel/goose` (toolchain pin stays; no local fork).
Smallest portable floor that unblocks Win95/XP and generic POSIX:

1. **Win32 threads without Vista:** `CRITICAL_SECTION` for `gs_mutex`,
   `WaitForSingleObject`-based condvar (any Win32 since 95), and
   `GetTickCount` (32-bit, wraps — combine with a high-word counter) as the
   `gs_qclock_ns` clock when `_WIN32_WINNT < 0x0600`. Keep SRW path for
   Vista+.
2. **Generic-POSIX resource_dir:** `readlink("/proc/self/exe")` is
   Linux-only; use `sysctl(KERN_PROC)` (BSD), `find_path`/executable path
   (Haiku), or argv[0]-relative fallback. At minimum make "unknown" a
   documented, tested state rather than a silent 0.
3. **Native stack bounds:** portable fallback via `/proc/self/maps`-free
   method (e.g. `pthread_attr_getstack` where available, else disable).
4. Document the two remaining `#error`-adjacent floors: `_WIN32_WINNT`
   guard and `GS_NEED_THREADS` backend choice.

Until upstream lands: no hand-patches to generated C. Document as BLOCKED
for Win95/XP/Haiku Goose-core smoke (#150 acceptance).

## 5. What this means for Hokka's other blockers

- **#151 (win-x86)** is blocked on Goose Vista+ floor (§1) *and* Hokka's own
  modern imports (DirectWrite/D2D/WIC/dwmapi/WinHTTP in `windows/`,
  `SRWLOCK` in `host/net_broker.c`) — see #149 "Where we are".
- **#153 (portable sockets/TLS)** and **#152 (portable text/images)** are
  independent of Goose; they can proceed without upstream.
- **#147 Step 1** (`host/js_prims.c`, shared C primitives) is pure C with no
  Goose dependency and can proceed immediately.

## Reproduce

```sh
grep -n "_WIN32_WINNT\|SRWLOCK\|GetTickCount64\|AddVectoredExceptionHandler" build/hokka_core.c
grep -n "__linux__\|__APPLE__" build/hokka_core.c
```
