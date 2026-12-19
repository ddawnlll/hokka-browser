// ============================================================================
// src/operating_systems/cocoa/HokkaSidebar.m — Floating inset glass sidebar implementation
// ============================================================================
//
// WHY
//   Provides the native floating glass sidebar (244 pt wide, 8 pt inset,
//   radius 14) with real core lifecycle grouping, drag-to-sleep/wake haptics,
//   and the bottom memory gauge card [M:M4] [M:HOKKA_LEDGER].
//
// WHAT
//   - HokkaSidebarRow: 34 pt row, 3x16 pt state mark (solid fresh blue for
//     active, solid ink for KeepAlive, 35% ink for Frozen, dashed outline +
//     italic + "on disk" for OnDisk/Discarded), monospace MB readout, hover wash,
//     drag across Awake/Asleep boundary.
//   - HokkaMemoryCard: bottom card with 5 pt eased progress bar and tooltip.
//   - HokkaSidebarView: glass container, top highlight line, traffic-light
//     headroom, AWAKE / ASLEEP sections, + New Tab button, memory card.
//
// WHERE
//   macos/main.m ──calls──▶ macos/HokkaSidebar.m (this file)
//
// INVARIANTS
//   - Uses NSGlassEffectView on macOS 26 and NSVisualEffectView .sidebar on 13–15.
//   - All rows and controls have VoiceOver labels and keyboard accessibility.
//
// MONOGRAPH   [M:M4] [M:HOKKA_LEDGER] [M:I1] [M:I9]
// ============================================================================

#import "HokkaSidebar.h"

static NSPasteboardType const kHokkaTabDragType = @"dev.hokka.browser.tab-index";

// Draws a 3x16 pt state mark: solid rounded bar or dashed 1 pt outline (on disk).
@interface HokkaStateMarkView : NSView
@property (nonatomic, assign) BOOL dashed;
@property (nonatomic, strong) NSColor *markColor;
@end

@implementation HokkaStateMarkView
- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSRect b = self.bounds;
    if (self.dashed) {
        NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(b, 0.5, 0.5) xRadius:1.5 yRadius:1.5];
        CGFloat pat[2] = { 2.0, 2.0 };
        [p setLineDash:pat count:2 phase:0.0];
        p.lineWidth = 1.0;
        [self.markColor setStroke];
        [p stroke];
    } else {
        NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:b xRadius:1.5 yRadius:1.5];
        [self.markColor setFill];
        [p fill];
    }
}
@end

// One 34 pt sidebar tab row with state mark, truncating title, monospace MB, hover wash, and drag.
@interface HokkaSidebarRow : NSView <NSDraggingSource>
@property (nonatomic, assign) NSInteger tabIndex;
@property (nonatomic, assign) BOOL isActive;
@property (nonatomic, assign) uint8_t coreState;
@property (nonatomic, assign) BOOL hovered;
@property (nonatomic, assign) NSPoint mouseDownPoint;
@property (nonatomic, strong) HokkaStateMarkView *mark;
@property (nonatomic, strong) NSTextField *titleLabel;
@property (nonatomic, strong) NSTextField *mbLabel;
@property (nonatomic, copy) void (^onClick)(void);
@property (nonatomic, copy) void (^onRightClick)(NSEvent *event);
@end

@implementation HokkaSidebarRow

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layer.cornerRadius = 8.0;

        _mark = [[HokkaStateMarkView alloc] initWithFrame:NSMakeRect(10, (frame.size.height - 16) / 2.0, 3, 16)];
        _mark.autoresizingMask = NSViewMinYMargin | NSViewMaxYMargin;
        [self addSubview:_mark];

        _mbLabel = [NSTextField labelWithString:@""];
        _mbLabel.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
        _mbLabel.alignment = NSTextAlignmentRight;
        _mbLabel.frame = NSMakeRect(frame.size.width - 62, (frame.size.height - 14) / 2.0, 52, 14);
        _mbLabel.autoresizingMask = NSViewMinXMargin | NSViewMinYMargin | NSViewMaxYMargin;
        [self addSubview:_mbLabel];

        _titleLabel = [NSTextField labelWithString:@""];
        _titleLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        _titleLabel.frame = NSMakeRect(23, (frame.size.height - 17) / 2.0, frame.size.width - 88, 17);
        _titleLabel.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin | NSViewMaxYMargin;
        [self addSubview:_titleLabel];

        [self addTrackingArea:[[NSTrackingArea alloc]
            initWithRect:NSZeroRect
                 options:(NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                   owner:self
                userInfo:nil]];
    }
    return self;
}

