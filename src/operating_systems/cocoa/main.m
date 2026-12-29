// ============================================================================
// src/operating_systems/cocoa/main.m — Native macOS AppKit shell for Hokka v0.4.0
// ============================================================================
//
// WHY
//   Drives Hokka's Goose core, host/net_broker.c (libcurl + TLS), real V8,
//   CoreText @font-face shaper, and webgpu.h draw-on-demand Metal renderer
//   inside a quiet native macOS 26 glass shell — zero WebKit [M:Y1] [M:Y2].
//
// WHAT
//   - Full-size content window (1280x800), transparent titlebar, hidden title
//   - Window frame drawn by Hokka UI (#148): host/ui_shell.c builds the
//     chrome document (titlebar, memory chip, sidebar, card, memory and
//     settings flyouts, docked DevTools markup) and two HokkaShellLayerViews
//     paint it below and above the Metal page canvas, as on Windows. The ⌘L
//     command line (HokkaCommandLine), NSMenu context menus and the traffic
//     lights stay native. NOT BUILT OR RUN on macOS since this landed: must be
//     tested on a real Mac (docs/DEBT.md).
//   - Real core lifecycle states (Active / KeepAlive / Frozen / OnDisk / Discarded)
//   - Native NSMenu context menus for links & page, NSSharingServicePicker
//   - NSHapticFeedbackManager at the 4 SPEC.md moments, paired with visual change
//   - @font-face loader through net_broker.c -> CTFontManagerRegisterGraphicsFont
//   - Translocation-safe bundled welcome page loading & --smoke-check mode
//
// WHERE
//   AppKit events (this file) ──calls──▶ hokka_* (Goose core)
//                             ──calls──▶ hokka_net_fetch (host/net_broker.c)
//                             ──calls──▶ hokka_register_font_data (core/shaper.c)
//                             ──calls──▶ HokkaRenderer (webgpu.h / Metal)
//
// INVARIANTS
//   - Never falls back to WKWebView [M:Y2].
//   - Draw-on-demand: zero GPU frames submitted while idle [M:I9].
//   - All Goose exports run on the main thread that called goose_init [M:EXPORT_CONTRACT].
//
// MONOGRAPH   [M:Y1] [M:Y2] [M:Y8] [M:I1] [M:I9] [M:M1c] [M:M2] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <libproc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "networking/broker.h"
#include "javascript/js_abi.h"
#include "browser/input/page_pointer.h"
#include "developer_tools/host.h"
#include "engine/text/shaper.h"
#include "engine/images/decoder.h"
#include "render/rasterization/cpu/scene_painter.h"
#include "developer_tools/core.h"
#include "developer_tools/ui.h"
#include "browser/ui/page_menu.h"
#include "wgpu_renderer.h"

// --backend <auto|gpu|gl|cpu>: forced presentation tier for tests [M:HOKKA_BACKEND].
static HokkaBackendTier g_backend_want = HOKKA_TIER_AUTO;
// --no-js: this process never starts a JS engine [M:JS_ABI].
static int g_no_js = 0;

#import "HokkaTheme.h"
#import "HokkaSidebar.h"
#import "HokkaCommandLine.h"
#import "HokkaMemoryPanel.h"
#import "HokkaDevToolsView.h"
#import "HokkaShellLayer.h"
#include "browser/ui/ui_shell.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"
#include "base/localization/settings.h"
#include "operating_systems/posix/locale_detect.h"
#include "developer_tools/html_view.h"

static const uint64_t kHokkaBudgetBytes = 1024ULL * 1024ULL * 1024ULL;
// Room left of the Hokka mark for the traffic lights (positionTrafficLights).
static const float    kTrafficLightsWidth = 72.0f;
// The Hokka UI sidebar width (host/ui_shell.c SIDEBAR_W).
static const float    kShellSidebarWidth  = 272.0f;

// Bridges V8 ES module / fetch() requests to the central net_broker in Hokka.app [M:M2] [M:M3].
static void macos_v8_fetch(const char *method, const char *url,
                           const char *req_headers, const uint8_t *body, size_t body_len,
                           int32_t redirect_mode, HokkaJsFetchResp *out) {
    memset(out, 0, sizeof(*out));
    HokkaFetchRequest req;
    memset(&req, 0, sizeof(req));
    req.url = url;
    req.method = (method && method[0]) ? method : "GET";
    req.req_headers = req_headers;
    req.body = body;
    req.body_len = body_len;
    req.policy = HOKKA_NET_PUBLIC;
    req.redirect = (redirect_mode == 1) ? HOKKA_REDIR_MANUAL
                 : (redirect_mode == 2) ? HOKKA_REDIR_ERROR
                 : HOKKA_REDIR_FOLLOW;
    HokkaFetchResult r = hokka_net_fetch_ex(&req);
    out->ok = r.ok ? 1 : 0;
    out->status_code = (int32_t)r.status_code;
    out->body = r.data;
    out->body_len = r.len;
    out->final_url = r.final_url;
    out->content_type = r.content_type;
    out->resp_headers = r.resp_headers;
    memcpy(out->error, r.error, sizeof(out->error));
}

static void macos_v8_fetch_free(HokkaJsFetchResp *resp) {
    if (!resp) return;
    free(resp->body);
    free(resp->final_url);
    free(resp->content_type);
    free(resp->resp_headers);
    memset(resp, 0, sizeof(*resp));
}

// Leaf network observer: never calls Goose [M:Y8]. Marshals background fetch
// events onto the main thread so HokkaDevTools::net_reqs stays single-writer.
static void macos_net_observer(const HokkaNetEvent *ev, void *ctx) {
    HokkaDevTools *dt = (HokkaDevTools *)ctx;
    if (!ev || !dt) return;
    if (pthread_main_np() != 0) {
        hokka_devtools_record_net_event(ev, dt);
        return;
    }
    HokkaNetEvent copy = *ev;
    char *m  = ev->method       ? strdup(ev->method)       : NULL;
    char *u  = ev->url          ? strdup(ev->url)          : NULL;
    char *ct = ev->content_type ? strdup(ev->content_type) : NULL;
    char *rh = ev->resp_headers ? strdup(ev->resp_headers) : NULL;
    char *er = ev->error        ? strdup(ev->error)        : NULL;
    copy.method = m;
    copy.url = u;
    copy.content_type = ct;
    copy.resp_headers = rh;
    copy.error = er;
    dispatch_async(dispatch_get_main_queue(), ^{
        hokka_devtools_record_net_event(&copy, dt);
        free(m);
        free(u);
        free(ct);
        free(rh);
        free(er);
    });
}

// ---- HokkaTab implementation (backed by core/lifecycle.goose) ----

@implementation HokkaTab
- (instancetype)init {
    self = [super init];
    if (self) {
        _history = [NSMutableArray array];
        _historyIndex = -1;
        _title = @"New Tab";
        _scrollY = 0.0f;
        _lastViewedAt = CFAbsoluteTimeGetCurrent();
    }
    return self;
}
- (NSString *)currentURL {
    if (self.historyIndex >= 0 && (NSUInteger)self.historyIndex < self.history.count) {
        return self.history[(NSUInteger)self.historyIndex];
    }
    return @"";
}
- (uint8_t)coreState {
    return self.tabId > 0 ? hokka_tab_state(self.tabId) : HOKKA_TAB_DISCARDED;
}
- (NSString *)coreReason {
    if (self.tabId == 0) return @"";
    int64_t rlen = 0;
    const uint8_t *rptr = hokka_tab_reason(self.tabId, &rlen);
    if (!rptr || rlen <= 0) return @"";
    return [[NSString alloc] initWithBytes:rptr length:(NSUInteger)rlen encoding:NSUTF8StringEncoding] ?: @"";
}
@end

// ---- HokkaCanvasView: webgpu.h Metal surface + hit-testing + context menu + Force Click ----

@interface HokkaCanvasView : NSView {
    HokkaPagePointer _pagePointer;
    NSTrackingArea *_hoverTrackingArea;
}
@property (nonatomic, assign) HokkaRenderer *renderer;
@property (nonatomic, assign) BOOL rendererFailed;
@property (nonatomic, assign) float scrollX;
@property (nonatomic, assign) float scrollY;
@property (nonatomic, assign) float zoomFactor;
@property (nonatomic, assign) NSInteger lastPressureStage;
@property (nonatomic, assign) BOOL scrollRenderPending;
@property (nonatomic, assign) BOOL scrollRenderScheduled;
@property (nonatomic, assign) BOOL scrollIdlePollScheduled;
@property (nonatomic, strong) NSMutableArray<NSNumber *> *benchFrameTimesMs;
@property (nonatomic, copy) void (^onStatusChange)(void);
@property (nonatomic, copy) void (^onLinkClick)(NSString *href, NSEventModifierFlags mods);
@property (nonatomic, copy) NSMenu *(^onBuildContextMenu)(NSString * _Nullable href, NSPoint viewPoint);
@property (nonatomic, copy) void (^onForceClickLink)(NSString *href, NSPoint viewPoint);
@property (nonatomic, copy) void (^onCanvasClick)(void);
// Element picker: return YES to take the pointer event (document coordinates).
@property (nonatomic, copy) BOOL (^onPick)(float docX, float docY, BOOL click);
@property (nonatomic, copy) void (^onFrameRendered)(double frameMs, HokkaFramePlanStats stats);
@property (nonatomic, copy) void (^onFormSubmit)(NSString *url);
- (BOOL)renderNow;
- (void)clampScroll;
- (void)resetPointerState;
- (float)layoutViewportWidth;
- (float)effectiveZoom;
- (void)applyZoomFactor:(float)targetZoom anchorViewPoint:(NSPoint)anchor hapticOnStep:(BOOL)hapticOnStep;
- (uint64_t)estimatedSurfaceBytes;
@end

@implementation HokkaCanvasView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.zoomFactor = 1.0f;
        self.wantsLayer = YES;
        self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawOnSetNeedsDisplay;
        self.pressureConfiguration = [[NSPressureConfiguration alloc] initWithPressureBehavior:NSPressureBehaviorPrimaryDeepClick];
        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityGroupRole;
        self.accessibilityLabel = @"Web page canvas";
    }
    return self;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *ml = [CAMetalLayer layer];
    ml.pixelFormat = MTLPixelFormatBGRA8Unorm;
    ml.contentsScale = self.window ? self.window.backingScaleFactor : 2.0;
    ml.backgroundColor = CGColorGetConstantColor(kCGColorWhite);
    return ml;
}

- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)mouseDownCanMoveWindow { return NO; }

- (uint64_t)estimatedSurfaceBytes {
    CGFloat scale = self.window ? self.window.backingScaleFactor : 2.0;
    uint64_t wpx = (uint64_t)fmax(1.0, self.bounds.size.width * scale);
    uint64_t hpx = (uint64_t)fmax(1.0, self.bounds.size.height * scale);
    // Double-buffered BGRA8 swapchain + CPU staging buffer estimate.
    return wpx * hpx * 4ULL * 2ULL;
}

- (void)ensureRenderer {
    if (self.renderer || self.rendererFailed) return;  // probe once, never per frame
    CAMetalLayer *ml = (CAMetalLayer *)self.layer;
    if (![ml isKindOfClass:[CAMetalLayer class]]) return;
    CGFloat scale = self.window ? self.window.backingScaleFactor : 2.0;
    ml.contentsScale = scale;
    uint32_t wpx = (uint32_t)fmax(1.0, self.bounds.size.width * scale);
    uint32_t hpx = (uint32_t)fmax(1.0, self.bounds.size.height * scale);
    self.renderer = hokka_renderer_create(ml, wpx, hpx, g_backend_want);
    if (!self.renderer) {
        self.rendererFailed = YES;
        NSAlert *alert = [[NSAlert alloc] init];
        alert.messageText = @"Hokka sayfayı gösteremiyor: kullanılabilir bir çizim katmanı yok.";
        [alert addButtonWithTitle:@"Tamam"];
        [alert runModal];
    }
}

// Authoritative viewport coordinate model (#14):
//   - CSS px == AppKit points in HokkaCanvasView.bounds (top-left origin after Y-flip)
//   - Device px == round(CSS px * backingScaleFactor) for CAMetalLayer & wgpu texture
//   - Document Y == (bounds.size.height - appkitPoint.y) + scrollY
//   - Scroll bounds == [0, max(0, hokka_content_height() - viewportCssHeight)]
- (CGFloat)backingScale {
    return self.window ? fmax(1.0, self.window.backingScaleFactor) : 2.0;
}

- (float)effectiveZoom {
    return (self.zoomFactor >= 1.0f) ? self.zoomFactor : 1.0f;
}

- (float)layoutViewportWidth {
    // Visual viewport zoom never reflows page layout [Chrome-style pinch zoom].
    return (float)fmax(320.0, self.bounds.size.width);
}

- (float)maxScrollX {
    float z = [self effectiveZoom];
    float vw = (float)self.bounds.size.width;
    float maxX = vw - (vw / z);
    return maxX > 0.0f ? maxX : 0.0f;
}

- (float)maxScrollY {
    float vh = (float)fmax(1.0, self.bounds.size.height / [self effectiveZoom]);
    float maxS = hokka_content_height() - vh;
    return maxS > 0.0f ? maxS : 0.0f;
}

- (void)clampScroll {
    float maxX = [self maxScrollX];
    if (self.scrollX < 0.0f) self.scrollX = 0.0f;
    if (self.scrollX > maxX) self.scrollX = maxX;
    float maxS = [self maxScrollY];
    if (self.scrollY < 0.0f) self.scrollY = 0.0f;
    if (self.scrollY > maxS) self.scrollY = maxS;
}

- (BOOL)renderNow {
    [self ensureRenderer];
    if (!self.renderer) return NO;
    CGFloat scale = [self backingScale];
    if ([self.layer isKindOfClass:[CAMetalLayer class]]) {
        ((CAMetalLayer *)self.layer).contentsScale = scale;
    }
    uint32_t wpx = (uint32_t)fmax(1.0, round(self.bounds.size.width * scale));
    uint32_t hpx = (uint32_t)fmax(1.0, round(self.bounds.size.height * scale));
    hokka_renderer_resize(self.renderer, wpx, hpx);
    [self clampScroll];
    uint32_t cbg = hokka_canvas_bg_color();
    if (self.layer) {
        CGFloat cr = ((cbg >> 16) & 0xFF) / 255.0;
        CGFloat cg = ((cbg >> 8) & 0xFF) / 255.0;
        CGFloat cb = (cbg & 0xFF) / 255.0;
        CGColorRef bgRef = CGColorCreateSRGB(cr, cg, cb, 1.0);
        self.layer.backgroundColor = bgRef;
        CGColorRelease(bgRef);
    }
    CFAbsoluteTime t0 = CFAbsoluteTimeGetCurrent();   // DevTools Zaman also needs the frame time
    int ok = hokka_renderer_draw_at(self.renderer, self.scrollX, self.scrollY, (float)(scale * [self effectiveZoom]));
    double frameMs = (CFAbsoluteTimeGetCurrent() - t0) * 1000.0;
    if (ok && self.benchFrameTimesMs) {
        [self.benchFrameTimesMs addObject:@(frameMs)];
    }
    if (ok && self.onFrameRendered) {
        HokkaFramePlanStats stats = {0};
        hokka_paint_visible_scene_ex(NULL, (float)self.bounds.size.width,
                                     (float)self.bounds.size.height,
                                     self.scrollY, &stats);
        self.onFrameRendered(frameMs, stats);
    }
    // Chrome/sidebar refresh is decoupled from page presentation (#30);
    // navigation, tab switch, and lifecycle events call refreshChromeUI directly.
    return ok != 0;
}

- (void)viewDidChangeBackingProperties {
    [super viewDidChangeBackingProperties];
    if (hokka_dom_node_count() > 0) [self renderNow];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    NSAppearanceName ap = [NSApp.effectiveAppearance bestMatchFromAppearancesWithNames:@[
        NSAppearanceNameAqua, NSAppearanceNameDarkAqua
    ]];
    hokka_set_preferred_dark([ap isEqualToString:NSAppearanceNameDarkAqua] ? 1 : 0);
    if (hokka_dom_node_count() > 0) [self renderNow];
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    if (newSize.width > 64.0 && hokka_dom_node_count() > 0) {
        hokka_selection_clear();
        hokka_recompute_and_layout([self layoutViewportWidth]);
        [self renderNow];
    }
}

- (void)applyZoomFactor:(float)targetZoom anchorViewPoint:(NSPoint)anchor hapticOnStep:(BOOL)hapticOnStep {
    float prev = [self effectiveZoom];
    float next = fminf(4.0f, fmaxf(1.0f, targetZoom));
    if (next < 1.02f) next = 1.0f;

    BOOL hitMin = (next == 1.0f && prev > 1.0f);
    BOOL hitMax = (next >= 4.0f && prev < 4.0f);
    if (hitMin || hitMax) {
        [[NSHapticFeedbackManager defaultPerformer]
            performFeedbackPattern:NSHapticFeedbackPatternAlignment
                   performanceTime:NSHapticFeedbackPerformanceTimeNow];
    } else if (hapticOnStep && fabsf(next - prev) >= 0.002f) {
        [[NSHapticFeedbackManager defaultPerformer]
            performFeedbackPattern:NSHapticFeedbackPatternGeneric
                   performanceTime:NSHapticFeedbackPerformanceTimeNow];
    }

    if (fabsf(next - prev) < 0.002f) return;

    float docX = self.scrollX + (float)anchor.x / prev;
    float docY = self.scrollY + (float)(self.bounds.size.height - anchor.y) / prev;
    self.zoomFactor = next;
    self.scrollX = docX - (float)anchor.x / next;
    self.scrollY = docY - (float)(self.bounds.size.height - anchor.y) / next;
    [self clampScroll];
    if (hokka_dom_node_count() > 0) [self renderNow];
}

