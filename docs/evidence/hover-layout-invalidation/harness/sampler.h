// sampler.h — poor man's sampling profiler: suspends the target thread every ms,
// walks its stack with DbgHelp, and counts exclusive and inclusive hits per symbol.
#pragma once
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <string.h>
#pragma comment(lib, "dbghelp.lib")

#define SAMPLER_MAX_FUNCS 4096
typedef struct { DWORD64 start; char name[96]; int self_hits; int total_hits; int stamp; } SamplerFunc;
static SamplerFunc sampler_funcs[SAMPLER_MAX_FUNCS];
static int sampler_func_count = 0;
static int sampler_samples = 0;
static volatile LONG sampler_running = 0;
static HANDLE sampler_target = NULL;

static SamplerFunc *sampler_lookup(DWORD64 address) {
    char buffer[sizeof(SYMBOL_INFO) + 256];
    SYMBOL_INFO *symbol = (SYMBOL_INFO *)buffer;
    symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
    symbol->MaxNameLen = 255;
    DWORD64 displacement = 0;
    DWORD64 start = address;
    const char *name = "?";
    if (SymFromAddr(GetCurrentProcess(), address, &displacement, symbol)) { start = symbol->Address; name = symbol->Name; }
    for (int index = 0; index < sampler_func_count; index++) if (sampler_funcs[index].start == start) return &sampler_funcs[index];
    if (sampler_func_count >= SAMPLER_MAX_FUNCS) return NULL;
    SamplerFunc *func = &sampler_funcs[sampler_func_count++];
    func->start = start;
    strncpy(func->name, name, sizeof(func->name) - 1);
    return func;
}

static DWORD WINAPI sampler_thread(LPVOID unused) {
    (void)unused;
    while (sampler_running) {
        Sleep(1);
        if (SuspendThread(sampler_target) == (DWORD)-1) continue;
        CONTEXT context; memset(&context, 0, sizeof(context));
        context.ContextFlags = CONTEXT_FULL;
        if (GetThreadContext(sampler_target, &context)) {
            STACKFRAME64 frame; memset(&frame, 0, sizeof(frame));
            frame.AddrPC.Offset = context.Rip; frame.AddrPC.Mode = AddrModeFlat;
            frame.AddrFrame.Offset = context.Rbp; frame.AddrFrame.Mode = AddrModeFlat;
            frame.AddrStack.Offset = context.Rsp; frame.AddrStack.Mode = AddrModeFlat;
            sampler_samples++;
            for (int depth = 0; depth < 64; depth++) {
                if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, GetCurrentProcess(), sampler_target, &frame, &context,
                                 NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL)) break;
                if (frame.AddrPC.Offset == 0) break;
                SamplerFunc *func = sampler_lookup(frame.AddrPC.Offset);
                if (!func) break;
                if (depth == 0) func->self_hits++;
                if (func->stamp != sampler_samples) { func->stamp = sampler_samples; func->total_hits++; }
            }
        }
        ResumeThread(sampler_target);
    }
    return 0;
}

static HANDLE sampler_start(void) {
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &sampler_target, 0, FALSE, DUPLICATE_SAME_ACCESS);
    sampler_running = 1;
    timeBeginPeriod(1);
    return CreateThread(NULL, 0, sampler_thread, NULL, 0, NULL);
}

static int sampler_compare_self(const void *a, const void *b) { return ((const SamplerFunc *)b)->self_hits - ((const SamplerFunc *)a)->self_hits; }
static int sampler_compare_total(const void *a, const void *b) { return ((const SamplerFunc *)b)->total_hits - ((const SamplerFunc *)a)->total_hits; }

static void sampler_stop_and_report(HANDLE thread, int top) {
    sampler_running = 0;
    WaitForSingleObject(thread, INFINITE);
    printf("samples=%d\n-- inclusive --\n", sampler_samples);
    qsort(sampler_funcs, sampler_func_count, sizeof(SamplerFunc), sampler_compare_total);
    for (int index = 0; index < top && index < sampler_func_count; index++)
        printf("%5.1f%%  %s\n", 100.0 * sampler_funcs[index].total_hits / sampler_samples, sampler_funcs[index].name);
    printf("-- self --\n");
    qsort(sampler_funcs, sampler_func_count, sizeof(SamplerFunc), sampler_compare_self);
    for (int index = 0; index < top && index < sampler_func_count; index++)
        printf("%5.1f%%  %s\n", 100.0 * sampler_funcs[index].self_hits / sampler_samples, sampler_funcs[index].name);
}