- (void)configureWithTitle:(NSString *)title
                   mbText:(NSString *)mbText
                 isActive:(BOOL)active
                coreState:(uint8_t)state {
    self.isActive = active;
    self.coreState = state;
    self.titleLabel.stringValue = title.length > 0 ? title : @"New Tab";
    self.mbLabel.stringValue = mbText ?: @"";
    [self refreshStyle];

    // VoiceOver accessibility metadata.
    self.accessibilityElement = YES;
    self.accessibilityRole = NSAccessibilityButtonRole;
    NSString *stDesc = active ? @"Active, awake"
                     : (state == HOKKA_TAB_KEEPALIVE) ? @"Awake"
                     : (state == HOKKA_TAB_ONDISK || state == HOKKA_TAB_DISCARDED) ? @"On disk"
                     : @"Asleep";
    self.accessibilityLabel = [NSString stringWithFormat:@"%@, %@, %@", self.titleLabel.stringValue, stDesc, mbText ?: @""];
}

- (void)refreshStyle {
    BOOL onDisk = (self.coreState == HOKKA_TAB_ONDISK || self.coreState == HOKKA_TAB_DISCARDED);
    BOOL asleep = (!self.isActive && self.coreState != HOKKA_TAB_ACTIVE && self.coreState != HOKKA_TAB_KEEPALIVE);

    self.mark.dashed = onDisk;
    if (self.isActive) {
        self.mark.markColor = HKFreshBlue();
        self.mark.alphaValue = 1.0;
    } else if (!asleep) {
        self.mark.markColor = HKInk();
        self.mark.alphaValue = 1.0;
    } else if (onDisk) {
        self.mark.markColor = HKSecondary();
        self.mark.alphaValue = 0.65;
    } else {
        self.mark.markColor = HKInk();
        self.mark.alphaValue = 0.35;
    }
    [self.mark setNeedsDisplay:YES];

    NSFont *baseFont = [NSFont systemFontOfSize:13.0
                                         weight:(self.isActive ? NSFontWeightSemibold : NSFontWeightRegular)];
    if (onDisk) {
        baseFont = [[NSFontManager sharedFontManager] convertFont:baseFont toHaveTrait:NSItalicFontMask];
    }
    self.titleLabel.font = baseFont;
    self.titleLabel.textColor = asleep ? HKSecondary() : HKInk();
    self.mbLabel.textColor = HKSecondary();

    NSColor *bg = self.isActive ? HKRowWash()
                : (self.hovered ? HKHoverWash() : [NSColor clearColor]);
    self.layer.backgroundColor = HKCG(self, bg);
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self refreshStyle];
}

- (void)mouseEntered:(NSEvent *)e { (void)e; self.hovered = YES; [self refreshStyle]; }
- (void)mouseExited:(NSEvent *)e  { (void)e; self.hovered = NO;  [self refreshStyle]; }

- (void)mouseDown:(NSEvent *)event {
    self.mouseDownPoint = [self convertPoint:event.locationInWindow fromView:nil];
}

- (void)mouseDragged:(NSEvent *)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    if (hypot(p.x - self.mouseDownPoint.x, p.y - self.mouseDownPoint.y) < 5.0) return;

    NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
    [item setString:[NSString stringWithFormat:@"%ld", (long)self.tabIndex] forType:kHokkaTabDragType];
    NSDraggingItem *di = [[NSDraggingItem alloc] initWithPasteboardWriter:item];
    di.draggingFrame = self.bounds;
    [self beginDraggingSessionWithItems:@[di] event:event source:self];
}

- (void)mouseUp:(NSEvent *)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    if (NSPointInRect(p, self.bounds) && self.onClick) self.onClick();
}

- (void)rightMouseDown:(NSEvent *)event {
    if (self.onRightClick) self.onRightClick(event);
}

- (BOOL)accessibilityPerformPress {
    if (self.onClick) { self.onClick(); return YES; }
    return NO;
}

- (NSDragOperation)draggingSession:(NSDraggingSession *)session
sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    (void)session;
    return (context == NSDraggingContextWithinApplication) ? NSDragOperationMove : NSDragOperationNone;
}

@end

// Bottom memory card: "Memory · X / 1024 MB", 5 pt bar, radius 10, 1 pt hairline.
@interface HokkaMemoryCard : NSView
@property (nonatomic, strong) NSTextField *label;
@property (nonatomic, strong) NSView *track;
@property (nonatomic, strong) NSView *fill;
@property (nonatomic, assign) BOOL overSeventy;
@property (nonatomic, assign) BOOL hovered;
@property (nonatomic, copy) void (^onClick)(void);
@end

