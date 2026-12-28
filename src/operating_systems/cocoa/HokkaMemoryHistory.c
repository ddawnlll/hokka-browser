// ============================================================================
// src/operating_systems/cocoa/HokkaMemoryHistory.c — Bounded C ring buffer & spike-preserving bucketing
// ============================================================================
//
// WHY
//   Keeps live memory sampling zero-allocation and testable in pure C without
//   AppKit dependencies, guaranteeing transient spikes (#60) survive bucketing
//   and missing intervals never masquerade as zero (#61).
//
// WHAT
//   Implements HKMemoryRing init/push/get/latest, series extraction,
//   min/max bucket projection with gap detection, and dynamic headroom scaling.
//
// WHERE
//   macos/HokkaMemoryPanel.m, judges/memory_history_test.c
//     ──calls──▶ macos/HokkaMemoryHistory.c (this file)
//
// INVARIANTS
//   - No malloc/free; all state lives in caller-owned structs.
//   - Non-monotonic timestamps (timestamp_ns < last_timestamp_ns) are rejected.
//   - Bucket projection preserves exact raw maxima across the selected range.
//
// MONOGRAPH   [M:I3] [M:I4] [M:I5] [M:I8] [M:I9] [M:I10] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#include "HokkaMemoryHistory.h"

#include <string.h>

// Initializes or clears a ring buffer.
void hk_mem_ring_init(HKMemoryRing *ring) {
    if (!ring) return;
    memset(ring, 0, sizeof(*ring));
}

// Marks that sampling paused; the next pushed sample receives HK_MEM_GAP_BEFORE.
void hk_mem_ring_mark_gap(HKMemoryRing *ring) {
    if (!ring) return;
    if (ring->count > 0) {
        ring->pending_gap = true;
    }
}

// Appends a sample if timestamp_ns is monotonic. Returns false if rejected.
bool hk_mem_ring_push(HKMemoryRing *ring,
                      uint64_t timestamp_ns,
                      uint64_t footprint_bytes,
                      uint64_t rss_bytes,
                      bool process_valid,
                      uint64_t ledger_bytes,
                      bool ledger_valid) {
    if (!ring) return false;
    if (ring->has_last_timestamp && timestamp_ns < ring->last_timestamp_ns) {
        return false;
    }

    uint8_t flags = 0;
    if (process_valid) flags |= HK_MEM_VALID_PROCESS;
    if (ledger_valid)  flags |= HK_MEM_VALID_LEDGER;
    if (ring->pending_gap) {
        flags |= HK_MEM_GAP_BEFORE;
        ring->pending_gap = false;
    }

    HKMemorySample *slot = &ring->entries[ring->head];
    slot->timestamp_ns    = timestamp_ns;
    slot->footprint_bytes = process_valid ? footprint_bytes : 0;
    slot->rss_bytes       = process_valid ? rss_bytes : 0;
    slot->ledger_bytes    = ledger_valid ? ledger_bytes : 0;
    slot->flags           = flags;

    ring->head = (ring->head + 1u) % HK_MEM_RING_CAPACITY;
    if (ring->count < HK_MEM_RING_CAPACITY) {
        ring->count++;
    }
    ring->last_timestamp_ns = timestamp_ns;
    ring->has_last_timestamp = true;
    return true;
}

// Returns the oldest-to-newest sample at logical index [0, ring->count).
bool hk_mem_ring_get(const HKMemoryRing *ring, uint32_t logical_index, HKMemorySample *out_sample) {
    if (!ring || !out_sample || logical_index >= ring->count) return false;
    uint32_t oldest = (ring->count == HK_MEM_RING_CAPACITY) ? ring->head : 0u;
    uint32_t idx = (oldest + logical_index) % HK_MEM_RING_CAPACITY;
    *out_sample = ring->entries[idx];
    return true;
}

// Returns the most recent sample in the ring, if any.
bool hk_mem_ring_latest(const HKMemoryRing *ring, HKMemorySample *out_sample) {
    if (!ring || !out_sample || ring->count == 0) return false;
    return hk_mem_ring_get(ring, ring->count - 1u, out_sample);
}

// Extracts the value and validity of a single series from a sample.
bool hk_mem_sample_value(const HKMemorySample *sample, HKMemorySeries series, uint64_t *out_bytes) {
    if (!sample || !out_bytes) return false;
    switch (series) {
        case HK_MEM_SERIES_FOOTPRINT:
            if ((sample->flags & HK_MEM_VALID_PROCESS) == 0) return false;
            *out_bytes = sample->footprint_bytes;
            return true;
        case HK_MEM_SERIES_RSS:
            if ((sample->flags & HK_MEM_VALID_PROCESS) == 0) return false;
            *out_bytes = sample->rss_bytes;
            return true;
        case HK_MEM_SERIES_LEDGER:
            if ((sample->flags & HK_MEM_VALID_LEDGER) == 0) return false;
            *out_bytes = sample->ledger_bytes;
            return true;
        default:
            return false;
    }
}

