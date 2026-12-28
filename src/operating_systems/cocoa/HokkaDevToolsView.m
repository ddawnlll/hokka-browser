// ============================================================================
// src/operating_systems/cocoa/HokkaDevToolsView.m — Native macOS CoreGraphics/CoreText DevTools painter
// ============================================================================
//
// WHY
//   Provides the native macOS painter backend for host/devtools_ui.c so all 9
//   DevTools panels, Console dock, and Ortam popover render with SF Pro Text,
//   SF Mono, CoreGraphics vector icons, and macOS 26 glass vibrancy [M:Y5].
//
// WHAT
//   - HokkaDevToolsCanvasView: flipped NSView drawing DevTools with its
//     HokkaDevToolsPainter (the detached window). The docked pane is markup in
//     the Hokka UI window frame (#148 #201); there the canvas is an input layer
//     that paints nothing and asks the frame to repaint. It never loads a
//     chrome document of its own, which would replace the frame's.
//   - HokkaDevToolsView: HKMakeGlassView() wrapper managing responder & redraws.
//
// WHERE
//   macos/main.m ──embeds──▶ HokkaDevToolsView ──calls──▶ hokka_devtools_ui_*
//
// INVARIANTS
//   - All HokkaDevToolsPainter callbacks are strictly leaf CoreGraphics/CoreText
//     functions and never invoke Goose exports [M:Y8].
//   - Corner radii are clamped to half box dimensions before CGPath creation.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I9] [M:0.5.2§10b]
// ============================================================================

#import "HokkaDevToolsView.h"
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>

typedef struct {
    CGContextRef cg;
    float        viewW;
    float        viewH;
    uint32_t     paneARGB;
    int          dark;
} HkDtCgCtx;

// Converts a 0xAARRGGBB color into a CGContext fill or stroke color.
static void hk_dt_set_color(CGContextRef cg, uint32_t argb, int isStroke, CGFloat alphaMul) {
    CGFloat a = (((argb >> 24) & 0xFFu) / 255.0) * alphaMul;
    CGFloat r = ((argb >> 16) & 0xFFu) / 255.0;
    CGFloat g = ((argb >> 8) & 0xFFu) / 255.0;
    CGFloat b = (argb & 0xFFu) / 255.0;
    if (isStroke) {
        CGContextSetRGBStrokeColor(cg, r, g, b, a);
    } else {
        CGContextSetRGBFillColor(cg, r, g, b, a);
    }
}

// Resolves SF Pro Text or SF Mono at the requested size and CSS-like weight.
static NSFont *hk_dt_font(float size, int weight, int mono) {
    NSFontWeight w = NSFontWeightRegular;
    if (weight >= 700)      w = NSFontWeightBold;
    else if (weight >= 600) w = NSFontWeightSemibold;
    else if (weight >= 500) w = NSFontWeightMedium;
    CGFloat sz = (CGFloat)(size > 4.0f ? size : 12.0f);
    if (mono) {
        return [NSFont monospacedSystemFontOfSize:sz weight:w];
    }
    return [NSFont systemFontOfSize:sz weight:w];
}

// Leaf painter callback: fills an axis-aligned rectangle.
static void hk_dt_fill_rect(void *ctxPtr, float x, float y, float w, float h, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg || w <= 0.0f || h <= 0.0f) return;
    // Allow subtle glass vibrancy through the full-bleed pane background fill.
    CGFloat alphaMul = 1.0;
    if (argb == c->paneARGB && x <= 0.5f && y <= 0.5f &&
        w >= c->viewW - 1.0f && h >= c->viewH - 1.0f) {
        alphaMul = c->dark ? 0.84 : 0.82;
    }
    hk_dt_set_color(c->cg, argb, 0, alphaMul);
    CGContextFillRect(c->cg, CGRectMake(x, y, w, h));
}