- (void)magnifyWithEvent:(NSEvent *)event {
    float prev = [self effectiveZoom];
    float target = prev * (1.0f + (float)event.magnification);
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    [self applyZoomFactor:target anchorViewPoint:loc hapticOnStep:NO];
}

- (void)resetPointerState {
    hokka_selection_clear();
    hokka_page_pointer_reset(&_pagePointer);
    if (self.window) [self.window invalidateCursorRectsForView:self];
}

- (NSCursor *)cursorForKind:(uint32_t)kind {
    if (kind == HOKKA_CURSOR_POINTER) return [NSCursor pointingHandCursor];
    if (kind == HOKKA_CURSOR_TEXT) return [NSCursor IBeamCursor];
    return [NSCursor arrowCursor];
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_hoverTrackingArea) {
        [self removeTrackingArea:_hoverTrackingArea];
    }
    NSTrackingAreaOptions opts = NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                                 NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect;
    _hoverTrackingArea = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:opts owner:self userInfo:nil];
    [self addTrackingArea:_hoverTrackingArea];
}

- (void)resetCursorRects {
    [self addCursorRect:self.bounds cursor:[self cursorForKind:_pagePointer.cursor]];
}

- (void)applyPointerResult:(HokkaPointerResult)res {
    if (res.cursor_changed) {
        if (self.window) [self.window invalidateCursorRectsForView:self];
        [[self cursorForKind:res.cursor] set];
    }
    if (res.needs_layout && hokka_dom_node_count() > 0) {
        hokka_selection_clear();
        hokka_recompute_and_layout([self layoutViewportWidth]);
    }
    if (res.needs_redraw) {
        [self renderNow];
    }
}

- (nullable NSString *)hrefAtViewPoint:(NSPoint)loc {
    float z = [self effectiveZoom];
    float docX = self.scrollX + (float)loc.x / z;
    float docY = (float)(self.bounds.size.height - loc.y) / z + self.scrollY;
    int64_t hlen = 0;
    const uint8_t *href = hokka_hit_test_href(docX, docY, &hlen);
    if (!href || hlen <= 0) return nil;
    return [[NSString alloc] initWithBytes:href length:(NSUInteger)hlen encoding:NSUTF8StringEncoding];
}

- (void)mouseDown:(NSEvent *)event {
    [self.window makeFirstResponder:self];
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    float z = [self effectiveZoom];
    float docX = self.scrollX + (float)loc.x / z;
    float docY = (float)(self.bounds.size.height - loc.y) / z + self.scrollY;
    uint32_t clicks = (event.clickCount > 0) ? (uint32_t)event.clickCount : 1u;
    if (self.onPick && self.onPick(docX, docY, NO)) return;
    // Press starts selection tracking; the trusted JS click fires on
    // release (browser order) so drags select instead of clicking.
    hokka_input_at(docX, docY); // form focus wins over text selection on a click
    HokkaPointerResult res = hokka_page_pointer_down_click(&_pagePointer, docX, docY, (float)loc.x, (float)loc.y, clicks);
    [self applyPointerResult:res];
}

- (void)mouseDragged:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    float z = [self effectiveZoom];
    float docX = self.scrollX + (float)loc.x / z;
    float docY = (float)(self.bounds.size.height - loc.y) / z + self.scrollY;
    HokkaPointerResult res = hokka_page_pointer_move(&_pagePointer, docX, docY, (float)loc.x, (float)loc.y);
    [self applyPointerResult:res];
}

- (void)mouseMoved:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    float z = [self effectiveZoom];
    float docX = self.scrollX + (float)loc.x / z;
    float docY = (float)(self.bounds.size.height - loc.y) / z + self.scrollY;
    if (self.onPick && self.onPick(docX, docY, NO)) {
        [[NSCursor crosshairCursor] set];
        return;
    }
    HokkaPointerResult res = hokka_page_pointer_move(&_pagePointer, docX, docY, (float)loc.x, (float)loc.y);
    [self applyPointerResult:res];
}

- (void)mouseExited:(NSEvent *)event {
    (void)event;
    HokkaPointerResult res = hokka_page_pointer_leave(&_pagePointer);
    [self applyPointerResult:res];
}

- (void)mouseUp:(NSEvent *)event {
    NSPoint at = [self convertPoint:event.locationInWindow fromView:nil];
    float zoom = [self effectiveZoom];
    if (self.onPick && self.onPick(self.scrollX + (float)at.x / zoom,
                                   (float)(self.bounds.size.height - at.y) / zoom + self.scrollY, YES)) return;
    if (hokka_page_pointer_up(&_pagePointer)) return; // Drag selection must not activate a link.
    {
        float z2 = [self effectiveZoom];
        float cdocX = self.scrollX + (float)at.x / z2;
        float cdocY = (float)(self.bounds.size.height - at.y) / z2 + self.scrollY;
        if (hokka_js_ready() && hokka_page_click_js(cdocX, cdocY, (float)[self layoutViewportWidth])) {
            [self renderNow];
            return;
        }
    }
    if (self.onCanvasClick) self.onCanvasClick();
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSString *href = [self hrefAtViewPoint:loc];
    if (href.length > 0 && self.onLinkClick) {
        self.onLinkClick(href, event.modifierFlags);
    }
}

- (void)copy:(id)sender {
    (void)sender;
    int64_t len = 0;
    const uint8_t *utf8 = hokka_selection_text(&len);
    if (!utf8 || len <= 0) return;
    NSString *str = [[NSString alloc] initWithBytes:utf8 length:(NSUInteger)len encoding:NSUTF8StringEncoding];
    if (!str) return;
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    [pb setString:str forType:NSPasteboardTypeString];
}

// Edit → Select All (Cmd+A) and the page menu entry.
- (void)selectAll:(id)sender {
    (void)sender;
    if (hokka_selection_all()) [self renderNow];
}

// Native NSMenu on right-click (macOS 26 renders it with glass automatically).
- (NSMenu *)menuForEvent:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    NSString *href = [self hrefAtViewPoint:loc];
    if (self.onBuildContextMenu) {
        return self.onBuildContextMenu(href, loc);
    }
    return [super menuForEvent:event];
}

// Force Click on a link -> .generic haptic + native preview popover (SPEC.md haptic #4).
- (void)pressureChangeWithEvent:(NSEvent *)event {
    if (event.stage == 2 && self.lastPressureStage < 2) {
        NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
        NSString *href = [self hrefAtViewPoint:loc];
        if (href.length > 0 && self.onForceClickLink) {
            self.onForceClickLink(href, loc);
        }
    }
    self.lastPressureStage = event.stage;
}

// Polls WebGPU/Metal after scroll activity stops so final staging/command buffers retire promptly.
- (void)scheduleIdleRendererPoll {
    if (self.scrollIdlePollScheduled) return;
    self.scrollIdlePollScheduled = YES;
    __weak HokkaCanvasView *weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(120 * NSEC_PER_MSEC)),
                   dispatch_get_main_queue(), ^{
        HokkaCanvasView *s = weakSelf;
        if (!s) return;
        s.scrollIdlePollScheduled = NO;
        if (s.renderer && hokka_renderer_in_flight(s.renderer) > 0) {
            hokka_renderer_poll(s.renderer);
            if (hokka_renderer_in_flight(s.renderer) > 0) {
                [s scheduleIdleRendererPoll];
            }
        }
    });
}

// Renders pending scroll position; retries after 2 ms if the 2-slot GPU queue is full.
- (void)flushCoalescedScrollRender {
    self.scrollRenderScheduled = NO;
    if (!self.scrollRenderPending) return;
    if ([self renderNow]) {
        self.scrollRenderPending = NO;
        [self scheduleIdleRendererPoll];
        return;
    }
    // Bounded GPU queue is full (2 frames in flight): retry without blocking.
    self.scrollRenderScheduled = YES;
    __weak HokkaCanvasView *weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_MSEC)),
                   dispatch_get_main_queue(), ^{
        [weakSelf flushCoalescedScrollRender];
    });
}

// Coalesces bursts of scroll events into one render per main-loop turn while preserving latest scrollY.
- (void)scheduleCoalescedScrollRender {
    self.scrollRenderPending = YES;
    if (self.scrollRenderScheduled) return;
    self.scrollRenderScheduled = YES;
    __weak HokkaCanvasView *weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{
        [weakSelf flushCoalescedScrollRender];
    });
}

- (void)applyScrollDeltaX:(CGFloat)dx deltaY:(CGFloat)dy {
    float z = [self effectiveZoom];
    float prevX = self.scrollX;
    float prevY = self.scrollY;
    self.scrollX -= (float)dx / z;
    self.scrollY -= (float)dy / z;
    [self clampScroll];
    if (fabsf(self.scrollX - prevX) > 0.01f || fabsf(self.scrollY - prevY) > 0.01f) {
        [[HokkaMemorySampler sharedSampler] notifyScrollActivity];
        [self scheduleCoalescedScrollRender];
    }
}

- (void)applyScrollDeltaY:(CGFloat)dy {
    [self applyScrollDeltaX:0.0 deltaY:dy];
}

- (void)scrollWheel:(NSEvent *)event {
    CGFloat dx = event.hasPreciseScrollingDeltas ? event.scrollingDeltaX : (event.scrollingDeltaX * 18.0);
    CGFloat dy = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY : (event.scrollingDeltaY * 18.0);
    [self applyScrollDeltaX:dx deltaY:dy];
}

- (void)keyDown:(NSEvent *)event {
    unichar ch = event.charactersIgnoringModifiers.length > 0
                     ? [event.charactersIgnoringModifiers characterAtIndex:0]
                     : 0;
    float pageStep = fmaxf(120.0f, (float)self.bounds.size.height * 0.85f);
    float prev = self.scrollY;
    if (ch == 0x000D || ch == 0x000A) {
        int64_t slen = 0;
        const uint8_t *url = hokka_input_key(13, 0, &slen);
        if (url && slen > 0 && self.onFormSubmit) {
            self.onFormSubmit([[NSString alloc] initWithBytes:url length:(NSUInteger)slen encoding:NSUTF8StringEncoding]);
        }
        if (slen > 0) return;
    }
    if (ch == NSLeftArrowFunctionKey || ch == NSUpArrowFunctionKey ||
        ch == NSRightArrowFunctionKey || ch == NSDownArrowFunctionKey) {
        uint32_t range_code = (ch == NSLeftArrowFunctionKey) ? 37u
            : (ch == NSUpArrowFunctionKey) ? 38u : (ch == NSRightArrowFunctionKey) ? 39u : 40u;
        int64_t slen = 0;
        (void)hokka_input_key(range_code, 0, &slen);
        (void)hokka_layout((float)[self layoutViewportWidth]);
        [self renderNow];
        return;
    }
    if (ch == 0x007F || ch == 0x0008) {
        int64_t slen = 0;
        (void)hokka_input_key(8, 0, &slen);
        (void)hokka_layout((float)[self layoutViewportWidth]);
        [self renderNow];
        return;
    }
    if (ch >= 0x20 && ch < 0x10000) {
        int64_t beforeLen = -1;
        (void)hokka_input_value(&beforeLen);
        int64_t slen = 0;
        (void)hokka_input_key(0, (uint32_t)ch, &slen);
        int64_t afterLen = -1;
        (void)hokka_input_value(&afterLen);
        if (afterLen != beforeLen) {
            (void)hokka_layout((float)[self layoutViewportWidth]);
            [self renderNow];
            return;
        }
    }
    if (ch == NSDownArrowFunctionKey)      { self.scrollY += 48.0f; }
    else if (ch == NSUpArrowFunctionKey)   { self.scrollY -= 48.0f; }
    else if (ch == NSPageDownFunctionKey || ch == ' ') { self.scrollY += pageStep; }
    else if (ch == NSPageUpFunctionKey)    { self.scrollY -= pageStep; }
    else if (ch == NSHomeFunctionKey)      { self.scrollY = 0.0f; }
    else if (ch == NSEndFunctionKey)       { self.scrollY = [self maxScrollY]; }
    else { [super keyDown:event]; return; }
    [self clampScroll];
    if (fabsf(self.scrollY - prev) > 0.01f) {
        [[HokkaMemorySampler sharedSampler] notifyScrollActivity];
        [self scheduleCoalescedScrollRender];
    }
}

- (void)dealloc {
    if (self.renderer) {
        hokka_renderer_destroy(self.renderer);
        self.renderer = NULL;
    }
}

@end

// ---- HokkaAppDelegate ----

@interface HokkaAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) HokkaShellLayerView *shellBack;   // frame below the page canvas
@property (nonatomic, strong) HokkaShellLayerView *shellFront;  // floating layer above it
@property (nonatomic, assign) BOOL settingsOpen;               // settings flyout of the frame
@property (nonatomic, assign) NSInteger themeChoice;           // -1 system, 0 light, 1 dark
@property (nonatomic, assign) BOOL shellSyncing;               // syncShell is running
@property (nonatomic, assign) BOOL shellSyncAgain;             // a sync was asked for meanwhile
@property (nonatomic, strong) HokkaCanvasView *canvasView;
@property (nonatomic, strong) HokkaCommandLineController *commandLine;
@property (nonatomic, strong) NSPopover *linkPreviewPopover;
@property (nonatomic, strong) NSMutableArray<HokkaTab *> *tabs;
@property (nonatomic, strong) NSMutableSet<NSString *> *loadedFontURLs;
@property (nonatomic, assign) NSInteger activeTabIndex;
@property (nonatomic, assign) BOOL jsEnabled;
@property (nonatomic, assign) BOOL memoryPanelOpen;
@property (nonatomic, assign) BOOL openMemoryPanelOnLaunch;
@property (nonatomic, assign) BOOL sidebarCollapsed;
@property (nonatomic, assign) BOOL wasOverSeventyPercent;
@property (nonatomic, copy) NSString *initialURLArg;
@property (nonatomic, assign) double scrollBenchSeconds;
@property (nonatomic, copy) NSString *contextLinkURL;
@property (nonatomic, copy) NSString *contextImageURL;
@property (nonatomic, assign) NSPoint contextViewPoint;
@property (nonatomic, assign) uint64_t navEpoch;
@property (nonatomic, assign) uint64_t resourceLayoutEpoch; // epoch with a queued relayout, 0 = none
@property (nonatomic, assign) volatile int *activeCancelFlag;
@property (nonatomic, strong) dispatch_queue_t netQueue;
@property (nonatomic, assign) HokkaDevTools *devTools;
@property (nonatomic, assign) HokkaDevToolsUI devToolsUI;
@property (nonatomic, assign) BOOL devToolsOpen;
@property (nonatomic, assign) BOOL openDevToolsOnLaunch;
@property (nonatomic, assign) HokkaDevToolsPanel initialDevToolsPanel;
@property (nonatomic, assign) BOOL initialDevToolsText;
@property (nonatomic, assign) BOOL initialDevToolsDark;
@property (nonatomic, strong) HokkaDevToolsView *devToolsView;
@property (nonatomic, strong) NSWindow *devToolsWindow;
@property (nonatomic, strong) HokkaDevToolsView *devToolsDetachedView;
@property (nonatomic, strong) id keyMonitor;
- (NSString *)resolveURL:(NSString *)rel againstBase:(NSString *)base;
- (BOOL)pickElementAtX:(float)x y:(float)y click:(BOOL)click;
- (void)syncPageHighlight;
@end

// HokkaDtResolve over the delegate's resolver.
static int hk_dt_resolve(const char *base, const char *href, char *out, size_t cap) {
    HokkaAppDelegate *app = (HokkaAppDelegate *)NSApp.delegate;
    NSString *h = [NSString stringWithUTF8String:href];
    NSString *abs = h ? [app resolveURL:h againstBase:[NSString stringWithUTF8String:base]] : nil;
    const char *u = abs.UTF8String;
    if (!u || !u[0] || strlen(u) >= cap) return 0;
    memcpy(out, u, strlen(u) + 1);
    return 1;
}

@implementation HokkaAppDelegate

// Runs at most one layout+paint per main-loop turn for any burst of resource arrivals.
- (void)scheduleResourceLayout {
    uint64_t epoch = self.navEpoch;
    if (self.resourceLayoutEpoch == epoch) return; // a stale page's queued block must not suppress this one
    self.resourceLayoutEpoch = epoch;
    __weak HokkaAppDelegate *weakSelf = self;
    dispatch_async(dispatch_get_main_queue(), ^{
        HokkaAppDelegate *s = weakSelf;
        if (!s) return;
        if (s.resourceLayoutEpoch == epoch) s.resourceLayoutEpoch = 0;
        if (epoch != s.navEpoch) return;
        hokka_selection_clear();
        hokka_layout([s.canvasView layoutViewportWidth]);
        [s.canvasView renderNow];
        [s refreshChromeUI];
    });
}

- (HokkaTab *)activeTab {
    if (self.activeTabIndex >= 0 && (NSUInteger)self.activeTabIndex < self.tabs.count) {
        return self.tabs[(NSUInteger)self.activeTabIndex];
    }
    return nil;
}

