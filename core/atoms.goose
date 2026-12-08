// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Pre-interned well-known HTML/ARIA attribute atom IDs and FNV-1a hashing.

struct StrSpan {
    start: u32 = 0,
    len:   u32 = 0,
}

// Well-known attribute atom IDs seeded at indices 0..WELL_KNOWN_ATOM_COUNT - 1.
const ATTR_ID:               u32 = 0;
const ATTR_CLASS:            u32 = 1;
const ATTR_HREF:             u32 = 2;
const ATTR_SRC:              u32 = 3;
const ATTR_ALT:              u32 = 4;
const ATTR_TITLE:            u32 = 5;
const ATTR_TYPE:             u32 = 6;
const ATTR_NAME:             u32 = 7;
const ATTR_VALUE:            u32 = 8;
const ATTR_PLACEHOLDER:      u32 = 9;
const ATTR_ROLE:             u32 = 10;
const ATTR_HIDDEN:           u32 = 11;
const ATTR_DISABLED:         u32 = 12;
const ATTR_CHECKED:          u32 = 13;
const ATTR_SELECTED:         u32 = 14;
const ATTR_READONLY:         u32 = 15;
const ATTR_REQUIRED:         u32 = 16;
const ATTR_FOR:              u32 = 17;
const ATTR_TABINDEX:         u32 = 18;
const ATTR_STYLE:            u32 = 19;
const ATTR_LANG:             u32 = 20;
const ATTR_DIR:              u32 = 21;
const ATTR_REL:              u32 = 22;
const ATTR_TARGET:           u32 = 23;
const ATTR_ACTION:           u32 = 24;
const ATTR_METHOD:           u32 = 25;
const ATTR_COLSPAN:          u32 = 26;
const ATTR_ROWSPAN:          u32 = 27;
const ATTR_CONTENT:          u32 = 28;
const ATTR_CHARSET:          u32 = 29;
const ATTR_HTTP_EQUIV:       u32 = 30;
const ATTR_ENCODING:         u32 = 31;
const ATTR_ARIA_LABEL:       u32 = 32;
const ATTR_ARIA_LABELLEDBY:  u32 = 33;
const ATTR_ARIA_DESCRIBEDBY: u32 = 34;
const ATTR_ARIA_HIDDEN:      u32 = 35;
const ATTR_ARIA_EXPANDED:    u32 = 36;
const ATTR_ARIA_CHECKED:     u32 = 37;
const ATTR_ARIA_SELECTED:    u32 = 38;
const ATTR_ARIA_DISABLED:    u32 = 39;
const ATTR_ARIA_PRESSED:     u32 = 40;
const ATTR_ARIA_CURRENT:     u32 = 41;
const ATTR_ARIA_LEVEL:       u32 = 42;
const ATTR_ARIA_MODAL:       u32 = 43;
const ATTR_ARIA_LIVE:        u32 = 44;
const ATTR_ARIA_CONTROLS:    u32 = 45;
const ATTR_ARIA_HASPOPUP:    u32 = 46;
const ATTR_ARIA_VALUENOW:    u32 = 47;
const ATTR_ARIA_VALUEMIN:    u32 = 48;
const ATTR_ARIA_VALUEMAX:    u32 = 49;
const ATTR_ARIA_VALUETEXT:   u32 = 50;
const ATTR_OPEN:             u32 = 51;

const WELL_KNOWN_ATOM_COUNT: u32 = 52;

fn fnv1a_bytes(s: const u8[:]) -> u32 {
    var h: u32 = 2166136261;
    for b in s {
        h ^= b;
        h = (h as u64 * 16777619) as! u32;
    }
    return h;
}
