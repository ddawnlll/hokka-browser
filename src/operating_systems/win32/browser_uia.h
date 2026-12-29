// ============================================================================
// src/operating_systems/win32/browser_uia.h — UI Automation tree for the Hokka UI chrome (#198)
// ============================================================================
//
// WHY
//   Hokka UI surfaces must be read by screen readers through Semantic IR
//   [M:HOKKA_UI] [M:0.5.2§10d]. On Windows that means a UIA provider.
//
// WHAT
//   A UIA fragment root on the canvas HWND whose elements are a snapshot of
//   the chrome document's Semantic IR (src/browser/ui/ui_document.c). Buttons expose the
//   Invoke pattern; invoking posts `invoke_msg` (wParam = HokkaBrowserUiCmd) to
//   the canvas, where the shell runs the allowlisted command.
//
// WHERE
//   windows/main.cpp ──calls──▶ hokka_browser_uia_* (this file)
//   UIA client (Narrator) ──COM──▶ providers ──read──▶ snapshot (never core)
//
// INVARIANTS
//   - Providers never call the Goose core: UIA calls arrive on other threads,
//     and every export runs on the goose_init thread. They read a snapshot
//     under a lock; the shell refreshes it on the UI thread.
//   - Elements of an older snapshot answer UIA_E_ELEMENTNOTAVAILABLE.
//   - Invoke only posts an allowlisted command; it runs on the UI thread.
//
// MONOGRAPH   [M:HOKKA_UI] [M:SHELL_CONTRACT] [M:Y8]
// ============================================================================
#pragma once

#include <windows.h>

#include "browser/ui/ui_document.h"

struct HokkaBrowserUiUia;

// Creates the bridge for `canvas`; Invoke posts `invoke_msg` there.
HokkaBrowserUiUia *hokka_browser_uia_create(HWND canvas, UINT invoke_msg);

// Replaces the snapshot (`n` nodes) and tells UIA clients the tree changed.
// `scale` is physical px per chrome document px.
void hokka_browser_uia_update(HokkaBrowserUiUia *u, const HokkaBrowserUiA11yNode *nodes, int n, float scale);

// Answers WM_GETOBJECT for the UIA root; false when the message is not ours.
bool hokka_browser_uia_get_object(HokkaBrowserUiUia *u, WPARAM wp, LPARAM lp, LRESULT *out);

// Disconnects UIA clients and releases the bridge.
void hokka_browser_uia_destroy(HokkaBrowserUiUia *u);