// Leaf painter callback: fills a rounded rectangle with clamped corner radius.
static void hk_dt_fill_rrect(void *ctxPtr, float x, float y, float w, float h, float r, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg || w <= 0.0f || h <= 0.0f) return;
    CGFloat cr = (CGFloat)fminf(r, fminf(w, h) * 0.5f);
    hk_dt_set_color(c->cg, argb, 0, 1.0);
    if (cr <= 0.5) {
        CGContextFillRect(c->cg, CGRectMake(x, y, w, h));
        return;
    }
    CGPathRef path = CGPathCreateWithRoundedRect(CGRectMake(x, y, w, h), cr, cr, NULL);
    CGContextAddPath(c->cg, path);
    CGContextFillPath(c->cg);
    CGPathRelease(path);
}

// Leaf painter callback: strokes a rounded rectangle with clamped corner radius.
static void hk_dt_stroke_rrect(void *ctxPtr, float x, float y, float w, float h,
                               float r, float strokeW, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg || w <= 0.0f || h <= 0.0f) return;
    CGFloat cr = (CGFloat)fminf(r, fminf(w, h) * 0.5f);
    hk_dt_set_color(c->cg, argb, 1, 1.0);
    CGContextSetLineWidth(c->cg, (CGFloat)(strokeW > 0.0f ? strokeW : 1.0f));
    if (cr <= 0.5) {
        CGContextStrokeRect(c->cg, CGRectMake(x, y, w, h));
        return;
    }
    CGPathRef path = CGPathCreateWithRoundedRect(CGRectMake(x, y, w, h), cr, cr, NULL);
    CGContextAddPath(c->cg, path);
    CGContextStrokePath(c->cg);
    CGPathRelease(path);
}

// Leaf painter callback: draws a single straight line segment.
static void hk_dt_draw_line(void *ctxPtr, float x1, float y1, float x2, float y2,
                            float strokeW, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg) return;
    hk_dt_set_color(c->cg, argb, 1, 1.0);
    CGContextSetLineWidth(c->cg, (CGFloat)(strokeW > 0.0f ? strokeW : 1.0f));
    CGContextBeginPath(c->cg);
    CGContextMoveToPoint(c->cg, x1, y1);
    CGContextAddLineToPoint(c->cg, x2, y2);
    CGContextStrokePath(c->cg);
}

// Leaf painter callback: draws clipped UTF-8 text vertically centered inside (x, y, w, h).
static void hk_dt_draw_text(void *ctxPtr, float x, float y, float w, float h,
                            const char *utf8, size_t len, float size, int weight,
                            int mono, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg || !utf8 || len == 0 || w <= 1.0f || h <= 1.0f) return;
    @autoreleasepool {
        NSString *str = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
        if (!str || str.length == 0) return;

        NSFont *font = hk_dt_font(size, weight, mono);
        CTFontRef ctFont = (__bridge CTFontRef)font;
        CGFloat a = ((argb >> 24) & 0xFFu) / 255.0;
        CGFloat r = ((argb >> 16) & 0xFFu) / 255.0;
        CGFloat g = ((argb >> 8) & 0xFFu) / 255.0;
        CGFloat b = (argb & 0xFFu) / 255.0;
        NSColor *col = [NSColor colorWithSRGBRed:r green:g blue:b alpha:a];

        NSDictionary *attrs = @{
            (id)kCTFontAttributeName: (__bridge id)ctFont,
            (id)kCTForegroundColorAttributeName: (id)col.CGColor,
        };
        NSAttributedString *astr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)astr);
        if (!line) return;

        CGFloat asc = CTFontGetAscent(ctFont);
        CGFloat desc = CTFontGetDescent(ctFont);
        CGFloat baselineY = y + (h - (asc + desc)) * 0.5 + asc;

        CGContextSaveGState(c->cg);
        CGContextClipToRect(c->cg, CGRectMake(x, y, w, h));
        CGContextSetTextMatrix(c->cg, CGAffineTransformMakeScale(1.0, -1.0));
        CGContextSetTextPosition(c->cg, x, baselineY);
        CTLineDraw(line, c->cg);
        CGContextRestoreGState(c->cg);
        CFRelease(line);
    }
}

