#!/usr/bin/env python3
# ============================================================================
# judges/devtools_judge.py — Cross-platform DevTools architecture & live judge
# ============================================================================
#
# WHY
#   Enforces Hokka's portable DevTools invariants across Windows, macOS, and
#   Linux: OS-header purity in devtools_core/ui, V8 prebuilt pin alignment,
#   citation integrity, shell symbol consistency, and live functional tests
#   [M:I10] [M:Y5] [M:Y8] [M:0.5.2§10b].
#
# WHAT
#   1. Verifies host/devtools_core.{h,c} and host/devtools_ui.{h,c} have ZERO
#      OS-specific #includes and zero link dependency on hokka_v8.h.
#   2. Verifies toolchain/v8-version.txt (v136.0.0), toolchain/SHA256SUMS
#      (all 4 V8 targets + 4 Goose targets), scripts/install-v8.{sh,ps1}, and
#      host/v8-host/Cargo.toml match.
#   3. Runs scripts/check-citations.py.
#   4. Verifies macos/HokkaDevToolsView.m, macos/main.m, and linux/hokka_linux.c
#      reference exact devtools_core.h / devtools_ui.h / hokka_v8.h symbols.
#   5. Runs live functional checks:
#      - build/hokka inspect across all 9 panels (when present)
#      - build/hokka-linux or build/Hokka.exe --smoke-check & --capture-devtools
#        PNG generation (when present)
#      - Fallback C11 compiled unit-test binary against host/devtools_core.c +
#        host/devtools_ui.c using MSVC cl.exe or cc/clang when binaries are not
#        pre-built in the worktree.
#
# MONOGRAPH   [M:I10] [M:Y4] [M:Y5] [M:Y8] [M:M3] [M:0.5.2§10b]
# ============================================================================
import json
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

FORBIDDEN_OS_INCLUDES = (
    "windows.h",
    "winhttp.h",
    "d2d1",
    "dwrite",
    "cocoa",
    "appkit",
    "foundation",
    "coregraphics",
    "coretext",
    "quartzcore",
    "x11/",
    "cairo",
    "unistd.h",
    "pthread.h",
    "mach/",
    "sys/",
    "curl/",
    "hokka_v8.h",
)

EXPECTED_V8_VERSION = "v136.0.0"

EXPECTED_SHA256_FILES = (
    "goose-v2026.5-linux-x64.tar.gz",
    "goose-v2026.5-macos-arm64.tar.gz",
    "goose-v2026.5-macos-x64.tar.gz",
    "goose-v2026.5-windows-x64.zip",
    "rusty_v8_release_x86_64-pc-windows-msvc.lib.gz",
    "librusty_v8_release_aarch64-apple-darwin.a.gz",
    "librusty_v8_release_x86_64-apple-darwin.a.gz",
    "librusty_v8_release_x86_64-unknown-linux-gnu.a.gz",
)

ALL_PANELS = (
    "sayfa",
    "konsol",
    "kod",
    "ag",
    "zaman",
    "bellek",
    "depo",
    "sahne",
    "denetim",
)


def check_no_os_includes() -> None:
    targets = [
        ROOT / "host" / "devtools_core.h",
        ROOT / "host" / "devtools_core.c",
        ROOT / "host" / "devtools_ui.h",
        ROOT / "host" / "devtools_ui.c",
    ]
    inc_re = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.IGNORECASE)
    for path in targets:
        assert path.exists(), f"missing required DevTools C11 file: {path}"
        for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            m = inc_re.match(line)
            if not m:
                continue
            header = m.group(1).lower()
            for bad in FORBIDDEN_OS_INCLUDES:
                assert bad not in header, (
                    f"{path.relative_to(ROOT)}:{lineno}: forbidden OS/V8 include <{m.group(1)}>"
                )
    print("[PASS] D1: Pure C11 purity verified (zero OS/V8 includes in devtools_core/devtools_ui)")


def check_v8_pin_and_installers() -> None:
    v8_ver_path = ROOT / "toolchain" / "v8-version.txt"
    sums_path = ROOT / "toolchain" / "SHA256SUMS"
    cargo_path = ROOT / "host" / "v8-host" / "Cargo.toml"
    sh_path = ROOT / "scripts" / "install-v8.sh"
    ps1_path = ROOT / "scripts" / "install-v8.ps1"
    mk_path = ROOT / "Makefile"

    for p in (v8_ver_path, sums_path, cargo_path, sh_path, ps1_path, mk_path):
        assert p.exists(), f"missing required toolchain file: {p}"

    v8_ver = v8_ver_path.read_text(encoding="utf-8").strip()
    assert v8_ver == EXPECTED_V8_VERSION, f"expected {EXPECTED_V8_VERSION}, got {v8_ver!r}"

    cargo_txt = cargo_path.read_text(encoding="utf-8")
    m = re.search(r'v8\s*=\s*"=([0-9]+\.[0-9]+\.[0-9]+)"', cargo_txt)
    assert m, "host/v8-host/Cargo.toml must pin v8 = \"=<semver>\""
    assert f"v{m.group(1)}" == v8_ver, (
        f"Cargo.toml v8 version v{m.group(1)} != toolchain/v8-version.txt {v8_ver}"
    )

    sums = {}
    for line in sums_path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line:
            continue
        parts = line.split()
        assert len(parts) == 2 and re.fullmatch(r"[0-9a-f]{64}", parts[0]), (
            f"malformed SHA256SUMS line: {line!r}"
        )
        sums[parts[1]] = parts[0]

    for fname in EXPECTED_SHA256_FILES:
        assert fname in sums, f"toolchain/SHA256SUMS missing entry: {fname}"

    for script_path in (sh_path, ps1_path):
        stxt = script_path.read_text(encoding="utf-8")
        for token in ("V8_FROM_SOURCE", "HOKKA_V8_ARCHIVE_OVERRIDE", "HOKKA_V8_PREBUILT_LIB", "v8-version.txt", "SHA256SUMS"):
            assert token in stxt, f"{script_path.name} missing {token}"

    mk_txt = mk_path.read_text(encoding="utf-8")
    assert "install-v8.sh" in mk_txt and "HOKKA_V8_PREBUILT_LIB" in mk_txt, (
        "Makefile v8-lib target must invoke scripts/install-v8.sh and honor HOKKA_V8_PREBUILT_LIB"
    )
    assert "linux-app:" in mk_txt and "devtools_judge.py" in mk_txt, (
        "Makefile must declare linux-app target and run devtools_judge.py in test:"
    )
    print(f"[PASS] D2: V8 pin ({v8_ver}), 8 SHA256SUMS entries, installers, and Makefile verified")


def check_citations() -> None:
    res = subprocess.run(
        [sys.executable, str(ROOT / "scripts" / "check-citations.py")],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
    )
    assert res.returncode == 0, f"check-citations.py failed:\n{res.stdout}\n{res.stderr}"
    print(f"[PASS] D3: {res.stdout.strip()}")