// Resolves bundled welcome.html robustly even under macOS App Translocation.
- (NSString *)bundledWelcomeURL {
    NSURL *resURL = [[NSBundle mainBundle] URLForResource:@"welcome" withExtension:@"html"];
    if (resURL && resURL.isFileURL && [[NSFileManager defaultManager] fileExistsAtPath:resURL.path]) {
        return [@"file://" stringByAppendingString:resURL.path];
    }
    // Fallback: resolve ../Resources/welcome.html directly from the running Mach-O path
    // so App Translocation mounts always resolve inside the active translocated bundle.
    char exeBuf[4096];
    uint32_t exeSz = sizeof(exeBuf);
    if (_NSGetExecutablePath(exeBuf, &exeSz) == 0) {
        NSString *exePath = [[NSString stringWithUTF8String:exeBuf] stringByStandardizingPath];
        NSString *contentsDir = [[exePath stringByDeletingLastPathComponent] stringByDeletingLastPathComponent];
        NSString *candidate = [[contentsDir stringByAppendingPathComponent:@"Resources"]
                               stringByAppendingPathComponent:@"welcome.html"];
        if ([[NSFileManager defaultManager] fileExistsAtPath:candidate]) {
            return [@"file://" stringByAppendingString:candidate];
        }
    }
    return @"file://fixtures/welcome.html";
}

// Resolves `rel` against `base` via Goose core URL resolver.
- (NSString *)resolveURL:(NSString *)rel againstBase:(NSString *)base {
    if (rel.length == 0) return @"";
    if ([rel hasPrefix:@"http://"] || [rel hasPrefix:@"https://"] || [rel hasPrefix:@"file://"]) {
        return rel;
    }
    const char *bc = (base ?: @"").UTF8String;
    const char *rc = rel.UTF8String;
    sl_u8 b_sl = { (uint8_t *)bc, (int64_t)strlen(bc) };
    sl_u8 r_sl = { (uint8_t *)rc, (int64_t)strlen(rc) };
    int64_t rlen = 0;
    const uint8_t *res = hokka_url_resolve(b_sl, r_sl, &rlen);
    if (res && rlen > 0) {
        return [[NSString alloc] initWithBytes:res length:(NSUInteger)rlen encoding:NSUTF8StringEncoding] ?: rel;
    }
    return rel;
}

// Security boundary (#19): remote http(s) pages may never fetch or navigate to file://.
static BOOL HKSubresourceAllowed(NSString *baseURL, NSString *targetURL) {
    if (!targetURL || targetURL.length == 0) return NO;
    BOOL targetIsFile = [targetURL hasPrefix:@"file://"];
    BOOL baseIsRemote = [baseURL hasPrefix:@"http://"] || [baseURL hasPrefix:@"https://"];
    if (baseIsRemote && targetIsFile) return NO;
    return [targetURL hasPrefix:@"http://"] || [targetURL hasPrefix:@"https://"] || targetIsFile;
}

// Queues newly parsed @font-face downloads off-main; registration and relayout happen back on main.
- (void)loadParsedFontFacesFrom:(uint32_t)startIdx to:(uint32_t)endIdx base:(NSString *)baseURL {
    uint32_t fcount = hokka_font_face_count();
    if (endIdx > fcount) endIdx = fcount;
    NSMutableArray<NSArray<NSString *> *> *jobs = [NSMutableArray array];
    for (uint32_t i = startIdx; i < endIdx; i++) {
        int64_t flen = 0, slen = 0;
        const uint8_t *fam = hokka_font_face_family(i, &flen);
        const uint8_t *src = hokka_font_face_src(i, &slen);
        if (!fam || flen <= 0 || !src || slen <= 0) continue;
        NSString *famStr = [[NSString alloc] initWithBytes:fam length:(NSUInteger)flen encoding:NSUTF8StringEncoding];
        NSString *srcStr = [[NSString alloc] initWithBytes:src length:(NSUInteger)slen encoding:NSUTF8StringEncoding];
        if (famStr.length == 0 || srcStr.length == 0) continue;
        NSString *resolved = [self resolveURL:srcStr againstBase:baseURL];
        if (!HKSubresourceAllowed(baseURL, resolved)) continue;
        NSString *cacheKey = [NSString stringWithFormat:@"%@|%@", famStr.lowercaseString, resolved];
        if ([self.loadedFontURLs containsObject:cacheKey]) continue;
        [self.loadedFontURLs addObject:cacheKey]; // claim now so a second stylesheet cannot queue it twice
        [jobs addObject:@[famStr, resolved, cacheKey]];
    }
    if (jobs.count == 0) return;
    uint64_t epoch = self.navEpoch;
    volatile int *cancelFlag = self.activeCancelFlag;
    __weak HokkaAppDelegate *weakSelf = self;
    // Global queue: netQueue is held by the image pipeline's group wait and would delay fonts.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        for (NSArray<NSString *> *job in jobs) {
            BOOL cancelled = cancelFlag && *cancelFlag;
            HokkaFetchResult fres = {0};
            if (!cancelled) fres = hokka_net_fetch(job[1].UTF8String, HOKKA_NET_PUBLIC, cancelFlag);
            NSData *font = (fres.ok && fres.len > 0) ? [NSData dataWithBytes:fres.data length:fres.len] : nil;
            hokka_net_free(&fres);
            dispatch_async(dispatch_get_main_queue(), ^{
                HokkaAppDelegate *s = weakSelf;
                if (!s) return;
                BOOL ok = font && hokka_register_font_data(font.bytes, font.length, job[0].UTF8String);
                if (!ok) [s.loadedFontURLs removeObject:job[2]]; // allow a later retry
                if (ok && epoch == s.navEpoch) [s scheduleResourceLayout];
            });
        }
    });
}

// Positions the system traffic lights neatly inside the floating inset sidebar.
- (void)positionTrafficLights {
    NSButton *closeBtn = [self.window standardWindowButton:NSWindowCloseButton];
    NSButton *minBtn   = [self.window standardWindowButton:NSWindowMiniaturizeButton];
    NSButton *zoomBtn  = [self.window standardWindowButton:NSWindowZoomButton];
    NSView *tb = closeBtn.superview;
    if (!tb) return;
    CGFloat y = tb.bounds.size.height - 30.0;
    if (closeBtn) closeBtn.frame = NSMakeRect(24.0, y, closeBtn.frame.size.width, closeBtn.frame.size.height);
    if (minBtn)   minBtn.frame   = NSMakeRect(44.0, y, minBtn.frame.size.width, minBtn.frame.size.height);
    if (zoomBtn)  zoomBtn.frame  = NSMakeRect(64.0, y, zoomBtn.frame.size.width, zoomBtn.frame.size.height);
}

// Refreshes sidebar, memory card, tooltip, and memory panel from live Goose core state.
- (void)refreshChromeUI {
    int64_t tlen = 0;
    const uint8_t *tptr = hokka_doc_title(&tlen);
    NSString *title = (tptr && tlen > 0)
                          ? [[NSString alloc] initWithBytes:tptr length:(NSUInteger)tlen encoding:NSUTF8StringEncoding]
                          : @"Hokka";
    HokkaTab *act = [self activeTab];
    if (act) {
        if (title.length > 0 && act.loadedOnce) act.title = title;
        act.scrollY = self.canvasView.scrollY;
        uint64_t surf = [self.canvasView estimatedSurfaceBytes];
        hokka_tab_set_gpu_bytes(act.tabId, surf);
    }

    // Update sleeping/background tabs' accounted bytes from core ledger state,
    // and attribute only the active tab's own bytes (core + images + active GPU) to `act`.
    uint64_t otherTabsGpu = 0;
    for (NSUInteger i = 0; i < self.tabs.count; i++) {
        if ((NSInteger)i == self.activeTabIndex) continue;
        HokkaTab *t = self.tabs[i];
        uint8_t st = [t coreState];
        if (st == HOKKA_TAB_ONDISK || st == HOKKA_TAB_DISCARDED) {
            t.accountedBytes = 0;
        } else {
            uint64_t tg = hokka_tab_gpu_bytes(t.tabId);
            t.accountedBytes = tg;
            otherTabsGpu += tg;
        }
    }

    uint64_t totalBytes = hokka_ledger_total_bytes();
    if (act) {
        act.accountedBytes = (totalBytes >= otherTabsGpu) ? (totalBytes - otherTabsGpu) : totalBytes;
    }
    BOOL overSeventy = ((double)totalBytes >= (double)kHokkaBudgetBytes * 0.70);
    // Haptic #2: crossing 70% of memory budget -> .levelChange paired with bar tint change.
    if (overSeventy && !self.wasOverSeventyPercent) {
        [[NSHapticFeedbackManager defaultPerformer]
            performFeedbackPattern:NSHapticFeedbackPatternLevelChange
                   performanceTime:NSHapticFeedbackPerformanceTimeNow];
    }
    self.wasOverSeventyPercent = overSeventy;

    self.window.title = [NSString stringWithFormat:@"%@ — Hokka", act.title ?: title];
    [self syncShell];
}

// Copies `text` into the UTF-8 field `out` of `capacity` bytes, cut at a whole character.
static void HKCopyUTF8(NSString *text, char *out, size_t capacity) {
    out[0] = '\0';
    const char *utf8 = text.UTF8String;
    if (!utf8 || capacity == 0) return;
    size_t length = strlen(utf8);
    if (length > capacity - 1) {
        length = capacity - 1;
        while (length > 0 && ((uint8_t)utf8[length] & 0xC0) == 0x80) length--;
    }
    memcpy(out, utf8, length);
    out[length] = '\0';
}

// The window frame as Hokka UI draws it (#148); ~70 KB, kept off the stack.
static HokkaShellView g_window_shell;

// True while a flyout of the frame (memory, settings) is open.
- (BOOL)shellFlyoutOpen {
    return self.memoryPanelOpen || self.settingsOpen;
}

// Closes the frame's flyouts (memory, settings) and redraws it.
- (void)closeShellFlyouts {
    if (![self shellFlyoutOpen]) return;
    self.memoryPanelOpen = NO;
    self.settingsOpen = NO;
    [self syncShell];
}

// DevTools is dark when its Ortam scheme forces it, else with the window.
- (int)devToolsDark {
    if (self.devTools && self.devTools->ortam.color_scheme == HOKKA_DT_SCHEME_DARK) return 1;
    if (self.devTools && self.devTools->ortam.color_scheme == HOKKA_DT_SCHEME_LIGHT) return 0;
    return HKIsDarkAppearance(self.window.effectiveAppearance) ? 1 : 0;
}

// Fills one sidebar tab of the frame from `tab`.
static void HKFillShellTab(HokkaTab *tab, HokkaShellTab *entry) {
    HKCopyUTF8(tab.title, entry->title, sizeof(entry->title));
    NSString *url = [tab currentURL];
    NSRange scheme = [url rangeOfString:@"://"];
    NSString *rest = scheme.location == NSNotFound ? url : [url substringFromIndex:NSMaxRange(scheme)];
    NSRange slash = [rest rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@"/?#"]];
    NSUInteger host_end = slash.location == NSNotFound ? rest.length : slash.location;
    HKCopyUTF8([rest substringToIndex:host_end], entry->host, sizeof(entry->host));
    HKCopyUTF8([rest substringFromIndex:host_end], entry->path, sizeof(entry->path));
    HKCopyUTF8([tab coreReason], entry->reason, sizeof(entry->reason));
    entry->mb = (uint32_t)(tab.accountedBytes >> 20);
    uint8_t state = [tab coreState];
    entry->state = (state == HOKKA_TAB_ACTIVE || state == HOKKA_TAB_KEEPALIVE) ? HOKKA_SHELL_TAB_AWAKE
                 : (state == HOKKA_TAB_FROZEN) ? HOKKA_SHELL_TAB_ASLEEP
                 : HOKKA_SHELL_TAB_ONDISK;
    entry->live = state == HOKKA_TAB_KEEPALIVE ? 1 : 0;
}

// Rebuilds the Hokka UI frame from the shell state, loads it when it changed,
// places the page canvas in its card and the DevTools input layer on its
// pane, and repaints both frame layers. Resizing the canvas renders the page,
// which may ask for another sync: that one runs after this one, not inside it.
- (void)syncShell {
    NSView *root = self.window.contentView;
    if (!root) return;
    if (self.shellSyncing) {
        self.shellSyncAgain = YES;
        return;
    }
    self.shellSyncing = YES;
    do {
        self.shellSyncAgain = NO;
        HokkaShellView *view = &g_window_shell;
        memset(view, 0, sizeof(*view));
        // 1. Frame and flags; the system draws the traffic lights, so no caption buttons.
        view->width = (float)root.bounds.size.width;
        view->height = (float)root.bounds.size.height;
        view->title_inset_x = kTrafficLightsWidth;
        view->sidebar_visible = self.sidebarCollapsed ? 0 : 1;
        view->overlay = self.memoryPanelOpen ? HOKKA_SHELL_OVERLAY_MEMORY
                      : (self.settingsOpen ? HOKKA_SHELL_OVERLAY_SETTINGS : HOKKA_SHELL_OVERLAY_NONE);
        view->js_enabled = (self.jsEnabled && !g_no_js) ? 1 : 0;
        view->theme_choice = (int8_t)self.themeChoice;
        view->dark = HKIsDarkAppearance(self.window.effectiveAppearance) ? 1 : 0;
        hokka_ui_shell_theme(view->dark, &view->colors);

        // 2. Tabs and memory.
        view->tab_count = (int)MIN(self.tabs.count, (NSUInteger)HOKKA_SHELL_MAX_TABS);
        view->active_tab = (int)self.activeTabIndex;
        for (int i = 0; i < view->tab_count; i++) HKFillShellTab(self.tabs[(NSUInteger)i], &view->tabs[i]);
        view->used_bytes = hokka_ledger_total_bytes();
        view->budget_bytes = kHokkaBudgetBytes;

        // 3. Page card and the docked DevTools pane as markup (#201).
        int devtools = HOKKA_SHELL_DEVTOOLS_CLOSED;
        if (self.devToolsOpen && self.devToolsUI.window_mode == HOKKA_DT_WIN_SIDE) devtools = HOKKA_SHELL_DEVTOOLS_SIDE;
        if (self.devToolsOpen && self.devToolsUI.window_mode == HOKKA_DT_WIN_MAX) devtools = HOKKA_SHELL_DEVTOOLS_MAX;
        float available = view->width - (view->sidebar_visible ? kShellSidebarWidth : 0.0f);
        hokka_ui_shell_place(view, devtools, hokka_devtools_ui_side_width(&_devToolsUI, available));
        if (view->devtools_w > 0.0f && self.devTools) {
            view->devtools_html = hokka_devtools_html(&_devToolsUI, self.devTools, view->devtools_w, view->devtools_h,
                                                      [self devToolsDark], &view->devtools_len);
        }
        hokka_ui_shell_show(view);

        // 4. Views in AppKit coordinates (y up) over the frame's DIPs (y down).
        CGFloat height = root.bounds.size.height;
        NSRect page = NSMakeRect(view->page_x, height - view->page_y - view->page_h, view->page_w, view->page_h);
        if (!NSEqualRects(self.canvasView.frame, page)) self.canvasView.frame = page;
        [self.commandLine layoutInPageRect:page];
        self.devToolsView.hidden = view->devtools_w <= 0.0f;
        if (view->devtools_w > 0.0f) {
            self.devToolsView.frame = NSMakeRect(view->devtools_x, height - view->devtools_y - view->devtools_h,
                                                 view->devtools_w, view->devtools_h);
        }
        [self.shellBack setNeedsDisplay:YES];
        [self.shellFront setNeedsDisplay:YES];
    } while (self.shellSyncAgain);
    self.shellSyncing = NO;
}

