// ============================================================================
// src/operating_systems/win32/input_win.c — Win32 messages → HokkaEvent (shell input contract)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see windows/input_win.h.
//
// MONOGRAPH   [M:SHELL_CONTRACT] [M:PORTABILITY] [M:Y8]
// ============================================================================
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <string.h>

#include "input_win.h"
#include "browser/input/shell_input.h"

// HID usages of the modifier keys (USB HID Usage Tables, keyboard page).
#define HID_LCTRL  0xE0u
#define HID_LSHIFT 0xE1u
#define HID_LALT   0xE2u
#define HID_LMETA  0xE3u
#define HID_RCTRL  0xE4u
#define HID_RSHIFT 0xE5u
#define HID_RALT   0xE6u
#define HID_RMETA  0xE7u

// Set-1 scancodes 0x00–0x58 without the E0 prefix → HID usage (0 = none).
static const uint8_t kScanToHid[0x59] = {
    /*00*/ 0x00, 0x29, 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2D, 0x2E, 0x2A, 0x2B,
    /*10*/ 0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13, 0x2F, 0x30, 0x28, 0xE0, 0x04, 0x16,
    /*20*/ 0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x33, 0x34, 0x35, 0xE1, 0x31, 0x1D, 0x1B, 0x06, 0x19,
    /*30*/ 0x05, 0x11, 0x10, 0x36, 0x37, 0x38, 0xE5, 0x55, 0xE2, 0x2C, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E,
    /*40*/ 0x3F, 0x40, 0x41, 0x42, 0x43, 0x53, 0x47, 0x5F, 0x60, 0x61, 0x56, 0x5C, 0x5D, 0x5E, 0x57, 0x59,
    /*50*/ 0x5A, 0x5B, 0x62, 0x63, 0x00, 0x00, 0x64, 0x44, 0x45,
};

// HID usage of a set-1 scancode; E0-prefixed keys have their own table.
uint32_t hokka_win_scancode_to_hid(uint32_t scancode, int extended) {
    if (!extended) {
        return (scancode < sizeof(kScanToHid)) ? kScanToHid[scancode] : 0u;
    }
    switch (scancode) {
        case 0x1C: return 0x58;   // keypad Enter
        case 0x1D: return HID_RCTRL;
        case 0x35: return 0x54;   // keypad /
        case 0x38: return HID_RALT;
        case 0x47: return 0x4A;   // Home
        case 0x48: return 0x52;   // Up
        case 0x49: return 0x4B;   // Page Up
        case 0x4B: return 0x50;   // Left
        case 0x4D: return 0x4F;   // Right
        case 0x4F: return 0x4D;   // End
        case 0x50: return 0x51;   // Down
        case 0x51: return 0x4E;   // Page Down
        case 0x52: return 0x49;   // Insert
        case 0x53: return 0x4C;   // Delete
        case 0x5B: return HID_LMETA;
        case 0x5C: return HID_RMETA;
        case 0x5D: return 0x65;   // Menu / Application
        default:   return 0;
    }
}

// Modifier bit a HID key controls, given whether right Alt is AltGr now.
static uint32_t mod_bit_of(uint32_t hid, int altgr) {
    switch (hid) {
        case HID_LSHIFT: case HID_RSHIFT: return HOKKA_MOD_SHIFT;
        case HID_LCTRL:  case HID_RCTRL:  return HOKKA_MOD_CTRL;
        case HID_LALT:                    return HOKKA_MOD_ALT;
        case HID_RALT:                    return altgr ? HOKKA_MOD_ALTGR : HOKKA_MOD_ALT;
        case HID_LMETA:  case HID_RMETA:  return HOKKA_MOD_META;
        default:                          return 0;
    }
}

// HID usage of a WM_KEY* message's lParam.
static uint32_t hid_of_lparam(intptr_t lparam) {
    uint32_t scan = (uint32_t)((lparam >> 16) & 0xFF);
    int ext = (int)((lparam >> 24) & 1);
    return hokka_win_scancode_to_hid(scan, ext);
}

