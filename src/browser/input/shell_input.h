// ============================================================================
// src/browser/input/shell_input.h — Shared helpers for the shell input contract (#196)
// ============================================================================
//
// WHY
//   Every shell must turn its native input into the same HokkaEvent stream
//   (host/hokka_platform.h group 2), or Hokka UI would behave differently per
//   OS [M:SHELL_CONTRACT]. The text/IME conversions and the canonical trace that
//   proves "same stream" are written once here instead of once per shell.
//
// WHAT
//   - UTF-8 encoding of one scalar and of UTF-16 preedit strings.
//   - Builders for TEXT and PREEDIT events.
//   - Canonical one-line text form of an event, and a running FNV-1a hash
//     over those lines: the input trace judges/input_trace compares.
//
// WHERE
//   windows/input_win.c, macos/…, linux/… ──calls──▶ this file
//   windows/main.cpp --trace-input <file> ──calls──▶ hokka_input_trace_*
//
// INVARIANTS
//   - Leaf C, no OS headers, never calls Goose [M:Y8].
//   - Caller-owned buffers; no allocation except the trace FILE.
//   - Truncation happens only at a UTF-8 code point boundary.
//
// MONOGRAPH   [M:SHELL_CONTRACT] [M:PORTABILITY] [M:Y8]
// ============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "operating_systems/platform_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

// Writes the UTF-8 form of scalar `cp` into `out` (needs 5 bytes incl. NUL).
// Returns the byte count, 0 for an invalid scalar (surrogate or > U+10FFFF).
size_t hokka_utf8_encode(uint32_t cp, char *out);

// Fills `out` as a TEXT event for scalar `cp` with modifiers `mods`.
// Returns 1, or 0 if `cp` is not a valid scalar.
int hokka_input_text_event(uint32_t cp, uint32_t mods, HokkaEvent *out);

// Fills `out` as a PREEDIT event from `n` UTF-16 units (n = 0 ends the
// composition). `caret` is in UTF-16 units and is converted to code points.
// Unpaired surrogates become U+FFFD. Returns 1.
int hokka_input_preedit_event(const uint16_t *u16, size_t n, size_t caret, HokkaEvent *out);

// Writes the canonical one-line form of `ev` (no newline) into `buf`.
// Returns the length; output is truncated, never overflowed.
size_t hokka_input_format(const HokkaEvent *ev, char *buf, size_t cap);

// Opens a trace file; every later hokka_input_trace_event appends one line.
// Returns 1 on success. A trace already open is closed first.
int hokka_input_trace_open(const char *path);
// Appends `ev` to the open trace and folds it into the running hash.
// Does nothing when no trace is open.
void hokka_input_trace_event(const HokkaEvent *ev);
// Writes the final "hash=…" line, closes the file and returns the hash
// (0 when no trace was open).
uint64_t hokka_input_trace_close(void);
// True while a trace is open (shells skip translation work otherwise).
int hokka_input_trace_active(void);

// FNV-1a 64 of one canonical line, chained from `h` (start with 0).
uint64_t hokka_input_hash_line(uint64_t h, const char *line, size_t len);

#ifdef __cplusplus
}
#endif
