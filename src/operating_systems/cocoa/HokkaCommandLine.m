// ============================================================================
// src/operating_systems/cocoa/HokkaCommandLine.m — Floating ⌘L command bar & palette implementation
// ============================================================================
//
// WHY
//   Implements the SPEC.md floating command line (560x42 pt, radius 12) and
//   palette (560 pt wide, radius 14): sleeping tab matches first, address,
//   search, and COMMANDS (Sleep background tabs, Open tab to agent, JS toggle).
//
// WHAT
//   - Idle display: lock/doc icon, host (semibold), path (secondary), ⌘L cap.
//   - Active display: borderless NSTextField + live filtered palette above bar.
//   - Keyboard handling: Up/Down moves selection, Enter executes, Escape closes.
//
// WHERE
//   macos/main.m ──calls──▶ macos/HokkaCommandLine.m (this file)
//
// INVARIANTS
//   - Uses NSGlassEffectView on macOS 26 and NSVisualEffectView .popover on 13–15.
//   - Never navigates without user confirmation (↩ or click).
//
// MONOGRAPH   [M:M2] [M:M4] [M:I1]
// ============================================================================

#import "HokkaCommandLine.h"

typedef NS_ENUM(NSInteger, HKPaletteItemKind) {
    HKPaletteHeader = 0,
    HKPaletteTab,
    HKPaletteAddress,
    HKPaletteSearch,
    HKPaletteSleepAll,
    HKPaletteAgentRead,
    HKPaletteToggleJS,
};

@interface HKPaletteEntry : NSObject
@property (nonatomic, assign) HKPaletteItemKind kind;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, copy) NSString *subtitle;
@property (nonatomic, copy) NSString *symbolName;
@property (nonatomic, copy) NSString *kbd;
@property (nonatomic, copy) NSString *payload;
@property (nonatomic, assign) NSInteger tabIndex;
@end

@implementation HKPaletteEntry
@end

// Clickable idle overlay over the command bar so clicking anywhere focuses ⌘L.
@interface HKCommandBarSurface : NSView
@property (nonatomic, copy) void (^onPress)(void);
@end

@implementation HKCommandBarSurface
- (void)mouseUp:(NSEvent *)e { (void)e; if (self.onPress) self.onPress(); }
@end

// One selectable row inside the floating ⌘L palette.
@interface HKPaletteRowView : NSView
@property (nonatomic, assign) NSInteger rowIndex;
@property (nonatomic, assign) BOOL selected;
@property (nonatomic, strong) NSView *iconBadge;
@property (nonatomic, strong) NSImageView *iconView;
@property (nonatomic, strong) NSTextField *titleLabel;
@property (nonatomic, strong) NSTextField *subLabel;
@property (nonatomic, strong) NSTextField *kbdLabel;
@property (nonatomic, copy) void (^onPick)(void);
@property (nonatomic, copy) void (^onHover)(void);
@end

@implementation HKPaletteRowView

