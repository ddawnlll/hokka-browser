// ============================================================================
// src/operating_systems/cocoa/HokkaShellLayer.h — one layer of the Hokka UI window frame on macOS
// ============================================================================
//
// WHY
//   The shared Hokka UI (#148) draws the browser window with Hokka's own
//   engine on every platform. On macOS the page is a Metal canvas view, so
//   the chrome document is painted by two transparent full-window views: one
//   below the canvas (titlebar, sidebar, card) and one above it (docked
//   DevTools, flyouts), like windows/wgpu_renderer.cpp's two chrome passes.
//
// WHAT
//   - HokkaShellLayerView: flipped NSView that paints chrome Scene IR items
//     below or above host/chrome_shell.c's over_first split with the page's
//     CoreGraphics scene painter, and turns clicks into allowlisted chrome
//     commands (data-hokka-cmd, host/chrome_doc.c).
//   - The front layer takes a point only when it holds a command or a flyout
//     is open; everything else falls through to the canvas and DevTools input.
//   - The back layer drags the window from the empty titlebar.
//
// WHERE
//   macos/main.m ──owns──▶ HokkaShellLayerView ──calls──▶ hokka_chrome_shell_*
//                                              ──calls──▶ hokka_renderer_paint_chrome_range_cg
//
// INVARIANTS
//   - Main (goose_init) thread only; calls Goose exports, never called by them [M:Y8].
//   - View points are window DIPs: both layers cover the content view at (0, 0).
//   - NOT BUILT OR RUN on macOS yet: must be tested on a real Mac (docs/DEBT.md).
//
// MONOGRAPH   [M:HOKKA_UI] [M:Y8] [M:I9]
// ============================================================================

#pragma once

#import <Cocoa/Cocoa.h>
#include "browser_interface/chrome_document.h"

@interface HokkaShellLayerView : NSView
// YES: the floating layer above the page; NO: the frame below it.
@property (nonatomic, assign) BOOL front;
// Runs a chrome command the user clicked.
@property (nonatomic, copy) void (^onCommand)(HokkaChromeCmd command, int32_t arg);
// True while a flyout is open, so the front layer takes every press.
@property (nonatomic, copy) BOOL (^flyoutOpen)(void);
// A press outside every command while a flyout is open: close it.
@property (nonatomic, copy) void (^onDismiss)(void);
// The frame's :hover moved; both layers must be repainted.
@property (nonatomic, copy) void (^onHoverChange)(void);
// The system appearance changed: the frame must be rebuilt in the new theme.
@property (nonatomic, copy) void (^onAppearanceChange)(void);

// Creates a layer covering `frame` (the content view's bounds).
- (instancetype)initWithFrame:(NSRect)frame front:(BOOL)front;
@end
