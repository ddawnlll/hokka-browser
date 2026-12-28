// ============================================================================
// src/operating_systems/cocoa/HokkaTheme.h — Palette tokens, glass helper, and shared HokkaTab model
// ============================================================================
//
// WHY
//   Centralizes Hokka's v0.4.0 light/dark colour tokens (ink, secondary, fresh
//   blue accent, page, hairline), the macOS 26 NSGlassEffectView / macOS 13–15
//   NSVisualEffectView helper, and the shared HokkaTab model used by the
//   sidebar, command line, memory panel, and main window.
//
// WHAT
//   - Dynamic NSColor helpers following system appearance (accent is fresh blue
//     #20368F / #7C92F7, never system accent).
//   - HKMakeGlassView() for macOS 26 glass + macOS 13–15 vibrancy fallback.
//   - HokkaTab backed by real Goose core lifecycle states [M:M4].
//
// WHERE
//   macos/HokkaSidebar.m, HokkaCommandLine.m, HokkaMemoryPanel.m, main.m
//     ──imports──▶ macos/HokkaTheme.h (this file)
//
// INVARIANTS
//   - Tab lifecycle states and reasons always come from core/lifecycle.goose.
//   - Contrast of primary and secondary text against surfaces is >= 4.5:1.
//
// MONOGRAPH   [M:M4] [M:HOKKA_LEDGER] [M:I1] [M:I9]
// ============================================================================

#pragma once

#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <mach/mach.h>
#include "hokka_core.h"

// Core lifecycle state constants matching core/lifecycle.goose.
enum {
    HOKKA_TAB_ACTIVE    = 0,
    HOKKA_TAB_KEEPALIVE = 1,
    HOKKA_TAB_FROZEN    = 2,
    HOKKA_TAB_ONDISK    = 3,
    HOKKA_TAB_DISCARDED = 4,
};

enum {
    HOKKA_REASON_FRONT         = 0,
    HOKKA_REASON_KEEPALIVE     = 1,
    HOKKA_REASON_SWITCHED      = 2,
    HOKKA_REASON_IDLE          = 3,
    HOKKA_REASON_ONDISK        = 4,
    HOKKA_REASON_OPENED_ASLEEP = 5,
    HOKKA_REASON_SLEEP_ALL     = 6,
};

static inline BOOL HKIsDarkAppearance(NSAppearance *a) {
    NSAppearance *eff = a ?: NSApp.effectiveAppearance;
    NSAppearanceName n = [eff bestMatchFromAppearancesWithNames:@[
        NSAppearanceNameAqua, NSAppearanceNameDarkAqua
    ]];
    return [n isEqualToString:NSAppearanceNameDarkAqua];
}

// Dynamic sRGB colour switching cleanly with system light/dark appearance.
static inline NSColor *HKColorAlpha(uint32_t lightHex, CGFloat lightA,
                                    uint32_t darkHex, CGFloat darkA) {
    NSColor *l = [NSColor colorWithSRGBRed:((lightHex >> 16) & 255) / 255.0
                                     green:((lightHex >> 8) & 255) / 255.0
                                      blue:(lightHex & 255) / 255.0
                                     alpha:lightA];
    NSColor *d = [NSColor colorWithSRGBRed:((darkHex >> 16) & 255) / 255.0
                                     green:((darkHex >> 8) & 255) / 255.0
                                      blue:(darkHex & 255) / 255.0
                                     alpha:darkA];
    return [NSColor colorWithName:nil dynamicProvider:^NSColor *(NSAppearance *a) {
        return HKIsDarkAppearance(a) ? d : l;
    }];
}

static inline NSColor *HKColor(uint32_t lightHex, uint32_t darkHex) {
    return HKColorAlpha(lightHex, 1.0, darkHex, 1.0);
}