// Projects samples in [window_end_ns - range_ns, window_end_ns] into horizontal buckets.
HKMemoryRangeStats hk_mem_ring_project(const HKMemoryRing *ring,
                                       HKMemorySeries series,
                                       uint64_t window_end_ns,
                                       uint64_t range_ns,
                                       uint64_t gap_threshold_ns,
                                       HKMemoryBucket *out_buckets,
                                       uint32_t bucket_count) {
    HKMemoryRangeStats stats;
    memset(&stats, 0, sizeof(stats));

    if (out_buckets && bucket_count > 0) {
        memset(out_buckets, 0, sizeof(HKMemoryBucket) * bucket_count);
    }

    uint64_t window_start_ns = (window_end_ns > range_ns) ? (window_end_ns - range_ns) : 0u;
    stats.window_start_ns = window_start_ns;
    stats.window_end_ns   = window_end_ns;

    if (!ring || ring->count == 0 || range_ns == 0) {
        return stats;
    }

    bool have_prev_valid = false;
    uint64_t prev_valid_ts = 0;
    bool pending_gap_in_series = false;

    for (uint32_t i = 0; i < ring->count; i++) {
        HKMemorySample s;
        if (!hk_mem_ring_get(ring, i, &s)) break;

        if (s.timestamp_ns > window_end_ns) break;

        bool is_gap_marker = (s.flags & HK_MEM_GAP_BEFORE) != 0;
        uint64_t val = 0;
        bool valid = hk_mem_sample_value(&s, series, &val);

        if (s.timestamp_ns < window_start_ns) {
            if (valid) {
                have_prev_valid = true;
                prev_valid_ts = s.timestamp_ns;
            }
            continue;
        }

        // Metric failure inside the window breaks continuity for this series.
        if (!valid) {
            pending_gap_in_series = true;
            continue;
        }

        bool gap_before = is_gap_marker || pending_gap_in_series;
        if (have_prev_valid && gap_threshold_ns > 0 &&
            (s.timestamp_ns - prev_valid_ts) > gap_threshold_ns) {
            gap_before = true;
        }
        pending_gap_in_series = false;

        // 1. Update exact range stats (never averaged).
        if (!stats.has_peak || val > stats.peak_bytes) {
            stats.peak_bytes = val;
            stats.peak_timestamp_ns = s.timestamp_ns;
            stats.has_peak = true;
        }
        if (stats.valid_samples == 0 || val < stats.min_bytes) {
            stats.min_bytes = val;
        }
        stats.current_bytes = val;
        stats.current_timestamp_ns = s.timestamp_ns;
        stats.has_current = true;
        stats.valid_samples++;

        // 2. Map sample into its horizontal bucket preserving exact min/max.
        if (out_buckets && bucket_count > 0) {
            uint64_t rel_ns = s.timestamp_ns - window_start_ns;
            uint32_t b = 0;
            if (rel_ns >= range_ns) {
                b = bucket_count - 1u;
            } else {
                // Use 128-bit multiply to avoid overflow for large timestamps/ranges.
                b = (uint32_t)(((__uint128_t)rel_ns * (__uint128_t)bucket_count) / range_ns);
                if (b >= bucket_count) b = bucket_count - 1u;
            }

            HKMemoryBucket *bk = &out_buckets[b];
            if (!bk->has_data) {
                bk->has_data = true;
                bk->min_bytes = val;
                bk->max_bytes = val;
                bk->first_bytes = val;
                bk->last_bytes = val;
                bk->peak_timestamp_ns = s.timestamp_ns;
                bk->last_timestamp_ns = s.timestamp_ns;
                bk->sample_count = 1u;
                bk->has_gap_before = gap_before;
            } else {
                if (val < bk->min_bytes) bk->min_bytes = val;
                if (val > bk->max_bytes) {
                    bk->max_bytes = val;
                    bk->peak_timestamp_ns = s.timestamp_ns;
                }
                bk->last_bytes = val;
                bk->last_timestamp_ns = s.timestamp_ns;
                bk->sample_count++;
                if (gap_before) bk->has_gap_before = true;
            }
        }

        have_prev_valid = true;
        prev_valid_ts = s.timestamp_ns;
    }

    return stats;
}

// Computes a readable Y-axis ceiling with ~15-20% headroom above peak_bytes.
uint64_t hk_mem_nice_y_max(uint64_t peak_bytes, uint64_t min_scale_bytes) {
    const uint64_t kKiB = 1024ULL;
    const uint64_t kMiB = 1024ULL * 1024ULL;

    uint64_t floor_val = min_scale_bytes > 0 ? min_scale_bytes : (16ULL * kMiB);
    // Add ~18% headroom so peaks never kiss the top border.
    uint64_t target = peak_bytes + (peak_bytes / 5ULL);
    if (target < floor_val) target = floor_val;

    // Choose a clean step size so top & midpoint labels are easy to read.
    uint64_t step;
    if (target <= 512ULL * kKiB) {
        step = 64ULL * kKiB;
    } else if (target <= 4ULL * kMiB) {
        step = 512ULL * kKiB;
    } else if (target <= 32ULL * kMiB) {
        step = 4ULL * kMiB;
    } else if (target <= 128ULL * kMiB) {
        step = 16ULL * kMiB;
    } else if (target <= 512ULL * kMiB) {
        step = 32ULL * kMiB;
    } else if (target <= 2048ULL * kMiB) {
        step = 128ULL * kMiB;
    } else {
        step = 256ULL * kMiB;
    }

    return ((target + step - 1ULL) / step) * step;
}
