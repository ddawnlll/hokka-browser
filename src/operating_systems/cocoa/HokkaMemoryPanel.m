// ============================================================================
// src/operating_systems/cocoa/HokkaMemoryPanel.m — Floating glass Memory panel + live history graph
// ============================================================================
//
// WHY
//   Implements the SPEC.md Memory panel + #61 live memory history graph:
//   380 pt wide, anchored bottom-left over the page, native CoreGraphics graph
//   right below the header, constrained-height scrollable per-tab rows with
//   real core lifecycle reasons, and "Sleep background tabs now" button [M:M4].
//
// WHAT
//   - HokkaMemorySampler: single main-queue dispatch_source_t timer (1 Hz
//     active, 4 Hz for 2 s after scroll, suspended with gap marker when app
//     resigns active; zero allocations per sample).
//   - HokkaMemoryGraphView: 112 pt native NSView with CoreGraphics plotting,
//     dynamic headroom Y-axis (never fixed 1 GB), min/max spike whiskers,
//     missing-sample breaks, hover & keyboard inspection, VoiceOver summary,
//     light/dark appearance, and reduced-motion compliance.
//   - HokkaMemoryPanelView: persistent header + graph + scrollable tab list +
//     bottom button; incremental updateLiveMemory() without subview churn.
//
// WHERE
//   macos/main.m ──calls──▶ macos/HokkaMemoryPanel.m (this file)
//   macos/HokkaMemoryPanel.m ──calls──▶ macos/HokkaMemoryHistory.c
//
// INVARIANTS
//   - Never invents a reason string: reads tab.coreReason from Goose core.
//   - Never plots task_info() failure or suspended intervals as zero.
//   - Closing the panel stops graph redraws; app inactivity stops sampling.
//
// MONOGRAPH   [M:I3] [M:I4] [M:I5] [M:I8] [M:I9] [M:I10] [M:M4] [M:HOKKA_LEDGER]
// ============================================================================

#import "HokkaMemoryPanel.h"
#include <time.h>

static const uint64_t kNsPerSec       = 1000000000ULL;
static const uint64_t kNormalPeriodNs = 1000000000ULL; // 1 Hz while active
static const uint64_t kBurstPeriodNs  =  250000000ULL; // 4 Hz during scroll burst
static const uint64_t kBurstWindowNs  = 2000000000ULL; // 2 s bounded burst window
static const uint64_t kGapThresholdNs = 2500000000ULL; // >2.5 s break = missing interval

static inline uint64_t HKMonotonicNowNs(void) {
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

static inline NSColor *HKSeriesRSSColor(void) {
    return HKColor(0x0F6E6E, 0x5CC8C2);
}

static inline NSColor *HKSeriesLedgerColor(void) {
    return HKColor(0x9A6700, 0xE3B341);
}

// Formats byte counts cleanly for graph Y-axis & readout (KiB / MB / GB).
static NSString *HKFormatMemoryCompact(uint64_t bytes) {
    double gb = (double)bytes / (1024.0 * 1024.0 * 1024.0);
    if (gb >= 1.0) return [NSString stringWithFormat:@"%.2f GB", gb];
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 100.0) return [NSString stringWithFormat:@"%.0f MB", mb];
    if (mb >= 0.1)   return [NSString stringWithFormat:@"%.1f MB", mb];
    if (bytes >= 1024) return [NSString stringWithFormat:@"%.0f KB", (double)bytes / 1024.0];
    return @"0 MB";
}

// Formats axis tick labels concisely (e.g. "128 MB", "1.2 GB", "512 KB", "0").
static NSString *HKFormatAxisBytes(uint64_t bytes) {
    if (bytes == 0) return @"0";
    double gb = (double)bytes / (1024.0 * 1024.0 * 1024.0);
    if (gb >= 1.0) return [NSString stringWithFormat:@"%.1f GB", gb];
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 1.0) return [NSString stringWithFormat:@"%.0f MB", mb];
    return [NSString stringWithFormat:@"%.0f KB", (double)bytes / 1024.0];
}

// Formats a relative time offset in seconds for inspection readout.
static NSString *HKFormatRelativeSec(double secAgo) {
    if (secAgo < 0.75) return @"now";
    int s = (int)llround(secAgo);
    if (s < 60) return [NSString stringWithFormat:@"-%ds", s];
    int m = s / 60;
    int r = s % 60;
    if (r == 0) return [NSString stringWithFormat:@"-%dm", m];
    return [NSString stringWithFormat:@"-%dm%02ds", m, r];
}

// ============================================================================
// HokkaMemorySampler — Single shared main-thread bounded sampler
// ============================================================================

@implementation HokkaMemorySampler {
    HKMemoryRing _ring;
    dispatch_source_t _timer;
    uint64_t _scrollBurstUntilNs;
    BOOL _started;
    BOOL _appActive;
    BOOL _highRateActive;
    uint64_t _latestTimestampNs;
}

+ (instancetype)sharedSampler {
    static HokkaMemorySampler *inst = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        inst = [[HokkaMemorySampler alloc] init];
    });
    return inst;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        hk_mem_ring_init(&_ring);
        _appActive = YES;
    }
    return self;
}

- (void)dealloc {
    [self stop];
}

- (const HKMemoryRing *)ring {
    return &_ring;
}

- (BOOL)appActive {
    return _appActive;
}

- (BOOL)highRateActive {
    return _highRateActive;
}

- (uint64_t)latestTimestampNs {
    return _latestTimestampNs;
}

- (void)configureTimerForHighRate:(BOOL)highRate {
    if (!_timer) return;
    _highRateActive = highRate;
    uint64_t period = highRate ? kBurstPeriodNs : kNormalPeriodNs;
    uint64_t leeway = highRate ? (25ULL * NSEC_PER_MSEC) : (100ULL * NSEC_PER_MSEC);
    dispatch_source_set_timer(_timer,
                              dispatch_time(DISPATCH_TIME_NOW, (int64_t)period),
                              period,
                              leeway);
}

- (void)start {
    if (_started) return;
    _started = YES;
    [self sampleNow];
    if (_appActive) {
        [self resumeTimer];
    }
}

- (void)stop {
    _started = NO;
    [self cancelTimer];
}

- (void)resumeTimer {
    if (_timer) return;
    __weak HokkaMemorySampler *weakSelf = self;
    _timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
    dispatch_source_set_event_handler(_timer, ^{
        HokkaMemorySampler *s = weakSelf;
        if (!s) return;
        [s handleTimerTick];
    });
    BOOL burst = (HKMonotonicNowNs() < _scrollBurstUntilNs);
    [self configureTimerForHighRate:burst];
    dispatch_resume(_timer);
}

- (void)cancelTimer {
    if (!_timer) return;
    dispatch_source_cancel(_timer);
    _timer = nil;
    _highRateActive = NO;
}