// Leaf painter callback: measures UTF-8 text advance width using CoreText.
static float hk_dt_measure_text(void *ctxPtr, const char *utf8, size_t len,
                                float size, int weight, int mono) {
    (void)ctxPtr;
    if (!utf8 || len == 0) return 0.0f;
    @autoreleasepool {
        NSString *str = [[NSString alloc] initWithBytes:utf8 length:len encoding:NSUTF8StringEncoding];
        if (!str || str.length == 0) return 0.0f;
        NSFont *font = hk_dt_font(size, weight, mono);
        NSDictionary *attrs = @{ (id)kCTFontAttributeName: (__bridge id)(__bridge CTFontRef)font };
        NSAttributedString *astr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
        CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)astr);
        if (!line) return (float)len * size * (mono ? 0.60f : 0.54f);
        double width = CTLineGetTypographicBounds(line, NULL, NULL, NULL);
        CFRelease(line);
        return (float)width;
    }
}

// Leaf painter callback: pushes a clip rectangle on the CoreGraphics state stack.
static void hk_dt_push_clip(void *ctxPtr, float x, float y, float w, float h) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg) return;
    CGContextSaveGState(c->cg);
    CGContextClipToRect(c->cg, CGRectMake(x, y, fmaxf(0.0f, w), fmaxf(0.0f, h)));
}

// Leaf painter callback: pops the CoreGraphics clip state.
static void hk_dt_pop_clip(void *ctxPtr) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg) return;
    CGContextRestoreGState(c->cg);
}