- (instancetype)initWithFrame:(NSRect)frame entry:(HKPaletteEntry *)entry selected:(BOOL)sel {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layer.cornerRadius = 9.0;
        _selected = sel;

        _iconBadge = [[NSView alloc] initWithFrame:NSMakeRect(12, (frame.size.height - 26) / 2.0, 26, 26)];
        _iconBadge.wantsLayer = YES;
        _iconBadge.layer.cornerRadius = 7.0;
        [self addSubview:_iconBadge];

        _iconView = [[NSImageView alloc] initWithFrame:NSMakeRect(6, 6, 14, 14)];
        if (@available(macOS 11.0, *)) {
            NSImage *img = [NSImage imageWithSystemSymbolName:entry.symbolName ?: @"magnifyingglass"
                                     accessibilityDescription:nil];
            _iconView.image = img;
        }
        [_iconBadge addSubview:_iconView];

        _kbdLabel = [NSTextField labelWithString:entry.kbd ?: @""];
        _kbdLabel.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
        _kbdLabel.alignment = NSTextAlignmentRight;
        _kbdLabel.frame = NSMakeRect(frame.size.width - 66, (frame.size.height - 14) / 2.0, 54, 14);
        _kbdLabel.autoresizingMask = NSViewMinXMargin;
        [self addSubview:_kbdLabel];

        CGFloat textW = frame.size.width - 122;
        _titleLabel = [NSTextField labelWithString:entry.title ?: @""];
        _titleLabel.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightMedium];
        _titleLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        _titleLabel.frame = NSMakeRect(50, frame.size.height - 24, textW, 17);
        _titleLabel.autoresizingMask = NSViewWidthSizable;
        [self addSubview:_titleLabel];

        _subLabel = [NSTextField labelWithString:entry.subtitle ?: @""];
        _subLabel.font = [NSFont systemFontOfSize:12.0 weight:NSFontWeightRegular];
        _subLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        _subLabel.frame = NSMakeRect(50, 7, textW, 15);
        _subLabel.autoresizingMask = NSViewWidthSizable;
        [self addSubview:_subLabel];

        [self addTrackingArea:[[NSTrackingArea alloc]
            initWithRect:NSZeroRect
                 options:(NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                   owner:self
                userInfo:nil]];

        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityButtonRole;
        self.accessibilityLabel = [NSString stringWithFormat:@"%@, %@", entry.title ?: @"", entry.subtitle ?: @""];
        [self refreshStyle];
    }
    return self;
}

- (void)setSelected:(BOOL)selected {
    _selected = selected;
    [self refreshStyle];
}

- (void)refreshStyle {
    self.layer.backgroundColor = HKCG(self, self.selected ? HKRowWash() : [NSColor clearColor]);
    self.iconBadge.layer.backgroundColor = HKCG(self, HKTrack());
    self.iconView.contentTintColor = self.selected ? HKFreshBlue() : HKSecondary();
    self.titleLabel.textColor = HKInk();
    self.subLabel.textColor = HKSecondary();
    self.kbdLabel.textColor = HKSecondary();
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self refreshStyle];
}

- (void)mouseEntered:(NSEvent *)e { (void)e; if (self.onHover) self.onHover(); }
- (void)mouseUp:(NSEvent *)e      { (void)e; if (self.onPick) self.onPick(); }
- (BOOL)accessibilityPerformPress { if (self.onPick) { self.onPick(); return YES; } return NO; }

@end

@interface HokkaCommandLineController ()
@property (nonatomic, strong, readwrite) NSView *barView;
@property (nonatomic, strong, readwrite) NSView *paletteView;
@property (nonatomic, assign, readwrite) BOOL paletteOpen;
@property (nonatomic, strong) NSView *barContent;
@property (nonatomic, strong) NSView *paletteContent;
@property (nonatomic, strong) NSButton *backBtn;
@property (nonatomic, strong) NSButton *fwdBtn;
@property (nonatomic, strong) NSButton *reloadBtn;
@property (nonatomic, strong) NSImageView *lockIcon;
@property (nonatomic, strong) HKCommandBarSurface *idleDisplay;
@property (nonatomic, strong) NSTextField *hostLabel;
@property (nonatomic, strong) NSTextField *pathLabel;
@property (nonatomic, strong) NSTextField *inputField;
@property (nonatomic, strong) NSTextField *kbdCap;
@property (nonatomic, copy) NSString *currentURL;
@property (nonatomic, strong) NSArray<HKPaletteEntry *> *entries;
@property (nonatomic, assign) NSInteger selectedRow;
@property (nonatomic, assign) NSRect lastPageRect;
@end

@implementation HokkaCommandLineController