static inline NSColor *HKInk(void)       { return HKColor(0x16191D, 0xE6E8EA); }
static inline NSColor *HKSecondary(void) { return HKColor(0x4A4F56, 0xA3A9B0); }
static inline NSColor *HKFreshBlue(void) { return HKColor(0x20368F, 0x7C92F7); }
static inline NSColor *HKPageBG(void)    { return HKColor(0xF3F4F5, 0x1E2227); }
static inline NSColor *HKHairline(void)  { return HKColorAlpha(0x16191D, 0.12, 0xE6E8EA, 0.12); }
static inline NSColor *HKTrack(void)     { return HKColorAlpha(0x16191D, 0.10, 0xE6E8EA, 0.12); }
static inline NSColor *HKRowWash(void)   { return HKColorAlpha(0x16191D, 0.08, 0xE6E8EA, 0.09); }
static inline NSColor *HKHoverWash(void) { return HKColorAlpha(0x16191D, 0.05, 0xE6E8EA, 0.05); }
static inline NSColor *HKCardBG(void)    { return HKColorAlpha(0x16191D, 0.04, 0xE6E8EA, 0.05); }
static inline NSColor *HKHighlight(void) { return HKColorAlpha(0xFFFFFF, 0.70, 0xFFFFFF, 0.08); }
static inline NSColor *HKGlassEdge(void) { return HKColorAlpha(0xFFFFFF, 0.55, 0xFFFFFF, 0.10); }

// Resolves a dynamic NSColor for `view`'s effective appearance as a CGColorRef.
static inline CGColorRef HKCG(NSView *view, NSColor *c) {
    __block CGColorRef out = NULL;
    NSAppearance *app = view ? view.effectiveAppearance : NSApp.effectiveAppearance;
    [app performAsCurrentDrawingAppearance:^{ out = c.CGColor; }];
    return out;
}

// Formats a byte count compactly for sidebar / memory panel labels.
static inline NSString *HKFormatBytes(uint64_t bytes) {
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 100.0) return [NSString stringWithFormat:@"%.0f MB", mb];
    if (mb >= 0.1)   return [NSString stringWithFormat:@"%.1f MB", mb];
    if (bytes >= 1024) return [NSString stringWithFormat:@"%.0f KB", (double)bytes / 1024.0];
    return @"0 MB";
}

// Creates a macOS 26 NSGlassEffectView (or NSVisualEffectView on macOS 13–15)
// and returns the inner contentView where callers add all subviews.
static inline NSView *HKMakeGlassView(NSRect frame, CGFloat radius,
                                      NSVisualEffectMaterial fallbackMaterial,
                                      NSVisualEffectBlendingMode blending,
                                      NSView * __autoreleasing *outContent) {
#if defined(__MAC_26_0)
    if (@available(macOS 26.0, *)) {
        NSGlassEffectView *gv = [[NSGlassEffectView alloc] initWithFrame:frame];
        gv.cornerRadius = radius;
        gv.style = NSGlassEffectViewStyleRegular;
        NSView *content = [[NSView alloc] initWithFrame:gv.bounds];
        content.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        gv.contentView = content;
        if (outContent) *outContent = content;
        return gv;
    }
#endif
    NSVisualEffectView *vev = [[NSVisualEffectView alloc] initWithFrame:frame];
    vev.material = fallbackMaterial;
    vev.blendingMode = blending;
    vev.state = NSVisualEffectStateFollowsWindowActiveState;
    vev.wantsLayer = YES;
    vev.layer.cornerRadius = radius;
    vev.layer.masksToBounds = YES;
    if (outContent) *outContent = vev;
    return vev;
}

// Samples actual macOS process RSS and physical footprint on demand (no daemon) [#15].
// Returns YES on KERN_SUCCESS, NO on task_info failure so callers distinguish failure from zero [#61].
static inline BOOL HKProcessMemoryBytes(uint64_t *outRSS, uint64_t *outFootprint) {
    task_vm_info_data_t vmInfo;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vmInfo, &count) == KERN_SUCCESS) {
        if (outRSS) *outRSS = (uint64_t)vmInfo.resident_size;
        if (outFootprint) *outFootprint = (uint64_t)vmInfo.phys_footprint;
        return YES;
    }
    if (outRSS) *outRSS = 0;
    if (outFootprint) *outFootprint = 0;
    return NO;
}

// Tab model backed by a real Goose core tab_id in core/lifecycle.goose [M:M4].
@interface HokkaTab : NSObject
@property (nonatomic, assign) uint32_t tabId;
@property (nonatomic, strong) NSMutableArray<NSString *> *history;
@property (nonatomic, assign) NSInteger historyIndex;
@property (nonatomic, copy) NSString *title;
@property (nonatomic, assign) float scrollY;
@property (nonatomic, assign) BOOL loadedOnce;
@property (nonatomic, assign) BOOL jsDisabled;
@property (nonatomic, assign) BOOL agentReadable;
@property (nonatomic, assign) uint64_t accountedBytes;
@property (nonatomic, assign) CFAbsoluteTime lastViewedAt;
- (NSString *)currentURL;
- (uint8_t)coreState;
- (NSString *)coreReason;
@end
