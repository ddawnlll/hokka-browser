// ============================================================================
// judges/input_trace/input_trace_win_test.c — Win32 input → canonical trace
// ============================================================================
//
// WHY
//   #196 acceptance: every shell emits the same HokkaEvent stream for the
//   same user action. Each shell gets a test that feeds its *native* form of
//   one fixed action script through its translator; all must reproduce
//   tests/judges/input_trace/script.golden byte for byte (and so the same hash).
//
// WHAT
//   The Win32 form of the script: focus, resize, Shift+A, Turkish 'ç',
//   AltGr+Q → '@' (with Windows' fake LCtrl), a real Ctrl+V, an emoji as a
//   surrogate pair, an IME composition of 'に', pointer drag, one wheel notch,
//   Ctrl+click, focus loss, close.
//
// WHERE
//   windows/build-windows-app.ps1 ──builds/runs──▶ this test
//   ──calls──▶ windows/input_win.c, host/shell_input.c
//   macOS / Linux equivalents: BLOCKED until their translators exist (#196).
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit code 0 = PASS; any mismatch prints the first differing line.
//
// MONOGRAPH   [M:I10] [M:SHELL_CONTRACT]
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <stdio.h>
#include <string.h>

#include "browser/input/shell_input.h"
#include "operating_systems/win32/input_win.h"

typedef struct { UINT msg; WPARAM w; LPARAM l; DWORD t; int32_t ox, oy; } Msg;

// lParam of a key message for set-1 `scan`, `ext` = E0 prefix, `up` = release.
#define KEY_L(scan, ext, up)     ((LPARAM)(1u | ((uint32_t)(scan) << 16) | ((uint32_t)(ext) << 24) | ((up) ? 0xC0000000u : 0u)))

#define KD(scan, ext, t) { WM_KEYDOWN, 0, KEY_L(scan, ext, 0), t, 0, 0 }
#define KU(scan, ext, t) { WM_KEYUP,   0, KEY_L(scan, ext, 1), t, 0, 0 }
#define CH(u)            { WM_CHAR, (WPARAM)(u), 1, 0, 0, 0 }
#define CANVAS_Y 48      // the canvas child sits 48 px below the chrome top

static const Msg kScript[] = {
    { WM_SETFOCUS, 0, 0, 0, 0, 0 },
    { WM_SIZE, 0, MAKELPARAM(1280, 800), 0, 0, 0 },
    // Shift+A
    KD(0x2A, 0, 100), KD(0x1E, 0, 110), CH('A'), KU(0x1E, 0, 120), KU(0x2A, 0, 130),
    // Turkish-Q 'ç' (physical key HID 0x36)
    KD(0x33, 0, 200), CH(0x00E7), KU(0x33, 0, 210),
    // AltGr+Q → '@': Windows sends a fake LCtrl down at the same time as RAlt
    KD(0x1D, 0, 300), KD(0x38, 1, 300), KD(0x10, 0, 310), CH('@'),
    KU(0x10, 0, 320), KU(0x38, 1, 330), KU(0x1D, 0, 330),
    // Real Ctrl+V: the LCtrl down has its own time; 0x16 is a control char
    KD(0x1D, 0, 400), KD(0x2F, 0, 420), CH(0x16), KU(0x2F, 0, 430), KU(0x1D, 0, 440),
    // U+1F600 as a surrogate pair
    CH(0xD83D), CH(0xDE00),
    // Pointer on the canvas: move, drag, release, one wheel notch
    { WM_MOUSEMOVE, 0, MAKELPARAM(100, 200), 0, 0, CANVAS_Y },
    { WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(100, 200), 0, 0, CANVAS_Y },
    { WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(140, 210), 0, 0, CANVAS_Y },
    { WM_LBUTTONUP, 0, MAKELPARAM(140, 210), 0, 0, CANVAS_Y },
    { WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(short)-WHEEL_DELTA), MAKELPARAM(900, 900), 0, 0, 0 },
    // Ctrl+click: the held-back LCtrl must reach the pointer event
    KD(0x1D, 0, 500),
    { WM_LBUTTONDOWN, MK_LBUTTON | MK_CONTROL, MAKELPARAM(10, 20), 0, 0, CANVAS_Y },
    { WM_LBUTTONUP, MK_CONTROL, MAKELPARAM(10, 20), 0, 0, CANVAS_Y },
    KU(0x1D, 0, 520),
    { WM_KILLFOCUS, 0, 0, 0, 0, 0 },
    { WM_CLOSE, 0, 0, 0, 0, 0 },
};

// Index in kScript after which the IME composition of 'に' is injected; main.cpp
// does the same from WM_IME_COMPOSITION (GCS_COMPSTR, then GCS_RESULTSTR as WM_CHAR).
#define IME_AFTER 24

int main(int argc, char **argv) {
    const char *golden = (argc > 1) ? argv[1] : "tests/judges/input_trace/script.golden";
    const char *out_path = (argc > 2) ? argv[2] : "build/input_trace_win.txt";

    if (!hokka_input_trace_open(out_path)) {
        fprintf(stderr, "input_trace: cannot write %s\n", out_path);
        return 2;
    }

    // 1. Feed the script through the Win32 translator.
    HokkaWinInput st;
    memset(&st, 0, sizeof(st));
    st.scroll_px_per_notch = 40.0f;
    size_t count = sizeof(kScript) / sizeof(kScript[0]);
    for (size_t i = 0; i < count; i++) {
        HokkaEvent ev[2];
        int n = hokka_win_input_translate(&st, kScript[i].msg, kScript[i].w, kScript[i].l,
                                          kScript[i].t, kScript[i].ox, kScript[i].oy, ev);
        for (int k = 0; k < n; k++) hokka_input_trace_event(&ev[k]);

        if (i + 1 == IME_AFTER) {
            static const uint16_t ni[] = { 0x306B };   // 'に'
            HokkaEvent pe;
            hokka_input_preedit_event(ni, 1, 1, &pe);
            hokka_input_trace_event(&pe);
            int m = hokka_win_input_translate(&st, WM_CHAR, 0x306B, 1, 0, 0, 0, ev);
            for (int k = 0; k < m; k++) hokka_input_trace_event(&ev[k]);
            hokka_input_preedit_event(NULL, 0, 0, &pe);
            hokka_input_trace_event(&pe);
        }
    }
    hokka_input_trace_close();

    // 2. Compare with the golden file byte for byte.
    FILE *a = fopen(out_path, "rb");
    FILE *b = fopen(golden, "rb");
    if (!a || !b) {
        fprintf(stderr, "input_trace: missing %s\n", a ? golden : out_path);
        return 2;
    }
    char la[256], lb[256];
    int line = 0;
    for (;;) {
        char *ra = fgets(la, sizeof(la), a);
        char *rb = fgets(lb, sizeof(lb), b);
        line += 1;
        if (!ra && !rb) break;
        if (!ra || !rb || strcmp(la, lb) != 0) {
            fprintf(stderr, "input_trace FAIL at line %d\n  got:  %s  want: %s", line,
                    ra ? la : "<eof>\n", rb ? lb : "<eof>\n");
            return 1;
        }
    }
    printf("input_trace (win32) PASS: %d lines match %s\n", line - 1, golden);
    return 0;
}