- (instancetype)initWithParent:(NSView *)parent {
    self = [super init];
    if (self) {
        _currentURL = @"";
        _selectedRow = -1;

        // 1. Floating command bar (560x42 pt, radius 12).
        NSView *barInner = nil;
        _barView = HKMakeGlassView(NSMakeRect(0, 22, 560, 42), 12.0,
                                   NSVisualEffectMaterialPopover,
                                   NSVisualEffectBlendingModeWithinWindow,
                                   &barInner);
        _barView.wantsLayer = YES;
        _barView.layer.cornerRadius = 12.0;
        _barView.layer.borderWidth = 1.0;
        _barView.layer.borderColor = HKCG(parent, HKHairline());
        _barView.layer.shadowColor = [NSColor blackColor].CGColor;
        _barView.layer.shadowOpacity = 0.18f;
        _barView.layer.shadowRadius = 14.0;
        _barView.layer.shadowOffset = NSMakeSize(0, -5);
        _barContent = barInner;

        // Compact native Back / Forward / Reload controls (#17) with VoiceOver labels.
        _backBtn = [NSButton buttonWithTitle:@"‹" target:self action:@selector(handleBackBtn:)];
        _backBtn.bordered = NO;
        _backBtn.font = [NSFont systemFontOfSize:16.0 weight:NSFontWeightMedium];
        _backBtn.frame = NSMakeRect(8, 9, 22, 24);
        _backBtn.accessibilityLabel = @"Back";
        _backBtn.toolTip = @"Back (⌘[)";
        _backBtn.enabled = NO;
        [_barContent addSubview:_backBtn];

        _fwdBtn = [NSButton buttonWithTitle:@"›" target:self action:@selector(handleFwdBtn:)];
        _fwdBtn.bordered = NO;
        _fwdBtn.font = [NSFont systemFontOfSize:16.0 weight:NSFontWeightMedium];
        _fwdBtn.frame = NSMakeRect(28, 9, 22, 24);
        _fwdBtn.accessibilityLabel = @"Forward";
        _fwdBtn.toolTip = @"Forward (⌘])";
        _fwdBtn.enabled = NO;
        [_barContent addSubview:_fwdBtn];

        _reloadBtn = [NSButton buttonWithTitle:@"↻" target:self action:@selector(handleReloadBtn:)];
        _reloadBtn.bordered = NO;
        _reloadBtn.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightMedium];
        _reloadBtn.frame = NSMakeRect(50, 9, 22, 24);
        _reloadBtn.accessibilityLabel = @"Reload";
        _reloadBtn.toolTip = @"Reload (⌘R)";
        [_barContent addSubview:_reloadBtn];

        _lockIcon = [[NSImageView alloc] initWithFrame:NSMakeRect(76, 14, 14, 14)];
        if (@available(macOS 11.0, *)) {
            _lockIcon.image = [NSImage imageWithSystemSymbolName:@"lock.fill" accessibilityDescription:@"Secure"];
        }
        _lockIcon.contentTintColor = HKSecondary();
        [_barContent addSubview:_lockIcon];

        _idleDisplay = [[HKCommandBarSurface alloc] initWithFrame:NSMakeRect(96, 0, 412, 42)];
        _idleDisplay.autoresizingMask = NSViewWidthSizable;
        __weak HokkaCommandLineController *weakSelf = self;
        _idleDisplay.onPress = ^{ [weakSelf focusAndOpenPalette:YES]; };
        [_barContent addSubview:_idleDisplay];

        _hostLabel = [NSTextField labelWithString:@""];
        _hostLabel.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightSemibold];
        _hostLabel.textColor = HKInk();
        [_idleDisplay addSubview:_hostLabel];

        _pathLabel = [NSTextField labelWithString:@""];
        _pathLabel.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightRegular];
        _pathLabel.textColor = HKSecondary();
        _pathLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        [_idleDisplay addSubview:_pathLabel];

        _inputField = [[NSTextField alloc] initWithFrame:NSMakeRect(96, 11, 412, 20)];
        _inputField.autoresizingMask = NSViewWidthSizable;
        _inputField.bordered = NO;
        _inputField.drawsBackground = NO;
        _inputField.focusRingType = NSFocusRingTypeNone;
        _inputField.font = [NSFont systemFontOfSize:13.0];
        _inputField.textColor = HKInk();
        _inputField.placeholderString = @"Search tabs, enter address or run a command";
        _inputField.delegate = self;
        _inputField.hidden = YES;
        _inputField.accessibilityLabel = @"Command line and address bar";
        [_barContent addSubview:_inputField];

        _kbdCap = [NSTextField labelWithString:@"⌘L"];
        _kbdCap.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
        _kbdCap.textColor = HKSecondary();
        _kbdCap.alignment = NSTextAlignmentCenter;
        _kbdCap.wantsLayer = YES;
        _kbdCap.layer.cornerRadius = 5.0;
        _kbdCap.layer.borderWidth = 1.0;
        _kbdCap.layer.borderColor = HKCG(parent, HKHairline());
        _kbdCap.frame = NSMakeRect(560 - 44, 12, 32, 18);
        _kbdCap.autoresizingMask = NSViewMinXMargin;
        [_barContent addSubview:_kbdCap];

        // 2. Floating palette above the bar (same width, radius 14).
        NSView *palInner = nil;
        _paletteView = HKMakeGlassView(NSMakeRect(0, 74, 560, 200), 14.0,
                                       NSVisualEffectMaterialPopover,
                                       NSVisualEffectBlendingModeWithinWindow,
                                       &palInner);
        _paletteView.wantsLayer = YES;
        _paletteView.layer.cornerRadius = 14.0;
        _paletteView.layer.borderWidth = 1.0;
        _paletteView.layer.borderColor = HKCG(parent, HKHairline());
        _paletteView.layer.shadowColor = [NSColor blackColor].CGColor;
        _paletteView.layer.shadowOpacity = 0.26f;
        _paletteView.layer.shadowRadius = 24.0;
        _paletteView.layer.shadowOffset = NSMakeSize(0, -10);
        _paletteView.hidden = YES;
        _paletteContent = palInner;
    }
    return self;
}

