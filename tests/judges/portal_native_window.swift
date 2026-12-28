// ============================================================================
// portal_native_window.swift: identify the actual native judge window
// ============================================================================
// WHY: Capture only the judged Hokka process, never another app or the desktop.
// WHAT: Print the sole 1280×800 point window ID for the supplied process ID.
// WHERE: CoreGraphics window list → screencapture -l.
// INVARIANTS: Reject ambiguity, off-screen windows, and unexpected geometry.
// MONOGRAPH: [M:I10] [M:H0]
// ============================================================================
import CoreGraphics
import Foundation

// Returns a window ID only for a visible default-sized window of the given PID.
func judgeWindow(_ window: [String: Any], pid: Int) -> Int? {
    guard window[kCGWindowOwnerPID as String] as? Int == pid,
          window[kCGWindowLayer as String] as? Int == 0,
          let bounds = window[kCGWindowBounds as String] as? [String: CGFloat],
          bounds["Width"] == 1280, bounds["Height"] == 800 else { return nil }
    return window[kCGWindowNumber as String] as? Int
}

guard CommandLine.arguments.count == 2, let pid = Int(CommandLine.arguments[1]), pid > 0 else {
    FileHandle.standardError.write(Data("usage: swift judges/portal_native_window.swift <pid>\n".utf8))
    exit(2)
}
let windows = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements], kCGNullWindowID) as? [[String: Any]] ?? []
let matches = windows.compactMap { judgeWindow($0, pid: pid) }
guard matches.count == 1 else {
    FileHandle.standardError.write(Data("expected one on-screen 1280×800 point window for PID \(pid), found \(matches.count)\n".utf8))
    exit(1)
}
print(matches[0])
