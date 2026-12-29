// ============================================================================
// src/browser/ui/ui_document.h — the privileged chrome document beside the page (#197)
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
//   view, turn a hit on the chrome strip into an allowlisted command, and
//   snapshot its Semantic IR for the platform screen-reader bridge. Every call selects the chrome engine and restores the caller's
//   selection before returning.
//
// WHERE
//   windows/main.cpp (later macOS, Linux) ──calls──▶ src/browser/ui/ui_document.c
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
    HOKKA_BROWSER_UI_CMD_NONE = 0,
    HOKKA_BROWSER_UI_CMD_BACK,
    HOKKA_BROWSER_UI_CMD_FORWARD,
    HOKKA_BROWSER_UI_CMD_RELOAD,
    HOKKA_BROWSER_UI_CMD_HOME,
    HOKKA_BROWSER_UI_CMD_MEMORY,            // toggle the memory panel (#198)
    HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND,  // sleep background tabs now (localized)
    // Window shell commands (#148); `arg` is the number after "name:".
    HOKKA_BROWSER_UI_CMD_TAB,               // select tab `arg`
    HOKKA_BROWSER_UI_CMD_NEW_TAB,
    HOKKA_BROWSER_UI_CMD_SETTINGS,          // toggle the settings popover
    HOKKA_BROWSER_UI_CMD_COMMAND,           // toggle the command bar
    HOKKA_BROWSER_UI_CMD_COMMAND_ROW,       // run command-flyout row `arg`
    HOKKA_BROWSER_UI_CMD_MENU,              // run page-menu command `arg`
    HOKKA_BROWSER_UI_CMD_THEME,             // appearance `arg`: -1 system, 0 light, 1 dark
    HOKKA_BROWSER_UI_CMD_SHOW_IR,
    HOKKA_BROWSER_UI_CMD_JS_TOGGLE,
    HOKKA_BROWSER_UI_CMD_DEVTOOLS,
    HOKKA_BROWSER_UI_CMD_INFO_CLOSE,        // dismiss the memory-pressure InfoBar
    HOKKA_BROWSER_UI_CMD_MINIMIZE,
    HOKKA_BROWSER_UI_CMD_MAXIMIZE,
    HOKKA_BROWSER_UI_CMD_CLOSE,
    HOKKA_BROWSER_UI_CMD_LANGUAGE,          // cycle UI language en -> tr -> de (#238)
    HOKKA_BROWSER_UI_CMD_LAST = HOKKA_BROWSER_UI_CMD_LANGUAGE
} HokkaBrowserUiCmd;

// Tab residency as the memory panel shows it (same values as the native UI).
enum { HOKKA_BROWSER_UI_TAB_AWAKE = 0, HOKKA_BROWSER_UI_TAB_ASLEEP = 1, HOKKA_BROWSER_UI_TAB_ONDISK = 2 };

// One tab row of the memory panel. Strings are UTF-8; `reason` may be empty.
typedef struct {
    const char *title;      // title, or host when the title is empty
    const char *reason;     // core sleep reason; "" uses the default text
    uint32_t    mb;         // resident MB, the number the native panel shows
    uint8_t     state;      // HOKKA_BROWSER_UI_TAB_*
    uint8_t     live;       // live connection, kept awake in background
    uint8_t     active;     // the foreground tab
} HokkaBrowserUiMemTab;

// The memory panel's whole input: the same numbers the native panel reads.
typedef struct {
    uint64_t used_bytes;            // process memory
    uint64_t budget_bytes;          // 0 -> 1024 MB
    const HokkaBrowserUiMemTab *tabs;
    int      tab_count;
} HokkaBrowserUiMemView;

// Loads `html` into the chrome engine at width `vw`; returns the strip height
// in logical px, or 0 when nothing rendered.
float hokka_browser_ui_doc_load(const uint8_t *html, size_t len, float vw);

// Re-lays out the chrome document at width `vw`; returns the strip height.
float hokka_browser_ui_doc_relayout(float vw);

// Shows `url` in the chrome's #addr element and re-lays out at `vw`.
void hokka_browser_ui_doc_set_address(const char *url, float vw);

// Maps a hit at chrome coordinates (x, y) to an allowlisted command.
HokkaBrowserUiCmd hokka_browser_ui_doc_command_at(float x, float y);

// Maps a data-hokka-command value ("name" or "name:arg") to a command; unknown
// names are NONE. Only names in the allowlist of chrome_doc.c ever run.
HokkaBrowserUiCmd hokka_browser_ui_cmd_from_name(const uint8_t *name, int64_t len);

// The argument of a "name:arg" command value; -1 when none or malformed.
int32_t hokka_browser_ui_cmd_arg(const uint8_t *value, int64_t len);

// Fills the memory panel from `v`, or empties it when `v` is NULL, then
// re-lays out at `vw`. Returns the new strip height (panel included).
float hokka_browser_ui_doc_show_memory(const HokkaBrowserUiMemView *v, float vw);

#define HOKKA_BROWSER_UI_A11Y_NAME 192

// One Semantic IR node of the chrome document, copied out for a platform
// accessibility bridge (UIA, AX, AT-SPI) so the bridge never calls the core
// off the goose_init thread.
typedef struct {
    char     role[24];     // ARIA role name ("button", "heading", "listitem", ...)
    int32_t  parent;       // index in the same array; -1 for the document node
    float    x, y, w, h;   // chrome document px; w == 0 when it paints nothing
    uint8_t  focusable;
    HokkaBrowserUiCmd cmd;    // allowlisted command of the node or an ancestor
    int32_t  arg;          // its argument ("tab:3" -> 3); -1 when none
    char     name[HOKKA_BROWSER_UI_A11Y_NAME];  // accessible name, UTF-8, may be cut
} HokkaBrowserUiA11yNode;

// Copies up to `cap` chrome Semantic IR nodes into `out`, in tree preorder
// (parents first). Returns the count. Call on the goose_init thread.
int hokka_browser_ui_doc_a11y(HokkaBrowserUiA11yNode *out, int cap);

// Formats bytes the way the native chip and panel do ("46 MB", "3.2 MB", "12 KB").
void hokka_browser_ui_format_mb(uint64_t bytes, char *buf, size_t cap);

#ifdef __cplusplus
}
#endif