// Fills a key event and updates the held modifiers.
static void key_event(HokkaWinInput *st, int down, uint32_t hid, HokkaEvent *out) {
    uint32_t bit = mod_bit_of(hid, st->altgr_down);
    if (down) st->mods |= bit;
    else st->mods &= ~bit;
    memset(out, 0, sizeof(*out));
    out->kind = down ? HOKKA_EV_KEY_DOWN : HOKKA_EV_KEY_UP;
    out->code = hid;
    out->mods = st->mods;
}

// Fills a pointer event at client point (x, y).
static void pointer_event(HokkaWinInput *st, HokkaEventKind kind, uint32_t code,
                          int32_t x, int32_t y, HokkaEvent *out) {
    memset(out, 0, sizeof(*out));
    out->kind = kind;
    out->code = code;
    out->x = x;
    out->y = y;
    out->mods = st->mods;
    st->last_x = x;
    st->last_y = y;
}

// Translates a key message; handles the AltGr fake-LCtrl hold-back.
static int translate_key(HokkaWinInput *st, int down, intptr_t lparam,
                         uint32_t time_ms, HokkaEvent out[2]) {
    uint32_t hid = hid_of_lparam(lparam);
    int n = 0;

    // 1. A held-back LCtrl down is AltGr's fake one iff RAlt follows at the
    //    same message time; otherwise it was a real Ctrl press: replay it.
    if (st->lctrl_pending) {
        st->lctrl_pending = 0;
        if (down && hid == HID_RALT && time_ms == st->lctrl_time) {
            st->lctrl_fake = 1;
            st->altgr_down = 1;
        } else {
            key_event(st, 1, HID_LCTRL, &out[n++]);
        }
    }
    if (hid == 0) return n;   // skip: key with no HID usage

    // 2. Hold back a fresh LCtrl down until the next message decides.
    if (down && hid == HID_LCTRL && !(st->mods & HOKKA_MOD_CTRL) && !st->lctrl_fake) {
        st->lctrl_pending = 1;
        st->lctrl_time = time_ms;
        return n;
    }
    // 3. The fake LCtrl's own key-up (and repeats while AltGr is held) vanish.
    if (hid == HID_LCTRL && st->lctrl_fake) {
        if (!down) st->lctrl_fake = 0;
        return n;
    }

    key_event(st, down, hid, &out[n++]);
    if (!down && hid == HID_RALT) st->altgr_down = 0;
    return n;
}

// Translates WM_CHAR; joins surrogate pairs and drops control characters.
static int translate_char(HokkaWinInput *st, uintptr_t wparam, HokkaEvent *out) {
    uint32_t unit = (uint32_t)(wparam & 0xFFFF);
    if (unit >= 0xD800u && unit <= 0xDBFFu) {
        st->high_surrogate = (uint16_t)unit;
        return 0;
    }
    uint32_t cp = unit;
    if (unit >= 0xDC00u && unit <= 0xDFFFu) {
        if (!st->high_surrogate) return 0;   // skip: orphan low surrogate
        cp = 0x10000u + (((uint32_t)st->high_surrogate - 0xD800u) << 10) + (unit - 0xDC00u);
    }
    st->high_surrogate = 0;
    if (cp < 0x20u || cp == 0x7Fu) return 0;   // controls arrive as KEY events
    return hokka_input_text_event(cp, st->mods, out);
}

// Button bits held, from a mouse message's wParam.
static uint32_t buttons_of(uintptr_t wparam) {
    uint32_t b = 0;
    if (wparam & MK_LBUTTON) b |= 1u;
    if (wparam & MK_RBUTTON) b |= 2u;
    if (wparam & MK_MBUTTON) b |= 4u;
    return b;
}

// Translates one non-key message into at most one event.
static int translate_other(HokkaWinInput *st, uint32_t msg, uintptr_t wparam,
                           intptr_t lparam, int32_t origin_x, int32_t origin_y,
                           HokkaEvent *out);