// Leaf painter callback: draws 16x16-grid DevTools panel vector icons matching devtools.py.
static void hk_dt_draw_icon(void *ctxPtr, HokkaDevToolsPanel iconId,
                            float x, float y, float size, uint32_t argb) {
    HkDtCgCtx *c = (HkDtCgCtx *)ctxPtr;
    if (!c || !c->cg || size <= 0.0f) return;

    CGContextRef cg = c->cg;
    CGFloat u = size / 16.0;
    CGContextSaveGState(cg);
    hk_dt_set_color(cg, argb, 1, 1.0);
    CGContextSetLineWidth(cg, 1.3 * u);
    CGContextSetLineCap(cg, kCGLineCapRound);
    CGContextSetLineJoin(cg, kCGLineJoinRound);
    CGContextTranslateCTM(cg, x, y);
    CGContextBeginPath(cg);

    switch (iconId) {
    case HOKKA_DT_PANEL_SAYFA:
        CGContextAddRect(cg, CGRectMake(2.5 * u, 3.5 * u, 11.0 * u, 9.0 * u));
        CGContextMoveToPoint(cg, 2.5 * u, 6.0 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 6.0 * u);
        break;
    case HOKKA_DT_PANEL_KONSOL:
        CGContextMoveToPoint(cg, 3.0 * u, 4.5 * u);
        CGContextAddLineToPoint(cg, 6.0 * u, 7.5 * u);
        CGContextAddLineToPoint(cg, 3.0 * u, 10.5 * u);
        CGContextMoveToPoint(cg, 8.0 * u, 11.5 * u);
        CGContextAddLineToPoint(cg, 13.0 * u, 11.5 * u);
        break;
    case HOKKA_DT_PANEL_AG:
        CGContextAddEllipseInRect(cg, CGRectMake(2.5 * u, 2.5 * u, 11.0 * u, 11.0 * u));
        CGContextMoveToPoint(cg, 2.5 * u, 8.0 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 8.0 * u);
        CGContextMoveToPoint(cg, 8.0 * u, 2.5 * u);
        CGContextAddCurveToPoint(cg, 5.6 * u, 4.5 * u, 5.6 * u, 11.5 * u, 8.0 * u, 13.5 * u);
        CGContextMoveToPoint(cg, 8.0 * u, 2.5 * u);
        CGContextAddCurveToPoint(cg, 10.4 * u, 4.5 * u, 10.4 * u, 11.5 * u, 8.0 * u, 13.5 * u);
        break;
    case HOKKA_DT_PANEL_KOD:
        CGContextMoveToPoint(cg, 6.0 * u, 4.0 * u);
        CGContextAddLineToPoint(cg, 2.5 * u, 8.0 * u);
        CGContextAddLineToPoint(cg, 6.0 * u, 12.0 * u);
        CGContextMoveToPoint(cg, 10.0 * u, 4.0 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 8.0 * u);
        CGContextAddLineToPoint(cg, 10.0 * u, 12.0 * u);
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        CGContextAddEllipseInRect(cg, CGRectMake(2.5 * u, 2.5 * u, 11.0 * u, 11.0 * u));
        CGContextMoveToPoint(cg, 8.0 * u, 5.0 * u);
        CGContextAddLineToPoint(cg, 8.0 * u, 8.0 * u);
        CGContextAddLineToPoint(cg, 10.2 * u, 9.6 * u);
        break;
    case HOKKA_DT_PANEL_BELLEK:
        CGContextAddRect(cg, CGRectMake(3.5 * u, 5.0 * u, 9.0 * u, 6.0 * u));
        CGContextMoveToPoint(cg, 5.5 * u, 3.0 * u); CGContextAddLineToPoint(cg, 5.5 * u, 5.0 * u);
        CGContextMoveToPoint(cg, 8.0 * u, 3.0 * u); CGContextAddLineToPoint(cg, 8.0 * u, 5.0 * u);
        CGContextMoveToPoint(cg, 10.5 * u, 3.0 * u); CGContextAddLineToPoint(cg, 10.5 * u, 5.0 * u);
        CGContextMoveToPoint(cg, 5.5 * u, 11.0 * u); CGContextAddLineToPoint(cg, 5.5 * u, 13.0 * u);
        CGContextMoveToPoint(cg, 8.0 * u, 11.0 * u); CGContextAddLineToPoint(cg, 8.0 * u, 13.0 * u);
        CGContextMoveToPoint(cg, 10.5 * u, 11.0 * u); CGContextAddLineToPoint(cg, 10.5 * u, 13.0 * u);
        break;
    case HOKKA_DT_PANEL_SAHNE:
        CGContextMoveToPoint(cg, 2.5 * u, 5.2 * u);
        CGContextAddLineToPoint(cg, 8.0 * u, 2.6 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 5.2 * u);
        CGContextAddLineToPoint(cg, 8.0 * u, 7.8 * u);
        CGContextClosePath(cg);
        CGContextMoveToPoint(cg, 2.5 * u, 8.2 * u);
        CGContextAddLineToPoint(cg, 8.0 * u, 10.8 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 8.2 * u);
        CGContextMoveToPoint(cg, 2.5 * u, 11.2 * u);
        CGContextAddLineToPoint(cg, 8.0 * u, 13.8 * u);
        CGContextAddLineToPoint(cg, 13.5 * u, 11.2 * u);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        CGContextMoveToPoint(cg, 8.0 * u, 2.5 * u);
        CGContextAddLineToPoint(cg, 13.0 * u, 4.5 * u);
        CGContextAddLineToPoint(cg, 13.0 * u, 7.9 * u);
        CGContextAddCurveToPoint(cg, 13.0 * u, 10.9 * u, 10.8 * u, 12.9 * u, 8.0 * u, 13.9 * u);
        CGContextAddCurveToPoint(cg, 5.2 * u, 12.9 * u, 3.0 * u, 10.9 * u, 3.0 * u, 7.9 * u);
        CGContextAddLineToPoint(cg, 3.0 * u, 4.5 * u);
        CGContextClosePath(cg);
        CGContextMoveToPoint(cg, 5.8 * u, 8.0 * u);
        CGContextAddLineToPoint(cg, 7.4 * u, 9.6 * u);
        CGContextAddLineToPoint(cg, 10.4 * u, 6.4 * u);
        break;
    default: // HOKKA_DT_PANEL_DEPO
        CGContextAddEllipseInRect(cg, CGRectMake(3.0 * u, 2.8 * u, 10.0 * u, 3.6 * u));
        CGContextMoveToPoint(cg, 3.0 * u, 4.6 * u);
        CGContextAddLineToPoint(cg, 3.0 * u, 11.4 * u);
        CGContextAddCurveToPoint(cg, 3.0 * u, 12.4 * u, 5.2 * u, 13.2 * u, 8.0 * u, 13.2 * u);
        CGContextAddCurveToPoint(cg, 10.8 * u, 13.2 * u, 13.0 * u, 12.4 * u, 13.0 * u, 11.4 * u);
        CGContextAddLineToPoint(cg, 13.0 * u, 4.6 * u);
        CGContextMoveToPoint(cg, 3.0 * u, 8.0 * u);
        CGContextAddCurveToPoint(cg, 3.0 * u, 9.0 * u, 5.2 * u, 9.8 * u, 8.0 * u, 9.8 * u);
        CGContextAddCurveToPoint(cg, 10.8 * u, 9.8 * u, 13.0 * u, 9.0 * u, 13.0 * u, 8.0 * u);
        break;
    }

    CGContextStrokePath(cg);
    CGContextRestoreGState(cg);
}

