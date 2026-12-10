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
//   text current, fill or close the memory panel (#198) from a plain data
//   view, and turn a hit on the chrome strip into an allowlisted command. Every call selects the chrome engine and restores the caller's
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
    HOKKA_CHROME_CMD_HOME,
    HOKKA_CHROME_CMD_MEMORY,            // toggle the memory panel (#198)
    HOKKA_CHROME_CMD_SLEEP_BACKGROUND   // "Arka plandakileri şimdi uyut"
} HokkaChromeCmd;

// Tab residency as the memory panel shows it (same values as the native UI).
enum { HOKKA_CHROME_TAB_AWAKE = 0, HOKKA_CHROME_TAB_ASLEEP = 1, HOKKA_CHROME_TAB_ONDISK = 2 };

// One tab row of the memory panel. Strings are UTF-8; `reason` may be empty.
typedef struct {
    const char *title;      // title, or host when the title is empty
    const char *reason;     // core sleep reason; "" uses the default text
    uint32_t    mb;         // resident MB, the number the native panel shows
    uint8_t     state;      // HOKKA_CHROME_TAB_*
    uint8_t     live;       // live connection, kept awake in background
    uint8_t     active;     // the foreground tab
} HokkaChromeMemTab;

// The memory panel's whole input: the same numbers the native panel reads.
typedef struct {
    uint64_t used_bytes;            // process memory
    uint64_t budget_bytes;          // 0 -> 1024 MB
    const HokkaChromeMemTab *tabs;
    int      tab_count;
} HokkaChromeMemView;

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

// Fills the memory panel from `v`, or empties it when `v` is NULL, then
// re-lays out at `vw`. Returns the new strip height (panel included).
float hokka_chrome_doc_show_memory(const HokkaChromeMemView *v, float vw);

// Formats bytes the way the native chip and panel do ("46 MB", "3.2 MB", "12 KB").
void hokka_chrome_format_mb(uint64_t bytes, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