def check_shell_symbol_alignment() -> None:
    dt_core_h = (ROOT / "host" / "devtools_core.h").read_text(encoding="utf-8")
    dt_ui_h = (ROOT / "host" / "devtools_ui.h").read_text(encoding="utf-8")
    v8_h = (ROOT / "host" / "hokka_v8.h").read_text(encoding="utf-8")

    canonical_symbols = (
        "HokkaDevTools",
        "HokkaDevToolsUI",
        "HokkaDevToolsPainter",
        "HokkaDevToolsAction",
        "HOKKA_DT_PANEL_SAYFA",
        "HOKKA_DT_PANEL_DEPO",
        "HOKKA_DT_WIN_SIDE",
        "HOKKA_DT_WIN_WINDOW",
        "HOKKA_DT_WIN_MAX",
        "HOKKA_DT_ACT_COPY_AGENT",
        "HOKKA_DT_ACT_EVAL_CONSOLE",
        "HOKKA_DT_ACT_RECLAIM_MEMORY",
        "HOKKA_DT_ACT_APPLY_ORTAM",
        "hokka_devtools_create",
        "hokka_devtools_destroy",
        "hokka_devtools_set_document_source",
        "hokka_devtools_refresh_from_core",
        "hokka_devtools_record_net_event",
        "hokka_devtools_ingest_v8_console_json",
        "hokka_devtools_ingest_v8_heap_stats",
        "hokka_devtools_ingest_v8_storage_json",
        "hokka_devtools_ui_init",
        "hokka_devtools_ui_render",
        "hokka_devtools_ui_on_click",
        "hokka_devtools_ui_on_mouse_move",
        "hokka_devtools_ui_on_wheel",
        "hokka_devtools_ui_on_key",
        "hokka_devtools_ui_on_char",
    )
    headers_blob = dt_core_h + "\n" + dt_ui_h
    for sym in canonical_symbols:
        assert sym in headers_blob, f"canonical header missing expected symbol {sym}"

    v8_symbols = (
        "hokka_v8_console_json",
        "hokka_v8_console_clear",
        "hokka_v8_eval_console",
        "hokka_v8_heap_stats",
        "hokka_v8_low_memory_notification",
        "hokka_v8_storage_json",
    )
    for sym in v8_symbols:
        assert sym in v8_h, f"host/hokka_v8.h missing expected symbol {sym}"

    stale_patterns = (
        r"\bHOKKA_DEVTOOLS_PANEL_",
        r"\bHokkaDevToolsState\b",
        r"\bhokka_dt_create\b",
        r"\bhokka_devtools_render\(",
        r"\bst\.(?:layout_us|css_compute_us|html_parse_us)\b",
    )

    macos_view = (ROOT / "macos" / "HokkaDevToolsView.m").read_text(encoding="utf-8")
    macos_main = (ROOT / "macos" / "main.m").read_text(encoding="utf-8")
    linux_c = (ROOT / "linux" / "hokka_linux.c").read_text(encoding="utf-8")
    macos_sh = (ROOT / "macos" / "build-macos-app.sh").read_text(encoding="utf-8")
    linux_sh = (ROOT / "linux" / "build-linux-app.sh").read_text(encoding="utf-8")

    for name, txt in (
        ("macos/HokkaDevToolsView.m", macos_view),
        ("macos/main.m", macos_main),
        ("linux/hokka_linux.c", linux_c),
    ):
        for pat in stale_patterns:
            assert not re.search(pat, txt), f"{name} contains stale symbol matching {pat}"

    for sym in (
        "HokkaDevToolsPainter",
        "hokka_devtools_ui_render",
        "hokka_devtools_ui_on_click",
        "hokka_devtools_ui_on_mouse_move",
        "hokka_devtools_ui_on_wheel",
        "hokka_devtools_ui_on_key",
        "hokka_devtools_ui_on_char",
    ):
        assert sym in macos_view, f"macos/HokkaDevToolsView.m missing {sym}"
        assert sym in linux_c, f"linux/hokka_linux.c missing {sym}"

    macos_combined = macos_view + "\n" + macos_main
    for sym in (
        "hokka_net_set_observer",
        "hokka_devtools_record_net_event",
        "hokka_devtools_set_document_source",
        "hokka_paint_visible_scene_ex",
        "hokka_devtools_ingest_v8_console_json",
        "hokka_devtools_ingest_v8_heap_stats",
        "hokka_devtools_ingest_v8_storage_json",
        "hokka_js_eval_console",
        "hokka_js_low_memory_notification",
        "hokka_js_console_clear",
        "HOKKA_DT_WIN_SIDE",
        "HOKKA_DT_WIN_WINDOW",
        "HOKKA_DT_WIN_MAX",
        "HOKKA_DT_ACT_COPY_AGENT",
        "HOKKA_DT_ACT_EVAL_CONSOLE",
        "HOKKA_DT_ACT_RECLAIM_MEMORY",
        "HOKKA_DT_ACT_APPLY_ORTAM",
    ):
        assert sym in macos_combined, f"macOS shell missing {sym}"
        assert sym in linux_c, f"Linux shell missing {sym}"

    assert "devtools_core.c" in macos_sh and "devtools_ui.c" in macos_sh and "HokkaDevToolsView.m" in macos_sh
    assert "hokka_linux.c" in linux_sh and "devtools_core.c" in linux_sh and "devtools_ui.c" in linux_sh
    print("[PASS] D4: macOS and Linux shell symbol alignment verified")


def _find_msvc_vcvars() -> Path | None:
    vswhere_candidates = [
        Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
        / "Microsoft Visual Studio" / "Installer" / "vswhere.exe",
        Path(os.environ.get("ProgramFiles", r"C:\Program Files"))
        / "Microsoft Visual Studio" / "Installer" / "vswhere.exe",
    ]
    for vsw in vswhere_candidates:
        if vsw.is_file():
            res = subprocess.run(
                [
                    str(vsw),
                    "-latest",
                    "-products", "*",
                    "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                    "-property", "installationPath",
                ],
                capture_output=True,
                text=True,
            )
            inst = res.stdout.strip().splitlines()[0] if res.stdout.strip() else ""
            if inst:
                cand = Path(inst) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
                if cand.is_file():
                    return cand
    # Direct fallback for standard BuildTools layout.
    for edition in ("BuildTools", "Community", "Professional", "Enterprise"):
        cand = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022") / edition / "VC" / "Auxiliary" / "Build" / "vcvars64.bat"
        if cand.is_file():
            return cand
    return None