// Flipped CoreGraphics canvas hosted inside HokkaDevToolsView's glass surface.
@interface HokkaDevToolsCanvasView : NSView
@property (nonatomic, weak) HokkaDevToolsView *owner;
@property (nonatomic, strong) NSTimer *blinkTimer;
@end

@implementation HokkaDevToolsCanvasView

// Blinks the caret only while the editor has the keyboard; the timer stops itself.
- (void)syncBlinkTimer {
    HokkaDevToolsView *own = self.owner;
    if (self.blinkTimer || !own || !own.uiState || !own.uiState->code_focused) return;
    __weak HokkaDevToolsCanvasView *weakSelf = self;
    self.blinkTimer = [NSTimer scheduledTimerWithTimeInterval:0.53 repeats:YES block:^(NSTimer *t) {
        HokkaDevToolsCanvasView *s = weakSelf;
        HokkaDevToolsView *o = s.owner;
        if (!s || !o || !o.uiState || !hokka_devtools_ui_on_blink(o.uiState)) {
            [t invalidate];
            s.blinkTimer = nil;
            return;
        }
        [s repaint];
    }];
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        [self addTrackingArea:[[NSTrackingArea alloc]
            initWithRect:NSZeroRect
                 options:(NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                          NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                   owner:self
                userInfo:nil]];
        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityGroupRole;
        self.accessibilityLabel = @"Hokka Geliştirici Araçları";
    }
    return self;
}

- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return NO; }
- (BOOL)acceptsFirstResponder { return YES; }

// Draws the pane again: through the frame for an input layer, else itself.
- (void)repaint {
    HokkaDevToolsView *own = self.owner;
    if (own.repaint) own.repaint();
    else [self setNeedsDisplay:YES];
}

