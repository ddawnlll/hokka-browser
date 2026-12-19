// ============================================================================
// src/operating_systems/cocoa/HokkaShellLayer.m — one layer of the Hokka UI window frame on macOS
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see macos/HokkaShellLayer.h.
//
// MONOGRAPH   [M:HOKKA_UI] [M:Y8] [M:I9]
// ============================================================================

#import "HokkaShellLayer.h"

#include "browser_interface/chrome_shell.h"
#include "hokka_core.h"
#include "wgpu_renderer.h"

// Height of the titlebar the back layer drags the window by (chrome_shell.c).
static const CGFloat kShellTitlebarHeight = 48.0;

@implementation HokkaShellLayerView

- (instancetype)initWithFrame:(NSRect)frame front:(BOOL)front {
    self = [super initWithFrame:frame];
    if (self) {
        _front = front;
        self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        if (front) {
            // The front layer follows the pointer over the whole window for :hover.
            [self addTrackingArea:[[NSTrackingArea alloc]
                initWithRect:NSZeroRect
                     options:(NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                              NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                       owner:self
                    userInfo:nil]];
        }
    }
    return self;
}

- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return NO; }
- (BOOL)mouseDownCanMoveWindow { return NO; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { (void)event; return YES; }

// Paints this layer's chrome items; the back layer first fills the window
// with the document's canvas colour (the Mica tone).
- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    CGContextRef cg = [NSGraphicsContext currentContext].CGContext;
    if (!cg) return;
    float width = (float)self.bounds.size.width, height = (float)self.bounds.size.height;
    uint32_t over_first = hokka_chrome_shell_over_first();
    if (self.front) {
        hokka_renderer_paint_chrome_range_cg(cg, width, height, over_first, UINT32_MAX, 0u);
        return;
    }
    uint32_t previous_document = hokka_doc_select(1);
    uint32_t mica = hokka_canvas_bg_color();
    hokka_doc_select(previous_document);
    hokka_renderer_paint_chrome_range_cg(cg, width, height, 0u, over_first, (mica >> 24) ? mica : 0xFFFFFFFFu);
}

// The command under view point `point`, NONE when there is none.
- (HokkaChromeCmd)commandAt:(NSPoint)point arg:(int32_t *)arg {
    *arg = -1;
    return hokka_chrome_shell_command_at((float)point.x, (float)point.y, arg);
}

// Front: a point with a command, or any point while a flyout is open; the
// rest falls through. Back: every point the canvas above it leaves.
- (NSView *)hitTest:(NSPoint)pointInSuperview {
    NSView *hit = [super hitTest:pointInSuperview];
    if (hit != self || !self.front) return hit;
    if (self.flyoutOpen && self.flyoutOpen()) return self;
    int32_t arg = -1;
    NSPoint local = [self convertPoint:pointInSuperview fromView:self.superview];
    return [self commandAt:local arg:&arg] != HOKKA_CHROME_CMD_NONE ? self : nil;
}

// Runs the command under the press; else closes a flyout, or drags the
// window from the empty titlebar.
- (void)mouseDown:(NSEvent *)event {
    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    int32_t arg = -1;
    HokkaChromeCmd command = [self commandAt:point arg:&arg];
    if (command != HOKKA_CHROME_CMD_NONE) {
        if (self.onCommand) self.onCommand(command, arg);
        return;
    }
    if (self.flyoutOpen && self.flyoutOpen()) {
        if (!hokka_chrome_shell_over_hit((float)point.x, (float)point.y) && self.onDismiss) self.onDismiss();
        return;
    }
    if (!self.front && point.y < kShellTitlebarHeight) [self.window performWindowDragWithEvent:event];
}

// Moves the frame's :hover with the pointer.
- (void)mouseMoved:(NSEvent *)event {
    NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    if (hokka_chrome_shell_hover((float)point.x, (float)point.y) && self.onHoverChange) self.onHoverChange();
}

// Rebuilds the frame when light / dark mode changes (only the back layer asks).
- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    if (!self.front && self.onAppearanceChange) self.onAppearanceChange();
}

// Clears the frame's :hover when the pointer leaves the window.
- (void)mouseExited:(NSEvent *)event {
    (void)event;
    if (hokka_chrome_shell_hover(-1.0f, -1.0f) && self.onHoverChange) self.onHoverChange();
}

@end