def _run_c11_unit_test_fallback() -> None:
    harness = r"""
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#include "devtools_core.h"
#include "devtools_ui.h"
#include "devtools_host.h"
#include "page_menu.h"
#include "net_broker.h"
#include <stdlib.h>

/* Minimal leaf stubs for Goose core + net_broker when hokka_core.lib is not built yet. */
static const uint8_t g_empty[1] = {0};
void goose_init(int argc, char **argv) { (void)argc; (void)argv; }
void goose_exit(void) {}
uint32_t hokka_dom_node_count(void) { return 4; }
uint32_t hokka_doc_current(void) { return 0; }   /* page document; scene_painter.c guard (#197) */
const uint8_t *hokka_dom_dump(int64_t *out_len) {
    static const char *d = "#document\n  <html>\n    <body>\n      <h1>Hello</h1>\n";
    if (out_len) *out_len = (int64_t)strlen(d);
    return (const uint8_t *)d;
}
uint64_t hokka_dom_doc_root(void) { return 0; }
const uint8_t *hokka_dom_tag_name(uint64_t h, int64_t *out_len) { (void)h; if (out_len) *out_len = 0; return g_empty; }
/* handle 100 is an <img src="pic.png">; everything else has no attributes */
uint64_t hokka_dom_node_info(uint64_t h, uint32_t op) { return h == 100 && op == 6 ? 1 : 0; }
const uint8_t *hokka_dom_attr_at(uint32_t op, uint64_t h, uint32_t idx, int64_t *out_len) {
    const char *v = h == 100 && idx == 0 ? (op == 0 ? "src" : "pic.png") : "";
    if (out_len) *out_len = (int64_t)strlen(v);
    return (const uint8_t *)v;
}
HokkaFetchResult hokka_net_fetch(const char *url, HokkaNetPolicy policy, const volatile int *cancel_flag) {
    HokkaFetchResult r; (void)url; (void)policy; (void)cancel_flag; memset(&r, 0, sizeof(r)); return r;
}
void hokka_net_free(HokkaFetchResult *res) { (void)res; }
const uint8_t *hokka_dom_data_op(uint32_t op, uint64_t h, sl_u8 data, int64_t *out_len) {
    (void)op; (void)h; (void)data; if (out_len) *out_len = 0; return g_empty;
}
uint32_t hokka_canvas_bg_color(void) { return 0xFFFFFFFFu; }
uint32_t hokka_font_face_count(void) { return 0; }
static int g_inspect = 0;   /* 1: three boxes laid out for the element-inspection test */
uint32_t hokka_scene_count(void) { return g_inspect ? 3 : 2; }
SceneItem_g hokka_scene_item(uint32_t idx) {
    SceneItem_g it;
    memset(&it, 0, sizeof(it));
    if (g_inspect) {
        static const float r[3][4] = { {0, 0, 400, 300}, {10, 10, 100, 20}, {10, 40, 50, 10} };
        static const uint32_t slot[3] = { 2, 3, 5 };
        it.kind_g = idx == 2 ? 2 : 1;
        it.x_g = r[idx][0]; it.y_g = r[idx][1]; it.w_g = r[idx][2]; it.h_g = r[idx][3];
        it.clip_w_g = -1.0f; it.clip_h_g = -1.0f;
        it.dom_slot_g = slot[idx];
        return it;
    }
    it.kind_g = (idx == 0) ? 1 : 2;
    it.x_g = 16.0f; it.y_g = 24.0f; it.w_g = 240.0f; it.h_g = 32.0f;
    it.clip_w_g = -1.0f; it.clip_h_g = -1.0f;
    it.color_g = (idx == 0) ? 0xFFFFFFFFu : 0xFF16191Du;
    it.font_size_g = 24.0f;
    return it;
}
const uint8_t *hokka_scene_text(uint32_t idx, int64_t *out_len) {
    const char *t = (idx == 1) ? "Hello" : "";
    if (out_len) *out_len = (int64_t)strlen(t);
    return (const uint8_t *)t;
}
const uint8_t *hokka_scene_font_family(uint32_t idx, int64_t *out_len) {
    (void)idx;
    const char *f = "sans-serif";
    if (out_len) *out_len = (int64_t)strlen(f);
    return (const uint8_t *)f;
}
uint32_t hokka_semantic_count(void) { return 1; }
const uint8_t *hokka_semantic_json(int64_t *out_len) {
    static const char *j = "{\"document\":{\"title\":\"Judge\"},\"nodes\":[{\"role\":\"heading\",\"level\":1,\"name\":\"Hello\"}]}";
    if (out_len) *out_len = (int64_t)strlen(j);
    return (const uint8_t *)j;
}
const uint8_t *hokka_doc_title(int64_t *out_len) {
    static const char *t = "Judge";
    if (out_len) *out_len = (int64_t)strlen(t);
    return (const uint8_t *)t;
}
uint32_t hokka_script_count(void) { return 1; }
const uint8_t *hokka_script_src(uint32_t idx, int64_t *out_len) {
    (void)idx; if (out_len) *out_len = 0; return g_empty;
}
const uint8_t *hokka_script_code(uint32_t idx, int64_t *out_len) {
    (void)idx;
    static const char *c = "console.log('ok');";
    if (out_len) *out_len = (int64_t)strlen(c);
    return (const uint8_t *)c;
}
static uint32_t g_css_count = 0;
uint32_t hokka_ext_css_count(void) { return g_css_count; }
const uint8_t *hokka_ext_css_href(uint32_t idx, int64_t *out_len) {
    (void)idx; if (out_len) *out_len = g_css_count ? 8 : 0; return (const uint8_t *)"site.css";
}
static char g_override_url[512];
static int g_override_calls = 0;
int hokka_net_set_override(const char *url, const void *data, size_t len) {
    (void)data; (void)len;
    g_override_calls = url ? g_override_calls + 1 : 0;
    snprintf(g_override_url, sizeof(g_override_url), "%s", url ? url : "");
    return 1;
}
uint32_t hokka_image_count(void) { return 0; }
const uint8_t *hokka_image_src(uint32_t idx, int64_t *out_len) {
    (void)idx; if (out_len) *out_len = 0; return g_empty;
}
uint64_t hokka_ledger_total_bytes(void) { return 1048576ULL; }
const uint8_t *hokka_ledger_json(int64_t *out_len) {
    static const char *l = "{\"total_bytes\":1048576,\"dom_bytes\":32768,\"scene_bytes\":65536,\"image_bytes\":0,\"script_bytes\":4096}";
    if (out_len) *out_len = (int64_t)strlen(l);
    return (const uint8_t *)l;
}
size_t hokka_image_total_bytes(void) { return 0; }
gs_u32 hokka_selection_rect_count(void) { return 0; }
SelRect_g hokka_selection_rect(gs_u32 i) { SelRect_g r; (void)i; memset(&r, 0, sizeof(r)); return r; }
const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h) {
    (void)img_id; if (out_w) *out_w = 0; if (out_h) *out_h = 0; return NULL;
}
void hokka_net_set_throttle_ms(uint32_t added_latency_ms, int offline) {
    (void)added_latency_ms; (void)offline;
}

typedef struct { int draw_calls; int text_calls; int icon_calls; } StubPainterCtx;
static void st_fill_rect(void *c, float x, float y, float w, float h, uint32_t a) {
    (void)x;(void)y;(void)w;(void)h;(void)a; ((StubPainterCtx *)c)->draw_calls++;
}
static void st_fill_rr(void *c, float x, float y, float w, float h, float r, uint32_t a) {
    (void)x;(void)y;(void)w;(void)h;(void)r;(void)a; ((StubPainterCtx *)c)->draw_calls++;
}
static void st_stroke_rr(void *c, float x, float y, float w, float h, float r, float sw, uint32_t a) {
    (void)x;(void)y;(void)w;(void)h;(void)r;(void)sw;(void)a; ((StubPainterCtx *)c)->draw_calls++;
}
static void st_line(void *c, float x1, float y1, float x2, float y2, float sw, uint32_t a) {
    (void)x1;(void)y1;(void)x2;(void)y2;(void)sw;(void)a; ((StubPainterCtx *)c)->draw_calls++;
}
static void st_text(void *c, float x, float y, float w, float h, const char *u, size_t l, float s, int wt, int m, uint32_t a) {
    (void)x;(void)y;(void)w;(void)h;(void)u;(void)l;(void)s;(void)wt;(void)m;(void)a;
    ((StubPainterCtx *)c)->draw_calls++; ((StubPainterCtx *)c)->text_calls++;
}
static float st_measure(void *c, const char *u, size_t l, float s, int wt, int m) {
    (void)c;(void)u;(void)wt; return (float)l * s * (m ? 0.6f : 0.54f);
}
static void st_push(void *c, float x, float y, float w, float h) { (void)c;(void)x;(void)y;(void)w;(void)h; }
static void st_pop(void *c) { (void)c; }
static void st_icon(void *c, HokkaDevToolsPanel p, float x, float y, float s, uint32_t a) {
    (void)p;(void)x;(void)y;(void)s;(void)a; ((StubPainterCtx *)c)->icon_calls++;
}

// Preserve absolute file URLs; resolve sibling names next to the test page.
static int t_resolve(const char *base, const char *href, char *out, size_t cap) {
    if (strncmp(href, "file://", 7) == 0) {
        if (strlen(href) >= cap) return 0;
        strcpy(out, href);
        return 1;
    }
    const char *slash = strrchr(base, '/');
    if (!slash) return 0;
    snprintf(out, cap, "%.*s%s", (int)(slash - base + 1), base, href);
    return 1;
}

static int t_source(const HokkaDevTools *dt, const char *name) {
    for (uint32_t i = 0; i < dt->source_count; i++) if (strcmp(dt->sources[i].name, name) == 0) return (int)i;
    return -1;
}

static int t_file_is(const char *path, const char *want) {
    char got[512] = {0};
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(got, 1, sizeof(got) - 1, f);
    fclose(f);
    got[n] = '\0';
    return strcmp(got, want) == 0;
}

// Identical inline blocks, external files, local save vs remote override.
static void test_apply(void) {
    HokkaDevTools *dt = hokka_devtools_create();
    const char *doc = "<style>a{}</style><style>a{}</style><link rel=stylesheet href=site.css>";
    g_css_count = 1;

    // A remote page never touches the disk: both edits become overrides.
    const char *remote = "https://example.com/page.html";
    hokka_devtools_set_document_source(dt, NULL, remote, doc, strlen(doc));
    hokka_devtools_host_note_resource(dt, remote, 1, "https://example.com/site.css", "p{}", 3, t_resolve);
    hokka_devtools_refresh_from_core(dt, remote, 1, 0);
    int ext = t_source(dt, "site.css");
    assert(ext >= 0);
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, ext);
    assert(eb && hokka_devtools_edit_replace(eb, 0, 1, "q", 1));
    assert(hokka_devtools_host_apply(dt, remote) == 1);
    assert(g_override_calls == 1 && strcmp(g_override_url, "https://example.com/site.css") == 0);
    assert(dt->override_count == 1 && hokka_devtools_dirty_count(dt) == 0);
    hokka_devtools_host_clear_overrides(dt);
    assert(dt->override_count == 0 && g_override_calls == 0);

    // A local page writes its files; editing the second of two identical <style> blocks leaves the first.
    const char *local = "__TMPURI__/page.html";
    hokka_devtools_reset_document(dt, local, 1);
    hokka_devtools_set_document_source(dt, NULL, local, doc, strlen(doc));
    hokka_devtools_host_note_resource(dt, local, 1, "__TMPURI__/site.css", "p{}", 3, t_resolve);
    hokka_devtools_refresh_from_core(dt, local, 1, 0);
    int second = t_source(dt, "inline-style-2.css");
    assert(second >= 0);
    eb = hokka_devtools_edit_open(dt, second);
    assert(eb && hokka_devtools_edit_replace(eb, 0, 1, "c", 1));
    eb = hokka_devtools_edit_open(dt, t_source(dt, "site.css"));
    assert(eb && hokka_devtools_edit_replace(eb, 0, 1, "q", 1));
    assert(hokka_devtools_host_apply(dt, local) == 1 && g_override_calls == 0);
    assert(t_file_is("__TMPDIR__/page.html", "<style>a{}</style><style>c{}</style><link rel=stylesheet href=site.css>"));
    assert(t_file_is("__TMPDIR__/site.css", "q{}"));

    g_css_count = 0;
    hokka_devtools_destroy(dt);
}

// Indent, find/replace, sideways scroll, tree resize, storage delete.
static void test_editor_tools(const HokkaDevToolsPainter *painter) {
    HokkaDevTools *dt = hokka_devtools_create();
    static char doc[600];
    snprintf(doc, sizeof(doc), "<style>aa\nbb aa\n%0400d</style>", 7);
    hokka_devtools_set_document_source(dt, NULL, "https://example.com/", doc, strlen(doc));
    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    ui.panel = HOKKA_DT_PANEL_KOD;
    ui.code_focused = 1;
    dt->selected_source_idx = t_source(dt, "inline-style.css");
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, dt->selected_source_idx);
    assert(eb);

    eb->anchor = 0; eb->caret = 6;                                  // two lines selected
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_TAB, 0);
    assert(strncmp(eb->text, "  aa\n  bb aa\n", 13) == 0);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_TAB, HOKKA_DT_MOD_SHIFT);
    assert(strncmp(eb->text, "aa\nbb aa\n", 9) == 0);

    eb->anchor = eb->caret = 0;
    hokka_devtools_ui_on_key(&ui, dt, 'H', HOKKA_DT_MOD_CTRL);
    hokka_devtools_ui_on_char(&ui, dt, 'A');                        // case-insensitive, selects at once
    hokka_devtools_ui_on_char(&ui, dt, 'a');
    assert(ui.find_open && eb->anchor == 0 && eb->caret == 2);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_RETURN, 0);
    assert(eb->anchor == 6 && eb->caret == 8);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_TAB, 0);
    hokka_devtools_ui_on_char(&ui, dt, 'z');
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_RETURN, HOKKA_DT_MOD_CTRL);
    assert(strncmp(eb->text, "z\nbb z\n", 7) == 0);
    hokka_devtools_ui_on_key(&ui, dt, 'Z', HOKKA_DT_MOD_CTRL);      // replace-all is one undo step
    assert(strncmp(eb->text, "aa\nbb aa\n", 9) == 0);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_ESCAPE, 0);
    assert(!ui.find_open);

    hokka_devtools_ui_render(&ui, dt, painter, 1280.0f, 800.0f, 0);
    assert(ui.code_max_x > 0.0f);
    assert(hokka_devtools_ui_on_hwheel(&ui, ui.ws_right + 20.0f, 100.0f, 99999.0f) == 1 && ui.scroll_x == ui.code_max_x);

    float edge = ui.ws_right;
    assert(hokka_devtools_ui_on_press(&ui, dt, edge - 3.0f, 300.0f, 0, 1) == 1);
    assert(hokka_devtools_ui_on_drag(&ui, dt, edge + 60.0f, 300.0f) == 1);
    hokka_devtools_ui_on_click(&ui, dt, edge + 60.0f, 300.0f);
    hokka_devtools_ui_render(&ui, dt, painter, 1280.0f, 800.0f, 0);
    assert(ui.ws_right > edge + 30.0f);

    // A storage key full of quotes stays one JS string.
    const char *sjs = "{\"cookies\":[],\"localStorage\":[{\"key\":\"a\\\"b\",\"value\":\"v\"}],\"sessionStorage\":[]}";
    hokka_devtools_ingest_v8_storage_json(dt, sjs, strlen(sjs));
    ui.panel = HOKKA_DT_PANEL_DEPO;
    dt->depo_category = 1;                                          // localStorage
    ui.code_focused = 0;
    int found = 0;
    for (uint32_t i = 0; !found && i < 400; i++) {
        dt->depo_category = 1;                                       // a probed tree row may switch it
        hokka_devtools_ui_render(&ui, dt, painter, 1280.0f, 800.0f, 0);
        if (i >= ui.hit_count) break;
        float x = ui.hits[i].x + ui.hits[i].w * 0.5f, y = ui.hits[i].y + ui.hits[i].h * 0.5f;
        HokkaDevToolsUI probe = ui;                                  // a click must not disturb the next one
        HokkaDevToolsAction act = hokka_devtools_ui_on_click(&probe, dt, x, y);
        found = act.kind == HOKKA_DT_ACT_EVAL_CONSOLE && strcmp(act.text, "localStorage.removeItem(\"a\\\"b\")") == 0;
    }
    assert(found);
    hokka_devtools_destroy(dt);
}

// html > body > (h1#t, div > "x")
static void t_dom(HokkaDevTools *dt) {
    static const char *const tag[5] = { "html", "body", "h1", "div", "#text" };
    static const int parent[5] = { -1, 0, 1, 1, 3 };
    free(dt->dom_nodes);
    dt->dom_nodes = (HokkaDtDomNode *)calloc(5, sizeof(HokkaDtDomNode));
    dt->dom_count = dt->dom_cap = 5;
    for (int i = 0; i < 5; i++) {
        HokkaDtDomNode *n = &dt->dom_nodes[i];
        n->kind = i == 4 ? 2 : 1;
        n->slot_id = (uint32_t)i + 1;
        n->parent_idx = parent[i];
        n->depth = (uint16_t)(i == 0 ? 1 : dt->dom_nodes[parent[i]].depth + 1);
        snprintf(n->tag, sizeof(n->tag), "%s", tag[i]);
    }
    snprintf(dt->dom_nodes[2].id_attr, sizeof(dt->dom_nodes[2].id_attr), "t");
}

// The right-click menu: entries per target, hit-testing, safe file names.
static void test_page_menu(void) {
    HokkaPageMenuItem it[HOKKA_PAGE_MENU_MAX];
    HokkaPageContext page = {0, 0, 0, 0, 1};
    int n = hokka_page_menu_build(&page, it, HOKKA_PAGE_MENU_MAX);
    assert(it[0].cmd == HOKKA_PM_BACK && !it[0].enabled && it[1].cmd == HOKKA_PM_FORWARD && it[1].enabled);
    assert(hokka_page_menu_hit(it, n, 10.0f, 10.0f) == -1);        // Back is grey
    assert(hokka_page_menu_hit(it, n, 10.0f, 40.0f) == 1);
    assert(hokka_page_menu_hit(it, n, -1.0f, 40.0f) == -1);
    assert(hokka_page_menu_hit(it, n, 10.0f, hokka_page_menu_height(it, n) + 1.0f) == -1);
    HokkaPageContext all = {1, 1, 1, 1, 1};
    n = hokka_page_menu_build(&all, it, HOKKA_PAGE_MENU_MAX);
    assert(n < HOKKA_PAGE_MENU_MAX && it[0].cmd == HOKKA_PM_LINK_NEW_TAB && it[n - 2].cmd == HOKKA_PM_INSPECT);
    for (int i = 0; i < n; i++) assert(it[i].cmd != HOKKA_PM_SAVE_PAGE);

    char name[160];
    hokka_page_save_name("https://a.example/b/rapor.pdf?x=1#y", 0, name, sizeof(name));
    assert(strcmp(name, "rapor.pdf") == 0);
    hokka_page_save_name("https://a.example", 1, name, sizeof(name));
    assert(strcmp(name, "page.html") == 0);  // fallback name follows the active locale (#238, en default here)
    hokka_page_save_name("https://a.example/yazi", 1, name, sizeof(name));
    assert(strcmp(name, "yazi.html") == 0);
    hokka_page_save_name("https://a.example/..%2f..%2fx", 0, name, sizeof(name));
    assert(name[0] != '.' && !strchr(name, '/') && !strchr(name, '%'));
    hokka_page_save_name("https://a.example/a%20b.png", 0, name, sizeof(name));
    assert(strcmp(name, "a b.png") == 0);
    hokka_page_save_name("file:///C:/d/a<b>.png", 0, name, sizeof(name));
    assert(strcmp(name, "a_b_.png") == 0);

    // A remote page must not copy a local file out.
    assert(hokka_page_save("https://a.example/", "file:///etc/passwd", "x") == 0);
}

// Page point <-> element <-> source position, the picker, and the highlight.
static void test_inspect(void) {
    HokkaDevTools *dt = hokka_devtools_create();
    t_dom(dt);
    g_inspect = 1;
    assert(hokka_devtools_node_at(dt, 15, 15) == 2);
    assert(hokka_devtools_node_at(dt, 15, 45) == 3);              // text belongs to its element
    assert(hokka_devtools_node_at(dt, 300, 200) == 1);
    assert(hokka_devtools_node_at(dt, 900, 900) == -1);
    float box[4];
    assert(hokka_devtools_node_box(dt, 3, box) && box[1] == 40.0f && box[2] == 50.0f);
    assert(hokka_devtools_node_box(dt, 0, box) && box[2] == 400.0f && box[3] == 300.0f);

    const char *src = "<body><!-- <div> --><h1 id=\"t\">Hi</h1> <br><div>x</div></body>";
    #define AT(s) hokka_devtools_node_for_source(dt, src, strlen(src), (size_t)(strstr(src, s) - src))
    assert(AT("Hi") == 2 && AT("<h1") == 2 && AT("</h1>") == 2);
    assert(AT(">x<") == 3 && AT("x</div>") == 3);
    assert(AT(" <br>") == 1 && AT("--><h1") == 1);                // whitespace and comments: the parent
    #undef AT

    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    ui.pick_mode = 1;
    assert(hokka_devtools_ui_pick_move(&ui, dt, 15, 15) == 1);
    assert(hokka_devtools_ui_sync_highlight(&ui, dt, 1) == 1 && ui.hl_box[2] == 100.0f);
    assert(hokka_devtools_ui_sync_highlight(&ui, dt, 1) == 0);    // nothing moved: no repaint
    HokkaDevToolsAction act = hokka_devtools_ui_pick_click(&ui, dt, 15, 45);
    assert(act.kind == HOKKA_DT_ACT_REDRAW && !ui.pick_mode);
    assert(ui.panel == HOKKA_DT_PANEL_SAYFA && dt->selected_dom_idx == 3);
    assert(ui.scroll_left == 0.0f);                               // never drawn: rows stay in view
    assert(hokka_devtools_ui_sync_highlight(&ui, dt, 1) == 1 && ui.hl_box[2] == 0.0f);
    g_inspect = 0;
    hokka_devtools_destroy(dt);
}

// Every divider drags: detail column, console dock, the side panel itself.
static void test_resize(const HokkaDevToolsPainter *painter) {
    HokkaDevTools *dt = hokka_devtools_create();
    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    ui.panel = HOKKA_DT_PANEL_DENETIM;
    ui.window_mode = HOKKA_DT_WIN_SIDE;
    ui.dock_open = 1;
    hokka_devtools_ui_render(&ui, dt, painter, 900.0f, 700.0f, 0);

    float det = ui.det_cur_w, edge = ui.split_x;
    hokka_devtools_ui_on_mouse_move(&ui, edge, 200.0f);
    assert(det > 0.0f && hokka_devtools_ui_cursor(&ui) == HOKKA_DT_CURSOR_COL);
    assert(hokka_devtools_ui_on_press(&ui, dt, edge, 200.0f, 0, 1) == 1);
    assert(hokka_devtools_ui_on_drag(&ui, dt, edge - 60.0f, 200.0f) == 1);
    hokka_devtools_ui_on_click(&ui, dt, edge - 60.0f, 200.0f);
    hokka_devtools_ui_render(&ui, dt, painter, 900.0f, 700.0f, 0);
    assert(ui.det_cur_w == det + 60.0f);

    float dock = ui.dock_cur_h, top = 700.0f - 24.0f - dock;      // 24: status bar
    for (float y = top - 12.0f; y < top + 12.0f; y += 1.0f) {
        hokka_devtools_ui_on_mouse_move(&ui, 300.0f, y);
        if (hokka_devtools_ui_cursor(&ui) == HOKKA_DT_CURSOR_ROW) { top = y; break; }
    }
    assert(hokka_devtools_ui_cursor(&ui) == HOKKA_DT_CURSOR_ROW);
    assert(hokka_devtools_ui_on_press(&ui, dt, 300.0f, top, 0, 1) == 1);
    hokka_devtools_ui_on_drag(&ui, dt, 300.0f, top - 80.0f);
    hokka_devtools_ui_on_click(&ui, dt, 300.0f, top - 80.0f);
    hokka_devtools_ui_render(&ui, dt, painter, 900.0f, 700.0f, 0);
    assert(ui.dock_cur_h == dock + 80.0f);

    float side = hokka_devtools_ui_side_width(&ui, 1600.0f);
    assert(hokka_devtools_ui_on_press(&ui, dt, 2.0f, 300.0f, 0, 1) == 1);
    assert(hokka_devtools_ui_on_drag(&ui, dt, 102.0f, 300.0f) == 2);          // host must relayout
    assert(hokka_devtools_ui_side_width(&ui, 1600.0f) == side - 100.0f);
    assert(hokka_devtools_ui_side_width(&ui, 700.0f) == 380.0f);              // the page keeps 320
    hokka_devtools_destroy(dt);
}

static void t_write(const char *path, const char *text) {
    FILE *f = fopen(path, "wb");
    assert(f);
    fputs(text, f);
    fclose(f);
}

static int t_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

static const char *const T_PAGE = "<html><body><h1 id=\"t\">Hi</h1><div>x</div></body></html>";

static HokkaDevTools *t_page(const char *url, const char *html) {
    HokkaDevTools *dt = hokka_devtools_create();
    hokka_devtools_set_document_source(dt, NULL, url, html, strlen(html));
    hokka_devtools_refresh_from_core(dt, url, 1, 0);
    t_dom(dt);
    return dt;
}

static const char *t_doc_text(const HokkaDevTools *dt) {
    return hokka_devtools_source_text(dt, hokka_devtools_doc_source(dt), NULL, NULL);
}

// Editing the element tree rewrites exactly that element in the HTML.
static void test_element_edit(void) {
    HokkaDevTools *dt = t_page("https://example.com/", T_PAGE);
    static const struct { int node, op; const char *text, *want; } cases[] = {
        { 2, HOKKA_DT_ELEM_SET_TAG, "<h2 id=\"t\" class=\"a\">", "<html><body><h2 id=\"t\" class=\"a\">Hi</h2><div>x</div></body></html>" },
        { 4, HOKKA_DT_ELEM_SET_TEXT, "a<b &amp;", "<html><body><h1 id=\"t\">Hi</h1><div>a&lt;b &amp;</div></body></html>" },
        { 2, HOKKA_DT_ELEM_DELETE, NULL, "<html><body><div>x</div></body></html>" },
        { 3, HOKKA_DT_ELEM_DUPLICATE, NULL, "<html><body><h1 id=\"t\">Hi</h1><div>x</div><div>x</div></body></html>" },
        { 3, HOKKA_DT_ELEM_ADD_CHILD, "<i></i>", "<html><body><h1 id=\"t\">Hi</h1><div>x<i></i></div></body></html>" },
        { 2, HOKKA_DT_ELEM_INSERT_AFTER, "<hr>", "<html><body><h1 id=\"t\">Hi</h1><hr><div>x</div></body></html>" },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        assert(hokka_devtools_element_edit(dt, cases[i].node, cases[i].op, cases[i].text) == 1);
        assert(strcmp(t_doc_text(dt), cases[i].want) == 0);
        // Unsaved typing blocks further tree edits until it is saved or undone.
        assert(hokka_devtools_element_edit(dt, 2, HOKKA_DT_ELEM_DELETE, NULL) == 0);
        HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, hokka_devtools_doc_source(dt));
        while (eb->dirty) assert(hokka_devtools_edit_undo(eb, -1));
    }
    assert(hokka_devtools_element_edit(dt, 1, HOKKA_DT_ELEM_SET_TEXT, "z") == 0);   // has child elements
    hokka_devtools_destroy(dt);
}

// Right-click menu, double-click editing and the input box.
static void test_menu(const HokkaDevToolsPainter *painter) {
    HokkaDevTools *dt = t_page("https://example.com/", T_PAGE);
    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    ui.window_mode = HOKKA_DT_WIN_MAX;
    hokka_devtools_ui_render(&ui, dt, painter, 1200.0f, 800.0f, 0);

    float x = 360.0f, y = 0.0f;
    for (y = 40.0f; y < 700.0f; y += 6.0f) {
        hokka_devtools_ui_on_context(&ui, dt, x, y);
        if (ui.menu_target && ui.menu_arg == 2) break;
    }
    assert(y < 700.0f);
    hokka_devtools_ui_render(&ui, dt, painter, 1200.0f, 800.0f, 0);
    float del = y + 4.0f + 9 * 23.0f + 11.0f;                       // tenth entry: Sil
    HokkaDevToolsAction act = hokka_devtools_ui_on_click(&ui, dt, x + 20.0f, del);
    assert(act.kind == HOKKA_DT_ACT_REDRAW && ui.menu_target);      // first click only asks
    hokka_devtools_ui_render(&ui, dt, painter, 1200.0f, 800.0f, 0);
    act = hokka_devtools_ui_on_click(&ui, dt, x + 20.0f, del);
    assert(act.kind == HOKKA_DT_ACT_APPLY_EDITS && !ui.menu_target && !strstr(t_doc_text(dt), "<h1"));
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, hokka_devtools_doc_source(dt));
    while (eb->dirty) assert(hokka_devtools_edit_undo(eb, -1));

    // Double-click a row: the start tag opens in the box; Enter applies it.
    hokka_devtools_ui_render(&ui, dt, painter, 1200.0f, 800.0f, 0);
    assert(hokka_devtools_ui_on_press(&ui, dt, x, y, 0, 2) == 1);
    hokka_devtools_ui_on_click(&ui, dt, x, y);
    assert(ui.prompt_op && strcmp(ui.prompt_text, "<h1 id=\"t\">") == 0);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_BACKSPACE, 0);
    hokka_devtools_ui_on_paste(&ui, dt, " title=\"b\">", 11);
    act = hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_RETURN, 0);
    assert(act.kind == HOKKA_DT_ACT_APPLY_EDITS && !ui.prompt_op);
    assert(strstr(t_doc_text(dt), "<h1 id=\"t\" title=\"b\">Hi</h1>"));
    hokka_devtools_destroy(dt);
}

// Assets get their own lists; new/import/delete/export stay in the page folder.
static void test_workspace_files(void) {
    const char *page = "__TMPURI__/ws.html";
    const char *html = "<html><body><style>@font-face{src:url('f.woff2')}</style><img src=\"pic.png\"></body></html>";
    HokkaDevTools *dt = t_page(page, html);
    snprintf(dt->dom_nodes[3].tag, sizeof(dt->dom_nodes[3].tag), "img");
    dt->dom_nodes[3].handle = 100;
    hokka_devtools_collect_assets(dt);
    assert(dt->asset_count == 2);
    assert(dt->assets[0].kind == HOKKA_DT_ASSET_IMAGE && dt->assets[0].dom_idx == 3);
    assert(dt->assets[1].kind == HOKKA_DT_ASSET_FONT && dt->assets[1].source_idx >= 0);

    t_write("__TMPDIR__/ws.html", html);
    t_write("__TMPDIR__/pic.png", "PNG");
#ifdef _WIN32
    _putenv_s("USERPROFILE", "__TMPDIR__");
#else
    setenv("HOME", "__TMPDIR__", 1);
#endif
    // Resolving a sibling drops the malformed page name, not the access check.
    assert(hokka_devtools_host_file(dt, "__TMPURI__/ws.html%00extra", HOKKA_DT_FILE_EXPORT,
                                    HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 0);
    assert(!t_exists("__TMPDIR__/Downloads/pic.png"));

    // Export returns zero even on success. Only a local page may copy the
    // same absolute file to Downloads, and a second copy must not overwrite it.
    snprintf(dt->assets[0].url, sizeof(dt->assets[0].url), "%s", "__TMPURI__/pic.png");
    assert(hokka_devtools_host_file(dt, "https://example.com/ws.html", HOKKA_DT_FILE_EXPORT,
                                    HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 0);
    assert(!t_exists("__TMPDIR__/Downloads/pic.png"));
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_EXPORT, HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 0);
    assert(t_file_is("__TMPDIR__/Downloads/pic.png", "PNG"));
    // Identical bytes would hide an overwrite of the user's edited copy.
    t_write("__TMPDIR__/Downloads/pic.png", "EDITED");
    snprintf(dt->assets[0].url, sizeof(dt->assets[0].url), "pic.png");
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_EXPORT, HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 0);
    assert(t_file_is("__TMPDIR__/Downloads/pic.png", "EDITED"));
    assert(t_file_is("__TMPDIR__/Downloads/pic-2.png", "PNG"));

    // The exported copy's folder is a separate workspace. Its parent target
    // must exist so a failed move cannot masquerade as an access denial.
    t_write("__TMPDIR__/Downloads/ws.html", html);
    const char *replacement = "__TMPDIR__/Downloads/replacement.png";
    t_write(replacement, "NEW");
    snprintf(dt->assets[0].url, sizeof(dt->assets[0].url), "../pic.png");
    assert(hokka_devtools_host_file(dt, "__TMPURI__/Downloads/ws.html", HOKKA_DT_FILE_REPLACE,
                                    HOKKA_DT_TARGET_ASSET, 0, replacement, t_resolve) == 0);
    assert(t_file_is("__TMPDIR__/pic.png", "PNG"));
    assert(hokka_devtools_host_file(dt, "__TMPURI__/Downloads/ws.html", HOKKA_DT_FILE_DELETE,
                                    HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 0);
    assert(t_file_is("__TMPDIR__/pic.png", "PNG"));

    // Prove the replacement is readable and only the local copy changes.
    snprintf(dt->assets[0].url, sizeof(dt->assets[0].url), "pic.png");
    assert(hokka_devtools_host_file(dt, "__TMPURI__/Downloads/ws.html", HOKKA_DT_FILE_REPLACE,
                                    HOKKA_DT_TARGET_ASSET, 0, replacement, t_resolve) == 1);
    assert(t_file_is("__TMPDIR__/Downloads/pic.png", "NEW"));
    assert(t_file_is("__TMPDIR__/Downloads/.hokka-trash/pic.png", "EDITED"));

    // The parent file can be moved to trash from its own workspace.
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_DELETE, HOKKA_DT_TARGET_ASSET, 0, "", t_resolve) == 1);
    assert(!t_exists("__TMPDIR__/pic.png") && t_file_is("__TMPDIR__/.hokka-trash/pic.png", "PNG"));

    // A decoded NUL must not select a workspace by truncating the page path.
    assert(hokka_devtools_host_file(dt, "__TMPURI__/ws.html%00extra", HOKKA_DT_FILE_NEW,
                                    HOKKA_DT_TARGET_NONE, 0, "truncated.css", t_resolve) == 0);
    assert(!t_exists("__TMPDIR__/truncated.css"));

    // Query and fragment bytes are not part of the path. Create and link once.
    assert(hokka_devtools_host_file(dt, "__TMPURI__/ws.html?%00#%00", HOKKA_DT_FILE_NEW,
                                    HOKKA_DT_TARGET_NONE, 0, "../x/yeni.css", t_resolve) == 1);
    assert(t_exists("__TMPDIR__/yeni.css"));
    char got[600] = {0};
    FILE *f = fopen("__TMPDIR__/ws.html", "rb");
    assert(f && fread(got, 1, sizeof(got) - 1, f) > 0);
    fclose(f);
    assert(strstr(got, "<link rel=\"stylesheet\" href=\"yeni.css\">"));
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_NEW, HOKKA_DT_TARGET_NONE, 0, "yeni.css", t_resolve) == 0);

    // Deleting a linked stylesheet takes its <link> out of the page too.
    const char *linked = "<html><body><link rel=\"stylesheet\" href=\"site.css\"></body></html>";
    HokkaDevTools *d2 = hokka_devtools_create();
    g_css_count = 1;
    t_write("__TMPDIR__/site.css", "p{}");
    hokka_devtools_set_document_source(d2, NULL, page, linked, strlen(linked));
    hokka_devtools_host_note_resource(d2, page, 1, "__TMPURI__/site.css", "p{}", 3, t_resolve);
    hokka_devtools_refresh_from_core(d2, page, 1, 0);
    t_dom(d2);
    snprintf(d2->dom_nodes[3].tag, sizeof(d2->dom_nodes[3].tag), "link");
    snprintf(d2->dom_nodes[3].attr_summary, sizeof(d2->dom_nodes[3].attr_summary), "rel=\"stylesheet\" href=\"site.css\"");
    assert(hokka_devtools_host_file(d2, page, HOKKA_DT_FILE_DELETE, HOKKA_DT_TARGET_SOURCE, t_source(d2, "site.css"), "",
                                    t_resolve) == 1);
    assert(!t_exists("__TMPDIR__/site.css") && !strstr(t_doc_text(d2), "<link"));
    g_css_count = 0;
    hokka_devtools_destroy(d2);

    // Import copies the file beside the page and adds the tag that loads it.
    t_write("__TMPDIR__/ek.js", "1;");
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_IMPORT, HOKKA_DT_TARGET_NONE, 0, "\"__TMPDIR__/ek.js\"", t_resolve) == 1);
    assert(t_file_is("__TMPDIR__/ek-2.js", "1;") && strstr(t_doc_text(dt), "<script src=\"ek-2.js\"></script>"));

    // Deleting an inline block takes its element out of the HTML.
    int inline_css = t_source(dt, "inline-style.css");
    assert(inline_css >= 0);
    snprintf(dt->dom_nodes[3].tag, sizeof(dt->dom_nodes[3].tag), "style");
    dt->dom_nodes[3].handle = 0;
    assert(hokka_devtools_host_file(dt, page, HOKKA_DT_FILE_DELETE, HOKKA_DT_TARGET_SOURCE, inline_css, "", t_resolve) == 1);
    assert(!strstr(t_doc_text(dt), "@font-face"));

    // A remote page never gets files created for it.
    assert(hokka_devtools_host_file(dt, "https://example.com/", HOKKA_DT_FILE_NEW, HOKKA_DT_TARGET_NONE, 0, "a.css",
                                    t_resolve) == 0);
    // A non-local file authority must not become a working-directory path.
    assert(hokka_devtools_host_file(dt, "file://./ws.html", HOKKA_DT_FILE_NEW,
                                    HOKKA_DT_TARGET_NONE, 0, "authority.css", t_resolve) == 0);
    assert(!t_exists("authority.css"));
    hokka_devtools_destroy(dt);
}

int main(void) {
    HokkaDevTools *dt = hokka_devtools_create();
    assert(dt != NULL);
    assert(dt->ortam.ortam_override_count == 0);

    const char *doc_html = "<!doctype html><html><head><style>h1{color:#111}</style></head><body><h1>Hi</h1></body></html>";
    hokka_devtools_set_document_source(dt, "index.html", "https://example.com/", doc_html, strlen(doc_html));
    assert(dt->source_count >= 2);

    HokkaNetEvent ev1 = { "GET", "https://example.com/", "text/html", "content-type: text/html\n", 200, 1024, 4096, 100.0, 200.0, 300.0, 400.0, 900.0, 0, 1, "" };
    HokkaNetEvent ev2 = { "GET", "https://example.com/missing.png", "text/html", "", 404, 256, 0, 10.0, 20.0, 30.0, 40.0, 80.0, 0, 1, "" };
    hokka_devtools_record_net_event(&ev1, dt);
    hokka_devtools_record_net_event(&ev2, dt);

    const char *cjs = "[{\"level\":\"error\",\"message\":\"TypeError: null\",\"source\":\":toc.js\",\"line\":44,\"col\":0,\"null_origin_expr\":\"document.querySelector('#toc-toggle')\"}]";
    hokka_devtools_ingest_v8_console_json(dt, cjs, strlen(cjs));
    hokka_devtools_ingest_v8_heap_stats(dt, 4194304ULL, 2097152ULL, 67108864ULL, 1024ULL, 512ULL, 1024ULL);
    const char *sjs = "{\"cookies\":[{\"name\":\"sid\",\"value\":\"1\",\"domain\":\"example.com\"}],\"localStorage\":[{\"key\":\"k\",\"value\":\"v\"}],\"sessionStorage\":[]}";
    hokka_devtools_ingest_v8_storage_json(dt, sjs, strlen(sjs));

    HokkaDtFrameSample fs;
    memset(&fs, 0, sizeof(fs));
    fs.frame_id = 1; fs.total_ms = 11.4f; fs.layout_ms = 1.2f; fs.raster_ms = 8.0f;
    fs.plan_stats.total_items = 2; fs.plan_stats.drawn_items = 2;
    hokka_devtools_record_frame(dt, &fs);

    hokka_devtools_refresh_from_core(dt, "https://example.com/", 1, 16ULL * 1024ULL * 1024ULL);

    HokkaDevToolsUI ui;
    hokka_devtools_ui_init(&ui);
    StubPainterCtx pctx = {0, 0, 0};
    HokkaDevToolsPainter painter = { &pctx, st_fill_rect, st_fill_rr, st_stroke_rr, st_line, st_text, st_measure, st_push, st_pop, st_icon };

    char buf[8192];
    for (int p = 0; p < HOKKA_DT_PANEL_COUNT; p++) {
        ui.panel = (HokkaDevToolsPanel)p;
        ui.text_mode = 0;
        ui.dock_open = (p == HOKKA_DT_PANEL_SAYFA);
        ui.ortam_open = (p == HOKKA_DT_PANEL_AG);
        hokka_devtools_ui_render(&ui, dt, &painter, 1280.0f, 800.0f, p % 2);
        hokka_devtools_ui_render(&ui, dt, &painter, 648.0f, 752.0f, p % 2);
        size_t tn = hokka_devtools_format_panel_text(dt, (HokkaDevToolsPanel)p, buf, sizeof(buf));
        size_t jn = hokka_devtools_format_panel_json(dt, (HokkaDevToolsPanel)p, buf, sizeof(buf));
        size_t an = hokka_devtools_format_agent_bundle(dt, (HokkaDevToolsPanel)p, buf, sizeof(buf));
        assert(tn > 10 && jn > 10 && an > 10);
    }
    assert(pctx.draw_calls > 100 && pctx.text_calls > 50 && pctx.icon_calls >= 9);

    // Activity slots: Ctrl+2 is Konsol; Ctrl+1 (Gezgin) returns to the workspace panel used last.
    HokkaDevToolsAction act = hokka_devtools_ui_on_key(&ui, dt, '2', HOKKA_DT_MOD_CTRL);
    assert(act.kind == HOKKA_DT_ACT_REDRAW && ui.panel == HOKKA_DT_PANEL_KONSOL);
    act = hokka_devtools_ui_on_key(&ui, dt, '1', HOKKA_DT_MOD_CTRL);
    assert(act.kind == HOKKA_DT_ACT_REDRAW && ui.panel == HOKKA_DT_PANEL_DEPO);

    // Kod editor: typing into an inline <style> marks it dirty; undo/redo walk it back and forth.
    int css = -1;
    for (uint32_t i = 0; i < dt->source_count; i++) if (strcmp(dt->sources[i].name, "inline-style.css") == 0) css = (int)i;
    assert(css >= 0);
    dt->selected_source_idx = css;
    ui.panel = HOKKA_DT_PANEL_KOD;
    ui.code_focused = 1;
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, css);
    assert(eb && !eb->dirty);
    eb->caret = eb->anchor = 2;                                     // after "h1"
    hokka_devtools_ui_on_char(&ui, dt, 'p');
    hokka_devtools_ui_on_char(&ui, dt, 'x');
    assert(eb->dirty && strcmp(eb->text, "h1px{color:#111}") == 0);
    hokka_devtools_ui_on_key(&ui, dt, 'Z', HOKKA_DT_MOD_CTRL);      // one word undoes in one step
    assert(!eb->dirty && strcmp(eb->text, "h1{color:#111}") == 0);
    hokka_devtools_ui_on_key(&ui, dt, 'Y', HOKKA_DT_MOD_CTRL);
    assert(strcmp(eb->text, "h1px{color:#111}") == 0);

    // Selection + Backspace deletes it; Enter after '{' keeps indent and adds two spaces.
    eb->anchor = 2; eb->caret = 4;
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_BACKSPACE, 0);
    assert(strcmp(eb->text, "h1{color:#111}") == 0);
    eb->caret = eb->anchor = 3;
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_RETURN, 0);
    assert(strcmp(eb->text, "h1{\n  color:#111}") == 0 && eb->caret == 6);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_HOME, HOKKA_DT_MOD_SHIFT);   // at the indent, Home goes to column 0
    assert(eb->caret == 4 && eb->anchor == 6);
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_END, 0);                      // End collapses to the line end
    hokka_devtools_ui_on_key(&ui, dt, HOKKA_DT_KEY_UP, 0);                       // Up clamps to the shorter line
    assert(eb->caret == 3 && eb->anchor == 3);

    // The edited block is spliced into the document where its original text was.
    char *built = NULL;
    size_t built_len = 0;
    assert(hokka_devtools_build_document(dt, &built, &built_len) == 0);
    assert(strstr(built, "<style>h1{\n  color:#111}</style>") != NULL && built_len == strlen(built));
    free(built);

    // Edits survive a refresh of the same page; applying makes them the new original.
    hokka_devtools_refresh_from_core(dt, "https://example.com/", 1, 0);
    assert(hokka_devtools_dirty_count(dt) == 1 && dt->selected_source_idx == css);
    hokka_devtools_edits_applied(dt, "ok");
    assert(hokka_devtools_dirty_count(dt) == 0 && strcmp(dt->edit_status, "ok") == 0);

    // Mouse selection. Text is now "h1{\n  color:#111}"; PT(line, col) is that cell's point.
    ui.scroll_left = 0.0f;
    hokka_devtools_ui_render(&ui, dt, &painter, 1280.0f, 800.0f, 0);
    eb = hokka_devtools_edit_open(dt, css);
    #define PT(line, col) ui.code_text_x + (col) * ui.code_cw, ui.code_view_y + 6.0f + ((line) + 0.5f) * ui.code_lh

    // Press + drag selects; the release that follows (on_click) keeps the selection.
    assert(hokka_devtools_ui_on_press(&ui, dt, PT(0, 0), 0, 1) == 1);
    assert(hokka_devtools_ui_on_drag(&ui, dt, PT(1, 7)) == 1);
    hokka_devtools_ui_on_click(&ui, dt, PT(1, 7));
    assert(eb->anchor == 0 && eb->caret == 11 && ui.code_focused);

    // Shift+press extends from the same anchor.
    hokka_devtools_ui_on_press(&ui, dt, PT(0, 2), HOKKA_DT_MOD_SHIFT, 1);
    assert(eb->anchor == 0 && eb->caret == 2);

    // Double-click picks the word and a small drag afterwards does not shrink it.
    hokka_devtools_ui_on_press(&ui, dt, PT(1, 4), 0, 2);
    assert(hokka_devtools_ui_on_drag(&ui, dt, PT(1, 5)) == 0);
    assert(eb->anchor == 6 && eb->caret == 11);

    // Triple-click picks the line with its newline.
    hokka_devtools_ui_on_press(&ui, dt, PT(0, 1), 0, 3);
    assert(eb->anchor == 0 && eb->caret == 4);
    #undef PT

    // A press outside the editor starts nothing.
    assert(hokka_devtools_ui_on_press(&ui, dt, 20.0f, 2.0f, 0, 1) == 0);
    assert(hokka_devtools_ui_on_drag(&ui, dt, 300.0f, 300.0f) == 0);

    // Gezgin: a short window scrolls the tree, not the code, and stops at its end.
    hokka_devtools_ui_render(&ui, dt, &painter, 1280.0f, 220.0f, 0);
    assert(ui.ws_max > 0.0f);
    float tree_x = ui.ws_right - 40.0f;
    hokka_devtools_ui_on_wheel(&ui, tree_x, ui.ws_top + 10.0f, -5000.0f);
    assert(ui.scroll_ws == ui.ws_max && ui.scroll_left == 0.0f);

    // Rows scrolled under the title cannot be clicked there.
    hokka_devtools_ui_render(&ui, dt, &painter, 1280.0f, 220.0f, 0);
    int folded = ui.ws_folded;
    HokkaDevToolsPanel panel_before = ui.panel;
    hokka_devtools_ui_on_click(&ui, dt, tree_x, ui.ws_top - 8.0f);
    assert(ui.ws_folded == folded && ui.panel == panel_before);

    test_apply();
    test_editor_tools(&painter);
    test_inspect();
    test_page_menu();
    test_resize(&painter);
    test_element_edit();
    test_menu(&painter);
    test_workspace_files();

    // Navigating to another URL drops every buffer.
    hokka_devtools_reset_document(dt, "https://other.example/", 1);
    assert(dt->edit_count == 0);

    hokka_devtools_destroy(dt);
    printf("dt_unit_test PASS (draws=%d texts=%d icons=%d net=%u issues=%u)\n",
           pctx.draw_calls, pctx.text_calls, pctx.icon_calls, 2u, 1u);
    return 0;
}
"""
    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        test_c = tdp / "dt_unit_test.c"
        harness = harness.replace("__TMPURI__", tdp.as_uri()).replace("__TMPDIR__", tdp.as_posix())
        test_c.write_text(harness, encoding="utf-8")

        # Minimal hokka_core.h stub only when build/hokka_core.h does not exist yet.
        inc_flags = []
        build_h = ROOT / "build" / "hokka_core.h"
        if build_h.exists():
            inc_dir = ROOT / "build"
        else:
            stub_h = tdp / "hokka_core.h"
            stub_h.write_text(
                "#pragma once\n"
                "#include <stdint.h>\n"
                "typedef struct { uint8_t *ptr; int64_t len; } sl_u8;\n"
                "typedef struct { uint8_t kind_g; float x_g, y_g, w_g, h_g, radius_g, border_width_g; "
                "uint32_t color_g, border_color_g; float clip_x_g, clip_y_g, clip_w_g, clip_h_g; "
                "float src_x_g, src_y_g, src_w_g, src_h_g; float font_size_g; uint32_t font_weight_g; "
                "uint8_t is_italic_g, is_monospace_g, text_deco_g; uint32_t img_id_g; uint32_t dom_slot_g; } SceneItem_g;\n"
                "uint32_t hokka_dom_node_count(void);\n"
                "const uint8_t *hokka_dom_dump(int64_t *out_len);\n"
                "uint64_t hokka_dom_doc_root(void);\n"
                "const uint8_t *hokka_dom_tag_name(uint64_t h, int64_t *out_len);\n"
                "uint64_t hokka_dom_node_info(uint64_t h, uint32_t op);\n"
                "const uint8_t *hokka_dom_attr_at(uint32_t op, uint64_t h, uint32_t idx, int64_t *out_len);\n"
                "const uint8_t *hokka_dom_data_op(uint32_t op, uint64_t h, sl_u8 data, int64_t *out_len);\n"
                "uint32_t hokka_canvas_bg_color(void);\n"
                "uint32_t hokka_font_face_count(void);\n"
                "uint32_t hokka_scene_count(void);\n"
                "SceneItem_g hokka_scene_item(uint32_t idx);\n"
                "const uint8_t *hokka_scene_text(uint32_t idx, int64_t *out_len);\n"
                "const uint8_t *hokka_scene_font_family(uint32_t idx, int64_t *out_len);\n"
                "uint32_t hokka_semantic_count(void);\n"
                "const uint8_t *hokka_semantic_json(int64_t *out_len);\n"
                "const uint8_t *hokka_doc_title(int64_t *out_len);\n"
                "uint32_t hokka_script_count(void);\n"
                "const uint8_t *hokka_script_src(uint32_t idx, int64_t *out_len);\n"
                "const uint8_t *hokka_script_code(uint32_t idx, int64_t *out_len);\n"
                "uint32_t hokka_ext_css_count(void);\n"
                "const uint8_t *hokka_ext_css_href(uint32_t idx, int64_t *out_len);\n"
                "uint32_t hokka_image_count(void);\n"
                "const uint8_t *hokka_image_src(uint32_t idx, int64_t *out_len);\n"
                "uint64_t hokka_ledger_total_bytes(void);\n"
                "const uint8_t *hokka_ledger_json(int64_t *out_len);\n"
                "size_t hokka_image_total_bytes(void);\n",
                encoding="utf-8",
            )
            inc_dir = tdp

        if platform.system() == "Windows":
            vcvars = _find_msvc_vcvars()
            assert vcvars is not None, "MSVC vcvars64.bat not found for Windows C11 fallback check"
            exe = tdp / "dt_unit_test.exe"
            bat = tdp / "build_run.bat"
            bat.write_text(
                f'@echo off\r\n'
                f'call "{vcvars}" >nul || exit /b 1\r\n'
                f'cl.exe /nologo /O2 /MT /W3 /std:c11 /I"{inc_dir}" /I"{ROOT / "core"}" /I"{ROOT / "host"}" '
                f'"{test_c}" "{ROOT / "host" / "devtools_core.c"}" "{ROOT / "host" / "devtools_host.c"}" "{ROOT / "host" / "devtools_ui.c"}" "{ROOT / "host" / "scene_painter.c"}" "{ROOT / "host" / "page_menu.c"}" "{ROOT / "core" / "hokka_l10n.c"}" '
                f'/Fe:"{exe}" /Fo:"{tdp}\\\\" || exit /b 1\r\n'
                f'"{exe}" || exit /b 1\r\n',
                encoding="utf-8",
            )
            res = subprocess.run(["cmd.exe", "/c", str(bat)], cwd=tdp, capture_output=True, text=True, errors="replace")
            assert res.returncode == 0, f"MSVC C11 fallback test failed:\n{res.stdout}\n{res.stderr}"
            print(f"[PASS] D5 (Windows C11 fallback): {res.stdout.strip().splitlines()[-1]}")
        else:
            cc = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
            assert cc, "no C compiler (cc/clang/gcc) found for fallback check"
            exe = tdp / "dt_unit_test"
            cmd = [
                cc, "-O2", "-Wall", "-Wextra", "-std=c11",
                "-D_POSIX_C_SOURCE=200809L",
                f"-I{inc_dir}", f"-I{ROOT / 'core'}", f"-I{ROOT / 'host'}",
                str(test_c),
                str(ROOT / "host" / "devtools_core.c"),
                str(ROOT / "host" / "devtools_host.c"),
                str(ROOT / "host" / "devtools_ui.c"),
                str(ROOT / "host" / "scene_painter.c"),
                str(ROOT / "host" / "page_menu.c"),
                str(ROOT / "core" / "hokka_l10n.c"),
                "-lm", "-o", str(exe),
            ]
            c_res = subprocess.run(cmd, capture_output=True, text=True)
            assert c_res.returncode == 0, f"C11 compile failed:\n{c_res.stderr}"
            r_res = subprocess.run([str(exe)], cwd=tdp, capture_output=True, text=True)
            assert r_res.returncode == 0, f"C11 unit test failed:\n{r_res.stdout}\n{r_res.stderr}"
            print(f"[PASS] D5 (Unix C11 fallback): {r_res.stdout.strip()}")


