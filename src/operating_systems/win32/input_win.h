// ============================================================================
// src/operating_systems/win32/input_win.h — Win32 messages → HokkaEvent (shell input contract)
// ============================================================================
//
// WHY
//   #196: every shell delivers the same HokkaEvent stream. This is the Win32
//   half: a pure translator, testable without a window.
//
// WHAT
//   HokkaWinInput holds the little state Win32 input needs (modifiers held,
//   the AltGr fake-LCtrl hold-back, a pending high surrogate, buttons, last
//   pointer). hokka_win_input_translate() turns one message into 0–2 events.
//
// WHERE
//   windows/main.cpp WndProcs ──calls──▶ hokka_win_input_translate (this)
//   judges/input_trace/input_trace_test.c ──calls──▶ same, with a fixed script
//   IME composition strings are fetched by main.cpp (needs HIMC) and turned
//   into PREEDIT events by host/shell_input.c.
//
// INVARIANTS
//   - Pure: reads only its arguments and `st`; no Win32 calls [M:Y8].
//   - Key codes are HID usages from the scancode (physical key), so a
//     Turkish-Q 'ğ' and a US '[' are the same key; text comes from WM_CHAR.
//   - AltGr is reported as HOKKA_MOD_ALTGR alone; Windows' fake LCtrl that
//     precedes it is never emitted.
//
// MONOGRAPH   [M:SHELL_CONTRACT] [M:PORTABILITY] [M:Y8]
// ============================================================================
#pragma once

#include <stdint.h>

#include "operating_systems/platform_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t mods;            // HOKKA_MOD_* held now
    int lctrl_pending;        // LCtrl down held back: may be AltGr's fake LCtrl
    uint32_t lctrl_time;      // message time of the held-back LCtrl down
    int lctrl_fake;           // AltGr is down: swallow the fake LCtrl's key-up
    int altgr_down;           // right Alt is acting as AltGr
    uint16_t high_surrogate;  // first half of a WM_CHAR surrogate pair, or 0
    uint32_t buttons;         // pointer buttons held (bit 0 L, 1 R, 2 M)
    int32_t last_x, last_y;   // last pointer position, for wheel events
    float scroll_px_per_notch;   // device pixels one wheel notch scrolls
} HokkaWinInput;

// Translates one message. `origin_x/y` is the receiving window's client
// origin inside the main window's client area (0,0 for the main window), so
// all pointer coordinates share one surface. `time_ms` is GetMessageTime().
// Writes up to 2 events into `out`; returns how many.
int hokka_win_input_translate(HokkaWinInput *st, uint32_t msg, uintptr_t wparam,
                              intptr_t lparam, uint32_t time_ms,
                              int32_t origin_x, int32_t origin_y, HokkaEvent out[2]);

// HID usage of a PC set-1 scancode (`extended` = the E0 prefix); 0 if unknown.
uint32_t hokka_win_scancode_to_hid(uint32_t scancode, int extended);

#ifdef __cplusplus
}
#endif