- (void)setAppActive:(BOOL)active {
    if (_appActive == active) return;
    _appActive = active;
    if (!_started) return;
    if (active) {
        [self sampleNow];
        [self resumeTimer];
    } else {
        // Suspend sampling while inactive to avoid background wakes and mark the gap.
        [self cancelTimer];
        hk_mem_ring_mark_gap(&_ring);
    }
}

- (void)notifyScrollActivity {
    if (!_started || !_appActive) return;
    uint64_t now = HKMonotonicNowNs();
    _scrollBurstUntilNs = now + kBurstWindowNs;
    if (!_highRateActive) {
        // Capture the start of the scroll window immediately and bump to 4 Hz.
        if (now - _latestTimestampNs >= kBurstPeriodNs) {
            [self sampleNow];
        }
        [self configureTimerForHighRate:YES];
    }
}

- (void)handleTimerTick {
    [self sampleNow];
    if (_highRateActive && HKMonotonicNowNs() >= _scrollBurstUntilNs) {
        [self configureTimerForHighRate:NO];
    }
}

- (void)sampleNow {
    uint64_t now = HKMonotonicNowNs();
    uint64_t rss = 0, foot = 0;
    BOOL procOK = HKProcessMemoryBytes(&rss, &foot);
    uint64_t ledger = hokka_ledger_total_bytes();
    if (hk_mem_ring_push(&_ring, now, foot, rss, procOK, ledger, true)) {
        _latestTimestampNs = now;
    }
    if (self.onSample) {
        self.onSample();
    }
}

@end

// ============================================================================
// HokkaMemoryGraphView — Lightweight native CoreGraphics time-series graph
// ============================================================================

@interface HokkaMemoryGraphView : NSView
@property (nonatomic, weak) HokkaMemorySampler *sampler;
@property (nonatomic, assign) BOOL showFootprint;
@property (nonatomic, assign) BOOL showRSS;
@property (nonatomic, assign) BOOL showLedger;
@property (nonatomic, assign) NSInteger rangeSeconds; // 30, 120, or 300
@property (nonatomic, copy) void (^onReadoutChange)(NSString *readoutText);
@end

@implementation HokkaMemoryGraphView {
    NSTrackingArea *_trackingArea;
    NSInteger _inspectBucket; // -1 when not inspecting
    BOOL _inspectViaKeyboard;
    uint32_t _lastBucketCount;
    uint64_t _lastWindowEndNs;
    HKMemoryBucket _footBuckets[HK_MEM_MAX_BUCKETS];
    HKMemoryBucket _rssBuckets[HK_MEM_MAX_BUCKETS];
    HKMemoryBucket _ledBuckets[HK_MEM_MAX_BUCKETS];
    HKMemoryRangeStats _footStats;
    HKMemoryRangeStats _rssStats;
    HKMemoryRangeStats _ledStats;
    NSString *_cachedA11ySummary;
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _showFootprint = YES;
        _showRSS = NO;
        _showLedger = NO;
        _rangeSeconds = 30;
        _inspectBucket = -1;
        self.wantsLayer = YES;
        self.layer.cornerRadius = 8.0;
        self.layer.borderWidth = 1.0;
        self.layer.borderColor = HKCG(self, HKHairline());
        self.layer.backgroundColor = HKCG(self, HKCardBG());

        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityImageRole;
        self.accessibilityLabel = @"Memory history graph";
    }
    return self;
}

- (BOOL)acceptsFirstResponder {
    return YES;
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    self.layer.borderColor = HKCG(self, HKHairline());
    self.layer.backgroundColor = HKCG(self, HKCardBG());
    [self setNeedsDisplay:YES];
}

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if (_trackingArea) {
        [self removeTrackingArea:_trackingArea];
        _trackingArea = nil;
    }
    _trackingArea = [[NSTrackingArea alloc]
        initWithRect:self.bounds
             options:(NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                      NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
               owner:self
            userInfo:nil];
    [self addTrackingArea:_trackingArea];
}

- (NSRect)plotRect {
    CGFloat left = 46.0;
    CGFloat right = 8.0;
    CGFloat bottom = 18.0;
    CGFloat top = 8.0;
    return NSMakeRect(left, bottom,
                      fmax(24.0, self.bounds.size.width - left - right),
                      fmax(24.0, self.bounds.size.height - bottom - top));
}

- (HKMemorySeries)primarySeries {
    if (self.showFootprint) return HK_MEM_SERIES_FOOTPRINT;
    if (self.showRSS) return HK_MEM_SERIES_RSS;
    return HK_MEM_SERIES_LEDGER;
}

- (void)recomputeProjection {
    NSRect pr = [self plotRect];
    uint32_t bc = (uint32_t)llround(pr.size.width);
    if (bc < 30) bc = 30;
    if (bc > HK_MEM_MAX_BUCKETS) bc = HK_MEM_MAX_BUCKETS;
    _lastBucketCount = bc;

    const HKMemoryRing *ring = self.sampler ? [self.sampler ring] : NULL;
    uint64_t endNs = self.sampler && self.sampler.latestTimestampNs > 0
        ? self.sampler.latestTimestampNs
        : HKMonotonicNowNs();
    _lastWindowEndNs = endNs;
    uint64_t rangeNs = (uint64_t)self.rangeSeconds * kNsPerSec;

    _footStats = hk_mem_ring_project(ring, HK_MEM_SERIES_FOOTPRINT, endNs, rangeNs, kGapThresholdNs, _footBuckets, bc);
    _rssStats  = hk_mem_ring_project(ring, HK_MEM_SERIES_RSS,       endNs, rangeNs, kGapThresholdNs, _rssBuckets,  bc);
    _ledStats  = hk_mem_ring_project(ring, HK_MEM_SERIES_LEDGER,    endNs, rangeNs, kGapThresholdNs, _ledBuckets,  bc);
}

- (NSString *)rangeLabelShort {
    if (self.rangeSeconds <= 30)  return @"30s";
    if (self.rangeSeconds <= 120) return @"2m";
    return @"5m";
}

// Resolves bucket `idx` for hover/keyboard inspection: returns `idx` if it has
// data, or the nearest valid neighbor inside a contiguous (non-gap) segment;
// returns -1 inside genuine missing intervals or outside recorded history.
static NSInteger HKResolveInspectBucket(const HKMemoryBucket *buckets, uint32_t bc, NSInteger idx) {
    if (!buckets || idx < 0 || (uint32_t)idx >= bc) return -1;
    if (buckets[idx].has_data) return idx;
    NSInteger left = -1, right = -1;
    for (NSInteger i = idx - 1; i >= 0; i--) {
        if (buckets[i].has_data) { left = i; break; }
    }
    for (NSInteger i = idx + 1; i < (NSInteger)bc; i++) {
        if (buckets[i].has_data) { right = i; break; }
    }
    if (left < 0 || right < 0 || buckets[right].has_gap_before) return -1;
    return ((idx - left) <= (right - idx)) ? left : right;
}

