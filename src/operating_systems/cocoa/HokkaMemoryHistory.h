// ============================================================================
// src/operating_systems/cocoa/HokkaMemoryHistory.h — Bounded C ring buffer for live process memory
// ============================================================================
//
// WHY
//   Provides a zero-allocation, fixed-capacity time series for the native
//   macOS Memory panel graph (#61), preserving transient scroll spikes (#60)
//   without averaging them away and keeping OS footprint, RSS, and Goose
//   engine ledger strictly separate [M:I3] [M:HOKKA_LEDGER].
//
// WHAT
//   - HKMemoryRing: 1200-entry static ring (~48 kB), 5 min at 1–4 Hz.
//   - Explicit validity / gap flags so missing intervals and task_info()
//     failures are never plotted as zero.
//   - Bucketed min/max projection, range peak stats, and dynamic headroom
//     Y-axis scaling (never a fixed 1 GB limit).
//
// WHERE
//   macos/HokkaMemoryPanel.m ──calls──▶ macos/HokkaMemoryHistory.c (this API)
//   judges/memory_history_test.c ──tests──▶ macos/HokkaMemoryHistory.c
//
// INVARIANTS
//   - Monotonic timestamps only: out-of-order pushes are rejected.
//   - Zero heap allocations per push or query.
//   - Bucket max and range peak always match raw sample maxima.
//
// MONOGRAPH   [M:I3] [M:I4] [M:I5] [M:I8] [M:I9] [M:I10] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    HK_MEM_RING_CAPACITY = 1200,
    HK_MEM_MAX_BUCKETS   = 512,
};

// Per-sample flags.
enum {
    HK_MEM_VALID_PROCESS = 1u << 0, // footprint_bytes and rss_bytes came from task_info()
    HK_MEM_VALID_LEDGER  = 1u << 1, // ledger_bytes came from hokka_ledger_total_bytes()
    HK_MEM_GAP_BEFORE    = 1u << 2, // sampling was suspended/interrupted before this sample
};

typedef enum {
    HK_MEM_SERIES_FOOTPRINT = 0,
    HK_MEM_SERIES_RSS       = 1,
    HK_MEM_SERIES_LEDGER    = 2,
} HKMemorySeries;

typedef struct {
    uint64_t timestamp_ns;
    uint64_t footprint_bytes;
    uint64_t rss_bytes;
    uint64_t ledger_bytes;
    uint8_t  flags;
} HKMemorySample;

typedef struct {
    HKMemorySample entries[HK_MEM_RING_CAPACITY];
    uint32_t head;             // next write slot [0, HK_MEM_RING_CAPACITY)
    uint32_t count;            // valid entries stored [0, HK_MEM_RING_CAPACITY]
    uint64_t last_timestamp_ns;
    bool     has_last_timestamp;
    bool     pending_gap;      // set on suspend; attached to the next pushed sample
} HKMemoryRing;

typedef struct {
    uint64_t min_bytes;
    uint64_t max_bytes;
    uint64_t first_bytes;
    uint64_t last_bytes;
    uint64_t peak_timestamp_ns;
    uint64_t last_timestamp_ns;
    uint32_t sample_count;
    bool     has_data;
    bool     has_gap_before;
} HKMemoryBucket;

typedef struct {
    uint64_t window_start_ns;
    uint64_t window_end_ns;
    uint64_t current_bytes;
    uint64_t current_timestamp_ns;
    uint64_t peak_bytes;
    uint64_t peak_timestamp_ns;
    uint64_t min_bytes;
    uint32_t valid_samples;
    bool     has_current;
    bool     has_peak;
} HKMemoryRangeStats;

// Initializes or clears a ring buffer.
void hk_mem_ring_init(HKMemoryRing *ring);

// Marks that sampling paused; the next pushed sample receives HK_MEM_GAP_BEFORE.
void hk_mem_ring_mark_gap(HKMemoryRing *ring);

// Appends a sample if timestamp_ns >= last_timestamp_ns. Returns false if rejected.
bool hk_mem_ring_push(HKMemoryRing *ring,
                      uint64_t timestamp_ns,
                      uint64_t footprint_bytes,
                      uint64_t rss_bytes,
                      bool process_valid,
                      uint64_t ledger_bytes,
                      bool ledger_valid);

// Returns the oldest-to-newest sample at logical index [0, ring->count).
bool hk_mem_ring_get(const HKMemoryRing *ring, uint32_t logical_index, HKMemorySample *out_sample);

// Returns the most recent sample in the ring, if any.
bool hk_mem_ring_latest(const HKMemoryRing *ring, HKMemorySample *out_sample);

// Extracts the value and validity of a single series from a sample.
bool hk_mem_sample_value(const HKMemorySample *sample, HKMemorySeries series, uint64_t *out_bytes);

// Projects samples in [window_end_ns - range_ns, window_end_ns] into `bucket_count`
// horizontal buckets, preserving exact per-bucket min/max and range peak.
// Intervals larger than `gap_threshold_ns` (or marked HK_MEM_GAP_BEFORE) set
// `has_gap_before` on the following bucket so missing intervals are never bridged.
HKMemoryRangeStats hk_mem_ring_project(const HKMemoryRing *ring,
                                       HKMemorySeries series,
                                       uint64_t window_end_ns,
                                       uint64_t range_ns,
                                       uint64_t gap_threshold_ns,
                                       HKMemoryBucket *out_buckets,
                                       uint32_t bucket_count);

// Computes a readable Y-axis ceiling with headroom above `peak_bytes`.
// Never uses a fixed 1 GB scale; scales cleanly from KiB/MiB up to multi-GiB.
uint64_t hk_mem_nice_y_max(uint64_t peak_bytes, uint64_t min_scale_bytes);

#ifdef __cplusplus
}
#endif
