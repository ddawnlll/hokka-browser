// ============================================================================
// macos/main.m — Thin native macOS AppKit shell for Hokka (M1c + M2)
// ============================================================================
//
// WHY
//   Provides a native macOS browser window driving Hokka's Goose core,
//   host/net_broker.c (libcurl + TLS), and webgpu.h draw-on-demand Metal
//   renderer — with zero WebKit or Chromium [M:Y1] [M:Y2] [M:M2].
//
// WHAT
//   - Native NSWindow with Back/Forward/Reload/Open/Demo/New-Tab toolbar,
//     location bar (local paths + http:// + https://), and tab selector
//   - Clickable links via Scene IR hit-testing (hokka_hit_test_href + hokka_url_resolve)
//   - External <link rel="stylesheet"> loading through host/net_broker.c
//   - Per-tab navigation history and scroll position
//   - Headless `--smoke-check <file.html>` mode for CI bundle validation
//
// WHERE
//   AppKit events (this file) ──calls──▶ hokka_* (Goose core)
//                             ──calls──▶ hokka_net_fetch (host/net_broker.c)
//                             ──calls──▶ HokkaRenderer (webgpu.h / Metal)
//
// INVARIANTS
//   - Never silently falls back to WKWebView [M:Y2].
//   - Draw-on-demand: renders only on load, resize, scroll, or tab switch.
//   - All Goose exports run on the main thread that called goose_init [M:EXPORT_CONTRACT].
//
// MONOGRAPH   [M:Y1] [M:Y2] [M:Y8] [M:I9] [M:M1c] [M:M2]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "net_broker.h"
#include "hokka_v8.h"
#include "wgpu_renderer.h"

@interface HokkaTab : NSObject
@property (nonatomic, strong) NSMutableArray<NSString *> *history;
@property (nonatomic, assign) NSInteger historyIndex;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, assign) float scrollY;
@end

@implementation HokkaTab
- (instancetype)init {
    self = [super init];
    if (self) {
        _history = [NSMutableArray array];
        _historyIndex = -1;
        _title = @"New Tab";
        _scrollY = 0.0f;
    }
    return self;
}
- (NSString *)currentURL {
    if (self.historyIndex >= 0 && (NSUInteger)self.historyIndex < self.history.count) {
        return self.history[(NSUInteger)self.historyIndex];
    }
    return @"";
}
@end

@interface HokkaCanvasView : NSView
@property (nonatomic, assign) HokkaRenderer *renderer;
@property (nonatomic, assign) float scrollY;
@property (nonatomic, copy) void (^onStatusChange)(void);
@property (nonatomic, copy) void (^onLinkClick)(NSString *href);
- (void)renderNow;
- (void)clampScroll;
@end

@implementation HokkaCanvasView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawOnSetNeedsDisplay;
    }
    return self;
}

- (CALayer *)makeBackingLayer {
    CAMetalLayer *ml = [CAMetalLayer layer];
    ml.pixelFormat = MTLPixelFormatBGRA8Unorm;
    ml.contentsScale = self.window ? self.window.backingScaleFactor : 2.0;
    return ml;
}

- (BOOL)acceptsFirstResponder { return YES; }

- (void)ensureRenderer {
    if (self.renderer) return;
    CAMetalLayer *ml = (CAMetalLayer *)self.layer;
    if (![ml isKindOfClass:[CAMetalLayer class]]) return;
    CGFloat scale = self.window ? self.window.backingScaleFactor : 2.0;
    ml.contentsScale = scale;
    uint32_t wpx = (uint32_t)fmax(1.0, self.bounds.size.width * scale);
    uint32_t hpx = (uint32_t)fmax(1.0, self.bounds.size.height * scale);
    self.renderer = hokka_renderer_create(ml, wpx, hpx);
}