def run_live_functional_checks() -> None:
    welcome = ROOT / "fixtures" / "welcome.html"
    assert welcome.exists(), f"missing fixture: {welcome}"

    cli = ROOT / "build" / "hokka"
    win_app = ROOT / "build" / "Hokka.exe"
    linux_app = ROOT / "build" / "hokka-linux"
    ran_binary = False

    if cli.exists() and platform.system() != "Windows":
        ran_binary = True
        for panel in ALL_PANELS:
            res = subprocess.run(
                [str(cli), "inspect", panel, str(welcome)],
                capture_output=True,
                text=True,
            )
            assert res.returncode == 0 and len(res.stdout.strip()) > 0, (
                f"hokka inspect {panel} failed (rc={res.returncode}): {res.stderr}"
            )
        jres = subprocess.run(
            [str(cli), "inspect", "sayfa", str(welcome), "--json", "--seç", "@n1"],
            capture_output=True,
            text=True,
        )
        assert jres.returncode == 0, f"hokka inspect sayfa --json failed: {jres.stderr}"
        parsed = json.loads(jres.stdout)
        assert parsed.get("panel") == "sayfa", f"unexpected inspect json: {parsed}"
        print("[PASS] D5a: build/hokka inspect verified across all 9 panels + JSON")

    if linux_app.exists() and platform.system() == "Linux":
        ran_binary = True
        sres = subprocess.run([str(linux_app), "--smoke-check", str(welcome)], capture_output=True, text=True)
        assert sres.returncode == 0, f"hokka-linux --smoke-check failed: {sres.stderr}"
        with tempfile.TemporaryDirectory() as td:
            png = Path(td) / "dt-linux.png"
            cres = subprocess.run(
                [str(linux_app), "--url", str(welcome), "--devtools-panel", "sayfa", "--capture-devtools", str(png)],
                capture_output=True,
                text=True,
            )
            assert cres.returncode == 0 and png.exists() and png.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), (
                f"hokka-linux --capture-devtools PNG failed: {cres.stderr}"
            )
        print("[PASS] D5b: build/hokka-linux --smoke-check and --capture-devtools PNG verified")

    if win_app.exists() and platform.system() == "Windows":
        ran_binary = True
        sres = subprocess.run([str(win_app), "--smoke-check", str(welcome)], capture_output=True, text=True)
        assert sres.returncode == 0, f"Hokka.exe --smoke-check failed: {sres.stderr}"
        with tempfile.TemporaryDirectory() as td:
            png = Path(td) / "dt-win.png"
            cres = subprocess.run(
                [str(win_app), "--url", str(welcome), "--devtools-panel", "sayfa", "--capture-devtools", str(png)],
                capture_output=True,
                text=True,
            )
            data = png.read_bytes() if png.exists() else b""
            assert cres.returncode == 0 and data.startswith(b"\x89PNG\r\n\x1a\n") and len(data) >= 24, (
                f"Hokka.exe --capture-devtools PNG failed: {cres.stderr}"
            )
            w, h = struct.unpack(">II", data[16:24])
            assert (w, h) == (1280, 800), f"expected default 1280x800 DevTools capture, got {w}x{h}"

            for extra_args, label in (
                (["--devtools-panel", "kod"], "kod"),
                (["--devtools-panel", "zaman"], "zaman"),
                (["--devtools-panel", "sayfa", "--devtools-mode", "window"], "window"),
            ):
                epng = Path(td) / f"dt-win-{label}.png"
                eres = subprocess.run(
                    [str(win_app), "--url", str(welcome), *extra_args, "--capture-devtools", str(epng)],
                    capture_output=True,
                    text=True,
                )
                edata = epng.read_bytes() if epng.exists() else b""
                assert eres.returncode == 0 and edata.startswith(b"\x89PNG\r\n\x1a\n") and len(edata) > 1000, (
                    f"Hokka.exe --capture-devtools {label} PNG failed: {eres.stderr}"
                )
        print("[PASS] D5c: build/Hokka.exe --smoke-check and --capture-devtools (1280x800 + kod/zaman/window) PNGs verified")

    # The C11 harness also holds the state-machine tests (Kod editor, undo),
    # so it runs even when app binaries were exercised above.
    _run_c11_unit_test_fallback()


def main() -> int:
    check_no_os_includes()
    check_v8_pin_and_installers()
    check_citations()
    check_shell_symbol_alignment()
    run_live_functional_checks()
    print("ALL DEVTOOLS JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
