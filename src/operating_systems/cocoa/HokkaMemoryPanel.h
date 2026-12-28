// ============================================================================
// src/operating_systems/cocoa/HokkaMemoryPanel.h — Floating glass Memory panel + live history graph
// ============================================================================
//
// WHY
//   Makes Hokka's memory contract [M:I3] [M:HOKKA_LEDGER] tangible: shows
//   actual macOS process footprint & RSS over time alongside the Goose engine
//   ledger, per-tab accounted bytes and real core lifecycle reasons, plus a
//   single action button to sleep all background tabs (#15, #60, #61).
//
// WHAT
//   - HokkaMemorySampler: one shared process-wide main-thread sampler backed
//     by HKMemoryRing (1 Hz active, 4 Hz bounded burst on scroll, suspended
//     when app is inactive).
//   - HokkaMemoryGraphView: lightweight native CoreGraphics NSView plotting
//     footprint (primary blue) and optional RSS / engine ledger over 30s/2m/5m
//     with min/max spike preservation, hover/keyboard inspect, and VoiceOver.
//   - HokkaMemoryPanelView: 380 pt floating glass panel anchored bottom-left,
//     with constrained-height scrollable tab list and incremental live updates.
//
// WHERE
//   macos/main.m ──owns──▶ HokkaMemorySampler, HokkaMemoryPanelView (this module)
//   macos/HokkaMemoryPanel.m ──uses──▶ macos/HokkaMemoryHistory.c
//
// INVARIANTS
//   - All Goose core reads (hokka_ledger_total_bytes, tab reasons) stay on the
//     main thread.
//   - Live ticks never rebuild panel subviews; closed panels never redraw.
//   - OS footprint/RSS and engine ledger are always labeled separately.
//
// MONOGRAPH   [M:I3] [M:I4] [M:I5] [M:I8] [M:I9] [M:I10] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#pragma once

#import "HokkaTheme.h"
#include "HokkaMemoryHistory.h"

// Process-wide main-thread memory history sampler backed by a bounded C ring.
@interface HokkaMemorySampler : NSObject
@property (nonatomic, copy) void (^onSample)(void);
@property (nonatomic, assign, readonly) BOOL appActive;
@property (nonatomic, assign, readonly) BOOL highRateActive;
@property (nonatomic, assign, readonly) uint64_t latestTimestampNs;

+ (instancetype)sharedSampler;
- (const HKMemoryRing *)ring;
- (void)start;
- (void)stop;
- (void)setAppActive:(BOOL)active;
- (void)notifyScrollActivity;
- (void)sampleNow;
@end

// Floating 380 pt glass Memory panel with live graph and scrollable tab list.
@interface HokkaMemoryPanelView : NSView
@property (nonatomic, copy) void (^onSleepBackground)(void);
@property (nonatomic, assign) CGFloat maxPanelHeight;
@property (nonatomic, strong) HokkaMemorySampler *sampler;

// Rebuilds the tab list rows and updates panel geometry for current window height.
- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes;

// Incrementally updates current/peak labels and invalidates the graph view only.
// No-op when hidden; never rebuilds tab rows or subviews.
- (void)updateLiveMemory;
@end
