// ============================================================================
// src/operating_systems/win32/gpu_cmd_ring.h — Lock-free SPSC shared-memory GPU command ring
// ============================================================================
//
// WHY
//   Step E makes the GPU consumer API asynchronous: callers enqueue commands
//   and return immediately while the helper process opens the wgpu device in
//   parallel with page loading. The same channel carries future WebGL/WebGPU
//   command streams [M:HOKKA_BACKEND] [M:I9] [M:Y8].
//
// WHAT
//   - HokkaGpuCmd: fixed 32-byte command packet (OPEN, CLEAR, SCISSOR_RECT,
//     FLUSH, QUIT).
//   - HokkaGpuCmdRing: SPSC ring (head written by producer, tail by consumer)
//     backed by CreateFileMappingW.
//   - hokka_gpu_cmd_push() / hokka_gpu_cmd_pop(): non-blocking acquire/release.
//
// INVARIANTS
//   - Capacity is a power of two (256 packets = 8 KiB).
//   - Producer never blocks waiting for GPU device initialization.
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I9] [M:Y8]
// ============================================================================

#pragma once

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HOKKA_GPU_CMD_RING_CAPACITY 256u
#define HOKKA_GPU_CMD_RING_MASK     (HOKKA_GPU_CMD_RING_CAPACITY - 1u)

typedef enum {
    HOKKA_GPU_CMD_OPEN         = 1, // arg0 = high_power, arg1 = width, arg2 = height
    HOKKA_GPU_CMD_CLEAR        = 2, // arg0 = premultiplied BGRA8 color
    HOKKA_GPU_CMD_SCISSOR_RECT = 3, // x/y/w/h + arg0 = premultiplied BGRA8 color
    HOKKA_GPU_CMD_FLUSH        = 4, // render + readback to canvas seqlock ring
    HOKKA_GPU_CMD_QUIT         = 5
} HokkaGpuCmdKind;

typedef struct {
    uint32_t kind;
    uint32_t arg0;
    uint32_t arg1;
    uint32_t arg2;
    uint32_t x;
    uint32_t y;
    uint32_t width;
    uint32_t height;
} HokkaGpuCmd;

typedef struct {
    volatile LONG head;  // next slot to write (producer owned)
    volatile LONG tail;  // next slot to read  (consumer owned)
    HokkaGpuCmd slots[HOKKA_GPU_CMD_RING_CAPACITY];
} HokkaGpuCmdRing;

// Non-blocking enqueue. Returns 1 on success, 0 if the ring is full.
static inline int hokka_gpu_cmd_push(HokkaGpuCmdRing *ring, const HokkaGpuCmd *cmd) {
    if (!ring || !cmd) return 0;
    LONG head = InterlockedCompareExchange(&ring->head, 0, 0);
    LONG tail = InterlockedCompareExchange(&ring->tail, 0, 0);
    if (static_cast<uint32_t>(head - tail) >= HOKKA_GPU_CMD_RING_CAPACITY) return 0;
    ring->slots[static_cast<uint32_t>(head) & HOKKA_GPU_CMD_RING_MASK] = *cmd;
    MemoryBarrier();
    InterlockedExchange(&ring->head, head + 1);
    return 1;
}

// Non-blocking dequeue. Returns 1 if a command was popped, 0 if empty.
static inline int hokka_gpu_cmd_pop(HokkaGpuCmdRing *ring, HokkaGpuCmd *out_cmd) {
    if (!ring || !out_cmd) return 0;
    LONG tail = InterlockedCompareExchange(&ring->tail, 0, 0);
    LONG head = InterlockedCompareExchange(&ring->head, 0, 0);
    if (tail == head) return 0;
    MemoryBarrier();
    *out_cmd = ring->slots[static_cast<uint32_t>(tail) & HOKKA_GPU_CMD_RING_MASK];
    MemoryBarrier();
    InterlockedExchange(&ring->tail, tail + 1);
    return 1;
}

#ifdef __cplusplus
}
#endif