- (NSString *)buildReadoutString {
    if (_inspectBucket >= 0 && (uint32_t)_inspectBucket < _lastBucketCount) {
        NSInteger fIdx = self.showFootprint ? HKResolveInspectBucket(_footBuckets, _lastBucketCount, _inspectBucket) : -1;
        NSInteger rIdx = self.showRSS       ? HKResolveInspectBucket(_rssBuckets,  _lastBucketCount, _inspectBucket) : -1;
        NSInteger lIdx = self.showLedger    ? HKResolveInspectBucket(_ledBuckets,  _lastBucketCount, _inspectBucket) : -1;

        NSInteger refIdx = (fIdx >= 0) ? fIdx : ((rIdx >= 0) ? rIdx : ((lIdx >= 0) ? lIdx : _inspectBucket));
        double frac = (_lastBucketCount > 1) ? (double)refIdx / (double)(_lastBucketCount - 1) : 1.0;
        double secAgo = (1.0 - frac) * (double)self.rangeSeconds;
        NSString *tStr = HKFormatRelativeSec(secAgo);

        NSMutableArray<NSString *> *parts = [NSMutableArray array];
        if (fIdx >= 0) {
            [parts addObject:[NSString stringWithFormat:@"Footprint %@", HKFormatMemoryCompact(_footBuckets[fIdx].max_bytes)]];
        }
        if (rIdx >= 0) {
            [parts addObject:[NSString stringWithFormat:@"RSS %@", HKFormatMemoryCompact(_rssBuckets[rIdx].max_bytes)]];
        }
        if (lIdx >= 0) {
            [parts addObject:[NSString stringWithFormat:@"Ledger %@", HKFormatMemoryCompact(_ledBuckets[lIdx].max_bytes)]];
        }
        if (parts.count == 0) {
            return [NSString stringWithFormat:@"%@ · No sample", tStr];
        }
        return [NSString stringWithFormat:@"%@ · %@", tStr, [parts componentsJoinedByString:@" · "]];
    }

    HKMemorySeries primary = [self primarySeries];
    const HKMemoryRangeStats *ps = (primary == HK_MEM_SERIES_FOOTPRINT) ? &_footStats
                                 : (primary == HK_MEM_SERIES_RSS)       ? &_rssStats
                                                                        : &_ledStats;
    NSString *name = (primary == HK_MEM_SERIES_FOOTPRINT) ? @"Footprint"
                   : (primary == HK_MEM_SERIES_RSS)       ? @"RSS"
                                                          : @"Ledger";
    if (!ps->has_current || !ps->has_peak) {
        return [NSString stringWithFormat:@"%@ · Waiting for samples (%@)", name, [self rangeLabelShort]];
    }
    return [NSString stringWithFormat:@"%@: %@ · Peak %@ (%@ sampled)",
            name,
            HKFormatMemoryCompact(ps->current_bytes),
            HKFormatMemoryCompact(ps->peak_bytes),
            [self rangeLabelShort]];
}

- (void)updateAccessibilityAndReadout {
    NSString *readout = [self buildReadoutString];
    if (self.onReadoutChange) {
        self.onReadoutChange(readout);
    }

    NSMutableArray<NSString *> *a11y = [NSMutableArray array];
    [a11y addObject:[NSString stringWithFormat:@"%@ range", [self rangeLabelShort]]];
    if (self.showFootprint && _footStats.has_current) {
        [a11y addObject:[NSString stringWithFormat:@"Physical footprint current %@, sampled peak %@",
                         HKFormatMemoryCompact(_footStats.current_bytes),
                         HKFormatMemoryCompact(_footStats.peak_bytes)]];
    }
    if (self.showRSS && _rssStats.has_current) {
        [a11y addObject:[NSString stringWithFormat:@"RSS current %@, sampled peak %@",
                         HKFormatMemoryCompact(_rssStats.current_bytes),
                         HKFormatMemoryCompact(_rssStats.peak_bytes)]];
    }
    if (self.showLedger && _ledStats.has_current) {
        [a11y addObject:[NSString stringWithFormat:@"Engine ledger current %@, sampled peak %@",
                         HKFormatMemoryCompact(_ledStats.current_bytes),
                         HKFormatMemoryCompact(_ledStats.peak_bytes)]];
    }
    if (_inspectBucket >= 0) {
        [a11y addObject:[NSString stringWithFormat:@"Inspecting %@", readout]];
    }
    _cachedA11ySummary = [a11y componentsJoinedByString:@". "];
    self.accessibilityValue = _cachedA11ySummary;
}