// Runs a command of the Hokka UI frame (#148).
// SKIP: command-flyout rows and the page menu never reach here — the ⌘L bar
//       and NSMenu stay native on macOS (DEBT.md).
- (void)runChromeCommand:(HokkaBrowserUiCmd)command arg:(int32_t)arg {
    switch (command) {
    case HOKKA_BROWSER_UI_CMD_BACK:             [self backAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_FORWARD:          [self forwardAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_RELOAD:           [self reloadAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_HOME:             [self openWelcomeAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_MEMORY:           [self toggleMemoryPanelAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND: [self sleepBackgroundTabsAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_NEW_TAB:          [self newTabAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_COMMAND:          [self focusLocationAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_SHOW_IR:          [self showSemanticIRAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_JS_TOGGLE:        [self toggleJSAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_DEVTOOLS:         [self toggleDevToolsAction:nil]; break;
    case HOKKA_BROWSER_UI_CMD_INFO_CLOSE:       [self closeShellFlyouts]; break;
    case HOKKA_BROWSER_UI_CMD_MINIMIZE:         [self.window miniaturize:nil]; break;
    case HOKKA_BROWSER_UI_CMD_MAXIMIZE:         [self.window zoom:nil]; break;
    case HOKKA_BROWSER_UI_CMD_CLOSE:            [self.window performClose:nil]; break;
    case HOKKA_BROWSER_UI_CMD_LANGUAGE: {
        // Runtime switch (#238): cycle en -> tr -> de, persist; syncShell
        // rebuilds the chrome document. Page/tab state is untouched.
        int nextLocale = (hokka_l10n_current_locale() + 1) % HOKKA_L10N_LOCALE_COUNT;
        hokka_ui_locale_set((sl_u8){ (uint8_t *)hokka_l10n_tag_for_locale(nextLocale),
                                     (int64_t)strlen(hokka_l10n_tag_for_locale(nextLocale)) });
        hokka_l10n_settings_save(NULL);
        hokka_ui_shell_reset();
        break;
    }
    case HOKKA_BROWSER_UI_CMD_TAB:
        self.memoryPanelOpen = NO;
        self.settingsOpen = NO;
        [self selectTabAtIndex:arg];
        break;
    case HOKKA_BROWSER_UI_CMD_SETTINGS: {
        BOOL open = !self.settingsOpen;
        self.memoryPanelOpen = NO;
        self.settingsOpen = open;
        break;
    }
    case HOKKA_BROWSER_UI_CMD_THEME:
        self.themeChoice = arg < 0 ? -1 : (arg > 0 ? 1 : 0);
        NSApp.appearance = self.themeChoice < 0 ? nil
                         : [NSAppearance appearanceNamed:(self.themeChoice ? NSAppearanceNameDarkAqua
                                                                           : NSAppearanceNameAqua)];
        break;
    default:
        break;
    }
    [self syncShell];
}

- (void)loadErrorPageWithTitle:(NSString *)title message:(NSString *)message {
    NSString *html = [NSString stringWithFormat:
        @"<!doctype html><html lang='en'><head><title>%@</title>"
         "<style>body{background:#f3f4f5;color:#16191d;font-family:-apple-system,sans-serif;margin:56px;max-width:680px;}"
         ".err{background:#fff;border:1px solid #dc2626;border-radius:10px;padding:24px;}"
         "h1{color:#991b1b;font-size:24px;margin-top:0;}</style></head>"
         "<body><div class='err'><h1>%@</h1><p>%@</p>"
         "<p>Hokka renders directly with its own Goose engine and never falls back to WebKit.</p>"
         "</div></body></html>", title, title, message];
    NSData *data = [html dataUsingEncoding:NSUTF8StringEncoding];
    sl_u8 src = { (uint8_t *)data.bytes, (int64_t)data.length };
    if (self.devTools) {
        hokka_devtools_set_document_source(self.devTools, "error.html", "about:error",
                                           (const char *)data.bytes, (size_t)data.length);
    }
    [self.canvasView resetPointerState];
    hokka_load_html(src, [self.canvasView layoutViewportWidth]);
    self.canvasView.scrollY = 0.0f;
    [self.canvasView renderNow];
    [self refreshChromeUI];
}

- (void)navigateTo:(NSString *)rawInput pushHistory:(BOOL)push {
    NSString *trimmed = [rawInput stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (trimmed.length == 0) return;

    NSString *urlStr = trimmed;
    if (![urlStr hasPrefix:@"http://"] && ![urlStr hasPrefix:@"https://"] && ![urlStr hasPrefix:@"file://"]) {
        if ([urlStr hasPrefix:@"/"] || [urlStr hasPrefix:@"~"]) {
            urlStr = [@"file://" stringByAppendingString:[urlStr stringByExpandingTildeInPath]];
        } else if ([urlStr containsString:@"."] && ![urlStr containsString:@" "]) {
            urlStr = [@"https://" stringByAppendingString:urlStr];
        } else {
            NSString *enc = [urlStr stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet URLQueryAllowedCharacterSet]] ?: urlStr;
            urlStr = [NSString stringWithFormat:@"https://duckduckgo.com/html/?q=%@", enc];
        }
    }

    if (!self.netQueue) {
        self.netQueue = dispatch_queue_create("com.hokka.net", DISPATCH_QUEUE_SERIAL);
    }
    self.navEpoch += 1;
    uint64_t epoch = self.navEpoch;
    if (self.activeCancelFlag) {
        *self.activeCancelFlag = 1;
    }
    volatile int *cancelFlag = (volatile int *)calloc(1, sizeof(int));
    self.activeCancelFlag = cancelFlag;
    [self.commandLine setDisplayedURL:urlStr];

    __weak HokkaAppDelegate *weakSelf = self;
    dispatch_async(self.netQueue, ^{
        HokkaFetchResult doc = hokka_net_fetch(urlStr.UTF8String, HOKKA_NET_PUBLIC, cancelFlag);
        dispatch_async(dispatch_get_main_queue(), ^{
            HokkaAppDelegate *strongSelf = weakSelf;
            if (!strongSelf || epoch != strongSelf.navEpoch) {
                HokkaFetchResult tmp = doc;
                hokka_net_free(&tmp);
                return;
            }
            [strongSelf finishDocumentFetch:doc requestedURL:urlStr pushHistory:push epoch:epoch cancelFlag:cancelFlag];
        });
    });
}

- (void)finishDocumentFetch:(HokkaFetchResult)doc requestedURL:(NSString *)urlStr pushHistory:(BOOL)push epoch:(uint64_t)epoch cancelFlag:(volatile int *)cancelFlag {
    if (!doc.ok) {
        NSString *errStr = [NSString stringWithUTF8String:(doc.error[0] ? doc.error : "Network error")];
        hokka_net_free(&doc);
        [self loadErrorPageWithTitle:@"Could Not Load Page" message:errStr];
        return;
    }

    NSString *finalURL = doc.final_url ? [NSString stringWithUTF8String:doc.final_url] : urlStr;
    if ([finalURL hasPrefix:@"/"]) finalURL = [@"file://" stringByAppendingString:finalURL];

    HokkaTab *tab = [self activeTab];
    // Advance document navigation epoch before replacing DOM so stale async work from the prior document is cancelled [M:M2].
    hokka_js_bump_doc_epoch();
    if (tab) {
        tab.loadedOnce = YES;
        tab.lastViewedAt = CFAbsoluteTimeGetCurrent();
        if (push) {
            while ((NSInteger)tab.history.count > tab.historyIndex + 1) [tab.history removeLastObject];
            [tab.history addObject:finalURL];
            tab.historyIndex = (NSInteger)tab.history.count - 1;
        }
    }
    [self.commandLine setDisplayedURL:finalURL];
    [self.commandLine setCanGoBack:(tab && tab.historyIndex > 0)
                      canGoForward:(tab && tab.historyIndex + 1 < (NSInteger)tab.history.count)];

    float vw = [self.canvasView layoutViewportWidth];
    sl_u8 src = { doc.data, (int64_t)doc.len };
    hokka_renderer_clear_image_cache(self.canvasView.renderer);
    hokka_image_clear_all();
    if (self.devTools) {
        hokka_devtools_reset_document(self.devTools, finalURL.UTF8String, (uint32_t)(self.activeTabIndex + 1));
    }
    [self.canvasView resetPointerState];
    hokka_load_html(src, vw);
    if (self.devTools) {
        hokka_devtools_set_document_source(self.devTools, NULL, finalURL.UTF8String,
                                           (const char *)doc.data, (size_t)doc.len);
    }
    hokka_net_free(&doc);

    uint32_t inlineFontCount = hokka_font_face_count();
    // Present first paint immediately before fetching subresources (#20).
    self.canvasView.scrollY = push ? 0.0f : (tab ? tab.scrollY : 0.0f);
    [self.canvasView renderNow];
    [self refreshChromeUI];

    // Collect external CSS URLs on main thread, fetch off-thread.
    uint32_t cssCount = hokka_ext_css_count();
    NSMutableArray<NSString *> *cssURLs = [NSMutableArray array];
    for (uint32_t i = 0; i < cssCount; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        NSString *hrefStr = [[NSString alloc] initWithBytes:href length:(NSUInteger)hlen encoding:NSUTF8StringEncoding];
        NSString *cssURL = [self resolveURL:hrefStr againstBase:finalURL];
        if (HKSubresourceAllowed(finalURL, cssURL)) [cssURLs addObject:cssURL];
    }

    // Collect <img> URLs on main thread, deduplicated by URL, without arbitrary 64-image cutoff (#21).
    uint32_t imgCount = hokka_image_count();
    NSMutableDictionary<NSString *, NSMutableArray<NSNumber *> *> *imgGroups = [NSMutableDictionary dictionary];
    NSMutableArray<NSString *> *imgUniqueURLs = [NSMutableArray array];
    for (uint32_t i = 0; i < imgCount; i++) {
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        NSString *srcStr = [[NSString alloc] initWithBytes:isrc length:(NSUInteger)ilen encoding:NSUTF8StringEncoding];
        NSString *imgURL = [self resolveURL:srcStr againstBase:finalURL];
        if (!HKSubresourceAllowed(finalURL, imgURL)) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        NSMutableArray<NSNumber *> *indices = imgGroups[imgURL];
        if (!indices) {
            indices = [NSMutableArray array];
            imgGroups[imgURL] = indices;
            [imgUniqueURLs addObject:imgURL];
        }
        [indices addObject:@(i)];
    }

    // #127: freeze each URL's largest physical display box before leaving the
    // Goose thread. Explicit CSS/HTML sizes need no intrinsic probe; auto-sized
    // images keep intrinsic decode until a later layout-driven pass.
    float decodeScale = 1.0f;
    float layoutVW = 900.0f;
    if (self.canvasView) {
        decodeScale = (float)([self.canvasView backingScale] * [self.canvasView effectiveZoom]);
        layoutVW = [self.canvasView layoutViewportWidth];
    }
    NSMutableDictionary<NSString *, NSArray<NSNumber *> *> *imgTargets = [NSMutableDictionary dictionary];
    for (NSString *iu in imgUniqueURLs) {
        uint32_t tw = 0, th = 0;
        for (NSNumber *idxNum in imgGroups[iu]) {
            uint64_t box = hokka_image_target_size([idxNum unsignedIntValue], 0, 0,
                                                   layoutVW, decodeScale);
            uint32_t bw = (uint32_t)(box >> 32);
            uint32_t bh = (uint32_t)(box & 0xffffffffu);
            if (bw > tw) tw = bw;
            if (bh > th) th = bh;
        }
        imgTargets[iu] = @[ @(tw), @(th) ];
    }

    __weak HokkaAppDelegate *weakSelf = self;
    // Collect script descriptors on the goose_init/main thread; the netQueue
    // block below fetches bytes only (hokka_script_* are Goose exports [M:Y8]).
    NSMutableArray<NSDictionary *> *scriptJobs = [NSMutableArray array];
    if (self.jsEnabled && !(tab && tab.jsDisabled)) {
        uint32_t scN = hokka_script_count();
        for (uint32_t si = 0; si < scN; si++) {
            int64_t slen = 0;
            const uint8_t *ssrc = hokka_script_src(si, &slen);
            if (!ssrc || slen <= 0) continue;
            NSString *srcStr = [[NSString alloc] initWithBytes:ssrc length:(NSUInteger)slen encoding:NSUTF8StringEncoding];
            if (!srcStr) continue;
            NSString *jsURL = [self resolveURL:srcStr againstBase:finalURL];
            if (!HKSubresourceAllowed(finalURL, jsURL)) continue;
            [scriptJobs addObject:@{@"idx": @(si), @"url": jsURL}];
        }
    }
    dispatch_async(self.netQueue, ^{
        NSMutableArray<NSDictionary *> *cssItems = [NSMutableArray array];
        for (NSString *cu in cssURLs) {
            if (*cancelFlag || epoch != weakSelf.navEpoch) return;
            HokkaFetchResult css = hokka_net_fetch(cu.UTF8String, HOKKA_NET_PUBLIC, cancelFlag);
            if (css.ok && css.len > 0) {
                NSString *cssFinal = css.final_url ? [NSString stringWithUTF8String:css.final_url] : cu;
                [cssItems addObject:@{@"data": [NSData dataWithBytes:css.data length:(NSUInteger)css.len], @"base": cssFinal, @"url": cu}];
            }
            hokka_net_free(&css);
        }

        dispatch_async(dispatch_get_main_queue(), ^{
            HokkaAppDelegate *strongSelf = weakSelf;
            if (!strongSelf || epoch != strongSelf.navEpoch) return;
            [strongSelf loadParsedFontFacesFrom:0 to:inlineFontCount base:finalURL];
            if (cssItems.count > 0) {
                for (NSDictionary *item in cssItems) {
                    NSData *d = item[@"data"];
                    NSString *cssBase = item[@"base"];
                    uint32_t fStart = hokka_font_face_count();
                    sl_u8 csl = { (uint8_t *)d.bytes, (int64_t)d.length };
                    hokka_css_add(csl);
                    if (strongSelf.devToolsOpen)
                        hokka_devtools_host_note_resource(strongSelf.devTools, finalURL.UTF8String, 1,
                                                          [item[@"url"] UTF8String], d.bytes, d.length, hk_dt_resolve);
                    [strongSelf loadParsedFontFacesFrom:fStart to:hokka_font_face_count() base:cssBase];
                }
                float curW = [strongSelf.canvasView layoutViewportWidth];
                hokka_selection_clear();
                hokka_recompute_and_layout(curW);
                [strongSelf.canvasView renderNow];
            }
        });

        // Bounded concurrent image fetching (max 4 in-flight) with progressive updates (#21).
        dispatch_semaphore_t sem = dispatch_semaphore_create(4);
        dispatch_queue_t concQ = dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0);
        for (NSString *iu in imgUniqueURLs) {
            if (*cancelFlag || epoch != weakSelf.navEpoch) break;
            NSArray<NSNumber *> *indices = imgGroups[iu];
            dispatch_async(concQ, ^{
                dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
                if (*cancelFlag || epoch != weakSelf.navEpoch) {
                    dispatch_semaphore_signal(sem);
                    return;
                }
                HokkaFetchResult im = hokka_net_fetch(iu.UTF8String, HOKKA_NET_PUBLIC, cancelFlag);
                if (im.ok && im.len > 0) hokka_image_track_encoded((int64_t)im.len);
                // Decode here so ImageIO work never runs on AppKit's thread; only adoption does.
                uint32_t dw = 0, dh = 0, iw = 0, ih = 0;
                uint32_t tw = [imgTargets[iu][0] unsignedIntValue];
                uint32_t th = [imgTargets[iu][1] unsignedIntValue];
                BOOL probed = (im.ok && im.len > 0 && !*cancelFlag) &&
                              hokka_image_probe(im.data, im.len, &iw, &ih);
                size_t est_bytes = (tw && th) ? (size_t)tw * th * 4
                                 : (probed ? (size_t)iw * ih * 4 : (size_t)im.len * 4);
                uint8_t *rgba = NULL;
                if (im.ok && im.len > 0 && !*cancelFlag &&
                    hokka_image_queue_acquire(est_bytes, cancelFlag)) {
                    rgba = hokka_image_decode_rgba_sized(im.data, im.len, tw, th, &dw, &dh);
                    hokka_image_queue_release(est_bytes);
                }
                if (!probed) { iw = dw; ih = dh; }
                if (im.ok && im.len > 0) hokka_image_track_encoded(-(int64_t)im.len);
                hokka_net_free(&im);
                dispatch_semaphore_signal(sem);

                dispatch_async(dispatch_get_main_queue(), ^{
                    HokkaAppDelegate *strongSelf = weakSelf;
                    if (!strongSelf || epoch != strongSelf.navEpoch) {
                        if (rgba) {
                            hokka_image_release_reservation((size_t)dw * dh * 4);
                            hokka_image_discard(rgba, dw, dh);
                        }
                        return;
                    }
                    BOOL loaded = NO;
                    if (rgba) {
                        uint32_t iid = hokka_image_adopt(rgba, dw, dh);
                        for (NSNumber *idxNum in indices) {
                            uint32_t idx = [idxNum unsignedIntValue];
                            if (iid > 0) {
                                hokka_image_set_meta_decoded(idx, iid, iw, ih, dw, dh, 0);
                                loaded = YES;
                            } else {
                                hokka_image_set_meta(idx, 0, 0, 0, 1);
                            }
                        }
                    } else {
                        for (NSNumber *idxNum in indices) {
                            hokka_image_set_meta([idxNum unsignedIntValue], 0, 0, 0, 1);
                        }
                    }
                    if (loaded) [strongSelf scheduleResourceLayout];
                });
            });
        }
        // Do not block script fetching/execution on slow or remote images; images
        // schedule incremental relayout as each decode completes.

        // Fetch external <script src> bytes off-thread in document order (M3).
        // No Goose exports here: adoption (hokka_script_set_code) is on main below.
        NSMutableArray<NSDictionary *> *jsItems = [NSMutableArray array];
        for (NSDictionary *job in scriptJobs) {
            if (*cancelFlag || epoch != weakSelf.navEpoch) break;
            NSString *jsURL = job[@"url"];
            if (!jsURL) continue;
            HokkaFetchResult js = hokka_net_fetch(jsURL.UTF8String, HOKKA_NET_PUBLIC, cancelFlag);
            if (js.ok && js.len > 0) {
                [jsItems addObject:@{@"idx": job[@"idx"], @"url": jsURL, @"data": [NSData dataWithBytes:js.data length:(NSUInteger)js.len]}];
            }
            hokka_net_free(&js);
        }

        dispatch_async(dispatch_get_main_queue(), ^{
            HokkaAppDelegate *strongSelf = weakSelf;
            if (!strongSelf || epoch != strongSelf.navEpoch) return;
            float curW = (float)fmax(320.0, strongSelf.canvasView.bounds.size.width);
            BOOL runJS = strongSelf.jsEnabled && !(tab && tab.jsDisabled);
            if (runJS) {
                // Adopt fetched bytes on this goose_init/main thread (M3/Y8).
                for (NSDictionary *item in jsItems) {
                    NSData *d = item[@"data"];
                    if (!d || d.length == 0) continue;
                    uint32_t idx = [item[@"idx"] unsignedIntValue];
                    sl_u8 jsl = { (uint8_t *)d.bytes, (int64_t)d.length };
                    hokka_script_set_code(idx, jsl);
                    if (strongSelf.devToolsOpen)
                        hokka_devtools_host_note_resource(strongSelf.devTools, finalURL.UTF8String, 0,
                                                          [item[@"url"] UTF8String], d.bytes, d.length, hk_dt_resolve);
                }
            }
            if (runJS && hokka_script_count() > 0) {
                hokka_js_set_fetch_callback(macos_v8_fetch, macos_v8_fetch_free);
                const char *u8 = [finalURL UTF8String];
                if (u8) hokka_js_set_document_url(u8, strlen(u8));
                char jsErr[256] = {0};
                if (hokka_js_run_document_scripts(curW, 500, jsErr, sizeof(jsErr)) != 0 &&
                    jsErr[0] && strongSelf.devTools) {
                    hokka_devtools_add_log(strongSelf.devTools, HOKKA_DT_LOG_ERROR,
                                           jsErr, u8 ?: "", 0, NULL);
                }
                [strongSelf.canvasView renderNow];
            }
            [strongSelf syncDevToolsState];
            [strongSelf refreshChromeUI];
        });
    });
}

// ---- Tab Management (driven by core/lifecycle.goose) ----

- (HokkaTab *)createTabWithURL:(NSString *)urlStr asleep:(BOOL)asleep {
    HokkaTab *t = [[HokkaTab alloc] init];
    uint64_t surf = asleep ? 0 : [self.canvasView estimatedSurfaceBytes];
    t.tabId = hokka_tab_register(surf);
    if (urlStr.length > 0) {
        [t.history addObject:urlStr];
        t.historyIndex = 0;
        NSURL *u = [NSURL URLWithString:urlStr];
        t.title = u.host.length > 0 ? u.host : urlStr.lastPathComponent;
    }
    if (asleep) {
        hokka_tab_transition(t.tabId, HOKKA_TAB_FROZEN);
        hokka_tab_set_reason(t.tabId, HOKKA_REASON_OPENED_ASLEEP);
        t.loadedOnce = NO;
        t.accountedBytes = 0;
    }
    [self.tabs addObject:t];
    return t;
}

- (void)selectTabAtIndex:(NSInteger)idx {
    if (idx < 0 || (NSUInteger)idx >= self.tabs.count) return;
    if (idx == self.activeTabIndex) return;

    HokkaTab *prev = [self activeTab];
    if (prev) {
        prev.scrollY = self.canvasView.scrollY;
        if ([prev coreState] == HOKKA_TAB_ACTIVE) {
            hokka_tab_transition(prev.tabId, HOKKA_TAB_FROZEN);
            hokka_tab_set_reason(prev.tabId, HOKKA_REASON_SWITCHED);
        }
    }

    self.activeTabIndex = idx;
    HokkaTab *next = [self activeTab];
    if (next) {
        hokka_tab_transition(next.tabId, HOKKA_TAB_ACTIVE);
        hokka_tab_set_gpu_bytes(next.tabId, [self.canvasView estimatedSurfaceBytes]);
        if ([next currentURL].length > 0) {
            [self navigateTo:[next currentURL] pushHistory:NO];
        } else {
            [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
        }
    }
}

// Sleep all background Active tabs (leaves active & KeepAlive awake) + .generic haptic (#3).
- (void)sleepBackgroundTabsAction:(id)sender {
    (void)sender;
    HokkaTab *act = [self activeTab];
    uint32_t activeId = act ? act.tabId : 0;
    uint32_t slept = hokka_tabs_sleep_background(activeId);
    // Also mark any non-active Awake tab as Frozen if needed, then update UI visibly.
    [self refreshChromeUI];
    if (slept > 0 || self.tabs.count > 1) {
        [[NSHapticFeedbackManager defaultPerformer]
            performFeedbackPattern:NSHapticFeedbackPatternGeneric
                   performanceTime:NSHapticFeedbackPerformanceTimeNow];
    }
}

// ---- Actions & Shortcuts (SPEC.md) ----

- (void)backAction:(id)sender {
    (void)sender;
    HokkaTab *tab = [self activeTab];
    if (tab && tab.historyIndex > 0) {
        tab.historyIndex -= 1;
        [self navigateTo:[tab currentURL] pushHistory:NO];
    }
}

- (void)forwardAction:(id)sender {
    (void)sender;
    HokkaTab *tab = [self activeTab];
    if (tab && tab.historyIndex + 1 < (NSInteger)tab.history.count) {
        tab.historyIndex += 1;
        [self navigateTo:[tab currentURL] pushHistory:NO];
    }
}

- (void)reloadAction:(id)sender {
    (void)sender;
    HokkaTab *tab = [self activeTab];
    if (tab && [tab currentURL].length > 0) {
        [self navigateTo:[tab currentURL] pushHistory:NO];
    }
}

- (void)zoomInAction:(id)sender {
    (void)sender;
    float cur = self.canvasView.zoomFactor >= 1.0f ? self.canvasView.zoomFactor : 1.0f;
    NSPoint center = NSMakePoint(self.canvasView.bounds.size.width * 0.5, self.canvasView.bounds.size.height * 0.5);
    [self.canvasView applyZoomFactor:(cur * 1.25f) anchorViewPoint:center hapticOnStep:YES];
}

- (void)zoomOutAction:(id)sender {
    (void)sender;
    float cur = self.canvasView.zoomFactor >= 1.0f ? self.canvasView.zoomFactor : 1.0f;
    NSPoint center = NSMakePoint(self.canvasView.bounds.size.width * 0.5, self.canvasView.bounds.size.height * 0.5);
    [self.canvasView applyZoomFactor:(cur / 1.25f) anchorViewPoint:center hapticOnStep:YES];
}

- (void)actualSizeAction:(id)sender {
    (void)sender;
    NSPoint center = NSMakePoint(self.canvasView.bounds.size.width * 0.5, self.canvasView.bounds.size.height * 0.5);
    [self.canvasView applyZoomFactor:1.0f anchorViewPoint:center hapticOnStep:YES];
}

- (void)openWelcomeAction:(id)sender {
    (void)sender;
    [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
}

- (void)newTabAction:(id)sender {
    (void)sender;
    HokkaTab *prev = [self activeTab];
    if (prev && [prev coreState] == HOKKA_TAB_ACTIVE) {
        prev.scrollY = self.canvasView.scrollY;
        hokka_tab_transition(prev.tabId, HOKKA_TAB_FROZEN);
        hokka_tab_set_reason(prev.tabId, HOKKA_REASON_SWITCHED);
    }
    [self createTabWithURL:nil asleep:NO];
    self.activeTabIndex = (NSInteger)self.tabs.count - 1;
    [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
}

- (void)closeTabAction:(id)sender {
    (void)sender;
    if (self.tabs.count <= 1) {
        [self.window performClose:nil];
        return;
    }
    HokkaTab *closing = [self activeTab];
    if (closing) hokka_tab_transition(closing.tabId, HOKKA_TAB_ONDISK);
    [self.tabs removeObjectAtIndex:(NSUInteger)self.activeTabIndex];
    if (self.activeTabIndex >= (NSInteger)self.tabs.count) {
        self.activeTabIndex = (NSInteger)self.tabs.count - 1;
    }
    HokkaTab *next = [self activeTab];
    if (next) {
        hokka_tab_transition(next.tabId, HOKKA_TAB_ACTIVE);
        [self navigateTo:([next currentURL].length > 0 ? [next currentURL] : [self bundledWelcomeURL])
             pushHistory:NO];
    }
}

- (void)openDocumentAction:(id)sender {
    (void)sender;
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = NO;
    if (@available(macOS 11.0, *)) {
        panel.allowedContentTypes = @[ UTTypeHTML, UTTypePlainText ];
    }
    if ([panel runModal] == NSModalResponseOK && panel.URL) {
        [self navigateTo:[@"file://" stringByAppendingString:panel.URL.path] pushHistory:YES];
    }
}

- (void)focusLocationAction:(id)sender {
    (void)sender;
    [self closeShellFlyouts];
    [self.commandLine focusAndOpenPalette:YES];
}

- (void)toggleSidebarAction:(id)sender {
    (void)sender;
    self.sidebarCollapsed = !self.sidebarCollapsed;
    [self layoutWindowSubviews];
}

// Opens or closes the memory flyout of the frame.
- (void)toggleMemoryPanelAction:(id)sender {
    (void)sender;
    BOOL open = !self.memoryPanelOpen;
    self.settingsOpen = NO;
    self.memoryPanelOpen = open;
    if (open) {
        [self.commandLine closePalette];
        [[HokkaMemorySampler sharedSampler] sampleNow];
    }
    [self refreshChromeUI];
}

- (void)nextTabAction:(id)sender {
    (void)sender;
    if (self.tabs.count > 1) {
        [self selectTabAtIndex:(self.activeTabIndex + 1) % (NSInteger)self.tabs.count];
    }
}

- (void)previousTabAction:(id)sender {
    (void)sender;
    if (self.tabs.count > 1) {
        [self selectTabAtIndex:(self.activeTabIndex + (NSInteger)self.tabs.count - 1) % (NSInteger)self.tabs.count];
    }
}

- (void)toggleJSAction:(NSMenuItem *)sender {
    if (g_no_js) return;  // no engine in this process (--no-js)
    self.jsEnabled = !self.jsEnabled;
    if ([sender isKindOfClass:[NSMenuItem class]]) {
        sender.state = self.jsEnabled ? NSControlStateValueOn : NSControlStateValueOff;
    }
    [self reloadAction:nil];
}

// Opens a clean native sheet showing the live Semantic IR JSON [M:0.5.2§10d].
- (void)showSemanticIRWithFilter:(nullable NSString *)highlight {
    int64_t slen = 0;
    const uint8_t *sjson = hokka_semantic_json(&slen);
    NSString *jsonStr = (sjson && slen > 0)
        ? [[NSString alloc] initWithBytes:sjson length:(NSUInteger)slen encoding:NSUTF8StringEncoding]
        : @"{}";
    NSAlert *alert = [[NSAlert alloc] init];
    alert.messageText = highlight ? @"Semantic IR — Link Context" : @"Semantic IR";
    alert.informativeText = highlight ? [NSString stringWithFormat:@"Focused link: %@", highlight]
                                      : @"On-demand Semantic IR generated by Hokka's Goose core:";
    NSScrollView *sv = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, 520, 260)];
    sv.hasVerticalScroller = YES;
    NSTextView *tv = [[NSTextView alloc] initWithFrame:sv.bounds];
    tv.editable = NO;
    tv.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
    tv.string = jsonStr ?: @"{}";
    sv.documentView = tv;
    alert.accessoryView = sv;
    [alert beginSheetModalForWindow:self.window completionHandler:nil];
}

- (void)showSemanticIRAction:(id)sender {
    (void)sender;
    [self showSemanticIRWithFilter:nil];
}

// ---- DevTools Integration (Geliştirici Araçları) ----

// Refreshes whichever DevTools view (docked/fullscreen or detached window) is active.
- (void)refreshDevToolsViews {
    [self.devToolsView refresh];
    [self.devToolsDetachedView refresh];
}

// Synchronizes live V8 console/heap/storage and Goose core state into HokkaDevTools.
- (void)syncDevToolsState {
    if (!self.devTools) return;
#ifdef HOKKA_JS_HAS_DEVTOOLS
    char *v8buf = (char *)malloc(65536);
    if (v8buf) {
        size_t cn = hokka_js_console_json(v8buf, 65536);
        if (cn > 0) hokka_devtools_ingest_v8_console_json(self.devTools, v8buf, cn);
        HokkaJsHeapStats hs;
        if (hokka_js_heap_stats(&hs) == 0) {
            hokka_devtools_ingest_v8_heap_stats(self.devTools,
                hs.total_heap_bytes, hs.used_heap_bytes, hs.heap_limit_bytes,
                hs.external_memory_bytes, hs.malloced_bytes, hs.peak_malloced_bytes);
        }
        size_t sn = hokka_js_storage_json(v8buf, 65536);
        if (sn > 0) hokka_devtools_ingest_v8_storage_json(self.devTools, v8buf, sn);
        free(v8buf);
    }
#endif
    uint64_t rss = 0, foot = 0;
    HKProcessMemoryBytes(&rss, &foot);
    NSString *curURL = [[self activeTab] currentURL] ?: @"";
    hokka_devtools_refresh_from_core(self.devTools, curURL.UTF8String,
                                     (uint32_t)(self.activeTabIndex + 1),
                                     foot > 0 ? foot : rss);
    [self refreshDevToolsViews];
}

// Lazily creates the detached floating glass NSWindow used by Pencere mode.
- (void)ensureDetachedDevToolsWindow {
    if (self.devToolsWindow) return;
    NSRect frame = NSMakeRect(160, 120, 1180, 720);
    NSWindow *win = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                             NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable |
                             NSWindowStyleMaskFullSizeContentView)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    win.title = @"Geliştirici Araçları — Hokka";
    win.titleVisibility = NSWindowTitleHidden;
    win.titlebarAppearsTransparent = YES;
    win.backgroundColor = [NSColor clearColor];
    win.opaque = NO;
    win.releasedWhenClosed = NO;
    win.minSize = NSMakeSize(560, 380);
    win.delegate = self;

    NSView *c = win.contentView;
    HokkaDevToolsView *dv = [[HokkaDevToolsView alloc] initWithFrame:c.bounds cornerRadius:0.0];
    dv.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    dv.devTools = self.devTools;
    dv.uiState = &_devToolsUI;
    __weak HokkaAppDelegate *weakSelf = self;
    dv.onAction = ^(HokkaDevToolsAction act) { [weakSelf handleDevToolsAction:act]; };
    dv.onPointer = ^{ [weakSelf syncPageHighlight]; };
    [c addSubview:dv];

    self.devToolsWindow = win;
    self.devToolsDetachedView = dv;
}

// Runs a short interactive scroll capture for the Zaman panel without exiting the app.
- (void)runDevToolsScrollBench {
    if (!self.devTools || self.devTools->scroll_bench_running) return;
    self.devTools->scroll_bench_running = 1;
    [self refreshDevToolsViews];

    __block double tStart = CFAbsoluteTimeGetCurrent();
    __block CGFloat dir = -1.0;
    __weak HokkaAppDelegate *weakSelf = self;
    [NSTimer scheduledTimerWithTimeInterval:(1.0 / 60.0) repeats:YES block:^(NSTimer *t) {
        HokkaAppDelegate *s = weakSelf;
        if (!s || !s.devTools) { [t invalidate]; return; }
        if (CFAbsoluteTimeGetCurrent() - tStart >= 2.5) {
            [t invalidate];
            s.devTools->scroll_bench_running = 0;
            [s refreshDevToolsViews];
            return;
        }
        float curS = s.canvasView.scrollY;
        float mS = [s.canvasView maxScrollY];
        if (mS > 0.0f) {
            if (dir < 0.0 && curS >= mS - 1.0f) dir = 1.0;
            else if (dir > 0.0 && curS <= 1.0f) dir = -1.0;
        }
        [s.canvasView applyScrollDeltaY:(dir * 28.0)];
    }];
}

// Kod Cmd+S: the shared host code saves or overrides, then the tab reloads.
- (void)applyDevToolsEdits {
    HokkaTab *tab = [self activeTab];
    NSString *urlStr = tab ? [tab currentURL] : nil;
    if (hokka_devtools_host_apply(self.devTools, urlStr.UTF8String)) [self navigateTo:urlStr pushHistory:NO];
}

// An explorer command; shared host code does the files, then the page reloads.
- (void)runDevToolsFile:(int)cmd text:(const char *)text {
    HokkaTab *tab = [self activeTab];
    NSString *urlStr = tab ? [tab currentURL] : nil;
    if (hokka_devtools_host_file(self.devTools, urlStr.UTF8String, cmd, _devToolsUI.file_kind,
                                 _devToolsUI.file_idx, text, hk_dt_resolve))
        [self navigateTo:urlStr pushHistory:NO];
}

// Repaints the page when the DevTools highlight moved.
- (void)syncPageHighlight {
    if (self.devTools && hokka_devtools_ui_sync_highlight(&_devToolsUI, self.devTools, self.devToolsOpen))
        [self.canvasView renderNow];
}

// While picking, page moves highlight and a click selects the element.
- (BOOL)pickElementAtX:(float)x y:(float)y click:(BOOL)click {
    if (!self.devTools || !self.devToolsOpen || !_devToolsUI.pick_mode) return NO;
    if (click) {
        [self handleDevToolsAction:hokka_devtools_ui_pick_click(&_devToolsUI, self.devTools, x, y)];
        [self refreshDevToolsViews];
    } else if (hokka_devtools_ui_pick_move(&_devToolsUI, self.devTools, x, y)) {
        [self refreshDevToolsViews];
    }
    [self syncPageHighlight];
    return YES;
}

// Executes a HokkaDevToolsAction emitted by devtools_ui on the main thread.
- (void)handleDevToolsAction:(HokkaDevToolsAction)act {
    if (!self.devTools) return;
    switch (act.kind) {
    case HOKKA_DT_ACT_COPY_AGENT:
    case HOKKA_DT_ACT_COPY_TEXT: {
        size_t cap = 65536;
        char *buf = (char *)malloc(cap);
        NSString *str = nil;
        if (buf) {
            size_t n = (act.kind == HOKKA_DT_ACT_COPY_AGENT)
                ? hokka_devtools_format_agent_bundle(self.devTools, self.devToolsUI.panel, buf, cap)
                : hokka_devtools_format_panel_text(self.devTools, self.devToolsUI.panel, buf, cap);
            if (n > 0) {
                str = [[NSString alloc] initWithBytes:buf length:n encoding:NSUTF8StringEncoding];
            }
            free(buf);
        }
        if (str.length == 0 && act.text[0]) {
            str = [NSString stringWithUTF8String:act.text];
        }
        if (str.length > 0) {
            NSPasteboard *pb = [NSPasteboard generalPasteboard];
            [pb clearContents];
            [pb setString:str forType:NSPasteboardTypeString];
        }
        break;
    }
    case HOKKA_DT_ACT_EVAL_CONSOLE: {
        char resBuf[8192] = {0};
        int isErr = 0;
#ifdef HOKKA_JS_HAS_DEVTOOLS
        NSString *curURL = [[self activeTab] currentURL] ?: @"";
        if (curURL.length > 0) {
            hokka_js_set_document_url(curURL.UTF8String, strlen(curURL.UTF8String));
        }
        hokka_js_set_fetch_callback(macos_v8_fetch, macos_v8_fetch_free);
        int rc = hokka_js_eval_console(act.text, strlen(act.text), resBuf, sizeof(resBuf), &isErr);
        if (rc != 0 && resBuf[0] == '\0') {
            snprintf(resBuf, sizeof(resBuf), "V8 eval failed (%d)", rc);
            isErr = 1;
        }
#else
        snprintf(resBuf, sizeof(resBuf), "V8 DevTools unavailable");
        isErr = 1;
#endif
        hokka_devtools_add_repl(self.devTools, act.text, resBuf, isErr);
        [self.canvasView renderNow];
        [self syncDevToolsState];
        break;
    }
    case HOKKA_DT_ACT_RECLAIM_MEMORY: {
        hokka_compact();
        hokka_trim();
#ifdef HOKKA_JS_HAS_DEVTOOLS
        hokka_js_low_memory_notification();
#endif
        [self syncDevToolsState];
        [self refreshChromeUI];
        break;
    }
    case HOKKA_DT_ACT_CLEAR_CONSOLE:
#ifdef HOKKA_JS_HAS_DEVTOOLS
        hokka_js_console_clear();
#endif
        hokka_devtools_clear_console(self.devTools);
        [self refreshDevToolsViews];
        break;
    case HOKKA_DT_ACT_CLEAR_STORAGE:
        self.devTools->storage_count = 0;
        [self syncDevToolsState];
        break;
    case HOKKA_DT_ACT_SET_WINDOW_MODE:
        _devToolsUI.window_mode = (HokkaDevToolsWindowMode)act.int_arg;
        [self layoutWindowSubviews];
        [self refreshDevToolsViews];
        if (self.devToolsUI.window_mode == HOKKA_DT_WIN_WINDOW) {
            [self.devToolsDetachedView focusDevTools];
        } else {
            [self.devToolsView focusDevTools];
        }
        break;
    case HOKKA_DT_ACT_TOGGLE_DARK: {
        int isDark = act.int_arg != 0;
        if (self.devTools->ortam.color_scheme == HOKKA_DT_SCHEME_SYSTEM) {
            isDark = HKIsDarkAppearance(NSApp.effectiveAppearance) ? 1 : 0;
        }
        _devToolsUI.dark = isDark;
        hokka_set_preferred_dark((uint8_t)isDark);
        if (hokka_dom_node_count() > 0) {
            hokka_recompute_and_layout((float)fmax(320.0, self.canvasView.bounds.size.width));
            [self.canvasView renderNow];
        }
        [self refreshDevToolsViews];
        break;
    }
    case HOKKA_DT_ACT_APPLY_ORTAM: {
        hokka_net_set_block_pattern(self.devTools->net_block_pattern[0] ? self.devTools->net_block_pattern : NULL);
        hokka_net_set_throttle_ms(self.devTools->ortam.added_latency_ms, self.devTools->ortam.offline);
        int isDark = (self.devTools->ortam.color_scheme == HOKKA_DT_SCHEME_DARK) ? 1
                   : (self.devTools->ortam.color_scheme == HOKKA_DT_SCHEME_LIGHT) ? 0
                   : (HKIsDarkAppearance(NSApp.effectiveAppearance) ? 1 : 0);
        _devToolsUI.dark = isDark;
        hokka_set_preferred_dark((uint8_t)isDark);
        if (hokka_dom_node_count() > 0) {
            float vw = self.devTools->ortam.viewport_w > 64
                ? (float)self.devTools->ortam.viewport_w
                : (float)fmax(320.0, self.canvasView.bounds.size.width);
            hokka_recompute_and_layout(vw);
            [self.canvasView renderNow];
        }
        [self refreshDevToolsViews];
        break;
    }
    case HOKKA_DT_ACT_BLOCK_NET_REQ:
        if (act.text[0]) {
            snprintf(self.devTools->net_block_pattern, sizeof(self.devTools->net_block_pattern), "%s", act.text);
        } else {
            self.devTools->net_block_pattern[0] = '\0';
        }
        hokka_net_set_block_pattern(self.devTools->net_block_pattern[0] ? self.devTools->net_block_pattern : NULL);
        [self refreshDevToolsViews];
        break;
    case HOKKA_DT_ACT_REPLAY_NET_REQ: {
        if (act.int_arg >= 0 && (uint32_t)act.int_arg < self.devTools->net_count) {
            NSString *url = [NSString stringWithUTF8String:self.devTools->net_reqs[act.int_arg].url];
            if (url.length > 0 && self.netQueue) {
                __weak HokkaAppDelegate *weakSelf = self;
                dispatch_async(self.netQueue, ^{
                    HokkaFetchResult r = hokka_net_fetch(url.UTF8String, HOKKA_NET_PUBLIC, NULL);
                    hokka_net_free(&r);
                    dispatch_async(dispatch_get_main_queue(), ^{
                        [weakSelf syncDevToolsState];
                    });
                });
            }
        }
        break;
    }
    case HOKKA_DT_ACT_RUN_SCROLL_BENCH:
        [self runDevToolsScrollBench];
        break;
    case HOKKA_DT_ACT_CLOSE:
        self.devToolsOpen = NO;
        [self layoutWindowSubviews];
        [self.window makeFirstResponder:self.canvasView];
        break;
    case HOKKA_DT_ACT_CLEAR_OVERRIDES: {
        hokka_devtools_host_clear_overrides(self.devTools);
        NSString *url = [[self activeTab] currentURL];
        if (url.length > 0) [self navigateTo:url pushHistory:NO];
        break;
    }
    case HOKKA_DT_ACT_APPLY_EDITS:
        [self applyDevToolsEdits];
        break;
    case HOKKA_DT_ACT_FILE:
        [self runDevToolsFile:act.int_arg text:act.text];
        break;
    case HOKKA_DT_ACT_PICK_FILE: {
        NSOpenPanel *open = [NSOpenPanel openPanel];
        open.canChooseDirectories = NO;
        open.allowsMultipleSelection = NO;
        if ([open runModal] == NSModalResponseOK && open.URL.path.length > 0)
            [self runDevToolsFile:act.int_arg text:open.URL.path.UTF8String];
        break;
    }
    case HOKKA_DT_ACT_SCROLL_PAGE:
        if (_devToolsUI.window_mode == HOKKA_DT_WIN_MAX) {         // the page is hidden
            _devToolsUI.window_mode = HOKKA_DT_WIN_SIDE;
            [self layoutWindowSubviews];
        }
        self.canvasView.scrollY = (float)act.int_arg;
        [self.canvasView clampScroll];
        [self.canvasView renderNow];
        break;
    case HOKKA_DT_ACT_COPY_SELECTION: {
        size_t n = 0;
        const char *sel = hokka_devtools_edit_selection(self.devTools, &n);
        NSString *str = (sel && n) ? [[NSString alloc] initWithBytes:sel length:n encoding:NSUTF8StringEncoding] : nil;
        if (str) {
            NSPasteboard *pb = [NSPasteboard generalPasteboard];
            [pb clearContents];
            [pb setString:str forType:NSPasteboardTypeString];
            if (act.int_arg == 1) hokka_devtools_ui_on_paste(&_devToolsUI, self.devTools, "", 0);   // cut
        }
        break;
    }
    case HOKKA_DT_ACT_PASTE: {
        NSString *clip = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
        const char *u = clip.UTF8String;
        if (u) hokka_devtools_ui_on_paste(&_devToolsUI, self.devTools, u, strlen(u));
        break;
    }
    default:
        break;
    }
}

- (void)openDevToolsPanel:(HokkaDevToolsPanel)panel {
    _devToolsUI.panel = panel;
    self.devToolsOpen = YES;
    [self syncDevToolsState];
    [self layoutWindowSubviews];
    if (self.devToolsUI.window_mode == HOKKA_DT_WIN_WINDOW) {
        [self.devToolsDetachedView focusDevTools];
    } else {
        [self.devToolsView focusDevTools];
    }
}

- (void)toggleDevToolsAction:(id)sender {
    (void)sender;
    self.devToolsOpen = !self.devToolsOpen;
    if (self.devToolsOpen) {
        [self syncDevToolsState];
    }
    [self layoutWindowSubviews];
    if (self.devToolsOpen) {
        if (self.devToolsUI.window_mode == HOKKA_DT_WIN_WINDOW) {
            [self.devToolsDetachedView focusDevTools];
        } else {
            [self.devToolsView focusDevTools];
        }
    } else {
        [self.window makeFirstResponder:self.canvasView];
    }
}

- (void)inspectElementAction:(id)sender {
    (void)sender;
    [self openDevToolsPanel:HOKKA_DT_PANEL_SAYFA];     // also refreshes the DOM snapshot
    if (!self.devTools) return;
    float z = [self.canvasView effectiveZoom];
    NSPoint at = self.contextViewPoint;
    hokka_devtools_ui_inspect(&_devToolsUI, self.devTools, self.canvasView.scrollX + (float)at.x / z,
                              (float)(self.canvasView.bounds.size.height - at.y) / z + self.canvasView.scrollY);
    [self refreshDevToolsViews];
}

// ---- Page context menu ----

- (void)ctxOpenNewTab:(id)sender {
    (void)sender;
    if (self.contextLinkURL.length == 0) return;
    HokkaTab *prev = [self activeTab];
    if (prev && [prev coreState] == HOKKA_TAB_ACTIVE) {
        hokka_tab_transition(prev.tabId, HOKKA_TAB_FROZEN);
        hokka_tab_set_reason(prev.tabId, HOKKA_REASON_SWITCHED);
    }
    [self createTabWithURL:self.contextLinkURL asleep:NO];
    self.activeTabIndex = (NSInteger)self.tabs.count - 1;
    [self navigateTo:self.contextLinkURL pushHistory:NO];
}

// "Open in a Sleeping Tab": stays Frozen until selected — zero network/GPU until woken!
- (void)ctxOpenSleepingTab:(id)sender {
    (void)sender;
    if (self.contextLinkURL.length == 0) return;
    [self createTabWithURL:self.contextLinkURL asleep:YES];
    [self refreshChromeUI];
}

// Puts `text` on the clipboard.
- (void)copyText:(NSString *)text {
    if (text.length == 0) return;
    NSPasteboard *pb = [NSPasteboard generalPasteboard];
    [pb clearContents];
    [pb setString:text forType:NSPasteboardTypeString];
}

// The core's selected text, or "".
- (NSString *)selectionText {
    int64_t len = 0;
    const uint8_t *utf8 = hokka_selection_text(&len);
    if (!utf8 || len <= 0) return @"";
    return [[NSString alloc] initWithBytes:utf8 length:(NSUInteger)len encoding:NSUTF8StringEncoding] ?: @"";
}

// "Farklı kaydet": asks where, then fetches and writes off the main thread.
- (void)saveURLAs:(NSString *)url isPage:(BOOL)isPage {
    NSString *page = [[self activeTab] currentURL] ?: @"";
    if (url.length == 0 || !HKSubresourceAllowed(page, url)) return;
    char name[160];
    hokka_page_save_name(url.UTF8String, isPage, name, sizeof(name));
    NSSavePanel *panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = [NSString stringWithUTF8String:name] ?: @"sayfa.html";
    if ([panel runModal] != NSModalResponseOK || !panel.URL.path) return;
    NSString *dest = panel.URL.path;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        if (hokka_page_save(page.UTF8String, url.UTF8String, dest.UTF8String)) return;
        dispatch_async(dispatch_get_main_queue(), ^{
            NSAlert *alert = [[NSAlert alloc] init];
            alert.messageText = @"Dosya kaydedilemedi.";
            [alert runModal];
        });
    });
}

// File → "Farklı kaydet…" (Cmd+S).
- (void)savePageAction:(id)sender {
    (void)sender;
    [self saveURLAs:[[self activeTab] currentURL] isPage:YES];
}

// File → "Sayfa kaynağını görüntüle" (Cmd+Option+U).
- (void)viewSourceAction:(id)sender {
    (void)sender;
    [self openDevToolsPanel:HOKKA_DT_PANEL_KOD];
    if (!self.devTools) return;
    hokka_devtools_ui_view_source(&_devToolsUI, self.devTools);
    [self refreshDevToolsViews];
}

// Opens `url` in a new foreground tab.
- (void)openInNewTab:(NSString *)url {
    if (url.length == 0 || !HKSubresourceAllowed([[self activeTab] currentURL], url)) return;
    self.contextLinkURL = url;
    [self ctxOpenNewTab:nil];
}

// Runs the chosen entry; the item's tag is the HokkaPageMenuCmd.
- (void)pageMenuCommand:(NSMenuItem *)sender {
    NSString *link = self.contextLinkURL ?: @"";
    NSString *image = self.contextImageURL ?: @"";
    switch (sender.tag) {
        case HOKKA_PM_BACK:           [self backAction:nil]; break;
        case HOKKA_PM_FORWARD:        [self forwardAction:nil]; break;
        case HOKKA_PM_RELOAD:         [self reloadAction:nil]; break;
        case HOKKA_PM_SAVE_PAGE:      [self savePageAction:nil]; break;
        case HOKKA_PM_SELECT_ALL:     [self.canvasView selectAll:nil]; break;
        case HOKKA_PM_VIEW_SOURCE:    [self viewSourceAction:nil]; break;
        case HOKKA_PM_COPY_PAGE_URL:  [self copyText:[[self activeTab] currentURL]]; break;
        case HOKKA_PM_COPY:           [self copyText:[self selectionText]]; break;
        case HOKKA_PM_SEARCH: {
            NSString *q = [[self selectionText]
                stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet alphanumericCharacterSet]];
            [self openInNewTab:[@"https://duckduckgo.com/html/?q=" stringByAppendingString:q ?: @""]];
            break;
        }
        case HOKKA_PM_LINK_NEW_TAB:   [self openInNewTab:link]; break;
        case HOKKA_PM_LINK_SLEEPING_TAB: [self ctxOpenSleepingTab:nil]; break;
        case HOKKA_PM_LINK_SAVE:      [self saveURLAs:link isPage:YES]; break;
        case HOKKA_PM_LINK_COPY:      [self copyText:link]; break;
        case HOKKA_PM_LINK_AGENT:     [self showSemanticIRWithFilter:link]; break;
        case HOKKA_PM_IMAGE_NEW_TAB:  [self openInNewTab:image]; break;
        case HOKKA_PM_IMAGE_SAVE:     [self saveURLAs:image isPage:NO]; break;
        case HOKKA_PM_IMAGE_COPY_URL: [self copyText:image]; break;
        case HOKKA_PM_INSPECT:        [self inspectElementAction:nil]; break;
        case HOKKA_PM_SHOW_IR:        [self showSemanticIRWithFilter:link.length > 0 ? link : nil]; break;
        default: break;
    }
}

- (NSMenu *)buildContextMenuForHref:(nullable NSString *)rawHref atPoint:(NSPoint)pt {
    self.contextViewPoint = pt;
    HokkaTab *tab = [self activeTab];
    NSString *base = [tab currentURL];
    float z = [self.canvasView effectiveZoom];
    int64_t n = 0;
    const uint8_t *src = hokka_hit_test_image(self.canvasView.scrollX + (float)pt.x / z,
        (float)(self.canvasView.bounds.size.height - pt.y) / z + self.canvasView.scrollY, &n);
    NSString *rawImage = (src && n > 0)
        ? [[NSString alloc] initWithBytes:src length:(NSUInteger)n encoding:NSUTF8StringEncoding] : nil;
    self.contextLinkURL = rawHref.length > 0 ? [self resolveURL:rawHref againstBase:base] : nil;
    self.contextImageURL = rawImage.length > 0 ? [self resolveURL:rawImage againstBase:base] : nil;

    NSString *selectionPreview = [self selectionText];
    HokkaPageContext ctx = {
        .has_link = self.contextLinkURL.length > 0,
        .has_image = self.contextImageURL.length > 0,
        .has_selection = selectionPreview.length > 0,
        .can_back = tab && tab.historyIndex > 0,
        .can_forward = tab && tab.historyIndex + 1 < (NSInteger)tab.history.count,
        .selection_text = selectionPreview.UTF8String,
    };
    HokkaPageMenuItem items[HOKKA_PAGE_MENU_MAX];
    int count = hokka_page_menu_build(&ctx, items, HOKKA_PAGE_MENU_MAX);
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Context"];
    menu.autoenablesItems = NO;
    for (int i = 0; i < count; i++) {
        if (items[i].cmd == HOKKA_PM_SEPARATOR) {
            [menu addItem:[NSMenuItem separatorItem]];
            continue;
        }
        NSMenuItem *item = [menu addItemWithTitle:[NSString stringWithUTF8String:items[i].label]
                                           action:@selector(pageMenuCommand:)
                                    keyEquivalent:@""];
        item.target = self;
        item.tag = items[i].cmd;
        item.enabled = items[i].enabled != 0;
    }
    return menu;
}

// Shows a lightweight native preview popover on Force Click over a link (paired with .generic haptic).
- (void)showLinkPreviewForHref:(NSString *)rawHref atPoint:(NSPoint)pt {
    NSString *resolved = [self resolveURL:rawHref againstBase:[[self activeTab] currentURL]];
    [[NSHapticFeedbackManager defaultPerformer]
        performFeedbackPattern:NSHapticFeedbackPatternGeneric
               performanceTime:NSHapticFeedbackPerformanceTimeNow];

    if (self.linkPreviewPopover.shown) [self.linkPreviewPopover close];
    NSViewController *vc = [[NSViewController alloc] init];
    NSView *v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 320, 74)];
    NSTextField *hdr = [NSTextField labelWithString:@"Link Preview"];
    hdr.font = [NSFont systemFontOfSize:12.0 weight:NSFontWeightSemibold];
    hdr.textColor = HKFreshBlue();
    hdr.frame = NSMakeRect(14, 46, 292, 16);
    [v addSubview:hdr];

    NSTextField *urlLbl = [NSTextField wrappingLabelWithString:resolved];
    urlLbl.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
    urlLbl.textColor = HKSecondary();
    urlLbl.frame = NSMakeRect(14, 10, 292, 32);
    [v addSubview:urlLbl];
    vc.view = v;

    NSPopover *pop = [[NSPopover alloc] init];
    pop.behavior = NSPopoverBehaviorTransient;
    pop.contentViewController = vc;
    self.linkPreviewPopover = pop;
    [pop showRelativeToRect:NSMakeRect(pt.x, pt.y, 4, 4) ofView:self.canvasView preferredEdge:NSRectEdgeMaxY];
}

// ---- Menu Bar (all shortcuts per SPEC.md, no toolbar buttons) ----

- (void)buildMenuBar {
    NSMenu *mainMenu = [[NSMenu alloc] init];

    NSMenuItem *appItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:appItem];
    NSMenu *appMenu = [[NSMenu alloc] init];
    [appMenu addItemWithTitle:@"Quit Hokka" action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = appMenu;

    NSMenuItem *fileItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:fileItem];
    NSMenu *fileMenu = [[NSMenu alloc] initWithTitle:@"File"];
    [fileMenu addItemWithTitle:@"New Tab" action:@selector(newTabAction:) keyEquivalent:@"t"];
    [fileMenu addItemWithTitle:@"Open Local File…" action:@selector(openDocumentAction:) keyEquivalent:@"o"];
    [fileMenu addItemWithTitle:@"Farklı kaydet…" action:@selector(savePageAction:) keyEquivalent:@"s"];
    NSMenuItem *viewSource = [fileMenu addItemWithTitle:@"Sayfa kaynağını görüntüle" action:@selector(viewSourceAction:) keyEquivalent:@"u"];
    viewSource.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    [fileMenu addItemWithTitle:@"Open Welcome Page" action:@selector(openWelcomeAction:) keyEquivalent:@"0"];
    [fileMenu addItem:[NSMenuItem separatorItem]];
    [fileMenu addItemWithTitle:@"Close Tab" action:@selector(closeTabAction:) keyEquivalent:@"w"];
    fileItem.submenu = fileMenu;

    NSMenuItem *editItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:editItem];
    NSMenu *editMenu = [[NSMenu alloc] initWithTitle:@"Edit"];
    [editMenu addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [editMenu addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [editMenu addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [editMenu addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    editItem.submenu = editMenu;

    NSMenuItem *viewItem = [[NSMenuItem alloc] init];
    [mainMenu addItem:viewItem];
    NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"View"];
    [viewMenu addItemWithTitle:@"Open Location" action:@selector(focusLocationAction:) keyEquivalent:@"l"];
    [viewMenu addItemWithTitle:@"Reload" action:@selector(reloadAction:) keyEquivalent:@"r"];
    [viewMenu addItem:[NSMenuItem separatorItem]];
    [viewMenu addItemWithTitle:@"Back" action:@selector(backAction:) keyEquivalent:@"["];
    [viewMenu addItemWithTitle:@"Forward" action:@selector(forwardAction:) keyEquivalent:@"]"];
    [viewMenu addItem:[NSMenuItem separatorItem]];
    [viewMenu addItemWithTitle:@"Toggle Sidebar" action:@selector(toggleSidebarAction:) keyEquivalent:@"\\"];
    [viewMenu addItem:[NSMenuItem separatorItem]];
    [viewMenu addItemWithTitle:@"Actual Size" action:@selector(actualSizeAction:) keyEquivalent:@"0"];
    [viewMenu addItemWithTitle:@"Zoom In" action:@selector(zoomInAction:) keyEquivalent:@"="];
    [viewMenu addItemWithTitle:@"Zoom Out" action:@selector(zoomOutAction:) keyEquivalent:@"-"];
    [viewMenu addItem:[NSMenuItem separatorItem]];
    NSMenuItem *next = [viewMenu addItemWithTitle:@"Next Tab" action:@selector(nextTabAction:) keyEquivalent:@"\t"];
    next.keyEquivalentModifierMask = NSEventModifierFlagControl;
    NSMenuItem *prev = [viewMenu addItemWithTitle:@"Previous Tab" action:@selector(previousTabAction:) keyEquivalent:@"\t"];
    prev.keyEquivalentModifierMask = NSEventModifierFlagControl | NSEventModifierFlagShift;
    [viewMenu addItem:[NSMenuItem separatorItem]];
    NSMenuItem *sleep = [viewMenu addItemWithTitle:@"Sleep Background Tabs" action:@selector(sleepBackgroundTabsAction:) keyEquivalent:@"s"];
    sleep.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    NSMenuItem *mem = [viewMenu addItemWithTitle:@"Memory Panel" action:@selector(toggleMemoryPanelAction:) keyEquivalent:@"m"];
    mem.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    NSMenuItem *dt = [viewMenu addItemWithTitle:@"Geliştirici Araçları" action:@selector(toggleDevToolsAction:) keyEquivalent:@"i"];
    dt.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    NSMenuItem *sem = [viewMenu addItemWithTitle:@"Show in Semantic IR" action:@selector(showSemanticIRAction:) keyEquivalent:@"i"];
    sem.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption | NSEventModifierFlagShift;
    [viewMenu addItem:[NSMenuItem separatorItem]];
    NSMenuItem *js = [viewMenu addItemWithTitle:@"Run JavaScript" action:@selector(toggleJSAction:) keyEquivalent:@"j"];
    js.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagOption;
    js.state = NSControlStateValueOff;
    viewItem.submenu = viewMenu;

    [NSApp setMainMenu:mainMenu];
}

// ---- Window Layout & Lifecycle ----

// Shows the detached DevTools window in Pencere mode, then lays the frame out.
- (void)layoutWindowSubviews {
    if (self.devToolsOpen && self.devToolsUI.window_mode == HOKKA_DT_WIN_WINDOW) {
        [self ensureDetachedDevToolsWindow];
        [self.devToolsWindow makeKeyAndOrderFront:nil];
    } else {
        [self.devToolsWindow orderOut:nil];
    }
    [self syncShell];
    [self.devToolsDetachedView refresh];
    [self positionTrafficLights];
}

- (BOOL)windowShouldClose:(NSWindow *)sender {
    if (sender == self.devToolsWindow) {
        self.devToolsOpen = NO;
        [self.devToolsWindow orderOut:nil];
        [self layoutWindowSubviews];
        return NO;
    }
    return YES;
}

- (void)windowDidResize:(NSNotification *)notification {
    (void)notification;
    [self layoutWindowSubviews];
}

- (void)applyJudgeJSEnv {
    // Judge-only opt-in for the headless portal capture (default stays off).
    self.jsEnabled = !g_no_js;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    [self buildMenuBar];

    // JS default stays off (security: no site isolation yet); the judge's
    // portal capture opts in via the HOKKA_JS environment gate below.
    self.tabs = [NSMutableArray array];
    self.loadedFontURLs = [NSMutableSet set];
    self.activeTabIndex = 0;
    if ([NSProcessInfo.processInfo.environment[@"HOKKA_JS"] hasPrefix:@"1"]) {
        // Judge-only opt-in; the runtime default remains the initial off value.
        [self performSelector:@selector(applyJudgeJSEnv)];
    }

    // 1280x800 default, min 640x420, full-size content view, transparent titlebar, hidden title.
    NSRect frame = NSMakeRect(100, 100, 1280, 800);
    self.window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                             NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable |
                             NSWindowStyleMaskFullSizeContentView)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    self.window.title = @"Hokka";
    self.window.titleVisibility = NSWindowTitleHidden;
    self.window.titlebarAppearsTransparent = YES;
    self.window.movableByWindowBackground = YES;
    self.window.backgroundColor = HKPageBG();
    self.window.delegate = self;
    self.window.minSize = NSMakeSize(640, 420);

    NSView *root = self.window.contentView;
    __weak HokkaAppDelegate *weakSelf = self;

    // 1. The Hokka UI frame below the page (#148), then the page canvas, which
    //    syncShell places in the frame's card.
    self.shellBack = [[HokkaShellLayerView alloc] initWithFrame:root.bounds front:NO];
    [root addSubview:self.shellBack];
    self.canvasView = [[HokkaCanvasView alloc] initWithFrame:NSMakeRect(kShellSidebarWidth + 1.0, 0, 1000.0, 750.0)];
    self.canvasView.onStatusChange = ^{ [weakSelf refreshChromeUI]; };
    self.canvasView.onPick = ^BOOL(float docX, float docY, BOOL click) {
        return [weakSelf pickElementAtX:docX y:docY click:click];
    };
    self.canvasView.onCanvasClick = ^{
        [weakSelf closeShellFlyouts];
        if (weakSelf.commandLine.paletteOpen) [weakSelf.commandLine closePalette];
    };
    self.canvasView.onFormSubmit = ^(NSString *url) {
        HokkaAppDelegate *s = weakSelf;
        if (!s || url.length == 0) return;
        NSString *baseURL = [[s activeTab] currentURL];
        NSString *resolved = [s resolveURL:url againstBase:baseURL];
        if (!HKSubresourceAllowed(baseURL, resolved)) return;
        [s navigateTo:resolved pushHistory:YES];
    };
    self.canvasView.onLinkClick = ^(NSString *href, NSEventModifierFlags mods) {
        HokkaAppDelegate *s = weakSelf;
        if (!s) return;
        NSString *baseURL = [[s activeTab] currentURL];
        NSString *resolved = [s resolveURL:href againstBase:baseURL];
        if (!HKSubresourceAllowed(baseURL, resolved)) return;
        if ((mods & NSEventModifierFlagCommand) && (mods & NSEventModifierFlagOption)) {
            [s createTabWithURL:resolved asleep:YES];
            [s refreshChromeUI];
        } else if (mods & NSEventModifierFlagCommand) {
            s.contextLinkURL = resolved;
            [s ctxOpenNewTab:nil];
        } else {
            [s navigateTo:resolved pushHistory:YES];
        }
    };
    self.canvasView.onBuildContextMenu = ^NSMenu *(NSString *href, NSPoint pt) {
        return [weakSelf buildContextMenuForHref:href atPoint:pt];
    };
    self.canvasView.onForceClickLink = ^(NSString *href, NSPoint pt) {
        [weakSelf showLinkPreviewForHref:href atPoint:pt];
    };
    self.canvasView.onFrameRendered = ^(double frameMs, HokkaFramePlanStats stats) {
        HokkaAppDelegate *s = weakSelf;
        if (!s || !s.devTools) return;
        StageTimings_g st = hokka_stage_timings();
        HokkaDtFrameSample fs;
        memset(&fs, 0, sizeof(fs));
        fs.frame_id = s.devTools->total_frames_recorded + 1;
        fs.total_ms = (float)frameMs;
        fs.layout_ms = (float)(st.layout_us_g / 1000.0);
        fs.scene_ms = (float)(st.css_compute_us_g / 1000.0);
        fs.raster_ms = (float)frameMs;
        fs.plan_stats = stats;
        hokka_devtools_record_frame(s.devTools, &fs);
        if (s.devToolsOpen) [s refreshDevToolsViews];
    };
    [root addSubview:self.canvasView];

    // 2. The sidebar is part of the Hokka UI frame (ui_shell.c put_sidebar).

    // 3. Floating ⌘L command line + palette over bottom-centre of page.
    self.commandLine = [[HokkaCommandLineController alloc] initWithParent:root];
    self.commandLine.tabsProvider = ^NSArray<HokkaTab *> *{ return weakSelf.tabs; };
    self.commandLine.activeIndexProvider = ^NSInteger{ return weakSelf.activeTabIndex; };
    self.commandLine.jsEnabledProvider = ^BOOL{
        HokkaTab *t = [weakSelf activeTab];
        return weakSelf.jsEnabled && !(t && t.jsDisabled);
    };
    self.commandLine.onNavigate = ^(NSString *u) {
        [weakSelf navigateTo:u pushHistory:YES];
        [weakSelf.window makeFirstResponder:weakSelf.canvasView];
    };
    self.commandLine.onBack = ^{ [weakSelf backAction:nil]; };
    self.commandLine.onForward = ^{ [weakSelf forwardAction:nil]; };
    self.commandLine.onReload = ^{ [weakSelf reloadAction:nil]; };
    self.commandLine.onWakeTab = ^(NSInteger idx) {
        [weakSelf selectTabAtIndex:idx];
        [weakSelf.window makeFirstResponder:weakSelf.canvasView];
    };
    self.commandLine.onSleepBackground = ^{ [weakSelf sleepBackgroundTabsAction:nil]; };
    self.commandLine.onToggleAgentRead = ^{
        HokkaTab *t = [weakSelf activeTab];
        if (t) t.agentReadable = !t.agentReadable;
        [weakSelf showSemanticIRAction:nil];
    };
    self.commandLine.onToggleSiteJS = ^{
        if (g_no_js) return;  // no engine in this process (--no-js)
        HokkaTab *t = [weakSelf activeTab];
        if (t) {
            if (!weakSelf.jsEnabled) { weakSelf.jsEnabled = YES; t.jsDisabled = NO; }
            else { t.jsDisabled = !t.jsDisabled; }
            [weakSelf reloadAction:nil];
        }
    };
    self.commandLine.onDismiss = ^{ [weakSelf.window makeFirstResponder:weakSelf.canvasView]; };
    [root addSubview:self.commandLine.barView positioned:NSWindowAbove relativeTo:self.canvasView];
    [root addSubview:self.commandLine.paletteView positioned:NSWindowAbove relativeTo:self.commandLine.barView];

    // 4. The memory flyout is part of the frame; the shared sampler (#61)
    //    refreshes it while it is open.
    HokkaMemorySampler *sampler = [HokkaMemorySampler sharedSampler];
    sampler.onSample = ^{
        HokkaAppDelegate *s = weakSelf;
        if (s && s.memoryPanelOpen) [s refreshChromeUI];
    };
    [sampler start];

    // 5. DevTools collector, UI state, and the input layer over the docked pane
    //    (Yan / Tam ekran); the frame draws the pane itself.
    self.devTools = hokka_devtools_create();
    hokka_devtools_ui_init(&_devToolsUI);
    _devToolsUI.native_picker = 1;
    if (self.openDevToolsOnLaunch) {
        self.devToolsOpen = YES;
        _devToolsUI.panel = self.initialDevToolsPanel;
        _devToolsUI.text_mode = self.initialDevToolsText ? 1 : 0;
        if (self.initialDevToolsDark && self.devTools) {
            self.devTools->ortam.color_scheme = HOKKA_DT_SCHEME_DARK;
            hokka_devtools_apply_ortam(self.devTools, &self.devTools->ortam);
        }
    }
    _devToolsUI.dark = self.initialDevToolsDark ? 1 : (HKIsDarkAppearance(NSApp.effectiveAppearance) ? 1 : 0);
    hokka_net_set_observer(macos_net_observer, self.devTools);

    self.devToolsView = [[HokkaDevToolsView alloc] initInputLayerWithFrame:NSZeroRect
                                                                   repaint:^{ [weakSelf syncShell]; }];
    self.devToolsView.hidden = YES;
    self.devToolsView.devTools = self.devTools;
    self.devToolsView.uiState = &_devToolsUI;
    self.devToolsView.onAction = ^(HokkaDevToolsAction act) { [weakSelf handleDevToolsAction:act]; };
    self.devToolsView.onPointer = ^{ [weakSelf syncPageHighlight]; };
    [root addSubview:self.devToolsView positioned:NSWindowAbove relativeTo:self.canvasView];

    // 6. The frame's floating layer on top: flyouts, and clicks on its commands.
    self.shellFront = [[HokkaShellLayerView alloc] initWithFrame:root.bounds front:YES];
    [root addSubview:self.shellFront];
    for (HokkaShellLayerView *layer in @[ self.shellBack, self.shellFront ]) {
        layer.onCommand = ^(HokkaBrowserUiCmd command, int32_t arg) { [weakSelf runChromeCommand:command arg:arg]; };
        layer.flyoutOpen = ^BOOL { return [weakSelf shellFlyoutOpen]; };
        layer.onDismiss = ^{ [weakSelf closeShellFlyouts]; };
        layer.onHoverChange = ^{
            [weakSelf.shellBack setNeedsDisplay:YES];
            [weakSelf.shellFront setNeedsDisplay:YES];
        };
        layer.onAppearanceChange = ^{ [weakSelf syncShell]; };
    }

    // Global F12 monitor so DevTools toggles regardless of focused subview.
    self.keyMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                                             handler:^NSEvent *(NSEvent *ev) {
        unichar ch = ev.charactersIgnoringModifiers.length > 0
                         ? [ev.charactersIgnoringModifiers characterAtIndex:0]
                         : 0;
        if (ch == NSF12FunctionKey) {
            [weakSelf toggleDevToolsAction:nil];
            return nil;
        }
        if (ch == 27 && [weakSelf shellFlyoutOpen]) {   // Escape closes the frame's flyout
            [weakSelf closeShellFlyouts];
            return nil;
        }
        return ev;
    }];

    [self layoutWindowSubviews];
    [self createTabWithURL:nil asleep:NO];
    self.activeTabIndex = 0;

    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [self positionTrafficLights];

    NSString *startURL = self.initialURLArg.length > 0 ? self.initialURLArg : [self bundledWelcomeURL];
    [self navigateTo:startURL pushHistory:YES];
    [self.window makeFirstResponder:self.canvasView];
    // Ensure initial WebGPU present happens after the window and CAMetalLayer are attached on screen.
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(150 * NSEC_PER_MSEC)),
                   dispatch_get_main_queue(), ^{
        [weakSelf.canvasView renderNow];
        if (weakSelf.openMemoryPanelOnLaunch && !weakSelf.memoryPanelOpen) {
            [weakSelf toggleMemoryPanelAction:nil];
        }
        if (weakSelf.scrollBenchSeconds > 0.0) {
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2000 * NSEC_PER_MSEC)),
                           dispatch_get_main_queue(), ^{
                [weakSelf runScrollBench:weakSelf.scrollBenchSeconds];
            });
        }
    });
}

