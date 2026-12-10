// ============================================================================
// host/chrome_doc.h — the privileged chrome document beside the page (#197)
// ============================================================================
//
// WHY
//   Hokka UI is one HTML/CSS document rendered on Scene IR [M:HOKKA_UI]. It
//   lives in its own core engine (DOC_CHROME, #206) so a page can never name
//   its nodes, and its commands are honoured only from that engine.
//
// WHAT
//   Load the bundled chrome HTML into the chrome engine, keep its address
//   text current, and turn a hit on the chrome strip into an allowlisted
//   command. Every call selects the chrome engine and restores the caller's
//   selection before returning.
//
// WHERE
//   windows/main.cpp (later macOS, Linux) ──calls──▶ host/chrome_doc.c
//                                                    └──calls──▶ hokka_core.h
//
// INVARIANTS
//   - Chrome HTML comes only from bytes bundled in the binary, never the
//     network; the broker refuses the hokka: scheme [M:I9].
//   - Commands come only from the chrome engine and only from the allowlist.
//   - Pure C over hokka_core.h; no OS headers.
//
// MONOGRAPH   [M:HOKKA_UI] [M:SHELL_CONTRACT] [M:I9] [M:Y8]
// ============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HOKKA_CHROME_CMD_NONE = 0,
    HOKKA_CHROME_CMD_BACK,
    HOKKA_CHROME_CMD_FORWARD,
    HOKKA_CHROME_CMD_RELOAD,
    HOKKA_CHROME_CMD_HOME
} HokkaChromeCmd;

// Loads `html` into the chrome engine at width `vw`; returns the strip height
// in logical px, or 0 when nothing rendered.
float hokka_chrome_doc_load(const uint8_t *html, size_t len, float vw);

// Re-lays out the chrome document at width `vw`; returns the strip height.
float hokka_chrome_doc_relayout(float vw);

// Shows `url` in the chrome's #addr element and re-lays out at `vw`.
void hokka_chrome_doc_set_address(const char *url, float vw);

// Maps a hit at chrome coordinates (x, y) to an allowlisted command.
HokkaChromeCmd hokka_chrome_doc_command_at(float x, float y);

// Maps a data-hokka-cmd value to a command; unknown names are NONE.
HokkaChromeCmd hokka_chrome_cmd_from_name(const uint8_t *name, int64_t len);

#ifdef __cplusplus
}
#endif