- (int)resolvedDark {
    HokkaDevToolsView *own = self.owner;
    if (own && own.devTools) {
        HokkaDevToolsColorScheme cs = own.devTools->ortam.color_scheme;
        if (cs == HOKKA_DT_SCHEME_DARK) return 1;
        if (cs == HOKKA_DT_SCHEME_LIGHT) return 0;
    }
    return HKIsDarkAppearance(self.effectiveAppearance) ? 1 : 0;
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState || own.repaint) return;   // an input layer paints nothing

    CGContextRef cg = [NSGraphicsContext currentContext].CGContext;
    if (!cg) return;

    int dark = [self resolvedDark];
    HokkaDevToolsPalette pal = hokka_devtools_palette(dark);
    HkDtCgCtx ctx = {
        .cg = cg,
        .viewW = (float)self.bounds.size.width,
        .viewH = (float)self.bounds.size.height,
        .paneARGB = pal.pane,
        .dark = dark,
    };
    HokkaDevToolsPainter painter = {
        .ctx = &ctx,
        .fill_rect = hk_dt_fill_rect,
        .fill_rounded_rect = hk_dt_fill_rrect,
        .stroke_rounded_rect = hk_dt_stroke_rrect,
        .draw_line = hk_dt_draw_line,
        .draw_text = hk_dt_draw_text,
        .measure_text = hk_dt_measure_text,
        .push_clip = hk_dt_push_clip,
        .pop_clip = hk_dt_pop_clip,
        .draw_icon = hk_dt_draw_icon,
    };
    hokka_devtools_ui_render(own.uiState, own.devTools, &painter,
                             ctx.viewW, ctx.viewH, dark);
}

- (void)dispatchAction:(HokkaDevToolsAction)act {
    [self syncBlinkTimer];
    if (act.kind == HOKKA_DT_ACT_NONE) return;
    [self repaint];
    HokkaDevToolsView *own = self.owner;
    if (act.kind != HOKKA_DT_ACT_REDRAW && own && own.onAction) {
        own.onAction(act);
    }
    if (own && own.onPointer) own.onPointer();
}

- (int)dtModsFromEvent:(NSEvent *)event {
    NSEventModifierFlags f = event.modifierFlags;
    int mods = 0;
    if (f & NSEventModifierFlagShift)   mods |= HOKKA_DT_MOD_SHIFT;
    if (f & NSEventModifierFlagControl) mods |= HOKKA_DT_MOD_CTRL;
    if (f & NSEventModifierFlagOption)  mods |= HOKKA_DT_MOD_ALT;
    if (f & NSEventModifierFlagCommand) mods |= HOKKA_DT_MOD_META;
    return mods;
}

- (void)mouseDown:(NSEvent *)event {
    [self.window makeFirstResponder:self];
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState) return;
    if (event.modifierFlags & NSEventModifierFlagControl) { [self rightMouseDown:event]; return; }
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    int mods = (event.modifierFlags & NSEventModifierFlagShift) ? HOKKA_DT_MOD_SHIFT : 0;
    if (hokka_devtools_ui_on_press(own.uiState, own.devTools, (float)p.x, (float)p.y,
                                   mods, (int)event.clickCount)) {
        HokkaDevToolsAction redraw = { HOKKA_DT_ACT_REDRAW, 0, {0} };
        [self dispatchAction:redraw];
        return;
    }
    HokkaDevToolsAction act = hokka_devtools_ui_on_click(own.uiState, own.devTools,
                                                         (float)p.x, (float)p.y);
    [self dispatchAction:act];
}

// Opens the explorer / element / editor context menu.
- (void)rightMouseDown:(NSEvent *)event {
    [self.window makeFirstResponder:self];
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState) return;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    [self dispatchAction:hokka_devtools_ui_on_context(own.uiState, own.devTools, (float)p.x, (float)p.y)];
}

// Extends a mouse selection started in the code editor.
- (void)mouseDragged:(NSEvent *)event {
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState) return;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    int moved = hokka_devtools_ui_on_drag(own.uiState, own.devTools, (float)p.x, (float)p.y);
    if (!moved) return;
    // 2 = the side panel's width changed: the same-mode action relays the window out.
    HokkaDevToolsAction act = { moved == 2 ? HOKKA_DT_ACT_SET_WINDOW_MODE : HOKKA_DT_ACT_REDRAW,
                                moved == 2 ? (int)own.uiState->window_mode : 0, {0} };
    [self dispatchAction:act];
}