// Translates one message into 0–2 events (see input_win.h).
int hokka_win_input_translate(HokkaWinInput *st, uint32_t msg, uintptr_t wparam,
                              intptr_t lparam, uint32_t time_ms,
                              int32_t origin_x, int32_t origin_y, HokkaEvent out[2]) {
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) return translate_key(st, 1, lparam, time_ms, out);
    if (msg == WM_KEYUP || msg == WM_SYSKEYUP) return translate_key(st, 0, lparam, time_ms, out);

    // Any other input settles a held-back LCtrl as a real Ctrl press first,
    // so Ctrl+click and Ctrl+wheel carry CTRL.
    int n = 0;
    if (st->lctrl_pending) {
        st->lctrl_pending = 0;
        key_event(st, 1, HID_LCTRL, &out[n++]);
    }
    return n + translate_other(st, msg, wparam, lparam, origin_x, origin_y, &out[n]);
}

static int translate_other(HokkaWinInput *st, uint32_t msg, uintptr_t wparam,
                           intptr_t lparam, int32_t origin_x, int32_t origin_y,
                           HokkaEvent *out) {
    int32_t x = (int32_t)(short)LOWORD(lparam) + origin_x;
    int32_t y = (int32_t)(short)HIWORD(lparam) + origin_y;
    float px = (st->scroll_px_per_notch > 0.0f) ? st->scroll_px_per_notch : 1.0f;

    switch (msg) {
        case WM_CHAR:
            return translate_char(st, wparam, out);
        case WM_UNICHAR:
            if (wparam == UNICODE_NOCHAR) return 0;
            return hokka_input_text_event((uint32_t)wparam, st->mods, out);
        case WM_MOUSEMOVE:
            st->buttons = buttons_of(wparam);
            pointer_event(st, HOKKA_EV_POINTER_MOVE, st->buttons, x, y, out);
            return 1;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
            uint32_t b = (msg == WM_LBUTTONDOWN) ? 1u : (msg == WM_RBUTTONDOWN ? 2u : 4u);
            st->buttons |= b;
            pointer_event(st, HOKKA_EV_POINTER_DOWN, b, x, y, out);
            return 1;
        }
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: {
            uint32_t b = (msg == WM_LBUTTONUP) ? 1u : (msg == WM_RBUTTONUP ? 2u : 4u);
            st->buttons &= ~b;
            pointer_event(st, HOKKA_EV_POINTER_UP, b, x, y, out);
            return 1;
        }
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: {
            // Wheel lParam is in screen coordinates: use the last pointer point.
            int delta = (int)(short)HIWORD(wparam);
            memset(out, 0, sizeof(*out));
            out->kind = HOKKA_EV_SCROLL;
            out->x = st->last_x;
            out->y = st->last_y;
            out->mods = st->mods;
            int32_t d = (int32_t)((float)delta * px / (float)WHEEL_DELTA);
            if (msg == WM_MOUSEWHEEL) out->dy = -d;   // wheel down (negative) scrolls content up
            else out->dx = d;                         // tilt right scrolls content left
            return 1;
        }
        case WM_SIZE:
            memset(out, 0, sizeof(*out));
            out->kind = HOKKA_EV_RESIZE;
            out->x = (int32_t)LOWORD(lparam);
            out->y = (int32_t)HIWORD(lparam);
            return 1;
        case WM_SETFOCUS: case WM_KILLFOCUS:
            memset(out, 0, sizeof(*out));
            out->kind = HOKKA_EV_FOCUS;
            out->code = (msg == WM_SETFOCUS) ? 1u : 0u;
            if (msg == WM_KILLFOCUS) {   // keys released elsewhere never reach us
                st->mods = 0;
                st->lctrl_pending = 0;
                st->lctrl_fake = 0;
                st->altgr_down = 0;
            }
            return 1;
        case WM_CLOSE:
            memset(out, 0, sizeof(*out));
            out->kind = HOKKA_EV_QUIT;
            return 1;
        default:
            return 0;
    }
}
