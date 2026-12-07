// ============================================================================
// macos/HokkaDevToolsView.h — Native macOS glass DevTools view (CoreGraphics)
// ============================================================================
//
// WHY
//   Hosts Hokka's portable C11 DevTools UI engine (host/devtools_ui.c) inside
//   a native macOS NSGlassEffectView / NSVisualEffectView surface with crisp
//   CoreGraphics + CoreText (SF Pro Text / SF Mono) rendering and zero WebKit
//   or duplicate layout logic [M:Y5] [M:0.5.2§10b].
//
// WHAT
//   - HokkaDevToolsView: NSView backed by HKMakeGlassView() + flipped canvas.
//   - Implements all 9 HokkaDevToolsPainter leaf callbacks.
//   - Routes mouse, wheel, hover, and keyboard/REPL events to devtools_ui.
//
// WHERE
//   macos/main.m ──owns──▶ macos/HokkaDevToolsView.m ──calls──▶ host/devtools_ui.c
//
// INVARIANTS
//   - Leaf CoreGraphics/CoreText callbacks never call Goose exports [M:Y8].
//   - Zero duplicate state: shares HokkaDevTools* and HokkaDevToolsUI* with shell.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I9] [M:0.5.2§10b]
// ============================================================================

#pragma once

#import "HokkaTheme.h"
#include "devtools_core.h"
#include "devtools_ui.h"

@interface HokkaDevToolsView : NSView
@property (nonatomic, assign) HokkaDevTools *devTools;
@property (nonatomic, assign) HokkaDevToolsUI *uiState;
@property (nonatomic, copy) void (^onAction)(HokkaDevToolsAction action);
// Called after pointer or key input, so the page highlight can follow.
@property (nonatomic, copy) void (^onPointer)(void);

// Creates a glass-backed DevTools view with the given corner radius.
- (instancetype)initWithFrame:(NSRect)frame cornerRadius:(CGFloat)cornerRadius;

// Marks the internal CoreGraphics DevTools canvas for redraw.
- (void)refresh;

// Makes the internal DevTools canvas first responder for keyboard/REPL input.
- (void)focusDevTools;
@end