- (void)layoutInPageRect:(NSRect)pageRect {
    self.lastPageRect = pageRect;
    CGFloat barW = fmin(560.0, fmax(300.0, pageRect.size.width - 36.0));
    CGFloat barX = pageRect.origin.x + floor((pageRect.size.width - barW) / 2.0);
    self.barView.frame = NSMakeRect(barX, 22.0, barW, 42.0);
    self.barView.layer.borderColor = HKCG(self.barView, HKHairline());
    self.kbdCap.layer.borderColor = HKCG(self.barView, HKHairline());
    [self relayoutIdleLabels];
    if (self.paletteOpen) [self layoutPalette];
}

- (void)relayoutIdleLabels {
    CGFloat availW = self.idleDisplay.bounds.size.width - 4.0;
    [self.hostLabel sizeToFit];
    CGFloat hw = fmin(self.hostLabel.frame.size.width, availW * 0.65);
    self.hostLabel.frame = NSMakeRect(0, 12, hw, 18);
    CGFloat px = hw + (hw > 0 ? 6.0 : 0.0);
    self.pathLabel.frame = NSMakeRect(px, 12, fmax(0.0, availW - px), 18);
}

- (void)handleBackBtn:(id)sender { (void)sender; if (self.onBack) self.onBack(); }
- (void)handleFwdBtn:(id)sender { (void)sender; if (self.onForward) self.onForward(); }
- (void)handleReloadBtn:(id)sender { (void)sender; if (self.onReload) self.onReload(); }

- (void)setCanGoBack:(BOOL)canBack canGoForward:(BOOL)canForward {
    self.backBtn.enabled = canBack;
    self.fwdBtn.enabled = canForward;
}