- (void)drawSeriesBuckets:(const HKMemoryBucket *)buckets
                    stats:(const HKMemoryRangeStats *)stats
                    count:(uint32_t)bc
                 plotRect:(NSRect)pr
                     yMax:(uint64_t)yMax
                    color:(NSColor *)color
                lineWidth:(CGFloat)lineWidth
                     dash:(const CGFloat *)dashPattern
                dashCount:(size_t)dashCount
                 fillArea:(BOOL)fillArea
                  context:(CGContextRef)ctx {
    if (!buckets || bc == 0 || yMax == 0) return;

    CGFloat dx = (bc > 1) ? (pr.size.width / (CGFloat)(bc - 1)) : 0.0;
    CGColorRef strokeCG = HKCG(self, color);

    // 1. Optional subtle fill under contiguous segments (breaks only on genuine gaps).
    if (fillArea) {
        CGColorRef fillCG = HKCG(self, [color colorWithAlphaComponent:0.11]);
        CGContextSaveGState(ctx);
        CGContextSetFillColorWithColor(ctx, fillCG);
        BOOL inSeg = NO;
        CGFloat segStartX = 0.0;
        CGFloat prevX = 0.0;
        CGMutablePathRef fillPath = CGPathCreateMutable();
        for (uint32_t i = 0; i < bc; i++) {
            const HKMemoryBucket *bk = &buckets[i];
            if (!bk->has_data) continue;
            if (bk->has_gap_before && inSeg) {
                CGPathAddLineToPoint(fillPath, NULL, prevX, pr.origin.y);
                CGPathAddLineToPoint(fillPath, NULL, segStartX, pr.origin.y);
                CGPathCloseSubpath(fillPath);
                inSeg = NO;
            }
            CGFloat x = pr.origin.x + (CGFloat)i * dx;
            CGFloat y = pr.origin.y + fmin(1.0, (double)bk->max_bytes / (double)yMax) * pr.size.height;
            if (!inSeg) {
                CGPathMoveToPoint(fillPath, NULL, x, y);
                segStartX = x;
                inSeg = YES;
            } else {
                CGPathAddLineToPoint(fillPath, NULL, x, y);
            }
            prevX = x;
        }
        if (inSeg) {
            CGPathAddLineToPoint(fillPath, NULL, prevX, pr.origin.y);
            CGPathAddLineToPoint(fillPath, NULL, segStartX, pr.origin.y);
            CGPathCloseSubpath(fillPath);
        }
        CGContextAddPath(ctx, fillPath);
        CGContextFillPath(ctx);
        CGPathRelease(fillPath);
        CGContextRestoreGState(ctx);
    }

    // 2. Draw vertical min-to-max spike whiskers for multi-sample buckets so spikes are never averaged away.
    CGContextSaveGState(ctx);
    CGContextSetStrokeColorWithColor(ctx, HKCG(self, [color colorWithAlphaComponent:0.55]));
    CGContextSetLineWidth(ctx, 1.5);
    for (uint32_t i = 0; i < bc; i++) {
        const HKMemoryBucket *bk = &buckets[i];
        if (!bk->has_data || bk->sample_count <= 1 || bk->max_bytes <= bk->min_bytes) continue;
        CGFloat x = pr.origin.x + (CGFloat)i * dx;
        CGFloat yMin = pr.origin.y + fmin(1.0, (double)bk->min_bytes / (double)yMax) * pr.size.height;
        CGFloat yMaxPt = pr.origin.y + fmin(1.0, (double)bk->max_bytes / (double)yMax) * pr.size.height;
        CGContextMoveToPoint(ctx, x, yMin);
        CGContextAddLineToPoint(ctx, x, yMaxPt);
    }
    CGContextStrokePath(ctx);
    CGContextRestoreGState(ctx);

    // 3. Draw main polyline through bucket maxima (breaks cleanly on missing samples / gaps).
    CGContextSaveGState(ctx);
    CGContextSetStrokeColorWithColor(ctx, strokeCG);
    CGContextSetLineWidth(ctx, lineWidth);
    CGContextSetLineJoin(ctx, kCGLineJoinRound);
    CGContextSetLineCap(ctx, kCGLineCapRound);
    if (dashPattern && dashCount > 0) {
        CGContextSetLineDash(ctx, 0.0, dashPattern, dashCount);
    }

    BOOL haveMove = NO;
    for (uint32_t i = 0; i < bc; i++) {
        const HKMemoryBucket *bk = &buckets[i];
        if (!bk->has_data) continue;
        CGFloat x = pr.origin.x + (CGFloat)i * dx;
        CGFloat y = pr.origin.y + fmin(1.0, (double)bk->max_bytes / (double)yMax) * pr.size.height;
        if (!haveMove || bk->has_gap_before) {
            CGContextMoveToPoint(ctx, x, y);
            haveMove = YES;
        } else {
            CGContextAddLineToPoint(ctx, x, y);
        }
    }
    CGContextStrokePath(ctx);

    // Draw a crisp dot for isolated points (no connected neighbor across non-empty buckets).
    CGContextSetFillColorWithColor(ctx, strokeCG);
    int64_t prevData = -1;
    for (uint32_t i = 0; i < bc; i++) {
        if (!buckets[i].has_data) continue;
        BOOL prevConnected = (prevData >= 0 && !buckets[i].has_gap_before);
        BOOL nextConnected = NO;
        for (uint32_t j = i + 1; j < bc; j++) {
            if (buckets[j].has_data) {
                nextConnected = !buckets[j].has_gap_before;
                break;
            }
        }
        if (!prevConnected && !nextConnected) {
            CGFloat x = pr.origin.x + (CGFloat)i * dx;
            CGFloat y = pr.origin.y + fmin(1.0, (double)buckets[i].max_bytes / (double)yMax) * pr.size.height;
            CGContextFillEllipseInRect(ctx, CGRectMake(x - 2.0, y - 2.0, 4.0, 4.0));
        }
        prevData = (int64_t)i;
    }

    // 4. Mark sampled peak point for the primary series.
    if (stats && stats->has_peak && fillArea) {
        for (uint32_t i = 0; i < bc; i++) {
            const HKMemoryBucket *bk = &buckets[i];
            if (bk->has_data && bk->max_bytes == stats->peak_bytes) {
                CGFloat x = pr.origin.x + (CGFloat)i * dx;
                CGFloat y = pr.origin.y + fmin(1.0, (double)bk->max_bytes / (double)yMax) * pr.size.height;
                CGContextFillEllipseInRect(ctx, CGRectMake(x - 2.75, y - 2.75, 5.5, 5.5));
                break;
            }
        }
    }

    CGContextRestoreGState(ctx);
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    [self recomputeProjection];
    [self updateAccessibilityAndReadout];

    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    if (!ctx) return;

    NSRect pr = [self plotRect];

    // 1. Dynamic Y-axis scale with headroom across visible series (never fixed 1 GB).
    uint64_t visiblePeak = 0;
    if (self.showFootprint && _footStats.has_peak && _footStats.peak_bytes > visiblePeak) visiblePeak = _footStats.peak_bytes;
    if (self.showRSS       && _rssStats.has_peak  && _rssStats.peak_bytes  > visiblePeak) visiblePeak = _rssStats.peak_bytes;
    if (self.showLedger    && _ledStats.has_peak  && _ledStats.peak_bytes  > visiblePeak) visiblePeak = _ledStats.peak_bytes;

    uint64_t minScale = (!self.showFootprint && !self.showRSS && self.showLedger)
        ? (256ULL * 1024ULL)
        : (16ULL * 1024ULL * 1024ULL);
    uint64_t yMax = hk_mem_nice_y_max(visiblePeak, minScale);

    // 2. Subtle horizontal gridlines first (before NSString drawing mutates CGContext colors).
    CGContextSaveGState(ctx);
    CGContextSetStrokeColorWithColor(ctx, HKCG(self, HKHairline()));
    CGContextSetLineWidth(ctx, 1.0);
    for (int step = 0; step <= 2; step++) {
        CGFloat frac = (CGFloat)step * 0.5;
        CGFloat y = floor(pr.origin.y + frac * pr.size.height) + 0.5;
        CGContextMoveToPoint(ctx, pr.origin.x, y);
        CGContextAddLineToPoint(ctx, NSMaxX(pr), y);
    }
    CGContextStrokePath(ctx);
    CGContextRestoreGState(ctx);

    // Readable Y-axis labels.
    NSDictionary *axisAttrs = @{
        NSFontAttributeName: [NSFont monospacedDigitSystemFontOfSize:9.5 weight:NSFontWeightRegular],
        NSForegroundColorAttributeName: HKSecondary(),
    };
    for (int step = 0; step <= 2; step++) {
        CGFloat frac = (CGFloat)step * 0.5;
        CGFloat y = floor(pr.origin.y + frac * pr.size.height) + 0.5;
        uint64_t tickVal = (step == 0) ? 0 : (step == 1 ? yMax / 2ULL : yMax);
        NSString *lbl = HKFormatAxisBytes(tickVal);
        NSSize sz = [lbl sizeWithAttributes:axisAttrs];
        CGFloat ly = y - sz.height * 0.5;
        if (step == 0) ly = pr.origin.y - 2.0;
        if (step == 2) ly = NSMaxY(pr) - sz.height + 2.0;
        [lbl drawAtPoint:NSMakePoint(pr.origin.x - sz.width - 5.0, ly) withAttributes:axisAttrs];
    }

    // 3. Time-axis labels (start, mid, now).
    NSString *tLeft = (self.rangeSeconds <= 30) ? @"-30s" : (self.rangeSeconds <= 120 ? @"-2m" : @"-5m");
    NSString *tMid  = (self.rangeSeconds <= 30) ? @"-15s" : (self.rangeSeconds <= 120 ? @"-1m" : @"-2.5m");
    NSString *tRight = @"now";
    NSSize midSz = [tMid sizeWithAttributes:axisAttrs];
    NSSize rightSz = [tRight sizeWithAttributes:axisAttrs];
    CGFloat ty = 3.0;
    [tLeft drawAtPoint:NSMakePoint(pr.origin.x, ty) withAttributes:axisAttrs];
    [tMid drawAtPoint:NSMakePoint(pr.origin.x + (pr.size.width - midSz.width) * 0.5, ty) withAttributes:axisAttrs];
    [tRight drawAtPoint:NSMakePoint(NSMaxX(pr) - rightSz.width, ty) withAttributes:axisAttrs];

    // 4. Plot enabled series (Ledger & RSS first, primary Footprint on top).
    const CGFloat ledDash[2] = { 2.0, 2.5 };
    const CGFloat rssDash[2] = { 4.5, 2.5 };
    if (self.showLedger) {
        [self drawSeriesBuckets:_ledBuckets stats:&_ledStats count:_lastBucketCount
                       plotRect:pr yMax:yMax color:HKSeriesLedgerColor()
                      lineWidth:1.35 dash:ledDash dashCount:2
                       fillArea:(!self.showFootprint && !self.showRSS) context:ctx];
    }
    if (self.showRSS) {
        [self drawSeriesBuckets:_rssBuckets stats:&_rssStats count:_lastBucketCount
                       plotRect:pr yMax:yMax color:HKSeriesRSSColor()
                      lineWidth:1.4 dash:rssDash dashCount:2
                       fillArea:(!self.showFootprint) context:ctx];
    }
    if (self.showFootprint) {
        [self drawSeriesBuckets:_footBuckets stats:&_footStats count:_lastBucketCount
                       plotRect:pr yMax:yMax color:HKFreshBlue()
                      lineWidth:1.75 dash:NULL dashCount:0
                       fillArea:YES context:ctx];
    }

    // 5. Hover / keyboard inspection cursor & highlight dots.
    if (_inspectBucket >= 0 && (uint32_t)_inspectBucket < _lastBucketCount) {
        NSInteger fIdx = self.showFootprint ? HKResolveInspectBucket(_footBuckets, _lastBucketCount, _inspectBucket) : -1;
        NSInteger rIdx = self.showRSS       ? HKResolveInspectBucket(_rssBuckets,  _lastBucketCount, _inspectBucket) : -1;
        NSInteger lIdx = self.showLedger    ? HKResolveInspectBucket(_ledBuckets,  _lastBucketCount, _inspectBucket) : -1;
        NSInteger drawIdx = (fIdx >= 0) ? fIdx : ((rIdx >= 0) ? rIdx : ((lIdx >= 0) ? lIdx : _inspectBucket));

        CGFloat dx = (_lastBucketCount > 1) ? (pr.size.width / (CGFloat)(_lastBucketCount - 1)) : 0.0;
        CGFloat x = floor(pr.origin.x + (CGFloat)drawIdx * dx) + 0.5;

        CGContextSaveGState(ctx);
        CGContextSetStrokeColorWithColor(ctx, HKCG(self, [HKInk() colorWithAlphaComponent:0.35]));
        CGContextSetLineWidth(ctx, 1.0);
        CGContextMoveToPoint(ctx, x, pr.origin.y);
        CGContextAddLineToPoint(ctx, x, NSMaxY(pr));
        CGContextStrokePath(ctx);

        if (fIdx >= 0) {
            CGFloat y = pr.origin.y + fmin(1.0, (double)_footBuckets[fIdx].max_bytes / (double)yMax) * pr.size.height;
            CGContextSetFillColorWithColor(ctx, HKCG(self, HKFreshBlue()));
            CGContextFillEllipseInRect(ctx, CGRectMake(x - 3.25, y - 3.25, 6.5, 6.5));
        }
        if (rIdx >= 0) {
            CGFloat y = pr.origin.y + fmin(1.0, (double)_rssBuckets[rIdx].max_bytes / (double)yMax) * pr.size.height;
            CGContextSetFillColorWithColor(ctx, HKCG(self, HKSeriesRSSColor()));
            CGContextFillEllipseInRect(ctx, CGRectMake(x - 3.0, y - 3.0, 6.0, 6.0));
        }
        if (lIdx >= 0) {
            CGFloat y = pr.origin.y + fmin(1.0, (double)_ledBuckets[lIdx].max_bytes / (double)yMax) * pr.size.height;
            CGContextSetFillColorWithColor(ctx, HKCG(self, HKSeriesLedgerColor()));
            CGContextFillEllipseInRect(ctx, CGRectMake(x - 3.0, y - 3.0, 6.0, 6.0));
        }
        CGContextRestoreGState(ctx);
    }
}