- (void)clampScroll {
    float maxScroll = hokka_content_height() - (float)self.bounds.size.height + 24.0f;
    if (maxScroll < 0.0f) maxScroll = 0.0f;
    if (self.scrollY < 0.0f) self.scrollY = 0.0f;
    if (self.scrollY > maxScroll) self.scrollY = maxScroll;
}

- (void)renderNow {
    [self ensureRenderer];
    if (!self.renderer) return;
    CGFloat scale = self.window ? self.window.backingScaleFactor : 2.0;
    uint32_t wpx = (uint32_t)fmax(1.0, self.bounds.size.width * scale);
    uint32_t hpx = (uint32_t)fmax(1.0, self.bounds.size.height * scale);
    hokka_renderer_resize(self.renderer, wpx, hpx);
    [self clampScroll];
    hokka_renderer_draw(self.renderer, self.scrollY, (float)scale);
    if (self.onStatusChange) self.onStatusChange();
}

- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    if (newSize.width > 64.0 && hokka_dom_node_count() > 0) {
        hokka_layout((float)newSize.width);
        [self renderNow];
    }
}

- (void)mouseUp:(NSEvent *)event {
    NSPoint loc = [self convertPoint:event.locationInWindow fromView:nil];
    float docX = (float)loc.x;
    float docY = (float)(self.bounds.size.height - loc.y) + self.scrollY;
    int64_t hlen = 0;
    const uint8_t *href = hokka_hit_test_href(docX, docY, &hlen);
    if (href && hlen > 0 && self.onLinkClick) {
        NSString *s = [[NSString alloc] initWithBytes:href length:(NSUInteger)hlen encoding:NSUTF8StringEncoding];
        if (s.length > 0) self.onLinkClick(s);
    }
}

- (void)scrollWheel:(NSEvent *)event {
    CGFloat dy = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY : (event.scrollingDeltaY * 18.0);
    self.scrollY -= (float)dy;
    [self renderNow];
}

- (void)keyDown:(NSEvent *)event {
    unichar ch = event.charactersIgnoringModifiers.length > 0
                     ? [event.charactersIgnoringModifiers characterAtIndex:0]
                     : 0;
    float pageStep = fmaxf(120.0f, (float)self.bounds.size.height * 0.85f);
    if (ch == NSDownArrowFunctionKey)      { self.scrollY += 48.0f; [self renderNow]; }
    else if (ch == NSUpArrowFunctionKey)   { self.scrollY -= 48.0f; [self renderNow]; }
    else if (ch == NSPageDownFunctionKey || ch == ' ') { self.scrollY += pageStep; [self renderNow]; }
    else if (ch == NSPageUpFunctionKey)    { self.scrollY -= pageStep; [self renderNow]; }
    else if (ch == NSHomeFunctionKey)      { self.scrollY = 0.0f; [self renderNow]; }
    else if (ch == NSEndFunctionKey)       { self.scrollY = hokka_content_height(); [self renderNow]; }
    else { [super keyDown:event]; }
}

- (void)dealloc {
    if (self.renderer) {
        hokka_renderer_destroy(self.renderer);
        self.renderer = NULL;
    }
}

@end

@interface HokkaAppDelegate : NSObject <NSApplicationDelegate, NSTextFieldDelegate, NSWindowDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) NSTextField *locationField;
@property (nonatomic, strong) NSTextField *statusLabel;
@property (nonatomic, strong) NSButton *jsToggle;
@property (nonatomic, strong) NSSegmentedControl *tabBar;
@property (nonatomic, strong) HokkaCanvasView *canvasView;
@property (nonatomic, strong) NSMutableArray<HokkaTab *> *tabs;
@property (nonatomic, assign) NSInteger activeTabIndex;
@end

@implementation HokkaAppDelegate

- (HokkaTab *)activeTab {
    if (self.activeTabIndex >= 0 && (NSUInteger)self.activeTabIndex < self.tabs.count) {
        return self.tabs[(NSUInteger)self.activeTabIndex];
    }
    return nil;
}