- (void)mouseMoved:(NSEvent *)event {
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.uiState) return;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    if (hokka_devtools_ui_on_mouse_move(own.uiState, (float)p.x, (float)p.y)) {
        [self repaint];
    }
    switch (hokka_devtools_ui_cursor(own.uiState)) {
    case HOKKA_DT_CURSOR_COL:  [[NSCursor resizeLeftRightCursor] set]; break;
    case HOKKA_DT_CURSOR_ROW:  [[NSCursor resizeUpDownCursor] set]; break;
    case HOKKA_DT_CURSOR_TEXT: [[NSCursor IBeamCursor] set]; break;
    default:                   [[NSCursor arrowCursor] set]; break;
    }
    if (own.onPointer) own.onPointer();
}

// Leaving the panel ends its hover and the page highlight it caused.
- (void)mouseExited:(NSEvent *)event {
    (void)event;
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.uiState) return;
    if (hokka_devtools_ui_on_mouse_move(own.uiState, -1.0f, -1.0f)) [self repaint];
    if (own.onPointer) own.onPointer();
}

- (void)scrollWheel:(NSEvent *)event {
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.uiState) return;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    CGFloat dy = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY : (event.scrollingDeltaY * 18.0);
    CGFloat dx = event.hasPreciseScrollingDeltas ? event.scrollingDeltaX : (event.scrollingDeltaX * 18.0);
    BOOL moved = hokka_devtools_ui_on_wheel(own.uiState, (float)p.x, (float)p.y, (float)dy) != 0;
    // AppKit's positive X means "show what is to the left"; the UI wants the opposite sign.
    if (dx != 0.0 && hokka_devtools_ui_on_hwheel(own.uiState, (float)p.x, (float)p.y, (float)-dx)) moved = YES;
    if (moved) [self repaint];
    if (own.onPointer) own.onPointer();
}

- (BOOL)performKeyEquivalent:(NSEvent *)event {
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState) return [super performKeyEquivalent:event];
    if (self.window.firstResponder != self) return [super performKeyEquivalent:event];

    NSEventModifierFlags f = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    NSString *chars = event.charactersIgnoringModifiers.lowercaseString;
    if ((f & NSEventModifierFlagCommand) && !(f & NSEventModifierFlagOption)) {
        if ([chars isEqualToString:@"k"]) {
            HokkaDevToolsAction act = hokka_devtools_ui_on_key(own.uiState, own.devTools, 'K',
                                                               [self dtModsFromEvent:event]);
            [self dispatchAction:act];
            return YES;
        }
        if (chars.length == 1) {
            unichar ch = [chars characterAtIndex:0];
            if (ch >= 'a' && ch <= 'z') {   // Kod editor: Cmd+Z/Y/A/C/X/V/S (NONE falls through to menus)
                HokkaDevToolsAction act = hokka_devtools_ui_on_key(own.uiState, own.devTools, (int)(ch - 32),
                                                                   [self dtModsFromEvent:event]);
                if (act.kind != HOKKA_DT_ACT_NONE) {
                    [self dispatchAction:act];
                    return YES;
                }
            }
            if (ch >= '1' && ch <= '9') {
                HokkaDevToolsAction act = hokka_devtools_ui_on_key(own.uiState, own.devTools, (int)ch,
                                                                   [self dtModsFromEvent:event]);
                [self dispatchAction:act];
                return YES;
            }
        }
    }
    return [super performKeyEquivalent:event];
}

