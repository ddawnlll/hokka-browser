// ============================================================================
// src/operating_systems/cocoa/HokkaCommandLine.h — Floating ⌘L command bar and action palette
// ============================================================================
//
// WHY
//   Replaces the traditional browser toolbar with one quiet floating glass
//   command bar (560x42 pt, bottom-centre of the page) and an expandable
//   palette for waking sleeping tabs, navigating, searching, and running
//   Hokka commands [M:M2] [M:M4].
//
// WHAT
//   Declares HokkaCommandLineController owning the floating bar view and the
//   above-bar palette view, with callbacks for navigation, tab wake, and
//   built-in commands.
//
// WHERE
//   macos/main.m ──owns──▶ macos/HokkaCommandLine.m (this module)
//
// INVARIANTS
//   - Selected palette row uses ink @ 8% wash and fresh-blue icon tint.
//   - Full keyboard navigation (↑/↓/↩/⎋) and VoiceOver labels on every row.
//
// MONOGRAPH   [M:M2] [M:M4] [M:I1]
// ============================================================================

#pragma once

#import "HokkaTheme.h"

@interface HokkaCommandLineController : NSObject <NSTextFieldDelegate>
@property (nonatomic, strong, readonly) NSView *barView;
@property (nonatomic, strong, readonly) NSView *paletteView;
@property (nonatomic, assign, readonly) BOOL paletteOpen;

@property (nonatomic, copy) NSArray<HokkaTab *> *(^tabsProvider)(void);
@property (nonatomic, copy) NSInteger (^activeIndexProvider)(void);
@property (nonatomic, copy) BOOL (^jsEnabledProvider)(void);
@property (nonatomic, copy) void (^onNavigate)(NSString *urlOrSearch);
@property (nonatomic, copy) void (^onBack)(void);
@property (nonatomic, copy) void (^onForward)(void);
@property (nonatomic, copy) void (^onReload)(void);
@property (nonatomic, copy) void (^onWakeTab)(NSInteger index);
@property (nonatomic, copy) void (^onSleepBackground)(void);
@property (nonatomic, copy) void (^onToggleAgentRead)(void);
@property (nonatomic, copy) void (^onToggleSiteJS)(void);
@property (nonatomic, copy) void (^onDismiss)(void);

- (instancetype)initWithParent:(NSView *)parent;
- (void)layoutInPageRect:(NSRect)pageRect;
- (void)setDisplayedURL:(NSString *)urlStr;
- (void)setCanGoBack:(BOOL)canBack canGoForward:(BOOL)canForward;
- (void)focusAndOpenPalette:(BOOL)openPalette;
- (void)closePalette;
@end
