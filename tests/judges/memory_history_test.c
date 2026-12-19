// ============================================================================
// judges/memory_history_test.c — Deterministic tests for HKMemoryRing (#61)
// ============================================================================
//
// WHY
//   Verifies ring wraparound, monotonic timestamps, missing-interval &
//   metric-failure handling vs genuine zero, range selection (30s/2m/5m),
//   min/max spike preservation, and dynamic Y-axis headroom without AppKit.
//
// WHAT
//   Standalone C test binary compiling macos/HokkaMemoryHistory.c directly.
//
// WHERE
//   Makefile (test target) ──runs──▶ judges/memory_history_test.c (this file)
//
// INVARIANTS
//   - Deterministic: uses synthetic nanosecond timestamps, never wall clock.
//   - Every assertion tests one contract from issue #61.
//
// MONOGRAPH   [M:I3] [M:I10] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "operating_systems/cocoa/HokkaMemoryHistory.h"

static const uint64_t kSec = 1000000000ULL;
static const uint64_t kMiB = 1024ULL * 1024ULL;

// Ring wraparound retains the newest HK_MEM_RING_CAPACITY samples in order.
static void test_wraparound(void) {
    HKMemoryRing r;
    hk_mem_ring_init(&r);

    const uint32_t total = HK_MEM_RING_CAPACITY + 735;
    for (uint32_t i = 0; i < total; i++) {
        bool ok = hk_mem_ring_push(&r,
                                   (uint64_t)(i + 1) * kSec,
                                   (uint64_t)(i + 1) * kMiB,
                                   (uint64_t)(i + 10) * kMiB,
                                   true,
                                   (uint64_t)(i + 1) * 1024ULL,
                                   true);
        assert(ok);
    }

    assert(r.count == HK_MEM_RING_CAPACITY);
    HKMemorySample first, last;
    assert(hk_mem_ring_get(&r, 0, &first));
    assert(hk_mem_ring_latest(&r, &last));
    assert(first.timestamp_ns == (uint64_t)(total - HK_MEM_RING_CAPACITY + 1) * kSec);
    assert(first.footprint_bytes == (uint64_t)(total - HK_MEM_RING_CAPACITY + 1) * kMiB);
    assert(last.timestamp_ns == (uint64_t)total * kSec);
    assert(last.footprint_bytes == (uint64_t)total * kMiB);

    HKMemorySample oob;
    assert(!hk_mem_ring_get(&r, HK_MEM_RING_CAPACITY, &oob));
}

// Non-monotonic (backwards) timestamps are rejected without mutating the ring.
static void test_monotonic_timestamps(void) {
    HKMemoryRing r;
    hk_mem_ring_init(&r);

    assert(hk_mem_ring_push(&r, 100 * kSec, 50 * kMiB, 70 * kMiB, true, 1 * kMiB, true));
    assert(!hk_mem_ring_push(&r, 99 * kSec, 60 * kMiB, 80 * kMiB, true, 2 * kMiB, true));
    assert(r.count == 1);

    // Equal timestamp is permitted (monotonic non-decreasing).
    assert(hk_mem_ring_push(&r, 100 * kSec, 55 * kMiB, 75 * kMiB, true, 1 * kMiB, true));
    assert(r.count == 2);
}

// Missing intervals and metric failures are distinct from valid zero values.
static void test_missing_vs_zero_and_gaps(void) {
    HKMemoryRing r;
    hk_mem_ring_init(&r);

    // t=10s: valid footprint=80 MiB, valid ledger=0 B (genuine zero).
    assert(hk_mem_ring_push(&r, 10 * kSec, 80 * kMiB, 100 * kMiB, true, 0, true));
    // t=11s: process metric failed (task_info error), ledger valid.
    assert(hk_mem_ring_push(&r, 11 * kSec, 0, 0, false, 2 * kMiB, true));
    // t=12s: process valid again -> must carry gap_before for process series.
    assert(hk_mem_ring_push(&r, 12 * kSec, 82 * kMiB, 102 * kMiB, true, 2 * kMiB, true));
    // Explicit suspend gap before t=13s.
    hk_mem_ring_mark_gap(&r);
    assert(hk_mem_ring_push(&r, 13 * kSec, 84 * kMiB, 104 * kMiB, true, 2 * kMiB, true));
    // Unmarked time jump > 2.5s threshold (t=25s).
    assert(hk_mem_ring_push(&r, 25 * kSec, 90 * kMiB, 110 * kMiB, true, 3 * kMiB, true));

    HKMemoryBucket fb[30];
    HKMemoryRangeStats fs = hk_mem_ring_project(&r, HK_MEM_SERIES_FOOTPRINT,
                                                30 * kSec, 30 * kSec,
                                                (uint64_t)(2.5 * (double)kSec),
                                                fb, 30);
    assert(fs.valid_samples == 4); // t=11s excluded, not counted as 0
    assert(fs.min_bytes == 80 * kMiB);
    assert(fs.peak_bytes == 90 * kMiB);
    assert(fb[10].has_data && !fb[10].has_gap_before);
    assert(!fb[11].has_data);              // metric failure -> empty bucket, not 0
    assert(fb[12].has_data && fb[12].has_gap_before); // after metric failure
    assert(fb[13].has_data && fb[13].has_gap_before); // after explicit mark_gap
    assert(!fb[18].has_data);              // silent interval -> empty bucket
    assert(fb[25].has_data && fb[25].has_gap_before); // after >2.5s jump

    // Genuine zero in ledger at t=10s must be present and valid.
    HKMemoryBucket lb[30];
    HKMemoryRangeStats ls = hk_mem_ring_project(&r, HK_MEM_SERIES_LEDGER,
                                                30 * kSec, 30 * kSec,
                                                (uint64_t)(2.5 * (double)kSec),
                                                lb, 30);
    assert(ls.valid_samples == 5);
    assert(ls.min_bytes == 0);
    assert(lb[10].has_data && lb[10].min_bytes == 0);
    assert(lb[11].has_data && lb[11].max_bytes == 2 * kMiB);
}

