// ============================================================================
// macos/HokkaMemoryPanel.m — Floating glass Memory breakdown panel
// ============================================================================
//
// WHY
//   Implements the SPEC.md Memory panel: 380 pt wide, anchored bottom-left over
//   the page, glass container, per-tab rows with 4 pt bars and real core
//   lifecycle reasons, and "Sleep background tabs now" button [M:M4].
//
// WHAT
//   - Header: "Memory" (14 pt semibold) + "X MB in use · budget 1024 MB"
//   - Per-tab rows separated by 1 pt hairline: title, mono MB / "on disk",
//     4 pt proportional bar (active in fresh blue), real core reason line
//   - Full-width ink button: "Sleep background tabs now"
//
// WHERE
//   macos/main.m ──calls──▶ macos/HokkaMemoryPanel.m (this file)
//
// INVARIANTS
//   - Never invents a reason string: reads tab.coreReason from Goose core.
//   - VoiceOver labels on panel, rows, and action button.
//
// MONOGRAPH   [M:I3] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#import "HokkaMemoryPanel.h"

@interface HokkaMemoryPanelView ()
@property (nonatomic, strong) NSView *glassContainer;
@property (nonatomic, strong) NSView *content;
@property (nonatomic, strong) NSButton *sleepBtn;
@end

@implementation HokkaMemoryPanelView

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        self.wantsLayer = YES;
        self.layer.shadowColor = [NSColor blackColor].CGColor;
        self.layer.shadowOpacity = 0.26f;
        self.layer.shadowRadius = 24.0;
        self.layer.shadowOffset = NSMakeSize(0, -10);

        NSView *inner = nil;
        _glassContainer = HKMakeGlassView(self.bounds, 14.0,
                                          NSVisualEffectMaterialPopover,
                                          NSVisualEffectBlendingModeWithinWindow,
                                          &inner);
        _glassContainer.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        _glassContainer.wantsLayer = YES;
        _glassContainer.layer.cornerRadius = 14.0;
        _glassContainer.layer.borderWidth = 1.0;
        _glassContainer.layer.borderColor = HKCG(self, HKHairline());
        [self addSubview:_glassContainer];
        _content = inner;

        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityPopoverRole;
        self.accessibilityLabel = @"Memory panel";
    }
    return self;
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    self.glassContainer.layer.borderColor = HKCG(self, HKHairline());
    if (self.sleepBtn) {
        self.sleepBtn.layer.backgroundColor = HKCG(self, HKInk());
        NSMutableAttributedString *at = [[NSMutableAttributedString alloc]
            initWithString:@"Sleep background tabs now"
                attributes:@{
                    NSFontAttributeName: [NSFont systemFontOfSize:13.0 weight:NSFontWeightSemibold],
                    NSForegroundColorAttributeName: HKPageBG(),
                }];
        self.sleepBtn.attributedTitle = at;
    }
}

- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes {
    for (NSView *v in [self.content.subviews copy]) [v removeFromSuperview];

    CGFloat W = 380.0;
    CGFloat padX = 18.0;
    CGFloat innerW = W - padX * 2.0;
    CGFloat rowH = 58.0;
    CGFloat headerH = 62.0;
    CGFloat btnH = 36.0;
    CGFloat totalH = 18.0 + headerH + (CGFloat)tabs.count * rowH + 10.0 + btnH + 16.0;

    NSRect f = self.frame;
    f.size = NSMakeSize(W, totalH);
    self.frame = f;
    self.glassContainer.layer.borderColor = HKCG(self, HKHairline());

    CGFloat y = totalH - 18.0;

    // Title & subtitle.
    NSTextField *title = [NSTextField labelWithString:@"Memory"];
    title.font = [NSFont systemFontOfSize:14.0 weight:NSFontWeightSemibold];
    title.textColor = HKInk();
    title.frame = NSMakeRect(padX, y - 18, innerW, 18);
    [self.content addSubview:title];

    uint64_t rss = 0, foot = 0;
    HKProcessMemoryBytes(&rss, &foot);
    double usedMB = (double)usedBytes / (1024.0 * 1024.0);
    double budgetMB = (double)budgetBytes / (1024.0 * 1024.0);
    double footMB = (double)foot / (1024.0 * 1024.0);
    double rssMB = (double)rss / (1024.0 * 1024.0);
    NSString *usedStr = usedMB >= 10.0 ? [NSString stringWithFormat:@"%.0f", usedMB]
                                       : [NSString stringWithFormat:@"%.1f", usedMB];
    NSTextField *sub = [NSTextField labelWithString:
        [NSString stringWithFormat:@"Engine ledger: %@ MB · budget %.0f MB (GPU est.)", usedStr, budgetMB]];
    sub.font = [NSFont systemFontOfSize:11.5 weight:NSFontWeightRegular];
    sub.textColor = HKSecondary();
    sub.frame = NSMakeRect(padX, y - 35, innerW, 15);
    [self.content addSubview:sub];

    NSTextField *procSub = [NSTextField labelWithString:
        [NSString stringWithFormat:@"macOS process: %.1f MB footprint · %.1f MB RSS", footMB, rssMB]];
    procSub.font = [NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightRegular];
    procSub.textColor = HKSecondary();
    procSub.frame = NSMakeRect(padX, y - 52, innerW, 15);
    [self.content addSubview:procSub];
    y -= headerH;

    // Max bar scale: highest tab byte count (minimum 16 MiB so bars stay proportionate).
    uint64_t maxTabBytes = 16ULL * 1024ULL * 1024ULL;
    for (HokkaTab *t in tabs) {
        if (t.accountedBytes > maxTabBytes) maxTabBytes = t.accountedBytes;
    }

    for (NSUInteger i = 0; i < tabs.count; i++) {
        HokkaTab *t = tabs[i];
        BOOL isAct = ((NSInteger)i == activeIndex);
        uint8_t st = [t coreState];
        BOOL onDisk = (st == HOKKA_TAB_ONDISK || st == HOKKA_TAB_DISCARDED);

        // Top hairline divider.
        NSView *sep = [[NSView alloc] initWithFrame:NSMakeRect(padX, y, innerW, 1)];
        sep.wantsLayer = YES;
        sep.layer.backgroundColor = HKCG(self, HKHairline());
        [self.content addSubview:sep];

        y -= rowH;

        NSString *mbStr = onDisk ? @"on disk" : HKFormatBytes(t.accountedBytes);
        NSTextField *tLbl = [NSTextField labelWithString:(t.title.length > 0 ? t.title : @"New Tab")];
        tLbl.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightMedium];
        tLbl.textColor = HKInk();
        tLbl.lineBreakMode = NSLineBreakByTruncatingTail;
        tLbl.frame = NSMakeRect(padX, y + 36, innerW - 64, 17);
        [self.content addSubview:tLbl];

        NSTextField *mLbl = [NSTextField labelWithString:mbStr];
        mLbl.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
        mLbl.textColor = HKSecondary();
        mLbl.alignment = NSTextAlignmentRight;
        mLbl.frame = NSMakeRect(padX + innerW - 60, y + 37, 60, 14);
        [self.content addSubview:mLbl];

        NSView *track = [[NSView alloc] initWithFrame:NSMakeRect(padX, y + 25, innerW, 4)];
        track.wantsLayer = YES;
        track.layer.cornerRadius = 2.0;
        track.layer.backgroundColor = HKCG(self, HKTrack());
        [self.content addSubview:track];

        CGFloat frac = onDisk ? 0.0 : fmin(1.0, (double)t.accountedBytes / (double)maxTabBytes);
        CGFloat fillW = onDisk ? 0.0 : fmax(4.0, innerW * frac);
        NSView *fill = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, fillW, 4)];
        fill.wantsLayer = YES;
        fill.layer.cornerRadius = 2.0;
        fill.layer.backgroundColor = HKCG(self, isAct ? HKFreshBlue() : HKInk());
        [track addSubview:fill];

        NSString *reason = [t coreReason];
        NSTextField *rLbl = [NSTextField labelWithString:reason.length > 0 ? reason : @""];
        rLbl.font = [NSFont systemFontOfSize:12.0 weight:NSFontWeightRegular];
        rLbl.textColor = HKSecondary();
        rLbl.lineBreakMode = NSLineBreakByTruncatingTail;
        rLbl.frame = NSMakeRect(padX, y + 5, innerW, 15);
        [self.content addSubview:rLbl];
    }

    // Bottom action button: "Sleep background tabs now".
    NSButton *btn = [[NSButton alloc] initWithFrame:NSMakeRect(padX, 16, innerW, btnH)];
    btn.bordered = NO;
    btn.wantsLayer = YES;
    btn.layer.cornerRadius = 9.0;
    btn.layer.backgroundColor = HKCG(self, HKInk());
    btn.target = self;
    btn.action = @selector(sleepClicked:);
    btn.attributedTitle = [[NSAttributedString alloc]
        initWithString:@"Sleep background tabs now"
            attributes:@{
                NSFontAttributeName: [NSFont systemFontOfSize:13.0 weight:NSFontWeightSemibold],
                NSForegroundColorAttributeName: HKPageBG(),
            }];
    btn.accessibilityLabel = @"Sleep background tabs now";
    [self.content addSubview:btn];
    self.sleepBtn = btn;
}

- (void)sleepClicked:(id)sender {
    (void)sender;
    if (self.onSleepBackground) self.onSleepBackground();
}

@end
