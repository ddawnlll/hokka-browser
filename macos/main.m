// ============================================================================
// macos/main.m — Thin native macOS AppKit shell for Hokka v0.1.0
// ============================================================================
//
// WHY
//   Provides a minimal, human-usable native macOS window that opens and
//   renders local HTML documents using Hokka's own Goose engine and webgpu.h
//   draw-on-demand renderer — with no WebKit or Chromium [M:Y1] [M:Y2].
//
// WHAT
//   - Native NSWindow with location/path bar, Open File (Cmd+O), Reload (Cmd+R),
//     Demo button, and status bar (title, DOM/Scene counts, GPU frame count)
//   - CAMetalLayer-backed HokkaCanvasView with mouse/trackpad & keyboard scroll
//   - Honest error states for missing files or unsupported remote URLs
//   - Headless `--smoke-check <file.html>` mode for CI bundle verification
//
// WHERE
//   AppKit events (this file) ──calls──▶ hokka_* (Goose core)
//                             ──calls──▶ HokkaRenderer (webgpu.h / Metal)
//
// INVARIANTS
//   - Never silently falls back to WKWebView [M:Y2].
//   - Draw-on-demand: renders only on load, resize, scroll, or explicit reload.
//   - All Goose exports run on the main thread that called goose_init [M:EXPORT_CONTRACT].
//
// MONOGRAPH   [M:Y1] [M:Y2] [M:Y8] [M:I9] [M:M1c] [M:0.5.2§10b]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "wgpu_renderer.h"

@interface HokkaCanvasView : NSView
@property (nonatomic, assign) HokkaRenderer *renderer;
@property (nonatomic, assign) float scrollY;
@property (nonatomic, copy) void (^onStatusChange)(void);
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
@property (nonatomic, strong) HokkaCanvasView *canvasView;
@property (nonatomic, copy) NSString *currentPath;
@end

@implementation HokkaAppDelegate

- (NSString *)bundledWelcomePath {
    NSString *res = [[NSBundle mainBundle] pathForResource:@"welcome" ofType:@"html"];
    if (res && [[NSFileManager defaultManager] fileExistsAtPath:res]) return res;
    return @"fixtures/welcome.html";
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
    self.window.title = [NSString stringWithFormat:@"%@ — Hokka", title];
    self.statusLabel.stringValue = [NSString stringWithFormat:
        @"Hokka Engine (Goose v2026.5 + webgpu.h)  |  DOM: %u  |  Styles: %u  |  Scene: %u  |  GPU Frames: %llu (idle=0)",
        hokka_dom_node_count(),
        hokka_style_count(),
        hokka_scene_count(),
        (unsigned long long)hokka_renderer_frame_count(self.canvasView.renderer)];
}

- (void)loadErrorPageWithTitle:(NSString *)title message:(NSString *)message {
    NSString *html = [NSString stringWithFormat:
        @"<!doctype html><html lang='en'><head><title>%@</title>"
         "<style>body{background:#faf9f5;color:#1a1a23;margin:36px;max-width:700px;}"
         ".err{background:#fff;border:1px solid #dc2626;border-radius:8px;padding:20px;}"
         "h1{color:#991b1b;font-size:24px;margin-top:0;}</style></head>"
         "<body><div class='err'><h1>%@</h1><p>%@</p>"
         "<p>Hokka v0.1.0 is a local-document Developer Preview. Use Cmd+O to open a local HTML file, or click Demo.</p>"
         "</div></body></html>", title, title, message];
    NSData *data = [html dataUsingEncoding:NSUTF8StringEncoding];
    sl_u8 src = { (uint8_t *)data.bytes, (int64_t)data.length };
    hokka_load_html(src, (float)fmax(320.0, self.canvasView.bounds.size.width));
    self.canvasView.scrollY = 0.0f;
    [self.canvasView renderNow];
    [self updateStatusWithMessage:[NSString stringWithFormat:@"Error: %@", title]];
}

- (void)loadLocalPath:(NSString *)rawInput {
    NSString *trimmed = [rawInput stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (trimmed.length == 0) return;

    // Reject remote URLs honestly — never silently route to WebKit [M:Y2].
    if ([trimmed hasPrefix:@"http://"] || [trimmed hasPrefix:@"https://"]) {
        [self loadErrorPageWithTitle:@"Remote Networking Disabled in v0.1.0"
                             message:@"Public internet fetch is intentionally disabled until the M2/M3 security gates pass. Hokka will not silently fall back to WebKit."];
        return;
    }

    NSString *path = trimmed;
    if ([path hasPrefix:@"file://"]) {
        NSURL *u = [NSURL URLWithString:path];
        if (u && u.path) path = u.path;
    }
    path = [path stringByExpandingTildeInPath];

    NSError *err = nil;
    NSData *data = [NSData dataWithContentsOfFile:path options:0 error:&err];
    if (!data) {
        [self loadErrorPageWithTitle:@"Could Not Open Document"
                             message:(err ? err.localizedDescription : @"File not found or unreadable.")];
        return;
    }

    self.currentPath = path;
    self.locationField.stringValue = path;
    sl_u8 src = { (uint8_t *)data.bytes, (int64_t)data.length };
    hokka_load_html(src, (float)fmax(320.0, self.canvasView.bounds.size.width));
    self.canvasView.scrollY = 0.0f;
    [self.canvasView renderNow];
    [self updateStatusWithMessage:nil];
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
        [self loadLocalPath:panel.URL.path];
    }
}

