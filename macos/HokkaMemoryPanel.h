// ============================================================================
// macos/HokkaMemoryPanel.h — Floating glass Memory breakdown panel
// ============================================================================
//
// WHY
//   Makes Hokka's memory contract [M:I3] [M:HOKKA_LEDGER] tangible: shows each
//   tab's accounted bytes, bar, and real core lifecycle reason, plus a single
//   action button to sleep all background tabs.
//
// WHAT
//   Declares HokkaMemoryPanelView anchored bottom-left over the page (380 pt).
//
// WHERE
//   macos/main.m ──owns──▶ macos/HokkaMemoryPanel.m (this module)
//
// INVARIANTS
//   - Lifecycle reason text comes directly from core/lifecycle.goose.
//   - Active tab bar uses fresh blue (#20368F / #7C92F7); others use ink.
//
// MONOGRAPH   [M:I3] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#pragma once

#import "HokkaTheme.h"

@interface HokkaMemoryPanelView : NSView
@property (nonatomic, copy) void (^onSleepBackground)(void);

// Rebuilds the panel rows from live tabs and ledger totals.
- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes;
@end