@implementation HokkaMemoryCard

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layer.cornerRadius = 10.0;
        self.layer.borderWidth = 1.0;

        _label = [NSTextField labelWithString:@"Memory · 0 / 1024 MB"];
        _label.font = [NSFont systemFontOfSize:12.0 weight:NSFontWeightSemibold];
        _label.frame = NSMakeRect(12, frame.size.height - 26, frame.size.width - 24, 15);
        _label.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
        [self addSubview:_label];

        _track = [[NSView alloc] initWithFrame:NSMakeRect(12, 12, frame.size.width - 24, 5)];
        _track.wantsLayer = YES;
        _track.layer.cornerRadius = 2.5;
        _track.autoresizingMask = NSViewWidthSizable;
        [self addSubview:_track];

        _fill = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 4, 5)];
        _fill.wantsLayer = YES;
        _fill.layer.cornerRadius = 2.5;
        [_track addSubview:_fill];

        [self addTrackingArea:[[NSTrackingArea alloc]
            initWithRect:NSZeroRect
                 options:(NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                   owner:self
                userInfo:nil]];
        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityButtonRole;
        self.accessibilityHelp = @"Opens the Hokka memory breakdown panel";
        [self refreshStyle];
    }
    return self;
}

- (void)refreshStyle {
    self.layer.backgroundColor = HKCG(self, self.hovered ? HKHoverWash() : HKCardBG());
    self.layer.borderColor = HKCG(self, HKHairline());
    self.track.layer.backgroundColor = HKCG(self, HKTrack());
    self.fill.layer.backgroundColor = HKCG(self, self.overSeventy ? HKFreshBlue() : HKInk());
    self.label.textColor = HKInk();
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self refreshStyle];
}

- (void)setUsedBytes:(uint64_t)used budgetBytes:(uint64_t)budget overSeventy:(BOOL)over {
    self.overSeventy = over;
    uint64_t rss = 0, foot = 0;
    HKProcessMemoryBytes(&rss, &foot);
    double appMB = (double)(foot > 0 ? foot : rss) / (1024.0 * 1024.0);
    double ledgerMB = (double)used / (1024.0 * 1024.0);
    double budgetMB = (double)budget / (1024.0 * 1024.0);
    NSString *ledStr = ledgerMB >= 10.0 ? [NSString stringWithFormat:@"%.0f", ledgerMB]
                                        : [NSString stringWithFormat:@"%.1f", ledgerMB];
    self.label.stringValue = [NSString stringWithFormat:@"App %.0f MB · Ledger %@ MB", appMB, ledStr];
    self.accessibilityLabel = [NSString stringWithFormat:
        @"App physical footprint %.0f MB, engine ledger %@ MB of %.0f MB budget", appMB, ledStr, budgetMB];

    uint64_t barBytes = foot > 0 ? foot : used;
    CGFloat frac = budget > 0 ? fmin(1.0, (double)barBytes / (double)budget) : 0.0;
    CGFloat w = fmax(4.0, self.track.bounds.size.width * frac);
    BOOL reduceMotion = [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
    [NSAnimationContext runAnimationGroup:^(NSAnimationContext *ctx) {
        ctx.duration = reduceMotion ? 0.0 : 0.45;
        ctx.timingFunction = [CAMediaTimingFunction functionWithControlPoints:0.22 :1.0 :0.36 :1.0];
        self.fill.animator.frame = NSMakeRect(0, 0, w, 5);
    }];
    [self refreshStyle];
}

- (void)mouseEntered:(NSEvent *)e { (void)e; self.hovered = YES; [self refreshStyle]; }
- (void)mouseExited:(NSEvent *)e  { (void)e; self.hovered = NO;  [self refreshStyle]; }
- (void)mouseUp:(NSEvent *)e      { (void)e; if (self.onClick) self.onClick(); }
- (BOOL)accessibilityPerformPress { if (self.onClick) { self.onClick(); return YES; } return NO; }

@end

@interface HokkaSidebarView ()
@property (nonatomic, copy) NSString *lastTabSignature;
@property (nonatomic, strong) NSView *glassContainer;
@property (nonatomic, strong) NSView *content;
@property (nonatomic, strong) NSView *topHighlight;
@property (nonatomic, strong) NSView *listContainer;
@property (nonatomic, strong) HokkaMemoryCard *memoryCard;
@property (nonatomic, assign) CGFloat awakeSectionBottomY;
@end

@implementation HokkaSidebarView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layer.shadowColor = [NSColor blackColor].CGColor;
        self.layer.shadowOpacity = 0.12f;
        self.layer.shadowRadius = 12.0;
        self.layer.shadowOffset = NSMakeSize(0, -4);

        NSView *inner = nil;
        _glassContainer = HKMakeGlassView(self.bounds, 14.0,
                                          NSVisualEffectMaterialSidebar,
                                          NSVisualEffectBlendingModeBehindWindow,
                                          &inner);
        _glassContainer.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        _glassContainer.wantsLayer = YES;
        _glassContainer.layer.cornerRadius = 14.0;
        _glassContainer.layer.borderWidth = 1.0;
        [self addSubview:_glassContainer];
        _content = inner;

        _topHighlight = [[NSView alloc] initWithFrame:NSMakeRect(12, frame.size.height - 1, frame.size.width - 24, 1)];
        _topHighlight.wantsLayer = YES;
        _topHighlight.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
        [_content addSubview:_topHighlight];

        _memoryCard = [[HokkaMemoryCard alloc] initWithFrame:NSMakeRect(8, 8, frame.size.width - 16, 48)];
        _memoryCard.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
        __weak HokkaSidebarView *weakSelf = self;
        _memoryCard.onClick = ^{
            if (weakSelf.onToggleMemory) weakSelf.onToggleMemory();
        };
        [_content addSubview:_memoryCard];

        // Leave 42 pt at the top for traffic lights inside the floating sidebar.
        _listContainer = [[NSView alloc] initWithFrame:NSMakeRect(8, 64, frame.size.width - 16, frame.size.height - 64 - 42)];
        _listContainer.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [_content addSubview:_listContainer];

        [self registerForDraggedTypes:@[kHokkaTabDragType]];
        [self refreshChrome];
    }
    return self;
}