- (void)setDisplayedURL:(NSString *)urlStr {
    self.currentURL = urlStr ?: @"";
    if (!self.paletteOpen) {
        self.inputField.stringValue = self.currentURL;
    }

    NSString *host = @"";
    NSString *path = @"";
    NSString *sym = @"lock.fill";
    NSString *secDesc = @"Local file";
    NSColor *secTint = HKSecondary();
    if ([self.currentURL hasPrefix:@"https://"]) {
        NSURL *u = [NSURL URLWithString:self.currentURL];
        host = u.host ?: self.currentURL;
        path = u.path.length > 0 ? u.path : @"";
        if (u.query.length > 0) path = [path stringByAppendingFormat:@"?%@", u.query];
        sym = @"lock.fill";
        secDesc = @"Secure connection (HTTPS)";
        secTint = [NSColor systemGreenColor];
    } else if ([self.currentURL hasPrefix:@"http://"]) {
        NSURL *u = [NSURL URLWithString:self.currentURL];
        host = u.host ?: self.currentURL;
        path = u.path.length > 0 ? u.path : @"";
        if (u.query.length > 0) path = [path stringByAppendingFormat:@"?%@", u.query];
        sym = @"exclamationmark.triangle.fill";
        secDesc = @"Not Secure (unencrypted HTTP)";
        secTint = [NSColor systemOrangeColor];
    } else if ([self.currentURL hasPrefix:@"file://"]) {
        NSString *p = [self.currentURL substringFromIndex:7];
        host = p.lastPathComponent ?: @"welcome.html";
        path = [p containsString:@"Hokka.app/Contents/Resources/welcome.html"] ? @"bundled welcome" : p.stringByDeletingLastPathComponent;
        sym = @"doc.text";
        secDesc = @"Local file";
        secTint = HKSecondary();
    } else {
        host = self.currentURL;
    }

    if (@available(macOS 11.0, *)) {
        self.lockIcon.image = [NSImage imageWithSystemSymbolName:sym accessibilityDescription:secDesc];
    }
    self.lockIcon.contentTintColor = secTint;
    self.lockIcon.toolTip = secDesc;
    self.hostLabel.stringValue = host;
    self.pathLabel.stringValue = path;
    [self relayoutIdleLabels];
}

- (void)focusAndOpenPalette:(BOOL)openPalette {
    self.idleDisplay.hidden = YES;
    self.inputField.hidden = NO;
    self.inputField.stringValue = self.currentURL ?: @"";
    [self.barView.window makeFirstResponder:self.inputField];
    [self.inputField selectText:nil];
    if (openPalette) {
        self.paletteOpen = YES;
        [self rebuildPaletteForQuery:@""];
        self.paletteView.hidden = NO;
    }
}

- (void)closePalette {
    self.paletteOpen = NO;
    self.paletteView.hidden = YES;
    self.inputField.hidden = YES;
    self.idleDisplay.hidden = NO;
    if (self.onDismiss) self.onDismiss();
}

