// ============================================================================
// devtools_host.h — the DevTools work every platform host does the same way
// ============================================================================
//
// WHY
//   Saving, overriding and collecting editable files is not window-system
//   work. Written once here, a new host only wires events.
//
// WHAT
//   Apply (Ctrl+S), clear overrides, hand fetched CSS/JS to DevTools, and the
//   explorer's file commands (export, new, import, replace, delete).
//
// WHERE
//   {windows,linux,macos} host ──▶ hokka_devtools_host_*  (this file)
//                                   ──▶ devtools_core.c, net_broker.c
//
// INVARIANTS
//   - Call on the goose_init thread (reads the page's resource list).
//   - Only a file:// page writes to its folder, and only inside it; export
//     alone writes elsewhere (Downloads). Delete moves to .hokka-trash.
//
// MONOGRAPH   [M:Y8]
// ============================================================================

#pragma once

#include <stddef.h>

#include "developer_tools/core.h"

#ifdef __cplusplus
extern "C" {
#endif

// Resolves `href` against `base` into `out`; returns 0 if it cannot.
typedef int (*HokkaDtResolve)(const char *base, const char *href, char *out, size_t cap);

// Saves local files / overrides remote ones. Returns 1 if the page should reload;
// dt->edit_status says what happened either way.
int hokka_devtools_host_apply(HokkaDevTools *dt, const char *page_url);

// Drops every session override. The host reloads afterwards.
void hokka_devtools_host_clear_overrides(HokkaDevTools *dt);

// Gives DevTools the bytes fetched from `url` for a stylesheet (css != 0) or
// script of the current page. The caller only calls this while DevTools is open.
void hokka_devtools_host_note_resource(HokkaDevTools *dt, const char *page_url, int css,
                                       const char *url, const void *data, size_t len,
                                       HokkaDtResolve resolve);

// Runs an explorer command (HOKKA_DT_FILE_* on a HOKKA_DT_TARGET_* of
// devtools_ui.h; `text` is a name or a path). Returns 1 if the page should
// reload; dt->edit_status says what happened.
int hokka_devtools_host_file(HokkaDevTools *dt, const char *page_url, int cmd, int target, int idx,
                             const char *text, HokkaDtResolve resolve);

#ifdef __cplusplus
}
#endif