- (void)keyDown:(NSEvent *)event {
    HokkaDevToolsView *own = self.owner;
    if (!own || !own.devTools || !own.uiState) {
        [super keyDown:event];
        return;
    }

    int mods = [self dtModsFromEvent:event];
    unichar ch = event.charactersIgnoringModifiers.length > 0
                     ? [event.charactersIgnoringModifiers characterAtIndex:0]
                     : 0;
    int keyCode = 0;
    if (ch == 27)                                     keyCode = HOKKA_DT_KEY_ESCAPE;
    else if (ch == '\r' || ch == '\n' || ch == 3)     keyCode = HOKKA_DT_KEY_RETURN;
    else if (ch == 127 || ch == 8 || ch == NSDeleteCharacter) keyCode = HOKKA_DT_KEY_BACKSPACE;
    else if (ch == '\t' || ch == NSBackTabCharacter)   keyCode = HOKKA_DT_KEY_TAB;
    else if (ch == NSUpArrowFunctionKey)              keyCode = HOKKA_DT_KEY_UP;
    else if (ch == NSDownArrowFunctionKey)            keyCode = HOKKA_DT_KEY_DOWN;
    else if (ch == NSLeftArrowFunctionKey)            keyCode = HOKKA_DT_KEY_LEFT;
    else if (ch == NSRightArrowFunctionKey)           keyCode = HOKKA_DT_KEY_RIGHT;
    else if (ch == NSHomeFunctionKey)                 keyCode = HOKKA_DT_KEY_HOME;
    else if (ch == NSEndFunctionKey)                  keyCode = HOKKA_DT_KEY_END;
    else if (ch == NSPageUpFunctionKey)               keyCode = HOKKA_DT_KEY_PGUP;
    else if (ch == NSPageDownFunctionKey)             keyCode = HOKKA_DT_KEY_PGDN;
    else if (ch == NSDeleteFunctionKey)               keyCode = HOKKA_DT_KEY_DELETE;
    else if (ch < 128)                                keyCode = (int)ch;

    if (keyCode != 0) {
        HokkaDevToolsAction act = hokka_devtools_ui_on_key(own.uiState, own.devTools, keyCode, mods);
        if (act.kind != HOKKA_DT_ACT_NONE) {
            [self dispatchAction:act];
            return;
        }
    }

    if (!(mods & (HOKKA_DT_MOD_CTRL | HOKKA_DT_MOD_META)) && event.characters.length > 0) {
        NSData *utf32 = [event.characters dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
        const uint32_t *cps = (const uint32_t *)utf32.bytes;
        NSUInteger count = utf32.length / sizeof(uint32_t);
        BOOL handled = NO;
        for (NSUInteger i = 0; i < count; i++) {
            uint32_t cp = cps[i];
            if (cp < 32u || cp == 127u) continue;
            HokkaDevToolsAction act = hokka_devtools_ui_on_char(own.uiState, own.devTools, cp);
            if (act.kind != HOKKA_DT_ACT_NONE) {
                [self dispatchAction:act];
                handled = YES;
            }
        }
        if (handled) return;
    }

    [super keyDown:event];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self repaint];
}

@end

@interface HokkaDevToolsView ()
@property (nonatomic, strong) NSView *glassContainer;
@property (nonatomic, strong) HokkaDevToolsCanvasView *canvas;
@end

@implementation HokkaDevToolsView

- (instancetype)initWithFrame:(NSRect)frame {
    return [self initWithFrame:frame cornerRadius:0.0];
}

- (instancetype)initWithFrame:(NSRect)frame cornerRadius:(CGFloat)cornerRadius {
    self = [super initWithFrame:frame];
    if (self) {
        NSView *inner = nil;
        _glassContainer = HKMakeGlassView(self.bounds, cornerRadius,
                                          NSVisualEffectMaterialSidebar,
                                          NSVisualEffectBlendingModeBehindWindow,
                                          &inner);
        _glassContainer.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [self addSubview:_glassContainer];

        _canvas = [[HokkaDevToolsCanvasView alloc] initWithFrame:inner.bounds];
        _canvas.owner = self;
        _canvas.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [inner addSubview:_canvas];
    }
    return self;
}

- (instancetype)initInputLayerWithFrame:(NSRect)frame repaint:(void (^)(void))repaint {
    self = [super initWithFrame:frame];
    if (self) {
        _repaint = [repaint copy];
        _canvas = [[HokkaDevToolsCanvasView alloc] initWithFrame:self.bounds];
        _canvas.owner = self;
        _canvas.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [self addSubview:_canvas];
    }
    return self;
}

- (void)refresh {
    [self.canvas repaint];
}

- (void)focusDevTools {
    [self.window makeFirstResponder:self.canvas];
}

@end