- (void)reloadAction:(id)sender {
    (void)sender;
    if (self.currentPath.length > 0) {
        [self loadLocalPath:self.currentPath];
    }
}

- (void)openWelcomeAction:(id)sender {
    (void)sender;
    [self loadLocalPath:[self bundledWelcomePath]];
}

- (void)locationSubmitted:(id)sender {
    (void)sender;
    [self loadLocalPath:self.locationField.stringValue];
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
    [fileMenu addItemWithTitle:@"Open Local File..." action:@selector(openDocumentAction:) keyEquivalent:@"o"];
    [fileMenu addItemWithTitle:@"Reload" action:@selector(reloadAction:) keyEquivalent:@"r"];
    [fileMenu addItemWithTitle:@"Open Welcome Page" action:@selector(openWelcomeAction:) keyEquivalent:@"0"];
    [fileMenu addItem:[NSMenuItem separatorItem]];
    [fileMenu addItemWithTitle:@"Close Window" action:@selector(performClose:) keyEquivalent:@"w"];
    fileItem.submenu = fileMenu;

    [NSApp setMainMenu:mainMenu];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    [self buildMenuBar];

    NSRect frame = NSMakeRect(120, 120, 960, 740);
    self.window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                             NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
                    backing:NSBackingStoreBuffered
                      defer:NO];
    self.window.title = @"Hokka v0.1.0";
    self.window.delegate = self;
    self.window.minSize = NSMakeSize(480, 360);

    NSView *root = self.window.contentView;
    CGFloat W = root.bounds.size.width;
    CGFloat H = root.bounds.size.height;
    CGFloat barH = 40.0;
    CGFloat statusH = 26.0;

    // Top toolbar
    NSView *bar = [[NSView alloc] initWithFrame:NSMakeRect(0, H - barH, W, barH)];
    bar.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;

    NSButton *openBtn = [NSButton buttonWithTitle:@"Open..." target:self action:@selector(openDocumentAction:)];
    openBtn.frame = NSMakeRect(10, 7, 72, 26);
    [bar addSubview:openBtn];

    NSButton *reloadBtn = [NSButton buttonWithTitle:@"Reload" target:self action:@selector(reloadAction:)];
    reloadBtn.frame = NSMakeRect(86, 7, 68, 26);
    [bar addSubview:reloadBtn];

    NSButton *demoBtn = [NSButton buttonWithTitle:@"Demo" target:self action:@selector(openWelcomeAction:)];
    demoBtn.frame = NSMakeRect(158, 7, 60, 26);
    [bar addSubview:demoBtn];

    self.locationField = [[NSTextField alloc] initWithFrame:NSMakeRect(226, 8, W - 238, 24)];
    self.locationField.autoresizingMask = NSViewWidthSizable;
    self.locationField.placeholderString = @"Local HTML file path (press Enter)...";
    self.locationField.target = self;
    self.locationField.action = @selector(locationSubmitted:);
    [bar addSubview:self.locationField];
    [root addSubview:bar];

    // Document canvas (webgpu.h / CAMetalLayer)
    self.canvasView = [[HokkaCanvasView alloc] initWithFrame:NSMakeRect(0, statusH, W, H - barH - statusH)];
    self.canvasView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    __weak HokkaAppDelegate *weakSelf = self;
    self.canvasView.onStatusChange = ^{
        [weakSelf updateStatusWithMessage:nil];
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

    [self loadLocalPath:[self bundledWelcomePath]];
    [self.window makeFirstResponder:self.canvasView];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}

@end

// Headless smoke check built into the actual Hokka.app executable for CI validation.
static int run_smoke_check(const char *html_path) {
    FILE *f = fopen(html_path, "rb");
    if (!f) { fprintf(stderr, "smoke-check: cannot open %s\n", html_path); return 1; }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return 1; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);

    sl_u8 src = { buf, (int64_t)n };
    uint32_t scene_n = hokka_load_html(src, 900.0f);
    uint32_t sem_n = hokka_semantic_count();
    uint32_t nodes = hokka_dom_node_count();
    int64_t tlen = 0;
    const uint8_t *title = hokka_doc_title(&tlen);
    free(buf);

    if (nodes == 0 || scene_n == 0 || sem_n == 0 || tlen == 0) {
        fprintf(stderr, "smoke-check failed: nodes=%u scene=%u sem=%u tlen=%lld\n",
                nodes, scene_n, sem_n, (long long)tlen);
        return 1;
    }
    printf("Hokka.app smoke-check PASS: title=\"%.*s\" nodes=%u scene=%u semantic=%u content_h=%.1f\n",
           (int)tlen, (const char *)title, nodes, scene_n, sem_n, (double)hokka_content_height());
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