// 30s / 2m / 5m selection ranges slice the exact time window and range peak.
static void test_selection_ranges(void) {
    HKMemoryRing r;
    hk_mem_ring_init(&r);

    // 300s of 1 Hz samples: baseline 60 MiB, spike at t=40s (240 MiB), spike at t=210s (180 MiB), spike at t=290s (120 MiB).
    for (uint64_t s = 1; s <= 300; s++) {
        uint64_t foot = 60 * kMiB;
        if (s == 40)  foot = 240 * kMiB; // inside 5m only
        if (s == 210) foot = 180 * kMiB; // inside 2m & 5m
        if (s == 290) foot = 120 * kMiB; // inside 30s, 2m & 5m
        assert(hk_mem_ring_push(&r, s * kSec, foot, foot + 20 * kMiB, true, 1 * kMiB, true));
    }

    HKMemoryBucket b[100];
    HKMemoryRangeStats s30 = hk_mem_ring_project(&r, HK_MEM_SERIES_FOOTPRINT, 300 * kSec, 30 * kSec, 3 * kSec, b, 100);
    HKMemoryRangeStats s2m = hk_mem_ring_project(&r, HK_MEM_SERIES_FOOTPRINT, 300 * kSec, 120 * kSec, 3 * kSec, b, 100);
    HKMemoryRangeStats s5m = hk_mem_ring_project(&r, HK_MEM_SERIES_FOOTPRINT, 300 * kSec, 300 * kSec, 3 * kSec, b, 100);

    assert(s30.peak_bytes == 120 * kMiB && s30.peak_timestamp_ns == 290 * kSec);
    assert(s2m.peak_bytes == 180 * kMiB && s2m.peak_timestamp_ns == 210 * kSec);
    assert(s5m.peak_bytes == 240 * kMiB && s5m.peak_timestamp_ns == 40 * kSec);
    assert(s30.current_bytes == 60 * kMiB);
}

// Short transient spikes inside a multi-sample bucket are preserved via min/max.
static void test_peak_preservation_in_bucket(void) {
    HKMemoryRing r;
    hk_mem_ring_init(&r);

    // 40 samples in 10 seconds at 4 Hz; single 250ms spike to 260 MiB amidst 70 MiB baseline.
    for (uint64_t i = 0; i < 40; i++) {
        uint64_t ts = 100 * kSec + i * (kSec / 4);
        uint64_t foot = (i == 17) ? (260 * kMiB) : (70 * kMiB);
        assert(hk_mem_ring_push(&r, ts, foot, foot + 15 * kMiB, true, 512 * 1024ULL, true));
    }

    // Collapse 10s (40 samples) into only 5 buckets (8 samples per bucket).
    HKMemoryBucket b[5];
    HKMemoryRangeStats st = hk_mem_ring_project(&r, HK_MEM_SERIES_FOOTPRINT,
                                                110 * kSec, 10 * kSec, 2 * kSec, b, 5);
    assert(st.peak_bytes == 260 * kMiB);
    bool found_spike_bucket = false;
    for (int i = 0; i < 5; i++) {
        assert(b[i].has_data);
        if (b[i].max_bytes == 260 * kMiB) {
            assert(b[i].min_bytes == 70 * kMiB);
            assert(b[i].sample_count >= 2);
            found_spike_bucket = true;
        }
    }
    assert(found_spike_bucket);
}

// Dynamic Y-axis scaling adds headroom and never locks to a fixed 1 GB limit.
static void test_dynamic_y_scale(void) {
    uint64_t y_small = hk_mem_nice_y_max(80 * kMiB, 16 * kMiB);
    assert(y_small > 80 * kMiB && y_small <= 128 * kMiB);

    uint64_t y_large = hk_mem_nice_y_max(1400 * kMiB, 16 * kMiB);
    assert(y_large > 1400 * kMiB);

    uint64_t y_ledger = hk_mem_nice_y_max(300 * 1024ULL, 256 * 1024ULL);
    assert(y_ledger > 300 * 1024ULL && y_ledger <= 512 * 1024ULL);
}

int main(void) {
    test_wraparound();
    test_monotonic_timestamps();
    test_missing_vs_zero_and_gaps();
    test_selection_ranges();
    test_peak_preservation_in_bucket();
    test_dynamic_y_scale();
    printf("memory_history_test PASS (6/6)\n");
    return 0;
}