- (void)refreshChrome {
    self.glassContainer.layer.borderColor = HKCG(self, HKGlassEdge());
    self.topHighlight.layer.backgroundColor = HKCG(self, HKHighlight());
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self refreshChrome];
}

// Builds a tracked 11 pt uppercase section header ("AWAKE" / "ASLEEP").
- (NSTextField *)makeHeader:(NSString *)title width:(CGFloat)w {
    NSTextField *h = [NSTextField labelWithString:@""];
    NSDictionary *attrs = @{
        NSFontAttributeName: [NSFont systemFontOfSize:11.0 weight:NSFontWeightSemibold],
        NSForegroundColorAttributeName: HKSecondary(),
        NSKernAttributeName: @(0.66),
    };
    h.attributedStringValue = [[NSAttributedString alloc] initWithString:title attributes:attrs];
    h.frame = NSMakeRect(10, 0, w - 20, 14);
    h.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    return h;
}

- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes
       overSeventy:(BOOL)overSeventy
           tooltip:(NSString *)tooltip {
    [self.memoryCard setUsedBytes:usedBytes budgetBytes:budgetBytes overSeventy:overSeventy];
    self.memoryCard.toolTip = tooltip;

    // Skip full sidebar subview reconstruction when tab list metadata is unchanged (#30).
    NSMutableString *sig = [NSMutableString stringWithFormat:@"%ld|%.0f|", (long)activeIndex, self.listContainer.bounds.size.width];
    for (NSUInteger i = 0; i < tabs.count; i++) {
        HokkaTab *t = tabs[i];
        [sig appendFormat:@"%u:%u:%@;", t.tabId, [t coreState], t.title ?: @""];
    }
    if ([sig isEqualToString:self.lastTabSignature]) return;
    self.lastTabSignature = sig;

    for (NSView *v in [self.listContainer.subviews copy]) [v removeFromSuperview];

    CGFloat W = self.listContainer.bounds.size.width;
    CGFloat y = self.listContainer.bounds.size.height;
    CGFloat rowH = 34.0;
    __weak HokkaSidebarView *weakSelf = self;

    // Partition indices by real core lifecycle state: Active/KeepAlive -> AWAKE, rest -> ASLEEP.
    NSMutableArray<NSNumber *> *awakeIdx = [NSMutableArray array];
    NSMutableArray<NSNumber *> *asleepIdx = [NSMutableArray array];
    if (activeIndex >= 0 && (NSUInteger)activeIndex < tabs.count) {
        [awakeIdx addObject:@(activeIndex)];
    }
    for (NSUInteger i = 0; i < tabs.count; i++) {
        if ((NSInteger)i == activeIndex) continue;
        uint8_t st = [tabs[i] coreState];
        if (st == HOKKA_TAB_ACTIVE || st == HOKKA_TAB_KEEPALIVE) {
            [awakeIdx addObject:@(i)];
        } else {
            [asleepIdx addObject:@(i)];
        }
    }

    // 1. AWAKE section.
    NSTextField *awakeHead = [self makeHeader:@"AWAKE" width:W];
    y -= 20.0;
    awakeHead.frame = NSMakeRect(10, y + 2, W - 20, 14);
    [self.listContainer addSubview:awakeHead];

    for (NSNumber *num in awakeIdx) {
        NSInteger idx = num.integerValue;
        HokkaTab *t = tabs[(NSUInteger)idx];
        uint8_t st = [t coreState];
        y -= rowH + 2.0;
        HokkaSidebarRow *row = [[HokkaSidebarRow alloc] initWithFrame:NSMakeRect(0, y, W, rowH)];
        row.tabIndex = idx;
        row.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
        [row configureWithTitle:t.title
                         mbText:HKFormatBytes(t.accountedBytes)
                       isActive:(idx == activeIndex)
                      coreState:st];
        row.toolTip = [t currentURL];
        row.onClick = ^{ if (weakSelf.onSelectTab) weakSelf.onSelectTab(idx); };
        row.onRightClick = ^(NSEvent *ev) { if (weakSelf.onContextMenuTab) weakSelf.onContextMenuTab(idx, ev); };
        [self.listContainer addSubview:row];
    }

    self.awakeSectionBottomY = y;

    // 2. ASLEEP section (shown when any tab is Frozen / OnDisk / Discarded).
    if (asleepIdx.count > 0) {
        y -= 14.0;
        NSTextField *asleepHead = [self makeHeader:@"ASLEEP" width:W];
        y -= 18.0;
        asleepHead.frame = NSMakeRect(10, y + 2, W - 20, 14);
        [self.listContainer addSubview:asleepHead];

        for (NSNumber *num in asleepIdx) {
            NSInteger idx = num.integerValue;
            HokkaTab *t = tabs[(NSUInteger)idx];
            uint8_t st = [t coreState];
            BOOL onDisk = (st == HOKKA_TAB_ONDISK || st == HOKKA_TAB_DISCARDED);
            y -= rowH + 2.0;
            HokkaSidebarRow *row = [[HokkaSidebarRow alloc] initWithFrame:NSMakeRect(0, y, W, rowH)];
            row.tabIndex = idx;
            row.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
            [row configureWithTitle:t.title
                             mbText:(onDisk ? @"on disk" : HKFormatBytes(t.accountedBytes))
                           isActive:NO
                          coreState:st];
            row.toolTip = [t currentURL];
            row.onClick = ^{ if (weakSelf.onSelectTab) weakSelf.onSelectTab(idx); };
            row.onRightClick = ^(NSEvent *ev) { if (weakSelf.onContextMenuTab) weakSelf.onContextMenuTab(idx, ev); };
            [self.listContainer addSubview:row];
        }
    }

    // 3. + New Tab button row.
    y -= 42.0;
    NSButton *plusBtn = [NSButton buttonWithTitle:@"  +   New Tab" target:self action:@selector(newTabClicked:)];
    plusBtn.bordered = NO;
    plusBtn.alignment = NSTextAlignmentLeft;
    plusBtn.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
    plusBtn.contentTintColor = HKSecondary();
    plusBtn.frame = NSMakeRect(2, y, W - 4, 34);
    plusBtn.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    plusBtn.accessibilityLabel = @"New Tab";
    [self.listContainer addSubview:plusBtn];
}

- (void)newTabClicked:(id)sender {
    (void)sender;
    if (self.onNewTab) self.onNewTab();
}

// Drag-and-drop across the Awake/Asleep boundary triggers real core transition + .alignment haptic.
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    (void)sender;
    return NSDragOperationMove;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSString *s = [[sender draggingPasteboard] stringForType:kHokkaTabDragType];
    if (s.length == 0) return NO;
    NSInteger idx = s.integerValue;
    NSPoint loc = [self.listContainer convertPoint:[sender draggingLocation] fromView:nil];
    BOOL droppedInAwake = (loc.y >= self.awakeSectionBottomY - 8.0);
    if (self.onDragStateChange) {
        self.onDragStateChange(idx, droppedInAwake);
        return YES;
    }
    return NO;
}

@end
