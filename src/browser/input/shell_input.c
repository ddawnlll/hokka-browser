// ============================================================================
// src/browser/input/shell_input.c — Shared text/IME helpers and the canonical input trace
// ============================================================================
//
// WHY
//   One implementation of the conversions every shell needs, and one trace
//   format, so "all shells emit the same input stream" is checkable [#196].
//
// WHAT
//   UTF-8/UTF-16 conversion for TEXT/PREEDIT events, the canonical event
//   line, and an FNV-1a 64 hash chained over trace lines.
//
// WHERE
//   See host/shell_input.h.
//
// INVARIANTS
//   - Leaf C (stdio only for the optional trace file) [M:Y8].
//   - The canonical line format is the judge's contract: changing it changes
//     every golden file under judges/input_trace/ in the same commit.
//
// MONOGRAPH   [M:SHELL_CONTRACT] [M:PORTABILITY] [M:Y8]
// ============================================================================
#define _CRT_SECURE_NO_WARNINGS   // MSVC: plain fopen is the portable choice here
#include "browser/input/shell_input.h"

#include <stdio.h>
#include <string.h>

static FILE *g_trace;           // open trace, or NULL
static uint64_t g_trace_hash;   // FNV-1a 64 chained over written lines

// Writes the UTF-8 form of `cp`; 0 for surrogates and values past U+10FFFF.
size_t hokka_utf8_encode(uint32_t cp, char *out) {
    if (cp >= 0xD800u && cp <= 0xDFFFu) return 0;
    if (cp > 0x10FFFFu) return 0;

    size_t n = 0;
    if (cp < 0x80u) {
        out[n++] = (char)cp;
    } else if (cp < 0x800u) {
        out[n++] = (char)(0xC0u | (cp >> 6));
        out[n++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp < 0x10000u) {
        out[n++] = (char)(0xE0u | (cp >> 12));
        out[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[n++] = (char)(0x80u | (cp & 0x3Fu));
    } else {
        out[n++] = (char)(0xF0u | (cp >> 18));
        out[n++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        out[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[n++] = (char)(0x80u | (cp & 0x3Fu));
    }
    out[n] = '\0';
    return n;
}

// Builds a TEXT event for one committed scalar.
int hokka_input_text_event(uint32_t cp, uint32_t mods, HokkaEvent *out) {
    memset(out, 0, sizeof(*out));
    if (hokka_utf8_encode(cp, out->text) == 0) return 0;
    out->kind = HOKKA_EV_TEXT;
    out->code = cp;
    out->mods = mods;
    return 1;
}

// Builds a PREEDIT event from UTF-16; cuts at a code point when full.
int hokka_input_preedit_event(const uint16_t *u16, size_t n, size_t caret, HokkaEvent *out) {
    memset(out, 0, sizeof(*out));
    out->kind = HOKKA_EV_PREEDIT;

    size_t len = 0;        // UTF-8 bytes written
    uint32_t points = 0;   // code points consumed
    uint32_t caret_cp = 0;
    size_t i = 0;
    while (i < n) {
        // 1. Decode one scalar; an unpaired surrogate becomes U+FFFD.
        uint32_t cp = u16[i];
        size_t units = 1;
        if (cp >= 0xD800u && cp <= 0xDBFFu && i + 1 < n &&
            u16[i + 1] >= 0xDC00u && u16[i + 1] <= 0xDFFFu) {
            cp = 0x10000u + ((cp - 0xD800u) << 10) + (u16[i + 1] - 0xDC00u);
            units = 2;
        } else if (cp >= 0xD800u && cp <= 0xDFFFu) {
            cp = 0xFFFDu;
        }
        if (caret >= i && caret < i + units) caret_cp = points;   // caret inside this scalar

        // 2. Append it only if it fits whole (keep room for the NUL).
        char enc[5];
        size_t k = hokka_utf8_encode(cp, enc);
        if (len + k >= HOKKA_EVENT_TEXT_CAP) break;
        memcpy(out->text + len, enc, k);
        len += k;
        points += 1;
        i += units;
    }
    if (caret >= i) caret_cp = points;   // caret at or past the end (or past the cut)
    out->text[len] = '\0';
    out->code = caret_cp;
    return 1;
}

// Short stable name of an event kind, part of the trace contract.
static const char *event_kind_name(HokkaEventKind k) {
    switch (k) {
        case HOKKA_EV_KEY_DOWN:     return "KEY_DOWN";
        case HOKKA_EV_KEY_UP:       return "KEY_UP";
        case HOKKA_EV_POINTER_MOVE: return "MOVE";
        case HOKKA_EV_POINTER_DOWN: return "DOWN";
        case HOKKA_EV_POINTER_UP:   return "UP";
        case HOKKA_EV_SCROLL:       return "SCROLL";
        case HOKKA_EV_RESIZE:       return "RESIZE";
        case HOKKA_EV_QUIT:         return "QUIT";
        case HOKKA_EV_TEXT:         return "TEXT";
        case HOKKA_EV_PREEDIT:      return "PREEDIT";
        case HOKKA_EV_FOCUS:        return "FOCUS";
        default:                    return "NONE";
    }
}

// Canonical line: kind and only the fields that kind defines.
size_t hokka_input_format(const HokkaEvent *ev, char *buf, size_t cap) {
    const char *name = event_kind_name(ev->kind);
    int n = 0;
    switch (ev->kind) {
        case HOKKA_EV_KEY_DOWN:
        case HOKKA_EV_KEY_UP:
            n = snprintf(buf, cap, "%s hid=0x%02X mods=%u", name, ev->code, ev->mods);
            break;
        case HOKKA_EV_POINTER_MOVE:
        case HOKKA_EV_POINTER_DOWN:
        case HOKKA_EV_POINTER_UP:
            n = snprintf(buf, cap, "%s btn=%u x=%d y=%d mods=%u", name, ev->code, ev->x, ev->y, ev->mods);
            break;
        case HOKKA_EV_SCROLL:
            n = snprintf(buf, cap, "%s dx=%d dy=%d x=%d y=%d mods=%u", name, ev->dx, ev->dy, ev->x, ev->y, ev->mods);
            break;
        case HOKKA_EV_RESIZE:
            n = snprintf(buf, cap, "%s w=%d h=%d", name, ev->x, ev->y);
            break;
        case HOKKA_EV_TEXT:
            n = snprintf(buf, cap, "%s U+%04X \"%s\" mods=%u", name, ev->code, ev->text, ev->mods);
            break;
        case HOKKA_EV_PREEDIT:
            n = snprintf(buf, cap, "%s \"%s\" caret=%u", name, ev->text, ev->code);
            break;
        case HOKKA_EV_FOCUS:
            n = snprintf(buf, cap, "%s %u", name, ev->code);
            break;
        default:
            n = snprintf(buf, cap, "%s", name);
            break;
    }
    if (n < 0) return 0;
    return ((size_t)n < cap) ? (size_t)n : (cap ? cap - 1 : 0);
}

// FNV-1a 64 over `line` plus a '\n', chained from `h` (0 = fresh).
uint64_t hokka_input_hash_line(uint64_t h, const char *line, size_t len) {
    if (h == 0) h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < len; i++) {
        h ^= (uint8_t)line[i];
        h *= 0x100000001b3ULL;
    }
    h ^= (uint8_t)'\n';
    h *= 0x100000001b3ULL;
    return h;
}

// Opens the trace file (binary, so lines are byte-identical on every OS).
int hokka_input_trace_open(const char *path) {
    if (g_trace) hokka_input_trace_close();
    g_trace = fopen(path, "wb");
    g_trace_hash = 0;
    return g_trace != NULL;
}

// Appends one canonical line and folds it into the hash.
void hokka_input_trace_event(const HokkaEvent *ev) {
    if (!g_trace) return;
    char line[160];
    size_t n = hokka_input_format(ev, line, sizeof(line));
    g_trace_hash = hokka_input_hash_line(g_trace_hash, line, n);
    fwrite(line, 1, n, g_trace);
    fputc('\n', g_trace);
}

// Writes the hash line and closes the trace.
uint64_t hokka_input_trace_close(void) {
    if (!g_trace) return 0;
    fprintf(g_trace, "hash=%016llx\n", (unsigned long long)g_trace_hash);
    fclose(g_trace);
    g_trace = NULL;
    return g_trace_hash;
}

// True while a trace is being written.
int hokka_input_trace_active(void) { return g_trace != NULL; }