- (NSString *)bundledWelcomeURL {
    NSString *res = [[NSBundle mainBundle] pathForResource:@"welcome" ofType:@"html"];
    if (res && [[NSFileManager defaultManager] fileExistsAtPath:res]) {
        return [@"file://" stringByAppendingString:res];
    }
    return @"file://fixtures/welcome.html";
}

- (void)rebuildTabBar {
    self.tabBar.segmentCount = (NSInteger)self.tabs.count;
    for (NSUInteger i = 0; i < self.tabs.count; i++) {
        NSString *lbl = self.tabs[i].title.length > 0 ? self.tabs[i].title : @"Tab";
        if (lbl.length > 22) lbl = [[lbl substringToIndex:21] stringByAppendingString:@"..."];
        [self.tabBar setLabel:lbl forSegment:(NSInteger)i];
    }
    if (self.activeTabIndex >= 0 && (NSUInteger)self.activeTabIndex < self.tabs.count) {
        self.tabBar.selectedSegment = self.activeTabIndex;
    }
}

- (void)updateStatusWithMessage:(NSString *)msg {
    if (msg) {
        self.statusLabel.stringValue = msg;
        return;
    }
    int64_t tlen = 0;
    const uint8_t *tptr = hokka_doc_title(&tlen);
    NSString *title = (tptr && tlen > 0)
                          ? [[NSString alloc] initWithBytes:tptr length:(NSUInteger)tlen encoding:NSUTF8StringEncoding]
                          : @"Untitled";
    HokkaTab *tab = [self activeTab];
    if (tab) {
        tab.title = title;
        tab.scrollY = self.canvasView.scrollY;
        [self rebuildTabBar];
    }
    double ledgerKiB = (double)hokka_ledger_total_bytes() / 1024.0;
    self.window.title = [NSString stringWithFormat:@"%@ — Hokka", title];
    self.statusLabel.stringValue = [NSString stringWithFormat:
        @"Hokka (Goose v2026.5 + V8 + webgpu.h)  |  Tabs: %lu  |  DOM: %u  |  Scene: %u  |  Ledger: %.1f KiB / 1 GiB  |  GPU Frames: %llu",
        (unsigned long)self.tabs.count,
        hokka_dom_node_count(),
        hokka_scene_count(),
        ledgerKiB,
        (unsigned long long)hokka_renderer_frame_count(self.canvasView.renderer)];
}