- (void)mouseMoved:(NSEvent *)event {
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    NSRect pr = [self plotRect];
    if (_lastBucketCount == 0 || !NSPointInRect(p, pr)) {
        if (_inspectBucket != -1 && !_inspectViaKeyboard) {
            _inspectBucket = -1;
            [self setNeedsDisplay:YES];
        }
        return;
    }
    double frac = (p.x - pr.origin.x) / fmax(1.0, pr.size.width);
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    NSInteger idx = (NSInteger)llround(frac * (double)(_lastBucketCount - 1));
    _inspectViaKeyboard = NO;
    if (idx != _inspectBucket) {
        _inspectBucket = idx;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseExited:(NSEvent *)event {
    (void)event;
    if (!_inspectViaKeyboard && _inspectBucket != -1) {
        _inspectBucket = -1;
        [self setNeedsDisplay:YES];
    }
}

- (void)keyDown:(NSEvent *)event {
    unichar ch = event.charactersIgnoringModifiers.length > 0
                     ? [event.charactersIgnoringModifiers characterAtIndex:0]
                     : 0;
    if (_lastBucketCount == 0) { [super keyDown:event]; return; }

    NSInteger step = fmax(1, (NSInteger)_lastBucketCount / 30);
    if (ch == NSLeftArrowFunctionKey) {
        _inspectViaKeyboard = YES;
        _inspectBucket = (_inspectBucket < 0) ? (NSInteger)_lastBucketCount - 1 : MAX(0, _inspectBucket - step);
        [self setNeedsDisplay:YES];
    } else if (ch == NSRightArrowFunctionKey) {
        _inspectViaKeyboard = YES;
        _inspectBucket = (_inspectBucket < 0) ? 0 : MIN((NSInteger)_lastBucketCount - 1, _inspectBucket + step);
        [self setNeedsDisplay:YES];
    } else if (ch == NSHomeFunctionKey) {
        _inspectViaKeyboard = YES;
        _inspectBucket = 0;
        [self setNeedsDisplay:YES];
    } else if (ch == NSEndFunctionKey) {
        _inspectViaKeyboard = YES;
        _inspectBucket = (NSInteger)_lastBucketCount - 1;
        [self setNeedsDisplay:YES];
    } else if (ch == 27) { // Escape clears inspection
        _inspectViaKeyboard = NO;
        _inspectBucket = -1;
        [self setNeedsDisplay:YES];
    } else {
        [super keyDown:event];
    }
}

@end

// ============================================================================
// Flipped container for NSScrollView tab rows
// ============================================================================

@interface HKFlippedView : NSView
@end
@implementation HKFlippedView
- (BOOL)isFlipped { return YES; }
@end

// ============================================================================
// HokkaMemoryPanelView — 380 pt floating glass panel
// ============================================================================

@interface HokkaMemoryPanelView ()
@property (nonatomic, strong) NSView *glassContainer;
@property (nonatomic, strong) NSView *content;
@property (nonatomic, strong) NSTextField *titleLabel;
@property (nonatomic, strong) NSTextField *ledgerLabel;
@property (nonatomic, strong) NSTextField *processLabel;
@property (nonatomic, strong) NSButton *btnFootprint;
@property (nonatomic, strong) NSButton *btnRSS;
@property (nonatomic, strong) NSButton *btnLedger;
@property (nonatomic, strong) NSButton *btnRange30s;
@property (nonatomic, strong) NSButton *btnRange2m;
@property (nonatomic, strong) NSButton *btnRange5m;
@property (nonatomic, strong) NSTextField *statsLabel;
@property (nonatomic, strong) HokkaMemoryGraphView *graphView;
@property (nonatomic, strong) NSScrollView *tabsScrollView;
@property (nonatomic, strong) HKFlippedView *tabsDocView;
@property (nonatomic, strong) NSButton *sleepBtn;
@property (nonatomic, assign) uint64_t lastBudgetBytes;
@end

@implementation HokkaMemoryPanelView

- (NSButton *)makePillButtonWithTitle:(NSString *)title action:(SEL)action a11y:(NSString *)a11y {
    NSButton *b = [[NSButton alloc] initWithFrame:NSZeroRect];
    b.bordered = NO;
    b.wantsLayer = YES;
    b.layer.cornerRadius = 5.0;
    b.layer.borderWidth = 1.0;
    b.target = self;
    b.action = action;
    b.title = title;
    b.accessibilityLabel = a11y;
    return b;
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _maxPanelHeight = 720.0;
        _lastBudgetBytes = 1024ULL * 1024ULL * 1024ULL;
        _sampler = [HokkaMemorySampler sharedSampler];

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

        // 1. Header labels (persistent, updated in place).
        _titleLabel = [NSTextField labelWithString:@"Memory"];
        _titleLabel.font = [NSFont systemFontOfSize:14.0 weight:NSFontWeightSemibold];
        _titleLabel.textColor = HKInk();
        [_content addSubview:_titleLabel];

        _ledgerLabel = [NSTextField labelWithString:@"Engine ledger: 0.0 MB · budget 1024 MB (GPU est.)"];
        _ledgerLabel.font = [NSFont systemFontOfSize:11.5 weight:NSFontWeightRegular];
        _ledgerLabel.textColor = HKSecondary();
        [_content addSubview:_ledgerLabel];

        _processLabel = [NSTextField labelWithString:@"macOS process: -- MB footprint · -- MB RSS"];
        _processLabel.font = [NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightRegular];
        _processLabel.textColor = HKSecondary();
        [_content addSubview:_processLabel];

        // 2. Series & range controls + readout + native CoreGraphics graph (112 pt).
        _btnFootprint = [self makePillButtonWithTitle:@"Footprint" action:@selector(toggleFootprint:) a11y:@"Toggle physical footprint series"];
        _btnRSS       = [self makePillButtonWithTitle:@"RSS"       action:@selector(toggleRSS:)       a11y:@"Toggle RSS series"];
        _btnLedger    = [self makePillButtonWithTitle:@"Ledger"    action:@selector(toggleLedger:)    a11y:@"Toggle engine ledger series"];
        _btnRange30s  = [self makePillButtonWithTitle:@"30s"       action:@selector(selectRange30s:)  a11y:@"30 second range"];
        _btnRange2m   = [self makePillButtonWithTitle:@"2m"        action:@selector(selectRange2m:)   a11y:@"2 minute range"];
        _btnRange5m   = [self makePillButtonWithTitle:@"5m"        action:@selector(selectRange5m:)   a11y:@"5 minute range"];
        [_content addSubview:_btnFootprint];
        [_content addSubview:_btnRSS];
        [_content addSubview:_btnLedger];
        [_content addSubview:_btnRange30s];
        [_content addSubview:_btnRange2m];
        [_content addSubview:_btnRange5m];

        _statsLabel = [NSTextField labelWithString:@""];
        _statsLabel.font = [NSFont monospacedDigitSystemFontOfSize:10.5 weight:NSFontWeightRegular];
        _statsLabel.textColor = HKSecondary();
        _statsLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        [_content addSubview:_statsLabel];

        _graphView = [[HokkaMemoryGraphView alloc] initWithFrame:NSMakeRect(18, 0, 344, 112)];
        _graphView.sampler = _sampler;
        __weak HokkaMemoryPanelView *weakSelf = self;
        _graphView.onReadoutChange = ^(NSString *text) {
            weakSelf.statsLabel.stringValue = text ?: @"";
        };
        [_content addSubview:_graphView];

        // 3. Constrained-height scrollable tab list.
        _tabsScrollView = [[NSScrollView alloc] initWithFrame:NSZeroRect];
        _tabsScrollView.drawsBackground = NO;
        _tabsScrollView.hasVerticalScroller = YES;
        _tabsScrollView.autohidesScrollers = YES;
        _tabsScrollView.borderType = NSNoBorder;
        _tabsDocView = [[HKFlippedView alloc] initWithFrame:NSZeroRect];
        _tabsScrollView.documentView = _tabsDocView;
        [_content addSubview:_tabsScrollView];

        // 4. Bottom action button.
        _sleepBtn = [[NSButton alloc] initWithFrame:NSZeroRect];
        _sleepBtn.bordered = NO;
        _sleepBtn.wantsLayer = YES;
        _sleepBtn.layer.cornerRadius = 9.0;
        _sleepBtn.target = self;
        _sleepBtn.action = @selector(sleepClicked:);
        _sleepBtn.accessibilityLabel = @"Sleep background tabs now";
        [_content addSubview:_sleepBtn];

        [self styleControls];

        self.accessibilityElement = YES;
        self.accessibilityRole = NSAccessibilityPopoverRole;
        self.accessibilityLabel = @"Memory panel";
    }
    return self;
}

- (void)setSampler:(HokkaMemorySampler *)sampler {
    _sampler = sampler;
    self.graphView.sampler = sampler;
}

- (void)stylePill:(NSButton *)btn active:(BOOL)active accent:(NSColor *)accent title:(NSString *)title {
    NSColor *fg = active ? accent : HKSecondary();
    btn.layer.backgroundColor = HKCG(self, active ? [accent colorWithAlphaComponent:0.14] : [NSColor clearColor]);
    btn.layer.borderColor = HKCG(self, active ? [accent colorWithAlphaComponent:0.45] : HKHairline());
    btn.attributedTitle = [[NSAttributedString alloc]
        initWithString:title
            attributes:@{
                NSFontAttributeName: [NSFont systemFontOfSize:10.5 weight:(active ? NSFontWeightSemibold : NSFontWeightRegular)],
                NSForegroundColorAttributeName: fg,
            }];
    btn.accessibilityValue = active ? @"selected" : @"off";
}

- (void)styleControls {
    self.glassContainer.layer.borderColor = HKCG(self, HKHairline());

    [self stylePill:self.btnFootprint active:self.graphView.showFootprint accent:HKFreshBlue()         title:@"Footprint"];
    [self stylePill:self.btnRSS       active:self.graphView.showRSS       accent:HKSeriesRSSColor()    title:@"RSS"];
    [self stylePill:self.btnLedger    active:self.graphView.showLedger    accent:HKSeriesLedgerColor() title:@"Ledger"];

    [self stylePill:self.btnRange30s active:(self.graphView.rangeSeconds == 30)  accent:HKInk() title:@"30s"];
    [self stylePill:self.btnRange2m  active:(self.graphView.rangeSeconds == 120) accent:HKInk() title:@"2m"];
    [self stylePill:self.btnRange5m  active:(self.graphView.rangeSeconds == 300) accent:HKInk() title:@"5m"];

    self.sleepBtn.layer.backgroundColor = HKCG(self, HKInk());
    self.sleepBtn.attributedTitle = [[NSAttributedString alloc]
        initWithString:@"Sleep background tabs now"
            attributes:@{
                NSFontAttributeName: [NSFont systemFontOfSize:13.0 weight:NSFontWeightSemibold],
                NSForegroundColorAttributeName: HKPageBG(),
            }];
}

- (void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    [self styleControls];
    [self.graphView setNeedsDisplay:YES];
}

- (void)updateHeaderMemoryLabelsWithLedger:(uint64_t)usedBytes budget:(uint64_t)budgetBytes {
    double usedMB = (double)usedBytes / (1024.0 * 1024.0);
    double budgetMB = (double)budgetBytes / (1024.0 * 1024.0);
    NSString *usedStr = usedMB >= 100.0 ? [NSString stringWithFormat:@"%.0f", usedMB]
                                        : [NSString stringWithFormat:@"%.1f", usedMB];
    self.ledgerLabel.stringValue = [NSString stringWithFormat:@"Engine ledger: %@ MB · budget %.0f MB (GPU est.)",
                                    usedStr, budgetMB];

    HKMemorySample latest;
    BOOL haveSample = self.sampler && hk_mem_ring_latest([self.sampler ring], &latest);
    if (haveSample && (latest.flags & HK_MEM_VALID_PROCESS)) {
        double footMB = (double)latest.footprint_bytes / (1024.0 * 1024.0);
        double rssMB  = (double)latest.rss_bytes / (1024.0 * 1024.0);
        self.processLabel.stringValue = [NSString stringWithFormat:@"macOS process: %.1f MB footprint · %.1f MB RSS",
                                         footMB, rssMB];
    } else {
        uint64_t rss = 0, foot = 0;
        if (HKProcessMemoryBytes(&rss, &foot)) {
            double footMB = (double)foot / (1024.0 * 1024.0);
            double rssMB  = (double)rss / (1024.0 * 1024.0);
            self.processLabel.stringValue = [NSString stringWithFormat:@"macOS process: %.1f MB footprint · %.1f MB RSS",
                                             footMB, rssMB];
        } else {
            self.processLabel.stringValue = @"macOS process: unavailable";
        }
    }
}

- (void)updateLiveMemory {
    if (self.hidden) return;
    uint64_t ledgerBytes = hokka_ledger_total_bytes();
    [self updateHeaderMemoryLabelsWithLedger:ledgerBytes budget:self.lastBudgetBytes];
    [self.graphView setNeedsDisplay:YES];
}

- (void)reloadTabs:(NSArray<HokkaTab *> *)tabs
       activeIndex:(NSInteger)activeIndex
         usedBytes:(uint64_t)usedBytes
       budgetBytes:(uint64_t)budgetBytes {
    self.lastBudgetBytes = budgetBytes > 0 ? budgetBytes : (1024ULL * 1024ULL * 1024ULL);

    const CGFloat W = 380.0;
    const CGFloat padX = 18.0;
    const CGFloat innerW = W - padX * 2.0;
    const CGFloat topPad = 16.0;
    const CGFloat headerH = 54.0;
    const CGFloat controlsH = 22.0;
    const CGFloat statsH = 16.0;
    const CGFloat graphH = 112.0;
    const CGFloat graphSectionH = 6.0 + controlsH + 4.0 + statsH + 4.0 + graphH + 10.0;
    const CGFloat rowH = 58.0;
    const CGFloat btnH = 36.0;
    const CGFloat bottomPad = 16.0;
    const CGFloat gapBeforeBtn = 10.0;

    CGFloat chromeH = topPad + headerH + graphSectionH + gapBeforeBtn + btnH + bottomPad;
    CGFloat naturalTabsH = (CGFloat)tabs.count * rowH;
    CGFloat maxH = fmax(chromeH + rowH, self.maxPanelHeight > 0 ? self.maxPanelHeight : 720.0);
    CGFloat maxTabsH = fmax(rowH, maxH - chromeH);
    CGFloat tabsViewH = fmin(naturalTabsH, maxTabsH);
    CGFloat totalH = chromeH + tabsViewH;

    NSRect f = self.frame;
    f.size = NSMakeSize(W, totalH);
    self.frame = f;
    [self styleControls];

    // Layout from top down.
    CGFloat y = totalH - topPad;
    self.titleLabel.frame   = NSMakeRect(padX, y - 18.0, innerW, 18.0);
    self.ledgerLabel.frame  = NSMakeRect(padX, y - 35.0, innerW, 15.0);
    self.processLabel.frame = NSMakeRect(padX, y - 51.0, innerW, 15.0);
    y -= headerH;

    // Graph controls row: series pills on left, range buttons on right.
    y -= (6.0 + controlsH);
    self.btnFootprint.frame = NSMakeRect(padX,       y, 64.0, controlsH);
    self.btnRSS.frame       = NSMakeRect(padX + 68,  y, 38.0, controlsH);
    self.btnLedger.frame    = NSMakeRect(padX + 110, y, 52.0, controlsH);

    CGFloat rx = padX + innerW;
    self.btnRange5m.frame  = NSMakeRect(rx - 30.0,       y, 30.0, controlsH);
    self.btnRange2m.frame  = NSMakeRect(rx - 30.0 - 34,  y, 30.0, controlsH);
    self.btnRange30s.frame = NSMakeRect(rx - 30.0 - 70,  y, 32.0, controlsH);

    y -= (4.0 + statsH);
    self.statsLabel.frame = NSMakeRect(padX, y, innerW, statsH);

    y -= (4.0 + graphH);
    self.graphView.frame = NSMakeRect(padX, y, innerW, graphH);
    y -= 10.0;

    // Scrollable tab list occupies space between graph and bottom button.
    CGFloat tabsBottom = bottomPad + btnH + gapBeforeBtn;
    self.tabsScrollView.frame = NSMakeRect(padX, tabsBottom, innerW, tabsViewH);
    self.sleepBtn.frame = NSMakeRect(padX, bottomPad, innerW, btnH);

    // Rebuild only the tab rows inside tabsDocView.
    for (NSView *v in [self.tabsDocView.subviews copy]) [v removeFromSuperview];
    self.tabsDocView.frame = NSMakeRect(0, 0, innerW, naturalTabsH);

    uint64_t maxTabBytes = 16ULL * 1024ULL * 1024ULL;
    for (HokkaTab *t in tabs) {
        if (t.accountedBytes > maxTabBytes) maxTabBytes = t.accountedBytes;
    }

    for (NSUInteger i = 0; i < tabs.count; i++) {
        HokkaTab *t = tabs[i];
        BOOL isAct = ((NSInteger)i == activeIndex);
        uint8_t st = [t coreState];
        BOOL onDisk = (st == HOKKA_TAB_ONDISK || st == HOKKA_TAB_DISCARDED);
        CGFloat ry = (CGFloat)i * rowH;

        NSView *sep = [[NSView alloc] initWithFrame:NSMakeRect(0, ry, innerW, 1)];
        sep.wantsLayer = YES;
        sep.layer.backgroundColor = HKCG(self, HKHairline());
        [self.tabsDocView addSubview:sep];

        NSString *mbStr = onDisk ? @"on disk" : HKFormatBytes(t.accountedBytes);
        NSTextField *tLbl = [NSTextField labelWithString:(t.title.length > 0 ? t.title : @"New Tab")];
        tLbl.font = [NSFont systemFontOfSize:13.0 weight:NSFontWeightMedium];
        tLbl.textColor = HKInk();
        tLbl.lineBreakMode = NSLineBreakByTruncatingTail;
        tLbl.frame = NSMakeRect(0, ry + 6, innerW - 64, 17);
        [self.tabsDocView addSubview:tLbl];

        NSTextField *mLbl = [NSTextField labelWithString:mbStr];
        mLbl.font = [NSFont monospacedSystemFontOfSize:11.0 weight:NSFontWeightRegular];
        mLbl.textColor = HKSecondary();
        mLbl.alignment = NSTextAlignmentRight;
        mLbl.frame = NSMakeRect(innerW - 60, ry + 7, 60, 14);
        [self.tabsDocView addSubview:mLbl];

        NSView *track = [[NSView alloc] initWithFrame:NSMakeRect(0, ry + 29, innerW, 4)];
        track.wantsLayer = YES;
        track.layer.cornerRadius = 2.0;
        track.layer.backgroundColor = HKCG(self, HKTrack());
        [self.tabsDocView addSubview:track];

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
        rLbl.frame = NSMakeRect(0, ry + 38, innerW, 15);
        [self.tabsDocView addSubview:rLbl];
    }

    [self updateHeaderMemoryLabelsWithLedger:usedBytes budget:self.lastBudgetBytes];
    [self.graphView setNeedsDisplay:YES];
}

// Series toggle actions (always keep at least one series visible).
- (void)toggleFootprint:(id)sender {
    (void)sender;
    if (self.graphView.showFootprint && !self.graphView.showRSS && !self.graphView.showLedger) return;
    self.graphView.showFootprint = !self.graphView.showFootprint;
    [self styleControls];
    [self.graphView setNeedsDisplay:YES];
}

- (void)toggleRSS:(id)sender {
    (void)sender;
    if (self.graphView.showRSS && !self.graphView.showFootprint && !self.graphView.showLedger) return;
    self.graphView.showRSS = !self.graphView.showRSS;
    [self styleControls];
    [self.graphView setNeedsDisplay:YES];
}

- (void)toggleLedger:(id)sender {
    (void)sender;
    if (self.graphView.showLedger && !self.graphView.showFootprint && !self.graphView.showRSS) return;
    self.graphView.showLedger = !self.graphView.showLedger;
    [self styleControls];
    [self.graphView setNeedsDisplay:YES];
}

// Range selector actions.
- (void)selectRange30s:(id)sender { (void)sender; self.graphView.rangeSeconds = 30;  [self styleControls]; [self.graphView setNeedsDisplay:YES]; }
- (void)selectRange2m:(id)sender  { (void)sender; self.graphView.rangeSeconds = 120; [self styleControls]; [self.graphView setNeedsDisplay:YES]; }
- (void)selectRange5m:(id)sender  { (void)sender; self.graphView.rangeSeconds = 300; [self styleControls]; [self.graphView setNeedsDisplay:YES]; }

- (void)sleepClicked:(id)sender {
    (void)sender;
    if (self.onSleepBackground) self.onSleepBackground();
}

@end