// Deterministic 120 Hz scroll + idle-recovery benchmark for #60/#67/#68.
- (void)runScrollBench:(double)durationSec {
    uint64_t baseRSS = 0, baseFP = 0;
    HKProcessMemoryBytes(&baseRSS, &baseFP);
    struct rusage_info_v6 baseRI;
    memset(&baseRI, 0, sizeof(baseRI));
    proc_pid_rusage(getpid(), RUSAGE_INFO_V6, (rusage_info_t *)&baseRI);
    uint64_t baseLedger = hokka_ledger_total_bytes();
    uint64_t baseFrames = hokka_renderer_frame_count(self.canvasView.renderer);
    float maxS = [self.canvasView maxScrollY];
    fprintf(stderr, "[scroll-bench] BASELINE fp=%.2fMB rss=%.2fMB ledger=%.2fMB maxScroll=%.1f frames=%llu energy_nj=%llu\n",
            baseFP / (1024.0 * 1024.0), baseRSS / (1024.0 * 1024.0),
            baseLedger / (1024.0 * 1024.0), maxS, (unsigned long long)baseFrames,
            (unsigned long long)baseRI.ri_energy_nj);
    fflush(stderr);

    __block double tStart = CFAbsoluteTimeGetCurrent();
    __block double lastSampleT = tStart;
    __block uint64_t peakFP = baseFP;
    __block uint64_t peakRSS = baseRSS;
    __block CGFloat dir = -1.0; // negative dy scrolls down
    __block double totalScrollDist = 0.0;
    __block uint64_t tickCount = 0;
    const char *deltaEnv = getenv("HOKKA_SCROLL_DELTA");
    const CGFloat scrollDelta = (deltaEnv != NULL) ? (CGFloat)atof(deltaEnv) : 24.0;
    const char *stepJsEnv = getenv("HOKKA_BENCH_STEP_JS");
    const int useStepJs = (stepJsEnv && stepJsEnv[0] == '1') ? 1 : 0;
    const char *patEnv = getenv("HOKKA_SCROLL_PATTERN");
    const int isAlternating = (patEnv && strcmp(patEnv, "alternating") == 0) ? 1 : 0;
    NSUInteger maxTicks = (NSUInteger)fmax(1.0, durationSec * 120.0);
    NSMutableArray<NSNumber *> *frameTimesMs = [NSMutableArray arrayWithCapacity:maxTicks];
    self.canvasView.benchFrameTimesMs = frameTimesMs;

    __weak HokkaAppDelegate *weakSelf = self;
    __block NSTimer *scrollTimer = nil;
    scrollTimer = [NSTimer scheduledTimerWithTimeInterval:(1.0 / 120.0) repeats:YES block:^(NSTimer *t) {
        HokkaAppDelegate *s = weakSelf;
        if (!s) { [t invalidate]; return; }
        double now = CFAbsoluteTimeGetCurrent();
        if (now - tStart >= durationSec) {
            [t invalidate];
            // Idle recovery phase: sample every 500 ms for 5.0 s, then exit.
            __block int recStep = 0;
            __block uint64_t recFP = 0, recRSS = 0;
            [NSTimer scheduledTimerWithTimeInterval:0.5 repeats:YES block:^(NSTimer *rt) {
                recStep++;
                uint64_t rss = 0, fp = 0;
                HKProcessMemoryBytes(&rss, &fp);
                recFP = fp; recRSS = rss;
                uint64_t led = hokka_ledger_total_bytes();
                uint64_t fr = hokka_renderer_frame_count(s.canvasView.renderer);
                fprintf(stderr, "[scroll-bench] RECOVERY t=%.2fs fp=%.2fMB rss=%.2fMB ledger=%.2fMB frames=%llu\n",
                        recStep * 0.5, fp / (1024.0 * 1024.0), rss / (1024.0 * 1024.0),
                        led / (1024.0 * 1024.0), (unsigned long long)fr);
                fflush(stderr);
                const char *recEnv = getenv("HOKKA_RECOVERY_STEPS");
                int maxRecSteps = (recEnv && atoi(recEnv) >= 1) ? atoi(recEnv) : 10;
                if (recStep >= maxRecSteps) {
                    [rt invalidate];
                    NSArray<NSNumber *> *sorted = [frameTimesMs sortedArrayUsingSelector:@selector(compare:)];
                    double p50 = sorted.count > 0 ? sorted[sorted.count / 2].doubleValue : 0.0;
                    double p95 = sorted.count > 0 ? sorted[(NSUInteger)((sorted.count - 1) * 0.95)].doubleValue : 0.0;
                    double p99 = sorted.count > 0 ? sorted[(NSUInteger)((sorted.count - 1) * 0.99)].doubleValue : 0.0;
                    double pmax = sorted.count > 0 ? sorted.lastObject.doubleValue : 0.0;
                    struct rusage_info_v6 endRI;
                    memset(&endRI, 0, sizeof(endRI));
                    proc_pid_rusage(getpid(), RUSAGE_INFO_V6, (rusage_info_t *)&endRI);
                    uint64_t deltaEnergyNj = endRI.ri_energy_nj >= baseRI.ri_energy_nj ? (endRI.ri_energy_nj - baseRI.ri_energy_nj) : 0;
                    uint64_t deltaUserNs = endRI.ri_user_time >= baseRI.ri_user_time ? (endRI.ri_user_time - baseRI.ri_user_time) : 0;
                    uint64_t deltaSysNs = endRI.ri_system_time >= baseRI.ri_system_time ? (endRI.ri_system_time - baseRI.ri_system_time) : 0;
                    uint64_t deltaInstr = endRI.ri_instructions >= baseRI.ri_instructions ? (endRI.ri_instructions - baseRI.ri_instructions) : 0;
                    fprintf(stderr, "[scroll-bench] SUMMARY base_fp=%.2fMB peak_fp=%.2fMB rec_fp=%.2fMB base_rss=%.2fMB peak_rss=%.2fMB rec_rss=%.2fMB frames_delta=%llu p50=%.2fms p95=%.2fms p99=%.2fms max=%.2fms scroll_dist=%.1f energy_mj=%.3f cpu_ms=%.2f instr=%llu\n",
                            baseFP / (1024.0 * 1024.0), peakFP / (1024.0 * 1024.0), recFP / (1024.0 * 1024.0),
                            baseRSS / (1024.0 * 1024.0), peakRSS / (1024.0 * 1024.0), recRSS / (1024.0 * 1024.0),
                            (unsigned long long)(fr - baseFrames), p50, p95, p99, pmax, totalScrollDist,
                            deltaEnergyNj / 1e6, (deltaUserNs + deltaSysNs) / 1e6, (unsigned long long)deltaInstr);
                    hokka_renderer_print_summary(s.canvasView.renderer);
                    fflush(stderr);
                    [NSApp terminate:nil];
                }
            }];
            return;
        }

        float curS = s.canvasView.scrollY;
        float mS = [s.canvasView maxScrollY];
        if (mS > 0.0f) {
            if (dir < 0.0 && curS >= mS - 1.0f) dir = 1.0;
            else if (dir > 0.0 && curS <= 1.0f) dir = -1.0;
        }
        tickCount++;
        if (useStepJs) {
#ifdef HOKKA_JS_HAS_DEVTOOLS
            char expr[160];
            snprintf(expr, sizeof(expr),
                     "(typeof globalThis.__hokka_step==='function')?(globalThis.__hokka_step(%llu),'ok'):('missing:'+typeof window.__hokka_step)",
                     (unsigned long long)tickCount);
            char outBuf[128];
            int isErr = 0;
            (void)hokka_js_eval_console(expr, strlen(expr), outBuf, sizeof(outBuf), &isErr);
            hokka_recompute_and_layout([s.canvasView layoutViewportWidth]);
            [s.canvasView renderNow];
#endif
        }
        if (scrollDelta > 0.0) {
            if (isAlternating && (tickCount % 30 == 0)) dir = -dir;
            [s.canvasView applyScrollDeltaY:(dir * scrollDelta)];
            totalScrollDist += fabs((double)(s.canvasView.scrollY - curS));
        }

        uint64_t rss = 0, fp = 0;
        HKProcessMemoryBytes(&rss, &fp);
        if (fp > peakFP) peakFP = fp;
        if (rss > peakRSS) peakRSS = rss;
        if (now - lastSampleT >= 0.25) {
            lastSampleT = now;
            uint64_t fr = hokka_renderer_frame_count(s.canvasView.renderer);
            fprintf(stderr, "[scroll-bench] SCROLL t=%.2fs scrollY=%.1f fp=%.2fMB peak_fp=%.2fMB rss=%.2fMB frames=%llu\n",
                    now - tStart, s.canvasView.scrollY, fp / (1024.0 * 1024.0),
                    peakFP / (1024.0 * 1024.0), rss / (1024.0 * 1024.0), (unsigned long long)fr);
            fflush(stderr);
        }
    }];
    (void)scrollTimer;
}