- (void)loadErrorPageWithTitle:(NSString *)title message:(NSString *)message {
    NSString *html = [NSString stringWithFormat:
        @"<!doctype html><html lang='en'><head><title>%@</title>"
         "<style>body{background:#faf9f5;color:#1a1a23;margin:36px;max-width:700px;}"
         ".err{background:#fff;border:1px solid #dc2626;border-radius:8px;padding:20px;}"
         "h1{color:#991b1b;font-size:24px;margin-top:0;}</style></head>"
         "<body><div class='err'><h1>%@</h1><p>%@</p>"
         "<p>Hokka renders directly with its own Goose engine and never falls back to WebKit.</p>"
         "</div></body></html>", title, title, message];
    NSData *data = [html dataUsingEncoding:NSUTF8StringEncoding];
    sl_u8 src = { (uint8_t *)data.bytes, (int64_t)data.length };
    hokka_load_html(src, (float)fmax(320.0, self.canvasView.bounds.size.width));
    self.canvasView.scrollY = 0.0f;
    [self.canvasView renderNow];
    [self updateStatusWithMessage:[NSString stringWithFormat:@"Error: %@", title]];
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
            urlStr = [@"file://" stringByAppendingString:urlStr];
        }
    }

    [self updateStatusWithMessage:[NSString stringWithFormat:@"Loading %@ ...", urlStr]];
    HokkaFetchResult doc = hokka_net_fetch(urlStr.UTF8String, HOKKA_NET_PUBLIC, NULL);
    if (!doc.ok) {
        NSString *errStr = [NSString stringWithUTF8String:(doc.error[0] ? doc.error : "Network error")];
        hokka_net_free(&doc);
        [self loadErrorPageWithTitle:@"Could Not Load Page" message:errStr];
        return;
    }

    NSString *finalURL = doc.final_url
                             ? ([NSString stringWithUTF8String:doc.final_url])
                             : urlStr;
    if ([finalURL hasPrefix:@"/"]) finalURL = [@"file://" stringByAppendingString:finalURL];

    HokkaTab *tab = [self activeTab];
    if (tab && push) {
        while ((NSInteger)tab.history.count > tab.historyIndex + 1) {
            [tab.history removeLastObject];
        }
        [tab.history addObject:finalURL];
        tab.historyIndex = (NSInteger)tab.history.count - 1;
    }
    self.locationField.stringValue = finalURL;

    float vw = (float)fmax(320.0, self.canvasView.bounds.size.width);
    sl_u8 src = { doc.data, (int64_t)doc.len };
    hokka_load_html(src, vw);

    // Fetch and apply external <link rel="stylesheet"> resources via net_broker [M:M2].
    uint32_t cssCount = hokka_ext_css_count();
    const char *baseC = finalURL.UTF8String;
    for (uint32_t i = 0; i < cssCount; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        sl_u8 b_sl = { (uint8_t *)baseC, (int64_t)strlen(baseC) };
        sl_u8 r_sl = { (uint8_t *)href, hlen };
        int64_t rlen = 0;
        const uint8_t *resU = hokka_url_resolve(b_sl, r_sl, &rlen);
        if (!resU || rlen <= 0) continue;
        NSString *cssURL = [[NSString alloc] initWithBytes:resU length:(NSUInteger)rlen encoding:NSUTF8StringEncoding];
        HokkaFetchResult css = hokka_net_fetch(cssURL.UTF8String, HOKKA_NET_PUBLIC, NULL);
        if (css.ok && css.len > 0) {
            sl_u8 csl = { css.data, (int64_t)css.len };
            hokka_append_css(csl, vw);
        }
        hokka_net_free(&css);
    }

    hokka_net_free(&doc);

    // Run document <script> tags in isolated V8 realm when user enables JS toggle [M:M3].
    if (self.jsToggle && self.jsToggle.state == NSControlStateValueOn && hokka_script_count() > 0) {
        char jsErr[256] = {0};
        (void)hokka_v8_run_document_scripts(vw, 500, jsErr, sizeof(jsErr));
    }

    self.canvasView.scrollY = push ? 0.0f : (tab ? tab.scrollY : 0.0f);
    [self.canvasView renderNow];
    [self updateStatusWithMessage:nil];
}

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

