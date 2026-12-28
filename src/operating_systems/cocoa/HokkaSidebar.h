// ============================================================================
// src/operating_systems/cocoa/HokkaSidebar.h — Floating inset glass sidebar (AWAKE / ASLEEP / Memory)
// ============================================================================
//
// WHY
//   Implements the v0.4.0 floating inset glass sidebar from docs/design/macos/SPEC.md:
//   tabs grouped by real Goose core lifecycle state (AWAKE / ASLEEP / on disk),
//   drag across the Awake/Asleep boundary with haptic feedback, + New Tab, and
//   the bottom memory card fed by hokka_ledger_total_bytes.
//
// WHAT
//   Declares HokkaSidebarView, its refresh API, and callbacks for tab select,
//   new tab, memory panel toggle, and drag-induced Awake/Asleep transitions.
//
// WHERE
//   macos/main.m ──owns──▶ macos/HokkaSidebar.m (this module)
//
// INVARIANTS
//   - Never fakes tab states: reads coreState directly from core/lifecycle.goose.
//   - Every interactive row and card exposes VoiceOver accessibility metadata.
//
// MONOGRAPH   [M:M4] [M:HOKKA_LEDGER] [M:I1] [M:I9]
// ============================================================================

#pragma once

#import "HokkaTheme.h"

@interface HokkaSidebarView : NSView
@property (nonatomic, copy) void (^onSelectTab)(NSInteger index);
@property (nonatomic, copy) void (^onNewTab)(void);
@property (nonatomic, copy) void (^onToggleMemory)(void);
@property (nonatomic, copy) void (^onDragStateChange)(NSInteger index, BOOL makeAwake);
@property (nonatomic, copy) void (^onContextMenuTab)(NSInteger index, NSEvent *event);

// Rebuilds tab rows from `tabs` and updates the memory card & tooltip.
- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes
       overSeventy:(BOOL)overSeventy
           tooltip:(NSString *)tooltip;
@end