- (void)rebuildPaletteForQuery:(NSString *)rawQuery {
    NSString *q = [rawQuery stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSMutableArray<HKPaletteEntry *> *list = [NSMutableArray array];

    if (q.length > 0) {
        HKPaletteEntry *qh = [[HKPaletteEntry alloc] init];
        qh.kind = HKPaletteHeader;
        qh.title = q;
        [list addObject:qh];

        // 1. Sleeping tab matches first ("Asleep tab · ↩ to wake").
        NSArray<HokkaTab *> *tabs = self.tabsProvider ? self.tabsProvider() : @[];
        NSInteger actIdx = self.activeIndexProvider ? self.activeIndexProvider() : -1;
        for (NSUInteger i = 0; i < tabs.count; i++) {
            if ((NSInteger)i == actIdx) continue;
            HokkaTab *t = tabs[i];
            BOOL matchTitle = [t.title rangeOfString:q options:NSCaseInsensitiveSearch].location != NSNotFound;
            BOOL matchURL = [[t currentURL] rangeOfString:q options:NSCaseInsensitiveSearch].location != NSNotFound;
            if (matchTitle || matchURL) {
                HKPaletteEntry *te = [[HKPaletteEntry alloc] init];
                te.kind = HKPaletteTab;
                te.title = t.title.length > 0 ? t.title : [t currentURL];
                te.subtitle = @"Asleep tab · ↩ to wake";
                te.symbolName = @"macwindow";
                te.kbd = @"↩";
                te.tabIndex = (NSInteger)i;
                [list addObject:te];
            }
        }

        // 2. Direct address row.
        HKPaletteEntry *addr = [[HKPaletteEntry alloc] init];
        addr.kind = HKPaletteAddress;
        BOOL looksLikeURL = ([q hasPrefix:@"http://"] || [q hasPrefix:@"https://"] ||
                             [q hasPrefix:@"file://"] || [q hasPrefix:@"/"] ||
                             ([q containsString:@"."] && ![q containsString:@" "]));
        addr.title = looksLikeURL ? q : [NSString stringWithFormat:@"%@.com", q];
        addr.subtitle = @"Go to address";
        addr.symbolName = @"globe";
        addr.payload = looksLikeURL ? q : [@"https://" stringByAppendingString:q];
        [list addObject:addr];

        // 3. Search row.
        HKPaletteEntry *srch = [[HKPaletteEntry alloc] init];
        srch.kind = HKPaletteSearch;
        srch.title = [NSString stringWithFormat:@"Search for “%@”", q];
        srch.subtitle = @"Default search engine";
        srch.symbolName = @"magnifyingglass";
        NSString *enc = [q stringByAddingPercentEncodingWithAllowedCharacters:[NSCharacterSet URLQueryAllowedCharacterSet]] ?: q;
        srch.payload = [NSString stringWithFormat:@"https://duckduckgo.com/html/?q=%@", enc];
        [list addObject:srch];
    }

    // 4. COMMANDS section.
    HKPaletteEntry *ch = [[HKPaletteEntry alloc] init];
    ch.kind = HKPaletteHeader;
    ch.title = @"COMMANDS";
    [list addObject:ch];

    HKPaletteEntry *cSleep = [[HKPaletteEntry alloc] init];
    cSleep.kind = HKPaletteSleepAll;
    cSleep.title = @"Sleep background tabs";
    cSleep.subtitle = @"Only live connections stay awake";
    cSleep.symbolName = @"moon";
    cSleep.kbd = @"⌥⌘S";
    [list addObject:cSleep];

    HKPaletteEntry *cAgent = [[HKPaletteEntry alloc] init];
    cAgent.kind = HKPaletteAgentRead;
    cAgent.title = @"Open this tab to an agent";
    cAgent.subtitle = @"Read permission · this tab only";
    cAgent.symbolName = @"person.crop.circle";
    [list addObject:cAgent];

    BOOL jsOn = self.jsEnabledProvider ? self.jsEnabledProvider() : NO;
    HKPaletteEntry *cJS = [[HKPaletteEntry alloc] init];
    cJS.kind = HKPaletteToggleJS;
    cJS.title = jsOn ? @"Turn off JavaScript on this site" : @"Turn on JavaScript on this site";
    cJS.subtitle = @"Page keeps drawing from Scene IR";
    cJS.symbolName = @"chevron.left.forwardslash.chevron.right";
    [list addObject:cJS];

    self.entries = list;
    self.selectedRow = -1;
    for (NSUInteger i = 0; i < list.count; i++) {
        if (list[i].kind != HKPaletteHeader) { self.selectedRow = (NSInteger)i; break; }
    }
    [self layoutPalette];
}

- (void)layoutPalette {
    for (NSView *v in [self.paletteContent.subviews copy]) [v removeFromSuperview];

    CGFloat barW = self.barView.frame.size.width;
    CGFloat barX = self.barView.frame.origin.x;
    CGFloat rowH = 48.0;
    CGFloat headH = 26.0;
    CGFloat totalH = 16.0;
    for (HKPaletteEntry *e in self.entries) {
        totalH += (e.kind == HKPaletteHeader) ? headH : rowH;
    }

    self.paletteView.frame = NSMakeRect(barX, 74.0, barW, totalH);
    self.paletteView.layer.borderColor = HKCG(self.paletteView, HKHairline());

    CGFloat y = totalH - 8.0;
    __weak HokkaCommandLineController *weakSelf = self;
    for (NSUInteger i = 0; i < self.entries.count; i++) {
        HKPaletteEntry *e = self.entries[i];
        if (e.kind == HKPaletteHeader) {
            y -= headH;
            NSTextField *h = [NSTextField labelWithString:@""];
            NSDictionary *attrs = @{
                NSFontAttributeName: [NSFont systemFontOfSize:11.0 weight:NSFontWeightSemibold],
                NSForegroundColorAttributeName: HKSecondary(),
                NSKernAttributeName: @(0.66),
            };
            h.attributedStringValue = [[NSAttributedString alloc] initWithString:e.title ?: @"" attributes:attrs];
            h.frame = NSMakeRect(20, y + 4, barW - 40, 14);
            [self.paletteContent addSubview:h];
        } else {
            y -= rowH;
            NSInteger rowIdx = (NSInteger)i;
            HKPaletteRowView *rv = [[HKPaletteRowView alloc] initWithFrame:NSMakeRect(8, y, barW - 16, rowH)
                                                                     entry:e
                                                                  selected:(rowIdx == self.selectedRow)];
            rv.rowIndex = rowIdx;
            rv.onHover = ^{ [weakSelf setSelectionTo:rowIdx]; };
            rv.onPick = ^{ [weakSelf executeEntryAt:rowIdx]; };
            [self.paletteContent addSubview:rv];
        }
    }
}

- (void)setSelectionTo:(NSInteger)rowIdx {
    if (rowIdx < 0 || (NSUInteger)rowIdx >= self.entries.count) return;
    if (self.entries[(NSUInteger)rowIdx].kind == HKPaletteHeader) return;
    self.selectedRow = rowIdx;
    for (NSView *v in self.paletteContent.subviews) {
        if ([v isKindOfClass:[HKPaletteRowView class]]) {
            ((HKPaletteRowView *)v).selected = (((HKPaletteRowView *)v).rowIndex == rowIdx);
        }
    }
}

- (void)moveSelectionBy:(NSInteger)delta {
    if (self.entries.count == 0) return;
    NSInteger idx = self.selectedRow;
    for (NSUInteger tries = 0; tries < self.entries.count; tries++) {
        idx = (idx + delta + (NSInteger)self.entries.count) % (NSInteger)self.entries.count;
        if (self.entries[(NSUInteger)idx].kind != HKPaletteHeader) {
            [self setSelectionTo:idx];
            return;
        }
    }
}

- (void)executeEntryAt:(NSInteger)idx {
    if (idx < 0 || (NSUInteger)idx >= self.entries.count) {
        NSString *raw = self.inputField.stringValue;
        [self closePalette];
        if (raw.length > 0 && self.onNavigate) self.onNavigate(raw);
        return;
    }
    HKPaletteEntry *e = self.entries[(NSUInteger)idx];
    [self closePalette];
    switch (e.kind) {
        case HKPaletteTab:
            if (self.onWakeTab) self.onWakeTab(e.tabIndex);
            break;
        case HKPaletteAddress:
        case HKPaletteSearch:
            if (self.onNavigate && e.payload.length > 0) self.onNavigate(e.payload);
            break;
        case HKPaletteSleepAll:
            if (self.onSleepBackground) self.onSleepBackground();
            break;
        case HKPaletteAgentRead:
            if (self.onToggleAgentRead) self.onToggleAgentRead();
            break;
        case HKPaletteToggleJS:
            if (self.onToggleSiteJS) self.onToggleSiteJS();
            break;
        default:
            break;
    }
}

// Live filter palette as the user types in ⌘L.
- (void)controlTextDidChange:(NSNotification *)obj {
    (void)obj;
    if (!self.paletteOpen) {
        self.paletteOpen = YES;
        self.paletteView.hidden = NO;
    }
    [self rebuildPaletteForQuery:self.inputField.stringValue];
}

// Keyboard navigation inside ⌘L: ↑ / ↓ / ↩ / ⎋.
- (BOOL)control:(NSControl *)control textView:(NSTextView *)textView doCommandBySelector:(SEL)cmd {
    (void)control; (void)textView;
    if (cmd == @selector(moveUp:)) {
        [self moveSelectionBy:-1];
        return YES;
    }
    if (cmd == @selector(moveDown:)) {
        [self moveSelectionBy:1];
        return YES;
    }
    if (cmd == @selector(cancelOperation:)) {
        [self closePalette];
        return YES;
    }
    if (cmd == @selector(insertNewline:)) {
        NSString *q = [self.inputField.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if (self.paletteOpen && self.selectedRow >= 0 && q.length > 0) {
            [self executeEntryAt:self.selectedRow];
        } else if (q.length > 0) {
            [self closePalette];
            if (self.onNavigate) self.onNavigate(q);
        } else {
            [self closePalette];
        }
        return YES;
    }
    return NO;
}

@end