- (void)openWelcomeAction:(id)sender {
    (void)sender;
    [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
}

- (void)newTabAction:(id)sender {
    (void)sender;
    HokkaTab *t = [[HokkaTab alloc] init];
    [self.tabs addObject:t];
    self.activeTabIndex = (NSInteger)self.tabs.count - 1;
    [self rebuildTabBar];
    [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
}

- (void)closeTabAction:(id)sender {
    (void)sender;
    if (self.tabs.count <= 1) {
        [self.window performClose:nil];
        return;
    }
    [self.tabs removeObjectAtIndex:(NSUInteger)self.activeTabIndex];
    if (self.activeTabIndex >= (NSInteger)self.tabs.count) {
        self.activeTabIndex = (NSInteger)self.tabs.count - 1;
    }
    [self rebuildTabBar];
    HokkaTab *tab = [self activeTab];
    if (tab && [tab currentURL].length > 0) {
        [self navigateTo:[tab currentURL] pushHistory:NO];
    }
}

- (void)tabSelected:(id)sender {
    (void)sender;
    NSInteger idx = self.tabBar.selectedSegment;
    if (idx < 0 || (NSUInteger)idx >= self.tabs.count || idx == self.activeTabIndex) return;
    HokkaTab *cur = [self activeTab];
    if (cur) cur.scrollY = self.canvasView.scrollY;
    self.activeTabIndex = idx;
    HokkaTab *next = [self activeTab];
    if (next && [next currentURL].length > 0) {
        [self navigateTo:[next currentURL] pushHistory:NO];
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

- (void)locationSubmitted:(id)sender {
    (void)sender;
    [self navigateTo:self.locationField.stringValue pushHistory:YES];
    [self.window makeFirstResponder:self.canvasView];
}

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
    [fileMenu addItemWithTitle:@"Open Local File..." action:@selector(openDocumentAction:) keyEquivalent:@"o"];
    [fileMenu addItemWithTitle:@"Reload" action:@selector(reloadAction:) keyEquivalent:@"r"];
    [fileMenu addItemWithTitle:@"Open Welcome Page" action:@selector(openWelcomeAction:) keyEquivalent:@"0"];
    [fileMenu addItem:[NSMenuItem separatorItem]];
    [fileMenu addItemWithTitle:@"Back" action:@selector(backAction:) keyEquivalent:@"["];
    [fileMenu addItemWithTitle:@"Forward" action:@selector(forwardAction:) keyEquivalent:@"]"];
    [fileMenu addItem:[NSMenuItem separatorItem]];
    [fileMenu addItemWithTitle:@"Close Tab" action:@selector(closeTabAction:) keyEquivalent:@"w"];
    fileItem.submenu = fileMenu;

    [NSApp setMainMenu:mainMenu];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    [self buildMenuBar];

    self.tabs = [NSMutableArray arrayWithObject:[[HokkaTab alloc] init]];
    self.activeTabIndex = 0;

    NSRect frame = NSMakeRect(100, 100, 1020, 760);
    self.window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                             NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    self.window.title = @"Hokka";
    self.window.delegate = self;
    self.window.minSize = NSMakeSize(520, 380);

    NSView *root = self.window.contentView;
    CGFloat W = root.bounds.size.width;
    CGFloat H = root.bounds.size.height;
    CGFloat barH = 40.0;
    CGFloat tabH = 28.0;
    CGFloat statusH = 26.0;

    // Top navigation bar
    NSView *bar = [[NSView alloc] initWithFrame:NSMakeRect(0, H - barH, W, barH)];
    bar.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;

    NSButton *backBtn = [NSButton buttonWithTitle:@"<" target:self action:@selector(backAction:)];
    backBtn.frame = NSMakeRect(8, 7, 30, 26);
    [bar addSubview:backBtn];

    NSButton *fwdBtn = [NSButton buttonWithTitle:@">" target:self action:@selector(forwardAction:)];
    fwdBtn.frame = NSMakeRect(40, 7, 30, 26);
    [bar addSubview:fwdBtn];

    NSButton *reloadBtn = [NSButton buttonWithTitle:@"Reload" target:self action:@selector(reloadAction:)];
    reloadBtn.frame = NSMakeRect(74, 7, 64, 26);
    [bar addSubview:reloadBtn];

    NSButton *openBtn = [NSButton buttonWithTitle:@"Open..." target:self action:@selector(openDocumentAction:)];
    openBtn.frame = NSMakeRect(142, 7, 66, 26);
    [bar addSubview:openBtn];

    NSButton *newTabBtn = [NSButton buttonWithTitle:@"+" target:self action:@selector(newTabAction:)];
    newTabBtn.frame = NSMakeRect(212, 7, 30, 26);
    [bar addSubview:newTabBtn];

    self.jsToggle = [NSButton checkboxWithTitle:@"JS" target:nil action:nil];
    self.jsToggle.frame = NSMakeRect(246, 9, 44, 22);
    self.jsToggle.state = NSControlStateValueOff;
    [bar addSubview:self.jsToggle];

    self.locationField = [[NSTextField alloc] initWithFrame:NSMakeRect(294, 8, W - 304, 24)];
    self.locationField.autoresizingMask = NSViewWidthSizable;
    self.locationField.placeholderString = @"Enter URL (https://...) or local file path...";
    self.locationField.target = self;
    self.locationField.action = @selector(locationSubmitted:);
    [bar addSubview:self.locationField];
    [root addSubview:bar];

    // Native tab strip
    self.tabBar = [[NSSegmentedControl alloc] initWithFrame:NSMakeRect(8, H - barH - tabH + 2, W - 16, 24)];
    self.tabBar.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    self.tabBar.trackingMode = NSSegmentSwitchTrackingSelectOne;
    self.tabBar.target = self;
    self.tabBar.action = @selector(tabSelected:);
    [root addSubview:self.tabBar];

    // Document canvas (webgpu.h / CAMetalLayer)
    self.canvasView = [[HokkaCanvasView alloc] initWithFrame:NSMakeRect(0, statusH, W, H - barH - tabH - statusH)];
    self.canvasView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    __weak HokkaAppDelegate *weakSelf = self;
    self.canvasView.onStatusChange = ^{
        [weakSelf updateStatusWithMessage:nil];
    };
    self.canvasView.onLinkClick = ^(NSString *href) {
        HokkaAppDelegate *s = weakSelf;
        if (!s) return;
        NSString *base = [[s activeTab] currentURL];
        const char *bc = base.UTF8String;
        const char *hc = href.UTF8String;
        sl_u8 b_sl = { (uint8_t *)bc, (int64_t)strlen(bc) };
        sl_u8 r_sl = { (uint8_t *)hc, (int64_t)strlen(hc) };
        int64_t rlen = 0;
        const uint8_t *resolved = hokka_url_resolve(b_sl, r_sl, &rlen);
        if (resolved && rlen > 0) {
            NSString *next = [[NSString alloc] initWithBytes:resolved length:(NSUInteger)rlen encoding:NSUTF8StringEncoding];
            [s navigateTo:next pushHistory:YES];
        }
    };
    [root addSubview:self.canvasView];

    // Bottom status bar
    self.statusLabel = [NSTextField labelWithString:@"Loading..."];
    self.statusLabel.frame = NSMakeRect(12, 4, W - 24, 18);
    self.statusLabel.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
    self.statusLabel.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
    self.statusLabel.textColor = [NSColor secondaryLabelColor];
    [root addSubview:self.statusLabel];

    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];

    [self navigateTo:[self bundledWelcomeURL] pushHistory:YES];
    [self.window makeFirstResponder:self.canvasView];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

@end

// Headless smoke check built into the actual Hokka.app executable for CI validation.
static int run_smoke_check(const char *html_path) {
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

    // Also verify integrated real V8 DOM mutation inside the assembled Hokka.app binary [M:M3].
    const char *jsDoc = "<!doctype html><html><body><p id='t'>Before</p>"
                        "<script>document.getElementById('t').textContent='V8InHokkaApp';</script></body></html>";
    sl_u8 jsrc = { (uint8_t *)jsDoc, (int64_t)strlen(jsDoc) };
    hokka_load_html(jsrc, 800.0f);
    char jerr[256] = {0};
    int jrc = hokka_v8_run_document_scripts(800.0f, 500, jerr, sizeof(jerr));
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
    return 0;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    if (argc >= 3 && strcmp(argv[1], "--smoke-check") == 0) {
        int rc = run_smoke_check(argv[2]);
        goose_exit();
        return rc;
    }

    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        HokkaAppDelegate *delegate = [[HokkaAppDelegate alloc] init];
        app.delegate = delegate;
        [app run];
    }

    goose_exit();
    return 0;
}