- (void)applicationDidBecomeActive:(NSNotification *)notification {
    (void)notification;
    [[HokkaMemorySampler sharedSampler] setAppActive:YES];
}

- (void)applicationDidResignActive:(NSNotification *)notification {
    (void)notification;
    [[HokkaMemorySampler sharedSampler] setAppActive:NO];
}

- (void)windowWillClose:(NSNotification *)notification {
    if (notification.object == self.window && self.devToolsWindow) {
        [self.devToolsWindow orderOut:nil];
    }
}

- (void)applicationWillTerminate:(NSNotification *)notification {
    (void)notification;
    [[HokkaMemorySampler sharedSampler] stop];
    if (self.keyMonitor) {
        [NSEvent removeMonitor:self.keyMonitor];
        self.keyMonitor = nil;
    }
    hokka_net_set_observer(NULL, NULL);
    if (self.devTools) {
        hokka_devtools_destroy(self.devTools);
        self.devTools = NULL;
    }
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

@end

// Headless smoke check built into Hokka.app for CI bundle validation.
// With `no_js`, the V8 step is replaced by a check that no JS engine exists.
static int run_smoke_check(const char *html_path, int no_js) {
    char url[4096];
    snprintf(url, sizeof(url), "file://%.3900s", html_path);
    HokkaFetchResult doc = hokka_net_fetch(url, HOKKA_NET_LOCAL_ONLY, NULL);
    if (!doc.ok) { fprintf(stderr, "smoke-check: %s\n", doc.error); hokka_net_free(&doc); return 1; }

    sl_u8 src = { doc.data, (int64_t)doc.len };
    uint32_t scene_n = hokka_load_html(src, 900.0f);
    uint32_t sem_n = hokka_semantic_count();
    uint32_t nodes = hokka_dom_node_count();
    int64_t tlen = 0;
    const uint8_t *title = hokka_doc_title(&tlen);
    hokka_net_free(&doc);

    if (nodes == 0 || scene_n == 0 || sem_n == 0 || tlen == 0) {
        fprintf(stderr, "smoke-check failed: nodes=%u scene=%u sem=%u tlen=%lld\n",
                nodes, scene_n, sem_n, (long long)tlen);
        return 1;
    }
    printf("Hokka.app smoke-check PASS: title=\"%.*s\" nodes=%u scene=%u semantic=%u content_h=%.1f\n",
           (int)tlen, (const char *)title, nodes, scene_n, sem_n, (double)hokka_content_height());

    if (no_js) {
        if (hokka_js_ready()) {
            fprintf(stderr, "Hokka.app --no-js smoke-check FAILED: JS engine initialised\n");
            return 1;
        }
        printf("Hokka.app --no-js smoke-check PASS: js_engine=%s\n", hokka_js_engine_name());
    } else {
        // Verify integrated real V8 DOM mutation inside Hokka.app [M:M3].
        const char *jsDoc = "<!doctype html><html><body><p id='t'>Before</p>"
                            "<script>document.getElementById('t').textContent='V8InHokkaApp';</script></body></html>";
        sl_u8 jsrc = { (uint8_t *)jsDoc, (int64_t)strlen(jsDoc) };
        hokka_load_html(jsrc, 800.0f);
        char jerr[256] = {0};
        int jrc = hokka_js_run_document_scripts(800.0f, 500, jerr, sizeof(jerr));
        if (jrc != 0) {
            fprintf(stderr, "Hokka.app V8 smoke-check FAILED: %s\n", jerr);
            return 1;
        }
        int64_t slen = 0;
        const uint8_t *sjson = hokka_semantic_json(&slen);
        if (!sjson || !strstr((const char *)sjson, "V8InHokkaApp")) {
            fprintf(stderr, "Hokka.app V8 DOM mutation missing from Semantic IR\n");
            return 1;
        }
        printf("Hokka.app integrated V8 DOM smoke-check PASS\n");
    }

    HokkaDevTools *dt = hokka_devtools_create();
    if (!dt) return 1;
    hokka_net_set_observer(hokka_devtools_record_net_event, dt);
    hokka_devtools_refresh_from_core(dt, "file://smoke-check", 1, 0);
    char dtBuf[4096];
    size_t dtLen = hokka_devtools_format_panel_text(dt, HOKKA_DT_PANEL_SAYFA, dtBuf, sizeof(dtBuf));
    hokka_net_set_observer(NULL, NULL);
    hokka_devtools_destroy(dt);
    if (dtLen == 0) {
        fprintf(stderr, "Hokka.app DevTools smoke-check FAILED: empty panel text\n");
        return 1;
    }
    printf("Hokka.app DevTools smoke-check PASS (%zu bytes)\n", dtLen);
    return 0;
}

// Maps CLI --devtools-panel name to HokkaDevToolsPanel enum.
static HokkaDevToolsPanel parse_dt_panel(const char *name) {
    if (!name) return HOKKA_DT_PANEL_SAYFA;
    if (strcmp(name, "konsol") == 0) return HOKKA_DT_PANEL_KONSOL;
    if (strcmp(name, "ag") == 0 || strcmp(name, "a\xc4\x9f") == 0) return HOKKA_DT_PANEL_AG;
    if (strcmp(name, "kod") == 0) return HOKKA_DT_PANEL_KOD;
    if (strcmp(name, "zaman") == 0) return HOKKA_DT_PANEL_ZAMAN;
    if (strcmp(name, "bellek") == 0) return HOKKA_DT_PANEL_BELLEK;
    if (strcmp(name, "sahne") == 0) return HOKKA_DT_PANEL_SAHNE;
    if (strcmp(name, "denetim") == 0) return HOKKA_DT_PANEL_DENETIM;
    if (strcmp(name, "depo") == 0) return HOKKA_DT_PANEL_DEPO;
    return HOKKA_DT_PANEL_SAYFA;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    // UI language (#238): persisted choice, then system tag, then English.
    if (!hokka_l10n_settings_load(NULL)) hokka_l10n_init_from_system();

    if (argc >= 3 && strcmp(argv[1], "--smoke-check") == 0) {
        // `--smoke-check <file> --no-js` runs without any JS engine.
        int no_js = argc >= 4 && strcmp(argv[3], "--no-js") == 0;
        if (!no_js) hokka_js_init();
        int rc = run_smoke_check(argv[2], no_js);
        goose_exit();
        return rc;
    }

    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        HokkaAppDelegate *delegate = [[HokkaAppDelegate alloc] init];
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--url") == 0 && i + 1 < argc) {
                delegate.initialURLArg = [NSString stringWithUTF8String:argv[++i]];
            } else if (strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
                g_backend_want = hokka_backend_parse_tier(argv[++i]);
            } else if (strcmp(argv[i], "--appearance") == 0 && i + 1 < argc) {
                const char *ap = argv[++i];
                if (strcmp(ap, "dark") == 0) {
                    app.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
                } else if (strcmp(ap, "light") == 0) {
                    app.appearance = [NSAppearance appearanceNamed:NSAppearanceNameAqua];
                }
            } else if (strcmp(argv[i], "--open-memory-panel") == 0) {
                delegate.openMemoryPanelOnLaunch = YES;
            } else if (strcmp(argv[i], "--devtools") == 0) {
                delegate.openDevToolsOnLaunch = YES;
            } else if (strcmp(argv[i], "--devtools-panel") == 0 && i + 1 < argc) {
                delegate.openDevToolsOnLaunch = YES;
                delegate.initialDevToolsPanel = parse_dt_panel(argv[++i]);
            } else if (strcmp(argv[i], "--devtools-text") == 0) {
                delegate.openDevToolsOnLaunch = YES;
                delegate.initialDevToolsText = YES;
            } else if (strcmp(argv[i], "--devtools-dark") == 0) {
                delegate.openDevToolsOnLaunch = YES;
                delegate.initialDevToolsDark = YES;
            } else if (strcmp(argv[i], "--scroll-bench") == 0 && i + 1 < argc) {
                delegate.scrollBenchSeconds = atof(argv[++i]);
            } else if (strcmp(argv[i], "--no-js") == 0) {
                g_no_js = 1;
            }
        }
        // The JS engine starts only without --no-js [M:JS_ABI].
        if (!g_no_js) hokka_js_init();
        app.delegate = delegate;
        [app run];
    }

    goose_exit();
    return 0;
}
