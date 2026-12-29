// ============================================================================
// core/hokka.goose — Narrow C ABI entry point for Hokka's Goose core
// ============================================================================
//
// WHY
//   Exposes Hokka's Goose engine to C, Rust (V8 host), and macOS Objective-C
//   through a small, family-shaped `export fn` surface that obeys Y8 one-way
//   flow and the export budget.
//
// WHAT
//   Imports all core Goose modules and exports the host-callable API for
//   document selection (page / chrome engine, #206), document loading, HTML/CSS/layout, Scene IR queries, Semantic IR JSON,
//   DOM/handles, V0 resumable event dispatch, memory compaction/trim, and
//   per-document routed pointer/state multiplexes (batches 15-23).
//
// WHERE
//   C CLI / Rust V8 host / macOS AppKit ──calls──▶ core/hokka.goose (this file)
//                                                   │ each export dispatches to
//                                                   │ its *__doc body with the
//                                                   │ engine doc_cur selects
//                                                   │ calls dom, dispatch,
//                                                   │ html, css, layout, semantic
//
// INVARIANTS
//   - Every export runs on the thread that called `goose_init`.
//   - No export ever invokes a C callback that re-enters Goose [M:Y8].
//   - Borrowed `const u8[:]` returns remain valid until the next Goose call.
//   - Total export count stays small (~38) per EXPORT_BUDGET [M:0.5.2§9.2].
//
// MONOGRAPH   [M:Y8] [M:EXPORT_CONTRACT] [M:EXPORT_BUDGET] [M:V0] [M:M1c]
// ============================================================================

import types;
import dom;
import dispatch;
import html;
import css;
import layout;
import semantic;
import url;
import lifecycle;
import l10n;
import pointer;
import limits;
import tokenizer;
import encoding;
import html_dom;
import html_dump;
import tree_builder;
import css_tokens;
import css_values;
import css_length;
import css_color;
import css_keywords;
import css_style_types;
import css_shorthands;
import form;
import tags;

extern fn hokka_monotonic_us() -> f64;

// Initializes default style table on goose_init startup.
fn main() {
    // Every document engine starts with the default style slot 0; the chrome
    // engine tags its handles so they never resolve in the page engine, and
    // stamps its id on every SceneItem so hosts can compose both documents
    // in one frame without trusting selection state (#206 stage 2).
    eng_chrome.doc_tag = DOC_CHROME_TAG;
    eng_page.doc_id = DOC_PAGE as u16;
    eng_chrome.doc_id = DOC_CHROME as u16;
    if eng_page.styles.len == 0 {
        eng_page.styles.push(Style { .. });
    }
    if eng_chrome.styles.len == 0 {
        eng_chrome.styles.push(Style { .. });
    }
}

// --- Document selection (#206) ---

// Selects which document engine every later export acts on.
//
// Called by   host trampoline, between documents; never mid-dispatch.
// Returns     the previously selected document, or NONE_U32 (and no change)
//             when `doc` is not DOC_PAGE or DOC_CHROME.
// Cost        O(1). Selection is not a copy: each document owns its Engine.
// See         [M:I9] [M:HOKKA_UI]
export fn hokka_doc_select(doc: u32) -> u32 {
    if doc >= DOC_COUNT {
        return NONE_U32;
    }
    let prev = doc_cur;
    doc_cur = doc;
    return prev;
}

// Returns the document engine exports currently act on.
export fn hokka_doc_current() -> u32 {
    return doc_cur;
}

// --- Document lifecycle & parsing ---

// Resets the selected document (closes it) and trims its freed pages back to the OS [M:I1].
export fn hokka_doc_reset() {
    if doc_cur == DOC_CHROME {
        hokka_doc_reset__doc(eng_chrome);
        return;
    }
    hokka_doc_reset__doc(eng_page);
}

// Per-document body of hokka_doc_reset; `eng` is the selected document's engine [M:I1].
fn hokka_doc_reset__doc(eng: Engine&) {
    dom_reset(eng);
}

// Sets transport Content-Type / charset hint for the next hokka_load_html() call [M:0.5.2§10d].
export fn hokka_set_doc_charset(charset: const u8[:]) {
    if doc_cur == DOC_CHROME {
        hokka_set_doc_charset__doc(eng_chrome, charset);
        return;
    }
    hokka_set_doc_charset__doc(eng_page, charset);
}

// Per-document body of hokka_set_doc_charset; `eng` is the selected document's engine [M:I1].
fn hokka_set_doc_charset__doc(eng: Engine&, charset: const u8[:]) {
    eng.doc_charset.clear();
    if charset.len > 0 {
        eng.doc_charset.append(charset);
    }
}

// Sets whether JS is enabled for <noscript> parsing mode.
export fn hokka_set_js_enabled(enabled: u8) {
    if doc_cur == DOC_CHROME {
        hokka_set_js_enabled__doc(eng_chrome, enabled);
        return;
    }
    hokka_set_js_enabled__doc(eng_page, enabled);
}

// Per-document body of hokka_set_js_enabled; `eng` is the selected document's engine [M:I1].
fn hokka_set_js_enabled__doc(eng: Engine&, enabled: u8) {
    eng.js_enabled = enabled;
}

fn parse_html_into_eng(eng: Engine&, src: const u8[:]) -> u32 {
    // Valid UTF-8 is parsed straight from `src` with no copy; other encodings from the decoded buffer (#176).
    let borrowed = decode_html_to_utf8(src, eng.doc_charset[..], eng.decoded_html);
    eng.doc_charset.clear();
    let text: const u8[:] = if borrowed >= 0 { src[borrowed..src.len] } else { eng.decoded_html[..] };
    let _ = init_document(eng, eng, SandboxLimits { .. });
    let smode = if eng.js_enabled != 0 { ScriptingMode.Enabled } else { ScriptingMode.Disabled };
    let _ = parse_html(eng, eng, text, smode);
    collect_html_resources(eng);
    eng.nodes.len as u32
}

// Parses HTML bytes only (no CSS or layout) using WHATWG HTML5 parser (#96, #99).
export fn hokka_parse_html_only(src: const u8[:]) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_parse_html_only__doc(eng_chrome, src);
    }
    return hokka_parse_html_only__doc(eng_page, src);
}

// Per-document body of hokka_parse_html_only; `eng` is the selected document's engine [M:I1].
fn hokka_parse_html_only__doc(eng: Engine&, src: const u8[:]) -> u32 {
    parse_html_into_eng(eng, src)
}

// Parses HTML bytes, computes styles, and lays out the document for `viewport_w`.
// Returns the number of Scene IR items emitted [M:M1c].
export fn hokka_load_html(src: const u8[:], viewport_w: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_load_html__doc(eng_chrome, src, viewport_w);
    }
    return hokka_load_html__doc(eng_page, src, viewport_w);
}

// Per-document body of hokka_load_html; `eng` is the selected document's engine [M:I1].
fn hokka_load_html__doc(eng: Engine&, src: const u8[:], viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 }; // @media needs the width before styling
    let t0 = hokka_monotonic_us();
    let _ = parse_html_into_eng(eng, src);
    let t1 = hokka_monotonic_us();
    css_compute_styles(eng);
    let t2 = hokka_monotonic_us();
    let n = layout_document(eng, viewport_w);
    let t3 = hokka_monotonic_us();
    eng.timings.html_parse_us = t1 - t0;
    eng.timings.css_compute_us = t2 - t1;
    eng.timings.layout_us = t3 - t2;
    n
}

// Height-carrying load body (batch 27, #206): stamps `viewport_h`
// before styling — the height @media features and vh units read it
// during css_compute_styles, exactly where the width stamps today —
// then runs the identical parse/style/layout sequence. The width
// keeps the legacy 900.0 floor; `viewport_h` arrives already
// resolved by the caller (milli-px converted, 0 -> the 700.0 Engine
// default), so the height is live even on a width-fallback load.
// The width-only body above is untouched and leaves the height
// standing across a later load in the same document (pinned).
fn hokka_load_html__doc_h(eng: Engine&, src: const u8[:], viewport_w: f32,
                          viewport_h: f32) -> u32 {
    eng.viewport_h = viewport_h;
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 }; // @media needs the width before styling
    let t0 = hokka_monotonic_us();
    let _ = parse_html_into_eng(eng, src);
    let t1 = hokka_monotonic_us();
    css_compute_styles(eng);
    let t2 = hokka_monotonic_us();
    let n = layout_document(eng, viewport_w);
    let t3 = hokka_monotonic_us();
    eng.timings.html_parse_us = t1 - t0;
    eng.timings.css_compute_us = t2 - t1;
    eng.timings.layout_us = t3 - t2;
    n
}

// Re-runs layout for a new viewport width without re-parsing HTML or CSS [M:0.5.2§9.2].
export fn hokka_layout(viewport_w: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_layout__doc(eng_chrome, viewport_w);
    }
    return hokka_layout__doc(eng_page, viewport_w);
}

// Per-document body of hokka_layout; `eng` is the selected document's engine [M:I1].
fn hokka_layout__doc(eng: Engine&, viewport_w: f32) -> u32 {
    let vw = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    if !eng.scene_dirty && vw == eng.viewport_w && eng.styles.len > 0 {
        return eng.scene.len as u32;
    }
    let t0 = hokka_monotonic_us();
    let n = layout_document(eng, viewport_w);
    eng.timings.layout_us += hokka_monotonic_us() - t0;
    n
}

// Returns the last recorded core stage timings in microseconds.
export fn hokka_stage_timings() -> StageTimings {
    if doc_cur == DOC_CHROME {
        return hokka_stage_timings__doc(eng_chrome);
    }
    return hokka_stage_timings__doc(eng_page);
}

// Per-document body of hokka_stage_timings; `eng` is the selected document's engine [M:I1].
fn hokka_stage_timings__doc(eng: Engine&) -> StageTimings {
    eng.timings
}

// Returns the document title extracted during HTML parsing [M:0.5.2§10d].
export fn hokka_doc_title() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_doc_title__doc(eng_chrome);
    }
    return hokka_doc_title__doc(eng_page);
}

// Per-document body of hokka_doc_title; `eng` is the selected document's engine [M:I1].
fn hokka_doc_title__doc(eng: Engine&) -> const u8[:] {
    eng.text_buf[(eng.doc_meta.title_off as i64)..((eng.doc_meta.title_off + eng.doc_meta.title_len) as i64)]
}

// Per-document body of the remaining DocMeta slice reads (batch 36,
// #206); `eng` is the document `doc_id` names [M:I1]. Ranges are the
// `DocMeta` (core/types.goose) off/len pairs stamped by
// `record_element_meta` (core/html.goose) into `text_buf` on every
// parse: lang from `<html lang>`, description/robots from
// `<meta name=... content=...>`, canonical from
// `<link rel=canonical href=...>`. An unstamped field holds a zero
// range and answers "" — the same empty slice the semantic JSON
// document record serializes for it (core/semantic.goose).
fn hokka_doc_lang__doc(eng: Engine&) -> const u8[:] {
    eng.text_buf[(eng.doc_meta.lang_off as i64)..((eng.doc_meta.lang_off + eng.doc_meta.lang_len) as i64)]
}

// Per-document body of the description meta read (batch 36, #206);
// `eng` is the document `doc_id` names [M:I1].
fn hokka_doc_description__doc(eng: Engine&) -> const u8[:] {
    eng.text_buf[(eng.doc_meta.desc_off as i64)..((eng.doc_meta.desc_off + eng.doc_meta.desc_len) as i64)]
}

// Per-document body of the canonical meta read (batch 36, #206);
// `eng` is the document `doc_id` names [M:I1].
fn hokka_doc_canonical__doc(eng: Engine&) -> const u8[:] {
    eng.text_buf[(eng.doc_meta.canonical_off as i64)..((eng.doc_meta.canonical_off + eng.doc_meta.canonical_len) as i64)]
}

// Per-document body of the robots meta read (batch 36, #206);
// `eng` is the document `doc_id` names [M:I1].
fn hokka_doc_robots__doc(eng: Engine&) -> const u8[:] {
    eng.text_buf[(eng.doc_meta.robots_off as i64)..((eng.doc_meta.robots_off + eng.doc_meta.robots_len) as i64)]
}

// Per-document body of the armed transport charset hint read
// (batch 37, #206); `eng` is the document `doc_id` names [M:I1].
// The hint is the `Engine.doc_charset` (`u8[>..]`, core/types.goose)
// label stamped by `hokka_set_doc_charset__doc` — the legacy
// `hokka_set_doc_charset` export and the batch-18 lifecycle text
// op 2 — and consumed then cleared by every `parse_html_into_eng`
// (core/hokka.goose) via `decode_html_to_utf8`. Unlike the
// batch-36 meta ranges it lives in its own buffer, not
// `text_buf`, so it survives the `dom_reset` restamp of `DocMeta`:
// like `budget_bytes` (batch 34) and the sixteen limits
// (batch 35) it is host contract config for the next load, and a
// closed document still reports the hint it was armed with. An
// unarmed document holds an empty buffer and answers "" — the
// same empty slice a just-loaded document answers after its hint
// was consumed.
fn hokka_doc_charset__doc(eng: Engine&) -> const u8[:] {
    eng.doc_charset[..]
}

// Returns total laid-out document content height in pixels.
export fn hokka_content_height() -> f32 {
    if doc_cur == DOC_CHROME {
        return hokka_content_height__doc(eng_chrome);
    }
    return hokka_content_height__doc(eng_page);
}

// Per-document body of hokka_content_height; `eng` is the selected document's engine [M:I1].
fn hokka_content_height__doc(eng: Engine&) -> f32 {
    eng.content_height
}

// Multiplexed per-document content-height read (batch 22, #206).
// Content height is a single f32 laid-out scalar and cannot ride the
// u64 numeric multiplex without loss — the batch-16 numeric op 27
// answers milli-pixels truncated to u64 — so the lossless read gets
// its own float-returning multiplex, mirroring
// hokka_stage_timings_op: the document `doc_id` names' exact height,
// or 0.0 for an unknown doc_id. The legacy selection-bound
// hokka_content_height keeps its exact semantics, and op 27 keeps
// its truncating milli-pixel semantics (both pinned by the batch-22
// judge). Script boundary unchanged: no `__hk_*` prim exposes this
// export (host/js_prims.c has no height prim, #19).
export fn hokka_content_height_op(doc_id: u32) -> f32 {
    if doc_id == DOC_PAGE {
        return hokka_content_height__doc(eng_page);
    }
    if doc_id == DOC_CHROME {
        return hokka_content_height__doc(eng_chrome);
    }
    0.0
}

// Per-document body of hokka_viewport_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_viewport__doc(eng: Engine&) -> ViewportSize {
    ViewportSize { width_px: eng.viewport_w, height_px: viewport_height_px(eng) }
}

// Multiplexed per-document viewport read (batch 29, #206). The
// viewport pair is per-document stamped state (batch 27 routed
// loads stamp width+height before styling), but every legacy
// surface either writes width only (`hokka_load_html`,
// `hokka_layout`, `hokka_recompute_and_layout`, `hokka_append_css`
// return scene counts) or reads the SELECTED document lossily
// (scene JSON carries `"viewport_w"` truncated to i32 and no
// height at all), so a host composing both documents under one
// selection could not read back the geometry it stamped —
// fractional widths truncate, heights are observable only through
// vh side effects. The pair is two f32s and cannot ride the u64
// numeric multiplex without loss, so the read gets its own
// struct-returning multiplex, mirroring `hokka_stage_timings_op`:
// the document `doc_id` names' exact stamped pair (the height
// through `viewport_height_px`, so a width-only document answers
// its standing 700.0 default rather than a raw 0.0), or the zero
// pair for an unknown doc_id. No legacy export changes semantics
// (scene JSON keeps its pinned i32 width — pinned by the batch-29
// judge). Script boundary unchanged: no `__hk_*` prim exposes
// this export (host/js_prims.c has no viewport-read prim, #19).
export fn hokka_viewport_op(doc_id: u32) -> ViewportSize {
    if doc_id == DOC_PAGE {
        return hokka_viewport__doc(eng_page);
    }
    if doc_id == DOC_CHROME {
        return hokka_viewport__doc(eng_chrome);
    }
    ViewportSize { .. }
}

// Per-document body of hokka_root_font_size_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_root_font_size__doc(eng: Engine&) -> f32 {
    eng.root_font_size
}

// Multiplexed per-document root font size read (batch 30, #206). The
// root font size is per-document stamped state — the live rem base
// `calc_units` hands to length resolution, reset to 16.0 and
// restamped from the <html> style on every recompute
// (core/css.goose) — but unlike content height (batch 22) and the
// viewport pair (batch 29) it had no host read at all: a host
// composing both documents under one selection could only derive it
// from a 2rem box's laid-out height. It is a single f32 and cannot
// ride the u64 numeric multiplex without loss (a sub-milli root
// such as `font-size:16.0009px` truncates under any milli-px
// encoding), so the read gets its own float-returning multiplex,
// mirroring `hokka_content_height_op`: the document `doc_id` names'
// exact stamped size (16.0 for a never-recomputed document, whose
// field still holds the default), or 0.0 for an unknown doc_id. No
// legacy export exists for this scalar, so nothing changes
// semantics. Script boundary unchanged: no `__hk_*` prim exposes
// this export (host/js_prims.c has no root-font prim, #19).
export fn hokka_root_font_size_op(doc_id: u32) -> f32 {
    if doc_id == DOC_PAGE {
        return hokka_root_font_size__doc(eng_page);
    }
    if doc_id == DOC_CHROME {
        return hokka_root_font_size__doc(eng_chrome);
    }
    0.0
}

// Per-document body of hokka_doc_mode_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_doc_mode__doc(eng: Engine&, op: u32) -> u64 {
    if op == 0 {
        if eng.quirks == QuirksMode.NoQuirks { return 0; }
        if eng.quirks == QuirksMode.LimitedQuirks { return 1; }
        return 2;
    }
    if op == 1 {
        if eng.scripting == ScriptingMode.Enabled { return 1; }
        return 0;
    }
    if op == 2 { return eng.js_enabled as u64; }
    if op == 3 { return eng.preferred_dark as u64; }
    if op == 4 { return eng.semantic_epoch; }
    if op == 5 { return eng.budget_bytes; }
    if op == 6 { return eng.limits.max_nodes as u64; }
    if op == 7 { return eng.limits.max_attrs as u64; }
    if op == 8 { return eng.limits.max_text_bytes as u64; }
    if op == 9 { return eng.limits.max_atoms as u64; }
    if op == 10 { return eng.limits.max_depth as u64; }
    if op == 11 { return eng.limits.max_tokens as u64; }
    if op == 12 { return eng.limits.max_css_rules as u64; }
    if op == 13 { return eng.limits.max_css_decls as u64; }
    if op == 14 { return eng.limits.max_css_bytes as u64; }
    if op == 15 { return eng.limits.max_stylesheets as u64; }
    if op == 16 { return eng.limits.max_import_depth as u64; }
    if op == 17 { return eng.limits.max_display_cmds as u64; }
    if op == 18 { return eng.limits.max_display_text_bytes as u64; }
    if op == 19 { return eng.limits.max_layout_boxes as u64; }
    if op == 20 { return eng.limits.max_layout_lines as u64; }
    if op == 21 { return eng.limits.max_layout_runs as u64; }
    if op == 22 {
        if eng.canvas_bg_node == NONE_U32 { return 0; }
        return node_handle(eng, eng.canvas_bg_node);
    }
    if op == 23 { return hokka_input_focused_node__doc(eng); }
    0
}

// Multiplexed per-document mode read (batch 31, #206). Quirks mode
// and scripting mode are per-document stamped enums —
// `Engine.quirks` stamped by tb_quirks_for_doctype from the doctype
// token (a missing doctype stamps Quirks), `Engine.scripting`
// stamped from `js_enabled` when the document is parsed — but
// neither had a host read at all: a host composing both documents
// under one selection could only derive quirks from selector
// case-sensitivity and scripting from the <noscript> parsed shape.
// Both are small integers and ride one numeric multiplex
// (`hokka_doc_mode_op`, batch-22/29/30 argument grain — a new
// export, not a widening of the batch-16-pinned
// hokka_doc_state_op): op 0 answers the named document's quirks
// (0 NoQuirks, 1 LimitedQuirks, 2 Quirks — core/limits.goose
// declaration order), op 1 its scripting (0 Disabled, 1 Enabled —
// declaration order), op 2 its live `js_enabled` arming flag (0/1;
// it differs from op 1 between a routed SET_JS_ENABLED and the
// re-parse that consumes it, and a host arming the next load needs
// the live value). Batch 32 widens the same multiplex with op 3:
// the named document's live `preferred_dark` host hint (0/1 — the
// value the next style recompute will read for `color-scheme: light
// dark`; the routed write is batch-18 lifecycle op 4, and until
// this op the hint was observable only through the recomputed
// canvas, batch-16 op 26, which cannot distinguish "light" from
// "never stamped" on a document that does not opt in or has not
// recomputed). Batch 33 widens the same multiplex with op 4: the
// named document's live `semantic_epoch` (the Semantic IR
// snapshot counter stamped into every `ref_epoch` and consumed
// by the batch-12 routed `hokka_semantic_resolve_ref`; advanced
// by exactly 1 per `dom_reset` in that document only — a routed
// reset/load moves only the named document's counter — and read
// here without bumping it). Until this op a host composing both
// documents under one selection could learn an epoch only by
// switching selection and parsing the semantic JSON. Batch 34
// widens the same multiplex with op 5: the named document's live
// `budget_bytes` (the 1 GiB Hokka contract figure
// [M:0.5.2§6.3] stamped into every ledger JSON snapshot and the
// denominator the per-document accounted bytes clip against;
// host contract config like `js_enabled`, so `dom_reset` never
// touches it — it stands at the contract figure across a routed
// reset/load and a closed document still reports it). Until this
// op a host composing both documents under one selection could
// learn a budget only by switching selection and parsing the
// ledger JSON. Batch 35 widens the same multiplex with ops 6-21:
// the named document's sixteen live `Engine.limits`
// (`SandboxLimits`, core/limits.goose) ceilings — `max_nodes`,
// `max_attrs`, `max_text_bytes`, `max_atoms`, `max_depth`,
// `max_tokens`, `max_css_rules`, `max_css_decls`, `max_css_bytes`,
// `max_stylesheets`, `max_import_depth`, `max_display_cmds`,
// `max_display_text_bytes`, `max_layout_boxes`, `max_layout_lines`,
// `max_layout_runs`, in declaration order — restamped by
// `init_document` on every parse and enforced throughout the
// parser, style and semantic walks. Host contract config like
// `budget_bytes`, so `dom_reset` never touches them: they stand at
// the `SandboxLimits { .. }` defaults across a routed reset/load
// and a closed document still reports them. Until these ops a host
// composing both documents under one selection could learn either
// ceiling set only by inferring it from parse failures. Batch 38
// widens the same multiplex with op 22: the named document's
// canvas-background origin node (`Engine.canvas_bg_node`, stamped
// by `resolve_canvas_background` on every style recompute — the
// `<html>` element when its background wins, else the `<body>`
// element when `<html>` is transparent and `<body>` propagates,
// else none — answered as a generational handle minted in that
// document, or 0 when nothing propagated). The companion canvas
// colour already rides batch-16 op 26, but a colour equal to the
// default cannot distinguish an explicit propagation from none,
// and a host composing both documents under one selection could
// learn the origin only by switching selection and re-deriving it
// from the painted scene. Unlike the host-config ops 2/3/5/6-21,
// the origin is stamped document state, so `dom_reset` clears it
// (a closed document answers 0). Batch 40 widens the same
// multiplex with op 23: the named document's focused node
// (`Engine.focus_dense`, stamped by `hokka_input_at__doc` on a
// click and cleared on a miss — a routed AT_IN_DOC and the legacy
// selection-bound `hokka_input_at` alike) answered as a
// generational handle minted in that document, or 0 when no live
// editable control holds focus. The batch-15 focus family routes
// the focus WRITES (AT_IN_DOC / KEY_IN_DOC / SUBMIT_IN_DOC) and
// reads only the boolean (op 1 FOCUSED) plus the VALUE
// (`hokka_dom_focus_op_text` op 2), but the focused node itself had
// no named-document read: a host composing both documents under
// one selection could not tell WHICH control in the other
// document holds focus, or address it by handle, without switching
// selection. The handle rides this u64 multiplex (the batch-38
// precedent) because `hokka_dom_focus_op` returns u32. The body
// applies the same `is_live` + `is_editable` gate op 1 uses, so a
// destroyed or unlinked control answers 0, and `dom_reset` clears
// the dense index, so a closed document answers 0. An unknown
// doc_id answers all-zeros and an unknown op answers 0; neither
// mutates either engine. No legacy read export exists for this
// handle (only the boolean `hokka_input_focused`), so nothing
// changes semantics.
// Script boundary unchanged: no `__hk_*` prim exposes this export
// (host/js_prims.c has no mode prim, #19).
export fn hokka_doc_mode_op(op: u32, doc_id: u32) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_doc_mode__doc(eng_page, op);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_mode__doc(eng_chrome, op);
    }
    0
}

// Returns the resolved ARGB viewport canvas background color (CSS Backgrounds §2.11.2) [M:0.5.2§10b].
export fn hokka_canvas_bg_color() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_canvas_bg_color__doc(eng_chrome);
    }
    return hokka_canvas_bg_color__doc(eng_page);
}

// Per-document body of hokka_canvas_bg_color; `eng` is the selected document's engine [M:I1].
fn hokka_canvas_bg_color__doc(eng: Engine&) -> u32 {
    eng.canvas_bg
}

// Sets host dark-appearance hint used only when a page opts into `color-scheme: light dark`.
export fn hokka_set_preferred_dark(is_dark: u8) {
    if doc_cur == DOC_CHROME {
        hokka_set_preferred_dark__doc(eng_chrome, is_dark);
        return;
    }
    hokka_set_preferred_dark__doc(eng_page, is_dark);
}

// Per-document body of hokka_set_preferred_dark; `eng` is the selected document's engine [M:I1].
fn hokka_set_preferred_dark__doc(eng: Engine&, is_dark: u8) {
    let next: u8 = if is_dark != 0 { 1 } else { 0 };
    if eng.preferred_dark != next {
        eng.preferred_dark = next;
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
}

// Hit-tests `(x, y)` against Scene IR and returns the enclosing link href, or empty [M:M2].
export fn hokka_hit_test_href(x: f32, y: f32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_hit_test_href__doc(eng_chrome, x, y);
    }
    return hokka_hit_test_href__doc(eng_page, x, y);
}

// Per-document body of hokka_hit_test_href; `eng` is the selected document's engine [M:I1].
fn hokka_hit_test_href__doc(eng: Engine&, x: f32, y: f32) -> const u8[:] {
    hit_test_href(eng, x, y)
}

// Returns attribute `name` of the element under `(x, y)` (or its nearest ancestor
// carrying it) in the selected document, or "" — e.g. chrome's data-hokka-command.
//
// Called by   host input routing for the chrome document (#197).
// Returns     a slice valid until the next Goose call; "" when nothing matches.
// Cost        O(scene items + tree depth).
// See         [M:HOKKA_UI]
export fn hokka_hit_test_attr(x: f32, y: f32, name: const u8[:]) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hit_test_attr(eng_chrome, x, y, name);
    }
    return hit_test_attr(eng_page, x, y, name);
}

// Resolves relative URL `rel` against `base` into eng.out_buf [M:M2].
export fn hokka_url_resolve(base: const u8[:], rel: const u8[:]) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_url_resolve__doc(eng_chrome, base, rel);
    }
    return hokka_url_resolve__doc(eng_page, base, rel);
}

// Per-document body of hokka_url_resolve; `eng` is the selected document's engine [M:I1].
fn hokka_url_resolve__doc(eng: Engine&, base: const u8[:], rel: const u8[:]) -> const u8[:] {
    url_resolve(eng, base, rel);
    eng.out_buf[..]
}

// Returns the number of external <link rel="stylesheet"> hrefs discovered during parse [M:M2].
export fn hokka_ext_css_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_ext_css_count__doc(eng_chrome);
    }
    return hokka_ext_css_count__doc(eng_page);
}

// Per-document body of hokka_ext_css_count; `eng` is the selected document's engine [M:I1].
fn hokka_ext_css_count__doc(eng: Engine&) -> u32 {
    eng.ext_css.len as u32
}

// Returns the href slice for external stylesheet `idx`.
export fn hokka_ext_css_href(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_ext_css_href__doc(eng_chrome, idx);
    }
    return hokka_ext_css_href__doc(eng_page, idx);
}

// Per-document body of hokka_ext_css_href; `eng` is the selected document's engine [M:I1].
fn hokka_ext_css_href__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.ext_css.len else { return ""; }
    let a .= eng.ext_css[idx];
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Appends fetched external CSS bytes, recomputes styles, and re-layouts for `viewport_w` [M:M2].
export fn hokka_append_css(css: const u8[:], viewport_w: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_append_css__doc(eng_chrome, css, viewport_w);
    }
    return hokka_append_css__doc(eng_page, css, viewport_w);
}

// Per-document body of hokka_append_css; `eng` is the selected document's engine [M:I1].
fn hokka_append_css__doc(eng: Engine&, css: const u8[:], viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    if css.len > 0 {
        eng.css_buf.append(css);
        eng.css_buf.push(10);
        let t0 = hokka_monotonic_us();
        css_compute_styles(eng);
        eng.semantic_dirty = true;
        let t1 = hokka_monotonic_us();
        let n = layout_document(eng, viewport_w);
        let t2 = hokka_monotonic_us();
        eng.timings.css_compute_us += t1 - t0;
        eng.timings.layout_us += t2 - t1;
        return n;
    }
    eng.scene.len as u32
}

// Appends fetched external CSS bytes WITHOUT restyling; call hokka_recompute_and_layout once
// after the last sheet so big sheets (e.g. Wikipedia) are cascaded one time, not per sheet [M:M2].
export fn hokka_css_add(css: const u8[:]) {
    if doc_cur == DOC_CHROME {
        hokka_css_add__doc(eng_chrome, css);
        return;
    }
    hokka_css_add__doc(eng_page, css);
}

// Per-document body of hokka_css_add; `eng` is the selected document's engine [M:I1].
fn hokka_css_add__doc(eng: Engine&, css: const u8[:]) {
    if css.len > 0 {
        eng.css_buf.append(css);
        eng.css_buf.push(10);
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
}

// Returns the number of <script> entries captured during HTML parsing [M:M3].
export fn hokka_script_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_script_count__doc(eng_chrome);
    }
    return hokka_script_count__doc(eng_page);
}

// Per-document body of hokka_script_count; `eng` is the selected document's engine [M:I1].
fn hokka_script_count__doc(eng: Engine&) -> u32 {
    eng.scripts.len as u32
}

// Returns 1 if script `idx` was declared with `type="module"`, else 0 [M:M3].
export fn hokka_script_is_module(idx: u32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_script_is_module__doc(eng_chrome, idx);
    }
    return hokka_script_is_module__doc(eng_page, idx);
}

// Per-document body of hokka_script_is_module; `eng` is the selected document's engine [M:I1].
fn hokka_script_is_module__doc(eng: Engine&, idx: u32) -> u32 {
    guard idx < eng.script_flags.len else { return 0; }
    eng.script_flags[idx]
}

// Returns external src URL of script `idx` (empty for inline scripts).
export fn hokka_script_src(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_script_src__doc(eng_chrome, idx);
    }
    return hokka_script_src__doc(eng_page, idx);
}

// Per-document body of hokka_script_src; `eng` is the selected document's engine [M:I1].
fn hokka_script_src__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.name_len == 0 { return ""; }
    eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)]
}

// Returns inline or populated external source code of script `idx`.
export fn hokka_script_code(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_script_code__doc(eng_chrome, idx);
    }
    return hokka_script_code__doc(eng_page, idx);
}

// Per-document body of hokka_script_code; `eng` is the selected document's engine [M:I1].
fn hokka_script_code__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Populates fetched external <script src> source code for script `idx` [M:M3].
export fn hokka_script_set_code(idx: u32, code: const u8[:]) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_script_set_code__doc(eng_chrome, idx, code);
    }
    return hokka_script_set_code__doc(eng_page, idx, code);
}

// Per-document body of hokka_script_set_code; `eng` is the selected document's engine [M:I1].
fn hokka_script_set_code__doc(eng: Engine&, idx: u32, code: const u8[:]) -> u32 {
    guard idx < eng.scripts.len else { return 0; }
    let off = eng.text_buf.len as u32;
    eng.text_buf.append(code);
    eng.scripts[idx].val_off = off;
    eng.scripts[idx].val_len = code.len as u32;
    1
}

// --- Scene IR read API (consumed by macOS WebGPU renderer and headless CLI) ---

// Returns the number of persistent Scene IR items [M:I9] [M:0.5.2§10b].
export fn hokka_scene_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_scene_count__doc(eng_chrome);
    }
    return hokka_scene_count__doc(eng_page);
}

// Per-document body of hokka_scene_count; `eng` is the selected document's engine [M:I1].
fn hokka_scene_count__doc(eng: Engine&) -> u32 {
    eng.scene.len as u32
}

// Returns Scene IR item `idx` by value (or an empty item if out of range).
export fn hokka_scene_item(idx: u32) -> SceneItem {
    if doc_cur == DOC_CHROME {
        return hokka_scene_item__doc(eng_chrome, idx);
    }
    return hokka_scene_item__doc(eng_page, idx);
}

// Per-document body of hokka_scene_item; `eng` is the selected document's engine [M:I1].
fn hokka_scene_item__doc(eng: Engine&, idx: u32) -> SceneItem {
    guard idx < eng.scene.len else { return SceneItem { .. }; }
    eng.scene[idx]
}

// Returns the UTF-8 text slice referenced by Scene IR item `idx`.
export fn hokka_scene_text(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_scene_text__doc(eng_chrome, idx);
    }
    return hokka_scene_text__doc(eng_page, idx);
}

// Per-document body of hokka_scene_text; `eng` is the selected document's engine [M:I1].
fn hokka_scene_text__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.scene.len else { return ""; }
    let it .= eng.scene[idx];
    if it.text_len == 0 { return ""; }
    let s = it.text_off as i64;
    let e = (it.text_off + it.text_len) as i64;
    if e > eng.text_buf.len { return ""; }
    eng.text_buf[s..e]
}

// Returns the CSS font-family list slice for Scene IR item `idx` [M:0.5.2§10b].
export fn hokka_scene_font_family(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_scene_font_family__doc(eng_chrome, idx);
    }
    return hokka_scene_font_family__doc(eng_page, idx);
}

// Per-document body of hokka_scene_font_family; `eng` is the selected document's engine [M:I1].
fn hokka_scene_font_family__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.scene.len else { return ""; }
    let it .= eng.scene[idx];
    if it.font_family_len == 0 { return ""; }
    let s = it.font_family_off as i64;
    let e = (it.font_family_off + it.font_family_len) as i64;
    if e > eng.text_buf.len { return ""; }
    eng.text_buf[s..e]
}

// Returns the number of @font-face declarations parsed in the current document [M:0.5.2§10b].
export fn hokka_font_face_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_font_face_count__doc(eng_chrome);
    }
    return hokka_font_face_count__doc(eng_page);
}

// Per-document body of hokka_font_face_count; `eng` is the selected document's engine [M:I1].
fn hokka_font_face_count__doc(eng: Engine&) -> u32 {
    eng.font_faces.len as u32
}

// Returns the family name for @font-face entry `idx`.
export fn hokka_font_face_family(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_font_face_family__doc(eng_chrome, idx);
    }
    return hokka_font_face_family__doc(eng_page, idx);
}

// Per-document body of hokka_font_face_family; `eng` is the selected document's engine [M:I1].
fn hokka_font_face_family__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.font_faces.len else { return ""; }
    let a .= eng.font_faces[idx];
    eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)]
}

// Returns the src URL for @font-face entry `idx`.
export fn hokka_font_face_src(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_font_face_src__doc(eng_chrome, idx);
    }
    return hokka_font_face_src__doc(eng_page, idx);
}

// Per-document body of hokka_font_face_src; `eng` is the selected document's engine [M:I1].
fn hokka_font_face_src__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.font_faces.len else { return ""; }
    let a .= eng.font_faces[idx];
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Returns the number of <img> elements with src discovered during HTML parsing [M:M1c].
export fn hokka_image_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_image_count__doc(eng_chrome);
    }
    return hokka_image_count__doc(eng_page);
}

// Per-document body of hokka_image_count; `eng` is the selected document's engine [M:I1].
fn hokka_image_count__doc(eng: Engine&) -> u32 {
    eng.images.len as u32
}

// Returns the src URL slice for discovered <img> entry `idx`.
export fn hokka_image_src(idx: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_image_src__doc(eng_chrome, idx);
    }
    return hokka_image_src__doc(eng_page, idx);
}

// Per-document body of hokka_image_src; `eng` is the selected document's engine [M:I1].
fn hokka_image_src__doc(eng: Engine&, idx: u32) -> const u8[:] {
    guard idx < eng.images.len else { return ""; }
    let im .= eng.images[idx];
    eng.text_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)]
}

// Records decoded image id, intrinsic dimensions and decoded variant dimensions
// (or failed=1) from the host decoder [M:Y8] [M:M1c].
export fn hokka_image_set_meta_decoded(idx: u32, img_id: u32, nat_w: u32, nat_h: u32,
                                       dec_w: u32, dec_h: u32, failed: u8) {
    if doc_cur == DOC_CHROME {
        hokka_image_set_meta_decoded__doc(eng_chrome, idx, img_id, nat_w, nat_h, dec_w, dec_h, failed);
        return;
    }
    hokka_image_set_meta_decoded__doc(eng_page, idx, img_id, nat_w, nat_h, dec_w, dec_h, failed);
}

// Per-document body of hokka_image_set_meta_decoded; `eng` is the selected document's engine [M:I1].
fn hokka_image_set_meta_decoded__doc(eng: Engine&, idx: u32, img_id: u32, nat_w: u32, nat_h: u32,
                                       dec_w: u32, dec_h: u32, failed: u8) {
    guard idx < eng.images.len else { return; }
    let im .= eng.images[idx];
    if im.img_id == img_id && im.nat_w == nat_w && im.nat_h == nat_h &&
       im.dec_w == dec_w && im.dec_h == dec_h && im.failed == failed {
        return;
    }
    eng.images[idx].img_id = img_id;
    eng.images[idx].nat_w = nat_w;
    eng.images[idx].nat_h = nat_h;
    eng.images[idx].dec_w = dec_w;
    eng.images[idx].dec_h = dec_h;
    eng.images[idx].failed = failed;
    eng.scene_dirty = true;
}

// Back-compat wrapper: old hosts decode at intrinsic size.
export fn hokka_image_set_meta(idx: u32, img_id: u32, nat_w: u32, nat_h: u32, failed: u8) {
    if doc_cur == DOC_CHROME {
        hokka_image_set_meta__doc(eng_chrome, idx, img_id, nat_w, nat_h, failed);
        return;
    }
    hokka_image_set_meta__doc(eng_page, idx, img_id, nat_w, nat_h, failed);
}

// Per-document body of hokka_image_set_meta; `eng` is the selected document's engine [M:I1].
fn hokka_image_set_meta__doc(eng: Engine&, idx: u32, img_id: u32, nat_w: u32, nat_h: u32, failed: u8) {
    hokka_image_set_meta_decoded__doc(eng, idx, img_id, nat_w, nat_h, nat_w, nat_h, failed);
}

// --- Semantic IR & diagnostic dumps ---

// Builds Semantic IR on demand and returns the semantic node count [M:0.5.2§10d].
export fn hokka_semantic_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_semantic_count__doc(eng_chrome);
    }
    return hokka_semantic_count__doc(eng_page);
}

// Per-document body of hokka_semantic_count; `eng` is the selected document's engine [M:I1].
fn hokka_semantic_count__doc(eng: Engine&) -> u32 {
    ensure_semantic(eng);
    eng.semantic.len as u32
}

// Resolves an eN ref (N passed as a 64-bit handle) with its snapshot's
// ref_epoch. Returns 0 for hidden, detached, disabled, or obsolete refs.
// Routes by the handle's document tag (batch-12 routing, #206): the ref
// resolves against the owning document's epoch and Semantic IR from
// either selection; a handle neither engine owns resolves 0.
export fn hokka_semantic_resolve_ref(epoch: u64, handle: u64) -> u64 {
    if handle_doc_id(eng_page, handle) != DOC_ID_INVALID {
        return hokka_semantic_resolve_ref__doc(eng_page, epoch, handle);
    }
    if handle_doc_id(eng_chrome, handle) != DOC_ID_INVALID {
        return hokka_semantic_resolve_ref__doc(eng_chrome, epoch, handle);
    }
    0
}

// Per-document body of hokka_semantic_resolve_ref; `eng` owns handle `handle` [M:I1].
fn hokka_semantic_resolve_ref__doc(eng: Engine&, epoch: u64, handle: u64) -> u64 {
    resolve_semantic_ref(eng, epoch, handle)
}

// Returns Semantic IR as one tab-separated line per node with boxes and the
// nearest-ancestor value of `attr_name`, for platform a11y bridges [M:0.5.2§10d].
export fn hokka_semantic_table(attr_name: const u8[:]) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        semantic_table(eng_chrome, attr_name);
        return eng_chrome.out_buf[..];
    }
    semantic_table(eng_page, attr_name);
    return eng_page.out_buf[..];
}

// Returns Semantic IR + Document record serialized as UTF-8 JSON [M:M1c].
export fn hokka_semantic_json() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_semantic_json__doc(eng_chrome);
    }
    return hokka_semantic_json__doc(eng_page);
}

// Per-document body of hokka_semantic_json; `eng` is the selected document's engine [M:I1].
fn hokka_semantic_json__doc(eng: Engine&) -> const u8[:] {
    semantic_to_json(eng);
    eng.out_buf[..]
}

// Returns Scene IR serialized as UTF-8 JSON.
export fn hokka_scene_json() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_scene_json__doc(eng_chrome);
    }
    return hokka_scene_json__doc(eng_page);
}

// Per-document body of hokka_scene_json; `eng` is the selected document's engine [M:I1].
fn hokka_scene_json__doc(eng: Engine&) -> const u8[:] {
    scene_to_json(eng);
    eng.out_buf[..]
}

// Returns human-readable Indexed DOM dump.
export fn hokka_dom_dump() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_dom_dump__doc(eng_chrome);
    }
    return hokka_dom_dump__doc(eng_page);
}

// Per-document body of hokka_dom_dump; `eng` is the selected document's engine [M:I1].
fn hokka_dom_dump__doc(eng: Engine&) -> const u8[:] {
    dom_to_text(eng);
    eng.out_buf[..]
}

// Returns Indexed DOM in html5lib tree-construction format (#96, #99).
export fn hokka_html5lib_tree_dump() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_html5lib_tree_dump__doc(eng_chrome);
    }
    return hokka_html5lib_tree_dump__doc(eng_page);
}

// Per-document body of hokka_html5lib_tree_dump; `eng` is the selected document's engine [M:I1].
fn hokka_html5lib_tree_dump__doc(eng: Engine&) -> const u8[:] {
    eng.out_buf.clear();
    let _ = format_html5lib_tree(eng, eng.out_buf);
    eng.out_buf[..]
}

// Runs the WHATWG HTML5 tokenizer and writes html5lib JSON array into eng.out_buf (#98).
// state_id: 0=data, 1=rcdata, 2=rawtext, 3=script, 4=plaintext, 5=cdata.
export fn hokka_html5lib_tokens(src: const u8[:], state_id: u32, last_tag: const u8[:]) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_html5lib_tokens__doc(eng_chrome, src, state_id, last_tag);
    }
    return hokka_html5lib_tokens__doc(eng_page, src, state_id, last_tag);
}

// Per-document body of hokka_html5lib_tokens; `eng` is the selected document's engine [M:I1].
fn hokka_html5lib_tokens__doc(eng: Engine&, src: const u8[:], state_id: u32, last_tag: const u8[:]) -> const u8[:] {
    eng.out_buf.clear();
    let st = if state_id == 1 { TokState.RcData }
        else if state_id == 2 { TokState.RawText }
        else if state_id == 3 { TokState.ScriptData }
        else if state_id == 4 { TokState.Plaintext }
        else if state_id == 5 { TokState.CdataSection }
        else { TokState.Data };
    let err = format_html5lib_tokens(src, st, last_tag, eng.out_buf);
    if err != AnserError.Ok {
        eng.out_buf.clear();
    }
    eng.out_buf[..]
}

// Returns shared style table size (for deduplication verification) [M:I6].
export fn hokka_style_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_style_count__doc(eng_chrome);
    }
    return hokka_style_count__doc(eng_page);
}

// Per-document body of hokka_style_count; `eng` is the selected document's engine [M:I1].
fn hokka_style_count__doc(eng: Engine&) -> u32 {
    eng.styles.len as u32
}

// Returns parsed CSS rule count.
export fn hokka_css_rule_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_css_rule_count__doc(eng_chrome);
    }
    return hokka_css_rule_count__doc(eng_page);
}

// Per-document body of hokka_css_rule_count; `eng` is the selected document's engine [M:I1].
fn hokka_css_rule_count__doc(eng: Engine&) -> u32 {
    eng.css_rules.len as u32
}

// --- Indexed DOM, generational handles, compaction, and trim ---

// Returns the number of node slots currently in eng.nodes.
export fn hokka_dom_node_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_node_count__doc(eng_chrome);
    }
    return hokka_dom_node_count__doc(eng_page);
}

// Per-document body of hokka_dom_node_count; `eng` is the selected document's engine [M:I1].
fn hokka_dom_node_count__doc(eng: Engine&) -> u32 {
    eng.nodes.len as u32
}

// Creates a new element node with `tag` and appends it to `parent_h` (0 for root).
// Returns the new node's 64-bit generational handle.
// Resolves a non-zero `parent_h` in the engine its document tag names
// (batch-12 routing, #206), so a trusted host driver attaching under a
// page parent while chrome is selected mints in the page document;
// parent 0 keeps minting in the selected document. A parent neither
// engine owns (stale/foreign) answers 0 and mints nothing.
export fn hokka_dom_create_element(parent_h: u64, tag: u16) -> u64 {
    if parent_h != 0 {
        if handle_doc_id(eng_page, parent_h) != DOC_ID_INVALID {
            return hokka_dom_create_element__doc(eng_page, parent_h, tag);
        }
        if handle_doc_id(eng_chrome, parent_h) != DOC_ID_INVALID {
            return hokka_dom_create_element__doc(eng_chrome, parent_h, tag);
        }
        return 0;
    }
    if doc_cur == DOC_CHROME {
        return hokka_dom_create_element__doc(eng_chrome, parent_h, tag);
    }
    return hokka_dom_create_element__doc(eng_page, parent_h, tag);
}

// Per-document body of hokka_dom_create_element; `eng` owns a non-zero
// `parent_h`, or is the selected document when `parent_h` is 0 [M:I1].
fn hokka_dom_create_element__doc(eng: Engine&, parent_h: u64, tag: u16) -> u64 {
    let dense = alloc_node(eng, NODE_ELEMENT, tag);
    eng.nodes[dense].html_tag = lookup_html_tag(tag_name(tag));
    if parent_h != 0 {
        let p = resolve_handle(eng, parent_h);
        if p != NONE_U32 { append_child(eng, p, dense); }
    } else if eng.doc_root == NONE_U32 {
        eng.doc_root = dense;
    }
    node_handle(eng, dense)
}

// Detaches a node from its parent while keeping its generational handle valid [M:0.5.2§5].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206), so a trusted host record can dismantle a node of either
// document from either selection; a handle neither engine owns
// (null/stale/foreign) answers 0. Script-reachable prims stay gated on
// the selected document in host/js_prims.c (batch-10 forged-handle gate).
export fn hokka_dom_unlink(h: u64) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_unlink__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_unlink__doc(eng_chrome, h);
    }
    0
}

// Per-document body of hokka_dom_unlink; `eng` is the selected document's engine [M:I1].
fn hokka_dom_unlink__doc(eng: Engine&, h: u64) -> u32 {
    let dense = resolve_handle(eng, h);
    guard dense != NONE_U32 else { return 0; }
    if unlink_node(eng, dense) { 1 } else { 0 }
}

// Destroys all descendants of `h` (host-owned subtrees only, e.g. chrome UI
// panels; handles into it go stale) and returns how many died [M:HANDLE].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns answers 0.
export fn hokka_dom_destroy_children(h: u64) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_destroy_children__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_destroy_children__doc(eng_chrome, h);
    }
    0
}

// Per-document body of hokka_dom_destroy_children; `eng` is the selected document's engine [M:I1].
fn hokka_dom_destroy_children__doc(eng: Engine&, h: u64) -> u32 {
    let dense = resolve_handle(eng, h);
    guard dense != NONE_U32 else { return 0; }
    destroy_children(eng, dense)
}

// Destroys a node and bumps its slot generation so stale handles fail [M:HANDLE].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns answers 0.
export fn hokka_dom_destroy(h: u64) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_destroy__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_destroy__doc(eng_chrome, h);
    }
    0
}

// Per-document body of hokka_dom_destroy; `eng` is the selected document's engine [M:I1].
fn hokka_dom_destroy__doc(eng: Engine&, h: u64) -> u32 {
    let dense = resolve_handle(eng, h);
    guard dense != NONE_U32 else { return 0; }
    if destroy_node(eng, dense) { 1 } else { 0 }
}

// Returns 1 if generational handle `h` still refers to a live node, else 0.
// Resolves `h` in the engine its document tag names (batch-9 routing,
// #206), so a handle carried across a selection still reports live;
// a handle neither engine owns (null/stale/foreign) reports 0.
export fn hokka_dom_is_alive(h: u64) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_is_alive__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_is_alive__doc(eng_chrome, h);
    }
    0
}

// Per-document body of hokka_dom_is_alive; `eng` owns handle `h` [M:I1].
fn hokka_dom_is_alive__doc(eng: Engine&, h: u64) -> u32 {
    if resolve_handle(eng, h) != NONE_U32 { 1 } else { 0 }
}

// Finds first live element by `id` attribute; returns generational handle or 0 [M:M3].
export fn hokka_dom_get_by_id(id: const u8[:]) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_get_by_id__doc(eng_chrome, id);
    }
    return hokka_dom_get_by_id__doc(eng_page, id);
}

// Per-document body of hokka_dom_get_by_id; `eng` is the selected document's engine [M:I1].
fn hokka_dom_get_by_id__doc(eng: Engine&, id: const u8[:]) -> u64 {
    find_element_by_id(eng, id)
}

// Finds first live element matching CSS selector (`#id`, `.class`, or `tag`); returns handle or 0 [M:M3].
export fn hokka_dom_query_selector(sel: const u8[:]) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_query_selector__doc(eng_chrome, sel);
    }
    return hokka_dom_query_selector__doc(eng_page, sel);
}

// Per-document body of hokka_dom_query_selector; `eng` is the selected document's engine [M:I1].
fn hokka_dom_query_selector__doc(eng: Engine&, sel: const u8[:]) -> u64 {
    for i in eng.nodes.len {
        if eng.nodes[i].kind != NODE_ELEMENT { continue; }
        if (eng.nodes[i].flags & (NODE_FLAG_DEAD | NODE_FLAG_DETACHED)) != 0 { continue; }
        if match_selector(eng, i as u32, sel) {
            return node_handle(eng, i as u32);
        }
    }
    0
}

// Creates a new element node by tag name string (e.g. "div", "p") and returns its handle [M:M3].
export fn hokka_dom_create_by_name(tag_str: const u8[:]) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_create_by_name__doc(eng_chrome, tag_str);
    }
    return hokka_dom_create_by_name__doc(eng_page, tag_str);
}

// Per-document body of hokka_dom_create_by_name; `eng` is the selected document's engine [M:I1].
fn hokka_dom_create_by_name__doc(eng: Engine&, tag_str: const u8[:]) -> u64 {
    let tag = lookup_tag(tag_str);
    let dense = alloc_node(eng, NODE_ELEMENT, tag);
    eng.nodes[dense].html_tag = lookup_html_tag(tag_str);
    node_handle(eng, dense)
}

// Appends `child_h` as the last child of `parent_h` (unlinking from any old parent first) [M:M3].
// Resolves both handles in the engine their document tags name
// (batch-11 routing, #206): the append runs only when parent and child
// name the same live document; a mixed-document pair answers 0 and
// changes nothing in either tree.
export fn hokka_dom_append_child(parent_h: u64, child_h: u64) -> u32 {
    if handle_pair_doc_id(eng_page, parent_h, child_h) != DOC_ID_INVALID {
        return hokka_dom_append_child__doc(eng_page, parent_h, child_h);
    }
    if handle_pair_doc_id(eng_chrome, parent_h, child_h) != DOC_ID_INVALID {
        return hokka_dom_append_child__doc(eng_chrome, parent_h, child_h);
    }
    0
}

// Per-document body of hokka_dom_append_child; `eng` is the selected document's engine [M:I1].
fn hokka_dom_append_child__doc(eng: Engine&, parent_h: u64, child_h: u64) -> u32 {
    let p = resolve_handle(eng, parent_h);
    let c = resolve_handle(eng, child_h);
    guard p != NONE_U32 && c != NONE_U32 && p != c else { return 0; }
    if eng.nodes[c].parent != NONE_U32 { let _ = unlink_node(eng, c); }
    append_child(eng, p, c);
    1
}

// Returns the textContent of handle `h` in eng.out_buf [M:M3].
// Resolves `h` in the engine its document tag names (batch-9 routing,
// #206), so a handle carried across a selection still reads its own
// text; a handle neither engine owns (null/stale/foreign) reads "".
export fn hokka_dom_get_text(h: u64) -> const u8[:] {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_get_text__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_get_text__doc(eng_chrome, h);
    }
    ""
}

// Per-document body of hokka_dom_get_text; `eng` owns handle `h` [M:I1].
fn hokka_dom_get_text__doc(eng: Engine&, h: u64) -> const u8[:] {
    eng.out_buf.clear();
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return ""; }
    collect_raw_text(eng, d);
    eng.out_buf[..]
}

// Sets the textContent of handle `h`, invalidating layout and Semantic IR [M:M3].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns answers 0.
export fn hokka_dom_set_text(h: u64, txt: const u8[:]) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_set_text__doc(eng_page, h, txt);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_set_text__doc(eng_chrome, h, txt);
    }
    0
}

// Per-document body of hokka_dom_set_text; `eng` is the selected document's engine [M:I1].
fn hokka_dom_set_text__doc(eng: Engine&, h: u64, txt: const u8[:]) -> u32 {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return 0; }
    if set_node_text(eng, d, txt) { 1 } else { 0 }
}

// Gets attribute `name` on handle `h` (exact match) [M:M3].
// Resolves `h` in the engine its document tag names (batch-9 routing,
// #206), so a handle carried across a selection still reads its own
// attribute; a handle neither engine owns (null/stale/foreign) reads "".
export fn hokka_dom_get_attr(h: u64, name: const u8[:]) -> const u8[:] {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_get_attr__doc(eng_page, h, name);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_get_attr__doc(eng_chrome, h, name);
    }
    ""
}

// Per-document body of hokka_dom_get_attr; `eng` owns handle `h` [M:I1].
fn hokka_dom_get_attr__doc(eng: Engine&, h: u64, name: const u8[:]) -> const u8[:] {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return ""; }
    let a = find_attr_exact(eng, d, name);
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Sets attribute `name` to `val` on handle `h`, invalidating style/layout [M:M3].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns answers 0.
export fn hokka_dom_set_attr(h: u64, name: const u8[:], val: const u8[:]) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_set_attr__doc(eng_page, h, name, val);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_set_attr__doc(eng_chrome, h, name, val);
    }
    0
}

// Per-document body of hokka_dom_set_attr; `eng` is the selected document's engine [M:I1].
fn hokka_dom_set_attr__doc(eng: Engine&, h: u64, name: const u8[:], val: const u8[:]) -> u32 {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return 0; }
    if set_attr(eng, d, name, val, lookup_atom(eng, name)) { 1 } else { 0 }
}

// Returns the element tag name or processing instruction target for handle `h` [M:M3].
// Resolves `h` in the engine its document tag names (batch-9 routing,
// #206), so a handle carried across a selection still reads its own
// tag; a handle neither engine owns (null/stale/foreign) reads "".
export fn hokka_dom_tag_name(h: u64) -> const u8[:] {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_tag_name__doc(eng_page, h);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_tag_name__doc(eng_chrome, h);
    }
    ""
}

// Per-document body of hokka_dom_tag_name; `eng` owns handle `h` [M:I1].
fn hokka_dom_tag_name__doc(eng: Engine&, h: u64) -> const u8[:] {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return ""; }
    if eng.nodes[d].kind == NODE_PI { return node_tag_name(eng, d); }
    if eng.nodes[d].kind == NODE_ELEMENT && eng.nodes[d].text_len > 0 {
        let s = eng.nodes[d].text_off as i64;
        let e = (eng.nodes[d].text_off + eng.nodes[d].text_len) as i64;
        if e <= eng.text_buf.len { return eng.text_buf[s..e]; }
    }
    if eng.nodes[d].kind == NODE_ELEMENT && eng.nodes[d].tag == TAG_UNKNOWN
        && (eng.nodes[d].html_tag != HtmlTag.Unknown || eng.nodes[d].tag_atom != ATOM_NONE) {
        return node_tag_name(eng, d);
    }
    tag_name(eng.nodes[d].tag)
}

// Returns the generational handle of the parsed document root node, or 0 [M:I6].
export fn hokka_dom_doc_root() -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_doc_root__doc(eng_chrome);
    }
    return hokka_dom_doc_root__doc(eng_page);
}

// Per-document body of hokka_dom_doc_root; `eng` is the selected document's engine [M:I1].
fn hokka_dom_doc_root__doc(eng: Engine&) -> u64 {
    if eng.doc_root == NONE_U32 { return 0; }
    node_handle(eng, eng.doc_root)
}

// Creates any DOM node kind (Document/Element/Text/Comment/Doctype/Fragment/PI) [M:I6].
export fn hokka_dom_create_node(kind: u32, name: const u8[:], data: const u8[:]) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_dom_create_node__doc(eng_chrome, kind, name, data);
    }
    return hokka_dom_create_node__doc(eng_page, kind, name, data);
}

// Per-document body of hokka_dom_create_node; `eng` is the selected document's engine [M:I1].
fn hokka_dom_create_node__doc(eng: Engine&, kind: u32, name: const u8[:], data: const u8[:]) -> u64 {
    let k = kind as u8;
    var tag: u16 = TAG_UNKNOWN;
    if k == NODE_ELEMENT {
        tag = lookup_tag(name);
    }
    let dense = alloc_node(eng, k, tag);
    if k == NODE_ELEMENT {
        if name.len > 0 { let _ = set_node_data(eng, dense, name); }
    } else if k == NODE_PI || k == NODE_TEXT || k == NODE_COMMENT {
        if data.len > 0 { let _ = set_node_data(eng, dense, data); }
    } else if data.len > 0 {
        let _ = set_node_data(eng, dense, data);
    } else if name.len > 0 {
        let _ = set_node_data(eng, dense, name);
    }
    node_handle(eng, dense)
}

// Multiplexed document query (batch 15, #206): op 0=get_element_by_id,
// 1=query_selector, 2=doc_root, 3=create_by_name (text names the tag),
// 4=create_node (text is the kind-`kind` node's name/data; see
// hokka_dom_create_node), 5=create_root (batch 23: an unparented element
// of tag `kind` — `kind` is the raw u16 tag id, e.g. 9 for div;
// delegates to hokka_dom_create_element__doc(eng, 0, tag), so it stamps
// the named document's doc_root when that document has none and mints
// detached otherwise). Op 4 carries one slice only; the full
// two-slice hokka_dom_create_node(kind, name, data) route is op 2 of
// hokka_doc_url_op_text (batch 24, pinned by its judge). `doc_id`
// names the document explicitly
// (DOC_PAGE/DOC_CHROME) instead of following doc_cur, so a trusted host
// driver can query or mint in either live document from either
// selection; the legacy unrooted exports above keep their exact
// selection-bound semantics. An unknown doc_id or op answers 0 and
// mints nothing. Script boundary unchanged: no `__hk_*` prim exposes
// this export (host/js_prims.c gate unaffected, #19).
export fn hokka_dom_doc_query(op: u32, doc_id: u32, text: const u8[:], kind: u32) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_dom_doc_query__doc(eng_page, op, text, kind);
    }
    if doc_id == DOC_CHROME {
        return hokka_dom_doc_query__doc(eng_chrome, op, text, kind);
    }
    0
}

// Per-document body of hokka_dom_doc_query; `eng` is the document `doc_id` names [M:I1].
fn hokka_dom_doc_query__doc(eng: Engine&, op: u32, text: const u8[:], kind: u32) -> u64 {
    if op == 0 { return hokka_dom_get_by_id__doc(eng, text); }
    if op == 1 { return hokka_dom_query_selector__doc(eng, text); }
    if op == 2 { return hokka_dom_doc_root__doc(eng); }
    if op == 3 { return hokka_dom_create_by_name__doc(eng, text); }
    if op == 4 { return hokka_dom_create_node__doc(eng, kind, text, ""); }
    if op == 5 { return hokka_dom_create_element__doc(eng, 0, kind as u16); }
    0
}

// Multiplexed per-document focus query (batch 15, #206). Focus state
// (eng.focus_dense) is per-document, but the legacy focus exports read
// only the selected engine, so a host record carrying "the page input
// is focused" across a chrome selection read empty. Ops: 0 AT =
// focus_at(arg1/1000, arg2/1000) in the SELECTED document (legacy
// point semantics, returns 1 when focus moved); 1 FOCUSED = 1 when
// document `doc_id`'s engine holds a live editable focus, else 0;
// 3 KEY = apply key (arg1, arg2) to the SELECTED document's focus
// (legacy keyboard semantics; returns 1 when the key submitted a
// form, else 0). Text ops live in hokka_dom_focus_op_text: 2 VALUE =
// document `doc_id`'s focused value, 4 SUBMIT = the SELECTED
// Batch 20 adds in-document keyboard ops that
// take the document from `doc_id` instead of doc_cur: 5 AT_IN_DOC
// (arg1/arg2 = x/y milli in the NAMED document; a miss clears only
// that document's focus), 6 KEY_IN_DOC (arg1 = key code, arg2 =
// codepoint; applies to the NAMED document's focused control;
// returns 1 when the key submitted, the op-3 shape), and text op 5
// SUBMIT_IN_DOC (the NAMED document's form URL). Ops
// 0/1/2(text)/3/4(text)/5/6 keep their exact pinned semantics. The
// focused-node handle rides `hokka_doc_mode_op` op 23 (batch 40,
// batch-38 precedent). Unknown ops/doc_ids answer 0/"" and touch
// neither engine. Script boundary unchanged: no `__hk_*` prim
// exposes these exports (#19).
export fn hokka_dom_focus_op(op: u32, doc_id: u32, arg1: u32, arg2: u32) -> u32 {
    if op == 0 || op == 3 {
        if doc_cur == DOC_CHROME {
            return hokka_dom_focus_op__selected(eng_chrome, op, arg1, arg2);
        }
        return hokka_dom_focus_op__selected(eng_page, op, arg1, arg2);
    }
    if op == 1 {
        if doc_id == DOC_PAGE { return hokka_input_focused__doc(eng_page); }
        if doc_id == DOC_CHROME { return hokka_input_focused__doc(eng_chrome); }
        return 0;
    }
    if op == 5 {
        if doc_id == DOC_PAGE {
            return hokka_input_at__doc(eng_page, (arg1 as f32) / 1000.0, (arg2 as f32) / 1000.0);
        }
        if doc_id == DOC_CHROME {
            return hokka_input_at__doc(eng_chrome, (arg1 as f32) / 1000.0, (arg2 as f32) / 1000.0);
        }
        return 0;
    }
    if op == 6 {
        if doc_id == DOC_PAGE {
            let submitted = hokka_input_key__doc(eng_page, arg1, arg2);
            return if submitted.len > 0 { 1 } else { 0 };
        }
        if doc_id == DOC_CHROME {
            let submitted = hokka_input_key__doc(eng_chrome, arg1, arg2);
            return if submitted.len > 0 { 1 } else { 0 };
        }
        return 0;
    }
    0
}

// Selected-document body of the focus ops that keep legacy keyboard
// semantics (batch 15): `eng` is doc_cur's engine [M:I1].
fn hokka_dom_focus_op__selected(eng: Engine&, op: u32, arg1: u32, arg2: u32) -> u32 {
    if op == 0 {
        return hokka_input_at__doc(eng, (arg1 as f32) / 1000.0, (arg2 as f32) / 1000.0);
    }
    if op == 3 {
        let submitted = hokka_input_key__doc(eng, arg1, arg2);
        return if submitted.len > 0 { 1 } else { 0 };
    }
    0
}

// Multiplexed per-document focus text query (batch 15, #206): op 2
// VALUE returns document `doc_id`'s focused value ("" for an unknown
// doc_id); op 4 SUBMIT returns the SELECTED document's form URL
// (legacy semantics); op 5 SUBMIT_IN_DOC (batch 20) returns document
// `doc_id`'s form URL. Unknown ops answer "".
export fn hokka_dom_focus_op_text(op: u32, doc_id: u32, arg1: u32, arg2: u32) -> const u8[:] {
    if op == 2 {
        if doc_id == DOC_PAGE { return hokka_input_value__doc(eng_page); }
        if doc_id == DOC_CHROME { return hokka_input_value__doc(eng_chrome); }
        return "";
    }
    if op == 4 {
        if doc_cur == DOC_CHROME { return hokka_form_submit__doc(eng_chrome); }
        return hokka_form_submit__doc(eng_page);
    }
    if op == 5 {
        if doc_id == DOC_PAGE { return hokka_form_submit__doc(eng_page); }
        if doc_id == DOC_CHROME { return hokka_form_submit__doc(eng_chrome); }
        return "";
    }
    ""
}

// Returns the id of the document that owns handle `h`, resolved from the
// handle's document tag without consulting `doc_cur` (#206 stage 1): a
// host-side record can name a node's document from either selection.
// Returns NONE_U32 for a null or stale (destroyed) handle, so a dead
// handle never reports a neighbouring document.
const DOC_ID_INVALID: u32 = NONE_U32;

fn handle_doc_id(eng: Engine&, h: u64) -> u32 {
    if h == 0 { return DOC_ID_INVALID; }
    if resolve_handle(eng, h) == NONE_U32 { return DOC_ID_INVALID; }
    if eng.doc_tag != 0 { return DOC_CHROME; }
    DOC_PAGE
}

// True when both handles resolve live in `eng` (#206 batch 11): a tree
// operation between two handles runs only inside one document, so a
// mixed-document pair never mutates either tree. Returns the document
// id `eng` names, or DOC_ID_INVALID when either handle is null, stale,
// or foreign to `eng`.
fn handle_pair_doc_id(eng: Engine&, first_h: u64, second_h: u64) -> u32 {
    if handle_doc_id(eng, first_h) == DOC_ID_INVALID { return DOC_ID_INVALID; }
    if handle_doc_id(eng, second_h) == DOC_ID_INVALID { return DOC_ID_INVALID; }
    if eng.doc_tag != 0 { return DOC_CHROME; }
    DOC_PAGE
}

// Multiplexed DOM attr document query (op: 0=node doc_id, 1=attr doc_id).
// `h` is a generational handle; `arg` is the attribute index for op 1.
// Resolves the handle in the document its tag names by routing through
// the owning engine, so the answer never depends on doc_cur.
export fn hokka_dom_doc_id_query(op: u32, h: u64, arg: u32) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_doc_id_query__doc(eng_page, op, h, arg);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_doc_id_query__doc(eng_chrome, op, h, arg);
    }
    DOC_ID_INVALID
}

// Per-document body of hokka_dom_doc_id_query; `eng` owns handle `h` [M:I1].
fn hokka_dom_doc_id_query__doc(eng: Engine&, op: u32, h: u64, arg: u32) -> u32 {
    if op == 1 {
        let d = resolve_handle(eng, h);
        guard d != NONE_U32 else { return DOC_ID_INVALID; }
        guard arg < eng.nodes[d].attr_count else { return DOC_ID_INVALID; }
        if eng.doc_tag != 0 { return DOC_CHROME; }
        return DOC_PAGE;
    }
    handle_doc_id(eng, h)
}

// Returns the id of the document owning handle `h` (op 0), or the document
// owning attribute `arg` of `h` (op 1); NONE_U32 for a null/stale handle or
// an out-of-range attribute index (#206 stage 1).
export fn hokka_dom_node_doc_id(h: u64) -> u32 {
    return hokka_dom_doc_id_query(0, h, 0);
}

// Returns the id of the document owning attribute `idx` of handle `h`;
// NONE_U32 for a null/stale handle or an out-of-range index (#206 stage 1).
export fn hokka_dom_attr_doc_id(h: u64, idx: u32) -> u32 {
    return hokka_dom_doc_id_query(1, h, idx);
}

// Multiplexed DOM node metadata query (op: 0=kind, 1=parent, 2=first, 3=last, 4=prev, 5=next, 6=attr_count).
// Resolves `h` in the engine its document tag names (batch-7 routing,
// #206), so a host record built from either document's handles stays
// readable from either selection; a handle neither engine owns (null,
// stale, or foreign) reports 0 in every engine.
export fn hokka_dom_node_info(h: u64, op: u32) -> u64 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_node_info__doc(eng_page, h, op);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_node_info__doc(eng_chrome, h, op);
    }
    0
}

// Per-document body of hokka_dom_node_info; `eng` owns handle `h` [M:I1].
fn hokka_dom_node_info__doc(eng: Engine&, h: u64, op: u32) -> u64 {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return 0; }
    let n .= eng.nodes[d];
    if op == 0 { return n.kind as u64; }
    if op == 1 { return if n.parent == NONE_U32 { 0 } else { node_handle(eng, n.parent) }; }
    if op == 2 { return if n.first_child == NONE_U32 { 0 } else { node_handle(eng, n.first_child) }; }
    if op == 3 { return if n.last_child == NONE_U32 { 0 } else { node_handle(eng, n.last_child) }; }
    if op == 4 { return if n.prev_sibling == NONE_U32 { 0 } else { node_handle(eng, n.prev_sibling) }; }
    if op == 5 { return if n.next_sibling == NONE_U32 { 0 } else { node_handle(eng, n.next_sibling) }; }
    if op == 6 { return n.attr_count as u64; }
    0
}

// Multiplexed DOM tree mutation (op: 0=insert_before, 1=remove_child, 2=contains).
// Resolves parent and child in the engine their document tags name
// (batch-11 routing, #206): the operation runs only when parent and
// child (and a non-null ref) name the same live document; a
// mixed-document operation answers 0 and changes nothing.
export fn hokka_dom_tree_op(op: u32, parent_h: u64, child_h: u64, ref_h: u64) -> u32 {
    if handle_pair_doc_id(eng_page, parent_h, child_h) != DOC_ID_INVALID
        && (ref_h == 0 || handle_doc_id(eng_page, ref_h) != DOC_ID_INVALID) {
        return hokka_dom_tree_op__doc(eng_page, op, parent_h, child_h, ref_h);
    }
    if handle_pair_doc_id(eng_chrome, parent_h, child_h) != DOC_ID_INVALID
        && (ref_h == 0 || handle_doc_id(eng_chrome, ref_h) != DOC_ID_INVALID) {
        return hokka_dom_tree_op__doc(eng_chrome, op, parent_h, child_h, ref_h);
    }
    0
}

// Per-document body of hokka_dom_tree_op; `eng` is the selected document's engine [M:I1].
fn hokka_dom_tree_op__doc(eng: Engine&, op: u32, parent_h: u64, child_h: u64, ref_h: u64) -> u32 {
    let p = resolve_handle(eng, parent_h);
    let c = resolve_handle(eng, child_h);
    guard p != NONE_U32 && c != NONE_U32 else { return 0; }
    if op == 0 {
        let r = if ref_h == 0 { NONE_U32 } else { resolve_handle(eng, ref_h) };
        if ref_h != 0 && r == NONE_U32 { return 0; }
        return if insert_before_node(eng, p, c, r) { 1 } else { 0 };
    }
    if op == 1 {
        if eng.nodes[c].parent != p { return 0; }
        return if unlink_node(eng, c) { 1 } else { 0 };
    }
    if op == 2 {
        return if contains_node(eng, p, c) { 1 } else { 0 };
    }
    0
}

// Tree-order case-sensitive getElementById rooted at `root_h` (Document or DocumentFragment).
// Resolves `root_h` in the engine its document tag names (batch-11
// routing, #206); a handle neither engine owns answers 0.
export fn hokka_dom_find_by_id_in(root_h: u64, id: const u8[:]) -> u64 {
    if handle_doc_id(eng_page, root_h) != DOC_ID_INVALID {
        return hokka_dom_find_by_id_in__doc(eng_page, root_h, id);
    }
    if handle_doc_id(eng_chrome, root_h) != DOC_ID_INVALID {
        return hokka_dom_find_by_id_in__doc(eng_chrome, root_h, id);
    }
    0
}

// Per-document body of hokka_dom_find_by_id_in; `eng` is the selected document's engine [M:I1].
fn hokka_dom_find_by_id_in__doc(eng: Engine&, root_h: u64, id: const u8[:]) -> u64 {
    if id.len == 0 { return 0; }
    let r = resolve_handle(eng, root_h);
    guard r != NONE_U32 else { return 0; }
    find_element_by_id_in(eng, r, id)
}

// Multiplexed attribute presence/removal (op: 0=has_attr, 1=remove_attr).
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns answers 0.
export fn hokka_dom_attr_mut(op: u32, h: u64, name: const u8[:]) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_attr_mut__doc(eng_page, op, h, name);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_attr_mut__doc(eng_chrome, op, h, name);
    }
    0
}

// Per-document body of hokka_dom_attr_mut; `eng` is the selected document's engine [M:I1].
fn hokka_dom_attr_mut__doc(eng: Engine&, op: u32, h: u64, name: const u8[:]) -> u32 {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return 0; }
    if op == 0 { return if has_attr(eng, d, name) { 1 } else { 0 }; }
    if op == 1 { return if remove_attr(eng, d, name) { 1 } else { 0 }; }
    0
}

// Multiplexed attribute enumeration (op: 0=name at idx, 1=val at idx).
// Resolves `h` in the engine its document tag names (batch-9 routing,
// #206), so a handle carried across a selection still enumerates its
// own attributes; a handle neither engine owns (null/stale/foreign)
// reads "".
export fn hokka_dom_attr_at(op: u32, h: u64, idx: u32) -> const u8[:] {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_attr_at__doc(eng_page, op, h, idx);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_attr_at__doc(eng_chrome, op, h, idx);
    }
    ""
}

// Per-document body of hokka_dom_attr_at; `eng` owns handle `h` [M:I1].
fn hokka_dom_attr_at__doc(eng: Engine&, op: u32, h: u64, idx: u32) -> const u8[:] {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return ""; }
    guard idx < eng.nodes[d].attr_count else { return ""; }
    let pos = (eng.nodes[d].attr_start + idx) as i64;
    guard pos < eng.attrs.len else { return ""; }
    let a .= eng.attrs[pos];
    if op == 0 {
        return eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)];
    }
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Gets or sets raw node data slice (CharacterData, Comment, Text, Doctype, PI) (op: 0=get, 1=set).
// Multiplexed node data & layout/style query (op: 0=get data, 1=set data,
// 2=get Scene IR bounding rect "x,y,w,h", 3=get computed style summary) [M:M3].
// Resolves `h` in the engine its document tag names (batch-11 routing,
// #206); a handle neither engine owns reads "" and sets nothing.
export fn hokka_dom_data_op(op: u32, h: u64, data: const u8[:]) -> const u8[:] {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_dom_data_op__doc(eng_page, op, h, data);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_dom_data_op__doc(eng_chrome, op, h, data);
    }
    ""
}

// Per-document body of hokka_dom_data_op; `eng` is the selected document's engine [M:I1].
fn hokka_dom_data_op__doc(eng: Engine&, op: u32, h: u64, data: const u8[:]) -> const u8[:] {
    let d = resolve_handle(eng, h);
    guard d != NONE_U32 else { return ""; }
    if op == 1 {
        let _ = set_node_data(eng, d, data);
        return "";
    }
    if op == 2 {
        // Recompute styles & layout if scene is empty, then find bounding box for `d`.
        if eng.scene.len == 0 {
            css_compute_styles(eng);
            eng.semantic_dirty = true;
            let _ = layout_document(eng, eng.viewport_w);
        }
        var found = false;
        var min_x: f32 = 1e9;
        var min_y: f32 = 1e9;
        var max_x: f32 = -1e9;
        var max_y: f32 = -1e9;
        var i: u32 = 0;
        while i < eng.scene.len {
            let it .= eng.scene[i];
            if it.dom_slot == d {
                if !found || it.x < min_x { min_x = it.x; }
                if !found || it.y < min_y { min_y = it.y; }
                if !found || (it.x + it.w) > max_x { max_x = it.x + it.w; }
                if !found || (it.y + it.h) > max_y { max_y = it.y + it.h; }
                found = true;
            }
            i += 1;
        }
        eng.out_buf.clear();
        if !found {
            eng.out_buf.append("0,0,0,0");
        } else {
            format(eng.out_buf, min_x as i32, ",", min_y as i32, ",", (max_x - min_x) as i32, ",", (max_y - min_y) as i32);
        }
        return eng.out_buf[..];
    }
    if op == 3 {
        let sid = eng.nodes[d].style_idx;
        guard sid < eng.styles.len else { return ""; }
        let st .= eng.styles[sid];
        let disp = if st.display == DISPLAY_NONE { "none" }
                   else if st.display == DISPLAY_INLINE { "inline" }
                   else if st.display == DISPLAY_FLEX { "flex" }
                   else if st.display == DISPLAY_INLINE_BLOCK { "inline-block" }
                   else { "block" };
        let cr = (st.color >> 16) & 255;
        let cg = (st.color >> 8) & 255;
        let cb = st.color & 255;
        let ba = (st.bg_color >> 24) & 255;
        let br = (st.bg_color >> 16) & 255;
        let bg = (st.bg_color >> 8) & 255;
        let bb = st.bg_color & 255;
        eng.out_buf.clear();
        format(eng.out_buf, "display:", disp, ";color:rgb(", cr, ", ", cg, ", ", cb, ");background-color:");
        if ba == 0 {
            eng.out_buf.append("rgba(0, 0, 0, 0)");
        } else {
            format(eng.out_buf, "rgb(", br, ", ", bg, ", ", bb, ")");
        }
        format(eng.out_buf, ";font-size:", st.font_size as i32, "px;font-weight:", st.font_weight,
               ";overflow:", if st.overflow_hide != 0 { "hidden" } else { "visible" });
        return eng.out_buf[..];
    }
    if eng.nodes[d].text_len == 0 { return ""; }
    let s = eng.nodes[d].text_off as i64;
    let e = (eng.nodes[d].text_off + eng.nodes[d].text_len) as i64;
    if e <= eng.text_buf.len { return eng.text_buf[s..e]; }
    ""
}

// Recomputes CSS styles and re-runs layout for `viewport_w` after JS DOM mutations [M:M3].
// Coalesces redundant calls when neither DOM/CSS styles nor viewport changed.
export fn hokka_recompute_and_layout(viewport_w: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_recompute_and_layout__doc(eng_chrome, viewport_w);
    }
    return hokka_recompute_and_layout__doc(eng_page, viewport_w);
}

// Per-document body of hokka_recompute_and_layout; `eng` is the selected document's engine [M:I1].
fn hokka_recompute_and_layout__doc(eng: Engine&, viewport_w: f32) -> u32 {
    let vw = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    let vp_changed = vw != eng.viewport_w;
    eng.viewport_w = vw;
    if eng.style_dirty || vp_changed || eng.styles.len == 0 {
        css_compute_styles(eng);
        eng.semantic_dirty = true;
    }
    if eng.scene_dirty || vp_changed {
        return layout_document(eng, viewport_w);
    }
    eng.scene.len as u32
}

// Height-carrying recompute body (batch 27, #206): stamps a non-zero
// `viewport_h` and forces the style pass the height change needs —
// height @media features and vh units live in computed styles, so a
// height-only resize must restyle even when the width is unchanged
// (the width-only body coalesces on vw alone and would skip it).
// A zero `viewport_h` is a pure width relayout through the existing
// body unchanged (the height keeps standing, pinned).
fn hokka_recompute_and_layout__doc_h(eng: Engine&, viewport_w: f32,
                                     viewport_h: f32) -> u32 {
    if viewport_h == 0.0 {
        return hokka_recompute_and_layout__doc(eng, viewport_w);
    }
    let vh_changed = viewport_h != eng.viewport_h;
    eng.viewport_h = viewport_h;
    eng.style_dirty = eng.style_dirty || vh_changed;
    hokka_recompute_and_layout__doc(eng, viewport_w)
}

// Length-unit viewport height used by vh-class units and MQ4
// height features: the stamped height when positive, otherwise the
// 700.0 default a width-only load leaves standing (batch 27, #206).
fn viewport_height_px(eng: Engine&) -> f32 {
    if eng.viewport_h > 0.0 { eng.viewport_h } else { 700.0 }
}

// Height-carrying layout body (batch 27, #206): stamps a non-zero
// `viewport_h` and forces a layout pass at the current width —
// vh-class units were resolved into computed styles at style time
// (their px values are frozen in the Style records), so a
// height-only resize must restyle before relayouting, exactly as
// the recompute body does; the width coalesce in
// hokka_layout__doc would otherwise skip both at an unchanged
// width. A zero `viewport_h` keeps the document's current height
// and is a pure width relayout (pinned).
fn hokka_layout__doc_h(eng: Engine&, viewport_w: f32, viewport_h: f32) -> u32 {
    if viewport_h == 0.0 {
        return hokka_layout__doc(eng, viewport_w);
    }
    if viewport_h != eng.viewport_h {
        eng.viewport_h = viewport_h;
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
    hokka_recompute_and_layout__doc(eng, viewport_w)
}

// Compacts dead holes out of eng.nodes and returns the number of removed slots.
export fn hokka_compact() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_compact__doc(eng_chrome);
    }
    return hokka_compact__doc(eng_page);
}

// Per-document body of hokka_compact; `eng` is the selected document's engine [M:I1].
fn hokka_compact__doc(eng: Engine&) -> u32 {
    compact_nodes(eng)
}

// Trims unused pages from all Goose data stacks back to the OS [M:0.5.2§9.2].
export fn hokka_trim() -> u32 {
    if trim_memory() { 1 } else { 0 }
}

// Allocates `n_bytes` into eng.stress_buf (or clears it when n_bytes == 0) for
// memory-reclamation judges [M:V0_EVIDENCE].
export fn hokka_stress_alloc(n_bytes: u32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_stress_alloc__doc(eng_chrome, n_bytes);
    }
    return hokka_stress_alloc__doc(eng_page, n_bytes);
}

// Per-document body of hokka_stress_alloc; `eng` is the selected document's engine [M:I1].
fn hokka_stress_alloc__doc(eng: Engine&, n_bytes: u32) -> u32 {
    if n_bytes == 0 {
        eng.stress_buf.clear();
        return 0;
    }
    eng.stress_buf.clear();
    var i: u32 = 0;
    while i < n_bytes {
        eng.stress_buf.push(((i >> 12) & 255) as u8);
        i += 1;
    }
    eng.stress_buf.len as u32
}

// --- V0 Y8 Resumable Event Dispatch & Trampoline ---

// Adds a listener on handle `h`. Returns listener ID, or 0 on invalid handle.
// Resolves `h` in the engine its document tag names (batch-12 routing,
// #206), so registration lands in the handle's own document from either
// selection. Chrome listeners mint tagged ids (batch 13: id |
// DOC_CHROME_TAG) so removal routes by id; page ids stay plain. A handle
// neither engine owns answers 0.
export fn hokka_listener_add(h: u64, kind: u32, capture: u32, once: u32) -> u32 {
    if handle_doc_id(eng_page, h) != DOC_ID_INVALID {
        return hokka_listener_add__doc(eng_page, h, kind, capture, once);
    }
    if handle_doc_id(eng_chrome, h) != DOC_ID_INVALID {
        return hokka_listener_add__doc(eng_chrome, h, kind, capture, once);
    }
    0
}

// Per-document body of hokka_listener_add; `eng` owns handle `h` [M:I1].
fn hokka_listener_add__doc(eng: Engine&, h: u64, kind: u32, capture: u32, once: u32) -> u32 {
    listener_add(eng, h, kind, capture != 0, once != 0)
}

// Removes listener `lid`. Returns 1 if removed, 0 if not found.
// Routes by the id's document tag (batch-13 tagging, #206): a chrome
// listener id (DOC_CHROME_TAG set) is removed in the chrome engine and
// a plain id in the page engine, from either selection; an id neither
// engine holds answers 0. `lid == 0` answers 0 without touching either
// engine (0 is never minted).
export fn hokka_listener_remove(lid: u32) -> u32 {
    if lid == 0 {
        return 0;
    }
    if (lid & DOC_CHROME_TAG) != 0 {
        return hokka_listener_remove__doc(eng_chrome, lid & DOC_CHROME_TAG_CLEAR);
    }
    return hokka_listener_remove__doc(eng_page, lid);
}

// Per-document body of hokka_listener_remove; `eng` is the selected document's engine [M:I1].
fn hokka_listener_remove__doc(eng: Engine&, lid: u32) -> u32 {
    if listener_remove(eng, lid) { 1 } else { 0 }
}

// Begins an event dispatch on `target_h`. Returns frame_id, or 0 on invalid target [M:DISPATCH_SM].
// Routes by the target handle's document tag (batch-13 routing, #206),
// mirroring batches 9-12: the frame is pushed in the target's owning
// engine from either selection, and chrome frames mint tagged ids so
// next/end route by id. A target neither engine owns answers 0 and
// begins nothing.
export fn hokka_dispatch_begin(target_h: u64, kind: u32) -> u32 {
    if handle_doc_id(eng_page, target_h) != DOC_ID_INVALID {
        return hokka_dispatch_begin__doc(eng_page, target_h, kind);
    }
    if handle_doc_id(eng_chrome, target_h) != DOC_ID_INVALID {
        return hokka_dispatch_begin__doc(eng_chrome, target_h, kind);
    }
    0
}

// Per-document body of hokka_dispatch_begin; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_begin__doc(eng: Engine&, target_h: u64, kind: u32) -> u32 {
    dispatch_begin(eng, target_h, kind)
}

// Returns the next listener ID for `frame_id`, or 0 when dispatch is complete [M:DISPATCH_SM].
// Routes by the frame id's document tag (batch-13 tagging, #206): the
// owning engine advances its top frame and stamps the chrome tag on
// delivered listener ids. `frame_id == 0` answers 0 without touching
// either engine's orphan counter (0 is never minted).
export fn hokka_dispatch_next(frame_id: u32) -> u32 {
    if frame_id == 0 {
        return 0;
    }
    if (frame_id & DOC_CHROME_TAG) != 0 {
        let lid = hokka_dispatch_next__doc(eng_chrome, frame_id & DOC_CHROME_TAG_CLEAR);
        if lid == 0 {
            return 0;
        }
        return lid | DOC_CHROME_TAG;
    }
    return hokka_dispatch_next__doc(eng_page, frame_id);
}

// Per-document body of hokka_dispatch_next; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_next__doc(eng: Engine&, frame_id: u32) -> u32 {
    dispatch_next(eng, frame_id)
}

// Ends `frame_id` normally; returns 1 if default action ran, 0 if canceled.
// Routes by the frame id's document tag (batch-13 tagging, #206), from
// either selection; `frame_id == 0` answers 0 without touching either
// engine's orphan counter (0 is never minted).
export fn hokka_dispatch_end(frame_id: u32) -> u32 {
    if frame_id == 0 {
        return 0;
    }
    if (frame_id & DOC_CHROME_TAG) != 0 {
        return hokka_dispatch_end__doc(eng_chrome, frame_id & DOC_CHROME_TAG_CLEAR);
    }
    return hokka_dispatch_end__doc(eng_page, frame_id);
}

// Per-document body of hokka_dispatch_end; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_end__doc(eng: Engine&, frame_id: u32) -> u32 {
    dispatch_end(eng, frame_id)
}

// Tears down all dispatch frames above `saved_depth` on abnormal exit [M:Y8].
export fn hokka_dispatch_abort_to(saved_depth: u32) {
    if doc_cur == DOC_CHROME {
        hokka_dispatch_abort_to__doc(eng_chrome, saved_depth);
        return;
    }
    hokka_dispatch_abort_to__doc(eng_page, saved_depth);
}

// Per-document body of hokka_dispatch_abort_to; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_abort_to__doc(eng: Engine&, saved_depth: u32) {
    dispatch_abort_to(eng, saved_depth);
}

// Returns current dispatch stack depth.
export fn hokka_dispatch_depth() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_dispatch_depth__doc(eng_chrome);
    }
    return hokka_dispatch_depth__doc(eng_page);
}

// Per-document body of hokka_dispatch_depth; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_depth__doc(eng: Engine&) -> u32 {
    eng.frames.len as u32
}

// Stops propagation of the top dispatch frame.
export fn hokka_dispatch_stop() {
    if doc_cur == DOC_CHROME {
        hokka_dispatch_stop__doc(eng_chrome);
        return;
    }
    hokka_dispatch_stop__doc(eng_page);
}

// Per-document body of hokka_dispatch_stop; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_stop__doc(eng: Engine&) {
    dispatch_stop(eng);
}

// Prevents default action of the top dispatch frame.
export fn hokka_dispatch_cancel() {
    if doc_cur == DOC_CHROME {
        hokka_dispatch_cancel__doc(eng_chrome);
        return;
    }
    hokka_dispatch_cancel__doc(eng_page);
}

// Per-document body of hokka_dispatch_cancel; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_cancel__doc(eng: Engine&) {
    dispatch_cancel(eng);
}

// Returns the count of protocol-error orphan frame polls.
export fn hokka_dispatch_orphans() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_dispatch_orphans__doc(eng_chrome);
    }
    return hokka_dispatch_orphans__doc(eng_page);
}

// Per-document body of hokka_dispatch_orphans; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_orphans__doc(eng: Engine&) -> u32 {
    eng.orphan_frames
}

// Returns the count of completed default actions.
export fn hokka_dispatch_default_runs() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_dispatch_default_runs__doc(eng_chrome);
    }
    return hokka_dispatch_default_runs__doc(eng_page);
}

// Per-document body of hokka_dispatch_default_runs; `eng` is the selected document's engine [M:I1].
fn hokka_dispatch_default_runs__doc(eng: Engine&) -> u32 {
    eng.default_runs
}

// Multiplexed dispatch frame teardown (op: 0=depth, 1=abort_to,
// 2=abort_frame, 3=stop, 4=cancel, 5=orphans, 6=default_runs).
// Routes by the frame id's document tag (batch-14 tagging, #206,
// mirroring batch-13 next/end): the operation runs in the frame's
// owning engine from either selection — a chrome frame id
// (DOC_CHROME_TAG set) acts on the chrome engine, a plain id on the
// page engine. `arg` carries the plain saved depth for op 1 and is
// ignored otherwise. Depth and the counter reads need no live frame:
// the tag alone names the engine, and frame 0 reads the SELECTED
// engine (the legacy capture-point reads). The mutating ops (2/3/4)
// act only when the named frame is its engine's top frame; frame 0
// names no frame and answers 0 without touching either engine.
// Unknown ops answer 0. The legacy exports above keep their exact
// selection-bound semantics for existing callers [M:DISPATCH_SM].
export fn hokka_dispatch_frame_op(op: u32, frame_id: u32, arg: u32) -> u32 {
    let plain_frame_id = frame_id & DOC_CHROME_TAG_CLEAR;
    if (frame_id & DOC_CHROME_TAG) != 0 {
        return hokka_dispatch_frame_op__doc(eng_chrome, op, plain_frame_id, arg);
    }
    if frame_id != 0 {
        return hokka_dispatch_frame_op__doc(eng_page, op, plain_frame_id, arg);
    }
    if doc_cur == DOC_CHROME {
        return hokka_dispatch_frame_op__doc(eng_chrome, op, plain_frame_id, arg);
    }
    hokka_dispatch_frame_op__doc(eng_page, op, plain_frame_id, arg)
}

// Per-document body of hokka_dispatch_frame_op; `eng` owns the frame
// named by `plain_frame_id` (the tag already routed the call here)
// [M:I1].
fn hokka_dispatch_frame_op__doc(eng: Engine&, op: u32, plain_frame_id: u32,
                                 arg: u32) -> u32 {
    if op == 0 { return eng.frames.len as u32; }
    if op == 1 {
        // Plain-depth teardown in the frame's document (the
        // abort_to(depth) protocol). Frame 0 names no frame, so it
        // tears the selected engine — the legacy meaning.
        dispatch_abort_to(eng, arg);
        return 1;
    }
    if op == 5 { return eng.orphan_frames; }
    if op == 6 { return eng.default_runs; }
    // Mutating ops name a live top frame; a plain 0 never names one.
    if plain_frame_id == 0 { return 0; }
    if op == 2 {
        return if dispatch_abort_frame(eng, plain_frame_id) { 1 } else { 0 };
    }
    if op == 3 {
        return if dispatch_stop_frame(eng, plain_frame_id) { 1 } else { 0 };
    }
    if op == 4 {
        return if dispatch_cancel_frame(eng, plain_frame_id) { 1 } else { 0 };
    }
    // Unknown op: answer 0 and change nothing.
    0
}

// Queues an intent for the blind trampoline [M:TRAMPOLINE].
export fn hokka_step_queue(kind: u32, arg: u64) {
    if doc_cur == DOC_CHROME {
        hokka_step_queue__doc(eng_chrome, kind, arg);
        return;
    }
    hokka_step_queue__doc(eng_page, kind, arg);
}

// Per-document body of hokka_step_queue; `eng` is the selected document's engine [M:I1].
fn hokka_step_queue__doc(eng: Engine&, kind: u32, arg: u64) {
    queue_intent(eng, kind, arg);
}

// Returns the next trampoline intent [M:Y8] [M:TRAMPOLINE].
export fn hokka_step() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_step__doc(eng_chrome);
    }
    return hokka_step__doc(eng_page);
}

// Per-document body of hokka_step; `eng` is the selected document's engine [M:I1].
fn hokka_step__doc(eng: Engine&) -> u32 {
    step_next(eng)
}

// Returns the argument associated with the last queued intent.
export fn hokka_step_arg() -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_step_arg__doc(eng_chrome);
    }
    return hokka_step_arg__doc(eng_page);
}

// Per-document body of hokka_step_arg; `eng` is the selected document's engine [M:I1].
fn hokka_step_arg__doc(eng: Engine&) -> u64 {
    eng.pending_arg
}

// --- M4 Tab Lifecycle & Hokka Resource Ledger ---

// Registers a tab in Active state with its initial GPU surface byte estimate [M:HOKKA_LEDGER].
export fn hokka_tab_register(gpu_surface_bytes: u64) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_register__doc(eng_chrome, gpu_surface_bytes);
    }
    return hokka_tab_register__doc(eng_page, gpu_surface_bytes);
}

// Per-document body of hokka_tab_register; `eng` is the selected document's engine [M:I1].
fn hokka_tab_register__doc(eng: Engine&, gpu_surface_bytes: u64) -> u32 {
    tab_register(eng, gpu_surface_bytes)
}

// Transitions `tab_id` to `new_state` (0=Active, 1=KeepAlive, 2=Frozen, 3=OnDisk, 4=Discarded) [M:M4].
export fn hokka_tab_transition(tab_id: u32, new_state: u8) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_transition__doc(eng_chrome, tab_id, new_state);
    }
    return hokka_tab_transition__doc(eng_page, tab_id, new_state);
}

// Per-document body of hokka_tab_transition; `eng` is the selected document's engine [M:I1].
fn hokka_tab_transition__doc(eng: Engine&, tab_id: u32, new_state: u8) -> u32 {
    tab_transition(eng, tab_id, new_state)
}

// Returns the current lifecycle state of `tab_id` [M:M4].
export fn hokka_tab_state(tab_id: u32) -> u8 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_state__doc(eng_chrome, tab_id);
    }
    return hokka_tab_state__doc(eng_page, tab_id);
}

// Per-document body of hokka_tab_state; `eng` is the selected document's engine [M:I1].
fn hokka_tab_state__doc(eng: Engine&, tab_id: u32) -> u8 {
    tab_get_state(eng, tab_id)
}

// Returns the human-readable lifecycle reason for `tab_id` [M:M4].
export fn hokka_tab_reason(tab_id: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_tab_reason__doc(eng_chrome, tab_id);
    }
    return hokka_tab_reason__doc(eng_page, tab_id);
}

// Per-document body of hokka_tab_reason; `eng` is the selected document's engine [M:I1].
fn hokka_tab_reason__doc(eng: Engine&, tab_id: u32) -> const u8[:] {
    tab_get_reason(eng, tab_id)
}

// Sets a specific lifecycle reason code on `tab_id` [M:M4].
export fn hokka_tab_set_reason(tab_id: u32, reason: u8) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_set_reason__doc(eng_chrome, tab_id, reason);
    }
    return hokka_tab_set_reason__doc(eng_page, tab_id, reason);
}

// Per-document body of hokka_tab_set_reason; `eng` is the selected document's engine [M:I1].
fn hokka_tab_set_reason__doc(eng: Engine&, tab_id: u32, reason: u8) -> u32 {
    tab_set_reason(eng, tab_id, reason)
}

// Returns accounted GPU surface bytes for `tab_id` [M:HOKKA_LEDGER].
export fn hokka_tab_gpu_bytes(tab_id: u32) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_gpu_bytes__doc(eng_chrome, tab_id);
    }
    return hokka_tab_gpu_bytes__doc(eng_page, tab_id);
}

// Per-document body of hokka_tab_gpu_bytes; `eng` is the selected document's engine [M:I1].
fn hokka_tab_gpu_bytes__doc(eng: Engine&, tab_id: u32) -> u64 {
    tab_get_gpu_bytes(eng, tab_id)
}

// Sets accounted GPU surface bytes for `tab_id` [M:HOKKA_LEDGER].
export fn hokka_tab_set_gpu_bytes(tab_id: u32, bytes: u64) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_tab_set_gpu_bytes__doc(eng_chrome, tab_id, bytes);
    }
    return hokka_tab_set_gpu_bytes__doc(eng_page, tab_id, bytes);
}

// Per-document body of hokka_tab_set_gpu_bytes; `eng` is the selected document's engine [M:I1].
fn hokka_tab_set_gpu_bytes__doc(eng: Engine&, tab_id: u32, bytes: u64) -> u32 {
    tab_set_gpu_bytes(eng, tab_id, bytes)
}

// Transitions all background Active tabs to Frozen, leaving active_tab_id and KeepAlive awake [M:M4].
export fn hokka_tabs_sleep_background(active_tab_id: u32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_tabs_sleep_background__doc(eng_chrome, active_tab_id);
    }
    return hokka_tabs_sleep_background__doc(eng_page, active_tab_id);
}

// Per-document body of hokka_tabs_sleep_background; `eng` is the selected document's engine [M:I1].
fn hokka_tabs_sleep_background__doc(eng: Engine&, active_tab_id: u32) -> u32 {
    tabs_sleep_background(eng, active_tab_id)
}

// Returns total accounted core + GPU bytes in Hokka's ledger [M:HOKKA_LEDGER].
export fn hokka_ledger_total_bytes() -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_ledger_total_bytes__doc(eng_chrome);
    }
    return hokka_ledger_total_bytes__doc(eng_page);
}

// Per-document body of hokka_ledger_total_bytes; `eng` is the selected document's engine [M:I1].
fn hokka_ledger_total_bytes__doc(eng: Engine&) -> u64 {
    ledger_total_bytes(eng)
}

// Returns the live Hokka Resource Ledger serialized as JSON [M:HOKKA_LEDGER].
export fn hokka_ledger_json() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_ledger_json__doc(eng_chrome);
    }
    return hokka_ledger_json__doc(eng_page);
}

// Per-document body of hokka_ledger_json; `eng` is the selected document's engine [M:I1].
fn hokka_ledger_json__doc(eng: Engine&) -> const u8[:] {
    ledger_to_json(eng);
    eng.out_buf[..]
}

// Returns accounted core bytes of one document by doc_id (DOC_PAGE or
// DOC_CHROME), independent of which document is selected; 0 for an unknown
// id or a closed document. Lets a host record per-document bytes before
// hokka_doc_reset() and verify the return after trim (#206 stage 3).
export fn hokka_ledger_doc_bytes(doc_id: u32) -> u64 {
    ledger_doc_bytes(doc_id)
}

// Returns the AttrNamespace word (core/limits.goose: None=0,
// XLink=1, Xml=2, Xmlns=3) for an Attr ns (batch 59/88 reads).
fn attr_ns_word(ns: AttrNamespace) -> u64 {
    if ns == AttrNamespace.None { return 0; }
    if ns == AttrNamespace.XLink { return 1; }
    if ns == AttrNamespace.Xml { return 2; }
    return 3;
}

// Returns the A11yRole declaration-order word (core/types.goose:
// Engine=0 .. Code=38) for a SemanticNode role (batch 66 reads).
fn semantic_role_word(role: A11yRole) -> u64 {
    if role == A11yRole.Engine { return 0; }
    if role == A11yRole.Heading { return 1; }
    if role == A11yRole.Navigation { return 2; }
    if role == A11yRole.Main { return 3; }
    if role == A11yRole.Banner { return 4; }
    if role == A11yRole.ContentInfo { return 5; }
    if role == A11yRole.Complementary { return 6; }
    if role == A11yRole.Region { return 7; }
    if role == A11yRole.Article { return 8; }
    if role == A11yRole.Form { return 9; }
    if role == A11yRole.Link { return 10; }
    if role == A11yRole.Button { return 11; }
    if role == A11yRole.Textbox { return 12; }
    if role == A11yRole.Searchbox { return 13; }
    if role == A11yRole.Checkbox { return 14; }
    if role == A11yRole.Radio { return 15; }
    if role == A11yRole.Combobox { return 16; }
    if role == A11yRole.Listbox { return 17; }
    if role == A11yRole.Option { return 18; }
    if role == A11yRole.MenuItem { return 19; }
    if role == A11yRole.Tab { return 20; }
    if role == A11yRole.Switch { return 21; }
    if role == A11yRole.Slider { return 22; }
    if role == A11yRole.Spinbutton { return 23; }
    if role == A11yRole.Summary { return 24; }
    if role == A11yRole.Img { return 25; }
    if role == A11yRole.List { return 26; }
    if role == A11yRole.ListItem { return 27; }
    if role == A11yRole.Table { return 28; }
    if role == A11yRole.Row { return 29; }
    if role == A11yRole.Cell { return 30; }
    if role == A11yRole.ColumnHeader { return 31; }
    if role == A11yRole.Paragraph { return 32; }
    if role == A11yRole.Blockquote { return 33; }
    if role == A11yRole.Dialog { return 34; }
    if role == A11yRole.Group { return 35; }
    if role == A11yRole.Generic { return 36; }
    if role == A11yRole.Text { return 37; }
    return 38;
}

// Multiplexed per-document state query (batch 16, #206). The document-
// state read family (counts, metadata, ledger totals, tab lifecycle)
// and the numeric mutation family (layout, append-css, tab transitions)
// historically resolved only in doc_cur's engine, so a host record
// naming "the chrome document's node count" under page selection
// silently got the page's figure. This export routes by the explicit
// doc_id (DOC_PAGE/DOC_CHROME) from either selection; the legacy
// selection-bound exports keep their exact semantics (pinned by the
// batch-16 judge). Ops returning u64 ride here: counts (0 nodes,
// 1 styles, 2 css rules, 3 scripts, 4 ext-css, 5 images,
// 6 font-faces, 7 scene items, 8 semantic nodes), 9 sleep-background
// (arg1 = active tab id, in the named document), 10 tab-register
// (arg_bytes = initial GPU bytes), 11 tab-transition (arg1 = tab id,
// arg2 = new state), 12 tab-state (arg1 = tab id; 4 Discarded for an
// unknown tab, the legacy fallback), 13 tab-gpu-bytes (arg1 = tab id),
// 14 tab-set-reason (arg1 = tab id, arg2 = reason), 15 tab-set-gpu-
// bytes (arg1 = tab id, arg_bytes = GPU bytes), 16/17/18 stage
// timings in microseconds truncated to u64 (html/css/layout),
// 19 ledger total bytes of the named document, 20 layout
// (arg1 = viewport width in px milli, 1024.0 when 0),
// 21 css-add is a no-op here (slice-carrying writes ride the text
// multiplex), 22 append-css (arg1 = viewport width milli, 900.0
// floor; empty text re-emits the named document's scene),
// 23 compact (rebuilds the named document's slots; returns the
// pre-compact slot count in that document), 24 trim (returns
// trim_memory() of the process, 1; memory is process-wide),
// 25 image-set-meta (arg1 = image index, arg_bytes = host img id;
// intrinsic-size back-compat dimensions 0, failed 0),
// 26 canvas background color, 27 content height in milli-px,
// 28 script-is-module (arg1 = script index),
// 29 recompute-and-layout (arg1 = viewport width milli-px,
// 1024.0 when 0 — the op-20 convention; restyles + relayouts the
// named document, returns its scene count; batch 19),
// 30 step-queue (arg1 = intent kind, arg_bytes = intent arg;
// returns 0; batch 19), 31 step (returns and consumes the named
// document's next intent; batch 19), 32 step-arg (returns the
// named document's last queued arg without consuming; batch 19),
// 33 layout-height (arg1 = viewport width milli-px, 1024.0 when 0;
// arg2 = viewport height milli-px, 0 keeps the document's current
// height and is a pure width layout; a non-zero height restyles
// then relayouts — vh-class px values are frozen in computed
// styles; batch 27), 34 recompute-height (arg1 =
// width milli, 1024.0 when 0; arg2 = height milli, 0 keeps the
// current height and is a pure width relayout; a non-zero height
// forces the restyle height media queries need; batch 27).
// Batch 43 fills ops 35-37: the named document's live dirty tuple
// (`Engine.scene_dirty` / `style_dirty` / `semantic_dirty`,
// core/types.goose; answered 0/1 each). Scene dirtiness is stamped
// true by every DOM/CSS mutation and by style recompute
// (`css_compute_styles`, core/css.goose) and cleared only by
// `layout_document` (core/layout.goose); style dirtiness beside it
// and cleared only by `css_compute_styles`; semantic dirtiness
// beside them on mutation and by a style recompute and cleared
// only by `ensure_semantic` (core/semantic.goose). Until these ops
// a host composing both documents under one selection could learn
// the other document's needs only by switching selection and
// probing — and probing with a layout or semantic read consumes
// the very flag it meant to observe (op 8 rebuilds, op 20/29
// relayout) — while style/semantic dirtiness had no read at all,
// only the side effects of a coalesced recompute or a semantic
// rebuild. The reads are pure: none of the three ops invokes
// `ensure_semantic` or a layout pass, so repeated reads never
// consume a flag. Unlike the batch-41/42 flags, `dom_reset` STANDS
// all three true (a closed document still needs its first
// style/layout/semantic pass), so a closed document answers 1/1/1;
// a full load answers 0/0/1 (semantic never rebuilt yet). Pointer
// op 2 keeps its pinned needs-layout semantics (it reads the same
// scene flag under its pointer-family name). Ops 0-34 keep their
// exact pinned semantics. No legacy read export exists for the
// style/semantic flags (scene dirtiness rides only the
// selection-bound needs_layout side effect), so nothing changes
// semantics. Unknown ops and
// doc_ids answer 0 and mutate neither engine. Script boundary
// unchanged: no `__hk_*` prim exposes this export (host/js_prims.c
// gate unaffected, #19).
// Batch 45 fills ops 38-40: the named document's trampoline
// counters (`Engine.pending_intent` armed kind peeked raw — 0 =
// nothing queued, NOT the op-31 consuming derivation — plus
// `next_lis_id` / `next_frame_id`, the plain counters the routed
// listener/frame mints advance; core/dispatch.goose). Until op 38
// the armed kind was observable only by consuming it (op 31
// `step_next` clears it and derives ACT_SUBMIT_GPU/ACT_WAIT_OS),
// and the next-id counters had no read at all — only the minted
// ids themselves, selection-bound orphan/default-run reads
// (batch-14 frame ops 5/6) aside. All three reads are pure, and
// `dom_reset` restamps them to 0/1/1 (closed document answers
// 0/1/1), so a host never mistakes a closed document for a loaded
// one. Ops 0-37 keep their exact pinned semantics.
// Batch 46 fills ops 41/42: the named document's dispatch counters
// (`Engine.orphan_frames` protocol-error polls and
// `Engine.default_runs` completed default actions;
// core/dispatch.goose). Batch 14 routed them only through the
// frame-tagged `hokka_dispatch_frame_op` (ops 5/6), whose token is
// a frame id — frame 0 reads the SELECTED engine and any other
// value routes by its top-bit tag alone — so a host composing both
// documents under one selection could not read either counter by
// DOCUMENT without a live frame id carrying that document's tag
// (or switching selection); with no dispatch in flight there is
// no token at all. Ops 41/42 answer the live counters by doc_id.
// Both reads are pure, and `dom_reset` restamps them to 0/0
// (closed document answers 0/0). Ops 0-40 keep their exact pinned
// semantics.
// Batch 47 fills ops 43-45: the named document's live collection
// lengths (`Engine.listeners.len` listeners ever registered —
// `listener_remove` only tombstones, so the length counts
// tombstones and is monotonic between resets;
// `Engine.tabs.len` lifecycle tabs minted at dense 1-based ids;
// `Engine.frames.len` in-flight dispatch depth, the one count
// that returns to 0 at rest). Until these ops none of the three
// had a named-document read: registers were observable only
// through the minted ids and the selection-bound
// `hokka_dispatch_depth` / batch-14 frame-op 0 pair, and probing
// tabs past their end answers the same fallback whatever the
// document. All three reads are pure. Unlike the batch-45/46
// counters, `dom_reset` restamps listeners/frames to 0 (it clears
// those arrays) but never touches tabs (host lifecycle state
// outlives documents; a closed document still reports its tab
// count). Ops 0-42 keep their exact pinned semantics.
// Batch 48 fills ops 46-56: the named document's remaining live
// storage lengths — `Engine.attrs.len` attribute records ever
// pushed (`set_attr` extends a tail-owning range in place or
// relocates it; `remove_attr` relocates survivors; both monotonic
// between resets), `Engine.slots.len` generational slot mints,
// `Engine.text_buf.len` the append-only text arena (parse/writes
// append; layout may reclaim a trailing slice to
// `layout_text_base`), `Engine.css_buf.len` the append-only
// stylesheet arena, `Engine.free_slots.len` slots awaiting reuse,
// `Engine.dispatch_path.len` frozen ancestors (grows per begin,
// shrinks on end/abort, 0 at rest), `Engine.doctypes.len` doctype
// records, `Engine.css_layers.len` interned `@layer` names
// (re-cleared and re-interned by every style recompute),
// `Engine.css_var_names.len` / `css_var_vals.len` per-element
// custom-property rows (lockstep; cleared only inside
// `css_compute_styles`, never by `dom_reset`), and
// `Engine.atom_spans.len` interned names (52 well-known seeds plus
// one per newly interned name). Until these ops none of the
// eleven had a named-document read: ledger bytes fuse
// attrs/slots/text into one figure that cannot be split back
// apart, path length was observable only through frame depth (a
// different unit), and layers/vars/atoms/doctypes were
// observable nowhere else. All eleven reads are pure.
// `dom_reset` restamps nine of them to 0 (attrs/slots/text_buf/
// css_buf/free_slots/dispatch_path/doctypes/css_layers/atoms) but
// never touches the css-var rows, so a closed document keeps
// reporting its last cascade's row count (stale by construction).
// Ops 0-45 keep their exact pinned semantics.
// Batch 49 fills ops 57-67: the named document's second-tier storage
// lengths — `Engine.grid_text.len` the grid track-list/area-name arena
// (appended per applied grid declaration; restamped by `dom_reset`
// and by every style recompute), `Engine.css_var_start.len` /
// `css_var_end.len` the per-node custom-property windows (one row per
// node per recompute; never cleared by `dom_reset`),
// `Engine.script_flags.len` the per-script module bits (lockstep with
// `scripts`; restamped by `dom_reset`), `Engine.sem_text.len` the
// Semantic IR name arena (PURE read — unlike op 8 it never builds;
// restamped by `dom_reset` and every semantic rebuild),
// `Engine.sel_rects.len` selection highlight rectangles (rebuilt by
// pointer selection; 0 at rest), `Engine.atom_bytes.len` the
// interned-name byte arena (52 seeds plus per-new-name appends) and
// `Engine.atom_buckets.len` the atom hash table (power-of-two, seeded
// at 128), `Engine.layout_text_base` / `layout_text_end` the layout
// text-reclaim stamps (restamped by every layout, never by reset),
// and `Engine.base_atom_bytes` the post-seed custom-atom baseline
// (never restamped by reset). Until these ops none of the nine had a
// named-document read: ledger bytes fuse grid/semantic text into one
// figure, script flags and selection rects were readable only under
// their own selection, and the rest were observable nowhere else.
// All eleven reads are pure. `dom_reset` restamps six of them to 0
// (grid_text/script_flags/sem_text/sel_rects/atom_bytes/atom_buckets)
// but never the css-var windows, the layout stamps or
// base_atom_bytes, so a closed document keeps reporting those last
// values (stale by construction). Ops 0-56 keep their exact pinned
// semantics.
// Batch 50 fills ops 68-78: the named document's transient/third-tier
// scratch — `Engine.scene_z.len` the stacking-context z side table
// (kept in lockstep with `scene` by `ensure_scene_z` during layout;
// cleared at the end of every `layout_document`, so 0 at rest),
// `Engine.line_items.len` the atomic line-box items (pushed/flushed
// inside layout; cleared at the end of every `layout_document`),
// `Engine.has_line_baseline` / `line_baseline_y` the in-flight
// line-baseline stamp (set inside layout incl. the flex/grid/table
// save/restore discipline; restamped (false, 0) at the end of every
// `layout_document`; op 71 answers milli-px, the op-27 convention),
// `Engine.var_sub_buf.len` the var()-substitution scratch copy (left
// holding the last substituted declaration at rest; cleared and
// refilled per substitution pass; never cleared by `dom_reset`),
// `Engine.out_buf.len` the shared result buffer (filled by
// textContent/URL/form/tree-dump reads; cleared by `dom_reset`),
// `Engine.stress_buf.len` the judged-memory stress allocation
// (selection-bound `hokka_stress_alloc`; never touched by
// `dom_reset`), `Engine.decoded_html.len` the non-UTF-8 decode copy
// (0 for a borrowed UTF-8 parse; written before `dom_reset` inside
// `html_parse`, so a load's reset leaves it standing),
// `Engine.pending_arg` the companion of `pending_intent` (stamped
// together by `queue_intent`; `step_next` disarms the kind but
// never clears the arg; PURE read — never consumes, unlike op 31;
// restamped to 0 by `dom_reset`), `Engine.tree_depth` the shared
// recursion guard (0 at rest outside every walk), and
// `Engine.doc_root` the dense document-node index (NONE_U32 when
// no document stands; restamped by `dom_reset`). Until these ops
// none of the eleven had a named-document read. All eleven reads
// are pure. `dom_reset` restamps three of them (out_buf/
// pending_arg/doc_root) but never scene_z/line_items/baseline/
// var_sub_buf/stress_buf/decoded_html/tree_depth, so a closed
// document keeps reporting those last values (stale by
// construction). Ops 0-67 keep their exact pinned semantics.
// Batch 51 fills ops 79-88: the named document's DocMeta
// offset/length stamps — `Engine.doc_meta.title_off`/`title_len`
// (the first `<title>` text range in `text_buf`, stamped by
// `collect_html_resources` and the parse text path),
// `lang_off`/`lang_len` (`<html lang>`), `desc_off`/`desc_len`
// (`<meta name=description content>`), `canonical_off`/
// `canonical_len` (`<link rel=canonical href>`), and
// `robots_off`/`robots_len` (`<meta name=robots content>`), the
// last four stamped by `record_element_meta` (core/html.goose) on
// every parse. Batches 36/37 already routed the SLICES (text ops
// 0/21-24, the charset hint text op 25), but the live off/len
// PAIRS were observable nowhere else: `text_buf` offsets are
// arena-internal (batch 48 answers only its total length), so a
// host composing page+chrome under one selection could read
// either document's meta text yet never learn where it stands in
// that document's arena — nor pin that a closed document's
// ranges were restamped to (0,0) while its arena length keeps the
// pre-reset figure. All ten reads are pure; `dom_reset` restamps
// all ten to 0 (`DocMeta { .. }`), so a closed document answers
// 0 ten times over and reloads re-stamp fresh live ranges. Ops
// 0-78 keep their exact pinned semantics.
// Batch 52 fills ops 89-94: the named document's raw
// dense-index residue and identity words — `Engine.hover_dense`
// (the raw hovered-node dense index read by the `:hover` walk;
// the batch-39 handle form re-resolves it, so NONE_U32 and stale
// stamps were observable nowhere else), `focus_dense` (the raw
// focused-control dense index; the batch-40 handle form gates on
// live+editable, so a since-destroyed control's residue was
// observable nowhere else), `canvas_bg_node` (the raw
// canvas-origin dense index; the batch-38 handle form answers 0
// for none-propagated and for a destroyed origin whose slot was
// reused (generation moved on); a lone destroy still mints the
// stale handle — `node_handle` guards only slot liveness),
// `viewport_h` in milli-px (the RAW stamped height; the
// batch-29 pair answers the 700.0 fallback for a non-positive
// raw field, so a standing 700.0 stamp — the field's own type
// default — is indistinguishable there from the fallback),
// `doc_tag` (the handle-tag word minted
// into every handle) and `doc_id` (the identity stamped on every
// SceneItem/SemanticNode). All six reads are pure; the three
// dense fields are restamped to NONE_U32 by `dom_reset` and
// re-stamped fresh by reloads/interaction, while the identity
// words and the raw viewport height standing value survive
// resets (`dom_reset` never touches `doc_tag`/`doc_id`/
// `viewport_h`). Ops 0-88 keep their exact pinned semantics.
// Batch 53 fills ops 95-100: the named document's listener
// RECORDS (`Listener` in eng.listeners, core/types.goose) keyed
// by the record index in arg1 (the batch-16 op-28 script-flags
// precedent) — op 95 the plain per-engine `id` (chrome stores
// plain ids and tags only on the way out, the batch-13 idiom, so
// op 95 answers the untagged counter and the tagged mint minus
// DOC_CHROME_TAG), op 96 the raw `slot_id` (the generational slot
// the listener sits on; a destroyed target's slot word still
// answers here — the batch-52 raw-residue idiom), op 97 the
// event-kind word handed to `listener_add`, op 98 `capture`,
// op 99 `once`, op 100 `removed` (the tombstone `listener_remove`
// stamps). Until op 95 none of the six fields had ANY read in
// either document: batch 47 routed only the count (op 43) and
// batch 45 the next-id counter (op 39), so a host composing
// page+chrome under one selection could not audit either
// document's registrations — which node a listener sits on,
// which kind it waits for, capture/once, or liveness — without
// switching selection and probing by dispatching, which itself
// mutates frame state. Out-of-range indices (including the
// at-length index of a closed document) answer 0 for every
// field; all six reads are pure; `dom_reset` clears
// `eng.listeners` (and restamps `next_lis_id` to 1), so a closed
// document answers 0 six times over and reloads re-mint ids from
// 1 in that document only. Ops 0-94 keep their exact pinned
// semantics.
// Batch 55 fills ops 112-118: the named document's decoded-image
// RECORDS (`ImageMeta` in eng.images, core/types.goose) keyed by
// the record index in arg1 (the batch-16 op-28 / batch-53/54
// precedent) — op 112 the host `img_id` a decode stamp recorded
// (the full u32 the batch-28 full-dims route carries losslessly),
// ops 113/114 `nat_w`/`nat_h`, ops 115/116 `dec_w`/`dec_h`, op 117
// `failed` (the decode-failure stamp), op 118 the RAW
// `dom_dense` (the dense index of the owning `<img>` node stamped
// at parse by `collect_html_resources`, core/html.goose; a CSS
// background-image record reads NONE_U32 — the batch-52
// raw-residue idiom). Until op 112 none of the seven fields had a
// direct read: batch 48 routed only the image COUNT (op 5) and
// the batch-16 text multiplex the `src` slice (text op 6), while
// the stamp itself surfaced only after a mutating
// `recompute_and_layout` — the kind-3 SceneItem carries `img_id`
// at the laid-out box (the natural/decoded dimensions clamped to
// the element's CSS box and the viewport), and `failed` /
// `dom_dense` surfaced nowhere at all. All seven reads are pure
// (never a `scene_dirty` stamp); out-of-range indices — including
// the at-length index of a closed document — answer 0 for every
// field, op 118 included, so a closed document answers 0 seven
// times over rather than NONE_U32; `dom_reset` clears
// `eng.images` (core/dom.goose), so no record stands after a
// reset and reloads re-register fresh zero-stamp records in that
// document only. Ops 0-111 keep their exact pinned semantics.
// Batch 56 fills ops 119-126: the named document's CSS rule
// RECORDS (`CssRule` in eng.css_rules, core/types.goose) keyed by
// the record index in arg1 (the batch-16 op-28 / batch-53/54/55
// precedent) — op 119 `sel_off` and op 120 `sel_len` (the selector
// slice in `css_buf` stamped by `parse_css_range`,
// core/css.goose; the `::before`/`::after` suffix is already
// stripped from the length), ops 121/122 `decl_off`/`decl_len`
// (the raw declaration-block slice in `css_buf`, just past `{`
// with the closing `}` excluded), op 123 `spec` (the simplified
// cascade word: #id=100, .class=10, tag=1, pseudo element +1),
// op 124 `order` (the source-order stamp counting from 0; bodies
// inside non-matching @media/@supports stamp nothing and consume
// no order), op 125 the RAW `layer_order` (the 0-based @layer
// priority from `intern_css_layer`, or NONE_U32 when unlayered —
// the batch-52/55 raw-residue idiom), and op 126 `pseudo`
// (0 none / 1 ::before / 2 ::after). Until op 119 none of the
// eight fields had a named-document read: batch 47 routed only
// the rule COUNT (op 2) and batch 48 the `css_buf` length (op 49),
// and no text-multiplex op answers a rule's selector or
// declaration slice, so a host composing page+chrome under one
// selection could not audit either document's parsed rules —
// which selector a record carries, its cascade specificity, its
// source order, or its @layer priority — without switching
// selection and re-deriving offsets by hand. All eight reads are
// pure (never a re-parse, never a `scene_dirty` stamp);
// out-of-range indices — including the at-length index of a
// closed document — answer 0 for every field, op 125 included,
// so a closed document answers 0 eight times over rather than
// NONE_U32; `dom_reset` clears `eng.css_rules` (core/dom.goose),
// so no record stands after a reset and reloads re-parse fresh
// records in that document only. Ops 0-118 keep their exact
// pinned semantics.
// Batch 57 fills ops 127-132: the named document's doctype
// RECORDS (`DoctypeData` in eng.doctypes, core/types.goose) keyed
// by the record index in arg1 (the batch-16 op-28 /
// batch-53/54/55/56 precedent) — ops 127/128 `name_start` /
// `name_len`, ops 129/130 `pub_start` / `pub_len`, and ops
// 131/132 `sys_start` / `sys_len` (the name/public/system slices
// in `text_buf` stamped contiguously, in that order, by
// `create_doctype`, core/html_dom.goose; an absent public or
// system id stamps its start at the append point with length
// 0). Until op 127 none of the six fields had a named-document
// read: batch 48 routed only the doctype COUNT (op 52), and no
// text-multiplex op answers a doctype slice, so a host composing
// page+chrome under one selection could not audit either
// document's parsed `<!DOCTYPE ...>` declaration — which name,
// public id, or system id a record carries — without switching
// selection and re-deriving offsets by hand. All six reads are
// pure (never a re-parse, never a `scene_dirty` stamp);
// out-of-range indices — including the at-length index of a
// closed document — answer 0 for every field, so a closed
// document answers 0 six times over; `dom_reset` clears
// `eng.doctypes` (core/dom.goose), so no record stands after a
// reset and reloads re-parse fresh records in that document
// only. Ops 0-126 keep their exact pinned semantics.
// Batch 58 fills ops 133-158: the named document's Attr-family
// RECORDS (`Attr` in eng.ext_css / eng.font_faces / eng.scripts /
// eng.css_layers / eng.css_var_names / eng.css_var_vals, plus
// `StrSpan` in eng.atom_spans — core/types.goose, core/atoms.goose)
// keyed by the record index in arg1 (the batch-16 op-28 /
// batch-53..57 precedent) — four ops per Attr family
// (`name_off`/`name_len`/`val_off`/`val_len`, ops 133-136 ext_css,
// 137-140 font_faces, 141-144 scripts, 145-148 css_layers,
// 149-152 css_var_names, 153-156 css_var_vals) and two ops for
// atoms (157 `start`, 158 `len`, the slice in `atom_bytes`).
// Until op 133 none of the twenty-six fields had a numeric
// named-document read: batches 16/47/48 routed only the COUNTS
// (ops 3/4/6/53/54/55/56) and the batch-16 text multiplex the
// ext-css href / font-face family+src / script src+code SLICES
// (text ops 1-5), while the css-layer names, the css-var rows and
// the atom spans had no read at all — so a host composing
// page+chrome under one selection could read either document's
// hrefs and fonts yet never learn where their stamps stand in
// that document's arenas, nor audit its layers, custom-property
// rows, or interned atoms, without switching selection. All
// twenty-six reads are pure (never a re-parse, never a
// `scene_dirty` stamp); out-of-range indices — including the
// at-length index of a closed document — answer 0 for every
// field, so a closed document answers 0 twenty-six times over
// for the reset-cleared families. `dom_reset` clears
// `eng.ext_css`/`eng.font_faces`/`eng.scripts`/`eng.css_layers`
// (core/dom.goose), so those records vanish on close and
// reloads re-parse fresh ones in that document only; the css-var
// rows are NOT cleared by `dom_reset` (cleared only inside the
// style recompute — the batch-48 residue idiom), so a closed
// document keeps reporting its last cascade rows, while the atom
// table IS cleared by `dom_reset` (core/dom.goose clears
// `atom_spans`/`atom_bytes`; re-seeded by the next parse), so a
// closed document answers 0 for every atom op until a reload.
// Ops 0-132 keep their exact pinned semantics.
// Batch 54 fills ops 101-111: the named document's dispatch frame
// RECORDS (`DispatchFrame` in eng.frames, core/types.goose) keyed
// by the record index in arg1 (the batch-16 op-28 / batch-53
// precedent) — op 101 the plain per-engine `frame_id` (chrome
// stores plain ids and tags only on the way out, the batch-53
// idiom, so op 101 answers the untagged counter and the tagged
// mint minus DOC_CHROME_TAG), op 102 the event-kind word handed
// to `dispatch_begin`, op 103 the raw `target` slot word (the
// target's generational slot stamped at begin; a destroyed
// target's slot word still answers here — the batch-52
// raw-residue idiom), op 104 `path_start` (start index of this
// frame's frozen slice in `dispatch_path`), op 105 `path_len`
// (frozen ancestor count), op 106 `path_idx` (live cursor into
// the frozen path), op 107 `phase` (1 capture / 2 target / 3
// bubble; the `PHASE_*` words of core/types.goose), op 108
// `lis_cursor` (live listener-scan cursor), op 109 `lis_limit`
// (the dispatch-wide listener snapshot recorded at begin —
// listeners past it are never invoked in this dispatch,
// core/dispatch.goose), op 110 `stopped` (the
// `dispatch_stop_frame` stamp) and op 111 `canceled` (the
// `dispatch_cancel_frame` stamp). Until op 101 none of the
// eleven fields had a named-document read: batch 47 routed only
// the frame count (op 45), batch 45 the next-frame-id counter
// (op 40), and the batch-14 frame_op multiplex answers depth,
// counters and the mutating teardown ops — never the stored
// field words — while probing by `dispatch_next` itself advances
// `path_idx`/`phase`/`lis_cursor`, so a host composing
// page+chrome under one selection could not audit either
// document's in-flight dispatches without disturbing them.
// Out-of-range indices (including the at-length index of a
// closed document) answer 0 for every field; all eleven reads
// are pure (a read never counts as an orphan poll); `dom_reset`
// clears `eng.frames` (and restamps `next_frame_id` to 1), so a
// closed document answers 0 eleven times over and reloads
// re-mint frame ids from 1 in that document only. Ops 0-100 keep
// their exact pinned semantics.
export fn hokka_doc_state_op(op: u32, doc_id: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_doc_state_op__doc(eng_page, op, arg1, arg2, arg_bytes);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_state_op__doc(eng_chrome, op, arg1, arg2, arg_bytes);
    }
    0
}

// Per-document body of hokka_doc_state_op; `eng` is the document `doc_id`
// names [M:I1].
fn hokka_doc_state_op__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if op == 0 { return eng.nodes.len as u64; }
    if op == 1 { return eng.styles.len as u64; }
    if op == 2 { return eng.css_rules.len as u64; }
    if op == 3 { return eng.scripts.len as u64; }
    if op == 4 { return eng.ext_css.len as u64; }
    if op == 5 { return eng.images.len as u64; }
    if op == 6 { return eng.font_faces.len as u64; }
    if op == 7 { return eng.scene.len as u64; }
    if op == 8 { ensure_semantic(eng); return eng.semantic.len as u64; }
    if op == 9 { return tabs_sleep_background(eng, arg1) as u64; }
    if op == 10 { return tab_register(eng, arg_bytes) as u64; }
    if op == 11 { return tab_transition(eng, arg1, arg2 as u8) as u64; }
    if op == 12 { return tab_get_state(eng, arg1) as u64; }
    if op == 13 { return tab_get_gpu_bytes(eng, arg1); }
    if op == 14 { return tab_set_reason(eng, arg1, arg2 as u8) as u64; }
    if op == 15 { return tab_set_gpu_bytes(eng, arg1, arg_bytes) as u64; }
    if op == 16 { return eng.timings.html_parse_us as u64; }
    if op == 17 { return eng.timings.css_compute_us as u64; }
    if op == 18 { return eng.timings.layout_us as u64; }
    if op == 19 { return ledger_total_bytes(eng); }
    if op == 20 {
        let width = if arg1 == 0 { 1024.0 } else { (arg1 as f32) / 1000.0 };
        return hokka_layout__doc(eng, width) as u64;
    }
    if op == 22 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        return hokka_append_css__doc(eng, "", width) as u64;
    }
    if op == 23 { return hokka_compact__doc(eng) as u64; }
    if op == 24 {
        if trim_memory() { return 1; }
        return 0;
    }
    if op == 25 {
        hokka_image_set_meta__doc(eng, arg1, arg_bytes as u32, 0, 0, 0);
        return 0;
    }
    if op == 26 { return eng.canvas_bg as u64; }
    if op == 27 { return (eng.content_height * 1000.0) as u64; }
    if op == 28 {
        if arg1 >= eng.script_flags.len { return 0; }
        return eng.script_flags[arg1] as u64;
    }
    if op == 29 {
        let width = if arg1 == 0 { 1024.0 } else { (arg1 as f32) / 1000.0 };
        return hokka_recompute_and_layout__doc(eng, width) as u64;
    }
    if op == 30 {
        hokka_step_queue__doc(eng, arg1, arg_bytes);
        return 0;
    }
    if op == 31 { return hokka_step__doc(eng) as u64; }
    if op == 32 { return hokka_step_arg__doc(eng); }
    if op == 33 {
        let width = if arg1 == 0 { 1024.0 } else { (arg1 as f32) / 1000.0 };
        let height = (arg2 as f32) / 1000.0;
        return hokka_layout__doc_h(eng, width, height) as u64;
    }
    if op == 34 {
        let width = if arg1 == 0 { 1024.0 } else { (arg1 as f32) / 1000.0 };
        let height = (arg2 as f32) / 1000.0;
        return hokka_recompute_and_layout__doc_h(eng, width, height) as u64;
    }
    if op == 35 {
        if eng.scene_dirty { return 1; }
        return 0;
    }
    if op == 36 {
        if eng.style_dirty { return 1; }
        return 0;
    }
    if op == 37 {
        if eng.semantic_dirty { return 1; }
        return 0;
    }
    // Batch 45 (#206): the trampoline counters and the armed
    // intent peek. Op 38 answers the raw `pending_intent` armed
    // kind (0 = nothing queued) WITHOUT consuming it — op 31
    // `step_next` clears it and derives ACT_SUBMIT_GPU/
    // ACT_WAIT_OS, so the standing kind was observable only by
    // disarming it. Ops 39/40 answer the plain next-id counters
    // `listener_add`/`dispatch_begin` will mint from (the routed
    // exports tag chrome mints; the counters stay untagged).
    // All three are restamped by `dom_reset` (0/1/1).
    if op == 38 { return eng.pending_intent as u64; }
    if op == 39 { return eng.next_lis_id as u64; }
    if op == 40 { return eng.next_frame_id as u64; }
    // Batch 46 (#206): the dispatch counters by DOCUMENT. Op 41
    // answers `orphan_frames` (protocol-error polls: a buried
    // next/end poll increments it by 1 in the owning engine) and
    // op 42 `default_runs` (completed default actions: a normal
    // non-canceled end increments it by 1). Until op 41 both were
    // readable only through the frame-tagged batch-14 multiplex
    // (ops 5/6 — frame 0 reads the selected engine, any other id
    // routes by its top-bit tag alone) or the selection-bound
    // legacy reads, so a host needed a live frame id (or a
    // selection switch) to name a document's counters. Both reads
    // are pure; `dom_reset` restamps them to 0/0.
    if op == 41 { return eng.orphan_frames as u64; }
    if op == 42 { return eng.default_runs as u64; }
    // Batch 47 (#206): the live collection lengths by DOCUMENT.
    // Op 43 answers `listeners.len` (records ever pushed by
    // `listener_add`; `listener_remove` tombstones in place, so
    // removed listeners still count and the length is monotonic
    // between `dom_reset`s), op 44 `tabs.len` (dense 1-based
    // lifecycle tab mints; `dom_reset` never clears the array —
    // host lifecycle state outlives documents, so a closed
    // document still reports its tab count), and op 45
    // `frames.len` (in-flight dispatch depth: begins push, ends
    // and aborts pop, buried polls move nothing, 0 at rest).
    // Until op 43 none of the three had a named-document read —
    // only the minted ids, the selection-bound
    // `hokka_dispatch_depth` and the batch-14 frame-op 0 pair read
    // frames by selection/frame tag. All three reads are pure;
    // `dom_reset` restamps listeners/frames to 0 and leaves tabs.
    if op == 43 { return eng.listeners.len as u64; }
    if op == 44 { return eng.tabs.len as u64; }
    if op == 45 { return eng.frames.len as u64; }
    // Batch 48 (#206): the remaining storage lengths by DOCUMENT.
    // Op 46 answers `attrs.len` (records ever pushed; `set_attr`
    // extends a tail-owning range in place or relocates it to the
    // tail, `remove_attr` relocates survivors — both monotonic
    // between resets), op 47 `slots.len` (generational slot mints;
    // `alloc_node` pops a free slot or mints fresh), op 48
    // `text_buf.len` (append-only arena; layout may reclaim a
    // trailing slice back to `layout_text_base`), op 49
    // `css_buf.len` (append-only stylesheet arena), op 50
    // `free_slots.len` (slots awaiting reuse; `destroy_node`
    // pushes, `alloc_node` pops), op 51 `dispatch_path.len`
    // (frozen ancestors: begins grow it by the target's ancestor
    // count, ends/aborts shrink it, 0 at rest), op 52
    // `doctypes.len` (one record per created doctype token),
    // op 53 `css_layers.len` (interned `@layer` names; cleared
    // and re-interned by every style recompute), ops 54/55
    // `css_var_names.len` / `css_var_vals.len` (per-element
    // custom-property rows, pushed in lockstep), and op 56
    // `atom_spans.len` (interned names: the 52 well-known seeds
    // plus one per newly interned name). Until op 46 none of the
    // eleven had a named-document read — ledger bytes fuse
    // attrs/slots/text into one figure, path length was only
    // frame depth in another unit, and layers/vars/atoms/doctypes
    // were observable nowhere else. All eleven reads are pure;
    // `dom_reset` restamps nine of them to 0 but never the
    // css-var rows (cleared only inside `css_compute_styles`),
    // so a closed document keeps reporting its last cascade.
    if op == 46 { return eng.attrs.len as u64; }
    if op == 47 { return eng.slots.len as u64; }
    if op == 48 { return eng.text_buf.len as u64; }
    if op == 49 { return eng.css_buf.len as u64; }
    if op == 50 { return eng.free_slots.len as u64; }
    if op == 51 { return eng.dispatch_path.len as u64; }
    if op == 52 { return eng.doctypes.len as u64; }
    if op == 53 { return eng.css_layers.len as u64; }
    if op == 54 { return eng.css_var_names.len as u64; }
    if op == 55 { return eng.css_var_vals.len as u64; }
    if op == 56 { return eng.atom_spans.len as u64; }
    // Batch 49 (#206): the second-tier storage lengths by DOCUMENT.
    // Op 57 answers `grid_text.len` (grid track-list/area-name arena;
    // `store_grid_text` appends per applied grid declaration;
    // restamped to 0 by `dom_reset` and by every style recompute),
    // ops 58/59 `css_var_start.len` / `css_var_end.len` (one window
    // row per node, pushed by `css_compute_styles` after clearing;
    // never cleared by `dom_reset`, so a closed document keeps
    // reporting its last cascade's window count), op 60
    // `script_flags.len` (one module-bit byte per recorded script,
    // pushed in lockstep with `scripts`; restamped to 0 by
    // `dom_reset`), op 61 `sem_text.len` (Semantic IR name arena;
    // PURE — unlike op 8 it never calls `ensure_semantic`, so a
    // document nobody has built yet still answers 0; restamped to 0
    // by `dom_reset` and by every semantic rebuild), op 62
    // `sel_rects.len` (selection highlight rectangles; rebuilt by
    // pointer selection, 0 at rest; restamped to 0 by `dom_reset`
    // and `selection_clear`), op 63 `atom_bytes.len` (interned-name
    // byte arena: the 52 seeds plus one append per newly interned
    // name; restamped to 0 by `dom_reset`), op 64
    // `atom_buckets.len` (open-addressed atom hash table, power-of-
    // two, doubled past 70% load; restamped to 0 by `dom_reset`,
    // re-seeded to 128 on the next parse), ops 65/66
    // `layout_text_base` / `layout_text_end` (the layout text-arena
    // reclaim stamps; restamped by every `layout_document`, never by
    // `dom_reset`), and op 67 `base_atom_bytes` (custom-atom byte
    // baseline stamped after seeding; never restamped by
    // `dom_reset`). Until op 57 none of the nine had a named-
    // document read — ledger bytes fuse grid/semantic text into one
    // figure, script flags and selection rects were readable only
    // under their own selection, and the rest were observable
    // nowhere else. All eleven reads are pure.
    if op == 57 { return eng.grid_text.len as u64; }
    if op == 58 { return eng.css_var_start.len as u64; }
    if op == 59 { return eng.css_var_end.len as u64; }
    if op == 60 { return eng.script_flags.len as u64; }
    if op == 61 { return eng.sem_text.len as u64; }
    if op == 62 { return eng.sel_rects.len as u64; }
    if op == 63 { return eng.atom_bytes.len as u64; }
    if op == 64 { return eng.atom_buckets.len as u64; }
    if op == 65 { return eng.layout_text_base as u64; }
    if op == 66 { return eng.layout_text_end as u64; }
    if op == 67 { return eng.base_atom_bytes as u64; }
    // Batch 50 (#206): the transient/third-tier scratch by DOCUMENT.
    // Op 68 answers `scene_z.len` (stacking z side table, lockstep
    // with `scene` during layout, cleared at every layout's end),
    // op 69 `line_items.len` (atomic line-box items, cleared at
    // every layout's end), op 70 `has_line_baseline` (0/1), op 71
    // `line_baseline_y` in milli-px (the op-27 convention; restamped
    // to (0,0) at every layout's end, never by `dom_reset`),
    // op 72 `var_sub_buf.len` (var() substitution scratch, left
    // holding the last substituted declaration; never cleared by
    // `dom_reset`), op 73 `out_buf.len` (shared result buffer;
    // restamped to 0 by `dom_reset`), op 74 `stress_buf.len`
    // (judged-memory stress allocation; never touched by
    // `dom_reset`), op 75 `decoded_html.len` (non-UTF-8 decode copy,
    // 0 when borrowed; written before `dom_reset` inside
    // `html_parse`), op 76 `pending_arg` (PURE companion of op 38:
    // `step_next` disarms the kind but never clears the arg, so a
    // consumed intent's arg stands; restamped to 0 by `dom_reset`),
    // op 77 `tree_depth` (recursion guard, 0 at rest), op 78
    // `doc_root` (dense document-node index, NONE_U32 = 4294967295
    // when no document stands; restamped by `dom_reset`). All
    // eleven reads are pure.
    if op == 68 { return eng.scene_z.len as u64; }
    if op == 69 { return eng.line_items.len as u64; }
    if op == 70 {
        if eng.has_line_baseline { return 1; }
        return 0;
    }
    if op == 71 { return (eng.line_baseline_y * 1000.0) as u64; }
    if op == 72 { return eng.var_sub_buf.len as u64; }
    if op == 73 { return eng.out_buf.len as u64; }
    if op == 74 { return eng.stress_buf.len as u64; }
    if op == 75 { return eng.decoded_html.len as u64; }
    if op == 76 { return eng.pending_arg; }
    if op == 77 { return eng.tree_depth as u64; }
    if op == 78 { return eng.doc_root as u64; }
    // Batch 51 (#206): the DocMeta offset/length stamps by DOCUMENT.
    // Ops 79/80 `doc_meta.title_off`/`title_len` (first `<title>`
    // text range in `text_buf`; stamped by `collect_html_resources`
    // and the parse text path), 81/82 `lang_off`/`lang_len`
    // (`<html lang>`), 83/84 `desc_off`/`desc_len` (`<meta
    // name=description content>`), 85/86 `canonical_off`/
    // `canonical_len` (`<link rel=canonical href>`), 87/88
    // `robots_off`/`robots_len` (`<meta name=robots content>`); the
    // last four pairs are stamped by `record_element_meta`
    // (core/html.goose) on every parse. Batches 36/37 already
    // routed the SLICES (text ops 0/21-24, charset text op 25),
    // but the live off/len PAIRS were observable nowhere else:
    // `text_buf` offsets are arena-internal (op 48 answers only
    // the arena's total length), so a host composing page+chrome
    // under one selection could read either document's meta text
    // yet never learn where it stands in that document's arena.
    // All ten reads are pure; `dom_reset` restamps all ten to 0
    // (`DocMeta { .. }`), so a closed document answers 0 ten times
    // over and reloads re-stamp fresh live ranges.
    if op == 79 { return eng.doc_meta.title_off as u64; }
    if op == 80 { return eng.doc_meta.title_len as u64; }
    if op == 81 { return eng.doc_meta.lang_off as u64; }
    if op == 82 { return eng.doc_meta.lang_len as u64; }
    if op == 83 { return eng.doc_meta.desc_off as u64; }
    if op == 84 { return eng.doc_meta.desc_len as u64; }
    if op == 85 { return eng.doc_meta.canonical_off as u64; }
    if op == 86 { return eng.doc_meta.canonical_len as u64; }
    if op == 87 { return eng.doc_meta.robots_off as u64; }
    if op == 88 { return eng.doc_meta.robots_len as u64; }
    // Batch 52 (#206): the raw dense-index residue and identity
    // words by DOCUMENT. Ops 89/90/91 answer the RAW
    // `hover_dense` (stamped by `pointer_set_hover`, read by the
    // `:hover` walk), `focus_dense` (stamped by
    // `hokka_input_at__doc`, read by the keyboard bodies) and
    // `canvas_bg_node` (stamped by `resolve_canvas_background`)
    // dense indices. Their handle forms (pointer op 9, doc-mode
    // ops 23/22) re-resolve/gate them, so NONE_U32 at rest and a
    // destroyed node's stale residue were observable nowhere
    // else — the raw reads pin both. Op 92 answers the RAW
    // `viewport_h` in milli-px (the batch-29 pair answers the
    // 700.0 fallback instead, hiding a non-positive raw stamp;
    // the field's own default is 700.0). Ops 93/94
    // answer `doc_tag` (the handle tag minted by `make_handle`)
    // and `doc_id` (stamped on every SceneItem/SemanticNode).
    // All six reads are pure; `dom_reset` restamps the three
    // dense fields to NONE_U32 but never touches the identity
    // words or the raw height, so a closed document keeps
    // answering those.
    if op == 89 { return eng.hover_dense as u64; }
    if op == 90 { return eng.focus_dense as u64; }
    if op == 91 { return eng.canvas_bg_node as u64; }
    if op == 92 { return (eng.viewport_h * 1000.0) as u64; }
    if op == 93 { return eng.doc_tag as u64; }
    if op == 94 { return eng.doc_id as u64; }
    // Batch 53 (#206): the listener RECORDS by DOCUMENT, keyed by
    // the record index in arg1 (the batch-16 op-28 precedent).
    // Op 95 answers the plain per-engine `id` (chrome stores
    // plain ids; the DOC_CHROME_TAG rides only the minted return
    // of `listener_add`/`dispatch_next`, the batch-13 idiom),
    // op 96 the raw `slot_id`, op 97 the event-kind word, op 98
    // `capture`, op 99 `once`, op 100 the `removed` tombstone.
    // All six reads are pure; out-of-range indices answer 0 for
    // every field, and `dom_reset` clears `eng.listeners`, so a
    // closed document answers 0 six times over.
    if op >= 95 && op <= 100 {
        if arg1 >= eng.listeners.len { return 0; }
        let rec .= eng.listeners[arg1];
        if op == 95 { return rec.id as u64; }
        if op == 96 { return rec.slot_id as u64; }
        if op == 97 { return rec.kind as u64; }
        if op == 98 {
            if rec.capture { return 1; }
            return 0;
        }
        if op == 99 {
            if rec.once { return 1; }
            return 0;
        }
        if rec.removed { return 1; }
        return 0;
    }
    // Batch 54 (#206): the dispatch frame RECORDS by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53 precedent). Op 101 answers the plain per-engine
    // `frame_id` (chrome stores plain ids; the DOC_CHROME_TAG
    // rides only the minted return of `dispatch_begin`, the
    // batch-13/53 idiom), op 102 the event-kind word, op 103 the
    // raw `target` slot word, op 104 `path_start`, op 105
    // `path_len`, op 106 `path_idx`, op 107 `phase`, op 108
    // `lis_cursor`, op 109 `lis_limit` (the begin-time listener
    // snapshot), op 110 `stopped` and op 111 `canceled`. All
    // eleven reads are pure (never an orphan poll); out-of-range
    // indices answer 0 for every field, and `dom_reset` clears
    // `eng.frames`, so a closed document answers 0 eleven times
    // over.
    if op >= 101 && op <= 111 {
        if arg1 >= eng.frames.len { return 0; }
        let frame .= eng.frames[arg1];
        if op == 101 { return frame.frame_id as u64; }
        if op == 102 { return frame.kind as u64; }
        if op == 103 { return frame.target as u64; }
        if op == 104 { return frame.path_start as u64; }
        if op == 105 { return frame.path_len as u64; }
        if op == 106 { return frame.path_idx as u64; }
        if op == 107 { return frame.phase as u64; }
        if op == 108 { return frame.lis_cursor as u64; }
        if op == 109 { return frame.lis_limit as u64; }
        if op == 110 {
            if frame.stopped { return 1; }
            return 0;
        }
        if frame.canceled { return 1; }
        return 0;
    }
    // Batch 55 (#206): the decoded-image RECORDS by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53/54 precedent). Op 112 answers the host `img_id` a
    // decode stamp recorded (the full u32 the batch-28
    // full-dims route carries), ops 113/114 `nat_w`/`nat_h`,
    // ops 115/116 `dec_w`/`dec_h`, op 117 `failed` (the
    // decode-failure stamp), op 118 the RAW `dom_dense` (the
    // owning `<img>` node's dense index stamped at parse; a CSS
    // background-image record reads NONE_U32 — the batch-52
    // raw-residue idiom). All seven reads are pure (never a
    // `scene_dirty` stamp); out-of-range indices answer 0 for
    // every field, op 118 included, and `dom_reset` clears
    // `eng.images`, so a closed document answers 0 seven times
    // over rather than NONE_U32.
    if op >= 112 && op <= 118 {
        if arg1 >= eng.images.len { return 0; }
        let image .= eng.images[arg1];
        if op == 112 { return image.img_id as u64; }
        if op == 113 { return image.nat_w as u64; }
        if op == 114 { return image.nat_h as u64; }
        if op == 115 { return image.dec_w as u64; }
        if op == 116 { return image.dec_h as u64; }
        if op == 117 { return image.failed as u64; }
        return image.dom_dense as u64;
    }
    // Batch 56 (#206): the CSS rule RECORDS by DOCUMENT, keyed by
    // the record index in arg1 (the batch-16 op-28 /
    // batch-53/54/55 precedent). Ops 119/120 answer `sel_off` /
    // `sel_len` (the `css_buf` selector slice; the pseudo-element
    // suffix is already stripped from the length), ops 121/122
    // `decl_off` / `decl_len` (the raw declaration-block slice),
    // op 123 `spec`, op 124 `order`, op 125 the RAW `layer_order`
    // (NONE_U32 when unlayered), op 126 `pseudo`. All eight reads
    // are pure (never a re-parse); out-of-range indices answer 0
    // for every field, op 125 included, and `dom_reset` clears
    // `eng.css_rules`, so a closed document answers 0 eight times
    // over rather than NONE_U32.
    if op >= 119 && op <= 126 {
        if arg1 >= eng.css_rules.len { return 0; }
        let rule .= eng.css_rules[arg1];
        if op == 119 { return rule.sel_off as u64; }
        if op == 120 { return rule.sel_len as u64; }
        if op == 121 { return rule.decl_off as u64; }
        if op == 122 { return rule.decl_len as u64; }
        if op == 123 { return rule.spec as u64; }
        if op == 124 { return rule.order as u64; }
        if op == 125 { return rule.layer_order as u64; }
        return rule.pseudo as u64;
    }
    // Batch 57 (#206): the doctype RECORDS by DOCUMENT, keyed by
    // the record index in arg1 (the batch-16 op-28 /
    // batch-53/54/55/56 precedent). Ops 127/128 answer
    // `name_start` / `name_len`, ops 129/130 `pub_start` /
    // `pub_len`, ops 131/132 `sys_start` / `sys_len` (the
    // `text_buf` name/public/system slices stamped by
    // `create_doctype`; an absent id stamps length 0). All six
    // reads are pure (never a re-parse); out-of-range indices
    // answer 0 for every field, and `dom_reset` clears
    // `eng.doctypes`, so a closed document answers 0 six times
    // over.
    if op >= 127 && op <= 132 {
        if arg1 >= eng.doctypes.len { return 0; }
        let doctype .= eng.doctypes[arg1];
        if op == 127 { return doctype.name_start as u64; }
        if op == 128 { return doctype.name_len as u64; }
        if op == 129 { return doctype.pub_start as u64; }
        if op == 130 { return doctype.pub_len as u64; }
        if op == 131 { return doctype.sys_start as u64; }
        return doctype.sys_len as u64;
    }
    // Batch 58 (#206): the Attr-family RECORDS by DOCUMENT, keyed
    // by the record index in arg1 (the batch-16 op-28 /
    // batch-53..57 precedent). Ops 133-136 answer
    // `ext_css[arg1]` name_off/name_len/val_off/val_len (name a
    // 0/0 stamp; the href slice sits in val_*), ops 137-140 the
    // same four fields of `font_faces[arg1]` (family name_*, url()
    // val_*), ops 141-144 `scripts[arg1]` (src URL name_*, inline
    // code val_*), ops 145-148 `css_layers[arg1]` (interned name
    // name_*, 0/0 val), ops 149-152 `css_var_names[arg1]` and
    // ops 153-156 `css_var_vals[arg1]` (the custom-property name
    // and value slices both sit in val_*, lockstep rows), and
    // ops 157/158 `atom_spans[arg1]` start/len (the slice in
    // `atom_bytes`). All twenty-six reads are pure (never a
    // re-parse); out-of-range indices answer 0 for every field,
    // and `dom_reset` clears ext_css/font_faces/scripts/css_layers
    // and the atom table so a closed document answers 0 there —
    // the css-var rows keep their batch-48 residue.
    if op >= 133 && op <= 136 {
        if arg1 >= eng.ext_css.len { return 0; }
        let record .= eng.ext_css[arg1];
        if op == 133 { return record.name_off as u64; }
        if op == 134 { return record.name_len as u64; }
        if op == 135 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 137 && op <= 140 {
        if arg1 >= eng.font_faces.len { return 0; }
        let record .= eng.font_faces[arg1];
        if op == 137 { return record.name_off as u64; }
        if op == 138 { return record.name_len as u64; }
        if op == 139 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 141 && op <= 144 {
        if arg1 >= eng.scripts.len { return 0; }
        let record .= eng.scripts[arg1];
        if op == 141 { return record.name_off as u64; }
        if op == 142 { return record.name_len as u64; }
        if op == 143 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 145 && op <= 148 {
        if arg1 >= eng.css_layers.len { return 0; }
        let record .= eng.css_layers[arg1];
        if op == 145 { return record.name_off as u64; }
        if op == 146 { return record.name_len as u64; }
        if op == 147 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 149 && op <= 152 {
        if arg1 >= eng.css_var_names.len { return 0; }
        let record .= eng.css_var_names[arg1];
        if op == 149 { return record.name_off as u64; }
        if op == 150 { return record.name_len as u64; }
        if op == 151 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 153 && op <= 156 {
        if arg1 >= eng.css_var_vals.len { return 0; }
        let record .= eng.css_var_vals[arg1];
        if op == 153 { return record.name_off as u64; }
        if op == 154 { return record.name_len as u64; }
        if op == 155 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op >= 157 && op <= 158 {
        if arg1 >= eng.atom_spans.len { return 0; }
        let span .= eng.atom_spans[arg1];
        if op == 157 { return span.start as u64; }
        return span.len as u64;
    }
    // Batch 59 (#206): the plain attrs-pool RECORDS by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53..58 precedent). Ops 159-162 answer
    // `attrs[arg1]` name_off/name_len/val_off/val_len (the
    // `text_buf` name/value slices every parsed element
    // attribute lives in; the handle-keyed enumerations walk a
    // node's attr_start window over the same records), op 163
    // the `ns` AttrNamespace word (0=None), and op 164 the raw
    // `name_atom` (the interned-name index a custom name carries,
    // NONE_U32 when the name never interned — the batch-52
    // raw-residue idiom). Until op 159 batch 48 had routed only
    // the pool length, so a host composing page+chrome under one
    // selection could read either document's attribute bytes yet
    // never learn where a pool record stands in that document's
    // arena. All six reads are pure (never a re-parse);
    // out-of-range indices answer 0 for every field, op 164
    // included, and `dom_reset` clears `eng.attrs`, so a closed
    // document answers 0 six times over rather than NONE_U32.
    if op >= 159 && op <= 162 {
        if arg1 >= eng.attrs.len { return 0; }
        let record .= eng.attrs[arg1];
        if op == 159 { return record.name_off as u64; }
        if op == 160 { return record.name_len as u64; }
        if op == 161 { return record.val_off as u64; }
        return record.val_len as u64;
    }
    if op == 163 {
        if arg1 >= eng.attrs.len { return 0; }
        let record .= eng.attrs[arg1];
        if record.ns == AttrNamespace.None { return 0; }
        if record.ns == AttrNamespace.XLink { return 1; }
        if record.ns == AttrNamespace.Xml { return 2; }
        return 3;
    }
    if op == 164 {
        if arg1 >= eng.attrs.len { return 0; }
        return eng.attrs[arg1].name_atom as u64;
    }
    // Batch 60 (#206): the per-node custom-property WINDOWS by
    // DOCUMENT, keyed by the dense node index in arg1 (the
    // batch-16 op-28 / batch-53..59 precedent; dense-keyed,
    // never handle-keyed — this multiplex does no dense
    // resolution). Op 165 answers `css_var_start[arg1]` (first
    // lockstep row of dense node arg1's window), op 166
    // `css_var_end[arg1]` (one past the last row; equals start
    // for a node that collected none). Until op 165 batch 49
    // had routed only the window counts (ops 58/59) and
    // batch 58 the lockstep rows the windows index into, so
    // a host composing page+chrome under one selection could
    // read either document's custom-property bytes yet never
    // learn which node owns which rows. Both reads are pure
    // (never a re-cascade); out-of-range indices answer 0 for
    // both fields. Residue: neither `dom_reset` nor a fresh
    // parse touches the windows — only `css_compute_styles`
    // clears and restamps them — so a closed document keeps
    // answering its last cascade windows (the batch-48/49
    // residue idiom), and reloads restamp that document only.
    if op == 165 {
        if arg1 >= eng.css_var_start.len { return 0; }
        return eng.css_var_start[arg1] as u64;
    }
    if op == 166 {
        if arg1 >= eng.css_var_end.len { return 0; }
        return eng.css_var_end[arg1] as u64;
    }
    // Batch 61 (#206): the frozen dispatch-path VALUES by
    // DOCUMENT, keyed by the absolute arena index in arg1 (the
    // batch-16 op-28 / batch-53..60 precedent; arena-keyed,
    // never handle-keyed — this multiplex does no handle
    // resolution, and a frame's slice is
    // `[frames[i].path_start, +path_len)`). Op 167 answers
    // `dispatch_path[arg1]`: the slot ID `freeze_path` stamped
    // at that arena index (target first, document root last,
    // one entry per ancestor). Until op 167 batch 48 had routed
    // only the arena length (op 51) and batch 54 the frame words
    // indexing into it (ops 104/105), so a host composing
    // page+chrome under one selection could audit either
    // document's frames yet never learn the frozen propagation
    // slice without switching selection and re-walking the live
    // tree the frozen copy exists to survive. The read is pure
    // (never an orphan poll); out-of-range indices answer 0.
    // Lifecycle: `dispatch_begin` appends at `dispatch_path.len`,
    // `dispatch_end`/`dispatch_abort_to` resize back to the
    // popped frame's `path_start`, and `dom_reset` clears the
    // arena outright — so a closed document answers 0 at every
    // index (op 51 distinguishes that from a live slot word 0),
    // while a buried frame keeps its slice under a nested begin.
    if op == 167 {
        if arg1 >= eng.dispatch_path.len { return 0; }
        return eng.dispatch_path[arg1] as u64;
    }
    // Batch 62 (#206): the generational SLOT RECORDS by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53..61 precedent; record-keyed, never handle-keyed —
    // this multiplex does no handle->dense resolution). Op 168
    // answers the RAW stored `gen` (before any doc-tag masking;
    // a fresh slot reads 1), op 169 the RAW `dense` back-pointer
    // (NONE_U32 on a dead slot), op 170 `alive`. Until op 168
    // batch 48 had routed only the slot-pool length (op 47), so
    // a host composing page+chrome under one selection could
    // count either document's slots yet never learn a slot's
    // generation, dense back-pointer, or liveness — the three
    // words `resolve_handle`/`destroy_node`/`compact_nodes`
    // adjudicate every handle with. All three reads are pure
    // (never a resolve, retire, or compact); out-of-range
    // indices answer 0 for every field, op 169 included (a live
    // dead slot reads NONE_U32; op 47 distinguishes the two).
    // Lifecycle: `alloc_node` pops a free slot (stamping dense +
    // alive, gen untouched) or mints `Slot { gen: 1, .. }`,
    // `destroy_node` sets alive=false, dense=NONE_U32, gen+=1
    // and pushes the slot to `free_slots`, `compact_nodes`
    // restamps dense on live slots only, and `dom_reset` clears
    // `eng.slots` outright — so a closed document answers 0
    // three times over and reloads re-mint fresh gen-1 slots in
    // that document only.
    if op >= 168 && op <= 170 {
        if arg1 >= eng.slots.len { return 0; }
        let slot .= eng.slots[arg1];
        if op == 168 { return slot.gen as u64; }
        if op == 169 { return slot.dense as u64; }
        if slot.alive { return 1; }
        return 0;
    }
    // Batch 63 (#206): the free-slot STACK VALUES by DOCUMENT,
    // keyed by the stack position in arg1 (the batch-16 op-28 /
    // batch-53..62 precedent; position-keyed, never handle-keyed
    // — this multiplex does no handle->dense resolution). Op 171
    // answers `free_slots[arg1]`: the slot id at that stack
    // position (position 0 is the stack bottom; the last position
    // is the head `alloc_node` pops LIFO). Until op 171 batch 48
    // had routed only the stack length (op 50) and batch 62 the
    // slot records behind the ids (ops 168-170), so a host
    // composing page+chrome under one selection could count
    // either document's free slots yet never learn which slot ids
    // await reuse, nor in which order mints pop them. The read is
    // pure (never a pop, push, or mint); out-of-range positions
    // answer 0. Lifecycle: `destroy_node` pushes the bumped,
    // dead slot id (retiring rather than freeing a slot whose
    // generation would wrap), `alloc_node` pops the head, and
    // `compact_nodes` never touches the stack — while `dom_reset`
    // (and tab discard) clears it outright, so a closed document
    // answers 0 at every position (op 50 distinguishes that from
    // a live stack whose bottom slot id happens to be 0) and
    // reloads re-parse with an empty stack in that document only.
    if op == 171 {
        if arg1 >= eng.free_slots.len { return 0; }
        return eng.free_slots[arg1] as u64;
    }
    // Batch 64 (#206): the image records' SRC RANGES by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53..63 precedent; record-keyed, never handle-keyed —
    // this multiplex does no handle->dense resolution). Op 172
    // answers `images[arg1].src_off` (the `text_buf` offset the
    // src slice starts at), op 173 `src_len` (for a parse-time
    // <img> record, the src attribute's val_len truncated at the
    // first space/comma). Until op 172 batch 55 had routed the
    // other seven ImageMeta stamp fields (ops 112-118) and text
    // op 6 the src bytes themselves, but the live off/len pair —
    // the pair the CSS background registration dedupes by and
    // layout matches a style's bg_img slice against — was
    // observable nowhere else: a host composing page+chrome under
    // one selection could read either document's image URLs yet
    // never learn where a record's slice stands in that
    // document's arena (op 48 answers only the arena length).
    // Both reads are pure (never a re-parse or re-stamp);
    // out-of-range indices answer 0 for both fields. Lifecycle:
    // `collect_html_resources` stamps <img> records at parse,
    // `css_compute_styles` registers background records by the
    // (src_off, src_len) pair — so two elements naming one URL
    // from distinct inline styles keep two records at distinct
    // offsets — decode stamps never touch the pair, a destroyed
    // owner keeps it, and `dom_reset` clears `eng.images` (and
    // text_buf) outright, so a closed document answers 0 twice
    // over and reloads re-stamp fresh ranges in that document
    // only.
    if op >= 172 && op <= 173 {
        if arg1 >= eng.images.len { return 0; }
        let image .= eng.images[arg1];
        if op == 172 { return image.src_off as u64; }
        return image.src_len as u64;
    }
    // The open-addressed atom hash table (`atom_buckets`, core/types.goose,
    // written by `intern_atom`/`atom_bucket_rehash`, core/html_dom.goose)
    // had no named-document value read: batch 49 routed only its length
    // (op 64) and batch 58 the `atom_spans` records the bucket words index
    // into (ops 157/158), so a host composing page+chrome under one
    // selection could count either document's buckets and read its spans
    // yet never learn which atom id each slot holds — the exact word
    // `intern_atom`/`lookup_atom` probe (FNV-1a home slot, linear probe,
    // ATOM_NONE empty marker, rehash at 70% load). Op 174 answers the RAW
    // stored word keyed by the bucket position in arg1 (position-keyed
    // like the batch-53..64 families, never handle-keyed): ATOM_NONE
    // (0xFFFFFFFF) for an empty slot, else the atom id the slot holds.
    // The read is pure (never an intern, probe, or rehash — the
    // `lookup_atom` walk is not reproduced); out-of-range positions
    // answer 0, so a closed document (length 0, op 64) answers 0 at
    // every position while a live empty slot answers ATOM_NONE — op 64
    // distinguishes the two. Lifecycle: `init_document` seeds a fresh
    // 128-slot table (all ATOM_NONE), interns the 52 well-known atoms in
    // seed order, then custom names in encounter order, each at its
    // FNV-1a home slot probing forward on collision; crossing 70% load
    // rehashes to double size in span order; `dom_reset` clears the
    // table outright (with `atom_spans`/`atom_bytes`), so reloads
    // re-seed fresh buckets in that document only. Ops 0-173 keep exact
    // semantics.
    if op == 174 {
        if arg1 >= eng.atom_buckets.len { return 0; }
        return eng.atom_buckets[arg1] as u64;
    }
    // Batch 66 (#206): the Semantic IR RECORDS by DOCUMENT, keyed
    // by the record index in arg1 (the batch-16 op-28 /
    // batch-53..65 precedent; record-keyed, never handle-keyed —
    // this multiplex does no handle->dense resolution). Ops
    // 175-184 answer `semantic[arg1]` role (the A11yRole
    // declaration-order word, core/types.goose 0=Engine ..
    // 36=Generic — the RAW word, never the landmark-collapsed
    // JSON vocabulary), level, the RAW flags bit word (bit 1 =
    // SEM_FLAG_FOCUSABLE live, never masked to 0/1), the raw
    // `parent` record index (NONE_U32 on the record-0 Engine
    // node, whose stamp leaves it at the default — the batch-52
    // raw-residue idiom), dom_slot, doc_id, name_off/name_len
    // (record 0: the DocMeta title span in `text_buf`; later
    // records: the accessible-name span in `sem_text`),
    // href_off/href_len (a link's href val slice in `text_buf`,
    // else the default 0/0 stamp). Until op 175 batch 16 had
    // routed only the record count (op 8, which BUILDS the IR
    // as a side effect), batch 49 the `sem_text` arena length
    // (op 61), and batch 52 the `doc_id` stamp (op 94), so a
    // host composing page+chrome under one selection could
    // count either document's records yet never learn a
    // record's raw fields without switching selection and
    // re-deriving them from the selection-bound semantic
    // JSON/table bridges. All ten reads are PURE (never an
    // `ensure_semantic` build — the op-61 precedent: a freshly
    // loaded document nobody has built yet answers 0 ten times
    // over at every index, and a read never rebuilds, restamps
    // or dirties either engine); out-of-range indices answer 0
    // for every field, op 178 included (a live record-0 parent
    // reads NONE_U32; op 8 distinguishes the two by length).
    // Lifecycle: `ensure_semantic` clears `semantic`/`sem_text`,
    // pushes record 0 (Engine, doc_id own, dom_slot = the
    // doc_root slot, title span, parent NONE_U32), then
    // `build_semantic_walk`/`project_semantic_element` push one
    // record per projected element in preorder (generic
    // unfocusable nameless elements contribute none and their
    // children re-parent), and `dom_reset` clears `semantic`
    // outright (with `sem_text`) — so a closed document answers
    // 0 ten times over and reloads re-project on the next
    // consumer build in that document only.
    if op >= 175 && op <= 184 {
        if arg1 >= eng.semantic.len { return 0; }
        let node .= eng.semantic[arg1];
        if op == 175 { return semantic_role_word(node.role); }
        if op == 176 { return node.level as u64; }
        if op == 177 { return node.flags as u64; }
        if op == 178 { return node.parent as u64; }
        if op == 179 { return node.dom_slot as u64; }
        if op == 180 { return node.doc_id as u64; }
        if op == 181 { return node.name_off as u64; }
        if op == 182 { return node.name_len as u64; }
        if op == 183 { return node.href_off as u64; }
        return node.href_len as u64;
    }
    // Batch 69 (#206): the lifecycle TAB RECORDS by DOCUMENT,
    // keyed by the record index in arg1 (the batch-16 op-28 /
    // batch-53 precedent; record-keyed, never id-keyed — these
    // ops do no id->record resolution). Ops 185-189 answer
    // `tabs[arg1]` id (the PLAIN per-engine dense id: tab ids are
    // 1-based and dense, so id == arg1 + 1 on a live record),
    // state (the RAW TabRecord state word, core/lifecycle.goose
    // 0 Active / 1 KeepAlive / 2 Frozen / 3 OnDisk / 4
    // Discarded — never the localized state name), reason (the
    // RAW reason code word 0 Front / 1 KeepAlive / 2 Switched /
    // 3 Idle / 4 OnDisk / 5 OpenedAsleep / 6 SleepAll — never
    // the localized reason text of text op 17), pad1 (the RAW
    // padding word; no writer ever stamps it, so it answers 0 on
    // every minted record — pinned, not repaired) and gpu_bytes
    // (the RAW accounted GPU surface bytes; a Frozen / OnDisk /
    // Discarded transition zeroes it). Until op 185 batch 47 had
    // routed only the tab count (op 44) and batch 16 the id-keyed
    // state/gpu reads (ops 12/13, whose past-the-end probe
    // answers the same 4/0 fallback as an unknown tab) and the
    // reason TEXT (text op 17), so a host composing page+chrome
    // under one selection could count tabs and probe them by id
    // yet never learn a record's stored id, raw reason code, or
    // pad word, nor distinguish record 0 from "no such tab"
    // without switching selection. All five reads are PURE
    // (never a register, transition, or restamp — a read never
    // mints, zeroes gpu bytes, or dirties either engine);
    // out-of-range indices answer 0 for every field, ops 185-189
    // included (op 44 distinguishes an at-length 0 from a live
    // record whose state/reason/pad words happen to be 0).
    // Lifecycle (probe-verified, core/lifecycle.goose
    // `tab_register`/`tab_transition` + core/dom.goose
    // `dom_reset`): `tab_register` pushes one record (dense
    // 1-based id, Active/Front, the registered gpu_bytes, pad1
    // at its declared 0); `tab_transition` stamps state + reason
    // (Active->Front, KeepAlive->KeepAlive, Frozen->Switched,
    // OnDisk/Discarded->OnDisk) and zeroes gpu_bytes on
    // Frozen/OnDisk/Discarded (Frozen also releases that
    // engine's semantic caches; OnDisk/Discarded also clear the
    // document arenas — their records still stand here);
    // `dom_reset` never touches `tabs` (host lifecycle state
    // outlives documents — the batch-47 idiom), so a closed
    // document answers its tab records exactly and reloads
    // continue minting dense ids in that document only. Ops
    // 0-184 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op >= 185 && op <= 189 {
        if arg1 >= eng.tabs.len { return 0; }
        let record .= eng.tabs[arg1];
        if op == 185 { return record.id as u64; }
        if op == 186 { return record.state as u64; }
        if op == 187 { return record.reason as u64; }
        if op == 188 { return record.pad1 as u64; }
        return record.gpu_bytes;
    }
    // Batch 86 (#206): the RAW viewport-width stamp by DOCUMENT,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the op-92
    // precedent). Op 190 answers `(eng.viewport_w * 1000.0) as
    // u64`: the milli-px word every width-carrying route stamps —
    // the legacy `hokka_load_html` body floors it at 900.0 when
    // the width is <= 64.0 (and `hokka_load_html__doc_h` likewise),
    // while routed layout (op 20) and recompute (op 29) stamp
    // arg1/1000 verbatim (or their 1024.0/900.0 floors on
    // arg1 == 0). Until op 190 batch 29 had routed only the
    // batch-29 struct pair `hokka_viewport_op` (width + height
    // through `viewport_height_px`, whose 700.0 fallback hides a
    // raw non-positive height stamp — the batch-52 lesson) and
    // the selection-bound scene JSON carried only the i32-truncated
    // width of the selected document, so a host composing
    // page+chrome under one selection could read back the pair it
    // stamped yet never learn either document's raw width word —
    // to drive its own relayout without re-deriving it from the
    // pair or switching selection and reading truncated JSON.
    // The op-92 height twin is NOT merged into the pair read:
    // op 92 answers the RAW `viewport_h` milli word (batch 52),
    // here op 190 answers the RAW `viewport_w` milli word, and
    // the pair keeps its fallback semantics (pinned). The read
    // is PURE (never a relayout, restamp, or dirty stamp);
    // arg1/arg2/arg_bytes are ignored. Residue: `dom_reset`
    // never touches `viewport_w` (host contract config outlives
    // documents — the batch-34 `budget_bytes` idiom; the height
    // twin op 92 behaves identically), so a closed document
    // keeps answering its last stamped width and only an
    // explicit width-carrying route restamps it in that
    // document. Ops 0-189 keep exact semantics. No `__hk_*`
    // prim exposes `hokka_doc_state_op` (#19).
    if op == 190 { return (eng.viewport_w * 1000.0) as u64; }
    // Batch 87 (#206): the per-document LEDGER COMPONENTS, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Ops 191-194 answer the four components of
    // `engine_core_bytes` (core/lifecycle.goose) in the document
    // `doc_id` names: op 191 dom_bytes (nodes*56 + slots*12 +
    // attrs*16), op 192 text_css_bytes (text_buf + css_buf +
    // grid_text + sem_text lengths), op 193 ir_bytes (scene*76 +
    // semantic*32 + styles*88, the STANDING semantic length —
    // never an `ensure_semantic` build, the op-61 precedent; the
    // op-8 read builds, this one does not), and op 194
    // image_bytes (`adopted_image_bytes`: RGBA8 per adopted pixel,
    // img_id/nat_w/nat_h nonzero only). Until op 191 batch 16
    // had routed only the per-document ledger TOTAL (op 19) and
    // the stage-3 export `hokka_ledger_doc_bytes` the core total
    // (0 on a closed document), while the four components were
    // serialised only by the selection-bound ledger JSON
    // (`ledger_to_json`, text op 10 — which restamps the SELECTED
    // document's `out_buf`) or re-derivable from the routed
    // lengths (ops 0/46/47/48/49/57/61, op 1 — but op 8 BUILDS
    // the IR it counts, and the image figure nowhere else at
    // all). A host composing page+chrome under one selection
    // could learn either total yet never learn either document's
    // breakdown — which component grew across a reset or an
    // adoption — without switching selection and parsing (and
    // restamping) the JSON. The four reads are PURE (never a
    // format, build, restamp, or dirty stamp); their sum is
    // `engine_core_bytes`. Residue: the reads answer the RAW
    // component arithmetic of whatever stands, so a closed
    // document (dom_reset: lengths 0, the default Style[0]
    // seeded) answers 0/0/88/0 while `hokka_ledger_doc_bytes`
    // answers its stage-3 0 on the closed document (pinned, not
    // repaired — the batch-34 closed-document idiom); only an
    // explicit reload restamps fresh components in that
    // document. Ops 0-190 keep exact semantics. No `__hk_*`
    // prim exposes `hokka_doc_state_op` (#19).
    if op == 191 {
        return (eng.nodes.len as u64) * 56
             + (eng.slots.len as u64) * 12
             + (eng.attrs.len as u64) * 16;
    }
    if op == 192 {
        return (eng.text_buf.len as u64) + (eng.css_buf.len as u64)
             + (eng.grid_text.len as u64) + (eng.sem_text.len as u64);
    }
    if op == 193 {
        return (eng.scene.len as u64) * 76
             + (eng.semantic.len as u64) * 32
             + (eng.styles.len as u64) * 88;
    }
    if op == 194 { return adopted_image_bytes(eng); }
    // Batch 88 (#206): the Attr-family DIRECTED fields, keyed by
    // the record index in arg1 (the batch-16 op-28 /
    // batch-53..87 precedent; record-keyed, never handle-keyed —
    // this multiplex does no handle->dense resolution). Ops
    // 195/196 answer `ext_css[arg1]` ns/name_atom, 197/198
    // `font_faces[arg1]`, 199/200 `scripts[arg1]`, 201/202
    // `css_layers[arg1]`, 203/204 `css_var_names[arg1]` and
    // 205/206 `css_var_vals[arg1]` — ns as the batch-59 word
    // (None 0 / XLink 1 / Xml 2 / Xmlns 3, never the enum's local
    // spelling), name_atom as the RAW stored word. Batch 58
    // routed only the four offset fields of these six families
    // (ops 133-156) and batch 59 the plain pool's directed pair
    // (ops 163/164), so until this batch a host composing
    // page+chrome under one selection could read either
    // document's directed offsets and its plain pool's directed
    // words yet never audit a directed record's namespace or
    // atom without switching selection. Every reachable writer
    // of the six families stamps the declared defaults
    // (probe-verified: scripts in collect_html_resources /
    // parse_html_into_eng, ext_css in record_element_meta,
    // font_faces in parse_font_face_src, css_layers in
    // intern_css_layer, css-var rows in
    // collect_node_css_vars — core/html.goose, core/css.goose),
    // so a live directed record answers 0 / NONE_U32; the plain
    // pool stands in contrast (the parser interns and adjusts
    // foreign namespaces through tb_set_attr, while the
    // set_attr write path never interns — pinned in the judge).
    // All twelve reads are PURE (never an intern, re-parse, or
    // dirty stamp); out-of-range indices answer 0 for every
    // field, the atom ops included (a live directed record reads
    // NONE_U32; ops 3/4/6/53/54/55 distinguish the two).
    // Lifecycle: `dom_reset` clears ext_css/font_faces/scripts/
    // css_layers (and the plain pool) outright, so a closed
    // document answers 0 across those, while the css-var rows
    // keep their batch-48 residue — a closed document's
    // css-var directed reads still answer 0/NONE_U32 into the
    // cleared arena until the next cascade. Ops 0-194 keep
    // exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op >= 195 && op <= 196 {
        if arg1 >= eng.ext_css.len { return 0; }
        let record .= eng.ext_css[arg1];
        if op == 195 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    if op >= 197 && op <= 198 {
        if arg1 >= eng.font_faces.len { return 0; }
        let record .= eng.font_faces[arg1];
        if op == 197 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    if op >= 199 && op <= 200 {
        if arg1 >= eng.scripts.len { return 0; }
        let record .= eng.scripts[arg1];
        if op == 199 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    if op >= 201 && op <= 202 {
        if arg1 >= eng.css_layers.len { return 0; }
        let record .= eng.css_layers[arg1];
        if op == 201 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    if op >= 203 && op <= 204 {
        if arg1 >= eng.css_var_names.len { return 0; }
        let record .= eng.css_var_names[arg1];
        if op == 203 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    if op >= 205 && op <= 206 {
        if arg1 >= eng.css_var_vals.len { return 0; }
        let record .= eng.css_var_vals[arg1];
        if op == 205 { return attr_ns_word(record.ns); }
        return record.name_atom as u64;
    }
    // Batch 89 (#206): the PURE standing Semantic IR count, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 207 answers `semantic.len` standing, WITHOUT
    // building. Batch 16's op 8 is the only other count read and
    // it CALLS `ensure_semantic` first (restyling when
    // `style_dirty`, re-projecting when `semantic_dirty`), the
    // legacy selection-bound `hokka_semantic_count` likewise, so
    // until this op a host composing page+chrome under one
    // selection could not ask whether the other document already
    // holds a built Semantic IR, or how large it stands, without
    // building it — restyling, re-projecting and clearing the very
    // state it wanted to audit. Batch 66's record fields
    // (ops 175-184), batch 80's name arena (text op 51) and batch
    // 87's fused IR component (op 193, charging
    // `semantic.len * 32`) all read the standing length but none
    // answers it alone (op 193 fuses it with scene/styles; the
    // record/arena reads answer 0/"" on a never-built document
    // exactly like a built-but-empty one). The read is PURE
    // (never an `ensure_semantic` build, restyle, or dirty stamp —
    // the op-61/op-193 precedent): a freshly loaded document
    // nobody has built yet answers 0 with `semantic_dirty` set
    // (op 37 distinguishes it from a built-empty document, which
    // no writer produces — `ensure_semantic` always pushes the
    // record-0 Engine node when a document root stands), a built
    // document answers exactly the count op 8 built, and a DOM
    // mutation (`set_attr` and kin) re-dirties
    // (`semantic_dirty`/`style_dirty`) WITHOUT clearing the
    // standing records, so between a mutation and the next
    // consumer build op 207 answers the stale standing count
    // (probe-verified). Lifecycle: `ensure_semantic` clears and
    // rebuilds the table on a consumer ask, `dom_reset` clears
    // `semantic` outright, so a closed document answers 0 and
    // only its next consumer build restamps records in that
    // document. Ops 0-206 keep exact semantics (op 8 keeps
    // BUILDING — pinned). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 207 { return eng.semantic.len as u64; }
    // Batch 90 (#206): the per-document ledger CORE TOTAL and
    // adopted-image COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 208 answers the
    // stage-3-gated core total: `engine_core_bytes(eng)` when a
    // document root stands (`nodes.len != 0`), else 0 — the exact
    // gate of `ledger_doc_bytes`/`hokka_ledger_doc_bytes`
    // (core/lifecycle.goose), the batch-87 closed-document idiom
    // mirrored, never repaired: a closed document answers 0 here
    // while ops 191-194 still answer the raw reset residue
    // (0/0/88/0 for the one seeded default style record) and op 19
    // still charges that residue (pinned). Batch 87 routed the
    // four components (ops 191-194) and batch 16 the FUSED total
    // (op 19: this engine's core + the chrome document's core +
    // tab GPU bytes — under page selection it fuses both
    // documents, under chrome selection it answers chrome alone),
    // so until this op the multiplex had no figure answering "what
    // does THIS document's core hold, counted exactly as the
    // stage-3 export counts it, closed gate included" — a host had
    // to sum four reads and re-derive (and re-guess) the gate, or
    // leave the multiplex for the legacy export. Op 209 answers
    // the adopted-image COUNT (`adopted_image_count`: records with
    // img_id/nat_w/nat_h nonzero — the exact `adopted_image_bytes`
    // gate op 194 reports bytes by), the count twin batch 87 left
    // unanswered: op 194's bytes alone cannot distinguish "no
    // image adopted yet" from "adopted at zero bytes", and the
    // per-record words (ops 112-118) name records without counting
    // the adopted ones. Both reads are PURE (never a format, build,
    // restamp, or dirty stamp — op 208 sums the standing lengths
    // exactly as ops 191-194 do, op 193 among them charging the
    // standing `semantic.len`, never an `ensure_semantic` build —
    // the op-8/op-207 contrast, probe-verified): on a live
    // document op 208 equals ops 191+192+193+194 and the stage-3
    // export, and op 19 decomposes as op208(page)+op208(chrome)
    // under page selection (tab GPU bytes stand at 0 here) and
    // op208(chrome) alone under chrome selection (pinned).
    // Lifecycle (probe-verified): a fresh load accounts its parse
    // standing (page 1576 / chrome 1273 on the batch-90 fixtures);
    // a consumer build (`ensure_semantic`, op 8) restamps the
    // standing lengths op 208 sums over (1674/1370); a host decode
    // stamp (`hokka_image_set_meta`) moves op 209 and op 208 by
    // exactly the op-194 delta in the stamped document only, an
    // out-of-range stamp moves nothing, and a zero-dimension
    // restamp un-adopts (count and bytes both fall, the gate
    // pinned from the count side); `dom_reset` closes the document
    // (op 208 answers the gated 0, op 209 answers 0) and only an
    // explicit reload restamps fresh figures in that document.
    // Ops 0-207 keep exact semantics (op 19 keeps FUSING — pinned,
    // with the legacy total export). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 208 {
        if eng.nodes.len == 0 { return 0; }
        return engine_core_bytes(eng);
    }
    if op == 209 { return adopted_image_count(eng); }
    // Batch 91 (#206): the per-document tab GPU-byte TOTAL and the
    // failed-image COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 210 answers the
    // standing `tabs[i].gpu_bytes` sum of the document `doc_id`
    // names — the exact term `ledger_total_bytes` folds into fused
    // op 19 for the SELECTED engine (core/lifecycle.goose), till
    // now readable only fused under its own selection, per tab by
    // id-keyed op 13 / record-keyed op 189, or through the
    // selection-bound ledger JSON (text op 10, restamping the
    // selected document's `out_buf`). Op 211 answers the count of
    // image records with `failed != 0` — the exact word batch 55's
    // op 117 reports per record — under NO other gate term: a
    // failed record stamped with adopted-looking dimensions still
    // counts here AND under batch-90 op 209, whose
    // `adopted_image_bytes` gate has no `failed` term (pinned
    // overlap, never repaired — the batch-87/90 idiom). Both
    // reads are PURE (never a register, transition, restamp,
    // format, or dirty stamp — op 210 sums the standing words
    // exactly as op 19 does, op 211 counts the standing bytes
    // exactly as op 117 does; probe-verified): on a live document
    // op 19 decomposes for EITHER selection as op208(page) +
    // op208(chrome) + op210(page) under page selection and
    // op208(chrome) + op210(chrome) under chrome selection
    // (pinned). Lifecycle (probe-verified): a fresh load stands
    // at 0/0 (no tab registered, no record failed); a routed
    // `tab_register` (op 10) / `tab_set_gpu_bytes` (op 15) moves
    // op 210 in the stamped document only (page 1000/2000
    // registered, a restamp to 1500: 3500); a routed
    // `tab_transition` (op 11) to Frozen/OnDisk/Discarded ZEROES
    // the transitioned tab's gpu_bytes (page tab 1 frozen:
    // 3500 -> 2000, fused op 19 falls by exactly 1500), since
    // pixels are disposable [M:I9]; a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 211 in the stamped document only (page failed-zero
    // stamps 0 -> 1, an adopted stamp leaves it, a
    // failed+adopted-shaped restamp leaves it at 1 while op 209
    // climbs to 2; out-of-range stamps move nothing). Residue:
    // `dom_reset` never touches `tabs` (host lifecycle state
    // outlives documents — the batch-47 idiom), so a closed
    // document KEEPS its last op-210 total (op 44 distinguishes
    // its standing tabs from no tabs) while op 211 falls to 0
    // with the cleared image records; only an explicit reload
    // restamps fresh image records in that document. Ops 0-209
    // keep exact semantics (op 19 keeps FUSING — pinned per
    // selection, with the legacy total export). No `__hk_*`
    // prim exposes `hokka_doc_state_op` (#19).
    if op == 210 { return tab_gpu_bytes_total(eng); }
    if op == 211 { return failed_image_count(eng); }
    // Batch 92 (#206): the per-document DECODED-image BYTES and
    // decoded-image COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 212 answers the
    // sum of `dec_w*dec_h*4` (RGBA8 per decoded pixel) over the
    // records passing the exact `adopted_image_bytes` gate op
    // 194 charges by (img_id/nat_w/nat_h nonzero — NO `failed`
    // term, NO `dec_w`/`dec_h` term, pinned): the decoded-dims
    // twin of op 194's natural-dims bytes. Op 213 answers the
    // count of records passing that same gate whose decoded
    // dims are BOTH nonzero — the count twin batch 87/90 left
    // unanswered: ops 212/194 bytes alone cannot distinguish
    // "adopted, decoded at natural size" from "adopted, decoded
    // smaller" (op 194 answers identically for both), nor
    // "decoded pixels stand" from "adopted at zero decoded
    // bytes" (a record restamped to dec_w 0 contributes a zero
    // term to op 212 indistinguishable from no record). Both
    // reads are PURE (never a decode, restamp, format, or dirty
    // stamp — op 212 sums the standing `dec_w`/`dec_h` words
    // exactly as ops 115/116 report them, op 213 counts under
    // the op-209 gate plus the both-dec-dims terms;
    // probe-verified): on a live document a record decoded at
    // natural size answers identically under ops 212/194, a
    // record decoded smaller separates them (page idx 0 nat
    // 20x10 dec 5x8: op 212 160 while op 194 stays 800), and a
    // failed record stamped with adopted-looking natural dims
    // counts under ops 209/212/213 AND op 211 (the gate has no
    // `failed` term — the batch-91 pinned overlap, extended
    // here to the decoded figures, never repaired). Lifecycle
    // (probe-verified): a fresh load stands at 0/0 (records
    // unadopted, dec words 0); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // ops 212/213 in the stamped document only (page adopted
    // 10x40: 1600/1, restamp 20x10: 800/1, restamp dec 5x8:
    // 160/1 with op 194 pinned 800; failed+adopted-shaped dec
    // 3x7: 244/2 while op 211 1; restamp dec 0x9: 160/1 while
    // op 209 pinned 2 and op 194 pinned 900 — dec_h 9 alone
    // does not count under op 213; chrome nat 4x4 dec 2x6:
    // 48/1 with op 194 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0/0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-211 keep
    // exact semantics (op 194 keeps charging natural dims —
    // pinned, with the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 212 { return decoded_image_bytes(eng); }
    if op == 213 { return decoded_image_count(eng); }
    // Batch 93 (#206): the per-document FAILED-image BYTES at
    // natural + decoded dims, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 214
    // answers the sum of `nat_w*nat_h*4` (RGBA8 per pixel) over
    // the records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0` — NO `img_id` term, NO
    // `nat_w`/`nat_h` term, NO `dec_w`/`dec_h` term, pinned):
    // the byte twins batch 91 left unanswered for the failed
    // family. Op 215 answers the sum of `dec_w*dec_h*4` over the
    // SAME failed records — the decoded-dims twin of op 214,
    // exactly as op 212 twins op 194. Until op 214 a host
    // auditing a failed decode's cost could count the failed
    // records (op 211) and walk their per-record words (ops
    // 113-118) yet never learn how many pixels THIS document's
    // failed records were stamped at, because op 194's bytes
    // fuse failed and succeeded records under the adopted gate
    // (img_id/nat_w/nat_h nonzero — NO `failed` term, the
    // batch-91 pinned overlap) and op 212 likewise. Both reads
    // are PURE (never a decode, restamp, format, or dirty
    // stamp — op 214 sums the standing `nat_w`/`nat_h` words
    // exactly as ops 113/114 report them, op 215 sums the
    // standing `dec_w`/`dec_h` words exactly as ops 115/116
    // report them; probe-verified): on a live document a failed
    // record stamped with adopted-looking natural dims counts
    // under ops 209/212/213 AND ops 211/214/215 (the adopted
    // gate has no `failed` term — the batch-91 pinned overlap,
    // extended here to the failed byte figures, never
    // repaired), while a failed record at `img_id` 0 charges
    // ops 214/215 and falls OUT of ops 194/209/212/213 (the
    // failed gate has no `img_id` term — pinned separation, the
    // gates differ by construction). Lifecycle
    // (probe-verified): a fresh load stands at 0/0 (records
    // unfailed); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves ops 214/215 in the stamped document
    // only (page adopted not-failed nat 20x10 dec 5x8: 0/0 with
    // op 194/212 pinned 800/160 — the failed-gate control;
    // failed nat 5x5 dec 3x7: 100/84 with op 194/212 at
    // 900/244 — the nat!=dec discriminator and the pinned
    // overlap; restamp dec 0x9: 100/0 with op 209 pinned 2 —
    // dec_w 0 zeroes the op-215 term only; restamp failed
    // img 0 nat 9x1 dec 0x9: 36/0 while op 194 falls to 800 and
    // op 211 stays 1 — the img_id separation; restamp idx 0 to
    // failed: 836/160 while op 194/212 stay pinned 800/160;
    // chrome failed nat 4x4 dec 2x6: 64/48 with op 194/212 at
    // 64/48; out-of-range stamps move nothing); `dom_reset`
    // clears `images` outright, so a closed document answers
    // gated 0/0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-213 keep exact semantics
    // (ops 194/212 keep charging adopted-gate records — pinned,
    // with the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 214 { return failed_image_natural_bytes(eng); }
    if op == 215 { return failed_image_decoded_bytes(eng); }
    // Batch 94 (#206): the per-document FAILED DECODED-image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 216 answers the count of records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0` — NO `img_id` term, NO `nat_w`/`nat_h` term,
    // pinned) whose decoded dims are BOTH nonzero — the count twin
    // of batch-93 op 215, exactly as op 213 twins op 209 on the
    // adopted gate. Until op 216 a host auditing a failed decode
    // could count the failed records (op 211) and sum their
    // decoded bytes (op 215) yet never distinguish "failed,
    // decoded pixels stand" from "failed at zero decoded bytes",
    // because op 215's byte sum gives a zero-width failed record a
    // zero term indistinguishable from no record, and op 213
    // counts only adopted-gate records (img_id/nat_w/nat_h nonzero
    // — a failed record at img_id 0 falls out of op 213 while
    // still standing decoded). The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 216 counts the standing
    // `failed`/`dec_w`/`dec_h` words exactly as ops 117/115/116
    // report them; probe-verified): on a live document a failed
    // record stamped with adopted-looking natural dims counts
    // under ops 209/212/213 AND ops 211/214/215/216 (the adopted
    // gate has no `failed` term — the batch-91 pinned overlap,
    // extended here to the failed decoded count, never repaired),
    // while a failed record at `img_id` 0 counts under op 216 and
    // falls OUT of ops 194/209/212/213 (the failed gate has no
    // `img_id` term — pinned separation, the gates differ by
    // construction). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 216 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 213 pinned 1 — the failed-gate
    // control; failed nat 5x5 dec 3x7: 1 with op 211/214/215 at
    // 1/100/84 and op 194/212 at 900/244 — the pinned overlap;
    // restamp dec 0x9: 0 with op 211 pinned 1 and op 214 pinned
    // 100 — dec_w 0 zeroes the count term only; restamp dec 4x0:
    // 0 with op 211 pinned 1 — dec_h 0 likewise; restamp failed
    // img 0 nat 9x1 dec 2x3: 1 while op 194 falls to 800 and
    // op 211 stays 1 — the img_id separation; restamp idx 0 to
    // failed: 2 while op 194/212/213 stay pinned 800/160/1;
    // chrome failed nat 4x4 dec 2x6: 1 with op 194/212 at 64/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in that
    // document. Ops 0-215 keep exact semantics (ops 211/213/215
    // keep their gates — pinned, with the legacy ledger). No
    // `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 216 { return failed_decoded_image_count(eng); }
    // Batch 95 (#206): the per-document FAILED NATURAL-image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 217 answers the count of records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0` — NO `img_id` term, NO `dec_w`/`dec_h` term,
    // pinned) whose natural dims are BOTH nonzero — the count twin
    // of batch-93 op 214, exactly as op 216 twins op 215 on the
    // decoded dims. Until op 217 a host auditing a failed decode
    // could count the failed records (op 211) and sum their
    // natural bytes (op 214) yet never distinguish "failed,
    // natural dims stamped" from "failed at zero natural bytes",
    // because op 214's byte sum gives a zero-width failed record a
    // zero term indistinguishable from no record, and op 209
    // counts only adopted-gate records (img_id/nat_w/nat_h nonzero
    // — a failed record at img_id 0 falls out of op 209 while still
    // standing at natural dims). The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 217 counts the standing
    // `failed`/`nat_w`/`nat_h` words exactly as ops 117/113/114
    // report them; probe-verified): on a live document a failed
    // record stamped with adopted-looking natural dims counts
    // under ops 209/212/213 AND ops 211/214/215/216/217 (the adopted
    // gate has no `failed` term — the batch-91 pinned overlap,
    // extended here to the failed natural count, never repaired),
    // while a failed record at `img_id` 0 counts under op 217 and
    // falls OUT of ops 194/209/212/213 (the failed gate has no
    // `img_id` term — pinned separation, the gates differ by
    // construction). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 217 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 209 pinned 1 — the failed-gate
    // control; failed nat 5x5 dec 3x7: 1 with op 211/214/215/216 at
    // 1/100/84/1 and op 194/212 at 900/244 — the pinned overlap;
    // restamp nat 0x5: 0 with op 211 pinned 1, op 214 falling to 0,
    // op 215 pinned 84 and op 216 pinned 1 — nat_w 0 zeroes the
    // count term only, and the record falls out of the adopted
    // figures with it (op 194/209/212/213 800/1/160/1,
    // probe-verified); restamp nat 5x0: 0 with op 211 pinned 1 —
    // nat_h 0 likewise; restamp failed img 0 nat 9x1 dec 2x3: 1
    // while op 194 falls to 800 and op 211 stays 1 — the img_id
    // separation; restamp idx 0 to failed: 2 while
    // op 194/212/213 stay pinned 800/160/1; chrome failed nat 4x4
    // dec 2x6: 1 with op 194/212 at 64/48; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload restamps
    // fresh records in that document. Ops 0-216 keep exact
    // semantics (ops 209/214/216 keep their gates — pinned, with
    // the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 217 { return failed_natural_image_count(eng); }
    // Batch 96 (#206): the per-document FAILED∩ADOPTED image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 218 answers the count of records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0`) INTERSECTED with the exact
    // `adopted_image_count` gate op 209 counts by (`img_id != 0`
    // AND `nat_w != 0` AND `nat_h != 0` — NO dec term, pinned) —
    // the count twin batch 91 left unanswered for the pinned
    // overlap. Until op 218 a host auditing the overlap could
    // count the failed records (op 211) and the adopted records
    // (op 209) yet never how many stand under BOTH gates at once,
    // because op 217 counts a failed record at img_id 0
    // indistinguishably from a failed+adopted one (the failed gate
    // has no `img_id` term) and op 209 counts an adopted
    // not-failed record indistinguishably (the adopted gate has no
    // `failed` term) — the intersection is invisible to every
    // prior count. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 218 counts the standing
    // `failed`/`img_id`/`nat_w`/`nat_h` words exactly as ops
    // 117/112/113/114 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims counts under ops 194/209/211/212/213/214/215/
    // 216/217 AND op 218 (the pinned overlap, here counted for the
    // first time — never repaired), while a failed record at
    // `img_id` 0 counts under op 217 and falls OUT of op 218 with
    // ops 194/209/212/213 (the adopted gate's `img_id` term —
    // pinned separation). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed/unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 218 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 209 pinned 1 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 1 with op 211/209 at
    // 1/2 and op 194/212 at 900/244 — the pinned overlap counted;
    // restamp failed img 0 nat 9x1 dec 2x3: 0 with op 217 pinned 1,
    // op 211 pinned 1 and op 194 falling to 800 — the img_id
    // separation; restamp failed img 4 nat 0x5: 0 with op 211
    // pinned 1, op 215/216 pinned 84/1 — nat_w 0 zeroes the count
    // term, probe-verified; restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 1 with op 216 falling
    // to 0 and op 215 to 0 — the dec separation, NO dec term
    // pinned; restamp idx 0 to failed: 2 while op 194/209/212/213
    // stay pinned 900/2/160/1; chrome failed nat 4x4 dec 2x6: 1
    // with op 194/212 at 64/48; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload restamps
    // fresh records in that document. Ops 0-217 keep exact
    // semantics (ops 209/211/217 keep their gates — pinned, with
    // the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 218 { return failed_adopted_image_count(eng); }
    // Batch 97 (#206): the per-document FAILED∩ADOPTED DECODED image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 219 answers the count of records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0`) INTERSECTED with the exact
    // `adopted_image_count` gate op 209 counts by (`img_id != 0`
    // AND `nat_w != 0` AND `nat_h != 0`) AND the exact decoded-dims
    // terms op 216/op 213 count by (`dec_w != 0` AND `dec_h != 0`)
    // — the decoded-dims count twin batch 96 left unanswered for
    // the pinned overlap. Until op 219 a host auditing the overlap
    // could count the failed∩adopted records (op 218) and the
    // failed decoded records (op 216) yet never how many stand
    // under BOTH with decoded pixels, because op 218 counts a
    // failed∩adopted record at dec_w 0 indistinguishably from one
    // with decoded pixels standing (no dec term) and op 216 counts
    // a failed record at img_id 0 (or nat_w 0) indistinguishably
    // from a failed+adopted one (the failed gate has neither an
    // `img_id` term nor a nat term) — the decoded intersection is
    // invisible to every prior count. The read is PURE (never a
    // decode, restamp, format, or dirty stamp — op 219 counts the
    // standing `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h`
    // words exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified): on a live document a failed record stamped
    // with adopted-looking natural dims and nonzero decoded dims
    // counts under ops 194/209/211/212/213/214/215/216/217/218 AND
    // op 219 (the pinned overlap, here counted at decoded dims for
    // the first time — never repaired), while a failed∩adopted
    // record at `dec_w` 0 counts under op 218 and falls OUT of
    // op 219 with ops 213/216 (the dec terms — pinned separation).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unfailed/unadopted/undecoded); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 219 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 213/218 pinned 1/0 — the
    // failed-term control; failed nat 5x5 dec 3x7 img 9: 1 with
    // op 218/216 at 1/1 and op 194/212 at 900/244 — the pinned
    // overlap counted at decoded dims; restamp failed img 0
    // nat 9x1 dec 2x3: 0 with op 216 pinned 1, op 217 pinned 1,
    // op 211 pinned 1 and op 194 falling to 800 — the img_id
    // separation; restamp failed img 4 nat 0x5: 0 with op 211
    // pinned 1, op 215/216 pinned 84/1 — nat_w 0 zeroes the count
    // term, probe-verified; restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 0 with op 218 pinned 1
    // and op 216 falling to 0 — the dec separation, dec terms
    // pinned; restamp idx 0 to failed: 1 while op 218 climbs to 2
    // and op 194/209/212/213 stay pinned 900/2/160/1; chrome failed
    // nat 4x4 dec 2x6: 1 with op 194/212 at 64/48; out-of-range
    // stamps move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops 0-218
    // keep exact semantics (ops 209/211/213/216/218 keep their
    // gates — pinned, with the legacy ledger). No `__hk_*` prim
    // exposes `hokka_doc_state_op` (#19).
    if op == 219 { return failed_adopted_decoded_image_count(eng); }
    // Batch 98 (#206): the per-document FAILED∩ADOPTED NATURAL-image
    // BYTES, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 220 answers the sum of
    // `nat_w*nat_h*4` (RGBA8 per natural pixel) over the records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0`) INTERSECTED with the exact
    // `adopted_image_count` gate op 209 counts by (`img_id != 0`
    // AND `nat_w != 0` AND `nat_h != 0` — NO dec term, pinned) —
    // the byte twin batch 96 left unanswered for the pinned
    // overlap. Until op 220 a host auditing the overlap could
    // count its records (op 218), count its decoded subset
    // (op 219), weigh the failed family (op 214) and the adopted
    // family (op 194) yet never how many natural bytes stand
    // under BOTH gates at once, because op 214 charges a failed
    // record at img_id 0 indistinguishably from a failed+adopted
    // one (the failed gate has no `img_id` term) and op 194
    // charges an adopted not-failed record indistinguishably
    // from a failed+adopted one (the adopted gate has no
    // `failed` term) — the overlap's bytes are invisible to every
    // prior figure. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 220 sums the standing
    // `failed`/`img_id`/`nat_w`/`nat_h` words exactly as ops
    // 117/112/113/114 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims charges its natural bytes under ops
    // 194/209/211/214/217/218 AND op 220 (the pinned overlap, here
    // weighed at natural dims for the first time — never
    // repaired), while a failed record at `img_id` 0 charges
    // op 214 and falls OUT of op 220 with ops 194/209/212/213/
    // 218/219 (the adopted gate's `img_id` term — pinned
    // separation). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed/unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 220 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 194 pinned 800 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 100 with op 214 at
    // 100 and op 194 at 900 — the pinned overlap weighed; restamp
    // failed img 0 nat 9x1 dec 2x3: 0 with op 214 pinned 36,
    // op 217 pinned 1, op 211 pinned 1 and op 194 falling to 800 —
    // the img_id separation; restamp failed img 4 nat 0x5: 0 with
    // op 211 pinned 1, op 215/216 pinned 84/1 — nat_w 0 zeroes the
    // byte term, probe-verified; restamp nat 5x0: 0 — nat_h 0
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 100 with
    // op 219 pinned 0 and op 218 climbed to 1 — the dec
    // separation, NO dec term pinned; restamp idx 0 to failed:
    // 900 while op 194/209/212/213 stay pinned 900/2/160/1; chrome
    // failed nat 4x4 dec 2x6: 64 with op 194/212 at 64/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in that
    // document. Ops 0-219 keep exact semantics (ops 194/209/211/
    // 214/218/219 keep their gates — pinned, with the legacy
    // ledger). No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 220 { return failed_adopted_natural_image_bytes(eng); }
    // Batch 99 (#206): the per-document FAILED∩ADOPTED DECODED-image
    // BYTES, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 221 answers the sum of
    // `dec_w*dec_h*4` (RGBA8 per decoded pixel) over the records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0`) INTERSECTED with the exact
    // `adopted_image_count` gate op 209 counts by (`img_id != 0`
    // AND `nat_w != 0` AND `nat_h != 0` — NO separate dec-nonzero
    // term: a zero decoded dim charges a zero term, exactly as ops
    // 212/215 charge it) — the decoded-dims byte twin batch 97
    // (op 219 count) and batch 98 (op 220 natural bytes) left
    // unanswered for the pinned overlap. Until op 221 a host
    // auditing the overlap could count its records (op 218),
    // count its decoded subset (op 219), weigh it at natural dims
    // (op 220), weigh the failed family at decoded dims (op 215)
    // and the adopted family at decoded dims (op 212) yet never
    // how many DECODED bytes stand under BOTH gates at once,
    // because op 215 charges a failed record at img_id 0
    // indistinguishably from a failed+adopted one (the failed gate
    // has no `img_id` term) and op 212 charges an adopted
    // not-failed record indistinguishably from a failed+adopted
    // one (the adopted gate has no `failed` term) — the overlap's
    // decoded bytes are invisible to every prior figure (op 220
    // weighs the same records at NATURAL dims, so the twins
    // separate only when nat != dec — every probe stamp keeps
    // them apart on purpose). The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 221 sums the standing
    // `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words
    // exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified): on a live document a failed record stamped
    // with adopted-looking natural dims charges its decoded bytes
    // under ops 212/213/215/216/219 AND op 221 (the pinned overlap,
    // here weighed at decoded dims for the first time — never
    // repaired), while a failed record at `img_id` 0 charges
    // op 215 and falls OUT of op 221 with ops 194/209/212/213/
    // 218/219/220 (the adopted gate's `img_id` term — pinned
    // separation). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed/unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 221 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 212 pinned 160 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 84 with op 215 at 84
    // and op 220 at 100 — the pinned overlap weighed at decoded
    // dims; restamp failed img 0 nat 9x1 dec 2x3: 0 with op 215
    // pinned 24, op 216 pinned 1, op 211 pinned 1 and op 212
    // falling to 160 — the img_id separation; restamp failed
    // img 4 nat 0x5: 0 with op 211 pinned 1, op 215/216 pinned
    // 84/1 — nat_w 0 drops the record with both parent sums,
    // probe-verified; restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 0 with op 220 pinned
    // 100 and op 218 climbed to 1 — the byte-twin separation: a
    // zero decoded dim charges a zero term here while the natural
    // twin stands; restamp idx 0 to failed: 160 while op 220/194/
    // 209/212/213 stay pinned 900/900/2/160/1; chrome failed
    // nat 4x4 dec 2x6: 48 with op 220/194/212 at 64/64/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in that
    // document. Ops 0-220 keep exact semantics (ops 194/209/211/
    // 212/213/214/215/216/218/219/220 keep their gates — pinned,
    // with the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 221 { return failed_adopted_decoded_image_bytes(eng); }
    // Batch 100 (#206): the per-document FAILED-with-img_id image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 222 answers the count of records
    // passing the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0` — NO nat term, NO dec term, pinned) carrying
    // a nonzero `img_id` — the identity-dims count twin batch
    // 91/94/95 left unanswered for the failed family, exactly as
    // op 216 twins the decoded dims and op 217 the natural dims.
    // Until op 222 a host auditing the failed family could count
    // the failed records (op 211), the failed∩adopted intersection
    // (op 218), the failed decoded subset (op 216) and the failed
    // natural subset (op 217) yet never how many failed records
    // carry an adopted identity at all, because op 211 counts a
    // failed record at img_id 0 indistinguishably (the failed gate
    // has no `img_id` term) and op 218 additionally demands both
    // nat dims nonzero (a failed record carrying an `img_id` at
    // nat_w 0 falls out of op 218 while still standing here) — the
    // identity subset is invisible to every prior count except
    // through per-record walks of ops 112/117. The read is PURE
    // (never a decode, restamp, format, or dirty stamp — op 222
    // counts the standing `failed`/`img_id` words exactly as ops
    // 117/112 report them; probe-verified): on a live document a
    // failed record stamped with adopted-looking natural dims
    // counts under ops 194/209/211/212/213/214/215/216/217/218/219/
    // 220/221 AND op 222 (the pinned overlap, here counted on the
    // identity dim for the first time — never repaired), while a
    // failed record at `img_id` 0 counts under ops 211/216/217
    // and falls OUT of op 222 with ops 194/209/212/213/218/219/
    // 220/221 (the `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted); a routed `hokka_image_set_meta_decoded`
    // stamp (image op 4) moves op 222 in the stamped document
    // only (page adopted not-failed nat 20x10 dec 5x8: 0 with
    // op 209 pinned 1 — the failed-term control; failed nat 5x5
    // dec 3x7 img 9: 1 with op 218 at 1 and op 194/212 at
    // 900/244 — the pinned overlap counted; restamp failed img 0
    // nat 9x1 dec 2x3: 0 with op 216/217 pinned 1/1, op 211 pinned
    // 1 and op 194 falling to 800 — the img_id separation;
    // restamp failed img 4 nat 0x5: 1 with op 217/218 pinned 0/0,
    // op 211 pinned 1, op 215/216 pinned 84/1 — nat_w 0 drops the
    // record from the adopted family while this count stands,
    // probe-verified; restamp nat 5x0: 1 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 1 with op 219 pinned 0
    // and op 216 falling to 0 — the dec separation, NO dec term
    // pinned; restamp dec 3x0: 1 likewise; restamp idx 0 to
    // failed: 2 while op 218 climbs to 2 and op 216 stays pinned
    // 1; chrome failed nat 4x4 dec 2x6: 1 with op 194/212 at
    // 64/48; out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in that
    // document. Ops 0-221 keep exact semantics (ops
    // 209/211/216/217/218 keep their gates — pinned, with the
    // legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 222 { return failed_id_image_count(eng); }
    // Batch 101 (#206): the per-document FAILED-with-img_id DECODED
    // image COUNT, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 223 answers the count of
    // records passing the exact `failed_image_count` gate op 211
    // counts by (`failed != 0` — NO nat term, pinned) carrying a
    // nonzero `img_id` whose decoded dims are BOTH nonzero — the
    // {I,D} subset of the failed family: the decoded-dims count
    // twin of batch-100 op 222, exactly as op 219 twins op 218 on
    // the intersection. Until op 223 a host auditing a failed
    // decode's pixels could count the failed decoded records
    // (op 216), the failed∩adopted decoded records (op 219) and
    // the failed-with-img_id records (op 222) yet never how many
    // failed records carry BOTH an adopted identity and decoded
    // pixels standing, because op 216 counts a failed record at
    // img_id 0 indistinguishably (no `img_id` term), op 222 counts
    // a failed-with-img_id record at dec_w 0 indistinguishably
    // (no dec term), and op 219 additionally demands both nat dims
    // nonzero (a failed-with-img_id record at nat_w 0 with decoded
    // pixels standing falls out of op 219 while still standing
    // here) — the identity+decoded subset is invisible to every
    // prior count except through per-record walks of ops
    // 112/115/116/117. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 223 counts the standing
    // `failed`/`img_id`/`dec_w`/`dec_h` words exactly as ops
    // 117/112/115/116 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims and nonzero decoded dims counts under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222 AND
    // op 223 (the pinned overlap, here counted at identity+decoded
    // dims for the first time — never repaired), while a failed
    // record at `img_id` 0 counts under ops 211/216/217 and falls
    // OUT of op 223 with ops 222/219/218/220/221 (the `img_id`
    // term — pinned separation). Lifecycle (probe-verified): a
    // fresh load stands at 0 (records unfailed/unadopted/
    // undecoded); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 223 in the stamped document only
    // (page adopted not-failed nat 20x10 dec 5x8: 0 with op 209/
    // 213 pinned 1/1 — the failed-term control; failed nat 5x5
    // dec 3x7 img 9: 1 with op 222/219 at 1/1 and op 194/212 at
    // 900/244 — the pinned overlap counted; restamp failed img 0
    // nat 9x1 dec 2x3: 0 with op 216/217 pinned 1/1, op 211 pinned
    // 1 and op 194 falling to 800 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 1 with op 219/218
    // pinned 0/0, op 222 pinned 1, op 211 pinned 1, op 215/216
    // pinned 84/1 — nat_w 0 drops the record from the adopted
    // family while this count stands, probe-verified; restamp
    // nat 5x0: 1 — nat_h 0 likewise; restamp failed img 4 nat 5x5
    // dec 0x9: 0 with op 222/218 pinned 1/1, op 220 pinned 100 and
    // op 216 falling to 0 — the dec separation, dec terms pinned;
    // restamp dec 3x0: 0 likewise; restamp idx 0 to failed: 1 while
    // op 222 climbs to 2 and op 219 stays pinned 1 (idx 1 stands
    // at dec_h 0); chrome failed nat 4x4 dec 2x6: 1 with op
    // 194/212 at 64/48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-222 keep exact semantics
    // (ops 216/219/222 keep their gates — pinned, with the legacy
    // ledger). No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 223 { return failed_id_decoded_image_count(eng); }
    // Batch 102 (#206): the per-document FAILED-with-img_id DECODED
    // image BYTES, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 224 answers the sum of
    // dec_w*dec_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0` —
    // NO nat term, pinned) carrying a nonzero `img_id` — NO
    // dec-nonzero term (a zero decoded dim charges a zero term,
    // exactly as ops 212/215/221 charge it): the decoded-dims byte
    // twin of batch-101 op 223, exactly as op 221 twins op 219 on
    // the intersection. Until op 224 a host auditing a failed
    // decode's pixels could weigh the failed decoded records
    // (op 215), weigh the failed∩adopted decoded records (op 221)
    // and count the failed-with-img_id decoded records (op 223)
    // yet never how many decoded bytes the failed records carrying
    // BOTH an adopted identity stand at, because op 215 charges a
    // failed record at img_id 0 indistinguishably (no `img_id`
    // term), op 221 additionally demands both nat dims nonzero (a
    // failed-with-img_id record at nat_w 0 with decoded pixels
    // standing falls out of op 221 while still weighing here),
    // and op 223 counts records without weighing them — the
    // identity-gated decoded bytes are invisible to every prior sum
    // except through per-record walks of ops 112/115/116/117. The
    // read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 224 sums the standing
    // `failed`/`img_id`/`dec_w`/`dec_h` words exactly as ops
    // 117/112/115/116 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims and nonzero decoded dims weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223 AND
    // op 224 (the pinned overlap, here weighed at identity-gated
    // decoded dims for the first time — never repaired), while a
    // failed record at `img_id` 0 weighs under ops 215/216/217 and
    // falls OUT of op 224 with ops 222/223/219/218/220/221 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted/undecoded); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 224 in the stamped document only (page adopted not-failed
    // nat 20x10 dec 5x8: 0 with op 209/212/213 pinned 1/160/1 — the
    // failed-term control; failed nat 5x5 dec 3x7 img 9: 84 with
    // op 223/222 at 1/1 and op 194/212 at 900/244 — the pinned
    // overlap weighed; restamp failed img 0 nat 9x1 dec 2x3: 0
    // with op 215 pinned 24, op 216/217 pinned 1/1, op 211 pinned
    // 1 and op 194 falling to 800 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 84 with op 221/220
    // pinned 0/0, op 223 pinned 1, op 211 pinned 1, op 215/216
    // pinned 84/1 — nat_w 0 drops the record from the adopted
    // family while this sum stands, probe-verified; restamp nat
    // 5x0: 84 — nat_h 0 likewise; restamp failed img 4 nat 5x5
    // dec 0x9: 0 with op 222/218 pinned 1/1, op 220 pinned 100 and
    // op 215 falling to 0 — the dec separation, zero term pinned;
    // restamp dec 3x0: 0 likewise; restamp idx 0 to failed: 160
    // while op 222 climbs to 2 and op 223 stays pinned 1 (idx 1
    // stands at dec_h 0 and charges 0); chrome failed nat 4x4
    // dec 2x6: 48 with op 194/212 at 64/48; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-223 keep
    // exact semantics (ops 215/221/223 keep their gates — pinned,
    // with the legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 224 { return failed_id_decoded_image_bytes(eng); }
    // Batch 103 (#206): the per-document FAILED-with-img_id NATURAL
    // image BYTES, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 225 answers the sum of
    // nat_w*nat_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0` —
    // NO dec term, pinned) carrying a nonzero `img_id` — NO
    // nat-nonzero term (a zero natural dim charges a zero term,
    // exactly as ops 214/220 charge it): the natural-dims byte
    // twin of batch-102 op 224 (failed-with-img_id decoded bytes),
    // exactly as op 220 twins op 221 on the intersection. Until
    // op 225 a host auditing a failed decode's footprint could
    // weigh the failed natural records (op 214), weigh the
    // failed∩adopted natural records (op 220), weigh the
    // failed-with-img_id decoded records (op 224) and count the
    // failed-with-img_id records (op 222) yet never how many
    // NATURAL bytes the failed records carrying BOTH an adopted
    // identity stand at, because op 214 charges a failed record
    // at img_id 0 indistinguishably (no `img_id` term), op 220
    // additionally demands both nat dims nonzero (a
    // failed-with-img_id record at nat_w 0 charges a zero term
    // here while falling out of op 220), and op 224 weighs the
    // same records at decoded dims (the twins separate only when
    // nat != dec — every stamp keeps them apart on purpose) — the
    // identity-gated natural bytes are invisible to every prior
    // sum except through per-record walks of ops
    // 112/113/114/117. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 225 sums the standing
    // `failed`/`img_id`/`nat_w`/`nat_h` words exactly as ops
    // 117/112/113/114 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims and nonzero decoded dims weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224 AND
    // op 225 (the pinned overlap, here weighed at identity-gated
    // natural dims for the first time — never repaired), while a
    // failed record at `img_id` 0 weighs under ops 214/215/216/217 and
    // falls OUT of op 225 with ops 222/223/224/219/218/220/221 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted); a routed `hokka_image_set_meta_decoded`
    // stamp (image op 4) moves op 225 in the stamped document only
    // (page adopted not-failed nat 20x10 dec 5x8: 0 with op
    // 209/212/213/214 pinned 1/160/1/0 — the failed-term control;
    // failed nat 5x5 dec 3x7 img 9: 100 with op 224/222 at 84/1 and
    // op 194/212 at 900/244 — the pinned overlap weighed at natural
    // dims, nat!=dec separating from op 224; restamp failed img 0
    // nat 9x1 dec 2x3: 0 with op 214 pinned 36, op 216/217 pinned
    // 1/1, op 211 pinned 1 and op 194 falling to 800 — the img_id
    // separation; restamp failed img 4 nat 0x5 dec 3x7: 0 charging
    // a zero term with op 220/221 pinned 0/0, op 224/222/223 pinned
    // 84/1/1, op 211 pinned 1, op 215/216 pinned 84/1 — nat_w 0
    // zeroes this term while the decoded twin stands,
    // probe-verified; restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 100 with op 224/215
    // pinned 0/0, op 222/218/220 pinned 1/1/100 — the dec
    // separation, NO dec term pinned; restamp dec 3x0: 100
    // likewise; restamp idx 0 to failed: 900 while op 222 climbs
    // to 2 and op 224 stands at 160 (idx 1 stands at dec_h 0 and
    // charges 0 there while charging 100 here); chrome failed nat
    // 4x4 dec 2x6: 64 with op 194/212/224 at 64/48/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in that
    // document. Ops 0-224 keep exact semantics (ops 214/220/224
    // keep their gates — pinned, with the legacy ledger). No
    // `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 225 { return failed_id_natural_image_bytes(eng); }
    // Batch 104 (#206): the per-document FAILED-with-img_id NATURAL
    // image RECORD count, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 226 answers the
    // count of records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0` — NO dec term, pinned)
    // carrying a nonzero `img_id` whose natural dims are BOTH
    // nonzero: the natural-dims count twin of batch-101 op 223
    // (failed-with-img_id decoded count), exactly as op 217 twins
    // op 216 on the failed gate. Until op 226 a host auditing a
    // failed decode could count the failed-with-img_id records
    // (op 222), count the failed-with-img_id decoded records
    // (op 223), weigh the failed-with-img_id natural records
    // (op 225) and count the failed∩adopted records (op 218) yet
    // never how many failed-with-img_id records stand at natural
    // dims, because op 222 keeps a failed-with-img_id record at
    // nat_w 0 standing (NO nat term), op 223 additionally demands
    // both decoded dims nonzero (a failed-with-img_id record at
    // dec_w 0 falls out of op 223 while standing here — the dec
    // separation, NO dec term), and op 218 is the same gate
    // reached by intersection (pinned equality — the two reads
    // agree on every stamp, and neither substitutes for the
    // identity-gated family read). The read is PURE (never a
    // decode, restamp, format, or dirty stamp — op 226 counts the
    // standing `failed`/`img_id`/`nat_w`/`nat_h` words exactly as
    // ops 117/112/113/114 report them; probe-verified): on a live
    // document a failed record stamped with adopted-looking
    // natural dims and nonzero decoded dims weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225 AND
    // op 226 (the pinned overlap, here counted at identity-gated
    // natural dims for the first time — never repaired), while a
    // failed record at `img_id` 0 weighs under ops 214/215/216/217 and
    // falls OUT of op 226 with ops 222/223/224/219/218/220/221/225 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted); a routed `hokka_image_set_meta_decoded`
    // stamp (image op 4) moves op 226 in the stamped document only
    // (page adopted not-failed nat 20x10 dec 5x8: 0 with op
    // 209/212/213/217 pinned 1/160/1/0 — the failed-term control;
    // failed nat 5x5 dec 3x7 img 9: 1 with op 223/222/225 at 1/1/100 and
    // op 194/212 at 900/244 — the pinned overlap counted at natural
    // dims; restamp failed img 0 nat 9x1 dec 2x3: 0 with op 217 pinned
    // 1, op 216 pinned 1, op 211 pinned 1 and op 194 falling to 800 —
    // the img_id separation; restamp failed img 4 nat 0x5 dec 3x7: 0
    // with op 222/223 pinned 1/1, op 218 pinned 0, op 211 pinned 1,
    // op 215/216 pinned 84/1 — nat_w 0 drops the record here while
    // the parent count op 222 stands, probe-verified; restamp nat
    // 5x0: 0 — nat_h 0 likewise; restamp failed img 4 nat 5x5 dec
    // 0x9: 1 with op 223/224 pinned 0/0, op 222/218 pinned 1/1 — the
    // dec separation, NO dec term pinned; restamp dec 3x0: 1
    // likewise; restamp idx 0 to failed: 2 while op 222 climbs to 2
    // and op 223 stands at 1 (idx 1 stands at dec_h 0 and falls out
    // of op 223 while standing here); chrome failed nat 4x4 dec 2x6:
    // 1 with op 194/212 at 64/48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-225 keep exact semantics
    // (ops 217/218/222/223/225 keep their gates — pinned, with the
    // legacy ledger). No `__hk_*` prim exposes
    // `hokka_doc_state_op` (#19).
    if op == 226 { return failed_id_natural_image_count(eng); }
    // Batch 105 (#206): the per-document FAILED-with-img_id
    // BOTH-dims image RECORD count, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 227 answers the count of records passing
    // the exact `failed_image_count` gate op 211 counts by
    // (`failed != 0`) carrying a nonzero `img_id` whose
    // natural dims are BOTH nonzero AND whose decoded dims
    // are BOTH nonzero: the both-dims count twin of
    // batch-104 op 226 (failed-with-img_id natural count) /
    // batch-101 op 223 (failed-with-img_id decoded count),
    // exactly as op 219 twins op 218 on the intersection.
    // Until op 227 a host auditing a failed decode could
    // count the failed-with-img_id records (op 222), the
    // failed-with-img_id decoded records (op 223), the
    // failed-with-img_id natural records (op 226) and the
    // failed∩adopted decoded records (op 219) yet never how
    // many failed-with-img_id records stand at BOTH natural
    // and decoded dims, because op 223 demands no nat term
    // (a failed-with-img_id record at nat_w 0 stands there
    // while falling here — the nat separation), op 226
    // demands no dec term (a record at dec_w 0 stands there
    // while falling here — the dec separation), and op 219
    // is the same gate reached by intersection (pinned
    // equality — the two reads agree on every stamp, and
    // neither substitutes for the identity-gated family
    // read). The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 227 counts the standing
    // `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words
    // exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified): on a live document a failed record
    // stamped with adopted-looking natural dims and nonzero
    // decoded dims weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226 AND
    // op 227 (the pinned overlap, here counted at
    // identity-gated both dims for the first time — never
    // repaired), while a failed record at `img_id` 0 weighs
    // under ops 214/215/216/217 and falls OUT of op 227 with
    // ops 222/223/224/219/218/220/221/225/226 (the `img_id`
    // term — pinned separation). Lifecycle (probe-verified):
    // a fresh load stands at 0 (records unfailed/unadopted);
    // a routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 227 in the stamped document only (page
    // adopted not-failed nat 20x10 dec 5x8: 0 with op
    // 209/212/213/217 pinned 1/160/1/0 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 1 with
    // op 223/226 at 1/1 and op 194/212 at 900/244 — the
    // pinned overlap counted at both dims; restamp failed
    // img 0 nat 9x1 dec 2x3: 0 with op 217 pinned 1 — the
    // img_id separation; restamp failed img 4 nat 0x5 dec
    // 3x7: 0 with ops 222/223 pinned 1/1, op 219 pinned 0
    // (nat separation); restamp nat 5x0: 0 — nat_h 0
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 0
    // with ops 222/226 pinned 1/1, op 218 pinned 1, op 220
    // pinned 100 — the dec separation, BOTH dec terms
    // pinned; restamp dec 3x0: 0 likewise; restamp idx 0 to
    // failed: 1 while op 226 climbs to 2 (idx 1 stands at
    // dec_h 0 and falls out of op 227 while standing in
    // op 226); chrome failed nat 4x4 dec 2x6: 1 with op
    // 194/212 at 64/48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-226
    // keep exact semantics (ops 216/217/218/219/222/223/226
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 227 { return failed_id_nat_dec_image_count(eng); }
    // Batch 106 (#206): the per-document FAILED-with-img_id
    // BOTH-dims NATURAL-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 228 answers the sum of nat_w*nat_h*4
    // over records passing the exact `failed_image_count`
    // gate op 211 counts by (`failed != 0`) carrying a
    // nonzero `img_id` whose natural dims are BOTH nonzero
    // AND whose decoded dims are BOTH nonzero: the
    // both-dims natural-bytes twin of batch-105 op 227
    // (failed-with-img_id both-dims count), exactly as op
    // 225 twins op 226. Until op 228 a host auditing a
    // failed decode could count the failed-with-img_id
    // both-dims records (op 227), weigh the failed-with-
    // img_id natural records (op 225) and weigh the
    // failed∩adopted natural records (op 220) yet never how
    // many NATURAL bytes the failed-with-img_id records
    // standing at BOTH dims weigh, because op 225 demands no
    // dec term (a failed-with-img_id record at dec_w 0 still
    // charges there while falling here — the dec
    // separation), op 224 weighs the img_id-gated records at
    // decoded dims with no nat/dec-nonzero terms, and op 220
    // is the same gate reached by intersection charging the
    // same natural figure (pinned equality — the two reads
    // agree on every stamp, and neither substitutes for the
    // identity-gated family read). The read is PURE (never a
    // decode, restamp, format, or dirty stamp — op 228 sums
    // the standing `failed`/`img_id`/`nat_w`/`nat_h`/
    // `dec_w`/`dec_h` words exactly as ops
    // 117/112/113/114/115/116 report them; probe-verified):
    // on a live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227 AND
    // op 228 (the pinned overlap, here weighed at
    // identity-gated both dims for the first time — never
    // repaired), while a failed record at `img_id` 0 weighs
    // under ops 214/215/216/217 and falls OUT of op 228 with
    // ops 222/223/224/219/218/220/221/225/226/227 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 228 in the stamped document only (page
    // adopted not-failed nat 20x10 dec 5x8: 0 with op
    // 209/212/213/217 pinned 1/160/1/0 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 100 with
    // op 220/225 pinned 100/100 and op 227 pinned 1 — the
    // pinned overlap weighed at both dims; restamp failed
    // img 0 nat 9x1 dec 2x3: 0 with op 214 pinned 36 — the
    // img_id separation; restamp failed img 4 nat 0x5 dec
    // 3x7: 0 with op 224 pinned 84, op 227 pinned 0 (nat
    // separation); restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 0 with ops
    // 220/225 pinned 100/100, op 227 pinned 0 — the dec
    // separation, BOTH dec terms pinned; restamp dec 3x0: 0
    // likewise with op 225 pinned 100; restamp idx 0 to
    // failed: 800 while op 225 climbs to 900 (idx 1 stands
    // at dec_h 0 and falls out of op 228 while standing in
    // op 225); chrome failed nat 4x4 dec 2x6: 64;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document. Ops 0-227 keep exact semantics (ops
    // 216/217/218/219/220/221/222/223/225/226/227 keep their
    // gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 228 { return failed_id_nat_dec_natural_image_bytes(eng); }
    // Batch 107 (#206): the per-document FAILED-with-img_id
    // BOTH-dims DECODED-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 229 answers the sum of dec_w*dec_h*4
    // over records passing the exact `failed_image_count`
    // gate op 211 counts by (`failed != 0`) carrying a
    // nonzero `img_id` whose natural dims are BOTH nonzero
    // AND whose decoded dims are BOTH nonzero: the
    // both-dims decoded-bytes twin of batch-106 op 228
    // (failed-with-img_id both-dims natural bytes), exactly
    // as op 224 twins op 225. Until op 229 a host auditing a
    // failed decode could count the failed-with-img_id
    // both-dims records (op 227), weigh the failed-with-
    // img_id both-dims natural records (op 228) and weigh
    // the failed∩adopted decoded records (op 221) yet never
    // how many DECODED bytes the failed-with-img_id records
    // standing at BOTH dims weigh, because op 224 weighs the
    // img_id-gated records at decoded dims with NO nat term
    // and NO dec-nonzero term (a failed-with-img_id record
    // at nat_w 0 still charges there while falling here —
    // the nat separation) and op 228 charges the same gate
    // at natural dims, and op 221 is the same gate reached
    // by intersection charging the same decoded figure
    // (pinned equality — the two reads agree on every stamp,
    // and neither substitutes for the identity-gated family
    // read). The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 229 sums the standing
    // `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words
    // exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified): on a live document a failed record
    // stamped with adopted-looking natural dims and nonzero
    // decoded dims weighs under ops
    // 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228 AND
    // op 229 (the pinned overlap, here weighed at
    // identity-gated both dims for the first time — never
    // repaired), while a failed record at `img_id` 0 weighs
    // under ops 214/215/216/217 and falls OUT of op 229 with
    // ops 222/223/224/219/218/220/221/225/226/227/228 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed/unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 229 in the stamped document only (page
    // adopted not-failed nat 20x10 dec 5x8: 0 with op
    // 209/212/213/221 pinned 1/160/1/0 — the failed-term
    // control; failed nat 5x5 dec 3x7 img 9: 84 with
    // op 221/224 pinned 84/84 and op 228 pinned 100 — the
    // pinned overlap weighed at both dims; restamp failed
    // img 0 nat 9x1 dec 2x3: 0 with op 215 pinned 24 — the
    // img_id separation; restamp failed img 4 nat 0x5 dec
    // 3x7: 0 with op 224 pinned 84, op 228 pinned 0 (nat
    // separation); restamp nat 5x0: 0 — nat_h 0 likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 0 with op
    // 225/228 pinned 100/0, op 224 pinned 0 — the dec
    // separation, BOTH dec terms pinned; restamp dec 3x0:
    // 0 likewise with op 225 pinned 100; restamp idx 0 to
    // failed: 160 while op 224 climbs to 160 and op 228
    // climbs to 800 (idx 1 stands at dec_h 0 and falls out
    // of op 229 while standing in op 225); chrome failed
    // nat 4x4 dec 2x6: 48; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-228 keep exact semantics (ops
    // 216/217/218/219/220/221/222/223/224/225/226/227/228
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 229 { return failed_id_nat_dec_decoded_image_bytes(eng); }
    // Batch 108 (#206): the per-document ADOPTED BOTH-dims
    // NATURAL-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 230 answers the
    // sum of nat_w*nat_h*4 over records passing the exact
    // `adopted_image_bytes` gate op 194 charges by
    // (`img_id != 0` AND `nat_w != 0` AND `nat_h != 0`) PLUS
    // both decoded-dims terms: the both-dims natural-bytes twin
    // of batch-92 op 213's gate charging natural bytes, exactly
    // as op 228 twins op 227 inside the failed family. Until
    // op 230 a host auditing a document's adopted pixel
    // footprint could weigh the adopted records (op 194), weigh
    // the adopted decoded pixels (op 212) and count the
    // both-dims adopted records (op 213) yet never how many
    // NATURAL bytes the adopted records standing at BOTH dims
    // weigh, because op 194 demands no dec term (a record at
    // dec_w 0 still charges there while falling here — the dec
    // separation), op 212 charges the same gate at decoded dims,
    // and op 228 weighs the same both-dims gate at natural dims
    // only when the record ALSO failed (the failed term —
    // pinned separation). The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 230 sums the standing
    // `img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 112/113/114/115/116 report them; probe-verified): on a
    // live document an adopted record stamped with nonzero
    // decoded dims weighs under ops 194/209/212/213 AND op 230
    // (the pinned overlap, here weighed at adopted both-dims
    // natural dims for the first time), while a record at
    // `img_id` 0 falls OUT of op 230 with ops 194/212 (the
    // `img_id` term — pinned separation). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unadopted); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 230 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 with op 194/212/209/213 pinned 800/160/1/1 — the
    // failed-term control; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 900 with op 194/212 pinned 900/244 — the failed record
    // weighs identically, NO failed term; restamp failed
    // img 0 nat 9x1 dec 2x3: 800 — the `img_id` separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 800 — nat_w 0 drops
    // the record from ops 194/212 identically (shared nat
    // terms); nat 5x0: 800 likewise; restamp failed img 4
    // nat 5x5 dec 0x9: 800 WHILE op 194 climbs to 900 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 800 unmoved while ops
    // 211/222 climb (the failed-toggle control); chrome failed
    // nat 4x4 dec 2x6: 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-229 keep
    // exact semantics (ops 194/212/213/228 keep their gates —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 230 { return adopted_nat_dec_natural_image_bytes(eng); }
    // Batch 109 (#206): the per-document ADOPTED BOTH-dims
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 231 answers the
    // sum of dec_w*dec_h*4 over records passing the exact
    // `adopted_image_bytes` gate op 194 charges by
    // (`img_id != 0` AND `nat_w != 0` AND `nat_h != 0`) PLUS
    // both decoded-dims terms: the both-dims decoded-bytes twin
    // of batch-108 op 230 (adopted both-dims natural bytes),
    // exactly as op 229 twins op 228 inside the failed family.
    // Until op 231 a host auditing how many decoded pixels THIS
    // document's adopted records stand at both-dims could weigh
    // the adopted records (op 194), weigh the adopted decoded
    // pixels (op 212 — NO dec-nonzero terms: a record at dec_w
    // 0 charges a zero term there while falling here — the dec
    // separation), count the both-dims adopted records (op 213)
    // and weigh the both-dims adopted records at natural dims
    // (op 230) yet never how many DECODED bytes the adopted
    // records standing at BOTH dims weigh, because op 212
    // charges a dec-zero record a zero term indistinguishably,
    // op 230 charges natural dims instead, and op 229 weighs
    // the same both-dims gate at decoded dims only when the
    // record ALSO failed (the failed term — pinned separation).
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 231 sums the standing
    // `img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 112/113/114/115/116 report them; probe-verified): on a
    // live document an adopted record stamped with nonzero
    // decoded dims weighs under ops 194/209/212/213/230 AND
    // op 231 (the pinned overlap, here weighed at adopted
    // both-dims decoded dims for the first time), while a
    // record at `img_id` 0 falls OUT of op 231 with ops
    // 194/212/230 (the `img_id` term — pinned separation).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 231 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 with op 212/230
    // pinned 160/800 — the failed-term control; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 244 with op 212/230 pinned
    // 244/900 — the failed record weighs identically, NO
    // failed term; restamp failed img 0 nat 9x1 dec 2x3: 160
    // — the `img_id` separation; restamp failed img 4 nat 0x5
    // dec 3x7: 160 — nat_w 0 drops the record from ops
    // 194/212 identically (shared nat terms); nat 5x0: 160
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 160
    // while op 230 stands at 800 and op 212 at 160 on idx 0
    // alone — the dec separation, BOTH dec terms pinned by the
    // dec 3x0 restamp likewise; idx 0 restamp failed: 160
    // unmoved while ops 211/222 climb (the failed-toggle
    // control); chrome failed nat 4x4 dec 2x6: 48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in
    // that document. Ops 0-230 keep exact semantics (ops
    // 194/212/213/230 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 231 { return adopted_nat_dec_decoded_image_bytes(eng); }
    // Batch 110 (#206): the per-document FAILED BOTH-dims
    // image COUNT, keyed by nothing (arg1/arg2/arg_bytes unused
    // — the op-92/op-190 precedent). Op 232 answers the count
    // of records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0` — NO img_id term) whose
    // natural dims are BOTH nonzero AND whose decoded dims are
    // BOTH nonzero: the both-dims count twin of batch-94
    // op 216 (failed decoded count) / batch-95 op 217 (failed
    // natural count), exactly as op 227 twins op 223/op 226
    // inside the failed-with-img_id family. Until op 232 a
    // host auditing a failed decode could count the failed
    // records (op 211), the failed-decoded records (op 216 —
    // NO nat term: a record at nat_w 0 still counts there
    // while falling here — the nat separation), the
    // failed-natural records (op 217 — NO dec term: a record
    // at dec_w 0 still counts there while falling here — the
    // dec separation) and the failed-with-img_id both-dims
    // records (op 227 — the img_id term: a failed record at
    // img_id 0 falls out of op 227 while standing here — the
    // img_id separation) yet never how many failed records
    // stand at BOTH natural and decoded dims. The read is PURE
    // (never a decode, restamp, format, or dirty stamp — op
    // 232 counts the standing `failed`/`nat_w`/`nat_h`/
    // `dec_w`/`dec_h` words exactly as ops
    // 117/113/114/115/116 report them; probe-verified): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // counts under ops 211/216/217 AND op 232 (the pinned
    // overlap, here counted at failed both-dims for the first
    // time). Lifecycle (probe-verified): a fresh load stands
    // at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 232 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op
    // 211/217 pinned 0 — the failed-term control; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 1 with ops 216/217/227 pinned
    // 1/1/1; restamp failed img 0 nat 9x1 dec 2x3: 1 while
    // op 227 falls to 0 — the img_id separation; restamp
    // failed img 4 nat 0x5 dec 3x7: 0 with op 216 pinned 1 —
    // the nat separation; nat 5x0: 0 likewise; restamp failed
    // img 4 nat 5x5 dec 0x9: 0 with op 217 pinned 1 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 1 while op 227 pinned 1
    // (idx 1 stands at dec_h 0 and falls out); chrome failed
    // nat 4x4 dec 2x6: 1; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-231 keep
    // exact semantics (ops 216/217/227 keep their gates —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 232 { return failed_nat_dec_image_count(eng); }
    // Batch 111 (#206): the per-document FAILED BOTH-dims
    // NATURAL-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 233 answers the
    // sum of nat_w*nat_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`
    // — NO img_id term) whose natural dims are BOTH nonzero AND
    // whose decoded dims are BOTH nonzero: the natural-bytes
    // twin of batch-110 op 232 (failed both-dims count) on the
    // failed gate, exactly as op 228 twins op 227 inside the
    // failed-with-img_id family. Until op 233 a host auditing a
    // failed decode could weigh the failed records at natural
    // dims (op 214 — NO dec terms: a record at dec_w 0 still
    // charges there while falling here — the dec separation),
    // weigh the failed-with-img_id both-dims records at natural
    // dims (op 228 — the img_id term: a failed record at
    // img_id 0 charges here while falling there — the img_id
    // separation), count the failed both-dims records (op 232)
    // yet never how many NATURAL bytes the failed records
    // standing at BOTH dims weigh, because op 214 demands no
    // dec term and op 228 additionally demands an adopted
    // identity. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 233 sums the standing
    // `failed`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 117/113/114/115/116 report them; probe-verified): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs under ops 214/228 AND op 233 (the pinned overlap,
    // here weighed at failed both-dims natural dims for the
    // first time), while a failed record at `img_id` 0 charges
    // here (NO `img_id` term — the img_id separation pinned
    // against op 228 below). Lifecycle (probe-verified,
    // docs/evidence/issue-206/raw/probe-batch111.c/.log): a
    // fresh load stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 233 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 214 pinned
    // 0 — the failed-term control, op 230 pinned 800 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 100 with
    // ops 214/228 pinned 100/100; restamp failed img 0 nat 9x1
    // dec 2x3: 36 while op 228 falls to 0 — the img_id
    // separation; restamp failed img 4 nat 0x5 dec 3x7: 0 with
    // op 224 pinned 84 — the nat separation pins here; nat 5x0:
    // 0 likewise; restamp failed img 4 nat 5x5 dec 0x9: 0 with
    // op 225 pinned 100 — the dec separation, BOTH dec terms
    // pinned by the dec 3x0 restamp likewise; idx 0 restamp
    // failed: 800 with op 228 pinned 800 (idx 1 stands at
    // dec_h 0 and falls out); chrome failed nat 4x4 dec 2x6:
    // 64; out-of-range stamps move nothing); `dom_reset`
    // clears `images` outright, so a closed document answers
    // gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-232 keep exact semantics
    // (ops 214/228/230/232 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 233 { return failed_nat_dec_natural_image_bytes(eng); }
    // Batch 112 (#206): the per-document FAILED BOTH-dims
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 234 answers the
    // sum of dec_w*dec_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`
    // — NO img_id term) whose natural dims are BOTH nonzero AND
    // whose decoded dims are BOTH nonzero: the decoded-bytes
    // twin of batch-111 op 233 (failed both-dims natural bytes)
    // on the failed gate, exactly as op 229 twins op 228 inside
    // the failed-with-img_id family. Until op 234 a host
    // auditing a failed decode could weigh the failed records
    // at decoded dims (op 215 — NO nat terms: a record at
    // nat_w 0 still charges there while falling here — the nat
    // separation), weigh the failed-with-img_id both-dims
    // records at decoded dims (op 229 — the img_id term: a
    // failed record at img_id 0 charges here while falling
    // there — the img_id separation), weigh the failed
    // both-dims records at natural dims (op 233) and count the
    // failed both-dims records (op 232) yet never how many
    // DECODED bytes the failed records standing at BOTH dims
    // weigh under the failed gate alone, because op 215
    // demands no nat term, op 233 charges natural dims
    // instead, and op 229 additionally demands an adopted
    // identity. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 234 sums the standing
    // `failed`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 117/113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch112.c/.log): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs under ops 215/229 AND op 234 (the pinned overlap,
    // here weighed at failed both-dims decoded dims for the
    // first time), while a failed record at `img_id` 0 charges
    // here (NO `img_id` term — the img_id separation pinned
    // against op 229 below). Lifecycle (probe-verified): a
    // fresh load stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 234 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 215 pinned
    // 0 — the failed-term control, op 231 pinned 160 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 84 with
    // ops 215/229/233 pinned 84/84/100; restamp failed img 0
    // nat 9x1 dec 2x3: 24 while op 229 falls to 0 — the img_id
    // separation, op 233 pinned 36; restamp failed img 4
    // nat 0x5 dec 3x7: 0 with op 224 pinned 84 — the nat
    // separation; nat 5x0: 0 likewise; restamp failed img 4
    // nat 5x5 dec 0x9: 0 with op 225 pinned 100 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 160 with op 229 pinned
    // 160 (idx 1 stands at dec_h 0 and falls out); chrome
    // failed nat 4x4 dec 2x6: 48; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-233 keep exact semantics (ops 215/229/231/232/233 keep
    // their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 234 { return failed_nat_dec_decoded_image_bytes(eng); }
    // Batch 113 (#206): the per-document FAILED DECODED-gated
    // NATURAL-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 235 answers the
    // sum of nat_w*nat_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`
    // — NO img_id term, NO nat-nonzero terms) whose decoded
    // dims are BOTH nonzero: the natural-bytes twin of
    // batch-94 op 216 (failed decoded count) on the failed
    // gate, exactly as op 214 twins op 211. Until op 235 a host
    // auditing a failed decode could weigh the failed records
    // at natural dims (op 214 — NO dec terms: a record at
    // dec_w 0 still charges there at 100 while falling here —
    // the dec separation), weigh the failed both-dims records
    // at natural dims (op 233 — both nat-nonzero terms: a
    // record at nat_w 0 charges a zero term here while falling
    // there — the nat separation), weigh the failed-with-img_id
    // decoded records at natural dims (op 225 — the img_id
    // term: a failed record at img_id 0 charges here at 36
    // while falling there — the img_id separation) and count
    // the failed decoded records (op 216) yet never how many
    // NATURAL bytes the failed records standing decoded weigh
    // under the failed-plus-decoded gate alone, because op 214
    // demands no dec term, op 233 additionally demands both nat
    // dims nonzero, and op 225 additionally demands an adopted
    // identity. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 235 sums the standing
    // `failed`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 117/113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch113.c/.log): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs its natural bytes under ops 214/225/233 AND op 235
    // (the pinned overlap, here weighed at failed
    // decoded-gated natural dims for the first time), while a
    // failed record at `img_id` 0 charges here (NO `img_id`
    // term — the img_id separation pinned against op 225
    // below) and a failed record at `dec_w` 0 falls OUT of
    // op 235 while still charging op 214 (the dec separation).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 235 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 214 pinned
    // 0 — the failed-term control, op 230 pinned 800 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 100 with
    // ops 214/215/216 pinned 100/84/1; restamp failed img 0
    // nat 9x1 dec 2x3: 36 while op 225 falls to 0 — the img_id
    // separation, op 214 pinned 36; restamp failed img 4 nat
    // 0x5 dec 3x7: 0 charging a zero term with op 216 pinned 1
    // and op 224 pinned 84 — the nat separation, NO
    // nat-nonzero term pinned; nat 5x0: 0 likewise; restamp
    // failed img 4 nat 5x5 dec 0x9: 0 with op 214 pinned 100 —
    // the dec separation, BOTH dec terms pinned by the dec 3x0
    // restamp likewise; idx 0 restamp failed: 800 with op 214
    // pinned 900 (idx 1 stands at dec_h 0 and falls out);
    // chrome failed nat 4x4 dec 2x6: 64; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-234 keep exact semantics (ops 214/216/225/230/233/234
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 235 { return failed_decoded_natural_image_bytes(eng); }
    // Batch 114 (#206): the per-document FAILED DECODED-gated
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 236 answers the
    // sum of dec_w*dec_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`
    // — NO img_id term, NO nat-nonzero terms) whose decoded
    // dims are BOTH nonzero: the decoded-bytes twin of
    // batch-113 op 235 (failed decoded-gated natural bytes) on
    // the decoded gate, exactly as op 224 twins op 225 inside
    // the failed-with-img_id family. Until op 236 a host
    // auditing a failed decode could weigh the failed records
    // at decoded dims (op 215 — NO dec-nonzero terms: a record
    // at dec_w 0 charges a zero term there while falling here —
    // the dec separation), weigh the failed both-dims records
    // at decoded dims (op 234 — both nat-nonzero terms: a
    // record at nat_w 0 still charges its decoded bytes here in
    // full while falling there — the nat separation), weigh
    // the failed-with-img_id decoded records at decoded dims
    // (op 224 — the img_id term: a failed record at img_id 0
    // charges here at 24 while falling there — the img_id
    // separation), weigh the failed records standing decoded
    // at NATURAL dims (op 235) and count the failed decoded
    // records (op 216) yet never how many DECODED bytes the
    // failed records standing decoded weigh under the
    // failed-plus-decoded gate alone, because op 215 demands
    // no dec-nonzero terms, op 234 additionally demands both
    // nat dims nonzero, op 224 additionally demands an adopted
    // identity, and op 235 charges natural dims instead. The
    // read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 236 sums the standing
    // `failed`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 117/113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch114.c/.log): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs its decoded bytes under ops 215/224/234 AND op 236
    // (the pinned overlap, here weighed at failed
    // decoded-gated decoded dims for the first time), while a
    // failed record at `img_id` 0 charges here (NO `img_id`
    // term — the img_id separation pinned against op 224
    // below) and a failed record at `dec_w` 0 falls OUT of
    // op 236 while op 215 drops to a zero term there (the dec
    // separation). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 236 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 215 pinned
    // 0 — the failed-term control, op 231 pinned 160 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 84 with
    // ops 215/235 pinned 84/100; restamp failed img 0 nat 9x1
    // dec 2x3: 24 while op 224 falls to 0 — the img_id
    // separation, op 215 pinned 24; restamp failed img 4 nat
    // 0x5 dec 3x7: 84 standing in full with op 216 pinned 1
    // and op 224 pinned 84 while op 234 falls to 0 — the nat
    // separation, NO nat-nonzero term pinned; nat 5x0: 84
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 0 with
    // op 214 pinned 100 — the dec separation, BOTH dec terms
    // pinned by the dec 3x0 restamp likewise; idx 0 restamp
    // failed: 160 with op 215 pinned 160 and op 235 pinned 800
    // (idx 1 stands at dec_h 0 and falls out); chrome failed
    // nat 4x4 dec 2x6: 48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-235 keep
    // exact semantics (ops 215/216/224/231/234/235 keep their
    // gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 236 { return failed_decoded_decoded_image_bytes(eng); }
    // Batch 115 (#206): the per-document FAILED NATURAL-gated
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 237 answers the
    // sum of dec_w*dec_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`
    // — NO img_id term, NO dec-nonzero terms) whose natural
    // dims are BOTH nonzero: the decoded-charge twin of
    // batch-96 op 217 (failed natural count) on the natural
    // gate, exactly as op 215 twins op 214 on the failed gate
    // (the natural-charge twin would be value-identical to
    // op 214, so the decoded charge is the first real cell).
    // Until op 237 a host auditing a failed decode could count
    // the failed natural records (op 217), weigh the failed
    // records at decoded dims (op 215 — NO nat-nonzero terms: a
    // record at nat_w 0 still charges its decoded bytes there
    // while falling here — the nat separation), weigh the
    // failed both-dims records at decoded dims (op 234 — both
    // dec-nonzero terms: a record at dec_w 0 charges a zero
    // term here while falling there — the dec separation),
    // weigh the failed-with-img_id decoded records at decoded
    // dims (op 224 — the img_id term: a failed record at
    // img_id 0 charges here at 24 while falling there — the
    // img_id separation), weigh the failed records standing
    // decoded at decoded dims (op 236 — both dec-nonzero terms
    // likewise) and weigh the failed records at natural dims
    // (op 214) yet never how many DECODED bytes the failed
    // records standing natural weigh under the
    // failed-plus-natural gate alone, because op 215 demands
    // no nat-nonzero terms, op 234/op 236 additionally demand
    // both dec dims nonzero, op 224 additionally demands an
    // adopted identity, and op 214 charges natural dims
    // instead. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 237 sums the standing
    // `failed`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as
    // ops 117/113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch115.c/.log): on a
    // live document a failed record stamped with
    // adopted-looking natural dims and nonzero decoded dims
    // weighs its decoded bytes under ops 215/224/234 AND op 237
    // (the pinned overlap, here weighed at failed
    // natural-gated decoded dims for the first time), while a
    // failed record at `img_id` 0 charges here (NO `img_id`
    // term — the img_id separation pinned against op 224
    // below), a failed record at `nat_w` 0 falls OUT of op 237
    // while op 236 stands in full (the nat separation), and a
    // failed record at `dec_w` 0 charges a zero term here
    // while falling out of op 236 (the dec separation).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 237 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 215 pinned
    // 0 — the failed-term control, op 231 pinned 160 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 84 with
    // ops 215/236 pinned 84/84; restamp failed img 0 nat 9x1
    // dec 2x3: 24 while op 224 falls to 0 — the img_id
    // separation, op 215 pinned 24; restamp failed img 4 nat
    // 0x5 dec 3x7: 0 with op 216 pinned 1 and op 224 pinned 84
    // while op 236 stands at 84 — the nat separation, BOTH nat
    // terms pinned by the nat 5x0 restamp likewise; restamp
    // failed img 4 nat 5x5 dec 0x9: 0 charging a zero term
    // with op 217 pinned 1 and op 214 pinned 100 while op 236
    // falls to 0 — the dec separation, BOTH dec terms pinned
    // by the dec 3x0 restamp likewise; idx 0 restamp failed:
    // 160 with op 215 pinned 160 and op 236 pinned 160 (idx 1
    // at dec_h 0 also passes charging a zero term); chrome
    // failed nat 4x4 dec 2x6: 48; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-236 keep exact semantics (ops 215/217/224/231/234/236
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 237 { return failed_natural_decoded_image_bytes(eng); }
    // Batch 116 (#206): the per-document FAILED-with-img_id
    // DECODED-gated NATURAL-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 238 answers the sum of nat_w*nat_h*4 over
    // records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0`) carrying a nonzero
    // `img_id` whose decoded dims are BOTH nonzero — NO
    // nat-nonzero terms: the natural-bytes twin of
    // `failed_id_decoded_image_count` op 223 (batch 101), exactly
    // as `failed_decoded_natural_image_bytes` op 235 twins
    // `failed_decoded_image_count` op 216 inside the failed
    // family (the decoded-charge twin inside the family is
    // op 239, next). Until op 238 a host auditing a failed
    // decode could count the failed natural records (op 217),
    // weigh the failed records at decoded dims (op 215), weigh
    // the failed records standing decoded at natural dims
    // (op 235 — NO img_id term: a failed record at img_id 0
    // charges its natural bytes there at 36 while falling here
    // — the img_id separation), weigh the failed-with-img_id
    // records at natural dims (op 225 — NO dec-nonzero terms: a
    // record at dec_w 0 still charges its natural bytes there
    // at 100 while falling here — the dec separation), weigh
    // the failed-with-img_id records at decoded dims (op 224),
    // weigh the failed records standing natural at decoded dims
    // (op 237) and weigh the failed records at natural dims
    // (op 214) yet never how many NATURAL bytes the
    // failed-with-img_id records standing decoded weigh under
    // the failed-with-img_id gate plus the decoded terms alone,
    // because op 235 demands no img_id term, op 225 demands no
    // dec-nonzero terms, op 228 additionally demands both
    // natural dims nonzero, and op 224 charges decoded dims
    // instead. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 238 sums the standing
    // `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h` words
    // exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified, docs/evidence/issue-206/raw/probe-batch116.c/.log):
    // on a live document a failed record stamped with an adopted
    // identity and nonzero decoded dims weighs its natural bytes
    // under ops 225/235 AND op 238 (the pinned overlap, here
    // weighed at failed-with-img_id decoded-gated natural dims
    // for the first time), while a failed record at `img_id` 0
    // falls OUT of op 238 while op 235 stands in full (the
    // img_id separation pinned against op 235 below), a failed
    // record at `dec_w` 0 falls OUT of op 238 while op 225
    // stands in full (the dec separation pinned below), and a
    // failed record at `nat_w` 0 charges a zero term here while
    // falling out of op 228 (the nat separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 238 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 225 pinned 0
    // — the failed-term control, op 231 pinned 160 at the same
    // stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 100 with ops
    // 225/235 pinned 100/100; restamp failed img 0 nat 9x1
    // dec 2x3: 0 with op 235 pinned 36 — the img_id separation,
    // op 224 at 0; restamp failed img 4 nat 0x5 dec 3x7: 0
    // charging a zero term with op 216 pinned 1 and op 224
    // pinned 84 while op 236 stands at 84 — the nat separation,
    // BOTH nat terms pinned by the nat 5x0 restamp likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 0 with op 225 pinned
    // 100 while op 224 falls to 0 — the dec separation, BOTH dec
    // terms pinned by the dec 3x0 restamp likewise; idx 0
    // restamp failed: 800 with op 225 pinned 900 and op 235
    // pinned 800 (idx 1 at dec_h 0 falls out); chrome failed
    // nat 4x4 dec 2x6: 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-237 keep exact semantics
    // (ops 223/225/228/235 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 238 { return failed_id_decoded_natural_image_bytes(eng); }
    // Batch 117 (#206): the per-document FAILED-with-img_id
    // DECODED-gated DECODED-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 239 answers the sum of dec_w*dec_h*4 over
    // records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0`) carrying a nonzero
    // `img_id` whose decoded dims are BOTH nonzero — NO
    // nat-nonzero terms: the decoded-bytes twin of
    // `failed_id_decoded_natural_image_bytes` op 238 (batch
    // 116), exactly as `failed_decoded_decoded_image_bytes`
    // op 236 twins `failed_decoded_natural_image_bytes` op 235
    // inside the failed family. Until op 239 a host auditing a
    // failed decode could count the failed-with-img_id decoded
    // records (op 223), weigh the failed-with-img_id records
    // at decoded dims (op 224 — NO dec-nonzero terms: a record
    // at dec_w 0 charges a zero term there while falling
    // here), weigh the failed-with-img_id records standing
    // decoded at natural dims (op 238 — the natural charge:
    // the same records weigh 100 there while weighing 84
    // here), weigh the failed records standing decoded at
    // decoded dims (op 236 — NO img_id term: a failed record
    // at img_id 0 charges its decoded bytes there at 24 while
    // falling here), weigh the failed-with-img_id both-dims
    // records at decoded dims (op 229 — both nat-nonzero terms
    // additionally: a failed record at nat_w 0 still charges
    // its decoded bytes here in full while falling out of
    // op 229) and weigh the failed records at decoded dims
    // (op 215) yet never how many DECODED bytes the
    // failed-with-img_id records standing decoded weigh under
    // the failed-with-img_id gate plus the decoded terms
    // alone, because op 224 demands no dec-nonzero terms,
    // op 238 charges natural dims instead, op 236 demands no
    // img_id term, and op 229 additionally demands both
    // natural dims nonzero. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 239 sums the
    // standing `failed`/`img_id`/`dec_w`/`dec_h` words exactly
    // as ops 117/112/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch117.c/.log): on a
    // live document a failed record stamped with an adopted
    // identity and nonzero decoded dims weighs its decoded
    // bytes under ops 224/236 AND op 239 (the pinned overlap,
    // here weighed at failed-with-img_id decoded-gated decoded
    // dims for the first time), while a failed record at
    // `img_id` 0 falls OUT of op 239 while op 236 stands in
    // full (the img_id separation pinned against op 236
    // below), a failed record at `nat_w` 0 still charges its
    // decoded bytes here in full while falling out of op 229
    // (the nat separation pinned below), and a failed record
    // at `dec_w` 0 falls OUT of op 239 while op 224 stands
    // (charging a zero term) (the dec separation pinned
    // below). Lifecycle (probe-verified): a fresh load stands
    // at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 239 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 224 pinned
    // 0 — the failed-term control, op 231 pinned 160 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 84 with
    // ops 224/236 pinned 84/84 and op 238 pinned 100; restamp
    // failed img 0 nat 9x1 dec 2x3: 0 with op 236 pinned 24 —
    // the img_id separation, op 224 at 0; restamp failed img 4
    // nat 0x5 dec 3x7: 84 in full with op 224 pinned 84 while
    // op 229 falls to 0 and op 238 stands at 0 — the nat
    // separation, BOTH nat terms pinned by the nat 5x0 restamp
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 0 with
    // op 224 at 0 (zero term there) while op 225 pinned 100 —
    // the dec separation, BOTH dec terms pinned by the dec 3x0
    // restamp likewise; idx 0 restamp failed: 160 with ops
    // 224/236 pinned 160/160 and op 238 pinned 800 (idx 1 at
    // dec_h 0 falls out); chrome failed nat 4x4 dec 2x6: 48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in
    // that document. Ops 0-238 keep exact semantics (ops
    // 223/224/229/236/238 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 239 { return failed_id_decoded_decoded_image_bytes(eng); }
    // Batch 118 (#206): the per-document FAILED-with-img_id
    // NATURAL-gated DECODED-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 240 answers the sum of dec_w*dec_h*4 over
    // records passing the exact `failed_image_count` gate
    // op 211 counts by (`failed != 0`) carrying a nonzero
    // `img_id` whose natural dims are BOTH nonzero — NO
    // dec-nonzero terms: the decoded-bytes twin of
    // `failed_natural_decoded_image_bytes` op 237 (batch 115),
    // exactly as `failed_id_decoded_decoded_image_bytes`
    // op 239 twins `failed_id_decoded_natural_image_bytes`
    // op 238 inside the failed-with-img_id family. Until
    // op 240 a host auditing a failed decode could count the
    // failed-with-img_id natural records (op 226), weigh the
    // failed-with-img_id records at decoded dims (op 224 — NO
    // nat-nonzero terms: a record at nat_w 0 charges its
    // decoded bytes there in full while falling here), weigh
    // the failed records standing natural at decoded dims
    // (op 237 — NO img_id term: a failed record at img_id 0
    // charges its decoded bytes there at 24 while falling
    // here), weigh the failed-with-img_id records standing
    // decoded at decoded dims (op 239 — the decoded gate: a
    // record at dec_w 0 falls there while charging a zero
    // term here), weigh the failed-with-img_id both-dims
    // records at decoded dims (op 229 — dec-nonzero terms
    // additionally: a failed record at dec_w 0 drops out of
    // op 229 while charging a zero term here) and weigh the
    // failed records at decoded dims (op 215) yet never how
    // many DECODED bytes the failed-with-img_id records
    // standing natural weigh under the failed-with-img_id
    // gate plus the natural terms alone, because op 224
    // demands no nat-nonzero terms, op 237 demands no img_id
    // term, op 239 demands decoded-nonzero terms instead of
    // natural terms, and op 229 additionally demands both
    // decoded dims nonzero. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 240 sums the
    // standing `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/
    // `dec_h` words exactly as ops 117/112/113/114/115/116
    // report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch118.c/.log): on a
    // live document a failed record stamped with an adopted
    // identity and nonzero natural dims weighs its decoded
    // bytes under ops 224/237 AND op 240 (the pinned overlap,
    // here weighed at failed-with-img_id natural-gated decoded
    // dims for the first time), while a failed record at
    // `img_id` 0 falls OUT of op 240 while op 237 stands in
    // full (the img_id separation pinned against op 237
    // below), a failed record at `nat_w` 0 falls OUT of
    // op 240 while op 224 stands in full (the nat separation
    // pinned below), and a failed record at `dec_w` 0 charges
    // a zero term here while falling out of op 239 (the dec
    // separation pinned below). Lifecycle (probe-verified):
    // a fresh load stands at 0 (records unfailed); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 240 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 0 with op 224 pinned
    // 0 — the failed-term control, op 231 pinned 160 at the
    // same stamp; idx 1 failed nat 5x5 dec 3x7 img 9: 84 with
    // ops 237/239 pinned 84/84; restamp failed img 0 nat 9x1
    // dec 2x3: 0 with op 237 pinned 24 — the img_id
    // separation, op 224 at 0; restamp failed img 4 nat 0x5
    // dec 3x7: 0 with op 224 pinned 84 and op 239 pinned 84 —
    // the nat separation, BOTH nat terms pinned by the nat
    // 5x0 restamp likewise; restamp failed img 4 nat 5x5
    // dec 0x9: 0 charging a zero term with op 239/229 falling
    // to 0 and op 225 pinned 100 — the dec separation, BOTH
    // dec terms pinned by the dec 3x0 restamp likewise;
    // idx 0 restamp failed: 160 with op 238 pinned 800 (idx 1
    // at dec_h 0 charging a zero term here); chrome failed
    // nat 4x4 dec 2x6: 48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document. Ops 0-239
    // keep exact semantics (ops 224/226/229/237/239 keep
    // their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 240 { return failed_id_natural_decoded_image_bytes(eng); }
    // Batch 119 (#206): the per-document FAILED NATURAL-gated
    // NATURAL-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 241 answers the
    // sum of nat_w*nat_h*4 over records passing the exact
    // `failed_image_count` gate op 211 counts by (`failed != 0`)
    // whose natural dims are BOTH nonzero — NO img_id term, NO
    // dec-nonzero terms: the natural-charge twin of
    // `failed_natural_decoded_image_bytes` op 237 (batch 115) on
    // the same F-family gate (batch 115 left that cell empty as
    // value-identical to op 214 until the nat-gated reading was
    // needed), exactly as `failed_id_natural_image_bytes` op 225
    // twins `failed_image_natural_bytes` op 214 on the img_id
    // gate. Until op 241 a host auditing a failed decode could
    // weigh the failed records at natural dims (op 214 — NO
    // nat-nonzero terms: a record at nat_w 0 charges a zero term
    // there while falling here), weigh the failed records
    // standing natural at decoded dims (op 237 — the decoded
    // charge: the same records weigh 84 there while weighing 100
    // here), weigh the failed-with-img_id records standing
    // natural at natural dims (op 225 — the img_id term: a failed
    // record at img_id 0 still weighs its natural bytes here in
    // full while falling out of op 225), weigh the failed
    // both-dims records at natural dims (op 233 — dec-nonzero
    // terms additionally: a failed record at dec_w 0 drops out of
    // op 233 while weighing its natural bytes here in full) and
    // count the failed natural records (op 217) yet never how
    // many NATURAL bytes the failed records standing natural
    // weigh under the failed gate plus the natural terms alone,
    // because op 214 demands no nat-nonzero terms, op 237 charges
    // decoded dims instead, op 225 demands an img_id term, and
    // op 233 additionally demands both decoded dims nonzero.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 241 sums the standing `failed`/`img_id`/
    // `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
    // 117/112/113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch119.c/.log): on a
    // live document a failed record stamped with nonzero natural
    // dims weighs its natural bytes under ops 214/233 AND op 241
    // (the pinned overlap, here weighed at failed natural-gated
    // natural dims for the first time), while a failed record at
    // `img_id` 0 still weighs its natural bytes here in full
    // while op 225 falls (the img_id separation pinned below), a
    // failed record at `nat_w` 0 falls OUT of op 241 while op 214
    // stands (charging a zero term) (the nat separation pinned
    // below), and a failed record at `dec_w` 0 still weighs its
    // natural bytes here in full while falling out of op 233
    // (the dec separation pinned below). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 241 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7: 0
    // with op 224 pinned 0 — the failed-term control, op 231
    // pinned 160 at the same stamp; idx 1 failed nat 5x5 dec 3x7
    // img 9: 100 with ops 214/225/233 pinned 100/100/100 and
    // op 237 pinned 84; restamp failed img 0 nat 9x1 dec 2x3:
    // 36 in full with op 225 falling to 0 and op 214 pinned 36 —
    // the img_id separation, inverted (NO img_id term here);
    // restamp failed img 4 nat 0x5 dec 3x7: 0 with op 214
    // charging a zero term and op 239 pinned 84 — the nat
    // separation, BOTH nat terms pinned by the nat 5x0 restamp
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 100 in
    // full with op 233 falling to 0 and op 225 pinned 100 — the
    // dec separation, inverted (NO dec-nonzero terms here), BOTH
    // dec terms pinned by the dec 3x0 restamp likewise; idx 0
    // restamp failed: 900 with op 233 pinned 800 (idx 1 at
    // dec_h 0 still weighing its natural bytes here in full),
    // op 214 pinned 900, op 240 pinned 160; chrome failed
    // nat 4x4 dec 2x6: 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-240 keep exact semantics
    // (ops 214/217/225/233/237 keep their gates — pinned, with
    // the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 241 { return failed_natural_natural_image_bytes(eng); }
    // Batch 120 (#206): the per-document FAILED-with-img_id
    // NATURAL-gated NATURAL-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 242 answers the sum of nat_w*nat_h*4 over records
    // passing the exact `failed_image_count` gate op 211 counts
    // by (`failed != 0`) carrying a nonzero `img_id` whose
    // natural dims are BOTH nonzero — NO dec-nonzero terms: the
    // natural-charge twin of `failed_id_natural_decoded_image_bytes`
    // op 240 (batch 118) on the same FI+nat gate, exactly as
    // `failed_natural_natural_image_bytes` op 241 twins
    // `failed_natural_decoded_image_bytes` op 237 inside the
    // failed family. Until op 242 a host auditing a failed decode
    // could weigh the failed-with-img_id records at natural dims
    // (op 225 — NO nat-nonzero terms: a record at nat_w 0 charges
    // a zero term there while falling here), weigh the failed
    // records standing natural at natural dims (op 241 — NO
    // img_id term: a failed record at img_id 0 weighs its natural
    // bytes there in full at 36 while falling here), weigh the
    // failed-with-img_id records standing natural at decoded dims
    // (op 240 — the decoded charge: the same records weigh 84
    // there while weighing 100 here), weigh the failed-with-img_id
    // both-dims records at natural dims (op 228 — dec-nonzero
    // terms additionally: a failed record at dec_w 0 drops out of
    // op 228 while weighing its natural bytes here in full) and
    // count the failed-with-img_id natural records (op 226) yet
    // never how many NATURAL bytes the failed-with-img_id records
    // standing natural weigh under the failed-with-img_id gate
    // plus the natural terms alone, because op 225 demands no
    // nat-nonzero terms, op 241 demands no img_id term, op 240
    // charges decoded dims instead, and op 228 additionally
    // demands both decoded dims nonzero. The read is PURE (never
    // a decode, restamp, format, or dirty stamp — op 242 sums the
    // standing `failed`/`img_id`/`nat_w`/`nat_h`/`dec_w`/`dec_h`
    // words exactly as ops 117/112/113/114/115/116 report them;
    // probe-verified, docs/evidence/issue-206/raw/probe-batch120.c/.log):
    // on a live document a failed-with-img_id record stamped with
    // nonzero natural dims weighs its natural bytes under ops
    // 225/241 AND op 242 (the pinned overlap, here weighed at
    // failed-with-img_id natural-gated natural dims for the first
    // time), while a failed record at `img_id` 0 falls OUT of
    // op 242 while op 241 stands in full (the img_id separation
    // pinned below), a failed record at `nat_w` 0 falls OUT of
    // op 242 while op 225 stands (charging a zero term) (the nat
    // separation pinned below), and a failed record at `dec_w` 0
    // still weighs its natural bytes here in full while falling
    // out of op 228 (the dec separation pinned below). Lifecycle
    // (probe-verified): a fresh load stands at 0 (records
    // unfailed); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 242 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7: 0
    // with op 225 pinned 0 — the failed-term control, op 231
    // pinned 160 at the same stamp; idx 1 failed nat 5x5 dec 3x7
    // img 9: 100 with ops 225/241 pinned 100/100 and op 240 pinned
    // 84; restamp failed img 0 nat 9x1 dec 2x3: 0 with op 241
    // pinned 36 and op 225 at 0 — the img_id separation; restamp
    // failed img 4 nat 0x5 dec 3x7: 0 with op 225 charging a zero
    // term, op 214 at 0 and op 239 pinned 84 — the nat separation,
    // BOTH nat terms pinned by the nat 5x0 restamp likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 100 in full with
    // op 228 falling to 0 and op 225 pinned 100 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 900 with op 228 pinned 800
    // (idx 1 at dec_h 0 still weighing its natural bytes here in
    // full), op 225 pinned 900, op 240 pinned 160; chrome failed
    // nat 4x4 dec 2x6: 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document. Ops 0-241 keep exact semantics
    // (ops 225/226/228/240/241 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 242 { return failed_id_natural_natural_image_bytes(eng); }
    // Batch 121 (#206): the per-document WITH-img_id image
    // RECORD COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 243 answers
    // the count of records carrying a nonzero `img_id` — NO
    // failed term, NO nat-nonzero terms, NO dec-nonzero
    // terms: the identity-gate parent of
    // `adopted_image_count` op 209 (batch 90 — nat terms
    // added) and `failed_id_image_count` op 222 (batch 100
    // — the failed term added), exactly as
    // `failed_image_count` op 211 is the failed-gate parent
    // of the failed family. Until op 243 a host auditing
    // image adoption could count the adopted records
    // (op 209 — nat-nonzero terms: a record at nat_w 0
    // still carries its img_id here while falling out of
    // op 209), count the failed records (op 211 — the
    // failed term: a failed record at img_id 0 counts
    // there while falling here), count the
    // failed-with-img_id records (op 222 — ALSO the failed
    // term: an adopted not-failed record counts here at
    // once while op 222 stands at 0 — the failed
    // separation, inverted), count the
    // failed-with-img_id decoded records (op 223) and
    // count the failed-with-img_id natural records
    // (op 226) yet never how many records carry a nonzero
    // `img_id` under no other gate term, because op 209
    // additionally demands both natural dims nonzero,
    // op 211 counts the failed term instead, and op 222
    // demands the failed term too. The read is PURE (never
    // a decode, restamp, format, or dirty stamp — op 243
    // sums the standing `img_id` word exactly as op 112
    // reports it; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch121.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` counts under ops 209 AND op 243
    // (the pinned overlap, here counted at the img_id-only
    // gate for the first time), while a failed record at
    // `img_id` 0 falls OUT of op 243 while op 211 stands
    // in full (the img_id separation pinned below), a
    // failed record at `nat_w` 0 still counts here while
    // falling out of op 209 (the nat separation pinned
    // below), and a record at `dec_w` 0 still counts here
    // while falling out of op 213 (the dec separation
    // pinned below). Lifecycle (probe-verified): a fresh
    // load stands at 0 (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 243 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7: 1
    // with op 209 pinned 1 and op 211/222 pinned 0/0 — the
    // failed separation, inverted; idx 1 failed nat 5x5
    // dec 3x7 img 9: 2 with op 209 pinned 2 and op 222
    // pinned 1; restamp failed img 0 nat 9x1 dec 2x3: 1
    // (idx 1 falls at img_id 0, the adopted idx 0 stands)
    // with op 211 pinned 1 and op 209 pinned 1 — the
    // img_id separation; restamp failed img 4 nat 0x5
    // dec 3x7: 2 in full with op 218 pinned 0 and op 222
    // pinned 1 — the nat separation, BOTH nat terms pinned
    // by the nat 5x0 restamp likewise; restamp failed img 4
    // nat 5x5 dec 0x9: 2 in full with op 213 pinned 1 —
    // the dec separation, BOTH dec terms pinned by the
    // dec 3x0 restamp likewise; idx 0 restamp failed: 2
    // (the failed toggle moves nothing here) with op 211
    // pinned 2 and op 222 pinned 2; chrome failed nat 4x4
    // dec 2x6: 1; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-242 keep exact semantics (ops 209/211/213/218/222
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 243 { return id_image_count(eng); }
    // Batch 122 (#206): the per-document WITH-img_id
    // NATURAL-image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 244
    // answers the RGBA8 natural-pixel sum (nat_w*nat_h*4)
    // over the records carrying a nonzero `img_id` — NO
    // failed term, NO nat-nonzero terms, NO dec-nonzero
    // terms: the identity-gate parent of
    // `adopted_image_bytes` op 194 (batch 90 — nat terms
    // added) and `failed_id_natural_image_bytes` op 225
    // (batch 103 — the failed term added), exactly as
    // `failed_image_natural_bytes` op 214 is the
    // failed-gate parent of the failed family. Until op 244
    // a host auditing image adoption could weigh the
    // adopted records (op 194 — nat-nonzero terms: a record
    // at nat_w 0 charges a zero term here while falling
    // out of op 194), count the with-img_id records
    // (op 243 — the count twin: the same stamps count 2
    // there while weighing 900 here), weigh the
    // failed-with-img_id records (op 225 — ALSO the failed
    // term: an adopted not-failed record weighs here at
    // once at 800 while op 225 stands at 0 — the failed
    // separation, inverted) and weigh the failed records
    // at natural dims (op 214 — the failed term, NO img_id
    // term: a failed record at img_id 0 weighs 36 there
    // while falling here) yet never how many natural bytes
    // the records carrying a nonzero `img_id` weigh under
    // no other gate term, because op 194 additionally
    // demands both natural dims nonzero, op 243 counts
    // records instead, and op 225 demands the failed term
    // too. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 244 sums nat_w*nat_h*4
    // over the standing `img_id` word exactly as op 112
    // reports it; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch122.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` weighs under ops 194 AND op 244
    // (the pinned overlap, here weighed at the img_id-only
    // gate for the first time), while a failed record at
    // `img_id` 0 falls OUT of op 244 while op 214 stands
    // in full (the img_id separation pinned below), a
    // failed record at `nat_w` 0 charges a zero term here
    // while falling out of op 194 (the nat separation
    // pinned below), and a record at `dec_w` 0 still
    // weighs its natural bytes here in full while falling
    // out of op 228 (the dec separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 244 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 with op 194 pinned 800 and op 211/222 pinned
    // 0/0 — the failed separation, inverted; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 900 with op 194 pinned 900
    // and op 222 pinned 1; restamp failed img 0 nat 9x1
    // dec 2x3: 800 (idx 1 falls at img_id 0, the adopted
    // idx 0 stands at 800) with op 214 pinned 36, op 241
    // pinned 36 and op 194 pinned 800 — the img_id
    // separation; restamp failed img 4 nat 0x5 dec 3x7:
    // 800 in full (idx 1 charges a zero term) with op 225
    // pinned 0 and op 218 pinned 0 — the nat separation,
    // BOTH nat terms pinned by the nat 5x0 restamp
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 900
    // in full with op 228 pinned 0 and op 225 pinned 100
    // — the dec separation, BOTH dec terms pinned by the
    // dec 3x0 restamp likewise; idx 0 restamp failed: 900
    // (the failed toggle moves nothing here) with op 211
    // pinned 2 and op 222 pinned 2; chrome failed nat 4x4
    // dec 2x6: 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-243 keep exact semantics (ops 194/214/225/228
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 244 { return id_natural_image_bytes(eng); }
    // Batch 123 (#206): the per-document WITH-img_id
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 245
    // answers the RGBA8 decoded-pixel sum (dec_w*dec_h*4)
    // over the records carrying a nonzero `img_id` — NO
    // failed term, NO nat-nonzero terms, NO dec-nonzero
    // terms: the identity-gate parent of
    // `decoded_image_bytes` op 212 (batch 92 — nat terms
    // added) and `failed_id_decoded_image_bytes` op 224
    // (batch 102 — the failed term added), exactly as
    // `failed_image_decoded_bytes` op 215 is the
    // failed-gate parent of the failed family and op 244
    // is the natural twin on this gate. Until op 245 a host
    // auditing image adoption could weigh the adopted
    // records at decoded dims (op 212 — nat-nonzero terms:
    // a record at nat_w 0 still carries its decoded pixels
    // here while falling out of op 212), count the
    // with-img_id records (op 243 — the count twin: the
    // same stamps count 2 there while weighing 244 here),
    // weigh the with-img_id records at natural dims
    // (op 244 — the natural charge: the same stamps weigh
    // 900 there while weighing 244 here — the charge
    // separation), weigh the failed-with-img_id records
    // at decoded dims (op 224 — ALSO the failed term: an
    // adopted not-failed record weighs here at once at
    // 160 while op 224 stands at 0 — the failed
    // separation, inverted) and weigh the failed records
    // at decoded dims (op 215 — the failed term, NO
    // img_id term: a failed record at img_id 0 weighs 24
    // there while falling here) yet never how many
    // decoded bytes the records carrying a nonzero
    // `img_id` weigh under no other gate term, because
    // op 212 additionally demands both natural dims
    // nonzero, op 243 counts records instead, op 244
    // charges natural dims, and op 224 demands the failed
    // term too. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 245 sums dec_w*dec_h*4
    // over the standing `img_id` word exactly as op 112
    // reports it; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch123.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` weighs under ops 212 AND op 245
    // (the pinned overlap, here weighed at the img_id-only
    // gate for the first time), while a failed record at
    // `img_id` 0 falls OUT of op 245 while op 215 stands
    // in full (the img_id separation pinned below), a
    // failed record at `nat_w` 0 still weighs its decoded
    // bytes here in full while falling out of op 212 (the
    // nat separation pinned below), and a record at
    // `dec_w` 0 charges a zero term here while falling
    // out of op 229 (the dec separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 245 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 160 with op 212 pinned 160 and op 211/224 pinned
    // 0/0 — the failed separation, inverted; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 244 with op 212 pinned 244
    // and op 222 pinned 1; restamp failed img 0 nat 9x1
    // dec 2x3: 160 (idx 1 falls at img_id 0, the adopted
    // idx 0 stands at 160) with op 215 pinned 24 and
    // op 212 pinned 160 — the img_id separation; restamp
    // failed img 4 nat 0x5 dec 3x7: 244 in full with
    // op 212 pinned 160 and op 221 pinned 0 — the nat
    // separation, BOTH nat terms pinned by the nat 5x0
    // restamp likewise with op 224 pinned 84; restamp
    // failed img 4 nat 5x5 dec 0x9: 160 (idx 1 charges a
    // zero term) with op 229 pinned 0 and op 224 pinned
    // 0 — the dec separation, BOTH dec terms pinned by
    // the dec 3x0 restamp likewise with op 244 pinned
    // 900; idx 0 restamp failed: 160 (the failed toggle
    // moves nothing here) with op 211 pinned 2 and
    // op 222 pinned 2; chrome failed nat 4x4 dec 2x6:
    // 48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-244 keep exact semantics (ops 212/215/224/229
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 245 { return id_decoded_image_bytes(eng); }
    // Batch 124 (#206): the per-document WITH-img_id
    // DECODED-image COUNT, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 246
    // counts the records carrying a nonzero `img_id` at BOTH
    // decoded dims — NO failed term, NO nat-nonzero terms:
    // the decoded-dims count twin of `id_decoded_image_bytes`
    // op 245 (batch 123 — the img_id-only gate counting the
    // same stamps at 2 records while op 246 counts 1 at a
    // dec_w 0 stamp — the dec separation), exactly as
    // `failed_id_decoded_image_count` op 223 twins
    // `failed_image_decoded_bytes` op 215 on the failed gate.
    // Until op 246 a host auditing image adoption could
    // count the with-img_id records (op 243 — NO decoded-dims
    // terms: a record at dec_w 0 still counts there while
    // falling here), count the adopted records at both dims
    // (op 213 — nat-nonzero terms TOO: a record at nat_w 0
    // still counts here while falling out of op 213), count
    // the failed decoded-with-img_id records (op 223 — the
    // failed term TOO: an adopted not-failed record counts
    // here at once while op 223 stands at 0 — the failed
    // separation, inverted), count the failed decoded
    // records (op 216 — the failed term, NO img_id term: a
    // failed record at img_id 0 counts there while falling
    // here) and weigh the with-img_id records at decoded
    // dims (op 245 — bytes instead of records: the same
    // stamps weigh 160 there while counting 1 here — the
    // charge separation) yet never how many records carry a
    // nonzero `img_id` at both decoded dims under no other
    // gate term, because op 243 demands no decoded dims,
    // op 213 additionally demands both natural dims nonzero,
    // op 223 demands the failed term too, and op 245 weighs
    // bytes on the img_id-only gate. The read is PURE
    // (never a decode, restamp, format, or dirty stamp —
    // op 246 counts dec_w/dec_h over the standing `img_id`
    // word exactly as op 112 reports it; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch124.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` at decoded dims counts under
    // ops 213 AND op 246 (the pinned overlap, here counted
    // at the img_id+dec gate for the first time), while a
    // failed record at `img_id` 0 falls OUT of op 246 while
    // op 216 stands in full (the img_id separation pinned
    // below), a failed record at `nat_w` 0 still counts
    // here in full while falling out of op 213 (the nat
    // separation pinned below), and a record at `dec_w` 0
    // falls OUT of op 246 while op 243 stands at 2 (the dec
    // separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 246 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 1 with op 213 pinned 1 and op 211/223 pinned 0/0 —
    // the failed separation, inverted; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 2 with op 213 pinned 2
    // and op 223 pinned 1; restamp failed img 0 nat 9x1
    // dec 2x3: 1 (idx 1 falls at img_id 0, the adopted
    // idx 0 stands at dec 5x8) with op 216 pinned 1 and
    // op 223 pinned 0 — the img_id separation; restamp
    // failed img 4 nat 0x5 dec 3x7: 2 in full with
    // op 213 pinned 1 and op 223 pinned 1 — the nat
    // separation, BOTH nat terms pinned by the nat 5x0
    // restamp likewise with op 213 pinned 1; restamp
    // failed img 4 nat 5x5 dec 0x9: 1 (idx 1 falls at
    // dec_w 0) with op 223 pinned 0 and op 243 pinned 2 —
    // the dec separation, BOTH dec terms pinned by
    // the dec 3x0 restamp likewise with op 216 pinned 0;
    // idx 0 restamp failed: 1 (the failed toggle moves
    // nothing here; idx 0 counts at dec 5x8, idx 1 falls at dec_h 0) with op 211
    // pinned 2 and op 223 pinned 1 and op 213 pinned 1;
    // chrome failed nat 4x4 dec 2x6: 1; out-of-range
    // stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-245 keep exact semantics (ops 213/216/223/243
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 246 { return id_decoded_image_count(eng); }
    // Batch 125 (#206): the per-document WITH-img_id
    // DECODED-gated NATURAL-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 247 answers the RGBA8 natural-pixel
    // sum (nat_w*nat_h*4) over the records carrying a
    // nonzero `img_id` at BOTH decoded dims — NO failed
    // term, NO nat-nonzero terms: the natural-bytes twin
    // of `id_decoded_image_count` op 246 (batch 124 — the
    // same stamps count 1 there while weighing 800 here —
    // the charge separation), exactly as
    // `failed_id_decoded_natural_image_bytes` op 238 twins
    // `failed_decoded_natural_image_bytes` op 235 on the
    // img_id term inside the failed family. Until op 247 a
    // host auditing image adoption could weigh the
    // with-img_id records at natural dims under the
    // img_id-only gate (op 244 — NO decoded-dims terms: a
    // record at dec_w 0 still weighs 900 there while
    // falling here — the dec separation), weigh the
    // failed decoded records at natural dims (op 235 — the
    // failed term, NO img_id term: a failed record at
    // img_id 0 charges 36 there while falling here — the
    // img_id separation), weigh the adopted records at
    // both dims (op 230 — nat-nonzero terms TOO: a record
    // at nat_w 0 charges here at a zero term while falling
    // out of op 230 — the nat separation), weigh the
    // failed-with-img_id decoded records at natural dims
    // (op 238 — the failed term TOO: an adopted not-failed
    // record weighs here at once at 800 while op 238 stands
    // at 0 — the failed separation, inverted) and count
    // the img_id+dec records (op 246 — bytes instead of
    // records: the same stamps count 1 there while weighing
    // 800 here — the charge separation) yet never how many
    // natural bytes the records carrying a nonzero
    // `img_id` at both decoded dims weigh under no other
    // gate term, because op 244 demands no decoded dims,
    // op 235 demands the failed term and no img_id term,
    // op 230 additionally demands both natural dims
    // nonzero, op 238 demands the failed term too, and op
    // 246 counts records instead of weighing bytes. The
    // read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 247 sums nat_w*nat_h*4 over the
    // standing `img_id`/`dec_w`/`dec_h` words exactly as
    // ops 112/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch125.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` at decoded dims weighs under
    // ops 230 AND op 247 (the pinned overlap, here weighed
    // at the img_id+dec gate charging natural bytes for
    // the first time), while a failed record at `img_id` 0
    // falls OUT of op 247 while op 235 stands in full (the
    // img_id separation pinned below), a failed record at
    // `nat_w` 0 charges here at a zero term while falling
    // out of op 230 (the nat separation pinned below), and
    // a record at `dec_w` 0 falls OUT of op 247 while op
    // 244 stands at 900 (the dec separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 247 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 with op 230 pinned 800 and op 211/238 pinned 0/0
    // — the failed separation, inverted; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 900 with op 230 pinned 900
    // and op 238 pinned 100; restamp failed img 0 nat 9x1
    // dec 2x3: 800 (idx 1 falls at img_id 0, the adopted
    // idx 0 stands) with op 235 pinned 36, op 238 pinned 0
    // and op 230 pinned 800 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 800 (idx 1
    // charges a zero term) with op 230 pinned 800 and op
    // 238 pinned 0 — the nat separation, BOTH nat terms
    // pinned by the nat 5x0 restamp likewise with op 246
    // pinned 2; restamp failed img 4 nat 5x5 dec 0x9: 800
    // (idx 1 falls at dec_w 0) with op 244 pinned 900 and
    // op 238 pinned 0 — the dec separation, BOTH dec terms
    // pinned by the dec 3x0 restamp likewise with op 213
    // pinned 1 and op 245 pinned 160; idx 0 restamp failed:
    // 800 (the failed toggle moves nothing here; idx 0
    // weighs at nat 20x10, idx 1 falls at dec_h 0) with op
    // 211 pinned 2, op 222 pinned 2, op 238 pinned 800 and
    // op 213 pinned 1; chrome failed nat 4x4 dec 2x6: 64;
    // out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-246 keep exact semantics (ops 230/235/238/244/246
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 247 { return id_decoded_natural_image_bytes(eng); }
    // Batch 126 (#206): the per-document WITH-img_id
    // DECODED-gated DECODED-image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 248 answers the RGBA8 decoded-pixel
    // sum (dec_w*dec_h*4) over the records carrying a
    // nonzero `img_id` at BOTH decoded dims — NO failed
    // term, NO nat-nonzero terms: the decoded-bytes twin
    // of `id_decoded_natural_image_bytes` op 247 (batch 125
    // — the same gate charging natural bytes: the same
    // stamps weigh 800 there while weighing 160 here — the
    // charge separation), exactly as
    // `id_decoded_image_bytes` op 245 twins
    // `id_natural_image_bytes` op 244 on the charge inside
    // the img_id-only family. Until op 248 a host auditing
    // image adoption could weigh the with-img_id records at
    // decoded dims under the img_id-only gate (op 245 — NO
    // decoded-dims terms: a record at dec_w 0 charges a zero
    // term there while falling here — the dec-gate
    // separation), weigh the failed decoded records at
    // decoded dims (op 236 — the failed term, NO img_id
    // term: a failed record at img_id 0 charges 24 there
    // while falling here — the img_id separation), weigh the
    // adopted records at both dims (op 231 — nat-nonzero
    // terms TOO: a record at nat_w 0 still weighs its decoded
    // bytes here in full while falling out of op 231 — the
    // nat separation), weigh the failed-with-img_id decoded
    // records at decoded dims (op 239 — the failed term TOO:
    // an adopted not-failed record weighs here at once at
    // 160 while op 239 stands at 0 — the failed separation,
    // inverted), weigh the with-img_id records at natural
    // dims on this gate (op 247 — the natural charge: the
    // same stamps weigh 800 there while weighing 160 here —
    // the charge separation) and count the img_id+dec
    // records (op 246 — bytes instead of records: the same
    // stamps count 1 there while weighing 160 here — the
    // count separation) yet never how many decoded bytes the
    // records carrying a nonzero `img_id` at both decoded
    // dims weigh under no other gate term, because op 245
    // demands no decoded dims, op 236 demands the failed
    // term and no img_id term, op 231 additionally demands
    // both natural dims nonzero, op 239 demands the failed
    // term too, op 247 charges natural dims on this gate,
    // and op 246 counts records instead of weighing bytes.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 248 sums dec_w*dec_h*4 over the
    // standing `img_id`/`dec_w`/`dec_h` words exactly as
    // ops 112/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch126.c/.log):
    // on a live document an adopted not-failed record
    // carrying an `img_id` at decoded dims weighs under
    // ops 231 AND op 248 (the pinned overlap, here weighed
    // at the img_id+dec gate charging decoded bytes for the
    // first time), while a failed record at `img_id` 0
    // falls OUT of op 248 while op 236 stands in full (the
    // img_id separation pinned below), a failed record at
    // `nat_w` 0 still weighs its decoded bytes here in full
    // while falling out of op 231 (the nat separation pinned
    // below), and a record at `dec_w` 0 falls OUT of op 248
    // while op 245 charges a zero term there (the dec-gate
    // separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unadopted); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 248 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 160 with op 231 pinned 160 and op 211/239 pinned 0/0
    // — the failed separation, inverted — and op 247 pinned
    // 800, the charge separation; idx 1 failed nat 5x5
    // dec 3x7 img 9: 244 with op 231 pinned 244 and op 239
    // pinned 84; restamp failed img 0 nat 9x1 dec 2x3: 160
    // (idx 1 falls at img_id 0, the adopted idx 0 stands)
    // with op 236 pinned 24, op 239 pinned 0 and op 231
    // pinned 160 — the img_id separation; restamp failed
    // img 4 nat 0x5 dec 3x7: 244 in full (idx 1 weighs its
    // decoded bytes here) with op 231 pinned 160 and op
    // 239 pinned 84 — the nat separation, BOTH nat terms
    // pinned by the nat 5x0 restamp likewise with op 246
    // pinned 2; restamp failed img 4 nat 5x5 dec 0x9: 160
    // (idx 1 falls at dec_w 0) with op 245 pinned 160 (zero
    // term there) and op 239 pinned 0 — the dec-gate
    // separation, BOTH dec terms pinned by the dec 3x0
    // restamp likewise with op 213 pinned 1 and op 247
    // pinned 800; idx 0 restamp failed: 160 (the failed
    // toggle moves nothing here; idx 0 weighs at dec 5x8,
    // idx 1 falls at dec_h 0) with op 211 pinned 2, op 222
    // pinned 2, op 239 pinned 160 and op 213 pinned 1;
    // chrome failed nat 4x4 dec 2x6: 48; out-of-range
    // stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-247 keep exact semantics (ops 231/236/239/245/247
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 248 { return id_decoded_decoded_image_bytes(eng); }
    // Batch 127 (#206): the per-document TOTAL natural-image
    // BYTES, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 249 answers the RGBA8
    // natural-pixel sum (nat_w*nat_h*4) over EVERY record —
    // NO failed term, NO img_id term, NO nat-nonzero terms,
    // NO dec-nonzero terms: the natural-bytes twin of op 5's
    // ungated record count (`images.len`), exactly as
    // `failed_image_natural_bytes` op 214 twins
    // `adopted_image_bytes` op 194 on the failed term. Until
    // op 249 a host auditing image adoption could weigh the
    // adopted records at natural dims (op 194 — the img_id
    // and nat-nonzero terms: a failed record at img_id 0
    // standing here in full at 836 falls OUT of op 194 to
    // 800 — the img_id separation), weigh the
    // with-img_id records at natural dims (op 244 — the
    // img_id term: the same img_id-0 record weighs 36 here
    // while op 244 stands at 800 — the img_id separation),
    // weigh the failed records at natural dims (op 214 — the
    // failed term: an adopted not-failed record weighs here
    // at once at 800 while op 214 stands at 0 — the failed
    // separation, inverted), weigh the failed natural-gated
    // records at natural dims (op 241 — the failed and nat
    // terms TOO: a not-failed record stands here at 800
    // while op 241 stands at 0, and a record at nat_w 0
    // charges a zero term under both — the failed+nat
    // separation), weigh the with-img_id decoded-gated
    // records at natural dims (op 247 — the img_id and dec
    // terms: a record at dec_w 0 still weighs its natural
    // bytes here in full at 900 while falling out of op 247
    // to 800 — the dec separation) and weigh the with-img_id
    // decoded-gated records at decoded dims (op 248 — the
    // charge: the idx 0 stamp weighs 800 here while weighing
    // 160 there — the charge separation) yet never how many
    // natural bytes ALL records weigh under no gate term,
    // because op 194 demands an img_id and both natural
    // dims, op 244 demands an img_id, op 214 demands the
    // failed term, op 241 demands the failed term and both
    // natural dims, op 247 demands an img_id and both decoded
    // dims, and op 248 charges decoded dims on the
    // img_id+dec gate. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 249 sums
    // nat_w*nat_h*4 over every standing record exactly as
    // ops 113/114 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch127.c/.log):
    // on a live document an adopted not-failed record
    // weighs under ops 194/244 AND op 249 (the pinned
    // overlap, here weighed with no gate term for the first
    // time), while a failed record at `img_id` 0 still
    // weighs its natural bytes here in full (836 total)
    // while falling out of ops 194/244 (the img_id
    // separation pinned below), and a record at `dec_w` 0
    // still weighs its natural bytes here in full (900)
    // while falling out of op 247 (the dec separation
    // pinned below). Lifecycle (probe-verified): a fresh
    // load stands at 0 (records unstamped at zero dims); a
    // routed `hokka_image_set_meta_decoded` stamp (image op
    // 4) moves op 249 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 with op 194/244 pinned 800/800 and op 211/214
    // pinned 0/0 — the failed separation, inverted — and op
    // 248 pinned 160, the charge separation; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 900 with op 194/244 pinned
    // 900/900; restamp failed img 0 nat 9x1 dec 2x3: 836
    // (idx 1 still weighs its 36 natural bytes here) with
    // op 194/244 pinned 800/800 and op 241 pinned 36 — the
    // img_id separation; restamp failed img 4 nat 0x5 dec
    // 3x7: 800 (idx 1 charges a zero term here) with op
    // 194/244 pinned 800/800 — the nat separation rides the
    // product, BOTH nat terms pinned by the nat 5x0 restamp
    // likewise; restamp failed img 4 nat 5x5 dec 0x9: 900
    // in full with op 194/244 pinned 900/900 and op 247
    // pinned 800 — the dec separation, BOTH dec terms pinned
    // by the dec 3x0 restamp likewise; idx 0 restamp failed:
    // 900 (the failed toggle moves nothing here; both
    // records weigh natural bytes 800+100) with op 211
    // pinned 2 and op 214 pinned 900 and op 247 pinned 800;
    // chrome failed nat 4x4 dec 2x6: 64; out-of-range
    // stamps move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in
    // that document. Ops 0-248 keep exact semantics (ops
    // 194/214/241/244/247/248 keep their gates — pinned,
    // with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 249 { return total_natural_image_bytes(eng); }
    // Batch 128 (#206): the per-document TOTAL decoded-image
    // BYTES, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 250 answers the RGBA8
    // decoded-pixel sum (dec_w*dec_h*4) over EVERY record — NO
    // failed term, NO img_id term, NO nat-nonzero terms, NO
    // dec-nonzero terms: the decoded-bytes twin of op 249's
    // ungated natural total, exactly as
    // `id_decoded_image_bytes` op 245 twins
    // `decoded_image_bytes` op 212 on the charge inside the
    // img_id-only family. Until op 250 a host auditing image
    // adoption could weigh the adopted records at decoded dims
    // (op 212 — the img_id and nat-nonzero terms: a failed
    // record at img_id 0 standing here in full at 184 falls OUT
    // of op 212 to 160 — the img_id separation), weigh the
    // with-img_id records at decoded dims (op 245 — the img_id
    // term: the same img_id-0 record weighs 24 here while op 245
    // stands at 160 — the img_id separation), weigh the failed
    // records at decoded dims (op 215 — the failed term: an
    // adopted not-failed record weighs here at once at 160 while
    // op 215 stands at 0 — the failed separation, inverted),
    // weigh the adopted both-dims records at decoded dims
    // (op 231 — the img_id, nat-nonzero AND dec-nonzero terms
    // TOO: a record at nat_w 0 stands here in full at 244 while
    // falling out of op 231 to 160 — the nat separation), weigh
    // the with-img_id decoded-gated records at decoded dims
    // (op 248 — the img_id and dec-nonzero terms: an img_id-0
    // record weighs 24 here while op 248 stands at 160 — the
    // img_id separation; a record at dec_w 0 charges a zero term
    // under both), and weigh ALL records at natural dims
    // (op 249 — the charge: the idx 0 stamp weighs 160 here
    // while weighing 800 there — the charge separation) yet
    // never how many decoded bytes ALL records weigh under no
    // gate term, because op 212 demands an img_id and both
    // natural dims, op 245 demands an img_id, op 215 demands
    // the failed term, op 231 demands an img_id and both
    // natural and decoded dims, op 248 demands an img_id and
    // both decoded dims, and op 249 charges natural dims. The
    // read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 250 sums dec_w*dec_h*4 over every standing
    // record exactly as ops 115/116 report them;
    // probe-verified,
    // docs/evidence/issue-206/raw/probe-batch128.c/.log):
    // on a live document an adopted not-failed record weighs
    // under ops 212/231/245/248 AND op 250 (the pinned overlap,
    // here weighed with no gate term for the first time), while
    // a failed record at `img_id` 0 still weighs its decoded
    // bytes here in full (184 total) while falling out of ops
    // 212/245/248 (the img_id separation pinned below), and a
    // record at `nat_w` 0 still weighs its decoded bytes here
    // in full (244) while falling out of ops 212/231 (the nat
    // separation pinned below). Lifecycle (probe-verified): a
    // fresh load stands at 0 (records unstamped at zero dims); a
    // routed `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 250 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 160 with ops
    // 212/231/245/248 pinned 160/160/160/160 and op 211/215
    // pinned 0/0 — the failed separation, inverted — and op 249
    // pinned 800, the charge separation; idx 1 failed nat 5x5
    // dec 3x7 img 9: 244 with ops 212/245/248 pinned 244; restamp
    // failed img 0 nat 9x1 dec 2x3: 184 (idx 1 still weighs its
    // 24 decoded bytes here) with ops 212/245/248 pinned
    // 160/160/160 and op 236 pinned 24 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 244 in full (both
    // records weigh decoded bytes 160+84 here) with op 231
    // pinned 160 — the nat separation, BOTH nat terms pinned by
    // the nat 5x0 restamp likewise; restamp failed img 4 nat 5x5
    // dec 0x9: 160 (idx 1 charges a zero decoded term here) with
    // op 249 pinned 900 — the charge separation, BOTH dec terms
    // pinned by the dec 3x0 restamp likewise; idx 0 restamp
    // failed: 160 (the failed toggle moves nothing here; idx 0
    // weighs decoded bytes 160, idx 1 charges a zero decoded
    // term behind dec_h 0) with op 211 pinned 2, op 215 pinned
    // 160 and op 249 pinned 900; chrome failed nat 4x4 dec 2x6:
    // 48; out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in that
    // document. Ops 0-249 keep exact semantics (ops
    // 212/215/231/245/248/249 keep their gates — pinned, with
    // the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 250 { return total_decoded_image_bytes(eng); }
    // Batch 129 (#206): the per-document TOTAL decoded-image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 251 answers the count of
    // records at nonzero decoded dims (dec_w/dec_h nonzero)
    // over EVERY record — NO failed term, NO img_id term, NO
    // nat-nonzero terms: the count twin of op 250's ungated
    // decoded total, exactly as `id_decoded_image_count` op 246
    // twins `decoded_image_count` op 213 on the img_id term
    // inside the decoded family. Until op 251 a host auditing
    // image adoption could count the adopted decoded records
    // (op 213 — the img_id and nat-nonzero terms: a failed
    // record at img_id 0 counting here at 2 falls OUT of op 213
    // to 1 — the img_id separation; a record at nat_w 0 counting
    // here at 2 falls out of op 213 to 1 — the nat separation),
    // count the failed decoded records (op 216 — the failed
    // term: an adopted not-failed record counts here at once
    // at 1 while op 216 stands at 0 — the failed separation,
    // inverted), count the with-img_id decoded records (op 246
    // — the img_id term: the same img_id-0 record counts 1 here
    // while op 246 stands at 1 total — the img_id separation),
    // and weigh ALL records at decoded dims (op 250 — the
    // charge: the idx 0 stamp counts 1 here while weighing 160
    // there — the count/charge separation) yet never how many
    // records stand at decoded dims under no gate term, because
    // op 213 demands an img_id and both natural dims, op 216
    // demands the failed term, op 246 demands an img_id, and
    // op 250 charges bytes instead of counting. The read is
    // PURE (never a decode, restamp, format, or dirty stamp —
    // op 251 counts dec-nonzero records exactly as ops 115/116
    // report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch129.c/.log):
    // on a live document an adopted not-failed record counts
    // under ops 213/246 AND op 251 (the pinned overlap, here
    // counted with no gate term for the first time), while a
    // failed record at `img_id` 0 still counts here (2 total)
    // while falling out of ops 213/246 (the img_id separation
    // pinned below), and a record at `nat_w` 0 still counts
    // here (2) while falling out of op 213 (the nat separation
    // pinned below). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unstamped at zero dims); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 251 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 with ops
    // 213/246 pinned 1/1 and op 211/216 pinned 0/0 — the failed
    // separation, inverted — and op 250 pinned 160, the
    // count/charge separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 2 with ops 213/246 pinned 2/2; restamp failed
    // img 0 nat 9x1 dec 2x3: 2 here with ops 213/246 pinned
    // 1/1 and op 216 pinned 1 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 2 here with op 213
    // pinned 1 and op 246 pinned 2 — the nat separation, BOTH
    // nat terms pinned by the nat 5x0 restamp likewise;
    // restamp failed img 4 nat 5x5 dec 0x9: 1 (idx 1 drops
    // here by the dec terms themselves; the adopted idx 0
    // stands) with ops 213/246 pinned 1/1 and op 249 pinned
    // 900 — the charge separation, BOTH dec terms pinned by
    // the dec 3x0 restamp likewise; idx 0 restamp failed: 1
    // (the failed toggle moves nothing here; idx 0 counts at
    // dec 5x8, idx 1 drops behind dec_h 0) with op 211 pinned
    // 2 and op 246 pinned 1; chrome failed nat 4x4 dec 2x6: 1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in
    // that document. Ops 0-250 keep exact semantics (ops
    // 213/216/246/249/250 keep their gates — pinned, with the
    // legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 251 { return total_decoded_image_count(eng); }
    // Batch 130 (#206): the per-document TOTAL natural-image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 252 answers the count of
    // records at nonzero natural dims (nat_w/nat_h nonzero)
    // over EVERY record — NO failed term, NO img_id term, NO
    // dec-nonzero terms: the count twin of op 249's ungated
    // natural total, exactly as `total_decoded_image_count`
    // op 251 twins `total_decoded_image_bytes` op 250 on the
    // count inside the ungated family. Until op 252 a host
    // auditing image adoption could count the adopted natural
    // records (op 209 — the img_id term: a failed record at
    // img_id 0 counting here at 2 falls OUT of op 209 to 1 —
    // the img_id separation), count the failed natural records
    // (op 217 — the failed term: an adopted not-failed record
    // counts here at once at 1 while op 217 stands at 0 — the
    // failed separation, inverted), weigh ALL records at
    // natural dims (op 249 — the charge: the idx 0 stamp counts
    // 1 here while weighing 800 there — the count/charge
    // separation), and count ALL records at decoded dims
    // (op 251 — the twin gate: a record at dec_w 0 still counts
    // here at 2 while falling out of op 251 to 1 — the dec
    // separation; a record at nat_w 0 falls here to 1 while
    // op 251 stands at 2 — the twin separation) yet never how
    // many records stand at natural dims under no gate term,
    // because op 209 demands an img_id, op 217 demands the
    // failed term, op 249 charges bytes instead of counting,
    // and op 251 counts decoded dims instead of natural dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 252 counts nat-nonzero records exactly
    // as ops 113/114 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch130.c/.log):
    // on a live document an adopted not-failed record counts
    // under ops 209/243 AND op 252 (the pinned overlap, here
    // counted with no gate term for the first time), while a
    // failed record at `img_id` 0 still counts here (2 total)
    // while falling out of ops 209/243 (the img_id separation
    // pinned below), and a record at `dec_w` 0 still counts
    // here (2) while falling out of op 251 (the dec separation
    // pinned below). Lifecycle (probe-verified): a fresh load
    // stands at 0 (records unstamped at zero dims); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 252 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 with ops
    // 209/243 pinned 1/1 and op 211/217 pinned 0/0 — the failed
    // separation, inverted — and op 249 pinned 800, the
    // count/charge separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 2 with ops 209/243 pinned 2/2; restamp failed
    // img 0 nat 9x1 dec 2x3: 2 here with ops 209/243 pinned
    // 1/1 and op 217 pinned 1 — the img_id separation;
    // restamp failed img 4 nat 0x5 dec 3x7: 1 here by the nat
    // terms themselves (idx 1 drops; the adopted idx 0 stands)
    // with op 209 pinned 1, op 243 pinned 2 and op 251 pinned
    // 2 — the twin separation, BOTH nat terms pinned by the
    // nat 5x0 restamp likewise; restamp failed img 4 nat 5x5
    // dec 0x9: 2 here (idx 1 still counts — NO dec terms) with
    // ops 209/243 pinned 2/2 and op 251 pinned 1 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 2 (the failed toggle
    // moves nothing here; both records stand at nonzero
    // natural dims — idx 0 nat 20x10, idx 1 nat 5x5 behind
    // dec_h 0) with op 211 pinned 2 and op 251 pinned 1;
    // chrome failed nat 4x4 dec 2x6: 1; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops
    // 0-251 keep exact semantics (ops 209/217/243/249/251 keep
    // their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 252 { return total_natural_image_count(eng); }
    // Batch 131 (#206): the per-document TOTAL both-dims image
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 253 answers the count of
    // records at nonzero natural AND decoded dims (nat_w/nat_h/
    // dec_w/dec_h nonzero) over EVERY record — NO failed term,
    // NO img_id term: the both-dims count of the ungated family,
    // exactly as `total_natural_image_count` op 252 twins
    // `total_natural_image_bytes` op 249 on the count inside the
    // ungated family and `total_decoded_image_count` op 251
    // twins op 250, and as `decoded_image_count` op 213 /
    // `failed_id_nat_dec_image_count` op 227 gate their counts
    // on the both dims. Until op 253 a host auditing image
    // adoption could count the adopted both-dims records (op 213
    // — the img_id term: a failed record at img_id 0 counting
    // here at 2 falls OUT of op 213 to 1 — the img_id
    // separation), count the failed-with-img_id both-dims
    // records (op 227 — the failed and img_id terms: the same
    // img_id-0 record counts here at 2 while op 227 stands at
    // 0 — the img_id separation, inverted; an adopted
    // not-failed record counts here at once at 1 while op 227
    // stands at 0 — the failed separation, inverted), count ALL
    // records at decoded dims (op 251 — the nat terms: a record
    // at nat_w 0 still counts there at 2 while falling here to
    // 1 — the nat separation), count ALL records at natural dims
    // (op 252 — the dec terms: a record at dec_w 0 still counts
    // there at 2 while falling here to 1 — the dec separation),
    // and weigh ALL records at natural/decoded dims (ops
    // 249/250 — the charge: the idx 0 stamp counts 1 here while
    // weighing 800/160 there — the count/charge separation) yet
    // never how many records stand at BOTH dims under no gate
    // term, because op 213 demands an img_id, op 227 demands the
    // failed term and an img_id, op 251 drops the nat terms, op
    // 252 drops the dec terms, and ops 249/250 charge bytes
    // instead of counting. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 253 counts
    // both-dims-nonzero records exactly as ops 113/114/115/116
    // report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch131.c/.log):
    // on a live document an adopted not-failed record counts
    // under op 213 AND op 253 (the pinned overlap, here counted
    // with no gate term for the first time), while a failed
    // record at `img_id` 0 still counts here (2 total) while
    // falling out of ops 213/227 (the img_id separation pinned
    // below), a record at `nat_w` 0 falls here to 1 while op 251
    // still counts it at 2 (the nat separation pinned below),
    // and a record at `dec_w` 0 falls here to 1 while op 252
    // still counts it at 2 (the dec separation pinned below).
    // Lifecycle (probe-verified): a fresh load stands at 0
    // (records unstamped at zero dims); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 253 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 with op 213 pinned
    // 1 and op 211/227 pinned 0/0 — the failed separation,
    // inverted — and ops 251/252 pinned 1/1, the twin overlap;
    // idx 1 failed nat 5x5 dec 3x7 img 9: 2 with op 213 pinned
    // 2 and op 227 pinned 1; restamp failed img 0 nat 9x1
    // dec 2x3: 2 here with op 213 pinned 1 and op 227 pinned 0
    // — the img_id separation; restamp failed img 4 nat 0x5
    // dec 3x7: 1 here by the nat terms themselves (idx 1 drops;
    // the adopted idx 0 stands at both dims) with op 251 pinned
    // 2 and op 252 pinned 1 — the nat separation, BOTH nat
    // terms pinned by the nat 5x0 restamp likewise; restamp
    // failed img 4 nat 5x5 dec 0x9: 1 here by the dec terms
    // themselves (idx 1 drops; the adopted idx 0 stands at both
    // dims) with op 252 pinned 2 and op 251 pinned 1 — the dec
    // separation, BOTH dec terms pinned by the dec 3x0 restamp
    // likewise; idx 0 restamp failed: 1 (the failed toggle moves
    // nothing here; idx 0 counts at nat 20x10 dec 5x8, idx 1
    // drops behind dec_h 0) with op 211 pinned 2 and ops
    // 227/232 pinned 1/1; chrome failed nat 4x4 dec 2x6: 1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in that
    // document. Ops 0-252 keep exact semantics (ops
    // 213/227/232/249/250/251/252 keep their gates — pinned, with
    // the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 253 { return total_both_image_count(eng); }
    // Batch 132 (#206): the per-document TOTAL both-dims natural
    // image BYTES (RGBA8 per natural pixel), keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 254 answers the sum of nat_w*nat_h*4 over records at
    // nonzero natural AND decoded dims (nat_w/nat_h/dec_w/dec_h
    // nonzero) over EVERY record — NO failed term, NO img_id
    // term: the both-dims natural-bytes sum of the ungated
    // family, exactly as `total_both_image_count` op 253 twins
    // `total_natural_image_bytes` op 249 on the count inside the
    // ungated family and op 254 twins op 253 on the charge, and
    // as `adopted_nat_dec_natural_image_bytes` op 230 /
    // `failed_nat_dec_natural_image_bytes` op 233 charge natural
    // bytes on their both-dims gates. Until op 254 a host
    // auditing image adoption could weigh the adopted both-dims
    // records at natural dims (op 230 — the img_id term: a failed
    // record at img_id 0 weighing here at 836 total falls OUT
    // of op 230 to 800 — the img_id separation), weigh the
    // failed-with-img_id both-dims records at natural dims
    // (op 228 — the failed and img_id terms: an adopted
    // not-failed record weighs here at once at 800 while op 228
    // stands at 0 — the failed separation, inverted), weigh the
    // failed both-dims records at natural dims (op 233 — the
    // failed term: the same adopted record weighs here at 800
    // while op 233 stands at 0 — the failed separation,
    // inverted), weigh ALL records at natural dims (op 249 —
    // the dec terms: a record at dec_w 0 still weighs there at
    // 900 total while falling here to 800 — the dec separation;
    // a record at nat_w 0 charges a zero term there while
    // dropping here outright — the nat separation rides the
    // gate, not the product), count ALL records at both dims
    // (op 253 — the count: the idx 0 stamp counts 1 there while
    // weighing 800 here — the count/charge separation), and
    // weigh the with-img_id records at natural dims under the
    // img_id+dec gate (op 247 — the img_id and missing nat
    // terms: the img_id-0 record weighing here at 836 stands
    // at 800 there — the img_id separation) yet never how many
    // natural bytes the records standing at BOTH dims weigh
    // under no gate term, because op 230 demands an img_id,
    // op 228 demands the failed term and an img_id, op 233
    // demands the failed term, op 247 demands an img_id, op 249
    // drops the dec terms, and op 253 counts records instead of
    // charging bytes. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 254 charges both-dims-nonzero
    // records exactly as ops 113/114/115/116 report them;
    // probe-verified, docs/evidence/issue-206/raw/probe-batch132.c/.log):
    // on a live document an adopted not-failed record weighs
    // under op 230 AND op 254 (the pinned overlap, here weighed
    // with no gate term for the first time), while a failed
    // record at `img_id` 0 still weighs here (836 total) while
    // falling out of ops 230/247 (the img_id separation pinned
    // below), a record at `nat_w` 0 drops here outright (800,
    // charging a zero term under op 249 likewise — the nat
    // separation pinned below), and a record at `dec_w` 0 falls
    // here to 800 while op 249 still weighs it (900 — the dec
    // separation pinned below). Lifecycle (probe-verified): a
    // fresh load stands at 0 (records unstamped at zero dims);
    // a routed `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 254 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 800 with
    // op 230 pinned 800 and ops 211/233 pinned 0/0 — the failed
    // separation, inverted — and op 253 pinned 1, the count/charge
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 900 with
    // op 230 pinned 900 and op 233 pinned 100; restamp failed
    // img 0 nat 9x1 dec 2x3: 836 here with op 230 pinned 800 and
    // op 247 pinned 800 — the img_id separation; restamp failed
    // img 4 nat 0x5 dec 3x7: 800 here by the nat terms themselves
    // (idx 1 drops; the adopted idx 0 stands at both dims) with
    // op 249 pinned 800 — the nat separation, BOTH nat terms
    // pinned by the nat 5x0 restamp likewise; restamp failed
    // img 4 nat 5x5 dec 0x9: 800 here by the dec terms themselves
    // (idx 1 drops; the adopted idx 0 stands at both dims) with
    // op 249 pinned 900 and op 253 pinned 1 — the dec separation,
    // BOTH dec terms pinned by the dec 3x0 restamp likewise;
    // idx 0 restamp failed: 800 (the failed toggle moves nothing
    // here; idx 0 weighs at nat 20x10 dec 5x8, idx 1 drops behind
    // dec_h 0) with op 211 pinned 2 and ops 230/233 pinned
    // 800/800; chrome failed nat 4x4 dec 2x6: 64; out-of-range
    // stamps move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document. Ops 0-253
    // keep exact semantics (ops 230/233/247/249/253 keep their
    // gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 254 { return total_both_natural_image_bytes(eng); }
    // Batch 133 (#206): the per-document TOTAL both-dims
    // decoded image BYTES (RGBA8 per decoded pixel), keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 255 answers the sum of
    // dec_w*dec_h*4 over records at nonzero natural AND
    // decoded dims (nat_w/nat_h/dec_w/dec_h nonzero) over
    // EVERY record — NO failed term, NO img_id term: the
    // both-dims decoded-bytes sum of the ungated family,
    // exactly as `total_both_natural_image_bytes` op 254
    // twins `total_natural_image_bytes` op 249 on the
    // charge inside the ungated family and op 255 twins
    // op 254 on the charge, and as
    // `adopted_nat_dec_decoded_image_bytes` op 231 /
    // `failed_nat_dec_decoded_image_bytes` op 234 charge
    // decoded bytes on their both-dims gates. Until op
    // 255 a host auditing image adoption could weigh the
    // adopted both-dims records at decoded dims (op 231
    // — the img_id term: a failed record at img_id 0
    // weighing here at 184 total falls OUT of op 231 to
    // 160 — the img_id separation), weigh the
    // failed-with-img_id both-dims records at decoded
    // dims (op 229 — the failed and img_id terms: an
    // adopted not-failed record weighs here at once at
    // 160 while op 229 stands at 0 — the failed
    // separation, inverted), weigh the failed both-dims
    // records at decoded dims (op 234 — the failed term:
    // the same adopted record weighs here at 160 while
    // op 234 stands at 0 — the failed separation,
    // inverted), weigh ALL records at decoded dims (op
    // 250 — the nat terms: a record at nat_w 0 still
    // weighs there at 244 total while falling here to
    // 160 — the nat separation; a record at dec_w 0
    // charges a zero term there while dropping here
    // outright — the dec separation rides the gate, not
    // the product), weigh the records standing at both
    // dims at NATURAL dims (op 254 — the charge: the
    // idx 0 stamp weighs 160 here while weighing 800
    // there — the charge separation), count ALL records
    // at both dims (op 253 — the count: the idx 0 stamp
    // counts 1 there while weighing 160 here — the
    // count/charge separation), and weigh the
    // with-img_id records at decoded dims under the
    // img_id+dec gate (op 248 — the img_id and missing
    // nat terms: the img_id-0 record weighing here at
    // 184 stands at 160 there — the img_id separation; a
    // record at nat_w 0 still weighing there in full at
    // 244 while falling here to 160 — the nat
    // separation) yet never how many decoded bytes the
    // records standing at BOTH dims weigh under no gate
    // term, because op 231 demands an img_id, op 229
    // demands the failed term and an img_id, op 234
    // demands the failed term, op 248 demands an img_id
    // and drops the nat terms, op 250 drops the nat and
    // dec terms, op 253 counts records instead of
    // charging bytes, and op 254 charges natural dims
    // instead of decoded dims. The read is PURE (never
    // a decode, restamp, format, or dirty stamp — op
    // 255 charges both-dims-nonzero records exactly as
    // ops 113/114/115/116 report them; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch133.c/.log):
    // on a live document an adopted not-failed record
    // weighs under op 231 AND op 255 (the pinned
    // overlap, here weighed with no gate term for the
    // first time), while a failed record at `img_id` 0
    // still weighs here (184 total) while falling out
    // of ops 231/248 (the img_id separation pinned
    // below), a record at `nat_w` 0 falls here dropping
    // the whole record while op 250 still weighs it (the
    // nat separation pinned below), and a record at
    // `dec_w` 0 falls here dropping the whole record
    // (the dec separation rides the gate, not the
    // product). Lifecycle (probe-verified): a fresh
    // load stands at 0 (records unstamped at zero dims);
    // a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 255 in the stamped document
    // only (page idx 0 adopted not-failed nat 20x10 dec
    // 5x8 img 7: 160 with op 231 pinned 160 and ops
    // 211/234 pinned 0/0 — the failed separation,
    // inverted — and op 253 pinned 1, the count/charge
    // separation, and op 254 pinned 800, the charge
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 244 with op 231 pinned 244 and op 234 pinned 84;
    // restamp failed img 0 nat 9x1 dec 2x3: 184 here
    // with op 231 pinned 160 and op 248 pinned 160 —
    // the img_id separation; restamp failed img 4 nat
    // 0x5 dec 3x7: 160 here by the nat terms themselves
    // (idx 1 drops; the adopted idx 0 stands at both
    // dims) with op 250 pinned 244 — the nat separation,
    // BOTH nat terms pinned by the nat 5x0 restamp
    // likewise; restamp failed img 4 nat 5x5 dec 0x9:
    // 160 here by the dec terms themselves (idx 1
    // drops; the adopted idx 0 stands at both dims) with
    // op 250 pinned 160 and op 253 pinned 1 — the dec
    // separation rides the gate, not the product, BOTH
    // dec terms pinned by the dec 3x0 restamp likewise;
    // idx 0 restamp failed: 160 (the failed toggle
    // moves nothing here; idx 0 weighs at nat 20x10 dec
    // 5x8, idx 1 drops behind dec_h 0) with op 211
    // pinned 2 and ops 231/234 pinned 160/160; chrome
    // failed nat 4x4 dec 2x6: 48; out-of-range stamps
    // move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and
    // only an explicit reload restamps fresh records in
    // that document. Ops 0-254 keep exact semantics
    // (ops 231/234/248/250/253/254 keep their gates —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 255 { return total_both_decoded_image_bytes(eng); }
    // Batch 134 (#206): the per-document UNFAILED image
    // RECORD count, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 256 answers
    // the count of records with `failed == 0` over EVERY
    // record — NO img_id term, NO nat term, NO dec term: the
    // complement twin of `failed_image_count` op 211,
    // exactly as `total_both_decoded_image_bytes` op 255
    // twins `total_both_natural_image_bytes` op 254 on the
    // charge inside the ungated family and this count twins
    // op 211 on the failed word — the first complement read
    // in the family. Until op 256 a host auditing image
    // adoption could count ALL records (op 5 — the failed
    // records included: once any record stands failed, op 5
    // stands at 2 total while this count stands at 1 — the
    // complement separation), count the FAILED records
    // (op 211 — the complement itself: this count resolves
    // op 256 + op 211 == op 5 on every stamp, pinned 1+1==2
    // with one record failed and 0+2==2 with both failed —
    // the partition separation), count the adopted records
    // (op 209 — the img_id and nat terms: a fresh unadopted
    // unfailed record at zero dims counts here at once at
    // 2/1 while op 209 stands at 0 — the adopted separation;
    // a record restamped to img_id 0 or nat_w 0 still counts
    // here while op 209 falls to 1 — the adopted separation
    // through the img_id/nat terms), count the records at
    // nonzero decoded dims (op 251 — the dec terms: a fresh
    // record at dec_w 0 still counts here while op 251
    // stands at 0 — the dims separation), count the records
    // at nonzero natural dims (op 252 — the nat terms: a
    // fresh record at nat_w 0 still counts here while op 252
    // stands at 0 — the dims separation), and count the
    // records at both dims (op 253 — all four dims terms:
    // a fresh record counts here at once while op 253 stands
    // at 0 — the dims separation) yet never how many records
    // stand UNFAILED under no other term, because op 5
    // counts the failed records too, op 211 counts the
    // failed complement, op 209 demands an img_id and nonzero
    // natural dims, and ops 251/252/253 demand decoded/natural
    // dims this count never asks for. The read is PURE (never
    // a decode, restamp, format, or dirty stamp — op 256
    // counts unfailed records exactly as the failed word
    // op 117 reports per record; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch134.c/.log):
    // a fresh record at zero dims counts here while ops
    // 209/251/252/253 stand at 0 (the adopted/dims
    // separations pinned below), a failed record falls here
    // dropping the whole record while op 5 still counts it
    // (the complement separation pinned below), and an
    // adopted not-failed record counts here at once (pinned
    // overlap with op 209's first count). Lifecycle
    // (probe-verified): a fresh load counts every record
    // (img_id/nat/dec all 0, failed 0 — page 2, chrome 1);
    // a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 256 in the stamped document
    // only (page idx 0 adopted not-failed nat 20x10 dec
    // 5x8 img 7: 2 still with op 209 pinned 1 and op 253
    // pinned 1 — the adopted/dims separations; idx 1
    // failed nat 5x5 dec 3x7 img 9: 1 with op 211 pinned
    // 1 and op 5 pinned 2 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 1 still with op 209 pinned 1 — the img_id separation;
    // restamps at nat 0x5 / nat 5x0 / dec 0x9 / dec 3x0:
    // 1 still each with op 209 pinned 1/2 — the nat/dec-term
    // separations; idx 0 restamp failed: 0 (every record
    // stands failed) with ops 211/5 pinned 2/2; chrome
    // failed nat 4x4 dec 2x6: 0; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back
    // to the full record count). Ops 0-255 keep exact
    // semantics (ops 5/209/211/251/252/253 keep their gates
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 256 { return unfailed_image_count(eng); }
    // Batch 135 (#206): the per-document UNFAILED image
    // NATURAL BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 257 answers
    // the sum of `nat_w*nat_h*4` (RGBA8) over records with
    // `failed == 0` — NO img_id term, NO nat-nonzero terms,
    // NO dec-nonzero terms: the natural-bytes twin of
    // `unfailed_image_count` op 256, exactly as
    // `failed_image_natural_bytes` op 214 twins
    // `failed_image_count` op 211 on the charge inside the
    // failed family and this sum twins op 214 on the failed
    // word — the second complement read in the family,
    // arriving as the byte twin of batch 134's count twin.
    // Until op 257 a host auditing image adoption could count
    // the unfailed records (op 256 — the count twin: a fresh
    // record counts there at once at 2/1 while this sum
    // stands at 0/0 — the count/charge separation), weigh ALL
    // natural bytes (op 249 — the ungated parent: once any
    // record stands failed at nonzero natural dims, op 249
    // stands at 900 total while this sum stands at 800 — the
    // complement separation), weigh the FAILED natural bytes
    // (op 214 — the complement itself: this sum resolves
    // op 257 + op 214 == op 249 on every stamp, pinned
    // 800+100==900 with one record failed at 5x5, 800+36==836
    // at img_id 0, 0+900==900 with both failed, and 0+64==64
    // in chrome — the partition separation), weigh the
    // adopted natural bytes (op 194/op 244 — the img_id and
    // nat terms: the adopted idx 0 weighs the same 800 here
    // at once — pinned overlap; a failed record restamped to
    // img_id 0 still weighs there (op 214) while falling
    // here — the adopted separation through the failed word),
    // and weigh the both-dims natural bytes (op 254 — all
    // four dims terms: a record restamped to dec_w 0 still
    // weighs its full natural bytes here on the unfailed
    // record while op 254 falls — the dims separation) yet
    // never how many natural bytes stand UNFAILED under no
    // other term, because op 249 weighs the failed records
    // too, op 214 weighs the failed complement, op 194
    // demands an img_id and nonzero natural dims, and op 256
    // counts without weighing. The read is PURE (never a
    // decode, restamp, format, or dirty stamp — op 257
    // weighs unfailed records at natural dims exactly as the
    // failed word op 117 reports per record; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch135.c/.log): a
    // fresh record at zero dims weighs zero here while op
    // 256 counts it at once (the count/charge separation
    // pinned below), a failed record falls here dropping its
    // whole natural charge while op 249 still weighs it (the
    // complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap
    // with op 194's first 800). Lifecycle (probe-verified):
    // a fresh load weighs zero everywhere (img_id/nat/dec all
    // 0, failed 0 — page 0, chrome 0, while op 256 stands at
    // 2/1); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 257 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 at once with op 194 pinned 800 and op 256 pinned 2;
    // idx 1 failed nat 5x5 dec 3x7 img 9: 800 still with op
    // 214 pinned 100 and op 249 pinned 900 — the complement
    // and partition separations; restamp failed img 0 nat 9x1
    // dec 2x3: 800 still with op 214 pinned 36 — the img_id
    // separation through the failed twin; restamps at nat
    // 0x5 / nat 5x0 on the failed record: 800 still with op
    // 214 pinned 0 — the nat-term separations on the twin;
    // restamps at dec 0x9 / dec 3x0: 800 still — the dec-term
    // separations; idx 0 restamp failed: 0 (every record
    // stands failed) with ops 214/249 pinned 900/900 — the
    // partition; chrome failed nat 4x4 dec 2x6: 0 with op 214
    // pinned 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero charge while op 256 returns to the full count).
    // Ops 0-256 keep exact semantics (ops 194/214/249/256 keep
    // their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 257 { return unfailed_natural_image_bytes(eng); }
    // Batch 136 (#206): the per-document UNFAILED image
    // DECODED BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 258 answers
    // the sum of `dec_w*dec_h*4` (RGBA8) over records with
    // `failed == 0` — NO img_id term, NO nat-nonzero terms,
    // NO dec-nonzero terms: the decoded-bytes twin of
    // `unfailed_natural_image_bytes` op 257, exactly as
    // `failed_image_decoded_bytes` op 215 twins
    // `failed_image_natural_bytes` op 214 on the charge inside
    // the failed family and this sum twins op 215 on the
    // failed word — the third complement read in the family,
    // arriving as the decoded twin of batch 135's natural
    // twin. Until op 258 a host auditing image adoption could
    // count the unfailed records (op 256 — the count twin: a
    // fresh record counts there at once at 2/1 while this sum
    // stands at 0/0 — the count/charge separation), weigh the
    // unfailed records at natural dims (op 257 — the natural
    // twin: the same stamps weigh 800 there while weighing
    // 160 here — the charge separation), weigh ALL decoded
    // bytes (op 250 — the ungated parent: once any record
    // stands failed at nonzero decoded dims, op 250 stands at
    // 244 total while this sum stands at 160 — the complement
    // separation), weigh the FAILED decoded bytes (op 215 —
    // the complement itself: this sum resolves
    // op 258 + op 215 == op 250 on every stamp, pinned
    // 160+84==244 with one record failed at 3x7, 160+24==184
    // at img_id 0, 160+0==160 at dec_w 0, 0+160==160 with
    // both failed, and 0+48==48 in chrome — the partition
    // separation), and weigh the adopted decoded bytes
    // (op 212 — the img_id and nat terms: the adopted idx 0
    // weighs the same 160 here at once — pinned overlap; a
    // failed record restamped to img_id 0 still weighs there
    // (op 215) while falling here — the adopted separation
    // through the failed word) yet never how many decoded
    // bytes stand UNFAILED under no other term, because
    // op 250 weighs the failed records too, op 215 weighs the
    // failed complement, op 257 charges natural dims, op 212
    // demands an img_id and nonzero natural dims, and op 256
    // counts without weighing. The read is PURE (never a
    // decode, restamp, format, or dirty stamp — op 258
    // weighs unfailed records at decoded dims exactly as the
    // failed word op 117 reports per record; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch136.c/.log): a
    // fresh record at zero dims weighs zero here while op
    // 256 counts it at once (the count/charge separation
    // pinned below), a failed record falls here dropping its
    // whole decoded charge while op 250 still weighs it (the
    // complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap
    // with op 212's first 160). Lifecycle (probe-verified):
    // a fresh load weighs zero everywhere (img_id/nat/dec all
    // 0, failed 0 — page 0, chrome 0, while op 256 stands at
    // 2/1); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 258 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 160 at once with op 212 pinned 160, op 257 pinned 800
    // and op 256 pinned 2; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 160 still with op 215 pinned 84 and op 250 pinned 244 —
    // the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 160 still with op 215
    // pinned 24 — the img_id separation through the failed
    // twin; restamps at nat 0x5 / nat 5x0 on the failed
    // record: 160 still with op 215 pinned 84 — the nat-term
    // separations on the twin; restamps at dec 0x9 / dec 3x0:
    // 160 still with op 215 pinned 0 — the dec-term
    // separations; idx 0 restamp failed: 0 (every record
    // stands failed) with ops 215/250 pinned 160/160 — the
    // partition; chrome failed nat 4x4 dec 2x6: 0 with op 215
    // pinned 48; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero charge while op 256 returns to the full count).
    // Ops 0-257 keep exact semantics (ops 212/215/250/256/257
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 258 { return unfailed_decoded_image_bytes(eng); }
    // Batch 137 (#206): the per-document UNFAILED image
    // DECODED COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 259 answers
    // the count of records with `failed == 0` AND
    // `dec_w != 0 && dec_h != 0` — NO img_id term, NO
    // nat-nonzero terms: the decoded-count twin of
    // `unfailed_image_count` op 256, exactly as
    // `failed_decoded_image_count` op 216 twins
    // `failed_image_decoded_bytes` op 215 on the count inside
    // the failed family and this count twins op 216 on the
    // failed word — the fourth complement read in the family,
    // arriving as the decoded-count twin of batch 134's count
    // twin. Until op 259 a host auditing image adoption could
    // count the unfailed records (op 256 — the dims twin: a
    // fresh record counts there at once at 2/1 while this
    // count stands at 0/0 — the dims separation), weigh the
    // unfailed records at decoded dims (op 258 — the byte
    // twin: the same stamps weigh 160 there while counting 1
    // here — the count/charge separation), count ALL records
    // at decoded dims (op 251 — the ungated parent: once any
    // record stands failed at decoded dims, op 251 stands at
    // 2 total while this count stands at 1 — the complement
    // separation), count the FAILED records at decoded dims
    // (op 216 — the complement itself: this count resolves
    // op 259 + op 216 == op 251 on every stamp, pinned
    // 1+1==2 with one record failed at 3x7, 1+0==1 at dec_w
    // 0, 0+1==1 with idx 0 restamped failed, and 0+1==1 in
    // chrome — the partition separation), and count the
    // adopted records at decoded dims (op 213 — the img_id
    // and nat terms: the adopted idx 0 counts the same 1
    // here at once — pinned overlap; a failed record
    // restamped to img_id 0 still counts there (op 216)
    // while falling here — the adopted separation through
    // the failed word) yet never how many records stand
    // UNFAILED at decoded dims under no other term, because
    // op 251 counts the failed records too, op 216 counts
    // the failed complement, op 213 demands an img_id and
    // nonzero natural dims, op 246 demands an img_id, op 256
    // asks for no decoded dims, and op 258 weighs decoded
    // bytes instead of counting records. The read is PURE
    // (never a decode, restamp, format, or dirty stamp —
    // op 259 counts unfailed records at decoded dims exactly
    // as the failed word op 117 reports per record;
    // probe-verified,
    // docs/evidence/issue-206/raw/probe-batch137.c/.log): a
    // fresh record at zero dims counts zero here while op
    // 256 counts it at once (the dims separation pinned
    // below), a failed record falls here while op 251 still
    // counts it (the complement separation pinned below),
    // and an adopted not-failed record counts here at once
    // (pinned overlap with op 213's first 1). Lifecycle
    // (probe-verified): a fresh load counts zero everywhere
    // (img_id/nat/dec all 0, failed 0 — page 0, chrome 0,
    // while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 259 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 at once with op
    // 213 pinned 1, op 258 pinned 160 and op 256 pinned 2;
    // idx 1 failed nat 5x5 dec 3x7 img 9: 1 still with op 216
    // pinned 1 and op 251 pinned 2 — the complement and
    // partition separations; restamp failed img 0 nat 9x1 dec
    // 2x3: 1 still with op 216 pinned 1 — the img_id
    // separation through the failed twin; restamps at nat
    // 0x5 / nat 5x0 on the failed record: 1 still with op 216
    // pinned 1 — the nat-term separations on the twin;
    // restamps at dec 0x9 / dec 3x0: 1 still with op 216
    // pinned 0 — the dec-term separations; idx 0 restamp
    // failed: 0 (no record stands unfailed at decoded dims)
    // with ops 216/251 pinned 1/1 — the partition; chrome
    // failed nat 4x4 dec 2x6: 0 with op 216 pinned 1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero count while op 256
    // returns to the full count).
    // Ops 0-258 keep exact semantics (ops 213/216/246/251/256/258
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 259 { return unfailed_decoded_image_count(eng); }
    // Batch 138 (#206): the per-document UNFAILED image
    // NATURAL COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 260 answers
    // the count of records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` — NO img_id term, NO
    // dec-nonzero terms: the natural-count twin of
    // `unfailed_image_count` op 256, exactly as
    // `failed_natural_image_count` op 217 twins
    // `failed_image_natural_bytes` op 214 on the count inside
    // the failed family and this count twins op 217 on the
    // failed word — the fifth complement read in the family,
    // arriving as the natural-count twin of batch 134's count
    // twin. Until op 260 a host auditing image adoption could
    // count the unfailed records (op 256 — the dims twin: a
    // fresh record counts there at once at 2/1 while this
    // count stands at 0/0 — the dims separation), weigh the
    // unfailed records at natural dims (op 257 — the byte
    // twin: the same stamps weigh 800 there while counting 1
    // here — the count/charge separation), count the unfailed
    // records at decoded dims (op 259 — the dec twin: the
    // adopted idx 0 counts the same 1 here at once — pinned
    // overlap on every stamp where the unfailed record stands
    // at both dims; separated structurally by the nat terms
    // here against the dec terms there), count ALL records at
    // natural dims (op 252 — the ungated parent: once any
    // record stands failed at natural dims, op 252 stands at
    // 2 total while this count stands at 1 — the complement
    // separation), count the FAILED records at natural dims
    // (op 217 — the complement itself: this count resolves
    // op 260 + op 217 == op 252 on every stamp, pinned
    // 1+1==2 with one record failed at 5x5, 1+0==1 at nat_w
    // 0, 0+2==2 with idx 0 restamped failed, and 0+1==1 in
    // chrome — the partition separation), and count the
    // adopted records (op 209 — the img_id term: the adopted
    // idx 0 counts the same 1 here at once — pinned overlap; a
    // failed record restamped to img_id 0 still counts there
    // (op 217) while falling here — the adopted separation
    // through the failed word) yet never how many records stand
    // UNFAILED at natural dims under no other term, because
    // op 252 counts the failed records too, op 217 counts the
    // failed complement, op 209 demands an img_id, op 243
    // demands an img_id, op 256 asks for no natural dims, and
    // op 257 weighs natural bytes instead of counting records.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 260 counts unfailed records at natural
    // dims exactly as the failed word op 117 reports per
    // record; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch138.c/.log): a
    // fresh record at zero dims counts zero here while op 256
    // counts it at once (the dims separation pinned below), a
    // failed record falls here while op 252 still counts it
    // (the complement separation pinned below), and an adopted
    // not-failed record counts here at once (pinned overlap
    // with op 209's first 1). Lifecycle (probe-verified): a
    // fresh load counts zero everywhere (img_id/nat/dec all
    // 0, failed 0 — page 0, chrome 0, while op 256 stands at
    // 2/1); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 260 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 1 at once with op 209 pinned 1, op 257 pinned 800 and op
    // 256 pinned 2; idx 1 failed nat 5x5 dec 3x7 img 9: 1
    // still with op 217 pinned 1 and op 252 pinned 2 — the
    // complement and partition separations; restamp failed img
    // 0 nat 9x1 dec 2x3: 1 still with op 217 pinned 1 — the
    // img_id separation through the failed twin; restamps at
    // nat 0x5 / nat 5x0 on the failed record: 1 still with op
    // 217 pinned 0 — the nat-term separations on the twin;
    // restamps at dec 0x9 / dec 3x0: 1 still with op 217 pinned
    // 1 — the dec-term separations (no dec term here); idx 0
    // restamp failed: 0 (no record stands unfailed at natural
    // dims) with ops 217/252 pinned 2/2 — the partition;
    // chrome failed nat 4x4 dec 2x6: 0 with op 217 pinned 1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero count while op 256
    // returns to the full count).
    // Ops 0-259 keep exact semantics (ops 209/217/243/252/256/257
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 260 { return unfailed_natural_image_count(eng); }
    // Batch 139 (#206): the per-document UNFAILED image
    // BOTH-DIMS COUNT, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 261 answers
    // the count of records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` AND `dec_w != 0 && dec_h != 0`
    // — NO img_id term: the both-dims-count twin of
    // `unfailed_image_count` op 256, exactly as
    // `failed_nat_dec_image_count` op 232 gates its failed
    // count on both dims and this count twins op 232 on the
    // failed word — the sixth complement read in the family,
    // arriving as the both-dims-count twin of batch 134's
    // count twin. Until op 261 a host auditing image adoption
    // could count the unfailed records (op 256 — the dims
    // twin: a fresh record counts there at once at 2/1 while
    // this count stands at 0/0 — the dims separation), weigh
    // the unfailed records at natural dims (op 257 — the byte
    // twin: the same stamps weigh 800 there while counting 1
    // here — the count/charge separation), weigh the unfailed
    // records at decoded dims (op 258 — the decoded-byte
    // twin: the same stamps weigh 160 there while counting 1
    // here — the count/charge separation), count the unfailed
    // records at decoded dims (op 259 — the dec twin: the
    // adopted idx 0 counts the same 1 here at once — pinned
    // overlap on every stamp where the unfailed record stands
    // at both dims; separated structurally by the nat terms
    // here against the single-dims gate there), count the
    // unfailed records at natural dims (op 260 — the nat
    // twin: the adopted idx 0 counts the same 1 here at once —
    // pinned overlap; separated structurally by the dec terms
    // here against the single-dims gate there), count ALL
    // records at both dims (op 253 — the ungated parent: once
    // any record stands failed at both dims, op 253 stands at
    // 2 total while this count stands at 1 — the complement
    // separation), count the FAILED records at both dims
    // (op 232 — the complement itself: this count resolves
    // op 261 + op 232 == op 253 on every stamp, pinned
    // 1+1==2 with one record failed at 5x5 dec 3x7, 1+0==1 at
    // nat_w 0, 1+0==1 at dec_w 0, 0+1==1 with idx 0 restamped
    // failed, and 0+1==1 in chrome — the partition
    // separation), and count the adopted records (op 213 —
    // the img_id term: the adopted idx 0 counts the same 1
    // here at once — pinned overlap; a failed record
    // restamped to img_id 0 still counts there under op 232
    // while falling here — the adopted separation through
    // the failed word) yet never how many records stand
    // UNFAILED at both dims under no other term, because
    // op 253 counts the failed records too, op 232 counts the
    // failed complement, op 209 demands an img_id, op 243
    // demands an img_id, op 256 asks for no dims, op 259
    // asks for no natural dims, op 260 asks for no decoded
    // dims, and ops 257/258 weigh bytes instead of counting
    // records. The read is PURE (never a decode, restamp,
    // format, or dirty stamp — op 261 counts unfailed records
    // at both dims exactly as the failed word op 117 reports
    // per record; probe-verified,
    // docs/evidence/issue-206/raw/probe-batch139.c/.log): a
    // fresh record at zero dims counts zero here while op 256
    // counts it at once (the dims separation pinned below), a
    // failed record falls here while op 253 still counts it
    // (the complement separation pinned below), and an adopted
    // not-failed record counts here at once (pinned overlap
    // with op 209's first 1). Lifecycle (probe-verified): a
    // fresh load counts zero everywhere (img_id/nat/dec all
    // 0, failed 0 — page 0, chrome 0, while op 256 stands at
    // 2/1); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 261 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 1 at once with op 209 pinned 1, op 257 pinned 800 and op
    // 256 pinned 2; idx 1 failed nat 5x5 dec 3x7 img 9: 1
    // still with op 232 pinned 1 and op 253 pinned 2 — the
    // complement and partition separations; restamp failed img
    // 0 nat 9x1 dec 2x3: 1 still with op 232 pinned 1 — the
    // img_id separation through the failed twin; restamps at
    // nat 0x5 / nat 5x0 on the failed record: 1 still with op
    // 232 pinned 0 — the nat-term separations on the twin;
    // restamps at dec 0x9 / dec 3x0: 1 still with op 232 pinned
    // 0 — the dec-term separations on the twin; idx 0
    // restamp failed: 0 (no record stands unfailed at both
    // dims) with ops 232/253 pinned 1/1 — the partition;
    // chrome failed nat 4x4 dec 2x6: 0 with op 232 pinned 1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero count while op 256
    // returns to the full count).
    // Ops 0-260 keep exact semantics (ops 209/232/243/253/256/259/260
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 261 { return unfailed_both_image_count(eng); }
    // Batch 140 (#206): the per-document UNFAILED image
    // BOTH-DIMS NATURAL BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 262 answers
    // the sum of nat_w*nat_h*4 over records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` AND `dec_w != 0 && dec_h != 0`
    // — NO img_id term: the both-dims-natural-bytes twin of
    // `unfailed_natural_image_bytes` op 257, exactly as
    // `failed_nat_dec_natural_image_bytes` op 233 charges
    // natural bytes on the failed both-dims gate and this sum
    // twins op 233 on the failed word — the seventh complement
    // read in the family, arriving as the
    // both-dims-natural-bytes twin of batch 135's
    // natural-bytes twin. Until op 262 a host auditing image
    // adoption could weigh the unfailed records at natural
    // dims without decoded terms (op 257 — the dims twin: a
    // record at dec_w 0 still weighs there while falling here
    // — the dec separation), count the unfailed records at
    // both dims (op 261 — the count twin: the same stamps
    // count 1 there while weighing 800 here — the count/charge
    // separation), weigh ALL records at both dims at natural
    // dims (op 254 — the ungated parent: once any record stands
    // failed at both dims, op 254 weighs 900 total while this
    // sum stands at 800 — the complement separation), weigh
    // the FAILED records at both dims at natural dims (op 233
    // — the complement itself: this sum resolves
    // op 262 + op 233 == op 254 on every stamp, pinned
    // 800+100==900 with one record failed at 5x5 dec 3x7,
    // 800+36==836 at img_id 0, 800+0==800 at nat_w 0,
    // 800+0==800 at dec_w 0, 0+800==800 with idx 0 restamped
    // failed, and 0+64==64 in chrome — the partition
    // separation), and weigh the adopted both-dims records at
    // natural dims (op 230 — the img_id term: the adopted
    // idx 0 weighs the same 800 here at once — pinned overlap;
    // a failed record restamped to img_id 0 still weighs there
    // under op 233 while falling here — the adopted separation
    // through the failed word) yet never how many NATURAL
    // bytes the records stand UNFAILED at both dims weigh under
    // no other term, because op 254 counts the failed records
    // too, op 233 counts the failed complement, op 257 asks
    // for no decoded dims, op 230 demands an img_id, and
    // op 261 counts records instead of weighing them. The read
    // is PURE (never a decode, restamp, format, or dirty stamp
    // — op 262 sums unfailed records at both dims exactly as
    // the failed word op 117 reports per record; values
    // derived from probe-batch139.log op 254/op 233 pins,
    // probe-batch140.c/.log): a fresh record at zero dims
    // weighs zero here while op 256 counts it at once (the dims
    // separation pinned below), a failed record falls here
    // while op 254 still weighs it (the complement separation
    // pinned below), and an adopted not-failed record weighs
    // here at once (pinned overlap with op 230's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 262 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 230 pinned 800, op 233 pinned 0 and op 254 pinned
    // 800 — the partition; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 800 still with op 233 pinned 100 and op 254 pinned 900
    // — the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 800 still with op 233
    // pinned 36 — the img_id separation through the failed
    // twin; restamps at nat 0x5 / nat 5x0 on the failed record:
    // 800 still with op 233 pinned 0; restamps at dec 0x9 /
    // dec 3x0: 800 still with op 233 pinned 0; idx 0 restamp
    // failed: 0 (no record stands unfailed at both dims) with
    // ops 233/254 pinned 800/800 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with op 233 pinned 64; out-of-range
    // stamps move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and only
    // an explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns to 2).
    // Ops 0-261 keep exact semantics (ops 230/233/254/257/261
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 262 { return unfailed_both_natural_image_bytes(eng); }
    // Batch 141 (#206): the per-document UNFAILED image
    // BOTH-DIMS DECODED BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 263 answers
    // the sum of dec_w*dec_h*4 over records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` AND `dec_w != 0 && dec_h != 0`
    // — NO img_id term: the both-dims-decoded-bytes twin of
    // `unfailed_decoded_image_bytes` op 258, exactly as
    // `failed_nat_dec_decoded_image_bytes` op 234 charges
    // decoded bytes on the failed both-dims gate and this sum
    // twins op 234 on the failed word — the eighth complement
    // read in the family, arriving as the
    // both-dims-decoded-bytes twin of batch 136's
    // decoded-bytes twin. Until op 263 a host auditing image
    // adoption could weigh the unfailed records at decoded
    // dims without natural terms (op 258 — the dims twin: a
    // record at nat_w 0 still weighs there while falling here
    // — the nat separation), count the unfailed records at
    // both dims (op 261 — the count twin: the same stamps
    // count 1 there while weighing 160 here — the count/charge
    // separation), weigh the unfailed records at both dims at
    // natural dims (op 262 — the charge twin: the same stamps
    // weigh 800 there while weighing 160 here — the charge
    // separation), weigh ALL records at both dims at decoded
    // dims (op 255 — the ungated parent: once any record stands
    // failed at both dims, op 255 weighs 244 total while this
    // sum stands at 160 — the complement separation), weigh
    // the FAILED records at both dims at decoded dims (op 234
    // — the complement itself: this sum resolves
    // op 263 + op 234 == op 255 on every stamp, pinned
    // 160+84==244 with one record failed at 5x5 dec 3x7,
    // 160+24==184 at img_id 0, 160+0==160 at nat_w 0,
    // 160+0==160 at dec_w 0, 0+160==160 with idx 0 restamped
    // failed, and 0+48==48 in chrome — the partition
    // separation), and weigh the adopted both-dims records at
    // decoded dims (op 231 — the img_id term: the adopted
    // idx 0 weighs the same 160 here at once — pinned overlap;
    // a failed record restamped to img_id 0 still weighs there
    // under op 234 while falling here — the adopted separation
    // through the failed word) yet never how many DECODED
    // bytes the records stand UNFAILED at both dims weigh under
    // no other term, because op 255 counts the failed records
    // too, op 234 counts the failed complement, op 258 asks
    // for no natural dims, op 231 demands an img_id, op 262
    // charges natural bytes, and op 261 counts records instead
    // of weighing them. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 263 sums unfailed
    // records at both dims exactly as the failed word op 117
    // reports per record; values probe-verified,
    // probe-batch141.c/.log op 255/op 234 pins): a fresh record
    // at zero dims weighs zero here while op 256 counts it at
    // once (the dims separation pinned below), a failed record
    // falls here while op 255 still weighs it (the complement
    // separation pinned below), and an adopted not-failed
    // record weighs here at once (pinned overlap with op 231's
    // first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 263 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 231 pinned 160, op 234 pinned 0 and op 255 pinned
    // 160 — the partition; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 160 still with op 234 pinned 84 and op 255 pinned 244
    // — the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 160 still with op 234
    // pinned 24 — the img_id separation through the failed
    // twin; restamps at nat 0x5 / nat 5x0 on the failed record:
    // 160 still with op 234 pinned 0; restamps at dec 0x9 /
    // dec 3x0: 160 still with op 234 pinned 0; idx 0 restamp
    // failed: 0 (no record stands unfailed at both dims) with
    // ops 234/255 pinned 160/160 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with op 234 pinned 48; out-of-range
    // stamps move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and only
    // an explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns to 2).
    // Ops 0-262 keep exact semantics (ops 231/234/255/258/262
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 263 { return unfailed_both_decoded_image_bytes(eng); }
    // Batch 142 (#206): the per-document UNFAILED image
    // DECODED-gated NATURAL BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 264 answers
    // the sum of nat_w*nat_h*4 over records with `failed == 0` AND
    // `dec_w != 0 && dec_h != 0` — NO img_id term, NO nat-nonzero
    // terms: the decoded-gated-natural-bytes twin of
    // `unfailed_decoded_image_count` op 259, exactly as
    // `failed_decoded_natural_image_bytes` op 235 charges
    // natural bytes on the failed decoded gate and this sum
    // twins op 235 on the failed word — the ninth complement
    // read in the family, arriving as the
    // decoded-gated-natural-bytes twin of batch 137's
    // decoded-count twin. Until op 264 a host auditing image
    // adoption could weigh the unfailed records at natural
    // dims without decoded terms (op 257 — the dims twin: a
    // record at dec_w 0 still weighs there while falling here
    // — the dec separation), count the unfailed records at
    // decoded dims (op 259 — the count twin: the same stamps
    // count 1 there while weighing 800 here — the count/charge
    // separation), weigh the unfailed records at both dims at
    // natural dims (op 262 — the both-dims twin: the same
    // stamps weigh 800 there while weighing 800 here — pinned
    // overlap on every stamp where the unfailed record stands
    // at both dims; separated structurally by the dec terms
    // here against the both-dims gate there), weigh the
    // unfailed records at both dims at decoded dims (op 263 —
    // the charge twin: the same stamps weigh 160 there while
    // weighing 800 here — the charge separation), weigh the
    // FAILED records at decoded dims at natural dims (op 235
    // — the complement itself: this sum resolves op 264 +
    // op 235 against op 247 wherever every dec-gated record
    // carries an img_id, pinned 800+100==900 with one record
    // failed at 5x5 dec 3x7 img 9, 800+0==800 at nat_w 0,
    // 0+800==800 with idx 0 restamped failed, and 0+64==64 in
    // chrome — and against 836 at img_id 0 with op 247 at 800:
    // the pinned img_id separation of the img_id-gated parent),
    // and weigh the with-img_id records at decoded dims at
    // natural dims (op 247 — the img_id term: the adopted
    // idx 0 weighs the same 800 here at once — pinned overlap;
    // a failed record restamped to img_id 0 still weighs there
    // under op 235 while falling here) yet never how many
    // NATURAL bytes the records stand UNFAILED at decoded dims
    // weigh under no other term, because op 235 counts the
    // failed complement, op 247 demands an img_id, op 257 asks
    // for no decoded dims, op 262 additionally demands natural
    // dims, and op 259 counts records instead of weighing
    // them. The read is PURE (never a decode, restamp, format,
    // or dirty stamp — op 264 sums unfailed records at decoded
    // dims exactly as the failed word op 117 reports per
    // record; values probe-verified,
    // probe-batch142.c/.log op 235/op 247 pins): a fresh record
    // at zero dims weighs zero here while op 256 counts it at
    // once (the dims separation pinned below), a failed record
    // falls here while op 247 still weighs it (the complement
    // separation pinned below), and an adopted not-failed
    // record weighs here at once (pinned overlap with op 247's
    // first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 264 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 247 pinned 800, op 235 pinned 0 and op 262 pinned
    // 800 — the partition and twin overlap; idx 1 failed nat
    // 5x5 dec 3x7 img 9: 800 still with op 235 pinned 100 and
    // op 247 pinned 900 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3: 800
    // still with op 235 pinned 36 and op 247 pinned 800 — the
    // pinned img_id separation; restamps at nat 0x5 / nat 5x0
    // on the failed record: 800 still with op 235 pinned 0;
    // restamps at dec 0x9 / dec 3x0: 800 still with op 235
    // pinned 0; idx 0 restamp failed: 0 (no record stands
    // unfailed at decoded dims) with ops 235/247 pinned
    // 800/800 — the partition; chrome failed nat 4x4 dec 2x6:
    // 0 with op 235 pinned 64, op 247 pinned 64; out-of-range
    // stamps move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and only
    // an explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns to 2).
    // Ops 0-263 keep exact semantics (ops 235/247/257/259/262/263
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 264 { return unfailed_decoded_natural_image_bytes(eng); }
    // Batch 143 (#206): the per-document UNFAILED image
    // DECODED-gated DECODED BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 265 answers
    // the sum of dec_w*dec_h*4 over records with `failed == 0` AND
    // `dec_w != 0 && dec_h != 0` — NO img_id term, NO nat-nonzero
    // terms: the decoded-gated-decoded-bytes twin of
    // `unfailed_decoded_image_count` op 259, exactly as
    // `failed_decoded_decoded_image_bytes` op 236 charges
    // decoded bytes on the failed decoded gate and this sum
    // twins op 236 on the failed word — the tenth complement
    // read in the family, arriving as the decoded-charge twin
    // of batch 142's decoded-gated natural-bytes twin. Until
    // op 265 a host auditing image adoption could weigh the
    // unfailed records at decoded dims without decoded terms
    // (op 258 — the dims twin: a record at dec_w 0 still weighs
    // a zero term there while falling here — the dec
    // separation), count the unfailed records at decoded dims
    // (op 259 — the count twin: the same stamps count 1 there
    // while weighing 160 here — the count/charge separation),
    // weigh the unfailed records at both dims at decoded dims
    // (op 263 — the both-dims twin: the same stamps weigh 160
    // there while weighing 160 here — pinned overlap on every
    // stamp where the unfailed record stands at both dims;
    // separated structurally by the dec terms here against the
    // both-dims gate there), weigh the unfailed records at
    // decoded dims at natural dims (op 264 — the charge twin:
    // the same stamps weigh 800 there while weighing 160 here
    // — the charge separation), weigh the FAILED records at
    // decoded dims at decoded dims (op 236 — the complement
    // itself: this sum resolves op 265 + op 236 against op 248
    // wherever every dec-gated record carries an img_id, pinned
    // 160+84==244 with one record failed at 5x5 dec 3x7 img 9,
    // 160+0==160 at dec_w 0, 0+160==160 with idx 0 restamped
    // failed, and 0+48==48 in chrome — and against 184 at
    // img_id 0 with op 248 at 160: the pinned img_id separation
    // of the img_id-gated parent), and weigh the with-img_id
    // records at decoded dims at decoded dims (op 248 — the
    // img_id term: the adopted idx 0 weighs the same 160 here
    // at once — pinned overlap; a failed record restamped to
    // img_id 0 still weighs there under op 236 while falling
    // here) yet never how many DECODED bytes the records stand
    // UNFAILED at decoded dims weigh under no other term,
    // because op 236 counts the failed complement, op 248
    // demands an img_id, op 258 asks for no decoded dims, op
    // 263 additionally demands natural dims, and op 259 counts
    // records instead of weighing them. The read is PURE
    // (never a decode, restamp, format, or dirty stamp — op
    // 265 sums unfailed records at decoded dims exactly as the
    // failed word op 117 reports per record; values
    // probe-verified, probe-batch143.c/.log op 236/op 248 pins):
    // a fresh record at zero dims weighs zero here while op 256
    // counts it at once (the dims separation pinned below), a
    // failed record falls here while op 248 still weighs it
    // (the complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap with
    // op 248's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 265 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 248 pinned 160, op 236 pinned 0 and op 263 pinned
    // 160 — the partition and twin overlap; idx 1 failed nat
    // 5x5 dec 3x7 img 9: 160 still with op 236 pinned 84 and
    // op 248 pinned 244 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3: 160
    // still with op 236 pinned 24 and op 248 pinned 160 — the
    // pinned img_id separation; restamps at nat 0x5 / nat 5x0
    // on the failed record: 160 still with op 236 pinned 84;
    // restamps at dec 0x9 / dec 3x0: 160 still with op 236
    // pinned 0; idx 0 restamp failed: 0 (no record stands
    // unfailed at decoded dims) with ops 236/248 pinned
    // 160/160 — the partition; chrome failed nat 4x4 dec 2x6:
    // 0 with op 236 pinned 48, op 248 pinned 48; out-of-range
    // stamps move nothing); `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 and only
    // an explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns to 2).
    // Ops 0-264 keep exact semantics (ops 236/248/258/259/263/264
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 265 { return unfailed_decoded_decoded_image_bytes(eng); }
    // Batch 144 (#206): the per-document UNFAILED image
    // NATURAL-gated DECODED BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 266 answers
    // the sum of dec_w*dec_h*4 over records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` — NO img_id term, NO dec-nonzero
    // terms: the natural-gated-decoded-bytes twin of
    // `unfailed_natural_image_count` op 260, exactly as
    // `failed_natural_decoded_image_bytes` op 237 charges
    // decoded bytes on the failed natural gate and this sum
    // twins op 237 on the failed word — the eleventh complement
    // read in the family, arriving as the natural-gated twin
    // of batch 143's decoded-gated decoded-bytes twin. Until
    // op 266 a host auditing image adoption could weigh the
    // unfailed records at decoded dims without natural terms
    // (op 258 — the dims twin: a record at nat_w 0 falls here
    // while weighing a zero term there — the nat separation),
    // count the unfailed records at natural dims (op 260 —
    // the count twin: the same stamps count 1 there while
    // weighing 160 here — the count/charge separation),
    // weigh the unfailed records at both dims at decoded dims
    // (op 263 — the both-dims twin: the same stamps weigh 160
    // there while weighing 160 here — pinned overlap on every
    // stamp where the unfailed record stands at both dims;
    // separated structurally by the nat terms here against the
    // both-dims gate there), weigh the unfailed records at
    // decoded dims at decoded dims (op 265 — the gate twin:
    // the same stamps weigh 160 there while weighing 160 here
    // — pinned overlap on every stamp in this judge where the
    // unfailed record stands at both dims; separated jointly,
    // never by a figure alone here, by the nat-gated op 237
    // twin below against the dec-gated op 236 beside it at the
    // nat-zero stamps, where op 265 + op 236 == 244 == op 248
    // still partitions while op 266 + op 237 == 160 against
    // op 250 at 244), weigh the FAILED records at natural dims
    // at decoded dims (op 237 — the complement itself: this
    // sum resolves op 266 + op 237 against op 250 ONLY where
    // every nat-gated record carries decoded dims under the
    // charge, pinned 160+84==244 with one record failed at
    // nat 5x5 dec 3x7 img 9, 160+24==184 at img_id 0,
    // 160+0==160 at dec_w 0, 0+160==160 with idx 0 restamped
    // failed, and 0+48==48 in chrome — and DENIED at nat_w 0
    // and nat_h 0 on the failed record, 160+0==160 against
    // op 250 at 244: the pinned natural-gate denial), and
    // weigh the ungated total decoded bytes (op 250 — the
    // parent: the adopted idx 0 weighs the same 160 here at
    // once — pinned overlap; the nat-zero failed record still
    // weighs there at 244 while falling here) yet never how
    // many DECODED bytes the records stand UNFAILED at natural
    // dims weigh under no other term, because op 237 counts
    // the failed complement, op 250 asks for no natural dims,
    // op 258 asks for no natural dims, op 263 additionally
    // demands decoded dims, and op 260 counts records instead
    // of weighing them. The read is PURE (never a decode,
    // restamp, format, or dirty stamp — op 266 sums unfailed
    // records at decoded dims exactly as the failed word
    // op 117 reports per record; values probe-verified,
    // probe-batch144.c/.log op 237/op 240/op 250 pins): a
    // fresh record at zero dims weighs zero here while op 256
    // counts it at once (the dims separation pinned below), a
    // failed record falls here while op 250 still weighs it
    // (the complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap with
    // op 250's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 266 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 250 pinned 160, ops 237/240 pinned 0/0 and op 265
    // pinned 160 — the partition and twin overlap; idx 1
    // failed nat 5x5 dec 3x7 img 9: 160 still with ops
    // 237/240 pinned 84/84 and op 250 pinned 244 — the
    // complement and partition separations; restamp failed
    // img 0 nat 9x1 dec 2x3: 160 still with op 237 pinned 24,
    // op 240 pinned 0 and op 250 pinned 184 — the pinned
    // img_id separation on the failed side; restamps at nat
    // 0x5 / nat 5x0 on the failed record: 160 still with
    // op 237 pinned 0 and op 250 pinned 244 — the pinned
    // natural-gate denial; restamps at dec 0x9 / dec 3x0:
    // 160 still with op 237 pinned 0 and op 250 pinned 160;
    // idx 0 restamp failed: 0 (no record stands unfailed at
    // natural dims) with ops 237/240/250 pinned 160/160/160
    // — the partition; chrome failed nat 4x4 dec 2x6: 0 with
    // ops 237/240/250 pinned 48/48/48; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back to
    // the zero sum while op 256 returns to 2).
    // Ops 0-265 keep exact semantics (ops 237/240/250/258/260/263/265
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 266 { return unfailed_natural_decoded_image_bytes(eng); }
    // Batch 145 (#206): the per-document UNFAILED image
    // NATURAL-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 267 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` — NO img_id term, NO
    // dec-nonzero terms: the natural-gated-natural-bytes
    // twin of `unfailed_natural_image_count` op 260,
    // exactly as `failed_natural_natural_image_bytes`
    // op 241 charges natural bytes on the failed natural
    // gate and this sum twins op 241 on the failed word —
    // the twelfth complement read in the family, arriving
    // as the natural-charge twin of batch 144's
    // natural-gated decoded-bytes twin. Until op 267 a
    // host auditing image adoption could weigh the unfailed
    // records at natural dims without natural terms
    // (op 257 — the dims twin: a record at nat_w 0 falls
    // here while weighing a zero term there — the nat
    // separation), count the unfailed records at natural dims
    // (op 260 — the count twin: the same stamps count 1
    // there while weighing 800 here — the count/charge
    // separation), weigh the unfailed records at both dims
    // at natural dims (op 262 — the both-dims twin: the
    // same stamps weigh 800 there while weighing 800 here —
    // pinned overlap on every stamp where the unfailed
    // record stands at both dims; separated structurally
    // by the nat terms here against the both-dims gate
    // there), weigh the unfailed records at decoded dims at
    // natural dims (op 264 — the gate twin: the same stamps
    // weigh 800 there while weighing 800 here — pinned
    // overlap on every stamp in this judge where the
    // unfailed record stands at both dims; separated
    // jointly, never by a figure alone here, by the
    // nat-gated op 241 twin below against the dec-gated
    // op 235 beside it at the dec-zero stamps, where
    // op 264 + op 235 == 900 == op 247 still partitions
    // while op 267 + op 241 == 900 == op 249 also
    // partitions), weigh the unfailed records at natural
    // dims at decoded dims (op 266 — the charge twin: the
    // same stamps weigh 160 there while weighing 800 here
    // — the charge separation), weigh the FAILED records
    // at natural dims at natural dims (op 241 — the
    // complement itself: this sum resolves op 267 + op 241
    // against op 249 on EVERY stamp, pinned 800+100==900
    // with one record failed at nat 5x5 dec 3x7 img 9,
    // 800+36==836 at img_id 0, 800+0==800 at nat_w 0 and
    // nat_h 0 — the partition HOLDS at a zero term, NO
    // denial here unlike op 266 + op 237 against op 250
    // at the same stamps — 800+100==900 at dec_w 0 and
    // dec_h 0, 0+900==900 with idx 0 restamped failed, and
    // 0+64==64 in chrome), and weigh the ungated total
    // natural bytes (op 249 — the parent: the adopted
    // idx 0 weighs the same 800 here at once — pinned
    // overlap; the nat-zero failed record charges a zero
    // term there too, so the partition holds) yet never
    // how many NATURAL bytes the records stand UNFAILED at
    // natural dims weigh under no other term, because
    // op 241 counts the failed complement, op 249 asks for
    // no natural dims, op 257 asks for no natural dims,
    // op 262 additionally demands decoded dims, and op 260
    // counts records instead of weighing them. The read is
    // PURE (never a decode, restamp, format, or dirty stamp
    // — op 267 sums unfailed records at natural dims
    // exactly as the failed word op 117 reports per record;
    // values probe-verified, probe-batch145.c/.log
    // op 241/op 242/op 249 pins): a fresh record at zero
    // dims weighs zero here while op 256 counts it at once
    // (the dims separation pinned below), a failed record
    // falls here while op 249 still weighs it (the
    // complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap
    // with op 249's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 267 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 at once with op 249 pinned 800, ops 241/242
    // pinned 0/0 and op 262 pinned 800 — the partition and
    // twin overlap; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 800 still with ops 241/242 pinned 100/100 and op 249
    // pinned 900 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 800 still with op 241 pinned 36, op 242 pinned 0 and
    // op 249 pinned 836 — the pinned img_id separation on
    // the failed side; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 800 still with op 241 pinned 0
    // and op 249 pinned 800 — the partition holds at a
    // zero term, NO denial; restamps at dec 0x9 / dec
    // 3x0: 800 still with op 241 pinned 100 and op 249
    // pinned 900 — the dec separation, inverted (NO dec
    // terms here); idx 0 restamp failed: 0 (no record
    // stands unfailed at natural dims) with ops
    // 241/242/249 pinned 900/900/900 — the partition;
    // chrome failed nat 4x4 dec 2x6: 0 with ops
    // 241/242/249 pinned 64/64/64; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns
    // to 2).
    // Ops 0-266 keep exact semantics (ops 241/242/249/257/260/262/264/266
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 267 { return unfailed_natural_natural_image_bytes(eng); }
    // Batch 146 (#206): the per-document UNFAILED image
    // IMG_ID-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 268 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND `img_id != 0`
    // — NO nat-nonzero terms, NO dec-nonzero terms: the
    // img_id-gated-natural-bytes twin of
    // `id_natural_image_bytes` op 244 on the failed word,
    // exactly as `failed_id_natural_image_bytes` op 225
    // charges natural bytes on the failed img_id gate and
    // this sum twins op 225 on the failed word — the
    // thirteenth complement read in the family, arriving
    // as the img_id-gated twin of batch 145's natural-gated
    // natural-bytes twin. Until op 268 a host auditing
    // image adoption could weigh the unfailed records at
    // natural dims without any identity term (op 267 — the
    // natural-gated twin: the same stamps weigh 800 there
    // while weighing 800 here — pinned overlap on every
    // stamp where the unfailed record carries an img_id at
    // natural dims; separated structurally by the img_id
    // term here against the natural-dims gate there, and
    // pinned apart on the img_id-0 FAILED neighbour beside
    // it: op 267 + op 241 == 836 == op 249 while
    // op 268 + op 225 == 800 == op 244 at the same stamp —
    // the img_id separation), weigh the FAILED records with
    // an img_id at natural dims (op 225 — the complement
    // itself: this sum resolves op 268 + op 225 against
    // op 244 on EVERY stamp, pinned 800+100==900 with one
    // record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at
    // img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighs 0 under op 244 too —
    // 800+0==800 at nat_w 0 and nat_h 0 (zero-term stamps,
    // again NO denial) — 800+100==900 at dec_w 0 and dec_h 0,
    // 0+900==900 with idx 0 restamped failed, and 0+64==64
    // in chrome), weigh the with-img_id natural bytes
    // (op 244 — the parent: the adopted idx 0 weighs the
    // same 800 here at once — pinned overlap; the img_id-0
    // failed record falls out of op 244 too, so the
    // partition holds where op 267's parent op 249 weighs
    // 836), weigh the unfailed records at natural dims
    // without an identity term (op 257 — the ungated twin:
    // identical figures on every stamp in this judge where
    // the unfailed record carries an img_id at natural dims;
    // separated jointly by the img_id-gated op 225 twin here
    // against the ungated charge there at the img_id-0
    // stamps), count the unfailed records at natural dims
    // (op 260 — the count twin: the same stamps count 1
    // there while weighing 800 here — the count/charge
    // separation), and weigh the unfailed records at
    // natural dims at decoded dims (op 266 — the charge
    // twin: the same stamps weigh 160 there while weighing
    // 800 here — the charge separation) yet never how many
    // NATURAL bytes the records stand UNFAILED WITH an
    // img_id weigh under no other term, because op 225
    // counts the failed complement, op 244 asks for no
    // failed word, op 267 asks for natural dims instead of
    // an identity, and op 257 asks for no identity term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 268 sums unfailed records with an
    // img_id exactly as the failed word op 117 and the
    // img_id word op 112 report per record; values
    // probe-verified, probe-batch146.c/.log op 225/op 244
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 256 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 244
    // still weighs it (the complement separation pinned
    // below), and an adopted not-failed record weighs here
    // at once (pinned overlap with op 244's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 268 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 at once with op 244 pinned 800, op 225 pinned 0
    // and op 267 pinned 800 — the partition and twin
    // overlap; idx 1 failed nat 5x5 dec 3x7 img 9: 800
    // still with op 225 pinned 100 and op 244 pinned 900 —
    // the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 800 still with op 225
    // pinned 0, op 244 pinned 800 and op 241 pinned 36 —
    // the partition HOLDS at img_id 0, NO denial, the pinned
    // img_id separation against op 267/op 249 beside it;
    // restamps at nat 0x5 / nat 5x0 on the failed record:
    // 800 still with op 225 pinned 0 and op 244 pinned 800 —
    // the partition holds at a zero term, NO denial;
    // restamps at dec 0x9 / dec 3x0: 800 still with op 225
    // pinned 100 and op 244 pinned 900 — the dec separation,
    // inverted (NO dec terms here); idx 0 restamp failed: 0
    // (no record stands unfailed with an img_id) with ops
    // 225/244 pinned 900/900 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 225/244 pinned 64/64;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero sum while op 256
    // returns to 2).
    // Ops 0-267 keep exact semantics (ops 225/241/244/249/257/260/266/267
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 268 { return unfailed_id_natural_image_bytes(eng); }
    // Batch 147 (#206): the per-document UNFAILED image
    // IMG_ID-gated DECODED BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 269 answers the sum of dec_w*dec_h*4
    // over records with `failed == 0` AND `img_id != 0`
    // — NO nat-nonzero terms, NO dec-nonzero terms: the
    // img_id-gated-decoded-bytes twin of
    // `id_decoded_image_bytes` op 245 on the failed word,
    // exactly as `failed_id_decoded_image_bytes` op 224
    // charges decoded bytes on the failed img_id gate and
    // this sum twins op 224 on the failed word — the
    // fourteenth complement read in the family, arriving
    // as the decoded-charge twin of batch 146's
    // img_id-gated natural-bytes twin. Until op 269 a host
    // auditing image adoption could weigh the unfailed
    // records at natural dims at decoded dims (op 266 — the
    // natural-gated twin: the same stamps weigh 160 there
    // while weighing 160 here — pinned overlap on every
    // stamp where the unfailed record carries an img_id at
    // natural dims; separated structurally by the img_id
    // term here against the natural-dims gate there, and
    // pinned apart on the img_id-0 FAILED neighbour: op 266
    // + op 237 == 160 against op 250 at 184 (denial) while
    // op 269 + op 224 == 160 == op 245 at 160 (partition
    // holds), and on the nat-zero restamps: op 269 + op 224
    // == 244 == op 245 stands in full at 244 while op 266
    // stands at 160), weigh the unfailed records with an
    // img_id at natural dims (op 268 — the charge twin: the
    // same stamps weigh 800 there while weighing 160 here —
    // the charge separation), weigh the FAILED records with
    // an img_id at decoded dims (op 224 — the complement
    // itself: this sum resolves op 269 + op 224 against
    // op 245 on EVERY stamp, pinned 160+84==244 with one
    // record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
    // img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighs 0 under op 245 too (its
    // 24 decoded bytes weigh under op 236/op 250 — 24/184 —
    // while standing 0 here) — 160+84==244 at nat_w 0 and
    // nat_h 0 (NO nat terms — the complement stands in full)
    // — 160+0==160 at dec_w 0 and dec_h 0 (zero-term stamps,
    // again NO denial) — 0+160==160 with idx 0 restamped
    // failed, and 0+48==48 in chrome), weigh the with-img_id
    // decoded bytes (op 245 — the parent: the adopted idx 0
    // weighs the same 160 here at once — pinned overlap; the
    // img_id-0 failed record falls out of op 245 too, so the
    // partition holds where op 266's parent op 250 weighs
    // 184), weigh the unfailed records at decoded dims
    // without an identity term (op 258 — the ungated twin:
    // identical figures on every stamp in this judge where
    // the unfailed record carries an img_id at natural dims;
    // separated jointly by the img_id-gated op 224 twin here
    // against the ungated charge there at the img_id-0
    // stamps), count the unfailed records at decoded dims
    // (op 259 — the count twin: the same stamps count 1
    // there while weighing 160 here — the count/charge
    // separation), and weigh the unfailed records with an
    // img_id at natural dims (op 268 — see above) yet never
    // how many DECODED bytes the records stand UNFAILED WITH
    // an img_id weigh under no other term, because op 224
    // counts the failed complement, op 245 asks for no
    // failed word, op 266 asks for natural dims instead of
    // an identity, and op 258 asks for no identity term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 269 sums unfailed records with an
    // img_id exactly as the failed word op 117 and the
    // img_id word op 112 report per record; values
    // probe-verified, probe-batch147.c/.log op 224/op 245
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 256 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 245
    // still weighs it (the complement separation pinned
    // below), and an adopted not-failed record weighs here
    // at once (pinned overlap with op 245's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 269 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 160 at once with op 245 pinned 160, op 224 pinned 0
    // and op 268 pinned 800 — the partition, twin overlap
    // and charge separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 160 still with op 224 pinned 84 and op 245
    // pinned 244 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 160 still with op 224 pinned 0, op 245 pinned 160 and
    // op 241 pinned 36 — the partition HOLDS at img_id 0,
    // NO denial, the pinned img_id separation against
    // op 266/op 250 beside it; restamps at nat 0x5 / nat 5x0
    // on the failed record: 160 still in full with op 224
    // pinned 84 and op 245 pinned 244 — the partition holds
    // and the complement stands (NO nat terms here);
    // restamps at dec 0x9 / dec 3x0: 160 still with op 224
    // pinned 0 and op 245 pinned 160 — the partition holds
    // at a zero term, NO denial (the dec-zero charge falls
    // on the complement, not here); idx 0 restamp failed: 0
    // (no record stands unfailed with an img_id) with ops
    // 224/245 pinned 160/160 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 224/245 pinned 48/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero sum while op 256
    // returns to 2).
    // Ops 0-268 keep exact semantics (ops 224/236/241/245/249/250/258/259/263/265/266/268
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 269 { return unfailed_id_decoded_image_bytes(eng); }
    // Batch 148 (#206): the per-document UNFAILED image
    // IMG_ID-gated COUNT, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 270 answers the count of records
    // with `failed == 0` AND `img_id != 0` — NO
    // nat-nonzero terms, NO dec-nonzero terms: the
    // img_id-gated-count twin of `id_image_count` op 243
    // on the failed word, exactly as
    // `failed_id_image_count` op 222 counts on the failed
    // img_id gate and this count twins op 222 on the
    // failed word — the fifteenth complement read in the
    // family, arriving as the count twin of batch 147's
    // img_id-gated decoded-bytes twin. Until op 270 a host
    // auditing image adoption could count the unfailed
    // records without an identity term (op 256 — the
    // ungated twin: the same stamps count 2 there while
    // counting 1 here on a fresh load's adopted record;
    // separated structurally by the img_id term here
    // against the ungated count there, and pinned apart
    // on the fresh load: op 256 counts 2/1 at once while
    // this count stands at 0/0), weigh the unfailed
    // records with an img_id at natural dims (op 268 —
    // the natural-charge twin: the same stamps weigh
    // 800 there while counting 1 here), weigh the
    // unfailed records with an img_id at decoded dims
    // (op 269 — the decoded-charge twin: the same
    // stamps weigh 160 there while counting 1 here),
    // count the FAILED records with an img_id (op 222 —
    // the complement itself: this count resolves
    // op 270 + op 222 against op 243 on EVERY stamp,
    // pinned 1+1==2 with one record failed at nat 5x5
    // dec 3x7 img 9, 1+0==1 at img_id 0 — the partition
    // HOLDS, NO denial: the img_id-0 failed record
    // counts 0 under op 243 too (its 1 failed count
    // weighs under op 211 while standing 0 here) —
    // 1+1==2 at nat_w 0 and nat_h 0 (NO nat terms — the
    // complement stands in full) — 1+1==2 at dec_w 0
    // and dec_h 0 (NO dec terms here — the dec-zero
    // charge falls on the decoded-charge twins: op 224
    // falls to 0 while this partition stands at 2) —
    // 0+2==2 with idx 0 restamped failed, and 0+1==1 in
    // chrome), count the with-img_id records (op 243 —
    // the parent: the adopted idx 0 counts the same 1
    // here at once — pinned overlap; the img_id-0
    // failed record falls out of op 243 too, so the
    // partition holds), count the unfailed records at
    // decoded dims (op 259 — the decoded-gated twin:
    // identical figures on every stamp in this judge
    // where the unfailed record carries an img_id at
    // decoded dims; separated jointly by the
    // img_id-gated op 222 twin here against the
    // decoded-gated count there at the dec-zero
    // stamps), and count the unfailed records at
    // natural dims (op 260 — the natural-gated twin:
    // identical figures where the unfailed record
    // carries an img_id at natural dims) yet never how
    // many records stand UNFAILED WITH an img_id under
    // no other term, because op 222 counts the failed
    // complement, op 243 asks for no failed word,
    // op 256 asks for no identity term, and op 268/op 269
    // weigh bytes instead of counting.
    // The read is PURE (never a decode, restamp, format,
    // or dirty stamp — op 270 counts unfailed records
    // with an img_id exactly as the failed word op 117
    // and the img_id word op 112 report per record;
    // values probe-verified, probe-batch148.c/.log
    // op 222/op 243 pins): a fresh record at img_id 0
    // counts zero here while op 256 counts it at once
    // (the img_id separation pinned below), a failed
    // record falls here while op 243 still counts it
    // (the complement separation pinned below), and an
    // adopted not-failed record counts here at once
    // (pinned overlap with op 243's first 1).
    // Lifecycle (probe-verified): a fresh load counts
    // zero everywhere (img_id/nat/dec all 0, failed 0 —
    // page 0, chrome 0, while op 256 stands at 2/1); a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 270 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8
    // img 7: 1 at once with op 243 pinned 1, op 222
    // pinned 0 and op 269 pinned 160 — the partition,
    // twin overlap and charge separation; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 1 still with op 222 pinned
    // 1 and op 243 pinned 2 — the complement and
    // partition separations; restamp failed img 0
    // nat 9x1 dec 2x3: 1 still with op 222 pinned 0,
    // op 243 pinned 1 and op 241 pinned 36 — the
    // partition HOLDS at img_id 0, NO denial, the
    // pinned img_id separation against op 269/op 245
    // beside it; restamps at nat 0x5 / nat 5x0 on the
    // failed record: 1 still in full each with op 222
    // pinned 1 and op 243 pinned 2 — the partition
    // holds and the complement stands (NO nat terms
    // here); restamps at dec 0x9 / dec 3x0: 1 still
    // each with op 222 pinned 1 and op 243 pinned 2 —
    // the partition holds in full (NO dec terms here —
    // the dec-zero charge falls on the complement's
    // decoded-charge twins, not here); idx 0 restamp
    // failed: 0 (no record stands unfailed with an
    // img_id) with ops 222/243 pinned 2/2 — the
    // partition; chrome failed nat 4x4 dec 2x6: 0 with
    // ops 222/243 pinned 1/1; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the zero count while op 256
    // returns to 2).
    // Ops 0-269 keep exact semantics (ops 222/224/236/241/243/245/249/250/256/259/260/261/268/269
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 270 { return unfailed_id_image_count(eng); }
    // Batch 149 (#206): the per-document UNFAILED image
    // IMG_ID+DECODED-gated COUNT, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 271 answers the count of records
    // with `failed == 0` AND `img_id != 0` AND decoded
    // dims both nonzero — NO nat-nonzero terms: the
    // decoded-gated-count twin of `id_decoded_image_count`
    // op 246 on the failed word, exactly as
    // `failed_id_decoded_image_count` op 223 counts on the
    // failed img_id+decoded gate and this count twins
    // op 223 on the failed word — the sixteenth complement
    // read in the family, arriving as the decoded-gated
    // twin of batch 148's img_id-gated count twin. Until
    // op 271 a host auditing image adoption could count the
    // unfailed records without an identity term (op 256 —
    // the ungated twin: the same stamps count 2 there while
    // counting 1 here on a fresh load's adopted record;
    // separated structurally by the img_id+dec terms here
    // against the ungated count there, and pinned apart on
    // the fresh load: op 256 counts 2/1 at once while this
    // count stands at 0/0), count the unfailed records at
    // decoded dims (op 259 — the decoded-gated twin:
    // identical figures on every stamp in this judge where
    // the unfailed record carries an img_id at decoded
    // dims; separated jointly by the img_id+decoded-gated
    // op 223 twin here against the decoded-gated count
    // there at the dec-zero stamps of the failed neighbour),
    // count the unfailed records with an img_id (op 270 —
    // the img_id-gated twin: identical figures on every
    // stamp in this judge where the unfailed record stands
    // at decoded dims; separated jointly by the
    // img_id+decoded-gated op 223 twin here against the
    // img_id-gated count there at the dec-zero stamps:
    // op 270 stands at 1 in full while op 246 falls to 1
    // and op 223 stands at 0), weigh the unfailed records
    // with an img_id at decoded dims (op 269 — the
    // decoded-charge twin: the same stamps weigh 160 there
    // while counting 1 here), count the FAILED records
    // with an img_id at decoded dims (op 223 — the
    // complement itself: this count resolves
    // op 271 + op 223 against op 246 on EVERY stamp,
    // pinned 1+1==2 with one record failed at nat 5x5
    // dec 3x7 img 9, 1+0==1 at img_id 0 — the partition
    // HOLDS, NO denial: the img_id-0 failed record counts
    // 0 under op 246 too (its 1 failed count weighs under
    // op 211 while standing 0 here), beside op 270 + op
    // 222 == 1 == op 243 and op 269 + op 224 == 160 == op
    // 245 partitioning at the same stamp — 1+1==2 at
    // nat_w 0 and nat_h 0 (NO nat terms — the complement
    // stands in full) — 1+0==1 at dec_w 0 and dec_h 0
    // (the dec-zero charge falls on BOTH counts alike:
    // op 223 falls to 0 and op 246 falls to 1, zero-term
    // stamps, NO denial — unlike op 270 whose parent
    // op 243 stands full at 2 at the same stamps) —
    // 0+1==1 with idx 0 restamped failed (idx 0 failed at
    // dec 5x8 counts under op 223/op 246 while idx 1
    // failed at dec_h 0 falls out of both, beside
    // op 270 + op 222 == 0+2==2 == op 243 at 2), and
    // 0+1==1 in chrome), and count the with-img_id records
    // at decoded dims (op 246 — the parent: the adopted
    // idx 0 counts the same 1 here at once — pinned
    // overlap; the img_id-0 failed record falls out of
    // op 246 too, so the partition holds) yet never how
    // many records stand UNFAILED WITH an img_id AT
    // DECODED DIMS, because op 223 counts the failed
    // complement, op 246 asks for no failed word, op 259
    // asks for no identity term, and op 270 asks for no
    // decoded-dims term.
    // The read is PURE (never a decode, restamp, format,
    // or dirty stamp — op 271 counts unfailed records with
    // an img_id at decoded dims exactly as the failed word
    // op 117, the img_id word op 112 and the decoded-dims
    // words ops 115/116 report per record; values
    // probe-verified, probe-batch149.c/.log op 223/op 246
    // pins): a fresh record at img_id 0 counts zero here
    // while op 256 counts it at once (the img_id+dec
    // separation pinned below), a failed record falls here
    // while op 246 still counts it (the complement
    // separation pinned below), and an adopted not-failed
    // record at decoded dims counts here at once (pinned
    // overlap with op 246's first 1).
    // Lifecycle (probe-verified): a fresh load counts
    // zero everywhere (img_id/nat/dec all 0, failed 0 —
    // page 0, chrome 0, while op 256 stands at 2/1); a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 271 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8
    // img 7: 1 at once with op 246 pinned 1, op 223
    // pinned 0 and op 269 pinned 160 — the partition,
    // twin overlap and charge separation; idx 1 failed
    // nat 5x5 dec 3x7 img 9: 1 still with op 223 pinned
    // 1 and op 246 pinned 2 — the complement and
    // partition separations; restamp failed img 0
    // nat 9x1 dec 2x3: 1 still with op 223 pinned 0,
    // op 246 pinned 1 and op 241 pinned 36 — the
    // partition HOLDS at img_id 0, NO denial; restamps
    // at nat 0x5 / nat 5x0 on the failed record: 1 still
    // in full each with op 223 pinned 1 and op 246
    // pinned 2 — the partition holds and the complement
    // stands (NO nat terms here); restamps at dec 0x9 /
    // dec 3x0 on the failed record: 1 still each with
    // op 223 pinned 0 and op 246 pinned 1 — the dec-zero
    // charge falls on BOTH counts alike (zero-term
    // stamps, partition 1+0==1 holds beside op 270 +
    // op 222 == 2); idx 0 restamp failed: 0 (no record
    // stands unfailed with an img_id at decoded dims —
    // idx 0 failed at dec 5x8 counts under op 223/op 246,
    // idx 1 failed at dec_h 0 falls out of both) with
    // ops 223/246 pinned 1/1 — the partition 0+1==1
    // beside op 270 + op 222 == 0+2==2; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 223/246 pinned 1/1;
    // out-of-range stamps move nothing); `dom_reset`
    // clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to
    // the zero count while op 256 returns to 2).
    // Ops 0-270 keep exact semantics (ops 223/224/236/241/243/245/246/249/250/256/259/260/261/268/269/270
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 271 { return unfailed_id_decoded_image_count(eng); }
    // Batch 150 (#206): the per-document UNFAILED image
    // IMG_ID+DECODED-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 272 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND `img_id != 0` AND
    // decoded dims both nonzero — NO nat-nonzero terms
    // (a zero natural dim charges a zero term): the
    // natural-bytes twin of
    // `unfailed_id_decoded_image_count` op 271 on the charge,
    // exactly as `failed_id_decoded_natural_image_bytes`
    // op 238 weighs natural bytes on the failed
    // img_id+decoded gate and this sum twins op 238 on the
    // failed word — the seventeenth complement read in the
    // family, arriving as the natural-bytes twin of batch
    // 149's count twin. Until op 272 a host auditing image
    // adoption could weigh the unfailed records without an
    // identity/decoded term (op 257 — the ungated twin: the
    // same stamps weigh 800 there while weighing 800 here on
    // the adopted record; separated structurally by the
    // img_id+dec terms here), weigh the unfailed records at
    // decoded dims at natural dims (op 264 — identical
    // figures here where the unfailed record carries an
    // img_id at decoded dims; separated jointly by the
    // img_id+decoded-gated op 238 twin here), weigh the
    // unfailed records with an img_id at natural dims
    // (op 268 — identical figures here where the unfailed
    // record stands at decoded dims; separated jointly by
    // the op 238 twin here at the dec-zero stamps), count
    // the unfailed records with an img_id at decoded dims
    // (op 271 — the count twin: the same stamps count 1 there
    // while weighing 800 here), weigh the unfailed records
    // with an img_id at decoded dims (op 269 — the
    // decoded-charge twin: the same stamps weigh 160 there
    // while weighing 800 here), weigh the FAILED records
    // with an img_id at decoded dims at natural dims
    // (op 238 — the complement itself: this sum resolves
    // op 272 + op 238 against op 247 on EVERY stamp, pinned
    // 800+100==900 with one record failed at nat 5x5
    // dec 3x7 img 9, 800+0==800 at img_id 0 — the partition
    // HOLDS, NO denial: the img_id-0 failed record weighing 0
    // natural bytes under op 247 too falls both sums alike
    // (its 36 natural bytes weigh under op 241/op 249), beside
    // op 271 + op 223 == 1 == op 246 and op 269 + op 224 ==
    // 160 == op 245 partitioning at the same stamps —
    // 800+0==800 at nat_w 0 and nat_h 0 (the failed record
    // charges a zero natural term under op 238 and falls
    // op 247 too — NO nat-nonzero term here, idx 0 alone
    // stands) — 800+0==800 at dec_w 0 and dec_h 0 (the
    // dec-zero charge falls on BOTH sums alike: op 238 falls
    // to 0 and op 247 falls to 800, zero-term stamps, NO
    // denial — unlike op 268 whose parent op 244 stands full
    // at 900 at the same stamps) — 0+800==800 with idx 0
    // restamped failed (idx 0 failed at dec 5x8 weighs under
    // op 238/op 247, idx 1 failed at dec_h 0 falls out of
    // both, beside op 271 + op 223 == 0+1==1 == op 246 at 1),
    // and 0+64==64 in chrome), and weigh the with-img_id
    // records at decoded dims at natural dims (op 247 — the
    // parent: the adopted idx 0 weighs the same 800 here at
    // once — pinned overlap; the img_id-0 failed record falls
    // out of op 247 too, so the partition holds) yet never
    // how many NATURAL bytes stand UNFAILED WITH an img_id AT
    // DECODED DIMS, because op 238 counts the failed
    // complement, op 247 asks for no failed word, op 257 asks
    // for no identity/decoded terms, op 264 asks for no
    // identity term, op 268 asks for no decoded-dims term,
    // and op 271 counts records without weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 272 sums unfailed records with an
    // img_id at decoded dims at natural dims exactly as the
    // failed word op 117, the img_id word op 112 and the
    // nat/dec dims words ops 113/114/115/116 report per
    // record; values probe-verified, probe-batch150.c/.log
    // op 238/op 247 pins): a fresh record at img_id 0 weighs
    // zero here while op 257 weighs it at once (the
    // img_id+dec separation pinned below), a failed record
    // falls here while op 247 still weighs it (the complement
    // separation pinned below), and an adopted not-failed
    // record at decoded dims weighs here at once (pinned
    // overlap with op 247's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 272 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 800 at once
    // with op 247 pinned 800, op 238 pinned 0 and op 271
    // pinned 1 — the partition, twin overlap and
    // count/charge separation; idx 1 failed nat 5x5
    // dec 3x7 img 9: 800 still with op 238 pinned 100 and
    // op 247 pinned 900 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 800 still with op 238 pinned 0, op 247 pinned 800 and
    // op 241 pinned 36 — the partition HOLDS at img_id 0, NO
    // denial; restamps at nat 0x5 / nat 5x0 on the failed
    // record: 800 still in full each with op 238 pinned 0
    // and op 247 pinned 800 — the partition holds, the
    // failed record charging a zero natural term;
    // restamps at dec 0x9 / dec 3x0 on the failed record:
    // 800 still each with op 238 pinned 0 and op 247 pinned
    // 800 — the dec-zero charge falls on BOTH sums alike
    // (zero-term stamps, partition 800+0==800 holds beside
    // op 271 + op 223 == 1); idx 0 restamp failed: 0 (no
    // record stands unfailed with an img_id at decoded dims
    // — idx 0 failed at dec 5x8 weighs under op 238/op 247,
    // idx 1 failed at dec_h 0 falls out of both) with ops
    // 238/247 pinned 800/800 — the partition 0+800==800
    // beside op 271 + op 223 == 0+1==1; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 238/247 pinned 64/64;
    // out-of-range stamps move nothing); `dom_reset`
    // clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps
    // fresh records in that document (back to the zero sum
    // while op 256 returns to 2).
    // Ops 0-271 keep exact semantics (ops 223/224/236/238/241/243/245/246/247/249/250/256/257/259/260/261/264/268/269/270/271
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 272 { return unfailed_id_decoded_natural_image_bytes(eng); }
    // Batch 151 (#206): the per-document UNFAILED image
    // IMG_ID+DECODED-gated DECODED BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 273 answers the sum of dec_w*dec_h*4
    // over records with `failed == 0` AND `img_id != 0` AND
    // decoded dims both nonzero — NO nat-nonzero terms:
    // the decoded-bytes twin of
    // `unfailed_id_decoded_natural_image_bytes` op 272 on
    // the charge, exactly as
    // `failed_id_decoded_decoded_image_bytes` op 239 weighs
    // decoded bytes on the failed img_id+decoded gate and
    // this sum twins op 239 on the failed word — the
    // eighteenth complement read in the family, arriving as
    // the decoded-bytes twin of batch 150's natural-bytes
    // twin. Until op 273 a host auditing image adoption
    // could weigh the unfailed records without an
    // identity/decoded term (op 258 — the ungated twin: the
    // same stamps weigh 160 there while weighing 160 here on
    // the adopted record; separated structurally by the
    // img_id+dec terms here), weigh the unfailed records
    // with an img_id without a decoded term (op 269 — the
    // img_id-gated decoded-bytes twin: identical figures
    // here where the unfailed record stands at decoded
    // dims; separated jointly by the op 239 twin here at
    // the dec-zero stamps), weigh the unfailed
    // img_id+decoded records at natural dims (op 272 — the
    // natural-charge twin: the same stamps weigh 800 there
    // while weighing 160 here), count the unfailed records
    // with an img_id at decoded dims (op 271 — the count
    // twin: the same stamps count 1 there while weighing
    // 160 here), weigh the FAILED records with an img_id at
    // decoded dims at decoded dims (op 239 — the complement
    // itself: this sum resolves op 273 + op 239 against
    // op 248 on EVERY stamp, pinned 160+84==244 with one
    // record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
    // img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighing 0 decoded bytes under
    // op 248 too falls both sums alike (its 24 decoded
    // bytes weigh under op 236/op 250), beside op 272 +
    // op 238 == 800 == op 247 and op 269 + op 224 == 160 ==
    // op 245 partitioning at the same stamps — 160+84==244
    // at nat_w 0 and nat_h 0 (the failed record still
    // charges its decoded bytes in full under op 239/op
    // 248 — NO nat-nonzero term here, both records stand) —
    // 160+0==160 at dec_w 0 and dec_h 0 (the dec-zero charge
    // falls on BOTH sums alike: op 239 falls to 0 and op
    // 248 falls to 160, zero-term stamps, NO denial) —
    // 0+160==160 with idx 0 restamped failed (idx 0 failed
    // at dec 5x8 weighs under op 239/op 248, idx 1 failed
    // at dec_h 0 falls out of both, beside op 272 + op 238
    // == 0+800==800 == op 247 at 800), and 0+48==48 in
    // chrome), and weigh the with-img_id records at decoded
    // dims at decoded dims (op 248 — the parent: the adopted
    // idx 0 weighs the same 160 here at once — pinned
    // overlap; the img_id-0 failed record falls out of
    // op 248 too, so the partition holds) yet never how
    // many DECODED bytes stand UNFAILED WITH an img_id AT
    // DECODED DIMS, because op 239 counts the failed
    // complement, op 248 asks for no failed word, op 258
    // asks for no identity/decoded terms, op 269 asks for
    // no decoded-dims term, and op 272 charges natural dims
    // instead of decoded dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 273 sums unfailed records with an
    // img_id at decoded dims at decoded dims exactly as the
    // failed word op 117, the img_id word op 112 and the
    // nat/dec dims words ops 113/114/115/116 report per
    // record; values probe-verified, probe-batch151.c/.log
    // op 239/op 248 pins): a fresh record at img_id 0 weighs
    // zero here while op 258 weighs it at once (the
    // img_id+dec separation pinned below), a failed record
    // falls here while op 248 still weighs it (the complement
    // separation pinned below), and an adopted not-failed
    // record at decoded dims weighs here at once (pinned
    // overlap with op 248's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 273 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 160 at once
    // with op 248 pinned 160, op 239 pinned 0 and op 272
    // pinned 800 — the partition, twin overlap and
    // charge separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 160 still with op 239 pinned 84 and op 248
    // pinned 244 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 160 still with op 239 pinned 0, op 248 pinned 160 and
    // op 241 pinned 36 — the partition HOLDS at img_id 0, NO
    // denial; restamps at nat 0x5 / nat 5x0 on the failed
    // record: 160 still with op 239 pinned 84 and op 248
    // pinned 244 — the partition holds in full, the failed
    // record charging its decoded bytes under both sums
    // (NO nat terms here); restamps at dec 0x9 / dec 3x0 on
    // the failed record: 160 still each with op 239 pinned
    // 0 and op 248 pinned 160 — the dec-zero charge falls
    // on BOTH sums alike (zero-term stamps, partition
    // 160+0==160 holds beside op 272 + op 238 == 800);
    // idx 0 restamp failed: 0 (no record stands unfailed
    // with an img_id at decoded dims — idx 0 failed at
    // dec 5x8 weighs under op 239/op 248, idx 1 failed at
    // dec_h 0 falls out of both) with ops 239/248 pinned
    // 160/160 — the partition 0+160==160 beside op 272 +
    // op 238 == 0+800==800; chrome failed nat 4x4 dec 2x6:
    // 0 with ops 239/248 pinned 48/48; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns
    // to 2).
    // Ops 0-272 keep exact semantics (ops 224/236/238/239/241/243/245/246/247/248/249/250/256/257/258/259/260/261/264/265/268/269/270/271/272
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 273 { return unfailed_id_decoded_decoded_image_bytes(eng); }
    // Batch 152 (#206): the per-document UNFAILED image
    // IMG_ID+NATURAL-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 274 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND `img_id != 0` AND
    // natural dims both nonzero — NO dec-nonzero terms:
    // the natural-gated twin of
    // `unfailed_id_natural_image_bytes` op 268 on the gate,
    // exactly as
    // `failed_id_natural_natural_image_bytes` op 242 weighs
    // natural bytes on the failed img_id+natural gate and
    // this sum twins op 242 on the failed word — the
    // nineteenth complement read in the family, arriving as
    // the natural-gated twin of batch 146's img_id-gated
    // twin. Until op 274 a host auditing image adoption
    // could weigh the unfailed records without an
    // identity/natural term (op 257 — the ungated twin: the
    // same stamps weigh 800 there while weighing 800 here on
    // the adopted record; separated structurally by the
    // img_id+nat terms here), weigh the unfailed records
    // with an img_id without a natural-dims term (op 268 —
    // the img_id-gated natural-bytes twin: identical figures
    // here where the unfailed record stands at natural
    // dims; separated jointly by the op 242 twin here at
    // the nat-zero stamps), weigh the unfailed
    // img_id+decoded records at natural dims (op 272 — the
    // decoded-gated twin: identical figures here where the
    // unfailed record stands at decoded dims; separated
    // jointly by the op 242 twin here at the dec-zero
    // stamps), weigh the unfailed img_id+decoded records at
    // decoded dims (op 273 — the decoded-charge twin: the
    // same stamps weigh 160 there while weighing 800 here),
    // weigh the FAILED records with an img_id at natural
    // dims at natural dims (op 242 — the complement itself:
    // this sum resolves op 274 + op 242 against op 244 on
    // EVERY stamp, pinned 800+100==900 with one record
    // failed at nat 5x5 dec 3x7 img 9, 800+0==800 at img_id
    // 0 — the partition HOLDS, NO denial: the img_id-0
    // failed record weighing 0 natural bytes under op 244
    // too falls both sums alike (its 36 natural bytes weigh
    // under op 241/op 249), beside op 273 + op 239 == 160
    // == op 248 and op 268 + op 225 == 800 == op 244
    // partitioning at the same stamps — 800+0==800 at nat_w
    // 0 and nat_h 0 (the nat-zero charge falls on BOTH sums
    // alike: op 242 falls to 0 and op 244 falls to 800,
    // zero-term stamps, NO denial) — 800+100==900 at dec_w
    // 0 and dec_h 0 (the failed record still charges its
    // natural bytes in full under op 242/op 244 — NO
    // dec-nonzero term here, both records stand) —
    // 0+900==900 with idx 0 restamped failed (both failed
    // records weigh under op 242/op 244, idx 1 behind
    // dec_h 0 standing here because no dec term gates this
    // sum, beside op 273 + op 239 == 0+160==160 == op 248),
    // and 0+64==64 in chrome), and weigh the with-img_id
    // records at natural dims at natural dims (op 244 — the
    // parent: the adopted idx 0 weighs the same 800 here at
    // once — pinned overlap; the img_id-0/nat-zero failed
    // records fall out of op 244 too, so the partition
    // holds) yet never how many NATURAL bytes stand
    // UNFAILED WITH an img_id AT NATURAL DIMS, because
    // op 242 counts the failed complement, op 244 asks for
    // no failed word, op 257 asks for no identity/natural
    // terms, op 268 asks for no natural-dims term, and
    // op 273 charges decoded dims instead of natural dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 274 sums unfailed records with an
    // img_id at natural dims at natural dims exactly as the
    // failed word op 117, the img_id word op 112 and the
    // nat/dec dims words ops 113/114/115/116 report per
    // record; values probe-verified, probe-batch152.c/.log
    // op 242/op 244 pins): a fresh record at img_id 0 weighs
    // zero here while op 257 weighs it at once (the
    // img_id+nat separation pinned below), a failed record
    // falls here while op 244 still weighs it (the complement
    // separation pinned below), and an adopted not-failed
    // record at natural dims weighs here at once (pinned
    // overlap with op 244's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 274 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 800 at once
    // with op 244 pinned 800, op 242 pinned 0 and op 273
    // pinned 160 — the partition, twin overlap and charge
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 800
    // still with op 242 pinned 100 and op 244 pinned 900 —
    // the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 800 still with op 242
    // pinned 0, op 244 pinned 800 and op 241 pinned 36 —
    // the partition HOLDS at img_id 0, NO denial; restamps
    // at nat 0x5 / nat 5x0 on the failed record: 800 still
    // with op 242 pinned 0 and op 244 pinned 800 — the
    // nat-zero charge falls on BOTH sums alike, zero-term
    // stamps, beside op 273 standing at 160 (NO dec terms
    // gate op 273's twin pairing here); restamps at dec
    // 0x9 / dec 3x0 on the failed record: 800 still each
    // with op 242 pinned 100 and op 244 pinned 900 — the
    // failed record standing in full under both sums
    // (NO dec terms here, partition 800+100==900 holds
    // beside op 273 + op 239 == 160);
    // idx 0 restamp failed: 0 (no record stands unfailed
    // with an img_id at natural dims — both failed records
    // weigh under op 242/op 244, idx 1 behind dec_h 0
    // standing here because no dec term gates this sum)
    // with ops 242/244 pinned 900/900 — the partition
    // 0+900==900 beside op 273 + op 239 == 0+160==160;
    // chrome failed nat 4x4 dec 2x6: 0 with ops 242/244
    // pinned 64/64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2).
    // Ops 0-273 keep exact semantics (ops 225/239/241/242/244/248/249/256/257/260/261/268/269/270/271/272/273
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 274 { return unfailed_id_natural_natural_image_bytes(eng); }
    // Batch 153 (#206): the per-document UNFAILED image
    // IMG_ID+BOTH-DIMS-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 275 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND `img_id != 0` AND
    // natural dims both nonzero AND decoded dims both
    // nonzero: the both-dims twin of
    // `unfailed_id_natural_natural_image_bytes` op 274 on the
    // gate, exactly as
    // `failed_id_nat_dec_natural_image_bytes` op 228 weighs
    // natural bytes on the failed img_id+both-dims gate and
    // this sum twins op 228 on the failed word — the
    // twentieth complement read in the family, arriving as
    // the both-dims twin of batch 152's natural-gated twin.
    // Until op 275 a host auditing image adoption could weigh
    // the unfailed records at both dims without an identity
    // term (op 262 — the ungated twin: the same stamps weigh
    // 800 there while weighing 800 here on the adopted
    // record; separated structurally by the img_id term here
    // against the ungated charge there, and pinned apart
    // jointly by the op 228 twin here at the img_id-0 stamp),
    // weigh the unfailed records with an img_id at natural
    // dims without a decoded-dims term (op 274 — the
    // natural-gated twin: identical figures here where the
    // unfailed record stands at decoded dims; separated
    // jointly by the op 228 twin here at the dec-zero stamps,
    // where op 274 stands at 800 in full while op 230 falls to
    // 800 with op 228 at 0), weigh the unfailed
    // img_id+decoded records at natural dims (op 272 —
    // identical figures here where the unfailed record stands
    // at both dims; separated jointly by the op 228 twin here
    // at the nat-zero stamps, where op 272 charges a zero term
    // while op 230 falls to 800), weigh the unfailed
    // img_id+decoded records at decoded dims (op 273 — the
    // decoded-charge twin: the same stamps weigh 160 there
    // while weighing 800 here), weigh the FAILED records with
    // an img_id at both dims at natural dims (op 228 — the
    // complement itself: this sum resolves op 275 + op 228
    // against op 230 on EVERY stamp, pinned 800+100==900 with
    // one record failed at nat 5x5 dec 3x7 img 9, 800+0==800
    // at img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighing 0 natural bytes under
    // op 230 too falls both sums alike (its 36 natural bytes
    // weigh under op 241/op 249), beside op 274 + op 242 ==
    // 800 == op 244 partitioning at the same stamps —
    // 800+0==800 at nat_w 0 and nat_h 0 (the nat-zero charge
    // falls on BOTH sums alike: op 228 falls to 0 and op 230
    // falls to 800, zero-term stamps, NO denial) — 800+0==800
    // at dec_w 0 and dec_h 0 (the dec-zero charge falls on
    // BOTH sums alike: op 228 falls to 0 and op 230 falls to
    // 800 — unlike the natural-gated pair op 274/op 242 which
    // stands at 800/100 beside it, the failed record still
    // charging its natural bytes under op 242/op 244 because
    // no dec term gates those sums) — 0+800==800 with idx 0
    // restamped failed (idx 0 failed at both dims weighs under
    // op 228/op 230, idx 1 behind dec_h 0 falling out of both,
    // beside op 274 + op 242 == 0+900==900 == op 244, idx 1
    // still weighing there), and 0+64==64 in chrome), and
    // weigh the adopted img_id+both-dims records at natural
    // dims (op 230 — the parent: the adopted idx 0 weighs the
    // same 800 here at once — pinned overlap; the
    // img_id-0/nat-zero/dec-zero failed records fall out of
    // op 230 too, so the partition holds everywhere) yet never
    // how many NATURAL bytes stand UNFAILED WITH an img_id AT
    // BOTH DIMS, because op 228 counts the failed complement,
    // op 230 asks for no failed word, op 262 asks for no
    // identity term, op 268 asks for no both-dims terms,
    // op 274 asks for no decoded-dims term, and op 273 charges
    // decoded dims instead of natural dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 275 sums unfailed records with an
    // img_id at both dims at natural dims exactly as the
    // failed word op 117, the img_id word op 112 and the
    // nat/dec dims words ops 113/114/115/116 report per
    // record; values probe-verified, probe-batch153.c/.log
    // op 228/op 230 pins): a fresh record at img_id 0 weighs
    // zero here while op 262 weighs it at once (the img_id
    // separation pinned below), a failed record falls here
    // while op 230 still weighs it (the complement separation
    // pinned below), and an adopted not-failed record at both
    // dims weighs here at once (pinned overlap with op 230's
    // first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 275 in the stamped document only (page idx 0
    // adopted not-failed nat 20x10 dec 5x8 img 7: 800 at once
    // with op 230 pinned 800, op 228 pinned 0 and op 274
    // pinned 800 — the partition, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 800
    // still with op 228 pinned 100 and op 230 pinned 900 —
    // the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 800 still with op 228
    // pinned 0, op 230 pinned 800 and op 241 pinned 36 —
    // the partition HOLDS at img_id 0, NO denial; restamps
    // at nat 0x5 / nat 5x0 on the failed record: 800 still
    // with op 228 pinned 0 and op 230 pinned 800 — the
    // nat-zero charge falls on BOTH sums alike, zero-term
    // stamps, beside op 274 standing at 800 (the
    // natural-gated twin separates there: op 274 + op 242 ==
    // 800 == op 244); restamps at dec 0x9 / dec 3x0 on the
    // failed record: 800 still each with op 228 pinned 0 and
    // op 230 pinned 800 — the dec-zero charge falls on BOTH
    // sums alike, zero-term stamps, beside op 274 + op 242 ==
    // 900 == op 244 standing at 900 (the failed record still
    // charges its natural bytes in full under op 242/op 244,
    // NO dec term there — the dec separation); idx 0 restamp
    // failed: 0 (no record stands unfailed with an img_id at
    // both dims — idx 0 failed at both dims weighs under op
    // 228/op 230, idx 1 behind dec_h 0 falling out of both)
    // with ops 228/230 pinned 800/800 — the partition
    // 0+800==800 beside op 274 + op 242 == 0+900==900;
    // chrome failed nat 4x4 dec 2x6: 0 with ops 228/230
    // pinned 64/64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2).
    // Ops 0-274 keep exact semantics (ops 225/228/230/233/239/241/242/244/248/249/254/256/257/260/261/262/268/269/270/271/272/273/274
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 275 { return unfailed_id_nat_dec_natural_image_bytes(eng); }
    // Batch 154 (#206): the per-document UNFAILED img_id+both-dims
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 276 answers the sum
    // of dec_w*dec_h*4 over records with `failed == 0` AND
    // `img_id != 0` AND natural dims both nonzero AND decoded dims
    // both nonzero: the decoded-charge twin of
    // `unfailed_id_nat_dec_natural_image_bytes` op 275 on the
    // charge, exactly as `failed_id_nat_dec_decoded_image_bytes`
    // op 229 weighs decoded bytes on the failed img_id+both-dims
    // gate and this sum twins op 229 on the failed word — the
    // twenty-first complement read in the family, arriving as the
    // decoded-charge twin of batch 153's both-dims twin. Until
    // op 276 a host auditing image adoption could weigh the
    // unfailed records at both dims without an identity term
    // (op 263 — the ungated twin: the same stamps weigh 160 there
    // while weighing 160 here on the adopted record; separated
    // structurally by the img_id term here against the ungated
    // charge there, and pinned apart jointly by the op 229 twin
    // here at the img_id-0 stamp), weigh the unfailed records
    // with an img_id at both dims at natural dims (op 275 — the
    // natural-charge twin: the same stamps weigh 800 there while
    // weighing 160 here), weigh the unfailed img_id+decoded
    // records at decoded dims (op 273 — the decoded-gated twin:
    // identical figures here where the unfailed record stands at
    // both dims; separated jointly by the op 229 twin here at the
    // nat-zero stamps, where op 273 stands at 160 in full while
    // op 231 falls to 160 with op 229 at 0), weigh the unfailed
    // img_id+decoded records at natural dims (op 272 — the same
    // stamps weigh 800 there while weighing 160 here), weigh the
    // FAILED records with an img_id at both dims at decoded dims
    // (op 229 — the complement itself: this sum resolves
    // op 276 + op 229 against op 231 on EVERY stamp, pinned
    // 160+84==244 with one record failed at nat 5x5 dec 3x7 img 9,
    // 160+0==160 at img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighing 0 decoded bytes under op 231
    // too falls both sums alike (its 24 decoded bytes weigh under
    // op 236/op 250), beside op 275 + op 228 == 800 == op 230
    // partitioning at 800 at the same stamps — 160+0==160 at
    // nat_w 0 and nat_h 0 (the nat term excludes the failed record
    // from BOTH sums alike: op 229 falls to 0 and op 231 falls to
    // 160, NO denial — beside op 273 + op 239 == 244 == op 248 at
    // 244, the failed record's decoded bytes still charging there,
    // NO nat term) — 160+0==160 at dec_w 0 and dec_h 0 (the
    // dec-zero charge falls on BOTH sums alike: op 229 falls to 0
    // and op 231 falls to 160 — beside op 273 + op 239 == 160 ==
    // op 248 partitioning at 160, the dec-gated twin standing
    // there with op 239 at 0; the failed record still charges its
    // natural bytes under op 228/op 230, op 275 against it) —
    // 0+160==160 with idx 0 restamped failed (idx 0 failed at both
    // dims weighs under op 229/op 231, idx 1 behind dec_h 0 falling
    // out of both, beside op 275 + op 228 == 0+800==800 == op 230),
    // and 0+48==48 in chrome), and weigh the adopted img_id+both-dims
    // records at decoded dims (op 231 — the parent: the adopted
    // idx 0 weighs the same 160 here at once — pinned overlap; the
    // img_id-0/nat-zero/dec-zero failed records fall out of op 231
    // too, so the partition holds everywhere) yet never how many
    // DECODED bytes stand UNFAILED WITH an img_id AT BOTH DIMS,
    // because op 229 counts the failed complement, op 231 asks for
    // no failed word, op 263 asks for no identity term, op 269
    // asks for no both-dims terms, op 273 asks for no
    // natural-dims term, and op 275 charges natural dims instead
    // of decoded dims.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 276 sums unfailed records with an img_id at both
    // dims at decoded dims exactly as the failed word op 117, the
    // img_id word op 112 and the nat/dec dims words ops
    // 113/114/115/116 report per record; values probe-verified,
    // probe-batch154.c/.log op 229/op 231 pins): a fresh record at
    // img_id 0 weighs zero here while op 263 weighs it at once (the
    // img_id separation pinned below), a failed record falls here
    // while op 231 still weighs it (the complement separation
    // pinned below), and an adopted not-failed record at both dims
    // weighs here at once (pinned overlap with op 231's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 276 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with op 231
    // pinned 160, op 229 pinned 0, op 275 pinned 800, op 263
    // pinned 160 and op 273 pinned 160 — the partition, twin
    // overlap and gate separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 160 still with op 229 pinned 84 and op 231 pinned
    // 244 — the complement and partition separations (partition
    // 160+84==244); restamp failed img 0 nat 9x1 dec 2x3: 160
    // still with op 229 pinned 0, op 231 pinned 160, op 241
    // pinned 36 and op 250 pinned 184 — the partition HOLDS at
    // img_id 0, NO denial; restamps at nat 0x5 / nat 5x0 on the
    // failed record: 160 still each with op 229 pinned 0 and op
    // 231 pinned 160 (partition 160+0==160 — the nat charge falls
    // on BOTH sums alike, zero-term stamps, beside op 273 + op 239
    // == 244 == op 248 at 244, NO nat terms there — the nat
    // separation); restamps at dec 0x9 / dec 3x0 on the failed
    // record: 160 still each with op 229 pinned 0 and op 231 pinned
    // 160 — the dec-zero charge falls on BOTH sums alike,
    // zero-term stamps, beside op 273 + op 239 == 160 == op 248
    // standing at 160 (the failed record's natural bytes still
    // charging under op 228/op 230 there, op 275 at 800 — the dec
    // separation); idx 0 restamp failed: 0 (no record stands
    // unfailed with an img_id at both dims — idx 0 failed at both
    // dims weighs under op 229/op 231, idx 1 behind dec_h 0 falling
    // out of both) with ops 229/231 pinned 160/160 — the partition
    // 0+160==160 beside op 275 + op 228 == 0+800==800 == op 230;
    // chrome failed nat 4x4 dec 2x6: 0 with ops 229/231 pinned
    // 48/48; out-of-range stamps move nothing); `dom_reset`
    // clears `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns to 2).
    // Ops 0-275 keep exact semantics (ops 228/229/230/231/236/239/241/242/244/248/249/250/254/256/257/260/261/262/263/268/269/270/271/272/273/274/275
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 276 { return unfailed_id_nat_dec_decoded_image_bytes(eng); }
    // Batch 155 (#206): the per-document UNFAILED img_id+both-dims
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 277 answers the count of records
    // with `failed == 0` AND `img_id != 0` AND natural dims both
    // nonzero AND decoded dims both nonzero: the count twin of
    // `unfailed_id_nat_dec_natural_image_bytes` op 275 and
    // `unfailed_id_nat_dec_decoded_image_bytes` op 276 on the same
    // gate — the gate trio op275/op276/op277 now complete — exactly
    // as `failed_id_nat_dec_image_count` op 227 counts on the failed
    // img_id+both-dims gate and this count twins op 227 on the
    // failed word — the twenty-second complement read in the family,
    // arriving as the count twin of batch 154's decoded-bytes twin.
    // Until op 277 a host auditing image adoption could count the
    // unfailed records at both dims without an identity term
    // (op 261 — the ungated twin: the same stamps count 1 there
    // while counting 1 here on the adopted record; separated
    // structurally by the img_id term here against the ungated
    // count there, and pinned apart jointly by the op 227 twin here
    // at the img_id-0 stamp, where op 261 still counts the img_id-0
    // failed record at 1 while op 253 stands at 2 and both twins
    // stand at 0/1 — the img_id denial), weigh the unfailed records
    // with an img_id at both dims at natural dims (op 275 — the
    // natural-charge twin: the same stamps weigh 800 there while
    // counting 1 here), weigh the unfailed records with an img_id
    // at both dims at decoded dims (op 276 — the decoded-charge
    // twin: the same stamps weigh 160 there while counting 1 here),
    // count the unfailed img_id+decoded records (op 271 — the
    // decoded-gated count twin: identical figures here where the
    // unfailed record stands at both dims; separated jointly by
    // the op 227 twin here at the nat-zero stamps, where op 271
    // stands at 1 while op 253 falls to 1 with op 227 at 0), and
    // count the FAILED records with an img_id at both dims
    // (op 227 — the complement itself: this count resolves
    // op 277 + op 227 against op 253 on EVERY stamp EXCEPT the
    // img_id-0 stamp, pinned 1+0==1 with the adopted record,
    // 1+1==2 with one record failed at nat 5x5 dec 3x7 img 9,
    // 1+0 != 2 at img_id 0 — the partition DENIED at the img_id-0
    // stamp, the denial pinned: the img_id-0 failed record counts
    // under op 253 alone while falling BOTH twins alike (its 24
    // decoded bytes weigh under op 236/op 250 while standing 0 in
    // both twins here) — unlike batch154 op 276, where the same
    // record weighed 0 decoded bytes under op 231 too and the
    // partition held — beside op 275 + op 228 == 800 == op 230 and
    // op 276 + op 229 == 160 == op 231 partitioning at their
    // parents at the same stamps — 1+0==1 at nat_w 0 and nat_h 0
    // (the nat-zero charge falls on ALL THREE alike: op 227 falls
    // to 0 and op 253 falls to 1 — beside op 273 + op 239 == 244 ==
    // op 248 at 244, the failed record's decoded bytes still
    // charging there, NO nat term) — 1+0==1 at dec_w 0 and dec_h 0
    // (the dec-zero charge falls on ALL THREE alike: op 227 falls
    // to 0 and op 253 falls to 1 — beside op 276 + op 229 == 160 ==
    // op 231 partitioning at 160, the failed record still charging
    // its natural bytes under op 242/op 244 there) — 0+1==1 with
    // idx 0 restamped failed (idx 0 failed at both dims counts
    // under op 227/op 253, idx 1 behind dec_h 0 falling out of all
    // three beside op 275 + op 228 == 0+800==800 == op 230 and
    // op 276 + op 229 == 0+160==160 == op 231), and 0+1==1 in
    // chrome), and count the adopted img_id+both-dims records
    // (op 253 — the parent: the adopted idx 0 counts the same 1
    // here at once — pinned overlap; the nat-zero/dec-zero failed
    // records fall out of op 253 too, so the partition holds
    // there; the img_id-0 failed record counts under op 253 alone
    // — the partition denied) yet never how many records stand
    // UNFAILED WITH an img_id AT BOTH DIMS, because op 227 counts
    // the failed complement, op 253 asks for no failed word,
    // op 261 asks for no identity term, op 270 asks for no
    // both-dims terms, op 271 asks for no natural-dims term, and
    // ops 275/276 charge bytes instead of counting records.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 277 counts unfailed records with an img_id at both
    // dims exactly as the failed word op 117, the img_id word
    // op 112 and the nat/dec dims words ops 113/114/115/116 report
    // per record; values probe-verified, probe-batch155.c/.log
    // op 227/op 253 pins): a fresh record at img_id 0 counts zero
    // here while op 261 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 253 still
    // counts it (the complement separation pinned below), and an
    // adopted not-failed record at both dims counts here at once
    // (pinned overlap with op 253's first 1).
    // Lifecycle (probe-verified): a fresh load counts zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 277 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 at once with op 253
    // pinned 1, op 227 pinned 0, op 261 pinned 1, op 275 pinned
    // 800 and op 276 pinned 160 — the partition, twin overlap and
    // gate separation; idx 1 failed nat 5x5 dec 3x7 img 9: 1
    // still with op 227 pinned 1 and op 253 pinned 2 — the
    // complement and partition separations (partition 1+1==2);
    // restamp failed img 0 nat 9x1 dec 2x3: 1 still with op 227
    // pinned 0, op 253 pinned 2, op 241 pinned 36 and op 250
    // pinned 184 — the partition DENIED at img_id 0 (1+0 != 2),
    // the denial pinned here, unlike batch154; restamps at
    // nat 0x5 / nat 5x0 on the failed record: 1 still each with
    // op 227 pinned 0 and op 253 pinned 1 (partition 1+0==1
    // restored — the nat charge falls on ALL THREE alike,
    // zero-count stamps, beside op 273 + op 239 == 244 == op 248
    // at 244, NO nat terms there — the nat separation); restamps
    // at dec 0x9 / dec 3x0 on the failed record: 1 still each
    // with op 227 pinned 0 and op 253 pinned 1 — the dec-zero
    // charge falls on ALL THREE alike, zero-count stamps, beside
    // op 276 + op 229 == 160 == op 231 standing at 160 (the failed
    // record still charges its natural bytes under op 242/op 244
    // there, op 275 at 800 — the dec separation); idx 0 restamp
    // failed: 0 (no record stands unfailed with an img_id at both
    // dims — idx 0 failed at both dims counts under op 227/op 253,
    // idx 1 behind dec_h 0 falling out of all three) with ops
    // 227/253 pinned 1/1 — the partition 0+1==1 beside op 275 +
    // op 228 == 0+800==800 == op 230 and op 276 + op 229 ==
    // 0+160==160 == op 231; chrome failed nat 4x4 dec 2x6: 0 with
    // ops 227/253 pinned 1/1; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed document
    // answers gated 0 and only an explicit reload restamps fresh
    // records in that document (back to the zero count while
    // op 256 returns to 2).
    // Ops 0-276 keep exact semantics (ops 227/228/229/230/231/236/239/241/242/244/248/249/250/253/254/256/257/260/261/262/263/268/269/270/271/272/273/274/275/276
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 277 { return unfailed_id_nat_dec_image_count(eng); }
    // Batch 156 (#206): the per-document UNFAILED img_id+natural
    // DECODED-image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 278 answers the
    // sum of dec_w*dec_h*4 over records with `failed == 0` AND
    // `img_id != 0` AND natural dims both nonzero (NO decoded-dims
    // term): the decoded-charge twin of
    // `unfailed_id_natural_natural_image_bytes` op 274 (batch
    // 152) on the same gate, exactly as
    // `failed_id_natural_decoded_image_bytes` op 240 weighs
    // decoded bytes on the failed img_id+natural gate and this
    // sum twins op 240 on the failed word — the twenty-third
    // complement read in the family, arriving as the
    // decoded-charge twin of batch 152's natural-gated twin.
    // Until op 278 a host auditing image adoption could weigh the
    // unfailed records at natural dims without an identity term
    // (op 266 — the ungated twin: the same stamps weigh 160 there
    // while weighing 160 here on the adopted record; separated
    // structurally by the img_id term here against the ungated
    // charge there, and pinned apart jointly by the op 240 twin
    // here at the img_id-0 stamp), weigh the unfailed records
    // with an img_id at natural dims at natural dims (op 274 —
    // the natural-charge twin: the same stamps weigh 800 there
    // while weighing 160 here), weigh the unfailed records with
    // an img_id at decoded dims (op 269 — the img_id-gated twin:
    // identical figures here where the unfailed record stands at
    // natural dims; separated jointly by the op 240 twin here at
    // the nat-zero stamps, where op 269 stands at 160 in full
    // while op 245 holds at 244 with op 240 at 0), weigh the
    // unfailed img_id+decoded records at decoded dims (op 273 —
    // the decoded-gated twin: the same stamps weigh 160 there
    // while weighing 160 here on the adopted record; separated
    // jointly by the op 240 twin here at the nat-zero stamps,
    // where op 273 stands at 160 in full while op 245 holds at
    // 244 with op 240 at 0), and weigh the FAILED records with an
    // img_id at natural dims at decoded dims (op 240 — the
    // complement itself: this sum resolves op 278 + op 240
    // against op 245 on EVERY stamp EXCEPT the nat-zero stamps,
    // pinned 160+0==160 with the adopted record, 160+84==244
    // with one record failed at nat 5x5 dec 3x7 img 9,
    // 160+0==160 at img_id 0 — the partition HOLDS there, NO
    // denial: the img_id-0 failed record weighing 0 decoded
    // bytes under op 245 too falls both sums alike (its 24
    // decoded bytes weigh under op 236/op 250 while standing 0
    // here) — beside op 274 + op 242 == 800 == op 244 and
    // op 275 + op 228 == 800 == op 230 partitioning at their
    // parents at the same stamps — 160+0 != 244 at nat_w 0 and
    // nat_h 0 (the nat-zero charge falls on BOTH twins alike but
    // NOT on the parent: op 240 falls to 0 while op 245 HOLDS at
    // 244 — the partition DENIED at the nat-zero stamps, the
    // denial pinned: the nat-zero failed record weighs its 84
    // decoded bytes under op 245 alone while falling BOTH twins
    // alike (its 84 decoded bytes weigh under op 239/op 248,
    // NO nat term there, while standing 0 here) — unlike batch
    // 154 op 276, where the nat-zero stamps fell both sums alike
    // and the partition held) — 160+0==160 at dec_w 0 and
    // dec_h 0 (NO dec term gates this sum: the failed record
    // behind dec_w 0 charges a zero term in ALL THREE — op 240
    // falls to 0 and op 245 falls to 160 — beside op 276 + op 229
    // == 160 == op 231 at 160, the failed record still charging
    // its natural bytes under op 242/op 244 there, op 274
    // standing at 800) — 0+160==160 with idx 0 restamped failed
    // (idx 0 failed at natural dims weighs under op 240/op 245,
    // idx 1 behind dec_h 0 charging a zero term in all three,
    // beside op 274 + op 242 == 0+900==900 == op 244, idx 1 still
    // weighing there), and 0+48==48 in chrome), and weigh the
    // with-img_id records at decoded dims (op 245 — the parent:
    // the adopted idx 0 weighs the same 160 here at once — pinned
    // overlap; the img_id-0 and dec-zero failed records weigh a
    // zero term under op 245 too, so the partition holds there;
    // the nat-zero failed record still weighs its 84 decoded
    // bytes under op 245 alone — the partition denied) yet never
    // how many DECODED bytes stand UNFAILED WITH an img_id AT
    // NATURAL DIMS, because op 240 weighs the failed complement,
    // op 245 asks for no failed word, op 266 asks for no
    // identity term, op 269 asks for no natural-dims term, op 273
    // asks for no natural-dims term, and op 274 charges natural
    // dims instead of decoded dims.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 278 sums unfailed records with an img_id at
    // natural dims at decoded dims exactly as the failed word
    // op 117, the img_id word op 112 and the nat/dec dims words
    // ops 113/114/115/116 report per record; values
    // probe-verified, probe-batch156.c/.log op 240/op 245 pins):
    // a fresh record at img_id 0 weighs zero here while op 266
    // weighs it at once (the img_id separation pinned below), a
    // failed record falls here while op 245 still weighs it (the
    // complement separation pinned below), and an adopted
    // not-failed record at natural dims weighs here at once
    // (pinned overlap with op 245's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 278 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 245 pinned 160, op 240 pinned 0, op 274 pinned 800 and
    // op 266 pinned 160 — the partition, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 160 still
    // with op 240 pinned 84 and op 245 pinned 244 — the
    // complement and partition separations (partition
    // 160+84==244); restamp failed img 0 nat 9x1 dec 2x3: 160
    // still with op 240 pinned 0, op 245 pinned 160, op 241
    // pinned 36 and op 250 pinned 184 — the partition HOLDS at
    // img_id 0, NO denial (the img_id-0 failed record weighing
    // 0 decoded bytes under op 245 too falls both sums alike);
    // restamps at nat 0x5 / nat 5x0 on the failed record: 160
    // still each with op 240 pinned 0 and op 245 pinned 244 —
    // the partition DENIED at the nat-zero stamps (160+0 !=
    // 244), the denial pinned here, unlike batch154 op 276,
    // beside op 274 + op 242 == 800 == op 244 partitioning at
    // their parents at the same stamps; restamps at dec 0x9 /
    // dec 3x0 on the failed record: 160 still each with op 240
    // pinned 0 charging a zero term and op 245 pinned 160 — NO
    // dec term gates this sum, the dec-zero charge falls on ALL
    // THREE alike as a zero term; idx 0 restamp failed: 0 (no
    // record stands unfailed with an img_id at natural dims —
    // idx 0 failed at natural dims weighs under op 240/op 245,
    // idx 1 behind dec_h 0 charging a zero term in all three)
    // with ops 240/245 pinned 160/160 — the partition 0+160==160
    // beside op 274 + op 242 == 0+900==900; chrome failed nat
    // 4x4 dec 2x6: 0 with ops 240/245 pinned 48/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in
    // that document (back to the zero sum while op 256 returns
    // to 2).
    // Ops 0-277 keep exact semantics (ops 227/228/229/230/231/236/239/240/241/242/244/245/248/249/250/253/254/256/257/260/261/262/263/266/268/269/270/271/272/273/274/275/276/277
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 278 { return unfailed_id_natural_decoded_image_bytes(eng); }
    // Batch 157 (#206): the per-document UNFAILED img_id+natural
    // image COUNT, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 279 answers the count of
    // records with `failed == 0` AND `img_id != 0` AND natural
    // dims both nonzero (NO decoded-dims term): the count twin
    // of `unfailed_id_natural_natural_image_bytes` op 274 (batch
    // 152) and `unfailed_id_natural_decoded_image_bytes` op 278
    // (batch 156) on the same gate — the gate trio op274/op278/
    // op279 now complete — exactly as
    // `failed_id_natural_image_count` op 226 counts on the
    // failed img_id+natural gate and this count twins op 226 on
    // the failed word — the twenty-fourth complement read in
    // the family, arriving as the count twin of batch 152's
    // natural-gated twin as completed by batch 156's
    // decoded-charge twin. Until op 279 a host auditing image
    // adoption could weigh the unfailed records at natural dims
    // without an identity term (op 266/op 267 — the ungated
    // twins: the same stamps weigh 160/800 there while counting
    // 1 here on the adopted record; separated structurally by
    // the img_id term here, and pinned apart jointly by the
    // img_id+natural-gated op 226 twin here at the img_id-0
    // stamp), count the unfailed records at natural dims without
    // an identity term (op 260 — the ungated count twin: the
    // same stamps count 1 there while counting 1 here on the
    // adopted record; separated structurally by the img_id term
    // here), weigh the unfailed records with an img_id at
    // natural dims at natural dims (op 274 — the natural-charge
    // twin on this gate: the same stamps weigh 800 there while
    // counting 1 here), weigh the unfailed records with an
    // img_id at natural dims at decoded dims (op 278 — the
    // decoded-charge twin on this gate: the same stamps weigh
    // 160 there while counting 1 here), count the unfailed
    // records with an img_id (op 270 — the img_id-gated count
    // twin: identical figures here where the unfailed record
    // stands at natural dims; separated jointly by the op 226
    // twin here at the nat-zero stamps, where op 270 stands at
    // 1 in full while op 243 holds at 2 with op 226 at 0),
    // count the unfailed img_id+decoded records (op 271 — the
    // decoded-gated count twin: identical figures here where
    // the unfailed record stands at natural dims; separated
    // jointly by the op 226 twin here at the nat-zero stamps,
    // where op 271 stands at 1 in full while op 243 holds at 2
    // with op 226 at 0), and count the FAILED records with an
    // img_id at natural dims (op 226 — the complement itself:
    // this count resolves op 279 + op 226 against op 243 on
    // EVERY stamp EXCEPT the nat-zero stamps, pinned 1+0==1
    // with the adopted record, 1+1==2 with one record failed at
    // nat 5x5 dec 3x7 img 9, 1+0==1 at img_id 0 — the partition
    // HOLDS there, NO denial: the img_id-0 failed record
    // carries no img_id, so the parent op 243 counts NOTHING
    // for it either (the parent falls to 1 there; its 24
    // decoded bytes weigh under op 236/op 250 while standing 0
    // in all three) — beside op 274 + op 242 == 800 == op 244
    // and op 278 + op 240 == 160 == op 245 partitioning at their
    // parents at the same stamps — 1+0 != 2 at nat_w 0 and
    // nat_h 0 (the nat-zero charge falls on BOTH twins alike
    // but NOT on the parent: op 226 falls to 0 while op 243
    // HOLDS at 2 — the partition DENIED at the nat-zero stamps,
    // the denial pinned: the nat-zero failed record counts
    // under op 243 alone while falling BOTH twins alike (its
    // 84 decoded bytes weigh under op 239/op 248, NO nat term
    // there, while standing 0 in both twins here) — unlike
    // batch156 op 278, whose parent op 245 weighs decoded
    // bytes so the img_id-0/denial pattern differs by the
    // charge) — 1+1==2 at dec_w 0 and dec_h 0 (NO dec term
    // gates this count: the failed record behind dec_w 0 still
    // counts in BOTH twins and the parent — beside op 276 +
    // op 229 == 160 == op 231 at 160, the failed record still
    // charging its natural bytes under op 242/op 244 there,
    // op 274 standing at 800) — 0+2==2 with idx 0 restamped
    // failed (idx 0 failed at natural dims counts under op
    // 226/op 243, idx 1 behind dec_h 0 still counting in all
    // three, beside op 274 + op 242 == 0+900==900 == op 244,
    // idx 1 still weighing there), and 0+1==1 in chrome), and
    // count the with-img_id records (op 243 — the parent: the
    // adopted idx 0 counts the same 1 here at once — pinned
    // overlap; the img_id-0 failed record counts under NONE of
    // the three, so the partition holds there; the nat-zero
    // failed record counts under op 243 alone — the partition
    // denied) yet never how many RECORDS stand UNFAILED WITH an
    // img_id AT NATURAL DIMS, because op 226 counts the failed
    // complement, op 243 asks for no failed word, op 260 asks
    // for no identity term, op 270 asks for no natural-dims
    // term, op 271 asks for no natural-dims term, and ops
    // 274/278 charge bytes instead of counting records.
    // The read is PURE (never a decode, restamp, format, or dirty
    // stamp — op 279 counts unfailed records with an img_id at
    // natural dims exactly as the failed word op 117, the img_id
    // word op 112 and the nat/dec dims words ops 113/114/115/116
    // report per record; values probe-verified,
    // probe-batch157.c/.log op 226/op 243 pins): a fresh record
    // at img_id 0 counts zero here while op 260 counts it at
    // once (the img_id separation pinned below), a failed record
    // falls here while op 243 still counts it (the complement
    // separation pinned below), and an adopted not-failed record
    // at natural dims counts here at once (pinned overlap with
    // op 243's first 1).
    // Lifecycle (probe-verified): a fresh load counts zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 279 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 1 at once with op 243
    // pinned 1, op 226 pinned 0, op 260 pinned 1, op 274 pinned
    // 800 and op 278 pinned 160 — the partition, twin overlap
    // and gate separation; idx 1 failed nat 5x5 dec 3x7 img 9: 1
    // still with op 226 pinned 1 and op 243 pinned 2 — the
    // complement and partition separations (partition
    // 1+1==2); restamp failed img 0 nat 9x1 dec 2x3: 1 still
    // with op 226 pinned 0, op 243 pinned 1, op 241 pinned 36
    // and op 250 pinned 184 — the partition HOLDS at img_id 0,
    // NO denial (the img_id-0 failed record carrying no img_id
    // is invisible to the parent too, which falls to 1 there);
    // restamps at nat 0x5 / nat 5x0 on the failed record: 1
    // still each with op 226 pinned 0 and op 243 pinned 2 —
    // the partition DENIED at the nat-zero stamps (1+0 != 2),
    // the denial pinned here, unlike batch156 op 278 on its
    // decoded-charge parent, beside op 274 + op 242 == 800 ==
    // op 244 partitioning at their parents at the same stamps;
    // restamps at dec 0x9 / dec 3x0 on the failed record: 1
    // still each with op 226 pinned 1 and op 243 pinned 2 —
    // NO dec term gates this count, the failed record behind
    // dec_w 0 still counting in all three (1+1==2, beside op
    // 276 + op 229 == 160 == op 231 standing at 160, the failed
    // record still charging its natural bytes under op 242/op
    // 244 there, op 274 at 800 — the dec separation); idx 0
    // restamp failed: 0 (no record stands unfailed with an
    // img_id at natural dims — idx 0 failed at natural dims
    // counts under op 226/op 243, idx 1 behind dec_h 0 still
    // counting in all three because no dec term gates this
    // count) with ops 226/243 pinned 2/2 — the partition
    // 0+2==2 beside op 274 + op 242 == 0+900==900; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 226/243 pinned 1/1;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // and only an explicit reload restamps fresh records in
    // that document (back to the zero count while op 256
    // returns to 2).
    // Ops 0-278 keep exact semantics (ops
    // 226/227/228/229/230/231/236/239/240/241/242/243/244/245/248/249/250/253/254/256/257/260/261/262/263/266/268/269/270/271/272/273/274/275/276/277/278
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 279 { return unfailed_id_natural_image_count(eng); }
    // Batch 158 (#206): the per-document TOTAL decoded-gated
    // NATURAL image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 280 answers the
    // sum of nat_w*nat_h*4 over records with decoded dims both
    // nonzero (NO failed term, NO img_id term, NO nat-nonzero
    // terms): the ungated twin of
    // `unfailed_decoded_natural_image_bytes` op 264 (batch 142)
    // and `failed_decoded_natural_image_bytes` op 235 on the
    // same gate — the ungated parent of ops 235/247/264,
    // exactly as `total_natural_image_bytes` op 249 stands as
    // the ungated parent inside the ungated family and this sum
    // twins op 264 on the failed word by dropping it.
    // Until op 280 a host auditing image adoption could weigh
    // the unfailed records at decoded dims at natural dims
    // (op 264 — the unfailed twin: the same stamps weigh 800
    // there while weighing 900 here once a failed record stands
    // at decoded dims), weigh the failed records at decoded
    // dims at natural dims (op 235 — the failed twin: the same
    // stamps weigh 100 there while weighing 900 here), weigh
    // every with-img_id record at decoded dims at natural dims
    // (op 247 — the img_id-gated twin: identical figures here
    // wherever every decoded-gated record carries an img_id,
    // separated at the img_id-0 stamp where op 247 falls to 800
    // while this sum holds at 836), weigh every record at
    // natural dims with no gate at all (op 249 — the ungated
    // parent: a record behind dec_w 0 still weighs its 100
    // natural bytes there while falling here), weigh every
    // record at both dims at natural dims (op 254 — additionally
    // demanding natural dims: a record at nat_w 0 charges a
    // zero term in both, separated structurally by the dec
    // terms here), and count the records at decoded dims
    // (op 251 — the count twin) yet never how many NATURAL
    // bytes the records at decoded dims weigh with no other
    // term, because op 264 drops the failed records, op 235
    // drops the unfailed records, op 247 demands an img_id,
    // op 249 asks for no decoded dims, and op 251 counts
    // records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 280 sums records at decoded dims weighing
    // natural bytes exactly as the nat dims words ops 113/114
    // and the dec dims words ops 115/116 report per record;
    // values probe-verified, probe-batch158.c/.log op 235/op
    // 247 pins): a fresh record at zero decoded dims weighs
    // zero here while op 249 weighs it at once at natural dims
    // (the dec-gate separation pinned below), a failed record
    // at decoded dims weighs here in full while op 264 drops
    // it (the failed-word separation pinned below), and an
    // adopted not-failed record at decoded dims weighs here at
    // once (pinned overlap with op 247's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 280 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 264 pinned 800, op 235 pinned 0 and op 247 pinned 800
    // — the partition 800+0==800; idx 1 failed nat 5x5 dec 3x7
    // img 9: 900 (800+100, the failed record weighing here in
    // full) with op 264 pinned 800, op 235 pinned 100 and
    // op 247 pinned 900 — the partition 800+100==900;
    // restamp failed img 0 nat 9x1 dec 2x3: 836 (800+36) with
    // op 235 pinned 36 and op 247 pinned 800 — the partition
    // HOLDS at img_id 0 against the img_id-gated parent, the
    // pinned img_id separation; restamps at nat 0x5 / nat 5x0
    // on the failed record: 800 still each (zero natural terms,
    // partition 800+0==800, op 247 holding at 800 — NO denial,
    // unlike batch144 op 266 on its decoded-charge parent);
    // restamps at dec 0x9 / dec 3x0 on the failed record: 800
    // still each (the dec gate drops the failed record here;
    // idx 0 alone weighs 800 — beside op 249 at 900 where the
    // record still weighs its 100 natural bytes ungated, the
    // dec separation); idx 0 restamp failed: 800 still (the
    // failed toggle moves nothing here: idx 0 failed at decoded
    // dims still weighs its 800 beside idx 1 behind dec_h 0
    // dropped by the dec gate) with op 264 pinned 0, op 235
    // pinned 800 and op 247 pinned 800 — the partition
    // 0+800==800; chrome failed nat 4x4 dec 2x6: 64 with
    // op 235 pinned 64, op 247 pinned 64 and op 264 pinned 0
    // (partition 0+64==64); out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 64 here — NO failed term).
    // Ops 0-279 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 280 { return total_decoded_natural_image_bytes(eng); }
    // Batch 159 (#206): the per-document TOTAL decoded-gated
    // DECODED image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 281
    // answers the sum of dec_w*dec_h*4 over records with
    // decoded dims both nonzero (NO failed term, NO img_id
    // term, NO nat-nonzero terms): the ungated twin of
    // `unfailed_decoded_decoded_image_bytes` op 265 (batch
    // 143) and `failed_decoded_decoded_image_bytes` op 236
    // on the same gate — the ungated parent of ops 236/248/
    // 265, exactly as `total_decoded_image_bytes` op 250
    // stands as the ungated parent inside the ungated family
    // and this sum is the decoded-charge twin of batch 158's
    // `total_decoded_natural_image_bytes` op 280 on the same
    // gate.
    // Until op 281 a host auditing image adoption could weigh
    // the unfailed records at decoded dims at decoded dims
    // (op 265 — the unfailed twin: the same stamps weigh 160
    // there while weighing 244 here once a failed record
    // stands at decoded dims), weigh the failed records at
    // decoded dims at decoded dims (op 236 — the failed
    // twin: the same stamps weigh 84 there while weighing
    // 244 here), weigh every with-img_id record at decoded
    // dims at decoded dims (op 248 — the img_id-gated twin:
    // identical figures here wherever every decoded-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 248 falls to 160 while this sum holds
    // at 184), weigh every record at decoded dims with no
    // gate at all (op 250 — the ungated parent: a record
    // behind dec_w 0 charges a zero decoded term there while
    // falling here), weigh every record at both dims at
    // decoded dims (op 255 — additionally demanding natural
    // dims: a record at nat_w 0 falls there while weighing
    // here), weigh the records at decoded dims at natural
    // dims ungated (op 280 — the natural-charge twin on this
    // gate: the same stamps weigh 800 there while weighing
    // 160 here), and count the records at decoded dims
    // (op 251) yet never how many DECODED bytes the records
    // at decoded dims weigh with no other term, because
    // op 265 drops the failed records, op 236 drops the
    // unfailed records, op 248 demands an img_id, op 250 asks
    // for no decoded dims, and op 251 counts records instead
    // of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 281 sums records at decoded dims
    // weighing decoded bytes exactly as the dec dims words
    // ops 115/116 report per record; values probe-verified,
    // probe-batch159.c/.log op 236/op 248 pins): a fresh
    // record at zero decoded dims weighs zero here while
    // op 250 weighs it at once at decoded dims (the dec-gate
    // separation pinned below), a failed record at decoded
    // dims weighs here in full while op 265 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at decoded dims weighs here at once
    // (pinned overlap with op 248's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 281 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 265 pinned 160, op 236 pinned 0 and op 248 pinned
    // 160 — the partition 160+0==160, op 280 pinned 800;
    // idx 1 failed nat 5x5 dec 3x7 img 9: 244 (160+84, the
    // failed record weighing here in full) with op 265
    // pinned 160, op 236 pinned 84 and op 248 pinned 244 —
    // the partition 160+84==244, op 280 pinned 900;
    // restamp failed img 0 nat 9x1 dec 2x3: 184 (160+24)
    // with op 236 pinned 24 and op 248 pinned 160 — the
    // partition HOLDS at img_id 0 against the img_id-gated
    // parent, the pinned img_id separation, op 280 pinned
    // 836 there; restamps at nat 0x5 / nat 5x0 on the failed
    // record: 244 still each in full (NO nat term gates this
    // sum: the nat-zero failed record weighs its 84 decoded
    // bytes here beside op 280 falling to 800 on its zero
    // natural term — the nat separation, partition
    // 160+84==244, op 248 holding at 244 there too);
    // restamps at dec 0x9 / dec 3x0 on the failed record:
    // 160 still each (the dec gate drops the failed record
    // here; idx 0 alone weighs 160 — op 280 pinned 800
    // there, the dec separation); idx 0 restamp failed: 160
    // still (the failed toggle moves nothing here: idx 0
    // failed at decoded dims still weighs its 160 beside
    // idx 1 behind dec_h 0 dropped by the dec gate) with
    // op 265 pinned 0, op 236 pinned 160 and op 248 pinned
    // 160 — the partition 0+160==160, op 280 pinned 800;
    // chrome failed nat 4x4 dec 2x6: 48 with op 236 pinned
    // 48, op 248 pinned 48 and op 265 pinned 0 (partition
    // 0+48==48), op 280 pinned 64; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back
    // to the zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 48 here — NO failed term,
    // op 280 pinned 64 there).
    // Ops 0-280 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 281 { return total_decoded_decoded_image_bytes(eng); }
    // Batch 160 (#206): the per-document TOTAL natural-gated
    // NATURAL image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 282
    // answers the sum of nat_w*nat_h*4 over records with
    // natural dims both nonzero (NO failed term, NO img_id
    // term, NO dec-nonzero terms): the ungated twin of
    // `unfailed_natural_natural_image_bytes` op 267 and
    // `failed_natural_natural_image_bytes` op 241 on the
    // same gate — the ungated parent of ops 241/249/267,
    // exactly as `total_natural_image_bytes` op 249 stands as
    // the ungated parent inside the ungated family; this sum
    // is the natural-gated twin of batch 159's
    // `total_decoded_decoded_image_bytes` op 281 on the
    // swapped gate and the gate-swap twin of batch 158's
    // `total_decoded_natural_image_bytes` op 280.
    // Until op 282 a host auditing image adoption could weigh
    // the unfailed records at natural dims at natural dims
    // (op 267 — the unfailed twin: the same stamps weigh 800
    // there while weighing 900 here once a failed record
    // stands at natural dims), weigh the failed records at
    // natural dims at natural dims (op 241 — the failed twin:
    // the same stamps weigh 100 there while weighing 900
    // here), weigh every with-img_id record at natural dims
    // at natural dims (op 242 — the img_id-gated twin:
    // identical figures here wherever every natural-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 242 falls to 800 while this sum holds
    // at 836), weigh every record at natural dims with no
    // gate at all (op 249 — the ungated parent: a record
    // behind nat_w 0 charges a zero natural term there while
    // falling here), weigh every record at both dims at
    // natural dims (op 254 — additionally demanding decoded
    // dims: a record at dec_w 0 falls there while weighing
    // here), weigh the records at decoded dims at natural
    // dims ungated (op 280 — the decoded-gated twin: the same
    // stamps weigh 800 there while weighing 900 here at
    // dec-zero), weigh the records at decoded dims at decoded
    // dims ungated (op 281 — the decoded-charge twin: the
    // same stamps weigh 160 there while weighing 800 here),
    // and count the records at natural dims (op 252) yet
    // never how many NATURAL bytes the records at natural
    // dims weigh with no other term, because op 267 drops
    // the failed records, op 241 drops the unfailed records,
    // op 242 demands an img_id, op 249 asks for no natural
    // dims, and op 252 counts records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 282 sums records at natural dims
    // weighing natural bytes exactly as the nat dims words
    // ops 113/114 report per record; values probe-verified,
    // probe-batch160.c/.log op 241/op 249 pins): a fresh
    // record at zero natural dims weighs zero here while
    // op 249 weighs it at once at natural dims (the nat-gate
    // separation pinned below), a failed record at natural
    // dims weighs here in full while op 267 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at natural dims weighs here at once
    // (pinned overlap with op 242's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 282 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 267 pinned 800, op 241 pinned 0 and op 249 pinned
    // 800 — the partition 800+0==800, op 280 pinned 800,
    // op 281 pinned 160; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 900 (800+100, the failed record weighing here in full)
    // with op 267 pinned 800, op 241 pinned 100 and op 249
    // pinned 900 — the partition 800+100==900, op 280 pinned
    // 900, op 281 pinned 244; restamp failed img 0 nat 9x1
    // dec 2x3: 836 (800+36) with op 241 pinned 36 and op 242
    // pinned 800 — the partition HOLDS at img_id 0 against
    // the img_id-gated twin, the pinned img_id separation,
    // op 281 pinned 184 and op 280 pinned 836 there;
    // restamps at nat 0x5 / nat 5x0 on the failed record: 800
    // still each (the nat gate drops the failed record here;
    // idx 0 alone weighs 800 — op 241 pinned 0, op 242 holding
    // at 800, op 281 holding at 244 there — the nat
    // separation, inverse of batch159); restamps at dec 0x9 /
    // dec 3x0 on the failed record: 900 still each in full
    // (NO dec term gates this sum: the dec-zero failed record
    // weighs its 100 natural bytes here beside op 280 falling
    // to 800 and op 281 falling to 160 on their dec gates —
    // the dec separation, inverse of batch159); idx 0 restamp
    // failed: 900 still (the failed toggle moves nothing
    // here: idx 0 failed at natural dims still weighs its 800
    // beside idx 1 behind dec_h 0 still counted here by the
    // nat gate) with op 267 pinned 0, op 241 pinned 900 and
    // op 249 pinned 900 — the partition 0+900==900, op 280
    // pinned 800, op 281 pinned 160; chrome failed nat 4x4
    // dec 2x6: 64 with op 241 pinned 64, op 249 pinned 64 and
    // op 267 pinned 0 (partition 0+64==64), op 281 pinned 48,
    // op 280 pinned 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 64 here — NO failed term,
    // op 281 pinned 48 and op 280 pinned 64 there).
    // Ops 0-281 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280/281
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 282 { return total_natural_natural_image_bytes(eng); }
    // Batch 161 (#206): the per-document TOTAL natural-gated
    // DECODED image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 283
    // answers the sum of dec_w*dec_h*4 over records with
    // natural dims both nonzero (NO failed term, NO img_id
    // term, NO dec-nonzero terms): the ungated twin of
    // `unfailed_natural_decoded_image_bytes` op 266 and
    // `failed_natural_decoded_image_bytes` op 237 on the
    // same gate — the ungated parent of ops 237/250/266,
    // exactly as `total_decoded_image_bytes` op 250 stands
    // as the ungated decoded parent inside the ungated
    // family; this sum is the decoded-charge twin of batch
    // 160's `total_natural_natural_image_bytes` op 282 on
    // the same gate and the gate-swap twin of batch 159's
    // `total_decoded_decoded_image_bytes` op 281.
    // Until op 283 a host auditing image adoption could weigh
    // the unfailed records at natural dims at decoded dims
    // (op 266 — the unfailed twin: the same stamps weigh 160
    // there while weighing 244 here once a failed record
    // stands at natural dims), weigh the failed records at
    // natural dims at decoded dims (op 237 — the failed twin:
    // the same stamps weigh 84 there while weighing 244
    // here), weigh every with-img_id record at natural dims
    // at decoded dims (op 240 — the img_id-gated twin:
    // identical figures here wherever every natural-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 240 falls to 160 while this sum holds
    // at 184), weigh every record at decoded dims with no
    // gate at all (op 250 — the ungated decoded parent: a
    // record behind nat_w 0 still weighs its 84 decoded bytes
    // there while falling here), weigh every record at both
    // dims at decoded dims (op 255 — additionally demanding
    // decoded dims: a record at dec_w 0 falls there at a
    // zero charge while standing under the nat gate here),
    // weigh the records at natural dims at natural dims
    // ungated (op 282 — the natural-charge twin: the same
    // stamps weigh 800 there while weighing 160 here), weigh
    // the records at decoded dims at decoded dims ungated
    // (op 281 — the decoded-gated twin: the same stamps weigh
    // 244 there while weighing 160 here at nat-zero), and
    // count the records at natural dims (op 252) yet never
    // how many DECODED bytes the records at natural dims
    // weigh with no other term, because op 266 drops the
    // failed records, op 237 drops the unfailed records,
    // op 240 demands an img_id, op 250 asks for no natural
    // dims, and op 252 counts records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 283 sums records at natural dims
    // weighing decoded bytes exactly as the dec dims words
    // ops 115/116 report per record; values probe-verified,
    // probe-batch161.c/.log op 237/op 250 pins): a fresh
    // record at zero natural dims weighs zero here while
    // op 250 weighs it at once at decoded dims (the nat-gate
    // separation pinned below), a failed record at natural
    // dims weighs here in full while op 266 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at natural dims weighs here at once
    // (pinned overlap with op 240's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 283 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 266 pinned 160, op 237 pinned 0 and op 250 pinned
    // 160 — the partition 160+0==160, op 282 pinned 800,
    // op 281 pinned 160; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 244 (160+84, the failed record weighing here in full)
    // with op 266 pinned 160, op 237 pinned 84 and op 250
    // pinned 244 — the partition 160+84==244, op 282 pinned
    // 900, op 281 pinned 244; restamp failed img 0 nat 9x1
    // dec 2x3: 184 (160+24) with op 237 pinned 24 and op 240
    // pinned 160 — the partition HOLDS at img_id 0 against
    // the img_id-gated twin, the pinned img_id separation,
    // op 281 pinned 184 and op 282 pinned 836 there;
    // restamps at nat 0x5 / nat 5x0 on the failed record: 160
    // still each (the nat gate drops the failed record here;
    // idx 0 alone weighs 160 — op 237 pinned 0, op 240 holding
    // at 160, op 281 holding at 244 there — the nat
    // separation, inverse of batch160); restamps at dec 0x9 /
    // dec 3x0 on the failed record: 160 still each (NO
    // dec-nonzero term gates this sum: the dec-zero failed
    // record stands under the nat gate here at a zero decoded
    // charge beside op 280 falling to 800 and op 281 falling
    // to 160 on their dec gates and op 282 holding at 900 —
    // the dec separation, inverse of batch160); idx 0 restamp
    // failed: 160 still (the failed toggle moves nothing
    // here: idx 0 failed at natural dims still weighs its 160
    // beside idx 1 behind dec_h 0 still standing under the
    // nat gate here at a zero decoded charge) with op 266
    // pinned 0, op 237 pinned 160 and op 250 pinned 160 — the
    // partition 0+160==160, op 280 pinned 800, op 281 pinned
    // 160, op 282 pinned 900; chrome failed nat 4x4 dec 2x6:
    // 48 with op 237 pinned 48, op 250 pinned 48 and op 266
    // pinned 0 (partition 0+48==48), op 281 pinned 48, op 282
    // pinned 64, op 280 pinned 64; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back to
    // the zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 48 here — NO failed term,
    // op 281 pinned 48 and op 282 pinned 64 there).
    // Ops 0-282 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/237/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280/281/282
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 283 { return total_natural_decoded_image_bytes(eng); }
    // Batch 162 (#206): the per-document TOTAL image RECORD
    // COUNT, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 284 answers the count
    // of every record (NO failed term, NO img_id term, NO nat
    // terms, NO dec terms): the ungated twin of
    // `unfailed_image_count` op 256 and `failed_image_count`
    // op 211 — the ungated parent of ops 211/243/256, exactly
    // as `total_natural_image_bytes` op 249 stands as the
    // ungated parent inside the ungated family; this count is
    // the count twin of batch 158's `total_natural_image_bytes`
    // op 249 (charge twin).
    // Until op 284 a host auditing image adoption could count
    // the unfailed records (op 256 — the unfailed twin: the
    // same stamps count 1 there while counting 2 here once a
    // failed record stands), count the failed records
    // (op 211 — the failed twin: the same stamps count 1
    // there while counting 2 here), count every with-img_id
    // record (op 243 — the img_id-gated twin: the same stamps
    // count 1 there at the img_id-0 stamp while counting 2
    // here), count the records at decoded dims (op 251 — the
    // decoded-gated count twin: a record behind dec_w 0 falls
    // there while counting here), count the records at natural
    // dims (op 252 — the natural-gated count twin: a record
    // behind nat_w 0 falls there while counting here), count
    // the records at both dims (op 253 — additionally demanding
    // both dims: a record at either zero falls there while
    // counting here), weigh every record at natural dims with
    // no gate at all (op 249 — the ungated natural parent: the
    // same stamps weigh 900 there while counting 2 here), and
    // read the raw record length (op 5 — the pinned parent:
    // the same figures here on every stamp, separated
    // structurally by the aggregate-read gate here against
    // the raw len there) yet never how many RECORDS stand in
    // the document with no other term inside the gated family,
    // because op 256 drops the failed records, op 211 drops
    // the unfailed records, op 243 demands an img_id and
    // ops 251/252/253 demand dims.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 284 counts records exactly as the raw
    // length op 5 reports per document; values probe-verified,
    // probe-batch162.c/.log op 211/op 256 pins): a fresh
    // record at zero dims counts here at once while
    // op 249/op 250 weigh it at zero (the count/charge
    // separation pinned below), a failed record counts here
    // in full while op 256 drops it (the failed-word
    // separation pinned below), and an adopted not-failed
    // record counts here at once (pinned overlap with
    // op 5's first 2).
    // Lifecycle (probe-verified): a fresh load counts every
    // record (img_id/nat/dec all 0, failed 0 — page 2,
    // chrome 1, while op 249/op 250 weigh 0/0); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // nothing here in any document (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 2 still with
    // op 256 pinned 2, op 211 pinned 0 and op 5 pinned 2 —
    // the partition 2+0==2==op 5, op 249 pinned 800; idx 1
    // failed nat 5x5 dec 3x7 img 9: 2 still with op 256
    // pinned 1, op 211 pinned 1 and op 5 pinned 2 — the
    // partition 1+1==2==op 5, op 249 pinned 900; restamp
    // failed img 0 nat 9x1 dec 2x3: 2 still with op 211
    // pinned 1 and op 243 pinned 1 — the partition HOLDS at
    // img_id 0 against the img_id-gated parent, the pinned
    // img_id separation, op 249 pinned 836 there; restamps
    // at nat 0x5 / nat 5x0 on the failed record: 2 still each
    // (NO nat term gates this count: the nat-zero failed
    // record still counts here beside op 252 falling to 1 —
    // the nat separation, inverse of batch161); restamps at
    // dec 0x9 / dec 3x0 on the failed record: 2 still each
    // (NO dec term gates this count beside op 251 falling
    // to 1 — the dec separation, inverse of batch161); idx 0
    // restamp failed: 2 still (the failed toggle moves
    // nothing here: idx 0 failed still counts here beside
    // idx 1 behind dec_h 0 still counted here) with op 256
    // pinned 0, op 211 pinned 2 and op 5 pinned 2 — the
    // partition 0+2==2==op 5, op 283 pinned 160; chrome
    // failed nat 4x4 dec 2x6: 1 with op 211 pinned 1, op 5
    // pinned 1 and op 256 pinned 0 (partition 0+1==1),
    // op 249 pinned 64, op 253 pinned 1; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the count 2 while op 256 returns
    // to 2 and chrome still counting its failed record's 1
    // here — NO failed term, op 5 pinned 1 there).
    // Ops 0-283 keep exact semantics (ops
    // 211/243/249/251/252/253/256/280/281/282/283
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 284 { return total_image_count(eng); }
    // Batch 163 (#206): the per-document with-img_id
    // NATURAL-dims image RECORD COUNT, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 285 answers the count of records with
    // `img_id != 0` AND natural dims both nonzero (NO failed
    // term, NO decoded-dims term): the count twin of
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // natural gate — the ungated twin of
    // `unfailed_id_natural_image_count` op 279 (batch 157)
    // and `failed_id_natural_image_count` op 226 on the
    // img_id+natural gate, exactly as
    // `total_natural_image_count` op 252 stands as the
    // ungated parent inside the ungated family; this count
    // is the ungated parent of ops 226/279 and the
    // natural-count twin of `id_image_count` op 243.
    // Until op 285 a host auditing image adoption could
    // count the unfailed records with an img_id at natural
    // dims (op 279 — the unfailed twin: the same stamps
    // count 1 there while counting 2 here once a failed
    // record with an img_id stands at natural dims), count
    // the FAILED records with an img_id at natural dims
    // (op 226 — the failed twin: the same stamps count 1
    // there while counting 2 here), count every with-img_id
    // record (op 243 — the img_id-gated parent: a record
    // behind nat_w 0 still counts there at 2 while falling
    // here to 1 — the nat separation), count the records at
    // natural dims with no identity term (op 252 — the
    // ungated natural parent: the img_id-0 failed record
    // still counts there at 2 while falling here to 1 — the
    // img_id separation), weigh the with-img_id records at
    // natural dims (op 244 — the natural-charge twin on the
    // img_id gate: the same stamps weigh 800 there while
    // counting 1 here), and count the unfailed records at
    // natural dims (op 260 — the same stamps count 1 there
    // while counting 2 here with the failed record) yet
    // never how many RECORDS stand WITH an img_id AT
    // NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 285 counts records exactly as the
    // img_id word op 112 and the nat dims words ops 113/114
    // report per record; values probe-verified,
    // probe-batch163.c/.log op 226/op 279 pins): a fresh
    // record at img_id 0 counts zero here while op 252
    // counts it at once (the img_id separation pinned
    // below), a failed record with an img_id at natural dims
    // counts here in full while op 279 drops it (the failed
    // separation pinned below), and an adopted not-failed
    // record at natural dims counts here at once (pinned
    // overlap with op 243's first 1).
    // Lifecycle (probe-verified): a fresh load counts zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 252 stands at 0/0 and op 279 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 285 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 1 at once with op 243 pinned 1, op 226 pinned 0,
    // op 279 pinned 1, op 252 pinned 1 — the partition
    // 1+0==1, twin overlap and gate separation; idx 1
    // failed nat 5x5 dec 3x7 img 9: 2 with op 226 pinned 1
    // and op 243 pinned 2 — the complement standing here in
    // full beside idx 0, partition 1+1==2; restamp failed
    // img 0 nat 9x1 dec 2x3: 1 with op 226 pinned 0, op 243
    // pinned 1, op 252 pinned 2 and op 279 pinned 1 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 252 holding at 2 — the
    // partition 1+0==1 HOLDS at img_id 0, the pinned img_id
    // separation; restamps at nat 0x5 / nat 5x0 on the
    // failed record: 1 still each with op 226 pinned 0 and
    // op 243 pinned 2 — the nat-zero failed record falls
    // here and in both split twins alike while the parent
    // op 243 still counts it (the nat separation, inverse
    // of batch162); restamps at dec 0x9 / dec 3x0 on the
    // failed record: 2 still each with op 226 pinned 1 and
    // op 243 pinned 2 — NO dec term gates this count, the
    // failed record behind dec_w 0 still counting in all
    // three (partition 1+1==2 beside op 246 falling to 1 —
    // the dec separation); idx 0 restamp failed: 2 still
    // with op 279 pinned 0, op 226 pinned 2 and op 243
    // pinned 2 — the failed toggle moves nothing here
    // (partition 0+2==2; idx 1 behind dec_h 0 still counted
    // here); chrome failed nat 4x4 dec 2x6: 1 with op 226
    // pinned 1, op 243 pinned 1 and op 279 pinned 0
    // (partition 0+1==1); out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back
    // to the zero count while op 279 returns to 0 and
    // chrome still counting its failed record's 1 here).
    // Ops 0-284 keep exact semantics (ops
    // 226/243/244/246/252/279
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 285 { return id_natural_image_count(eng); }
    // Batch 164 (#206): the per-document with-img_id
    // NATURAL-gated DECODED image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 286 answers the decoded byte charge
    // `dec_w*dec_h*4` of records with `img_id != 0` AND
    // natural dims both nonzero (NO failed term, NO
    // dec-nonzero terms): the decoded-charge twin of
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // img_id+natural gate — the ungated twin of
    // `unfailed_id_natural_decoded_image_bytes` op 278
    // (batch 156) and `failed_id_natural_decoded_image_bytes`
    // op 240 on the img_id+natural gate, exactly as
    // `total_natural_decoded_image_bytes` op 283 stands as
    // the ungated parent inside the ungated family; this
    // sum is the ungated parent of ops 240/278 and the
    // decoded-charge twin of op 244.
    // Until op 286 a host auditing image adoption could
    // weigh the unfailed records with an img_id at natural
    // dims by their decoded pixels (op 278 — the unfailed
    // twin: the same stamps weigh 160 there while weighing
    // 244 here once a failed record with an img_id stands
    // at natural dims), weigh the FAILED records with an
    // img_id at natural dims by their decoded pixels
    // (op 240 — the failed twin: the same stamps weigh 84
    // there while weighing 244 here), weigh every with-img_id
    // record by its decoded pixels (op 245 — the img_id-gated
    // parent: a record behind nat_w 0 still weighs there at
    // 244 while falling here to 160 — the nat separation),
    // weigh the records at natural dims by their decoded
    // pixels with no identity term (op 283 — the ungated
    // natural parent: the img_id-0 failed record still
    // weighs there at 184 while falling here to 160 — the
    // img_id separation), weigh the with-img_id records at
    // natural dims by their natural pixels (op 244 — the
    // natural-charge twin on the img_id gate: the same
    // stamps weigh 800 there while weighing 160 here), and
    // weigh the unfailed records at natural dims by their
    // decoded pixels (op 266 — the same stamps weigh 160
    // there while weighing 244 here with the failed record)
    // yet never how many DECODED BYTES stand WITH an img_id
    // AT NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 286 sums records exactly as the
    // img_id word op 112 and the nat/dec dims words ops
    // 113/114/115/116 report per record; values
    // probe-verified, probe-batch164.c/.log op 240/op 278
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 283 weighs it once decoded (the img_id
    // separation pinned below), a failed record with an
    // img_id at natural dims weighs here in full while
    // op 278 drops it (the failed separation pinned
    // below), and an adopted not-failed record at natural
    // dims weighs here at once (pinned overlap with
    // op 245's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 283 stands at 0/0 and op 278 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 286 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 160 at once with op 245 pinned 160, op 240 pinned
    // 0, op 278 pinned 160, op 283 pinned 160 — the
    // partition 160+0==160, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 244
    // with op 240 pinned 84 and op 245 pinned 244 — the
    // complement standing here in full beside idx 0,
    // partition 160+84==244; restamp failed img 0 nat 9x1
    // dec 2x3: 160 with op 240 pinned 0, op 245 pinned 160,
    // op 283 pinned 184 and op 278 pinned 160 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 283 holding at 184 — the
    // partition 160+0==160 HOLDS at img_id 0, the pinned
    // img_id separation; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 160 still each with op 240 pinned
    // 0 and op 245 pinned 244 — the nat-zero failed record
    // falls here and in both split twins alike while the
    // parent op 245 still weighs it (the nat separation,
    // inverse of batch163's dec separation); restamps at
    // dec 0x9 / dec 3x0 on the failed record: 160 still
    // each with op 240 pinned 0 and op 244 pinned 900 — NO
    // dec term gates this sum, the failed record behind
    // dec_w 0 charging a zero term here and in both split
    // twins alike (partition 160+0==160 beside op 244
    // holding at 900 — the dec separation); idx 0 restamp
    // failed: 160 still with op 278 pinned 0, op 240 pinned
    // 160 and op 245 pinned 160 — the failed toggle moves
    // nothing here (partition 0+160==160; idx 1 behind
    // dec_h 0 charging a zero term here); chrome failed
    // nat 4x4 dec 2x6: 48 with op 240 pinned 48, op 245
    // pinned 48 and op 278 pinned 0 (partition 0+48==48);
    // out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero weight while op 278 returns to 0 and chrome
    // still weighing its failed record's 48 here).
    // Ops 0-285 keep exact semantics (ops
    // 240/244/245/278/283/285
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 286 { return id_natural_decoded_image_bytes(eng); }
    // Batch 165 (#206): the per-document with-img_id
    // NATURAL-gated NATURAL image BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 287 answers the natural byte charge
    // `nat_w*nat_h*4` of records with `img_id != 0` AND
    // natural dims both nonzero (NO failed term, NO
    // dec-nonzero terms): the natural-charge twin of
    // `id_natural_decoded_image_bytes` op 286 (batch 164) on
    // the img_id+natural gate — the ungated twin of
    // `unfailed_id_natural_natural_image_bytes` op 274
    // (batch 152) and `failed_id_natural_natural_image_bytes`
    // op 242 on the img_id+natural gate, exactly as
    // `total_natural_natural_image_bytes` op 282 stands as
    // the ungated parent inside the ungated family; this
    // sum is the ungated parent of ops 242/274 and the
    // natural-charge twin of op 286.
    // Until op 287 a host auditing image adoption could
    // weigh the unfailed records with an img_id at natural
    // dims by their natural pixels (op 274 — the unfailed
    // twin: the same stamps weigh 800 there while weighing
    // 900 here once a failed record with an img_id stands
    // at natural dims), weigh the FAILED records with an
    // img_id at natural dims by their natural pixels
    // (op 242 — the failed twin: the same stamps weigh 100
    // there while weighing 900 here), weigh every with-img_id
    // record by its natural pixels (op 244 — the img_id-gated
    // parent: a record behind nat_w 0 still weighs there at
    // 800 while falling here to 800 with a zero term — the
    // nat separation), weigh the records at natural dims by
    // their natural pixels with no identity term (op 282 —
    // the ungated natural parent: the img_id-0 failed record
    // still weighs there at 836 while falling here to 800 —
    // the img_id separation), weigh the with-img_id records
    // at natural dims by their decoded pixels (op 286 — the
    // decoded-charge twin on the img_id gate: the same
    // stamps weigh 160 there while weighing 800 here), and
    // weigh the unfailed records at natural dims by their
    // natural pixels (op 267 — the same stamps weigh 800
    // there while weighing 900 here with the failed record)
    // yet never how many NATURAL BYTES stand WITH an img_id
    // AT NATURAL DIMS with no failed term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 287 sums records exactly as the
    // img_id word op 112 and the nat/dec dims words ops
    // 113/114/115/116 report per record; values
    // probe-verified, probe-batch165.c/.log op 242/op 274
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 282 weighs it once decoded (the img_id
    // separation pinned below), a failed record with an
    // img_id at natural dims weighs here in full while
    // op 274 drops it (the failed separation pinned
    // below), and an adopted not-failed record at natural
    // dims weighs here at once (pinned overlap with
    // op 244's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 282 stands at 0/0 and op 274 at
    // 0/0); a routed `hokka_image_set_meta_decoded` stamp
    // (image op 4) moves op 287 in the stamped document only
    // (page idx 0 adopted not-failed nat 20x10 dec 5x8 img
    // 7: 800 at once with op 244 pinned 800, op 242 pinned
    // 0, op 274 pinned 800, op 282 pinned 800 — the
    // partition 800+0==800, twin overlap and gate
    // separation; idx 1 failed nat 5x5 dec 3x7 img 9: 900
    // with op 242 pinned 100 and op 244 pinned 900 — the
    // complement standing here in full beside idx 0,
    // partition 800+100==900; restamp failed img 0 nat 9x1
    // dec 2x3: 800 with op 242 pinned 0, op 244 pinned 800,
    // op 282 pinned 836 and op 274 pinned 800 — the
    // img_id-0 failed record invisible here and in both
    // split twins alike beside op 282 holding at 836 — the
    // partition 800+0==800 HOLDS at img_id 0, the pinned
    // img_id separation; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 800 still each with op 242 pinned
    // 0 and op 244 pinned 800 — the nat-zero failed record
    // charges a zero term here and in both split twins
    // alike while the parent op 244 still weighs its zero
    // term (the nat separation, inverse of batch164's dec
    // separation); restamps at dec 0x9 / dec 3x0 on the
    // failed record: 900 still each with op 242 pinned 100
    // and op 244 pinned 900 — NO dec term gates this sum,
    // the failed record behind dec_w 0 still weighing its
    // 100 natural bytes here and in both split twins alike
    // (partition 800+100==900 beside op 230 falling to 800
    // — the dec separation, inverse of batch163's dec
    // separation at the count); idx 0 restamp failed: 900
    // still with op 274 pinned 0, op 242 pinned 900 and op
    // 244 pinned 900 — the failed toggle moves nothing
    // here (partition 0+900==900; idx 1 behind dec_h 0
    // still weighing here); chrome failed nat 4x4 dec 2x6:
    // 64 with op 242 pinned 64, op 244 pinned 64 and op 274
    // pinned 0 (partition 0+64==64); out-of-range stamps
    // move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero weight while op 274 returns to 0 and chrome
    // still weighing its failed record's 64 here).
    // Ops 0-286 keep exact semantics (ops
    // 242/244/274/282/286
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 287 { return id_natural_natural_image_bytes(eng); }
// Background-image record COUNT (batch 166, #206): the
    // per-document ownerless image-record count, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 288 counts records with `dom_dense == NONE_U32` — the
    // CSS background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node —
    // NO failed term, NO img_id term, NO nat terms, NO dec
    // terms: the ownerless-gate twin of `total_image_count`
    // op 284 inside the ungated family. This count and the
    // owned records partition op 284 on every stamp (pinned
    // 1+2==3 on the page fixture, 1+1==2 in chrome).
    // Until op 288 a host auditing image adoption could count
    // every record (op 284 — the same stamps count 3 here while
    // counting 1 background record), count the with-img_id
    // records (op 243 — an adopted background record counts
    // there while standing here at 1), weigh every record by
    // natural pixels (op 249 — the same stamps weigh 936 there
    // while counting 1 here), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many OWNERLESS records stand in the document.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 288 counts the `dom_dense` word op 118
    // reports per record; values probe-verified,
    // probe-batch166.c/.log): a fresh background record counts
    // here at once (page 1 / chrome 1 at load), a failed
    // background record still counts here in full while op 256
    // drops it (the failed separation pinned below), and an
    // adopted background record counts here unchanged beside
    // op 243 climbing (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 288 nothing in any document — the ownerless gate reads
    // the parse-time `dom_dense` stamp only; `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // background record in that document.
    // Ops 0-287 keep exact semantics (op 284 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 288 { return background_image_count(eng); }
// Background-image natural BYTES (batch 167, #206): the
    // per-document ownerless natural image bytes, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 289 sums nat_w*nat_h*4 over records with
    // `dom_dense == NONE_U32` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node — NO failed term, NO img_id term, NO
    // nat-nonzero terms, NO dec-nonzero terms: the natural-charge
    // twin of `background_image_count` op 288 (batch 166) on the
    // ownerless gate. This sum and the owned records' natural
    // bytes partition op 249 on every stamp (pinned 0+900==900
    // on the adopted-owned stamp, 36+900==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1,
    // 72+64==136 in chrome with the background record at nat 6x3).
    // Until op 289 a host auditing image adoption could count the
    // ownerless records (op 288 — the same stamps count 1 there
    // while weighing 36 here), weigh every record by natural
    // pixels (op 249 — the same stamps weigh 936 there while
    // weighing 36 here), weigh the with-img_id natural-gated
    // records (op 287 — an adopted background record weighs 36
    // here while standing at 900 there before adoption), and read
    // one record's raw `dom_dense` word (op 118 — the per-record
    // parent) yet never how many natural bytes the OWNERLESS
    // records hold in the document.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 289 sums the natural dims of the records
    // whose `dom_dense` word op 118 reports as NONE_U32; values
    // probe-verified, probe-batch167.c/.log): a fresh background
    // record weighs 0 here (page 0 / chrome 0 at load), a failed
    // background record still weighs its natural bytes in full
    // while op 256 drops it (the failed separation pinned
    // below), and an adopted background record weighs here
    // unchanged beside op 287 climbing (the img_id separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 289 in the stamped document only by the restamped
    // record's natural dims when that record stands ownerless —
    // the ownerless gate reads the parse-time `dom_dense` stamp
    // only; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the background record in that document.
    // Ops 0-288 keep exact semantics (op 288 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 289 { return background_natural_image_bytes(eng); }
// Background-image decoded BYTES (batch 168, #206): the
    // per-document ownerless decoded image bytes, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 290 sums dec_w*dec_h*4 over records with
    // `dom_dense == NONE_U32` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node — NO failed term, NO img_id term, NO
    // nat-nonzero terms, NO dec-nonzero terms: the decoded-charge
    // twin of `background_natural_image_bytes` op 289 (batch 167)
    // on the ownerless gate. This sum and the owned records'
    // decoded bytes partition op 250 on every stamp (pinned
    // 0+160==160 on the adopted-owned stamp, 24+244==268 with the
    // background record itself stamp-failed at img_id 0 dec 2x3,
    // 8+48==56 in chrome with the background record at dec 2x1).
    // Until op 290 a host auditing image adoption could count the
    // ownerless records (op 288 — the same stamps count 1 there
    // while weighing 24 here), weigh every record by decoded
    // pixels (op 250 — the same stamps weigh 268 there while
    // weighing 24 here), weigh the with-img_id natural-gated
    // records by decoded pixels (op 286 — an adopted background
    // record weighs 24 here while standing at 244 there before
    // adoption), weigh the unfailed records by decoded pixels
    // (op 258 — a failed background record weighs 24 here while
    // standing at 160 there), weigh the ownerless records by
    // natural pixels (op 289 — the same stamp weighs 36 there
    // while weighing 24 here), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet never
    // how many DECODED bytes the OWNERLESS records hold in the
    // document.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 290 sums the decoded dims of the records
    // whose `dom_dense` word op 118 reports as NONE_U32; values
    // probe-verified, probe-batch168.c/.log): a fresh background
    // record weighs 0 here (page 0 / chrome 0 at load), a failed
    // background record still weighs its decoded bytes in full
    // while op 258 drops it (the failed separation pinned
    // below), and an adopted background record weighs here
    // unchanged beside op 286 climbing (the img_id separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 290 in the stamped document only by the restamped
    // record's decoded dims when that record stands ownerless —
    // the ownerless gate reads the parse-time `dom_dense` stamp
    // only; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the background record in that document.
    // Ops 0-289 keep exact semantics (op 289 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 290 { return background_decoded_image_bytes(eng); }
// Owned image COUNT (batch 169, #206): the per-document
    // owned image-record count, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 291 counts records with `dom_dense != NONE_U32` — the
    // `<img>`-owned records (`css_compute_styles`,
    // core/css.goose, stamps NONE_U32 only on CSS
    // background-image resources) — NO failed term, NO img_id
    // term, NO nat terms, NO dec terms: the owned-gate
    // complement of `background_image_count` op 288 (batch 166)
    // inside the ungated family. This count and op 288
    // partition op 284 on every stamp (pinned 2+1==3 page /
    // 1+1==2 chrome; held with an owned record adopted, failed,
    // restamped img 0, and with the background record itself
    // stamp-failed / adopted img 77 / at nat_w 0 / dec_w 0 /
    // dec_h 0 — the failed/img_id/nat/dec separations pinned
    // below).
    // Until op 291 a host auditing image ownership could count
    // the ownerless records (op 288 — the same stamps count 1
    // there while counting 2 here), count every record
    // (op 284 — the same stamps count 3 there while counting 2
    // here), weigh the ownerless records by natural/decoded
    // pixels (ops 289/290 — the same stamps weigh 36/24 there
    // while counting 2 here), count the failed records
    // (op 211 — a failed owned record raises it while this
    // count stands at 2), and read one record's raw `dom_dense`
    // word (op 118 — the per-record parent) yet never how many
    // OWNED records the document holds without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 291 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32; values
    // probe-verified, probe-batch169.c/.log): a fresh document
    // counts its owned records at load (page 2 / chrome 1), an
    // adopted or failed owned record still counts here in full
    // (the failed separation pinned below), and an adopted
    // background record never joins this count (the img_id
    // separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) never
    // moves op 291 in any document — the owned gate reads the
    // parse-time `dom_dense` stamp only; `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-290 keep exact semantics (op 290 keeps its gate —
//    pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 291 { return owned_image_count(eng); }
// Owned natural image BYTES (batch 170, #206): the
    // per-document owned natural image bytes, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 292 sums nat_w*nat_h*4 over records with
    // `dom_dense != NONE_U32` — the `<img>`-owned records
    // (`css_compute_styles`, core/css.goose, stamps NONE_U32
    // only on CSS background-image resources) — NO failed term,
    // NO img_id term, NO nat-nonzero terms, NO dec terms: the
    // owned natural-charge twin of `owned_image_count` op 291
    // (batch 169) on the owned gate. This sum and op 289
    // partition op 249 on every stamp (pinned 800+0==800 on the
    // adopted-owned stamp, 900+36==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1,
    // 64+72==136 in chrome with the background record at nat
    // 6x3).
    // Until op 292 a host auditing image ownership could weigh
    // the ownerless records' natural bytes (op 289 — the same
    // stamps weigh 36 there while weighing 900 here), weigh
    // every record by natural pixels (op 249 — the same stamps
    // weigh 936 there while weighing 900 here), weigh the
    // unfailed records by natural pixels (op 257 — a failed
    // owned record weighs 100 here while standing at 800
    // there), count the owned records (op 291 — the same
    // stamps count 2 there while weighing 900 here), and read
    // one record's raw `dom_dense` word (op 118 — the
    // per-record parent) yet never how many NATURAL bytes the
    // OWNED records hold in the document without an op-118
    // scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 292 sums the natural dims of the records
    // whose `dom_dense` word op 118 reports as not NONE_U32;
    // values probe-verified, probe-batch170.c/.log): a fresh
    // document weighs 0 here (page 0 / chrome 0 at load), a
    // failed owned record still weighs its natural bytes in
    // full while op 257 drops it (the failed separation pinned
    // below), and an adopted background record never joins
    // this sum (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 292 in the stamped document only by the restamped
    // record's natural dims when that record stands owned —
    // the owned gate reads the parse-time `dom_dense` stamp
    // only; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-291 keep exact semantics (op 291 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 292 { return owned_natural_image_bytes(eng); }
// Owned decoded image BYTES (batch 171, #206): the
    // per-document owned decoded image bytes, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent).
    // Op 293 sums dec_w*dec_h*4 over records with
    // `dom_dense != NONE_U32` — the `<img>`-owned records
    // (`css_compute_styles`, core/css.goose, stamps NONE_U32
    // only on CSS background-image resources) — NO failed term,
    // NO img_id term, NO nat terms, NO dec-nonzero terms: the
    // owned decoded-charge twin of `owned_natural_image_bytes`
    // op 292 (batch 170) on the owned gate. This sum and op 290
    // partition op 250 on every stamp (pinned 160+0==160 on the
    // adopted-owned stamp, 244+24==268 with the background
    // record itself stamp-failed at img_id 0 dec 2x3,
    // 48+8==56 in chrome with the background record at dec
    // 2x1).
    // Until op 293 a host auditing image ownership could weigh
    // the ownerless records' decoded bytes (op 290 — the same
    // stamps weigh 24 there while weighing 244 here), weigh
    // every record by decoded pixels (op 250 — the same stamps
    // weigh 268 there while weighing 244 here), weigh the
    // unfailed records by decoded pixels (op 258 — a failed
    // owned record weighs 84 here while standing at 160
    // there), weigh the owned records by natural pixels
    // (op 292 — the same stamps weigh 900 there while
    // weighing 244 here), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many DECODED bytes the OWNED records hold in
    // the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 293 sums the decoded dims of the records
    // whose `dom_dense` word op 118 reports as not NONE_U32;
    // values probe-verified, probe-batch171.c/.log): a fresh
    // document weighs 0 here (page 0 / chrome 0 at load), a
    // failed owned record still weighs its decoded bytes in
    // full while op 258 drops it (the failed separation pinned
    // below), and an adopted background record never joins
    // this sum (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 293 in the stamped document only by the restamped
    // record's decoded dims when that record stands owned —
    // the owned gate reads the parse-time `dom_dense` stamp
    // only; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-292 keep exact semantics (op 292 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 293 { return owned_decoded_image_bytes(eng); }
// Background-image decoded-gated COUNT (batch 172, #206):
    // the per-document ownerless image-record count at decoded
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 294 counts records with
    // `dom_dense == NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, at decoded dims — NO failed term,
    // NO img_id term, NO nat terms: the decoded-gated count
    // twin of `background_image_count` op 288 (batch 166) on
    // the ownerless gate. This count and the owned records'
    // decoded-gated count (op-115/116/118 scan) partition
    // op 251 on every stamp (pinned 0+1==1 on the
    // adopted-owned stamp, 1+2==3 with the background record
    // itself stamp-failed at img_id 0 dec 2x3, 1+1==2 in
    // chrome with the background record at dec 2x1).
    // Until op 294 a host auditing background resources could
    // count the ownerless records (op 288 — the same stamps
    // count 1 there while counting 0 here at dec_w 0), count
    // every record at decoded dims (op 251 — the same stamps
    // count 3 there while counting 1 here), weigh the
    // ownerless records by natural/decoded pixels (ops 289/290
    // — the same stamps weigh 36/24 there while counting 1
    // here), count the failed records (op 211 — a failed
    // background record raises it while this count stands at
    // 1 with no failed term), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many OWNERLESS records stand AT DECODED DIMS
    // in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 294 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // dec words ops 115/116 report as nonzero; values
    // probe-verified, probe-batch172.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero decoded dims), a failed background
    // record still counts here at decoded dims while op 256
    // drops it (the failed separation pinned below), and an
    // adopted background record at decoded dims still counts
    // here (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 294 in the stamped document only by the restamped
    // record's decoded dims when that record stands ownerless
    // — the ownerless gate reads the parse-time `dom_dense`
    // stamp only; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118 answering 0
    // at the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background record in
    // that document.
    // Ops 0-293 keep exact semantics (op 288 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 294 { return background_decoded_image_count(eng); }
// Background-image decoded-gated NATURAL BYTES (batch 173, #206):
    // the per-document ownerless natural-byte sum at decoded
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 295 sums nat_w*nat_h*4 over
    // records with `dom_dense == NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, at decoded dims — NO failed term,
    // NO img_id term, NO nat-nonzero terms: the natural-charge
    // twin of `background_decoded_image_count` op 294
    // (batch 172) on the ownerless dec gate. This sum and the
    // owned records' decoded-gated natural bytes (op-113/114/
    // 115/116/118 scan) partition op 280 on every stamp
    // (pinned 0+800==800 on the adopted-owned stamp,
    // 36+900==936 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 72+64==136 in
    // chrome with the background record at nat 6x3 dec 2x1).
    // Until op 295 a host auditing background resources could
    // count the ownerless records at decoded dims (op 294 —
    // the same stamps count 1 there while weighing 36 here),
    // weigh the ownerless records without the dec gate
    // (op 289 — the same stamps weigh 36 there while weighing
    // 0 here at dec_w 0), weigh every record at decoded dims
    // by natural pixels (op 280 — the same stamps weigh 936
    // there while weighing 36 here), weigh the ownerless
    // records by decoded pixels (op 290 — the same stamps
    // weigh 24 there while weighing natural 36 here), count
    // the failed records (op 211 — a failed background record
    // raises it while this sum stands at 36 with no failed
    // term), and read one record's raw `dom_dense` word
    // (op 118 — the per-record parent) yet never how many
    // NATURAL bytes the OWNERLESS records hold AT DECODED
    // DIMS in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 295 sums the records whose `dom_dense`
    // word op 118 reports as NONE_U32 and whose dec words
    // ops 115/116 report as nonzero; values probe-verified,
    // probe-batch173.c/.log): a fresh background record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // decoded dims), a failed background record still weighs
    // here in full while op 256 drops it (the failed
    // separation pinned below), and an adopted background
    // record at decoded dims still weighs here (the img_id
    // separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 295 in the stamped document only by the restamped
    // record's natural charge when that record stands
    // ownerless at decoded dims — the ownerless gate reads
    // the parse-time `dom_dense` stamp only; `dom_reset`
    // clears `images` outright, so a closed document answers
    // gated 0 (with op 118 answering 0 at the at-length
    // index, never NONE_U32) and only an explicit reload
    // re-registers the background record in that document.
    // Ops 0-294 keep exact semantics (op 294 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 295 { return background_decoded_natural_image_bytes(eng); }
// Background-image decoded-gated DECODED BYTES (batch 174, #206):
    // the per-document ownerless decoded-byte sum at decoded
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 296 sums dec_w*dec_h*4 over
    // records with `dom_dense == NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, at decoded dims — NO failed term,
    // NO img_id term, NO nat terms: the decoded-charge twin
    // of `background_decoded_natural_image_bytes` op 295
    // (batch 173) on the ownerless dec gate. This sum and the
    // owned records' decoded-gated decoded bytes (op-115/116/
    // 118 scan) partition op 281 on every stamp (pinned
    // 0+160==160 on the adopted-owned stamp, 24+244==268 with
    // the background record itself stamp-failed at img_id 0
    // dec 2x3, 8+48==56 in chrome with the background record
    // at dec 2x1).
    // Until op 296 a host auditing background resources could
    // count the ownerless records at decoded dims (op 294 —
    // the same stamps count 1 there while weighing 24 here),
    // weigh the ownerless records at decoded dims by natural
    // pixels (op 295 — the same stamps weigh 36 there while
    // weighing decoded 24 here), weigh every record at
    // decoded dims by decoded pixels (op 281 — the same
    // stamps weigh 268 there while weighing 24 here), weigh
    // the ownerless records by decoded pixels without the dec
    // gate (op 290 — the same stamps weigh 24 there while
    // weighing 0 here at dec_w 0), count the failed records
    // (op 211 — a failed background record raises it while
    // this sum stands at 24 with no failed term), and read
    // one record's raw `dom_dense` word (op 118 — the
    // per-record parent) yet never how many DECODED bytes the
    // OWNERLESS records hold AT DECODED DIMS in the document
    // without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 296 sums the records whose `dom_dense`
    // word op 118 reports as NONE_U32 and whose dec words
    // ops 115/116 report as nonzero; values probe-verified,
    // probe-batch174.c/.log): a fresh background record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // decoded dims), a failed background record still weighs
    // here in full while op 256 drops it (the failed
    // separation pinned below), and an adopted background
    // record at decoded dims still weighs here (the img_id
    // separation pinned below); a background record restamped
    // at nat_w 0 still weighs its decoded charge here in full
    // while op 295 falls to 0 (the nat separation, inverted,
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 296 in the stamped document only by the restamped
    // record's decoded charge when that record stands
    // ownerless at decoded dims — the ownerless gate reads
    // the parse-time `dom_dense` stamp only; `dom_reset`
    // clears `images` outright, so a closed document answers
    // gated 0 (with op 118 answering 0 at the at-length
    // index, never NONE_U32) and only an explicit reload
    // re-registers the background record in that document.
    // Ops 0-295 keep exact semantics (op 295 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 296 { return background_decoded_decoded_image_bytes(eng); }
// Owned-image decoded-gated COUNT (batch 175, #206):
    // the per-document owned record count at decoded dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 297 counts records with
    // `dom_dense != NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the `<img>`-owned records at decoded
    // dims — NO failed term, NO img_id term, NO nat terms:
    // the owned-gate complement of
    // `background_decoded_image_count` op 294 (batch 172) on
    // the owned gate. This count and op 294 partition op 251
    // on every stamp (pinned 1+0==1 on the adopted-owned
    // stamp, 2+1==3 with the background record itself
    // stamp-failed at img_id 0 dec 2x3, 1+1==2 in chrome with
    // the background record at dec 2x1).
    // Until op 297 a host auditing owned resources could
    // count the owned records (op 291 — the same stamps count
    // 2 there while counting 1 here at dec_w 0), count the
    // ownerless records at decoded dims (op 294 — the same
    // stamps count 1 there while counting 2 here), count
    // every record at decoded dims (op 251 — the same stamps
    // count 3 there while counting 2 here), weigh the owned
    // records by natural/decoded pixels (ops 292/293 — the
    // same stamps weigh 900/244 there while counting 2 here),
    // count the failed records (op 211 — a failed owned
    // record raises it while this count stands at 2 with no
    // failed term), and read one record's raw `dom_dense`
    // word (op 118 — the per-record parent) yet never how
    // many OWNED records stand AT DECODED DIMS in the
    // document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 297 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose dec words ops 115/116 report as nonzero; values
    // probe-verified, probe-batch175.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero decoded dims), a failed owned record still counts
    // here at decoded dims while op 256 drops it (the failed
    // separation pinned below), and a background record at
    // decoded dims never counts here (the owner separation
    // pinned below); an owned record restamped at nat_w 0
    // still counts here in full while op 292 falls to 100
    // (the nat separation, pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 297 in the stamped document only by the restamped
    // record's decoded dims when that record stands owned at
    // decoded dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-296 keep exact semantics (op 294 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 297 { return owned_decoded_image_count(eng); }
// Owned-image decoded-gated NATURAL BYTES (batch 176, #206):
    // the per-document owned natural-byte sum at decoded
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 298 sums nat_w*nat_h*4 over
    // records with `dom_dense != NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the `<img>`-owned records at decoded dims
    // — NO failed term, NO img_id term, NO nat-nonzero terms:
    // the natural-charge twin of `owned_decoded_image_count`
    // op 297 (batch 175) on the owned dec gate, exactly as
    // `background_decoded_natural_image_bytes` op 295
    // (batch 173) twins `background_decoded_image_count`
    // op 294 on the ownerless dec gate. This sum and op 295
    // partition op 280 on every stamp (pinned 800+0==800 on
    // the adopted-owned stamp, 900+36==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 64+72==136 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 298 a host auditing owned resources could count
    // the owned records at decoded dims (op 297 — the same
    // stamps count 2 there while weighing 900 here), weigh the
    // owned records without the dec gate (op 292 — the same
    // stamps weigh 900 there while weighing 100 here at
    // dec_w 0), weigh every record at decoded dims by natural
    // pixels (op 280 — the same stamps weigh 936 there while
    // weighing 900 here), weigh the ownerless records at
    // decoded dims by natural pixels (op 295 — the same stamps
    // weigh 36 there while weighing 900 here), count the
    // failed records (op 211 — a failed owned record raises
    // it while this sum stands at 900 with no failed term),
    // and read one record's raw `dom_dense` word (op 118 —
    // the per-record parent) yet never how many NATURAL bytes
    // the OWNED records hold AT DECODED DIMS in the document
    // without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 298 sums the records whose `dom_dense`
    // word op 118 reports as not NONE_U32 and whose dec words
    // ops 115/116 report as nonzero; values probe-verified,
    // probe-batch176.c/.log): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero decoded
    // dims), a failed owned record still weighs here in full
    // while op 257 drops it (the failed separation pinned
    // below), and a background record at decoded dims never
    // weighs here (the owner separation pinned below); an
    // owned record restamped at nat_w 0 charges a zero term
    // here at 100 while op 297 holds at 2 (the nat separation,
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 298 in the stamped document only by the restamped
    // record's natural charge when that record stands owned
    // at decoded dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-297 keep exact semantics (op 297 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 298 { return owned_decoded_natural_image_bytes(eng); }
// Owned-image decoded-gated DECODED BYTES (batch 177, #206):
    // the per-document owned decoded-byte sum at decoded
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 299 sums dec_w*dec_h*4 over
    // records with `dom_dense != NONE_U32` AND `dec_w != 0` AND
    // `dec_h != 0` — the `<img>`-owned records at decoded dims
    // — NO failed term, NO img_id term, NO nat-nonzero terms:
    // the decoded-charge twin of `owned_decoded_natural_image_bytes`
    // op 298 (batch 176) on the owned dec gate, exactly as
    // `background_decoded_decoded_image_bytes` op 296
    // (batch 174) twins `background_decoded_natural_image_bytes`
    // op 295 on the ownerless dec gate. This sum and op 296
    // partition op 281 on every stamp (pinned 160+0==160 on
    // the adopted-owned stamp, 244+24==268 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 48+8==56 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 299 a host auditing owned resources could count
    // the owned records at decoded dims (op 297 — the same
    // stamps count 2 there while weighing 244 here), weigh the
    // owned records by natural pixels at decoded dims (op 298
    // — the same stamps weigh 900 there while weighing 244
    // here), weigh the owned records without the dec gate
    // (op 293 — the same stamps weigh 244 there while weighing
    // 84 here at dec_w 0), weigh every record at decoded dims
    // by decoded pixels (op 281 — the same stamps weigh 268
    // there while weighing 244 here), weigh the ownerless
    // records at decoded dims by decoded pixels (op 296 — the
    // same stamps weigh 24 there while weighing 244 here),
    // count the failed records (op 211 — a failed owned record
    // raises it while this sum stands at 244 with no failed
    // term), and read one record's raw `dom_dense` word
    // (op 118 — the per-record parent) yet never how many
    // DECODED bytes the OWNED records hold AT DECODED DIMS in
    // the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 299 sums the records whose `dom_dense`
    // word op 118 reports as not NONE_U32 and whose dec words
    // ops 115/116 report as nonzero; values probe-verified,
    // probe-batch177.c/.log): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero decoded
    // dims), a failed owned record still weighs here in full
    // while op 256 drops it (the failed separation pinned
    // below), and a background record at decoded dims never
    // weighs here (the owner separation pinned below); an
    // owned record restamped at nat_w 0 still weighs here in
    // full at 244 while op 298 falls to 100 (the nat
    // separation, pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 299 in the stamped document only by the restamped
    // record's decoded charge when that record stands owned
    // at decoded dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-298 keep exact semantics (op 298 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 299 { return owned_decoded_decoded_image_bytes(eng); }
// Background-image natural-gated COUNT (batch 178, #206):
    // the per-document ownerless count at natural dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 300 counts records with
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, at natural dims — NO failed term,
    // NO img_id term, NO dec terms: the natural-gated count
    // twin of `background_image_count` op 288 (batch 166) on
    // the ownerless gate, exactly as
    // `background_decoded_image_count` op 294 (batch 172)
    // twins op 288 on the ownerless dec gate. This count and
    // the owned records' natural-gated count (op-113/114/118
    // scan) partition op 252 on every stamp (pinned 0+1==1
    // on the adopted-owned stamp, 1+2==3 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 1+1==2 in chrome with the background record at nat 6x3
    // dec 2x1).
    // Until op 300 a host auditing background resources could
    // count the ownerless records (op 288 — the same stamps
    // count 1 there while counting 0 here at nat_w 0), count
    // the ownerless records at decoded dims (op 294 — the
    // same stamps count 1 there while counting 0 here at
    // nat_w 0 beside dec 2x3), count every record at natural
    // dims (op 252 — the same stamps count 3 there while
    // counting 1 here), weigh the ownerless records by
    // natural/decoded pixels (ops 289/290 — the same stamps
    // weigh 36/24 there while counting 1 here), count the
    // failed records (op 211 — a failed background record
    // raises it while this count stands at 1 with no failed
    // term), and read one record's raw `dom_dense` word
    // (op 118 — the per-record parent) yet never how many
    // OWNERLESS records stand AT NATURAL DIMS in the
    // document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 300 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch178.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero natural dims), a failed background
    // record still counts here at natural dims while op 256
    // drops it (the failed separation pinned below), and an
    // adopted background record at natural dims still counts
    // here (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 300 in the stamped document only by the restamped
    // record's natural dims when that record stands
    // ownerless — the ownerless gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // background record in that document.
    // Ops 0-299 keep exact semantics (op 299 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 300 { return background_natural_image_count(eng); }
// Background-image natural-gated NATURAL BYTES (batch 179, #206):
    // the per-document ownerless natural bytes at natural dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 301 sums nat_w*nat_h*4 over
    // records with `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, at natural dims — NO failed term,
    // NO img_id term, NO dec-nonzero terms: the natural-gated
    // natural-byte twin of `background_image_count` op 288
    // (batch 166) on the ownerless gate and the byte twin of
    // `background_natural_image_count` op 300 (batch 178),
    // exactly as `background_natural_image_bytes` op 289
    // (batch 167) twins op 288 on the charge inside the
    // ownerless family. This sum and the owned records'
    // natural-gated natural bytes (op-113/114/118 scan)
    // partition op 282 on every stamp (pinned 0+800==800 on
    // the adopted-owned stamp, 36+900==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 72+64==136 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 301 a host auditing background resources could
    // count the ownerless records (op 288 — the same stamps
    // count 1 there while weighing 0 here at nat_w 0), weigh
    // the ownerless records by natural pixels ungated (op 289
    // — the same stamps weigh 36 there while weighing 0 here
    // at nat_w 0, and weigh its 36 here while its zero term
    // rides the product at nat_w 0 on the ungated twin),
    // count the ownerless records at natural dims (op 300 —
    // the same stamps count 1 there while weighing 36 here),
    // weigh every record at natural dims (op 282 — the same
    // stamps weigh 936 there while weighing 36 here), weigh
    // the ownerless records by decoded pixels (op 290 — the
    // same stamps weigh 24 there while weighing 36 here),
    // count the failed records (op 211 — a failed background
    // record raises it while this sum stands at 36 with no
    // failed term), and read one record's raw `dom_dense`
    // word (op 118 — the per-record parent) yet never how
    // many OWNERLESS natural bytes stand AT NATURAL DIMS in
    // the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 301 sums the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch179.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero natural dims), a failed background
    // record still weighs here at natural dims while op 256
    // drops it (the failed separation pinned below), and an
    // adopted background record at natural dims still weighs
    // here (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 301 in the stamped document only by the restamped
    // record's natural dims when that record stands
    // ownerless — the ownerless gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // background record in that document.
    // Ops 0-300 keep exact semantics (op 300 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 301 { return background_natural_natural_image_bytes(eng); }
// Background-image natural-gated DECODED BYTES (batch 180, #206):
    // the per-document ownerless decoded bytes at natural dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 302 sums dec_w*dec_h*4 over
    // records with `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` — the CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the natural gate — NO failed
    // term, NO img_id term, NO dec-nonzero terms: the
    // decoded-charge twin of `background_natural_natural_image_bytes`
    // op 301 (batch 179) on the ownerless nat gate, exactly as
    // `background_decoded_image_bytes` op 290 (batch 168) twins
    // `background_natural_image_bytes` op 289 on the charge
    // inside the ungated family. This sum and the owned records'
    // natural-gated decoded bytes (op-113/114/115/116/118 scan)
    // partition op 283 on every stamp (pinned 0+160==160 on the
    // adopted-owned stamp, 24+244==268 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 8+48==56 in chrome with the background record at nat 6x3
    // dec 2x1).
    // Until op 302 a host auditing background resources could
    // count the ownerless records (op 288 — the same stamps
    // count 1 there while weighing 0 here at nat_w 0), weigh
    // the ownerless records by natural pixels ungated (op 289
    // — the same stamps weigh 36 there while weighing 24 here),
    // weigh the ownerless records by decoded pixels ungated
    // (op 290 — the same stamps weigh 24 there while weighing
    // 0 here at nat_w 0, and weigh its 24 here while its zero
    // term rides the product at dec_w 0 on the ungated twin),
    // weigh the ownerless records at natural dims by natural
    // pixels (op 301 — the same stamps weigh 36 there while
    // weighing 24 here), weigh every record at natural dims by
    // decoded pixels (op 283 — the same stamps weigh 268 there
    // while weighing 24 here), count the failed records
    // (op 211 — a failed background record raises it while this
    // sum stands at 24 with no failed term), and read one
    // record's raw `dom_dense` word (op 118 — the per-record
    // parent) yet never how many OWNERLESS decoded bytes stand
    // AT NATURAL DIMS in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 302 sums the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch180.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero natural dims), a failed background
    // record still weighs here at natural dims while op 256
    // drops it (the failed separation pinned below), and an
    // adopted background record at natural dims still weighs
    // here (the img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 302 in the stamped document only by the restamped
    // record's decoded dims when that record stands
    // ownerless at natural dims — the ownerless gate reads the
    // parse-time `dom_dense` stamp only; `dom_reset` clears
    // `images` outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // background record in that document.
    // Ops 0-301 keep exact semantics (op 301 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 302 { return background_natural_decoded_image_bytes(eng); }
// Owned image-record NATURAL-GATED COUNT (batch 181, #206):
    // the per-document owned count at natural dims, keyed by
    // nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 303 counts records with
    // `dom_dense != NONE_U32` AND `nat_w != 0` AND `nat_h != 0`
    // — the `<img>`-owned records, behind the natural gate —
    // NO failed term, NO img_id term, NO dec terms: the
    // owned-gate complement of `background_natural_image_count`
    // op 300 (batch 178) inside the natural-gated family,
    // exactly as `owned_decoded_image_count` op 297 (batch 175)
    // complements `background_decoded_image_count` op 294
    // inside the decoded-gated family. This count and op 300
    // partition op 252 on every stamp (pinned 1+0==1 on the
    // adopted-owned stamp, 2+1==3 with the background record
    // itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 1+1==2 in chrome with the background record at nat 6x3
    // dec 2x1).
    // Until op 303 a host auditing owned resources could count
    // the owned records ungated (op 291 — the same stamps
    // count 2 there while counting 1 here at nat_w 0), count
    // the ownerless records at natural dims (op 300 — the
    // background record counts 1 there while never counting
    // here), count every record at natural dims (op 252 — the
    // same stamps count 3 there while counting 2 here), count
    // the owned records at decoded dims (op 297 — the same
    // stamps count 2 there while counting 1 here at nat_w 0
    // and counting 2 here while counting 1 there at dec_w 0),
    // weigh the owned records by natural pixels ungated
    // (op 292 — an owned record at nat_w 0 charges a zero term
    // there at 100 while dropping from this count), count the
    // failed records (op 211 — a failed owned record raises
    // it while this count stands at 2 with no failed term),
    // and read one record's raw `dom_dense` word (op 118 —
    // the per-record parent) yet never how many OWNED records
    // stand AT NATURAL DIMS in the document without an
    // op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 303 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch181.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero natural dims), a failed owned record still counts
    // here at natural dims while op 256 drops it (the failed
    // separation pinned below), and an adopted owned record
    // at natural dims still counts here (the img_id
    // separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 303 in the stamped document only by the restamped
    // record's natural dims when that record stands owned at
    // natural dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-302 keep exact semantics (op 302 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 303 { return owned_natural_image_count(eng); }
// Owned image-record NATURAL-GATED NATURAL BYTES (batch 182, #206):
    // the per-document owned natural bytes at natural dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 304 sums nat_w*nat_h*4 over
    // records with `dom_dense != NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` — the `<img>`-owned records, behind the
    // natural gate — NO failed term, NO img_id term, NO dec
    // terms: the natural-charge twin of
    // `owned_natural_image_count` op 303 (batch 181) on the
    // owned nat gate, exactly as
    // `background_natural_natural_image_bytes` op 301 (batch
    // 179) twins `background_natural_image_count` op 300 on
    // the ownerless nat gate. This sum and op 301 partition
    // op 282 on every stamp (pinned 800+0==800 on the
    // adopted-owned stamp, 900+36==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 64+72==136 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 304 a host auditing owned resources could weigh
    // the owned records by natural pixels ungated (op 292 —
    // the same stamps weigh 100 there while weighing 100 here
    // at nat_w 0 riding the product, and weigh 900 there
    // while weighing 100 here at nat_w 0 on the gated twin),
    // weigh the ownerless records at natural dims by natural
    // pixels (op 301 — the background record weighs 36 there
    // while never weighing here), weigh every record at
    // natural dims by natural pixels (op 282 — the same
    // stamps weigh 936 there while weighing 900 here), count
    // the owned records at natural dims (op 303 — the same
    // stamps count 2 there while weighing 900 here), weigh
    // the owned records by decoded pixels ungated (op 293 —
    // the same stamps weigh 244 there while weighing 900
    // here), count the failed records (op 211 — a failed
    // owned record raises it while this sum stands at 900
    // with no failed term), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many OWNED natural bytes stand AT NATURAL
    // DIMS in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 304 sums the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch182.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero natural dims), a failed owned record still weighs
    // here at natural dims while op 256 drops it (the failed
    // separation pinned below), and an adopted owned record
    // at natural dims still weighs here (the img_id
    // separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 304 in the stamped document only by the restamped
    // record's natural dims when that record stands owned at
    // natural dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-303 keep exact semantics (op 303 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 304 { return owned_natural_natural_image_bytes(eng); }
// Owned image-record NATURAL-GATED DECODED BYTES (batch 183, #206):
    // the per-document owned decoded bytes at natural dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 305 sums dec_w*dec_h*4 over
    // records with `dom_dense != NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` — the `<img>`-owned records, behind the
    // natural gate — NO failed term, NO img_id term, NO
    // dec-nonzero terms: the decoded-charge twin of
    // `owned_natural_natural_image_bytes` op 304 (batch 182) on
    // the owned nat gate, exactly as
    // `background_natural_decoded_image_bytes` op 302 (batch
    // 180) twins `background_natural_natural_image_bytes`
    // op 301 on the ownerless nat gate. This sum and op 302
    // partition op 283 on every stamp (pinned 160+0==160 on the
    // adopted-owned stamp, 244+24==268 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 48+8==56 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 305 a host auditing owned resources could weigh
    // the owned records by decoded pixels ungated (op 293 —
    // the same stamps weigh 244 there while weighing 84 here
    // at nat_w 0, and weigh 244 there while weighing 244 here
    // at dec_w 0 riding the product), weigh the ownerless
    // records at natural dims by decoded pixels (op 302 — the
    // background record weighs 24 there while never weighing
    // here), weigh every record at natural dims by decoded
    // pixels (op 283 — the same stamps weigh 268 there while
    // weighing 244 here), weigh the owned records by natural
    // pixels at natural dims (op 304 — the same stamps weigh
    // 900 there while weighing 244 here), count the failed
    // records (op 211 — a failed owned record raises it while
    // this sum stands at 244 with no failed term), and read
    // one record's raw `dom_dense` word (op 118 — the
    // per-record parent) yet never how many OWNED decoded
    // bytes stand AT NATURAL DIMS in the document without an
    // op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 305 sums the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat words ops 113/114 report as nonzero; values
    // probe-verified, probe-batch183.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero natural dims), a failed owned record still weighs
    // here at natural dims while op 256 drops it (the failed
    // separation pinned below), and an adopted owned record
    // at natural dims still weighs here (the img_id
    // separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 305 in the stamped document only by the restamped
    // record's decoded charge when that record stands owned at
    // natural dims — the owned gate reads the parse-time
    // `dom_dense` stamp only; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0 (with
    // op 118 answering 0 at the at-length index, never
    // NONE_U32) and only an explicit reload re-registers the
    // owned records in that document.
    // Ops 0-304 keep exact semantics (op 304 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 305 { return owned_natural_decoded_image_bytes(eng); }
// Background-image BOTH-GATED COUNT (batch 184, #206):
    // the per-document ownerless count at both dims, keyed by
    // nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 306 counts records with
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND `nat_h != 0`
    // AND `dec_w != 0` AND `dec_h != 0` — the CSS
    // background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node,
    // behind the both gate — NO failed term, NO img_id term:
    // the both-gated count twin of `background_image_count`
    // op 288 (batch 166) on the ownerless gate, exactly as
    // `background_natural_image_count` op 300 (batch 178)
    // twins op 288 on the nat gate and
    // `background_decoded_image_count` op 294 (batch 172)
    // twins op 288 on the dec gate, and this count twins
    // op 300 on the dec gate. This count and the owned
    // records at both dims (op-113/114/115/116/118 scan)
    // partition op 253 on every stamp (pinned 0+1==1 on the
    // adopted-owned stamp, 1+2==3 with the background record
    // itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 1+1==2 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 306 a host auditing background resources could
    // count the ownerless records ungated (op 288 — the same
    // stamps count 1 there while counting 0 here at dec_w 0),
    // count the ownerless records at natural dims (op 300 —
    // the same stamps count 1 there while counting 0 here at
    // dec_w 0, and count 0 there while counting 0 here at
    // nat_w 0), count the ownerless records at decoded dims
    // (op 294 — the same stamps count 0 there while counting
    // 0 here at dec_w 0, and count 1 there while counting 0
    // here at nat_w 0), count every record at both dims
    // (op 253 — the same stamps count 3 there while counting
    // 1 here), weigh every record at both dims by natural
    // pixels (op 254 — the same stamps weigh 936 there while
    // counting 1 here), count the failed records (op 211 — a
    // failed background record raises it while this count
    // stands at 1 with no failed term), and read one record's
    // raw `dom_dense` word (op 118 — the per-record parent)
    // yet never how many OWNERLESS records stand AT BOTH DIMS
    // in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 306 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch184.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // still counts here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // background record at both dims still counts here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 306 in the stamped document only when the restamped
    // record stands ownerless at both dims — the ownerless
    // gate reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background record in
    // that document.
    // Ops 0-305 keep exact semantics (op 305 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 306 { return background_both_image_count(eng); }
// Background-image BOTH-GATED NATURAL BYTES (batch 185, #206):
    // the per-document ownerless natural bytes at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 307 sums nat_w*nat_h*4 over
    // records with `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the CSS
    // background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node,
    // behind the both gate — NO failed term, NO img_id term:
    // the both-gated natural-bytes twin of
    // `total_both_natural_image_bytes` op 254 on the ownerless
    // gate, exactly as `background_both_image_count` op 306
    // (batch 184) twins `total_both_image_count` op 253 on the
    // ownerless gate and this sum twins op 306 on the charge —
    // the ownerless twin of op 254. This sum and the owned
    // records at both dims (op-113/114/115/116/118 scan)
    // partition op 254 on every stamp (pinned 0+800==800 on the
    // adopted-owned stamp, 36+900==936 with the background
    // record itself stamp-failed at img_id 0 nat 9x1 dec 2x3,
    // 72+64==136 in chrome with the background record at nat
    // 6x3 dec 2x1).
    // Until op 307 a host auditing background resources could
    // count the ownerless records at both dims (op 306 — the
    // same stamps count 1 there while weighing 36 here),
    // weigh the ownerless records ungated by natural pixels
    // (op 289 — the same stamps weigh 36 there while weighing
    // 0 here at dec_w 0), weigh the ownerless records at
    // natural dims by natural pixels (op 301 — the same stamps
    // weigh 36 there while weighing 0 here at dec_w 0, and
    // weigh 36 there while weighing 36 here at both dims),
    // weigh the ownerless records at decoded dims by natural
    // pixels (op 295 — the same stamps weigh 36 there while
    // weighing 0 here at nat_w 0), weigh every record at both
    // dims by natural pixels (op 254 — the same stamps weigh
    // 936 there while weighing 36 here), count the failed
    // records (op 211 — a failed background record raises it
    // while this sum stands at 36 with no failed term), and
    // read one record's raw `dom_dense` word (op 118 — the
    // per-record parent) yet never how many OWNERLESS natural
    // bytes stand AT BOTH DIMS in the document without an
    // op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 307 sums the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch185.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // still weighs here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // background record at both dims still weighs here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 307 in the stamped document only when the restamped
    // record stands ownerless at both dims — the ownerless
    // gate reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background record in
    // that document.
    // Ops 0-306 keep exact semantics (op 306 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 307 { return background_both_natural_image_bytes(eng); }
// Background-image BOTH-GATED DECODED BYTES (batch 186, #206):
    // the per-document ownerless decoded bytes at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 308 sums dec_w*dec_h*4 over
    // records with `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the CSS
    // background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node,
    // behind the both gate — NO failed term, NO img_id term:
    // the both-gated decoded-bytes twin of
    // `total_both_decoded_image_bytes` op 255 on the ownerless
    // gate, exactly as `background_both_natural_image_bytes`
    // op 307 (batch 185) twins `total_both_natural_image_bytes`
    // op 254 on the ownerless gate and this sum twins op 307
    // on the charge — the ownerless twin of op 255. This sum
    // and the owned records at both dims
    // (op-113/114/115/116/118 scan) partition op 255 on every
    // stamp (pinned 0+160==160 on the adopted-owned stamp,
    // 24+244==268 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 8+48==56 in
    // chrome with the background record at nat 6x3 dec 2x1).
    // Until op 308 a host auditing background resources could
    // count the ownerless records at both dims (op 306 — the
    // same stamps count 1 there while weighing 24 here),
    // weigh the ownerless records at both dims by natural
    // pixels (op 307 — the same stamps weigh 36 there while
    // weighing 24 here), weigh the ownerless records ungated
    // at decoded dims (op 290 — the same stamps weigh 24
    // there while weighing 0 here at nat_w 0), weigh the
    // ownerless records at natural dims by decoded pixels
    // (op 302 — the same stamps weigh 24 there while weighing
    // 0 here at nat_w 0, and weigh 24 there while weighing
    // 24 here at both dims), weigh the ownerless records at
    // decoded dims by decoded pixels (op 296 — the same
    // stamps weigh 24 there while weighing 0 here at nat_w 0),
    // weigh every record at both dims at decoded dims
    // (op 255 — the same stamps weigh 268 there while
    // weighing 24 here), count the failed records (op 211 —
    // a failed background record raises it while this sum
    // stands at 24 with no failed term), and read one
    // record's raw `dom_dense` word (op 118 — the per-record
    // parent) yet never how many OWNERLESS decoded bytes
    // stand AT BOTH DIMS in the document without an op-118
    // scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 308 sums the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch186.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // still weighs here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // background record at both dims still weighs here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 308 in the stamped document only when the restamped
    // record stands ownerless at both dims — the ownerless
    // gate reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background record in
    // that document.
    // Ops 0-307 keep exact semantics (op 307 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 308 { return background_both_decoded_image_bytes(eng); }
// Owned-image BOTH-GATED COUNT (batch 187, #206):
    // the per-document owned count at both dims, keyed by
    // nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 309 counts records with
    // `dom_dense != NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned records behind the both gate — NO failed
    // term, NO img_id term: the both-gated count twin of
    // `total_both_image_count` op 253 on the owned gate,
    // exactly as `background_both_image_count` op 306
    // (batch 184) twins op 253 on the ownerless gate and
    // this count twins op 306 on the owned gate — the owned
    // twin of op 253. This count and op 306 (ownerless count
    // at both dims) partition op 253 on every stamp (pinned
    // 1+0==1 on the adopted-owned stamp, 2+1==3 with the
    // background record itself stamp-failed at img_id 0
    // nat 9x1 dec 2x3, 1+1==2 in chrome with the background
    // record at nat 6x3 dec 2x1).
    // Until op 309 a host auditing owned resources could
    // count the owned records ungated (op 291 — the same
    // stamps count 2 there while counting 1 here at dec_w 0
    // on an owned record), count the owned records at
    // decoded dims (op 297 — the same stamps count 2 there
    // while counting 1 here at nat_w 0), count the owned
    // records at natural dims (op 303 — the same stamps
    // count 2 there while counting 1 here at dec_w 0),
    // count the ownerless records at both dims (op 306 —
    // the same stamps count 1 there while counting 2 here),
    // count every record at both dims (op 253 — the same
    // stamps count 3 there while counting 2 here), weigh
    // every record at both dims by natural pixels (op 254 —
    // the same stamps weigh 936 there while counting 2
    // here), count the failed records (op 211 — a failed
    // owned record raises it while this count stands at 2
    // with no failed term), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many OWNED records stand AT BOTH DIMS in the
    // document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 309 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat/dec words ops 113/114/115/116 report as
    // nonzero; values probe-verified, probe-batch187.c/.log):
    // a fresh owned record counts 0 here (page 0 / chrome 0
    // at load, behind zero dims), a failed owned record
    // still counts here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // owned record at both dims still counts here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 309 in the stamped document only when the restamped
    // record stands owned at both dims — the owned gate
    // reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-308 keep exact semantics (op 308 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 309 { return owned_both_image_count(eng); }
// Owned-image BOTH-GATED NATURAL BYTES (batch 188, #206):
    // the per-document owned natural bytes at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 310 sums nat_w*nat_h*4 over
    // records with `dom_dense != NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned records behind the both gate — NO failed
    // term, NO img_id term: the both-gated natural-bytes twin
    // of `total_both_natural_image_bytes` op 254 on the owned
    // gate, exactly as `background_both_natural_image_bytes`
    // op 307 (batch 185) twins op 254 on the ownerless gate
    // and this sum twins op 309 on the charge — the owned
    // twin of op 254. This sum and op 307 (ownerless natural
    // bytes at both dims) partition op 254 on every stamp
    // (pinned 800+0==800 on the adopted-owned stamp,
    // 900+36==936 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 64+72==136 in
    // chrome with the background record at nat 6x3 dec 2x1).
    // Until op 310 a host auditing owned resources could
    // count the owned records at both dims (op 309 — the same
    // stamps count 2 there while weighing 900 here), weigh
    // the owned records at natural dims by natural pixels
    // (op 304 — the same stamps weigh 900 there while weighing
    // 100 here at dec_w 0), weigh the owned records at
    // decoded dims by natural pixels (op 298 — the same
    // stamps weigh 100 there while weighing 900 here at both
    // dims), weigh the owned records ungated by natural
    // pixels (op 292 — the same stamps weigh 900 there while
    // weighing 100 here at dec_w 0), weigh the ownerless
    // records at both dims by natural pixels (op 307 — the
    // same stamps weigh 36 there while weighing 900 here),
    // weigh every record at both dims by natural pixels
    // (op 254 — the same stamps weigh 936 there while weighing
    // 900 here), count the failed records (op 211 — a failed
    // owned record raises it while this sum stands at 900
    // with no failed term), and read one record's raw
    // `dom_dense` word (op 118 — the per-record parent) yet
    // never how many OWNED natural bytes stand AT BOTH DIMS
    // in the document without an op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 310 sums the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat/dec words ops 113/114/115/116 report as
    // nonzero; values probe-verified, probe-batch188.c/.log):
    // a fresh owned record weighs 0 here (page 0 / chrome 0
    // at load, behind zero dims), a failed owned record
    // still weighs here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // owned record at both dims still weighs here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 310 in the stamped document only when the restamped
    // record stands owned at both dims — the owned gate
    // reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-309 keep exact semantics (op 309 keeps its gate —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 310 { return owned_both_natural_image_bytes(eng); }
// Owned-image BOTH-GATED DECODED BYTES (batch 189, #206):
    // the per-document owned decoded bytes at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 311 sums dec_w*dec_h*4 over
    // records with `dom_dense != NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned records behind the both gate — NO failed
    // term, NO img_id term: the both-gated decoded-bytes twin
    // of `total_both_decoded_image_bytes` op 255 on the owned
    // gate, exactly as `background_both_decoded_image_bytes`
    // op 308 (batch 186) twins op 255 on the ownerless gate
    // and this sum twins op 310 on the charge — the owned
    // twin of op 255. This sum and op 308 (ownerless decoded
    // bytes at both dims) partition op 255 on every stamp
    // (pinned 160+0==160 on the adopted-owned stamp,
    // 244+24==268 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 48+8==56 in
    // chrome with the background record at nat 6x3 dec 2x1).
    // Until op 311 a host auditing owned resources could
    // count the owned records at both dims (op 309 — the same
    // stamps count 2 there while weighing 244 here), weigh
    // the owned records at both dims by natural pixels
    // (op 310 — the same stamps weigh 900 there while weighing
    // 244 here), weigh the owned records at natural dims by
    // decoded pixels (op 305 — the same stamps weigh 244 there
    // while weighing 84 here at dec_w 0), weigh the owned
    // records at decoded dims by decoded pixels (op 299 — the
    // same stamps weigh 244 there while weighing 84 here at
    // nat_w 0), weigh the ownerless records at both dims by
    // decoded pixels (op 308 — the same stamps weigh 24 there
    // while weighing 244 here), weigh every record at both
    // dims by decoded pixels (op 255 — the same stamps weigh
    // 268 there while weighing 244 here), count the failed
    // records (op 211 — a failed owned record raises it while
    // this sum stands at 244 with no failed term), and read
    // one record's raw `dom_dense` word (op 118 — the
    // per-record parent) yet never how many OWNED decoded
    // bytes stand AT BOTH DIMS in the document without an
    // op-118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 311 sums the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose nat/dec words ops 113/114/115/116 report as
    // nonzero; values probe-verified, probe-batch189.c/.log):
    // a fresh owned record weighs 0 here (page 0 / chrome 0
    // at load, behind zero dims), a failed owned record
    // still weighs here at both dims while op 256 drops it
    // (the failed separation pinned below), and an adopted
    // owned record at both dims still weighs here (the
    // img_id separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 311 in the stamped document only when the restamped
    // record stands owned at both dims — the owned gate
    // reads the parse-time `dom_dense` stamp only;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-310 keep exact semantics (op 310 keeps its charge —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 311 { return owned_both_decoded_image_bytes(eng); }
// Failed background-image BOTH-GATED COUNT (batch 190, #206):
    // the per-document failed ownerless count at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 312 counts records with
    // `failed != 0` AND `dom_dense == NONE_U32` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed ownerless records behind the
    // both gate — NO img_id term: the failed twin of
    // `background_both_image_count` op 306 on the failed word,
    // exactly as `unfailed_both_image_count` op 261 twins
    // `total_both_image_count` op 253 on the failed word and
    // this count twins `failed_nat_dec_image_count` op 232 on
    // the ownerless gate — the failed-ownerless twin of op 306.
    // This count and the unfailed ownerless records at both
    // dims (counted by op-113/114/115/116/117/118 scan in the
    // judge) partition op 306 on every stamp (pinned 1+0==1
    // with the background record itself stamp-failed at
    // img_id 0 nat 9x1 dec 2x3, 0+1==1 with the background
    // record adopted not-failed at img 77, 0+1==1 in chrome
    // with the background record at nat 6x3 dec 2x1 not
    // failed), and this count and the failed owned records at
    // both dims partition op 232 on every stamp (pinned
    // 1+1==2 at the background stamp, 0+1==1 at the adopted
    // stamp, 0+1==1 in chrome).
    // Until op 312 a host auditing failed background resources
    // could count the ownerless records at both dims (op 306 —
    // the same stamps count 1 there while counting 0 here at
    // the adopted-not-failed stamp), count the failed records
    // at both dims (op 232 — the same stamps count 2 there
    // while counting 1 here), count the failed records
    // (op 211), count every record at both dims (op 253), and
    // read one record's raw `failed`/`dom_dense` words
    // (ops 117/118 — the per-record parents) yet never how
    // many FAILED ownerless records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 312 counts the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch190.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero dims and the unfailed word), a failed
    // owned record never counts here (the ownerless gate —
    // pinned at the owned-failed stamp below), and an adopted
    // background record counts here only while its failed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 312 in the stamped document only when the restamped
    // record stands failed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-311 keep exact semantics (op 311 keeps its charge —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 312 { return failed_background_both_image_count(eng); }
// Failed background-image BOTH-GATED NATURAL BYTES (batch 191, #206):
    // the per-document failed ownerless natural bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 313 sums nat_w*nat_h*4 over
    // records with `failed != 0` AND `dom_dense == NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed ownerless records behind the
    // both gate weighed by natural pixels — NO img_id term:
    // the natural-bytes twin of
    // `failed_background_both_image_count` op 312 on the
    // charge, exactly as `background_both_natural_image_bytes`
    // op 307 twins `background_both_image_count` op 306 on
    // the charge and this sum twins
    // `failed_nat_dec_natural_image_bytes` op 233 on the
    // ownerless gate — the failed-ownerless twin of op 307.
    // This sum and the unfailed ownerless records at both
    // dims (summed by op-113/114/115/116/117/118 scan in the
    // judge) partition op 307 on every stamp (pinned 36+0==36
    // with the background record itself stamp-failed at
    // img_id 0 nat 9x1 dec 2x3, 0+36==36 with the background
    // record adopted not-failed at img 77, 0+72==72 in chrome
    // with the background record at nat 6x3 dec 2x1 not
    // failed), and this sum and the failed owned records at
    // both dims partition op 233 on every stamp (pinned
    // 36+100==136 at the background stamp, 0+100==100 at the
    // adopted stamp, 0+64==64 in chrome).
    // Until op 313 a host auditing failed background resources
    // could weigh the ownerless records at both dims by
    // natural bytes (op 307 — the same stamps weigh 36 there
    // while weighing 0 here at the adopted-not-failed stamp),
    // weigh the failed records at both dims by natural bytes
    // (op 233 — the same stamps weigh 136 there while weighing
    // 36 here), weigh the failed records (op 211), weigh every
    // record at both dims (op 254), count the failed ownerless
    // records at both dims (op 312), and read one record's raw
    // `failed`/`dom_dense` words (ops 117/118 — the per-record
    // parents) yet never how many NATURAL BYTES the FAILED
    // ownerless records stand at BOTH DIMS in the document
    // without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 313 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch191.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims and the unfailed word), a failed
    // owned record never weighs here (the ownerless gate —
    // pinned at the owned-failed stamp below), and an adopted
    // background record weighs here only while its failed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 313 in the stamped document only when the restamped
    // record stands failed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-312 keep exact semantics (op 312 keeps its count —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 313 { return failed_background_both_natural_image_bytes(eng); }
// Failed background-image BOTH-GATED DECODED BYTES (batch 192, #206):
    // the per-document failed ownerless decoded bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 314 sums dec_w*dec_h*4 over
    // records with `failed != 0` AND `dom_dense == NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed ownerless records behind the
    // both gate weighed by decoded pixels — NO img_id term:
    // the decoded-bytes twin of
    // `failed_background_both_natural_image_bytes` op 313 on
    // the charge, exactly as
    // `background_both_decoded_image_bytes` op 308 twins
    // `background_both_image_count` op 306 on the charge and
    // this sum twins `failed_nat_dec_decoded_image_bytes`
    // op 234 on the ownerless gate — the failed-ownerless
    // twin of op 308. This sum and the unfailed ownerless
    // records at both dims (summed by
    // op-113/114/115/116/117/118 scan in the judge) partition
    // op 308 on every stamp (pinned 24+0==24 with the
    // background record itself stamp-failed at img_id 0 nat
    // 9x1 dec 2x3, 0+24==24 with the background record
    // adopted not-failed at img 77, 0+8==8 in chrome with
    // the background record at nat 6x3 dec 2x1 not failed),
    // and this sum and the failed owned records at both dims
    // partition op 234 on every stamp (pinned 24+84==108 at
    // the background stamp, 0+84==84 at the adopted stamp,
    // 0+48==48 in chrome).
    // Until op 314 a host auditing failed background resources
    // could weigh the ownerless records at both dims by
    // decoded bytes (op 308 — the same stamps weigh 24 there
    // while weighing 0 here at the adopted-not-failed stamp),
    // weigh the failed records at both dims by decoded bytes
    // (op 234 — the same stamps weigh 108 there while
    // weighing 24 here), weigh the failed records (op 211),
    // weigh every record at both dims (op 255), weigh the
    // failed ownerless records at both dims by natural bytes
    // (op 313), and read one record's raw `failed`/`dom_dense`
    // words (ops 117/118 — the per-record parents) yet never
    // how many DECODED BYTES the FAILED ownerless records
    // stand at BOTH DIMS in the document without an
    // op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 314 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch192.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims and the unfailed word), a failed
    // owned record never weighs here (the ownerless gate —
    // pinned at the owned-failed stamp below), and an adopted
    // background record weighs here only while its failed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 314 in the stamped document only when the restamped
    // record stands failed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-313 keep exact semantics (op 313 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 314 { return failed_background_both_decoded_image_bytes(eng); }
// Failed owned-image BOTH-GATED COUNT (batch 193, #206):
    // the per-document failed owned count at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 315 counts records with
    // `failed != 0` AND `dom_dense != NONE_U32` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed owned records behind the both
    // gate — NO img_id term: the failed twin of
    // `owned_both_image_count` op 309 on the failed word,
    // exactly as `failed_background_both_image_count` op 312
    // twins `background_both_image_count` op 306 on the failed
    // word and this count twins
    // `failed_background_both_image_count` op 312 on the owned
    // gate — the failed-owned twin of op 309. This count and
    // the unfailed owned records at both dims (counted by
    // op-113/114/115/116/117/118 scan in the judge) partition
    // op 309 on every stamp (pinned 1+1==2 with the owned
    // record itself stamp-failed at img_id 9 nat 5x5 dec 3x7,
    // 2+0==2 with the second owned record re-stamped failed at
    // dec_w 0 — the dec gate drops it there — 1+0==1 in chrome
    // with the owned record stamp-failed), and this count and
    // op 312 partition op 232 on every stamp (pinned 1+0==1
    // at the owned-failed stamp, 1+1==2 at the background
    // stamp, 1+0==1 in chrome).
    // Until op 315 a host auditing failed element resources
    // could count the owned records at both dims (op 309 — the
    // same stamps count 2 there while counting 1 here at the
    // owned-failed stamp), count the failed ownerless records
    // at both dims (op 312 — the same stamps count 0 there
    // while counting 1 here at the owned-failed stamp), count
    // the failed records at both dims (op 232 — the same
    // stamps count 2 there while counting 1 here), count the
    // failed records (op 211), count every record at both dims
    // (op 253), and read one record's raw `failed`/`dom_dense`
    // words (ops 117/118 — the per-record parents) yet never
    // how many FAILED owned records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 315 counts the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch193.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero dims and the unfailed word), a failed ownerless
    // record never counts here (the owned gate — pinned at the
    // background stamp below), and an adopted owned record
    // counts here only while its failed stamp stands (the
    // failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 315 in the stamped document only when the restamped
    // record stands failed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-314 keep exact semantics (op 314 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 315 { return failed_owned_both_image_count(eng); }
// Failed owned-image BOTH-GATED NATURAL BYTES (batch 194, #206):
    // the per-document failed owned natural bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 316 sums nat_w*nat_h*4 over
    // records with `failed != 0` AND `dom_dense != NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed owned records behind the both
    // gate weighed by natural pixels — NO img_id term: the
    // natural-bytes twin of `failed_owned_both_image_count`
    // op 315 on the charge, exactly as
    // `failed_background_both_natural_image_bytes` op 313
    // twins `failed_background_both_image_count` op 312 on
    // the charge and this sum twins
    // `failed_nat_dec_natural_image_bytes` op 233 on the
    // owned gate — the failed-owned twin of op 310. This sum
    // and the unfailed owned records at both dims (summed by
    // op-113/114/115/116/117/118 scan in the judge) partition
    // op 310 on every stamp (pinned 100+800==900 with the
    // owned record itself stamp-failed at img_id 9 nat 5x5
    // dec 3x7, 0+800==800 with the failed owned record
    // re-stamped at dec_w 0 — the dec gate drops it there —
    // 64+0==64 in chrome with the owned record stamp-failed),
    // and this sum and op 313 partition op 233 on every stamp
    // (pinned 100+0==100 at the owned-failed stamp, 100+36==136
    // at the background stamp, 64+0==64 in chrome).
    // Until op 316 a host auditing failed element resources
    // could weigh the owned records at both dims by natural
    // bytes (op 310 — the same stamps weigh 900 there while
    // weighing 100 here at the owned-failed stamp), count the
    // failed owned records at both dims (op 315 — the same
    // stamps count 1 there), weigh the failed ownerless
    // records at both dims by natural bytes (op 313 — the
    // same stamps weigh 0 there while weighing 100 here),
    // weigh the failed records at both dims by natural bytes
    // (op 233 — the same stamps weigh 136 there while weighing
    // 100 here), weigh the failed records (op 211), weigh
    // every record at both dims by natural bytes (op 254),
    // and read one record's raw `failed`/`dom_dense` words
    // (ops 117/118 — the per-record parents) yet never how
    // many NATURAL BYTES the FAILED owned records stand AT
    // BOTH DIMS in the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 316 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch194.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims and the unfailed word), a failed ownerless
    // record never weighs here (the owned gate — pinned at
    // the background stamp below), and an adopted owned
    // record weighs here only while its failed stamp stands
    // (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 316 in the stamped document only when the restamped
    // record stands failed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-315 keep exact semantics (op 315 keeps its record
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 316 { return failed_owned_both_natural_image_bytes(eng); }
// Failed owned-image BOTH-GATED DECODED BYTES (batch 195, #206):
    // the per-document failed owned decoded bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 317 sums dec_w*dec_h*4 over
    // records with `failed != 0` AND `dom_dense != NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed owned records behind the both
    // gate weighed by decoded pixels — NO img_id term: the
    // decoded-bytes twin of
    // `failed_owned_both_natural_image_bytes` op 316 on the
    // charge, exactly as
    // `failed_background_both_decoded_image_bytes` op 314
    // twins `failed_background_both_natural_image_bytes`
    // op 313 on the charge and this sum twins
    // `failed_nat_dec_decoded_image_bytes` op 234 on the
    // owned gate — the failed-owned twin of op 311. This sum
    // and the unfailed owned records at both dims (summed by
    // op-113/114/115/116/117/118 scan in the judge) partition
    // op 311 on every stamp (pinned 84+160==244 with the
    // owned record itself stamp-failed at img_id 9 nat 5x5
    // dec 3x7, 0+160==160 with the failed owned record
    // re-stamped at dec_w 0 — the dec gate drops it there —
    // 48+0==48 in chrome with the owned record stamp-failed),
    // and this sum and op 314 partition op 234 on every stamp
    // (pinned 84+0==84 at the owned-failed stamp, 84+24==108
    // at the background stamp, 48+0==48 in chrome).
    // Until op 317 a host auditing failed element resources
    // could weigh the owned records at both dims by decoded
    // bytes (op 311 — the same stamps weigh 244 there while
    // weighing 84 here at the owned-failed stamp), weigh the
    // failed owned records at both dims by natural bytes
    // (op 316 — the same stamps weigh 100 there), weigh the
    // failed ownerless records at both dims by decoded bytes
    // (op 314 — the same stamps weigh 0 there while weighing
    // 84 here), weigh the failed records at both dims by
    // decoded bytes (op 234 — the same stamps weigh 108 there
    // while weighing 84 here), weigh the failed records
    // (op 211), weigh every record at both dims by decoded
    // bytes (op 255), and read one record's raw
    // `failed`/`dom_dense` words (ops 117/118 — the
    // per-record parents) yet never how many DECODED BYTES
    // the FAILED owned records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 317 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch195.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims and the unfailed word), a failed ownerless
    // record never weighs here (the owned gate — pinned at
    // the background stamp below), and an adopted owned
    // record weighs here only while its failed stamp stands
    // (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 317 in the stamped document only when the restamped
    // record stands failed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-316 keep exact semantics (op 316 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 317 { return failed_owned_both_decoded_image_bytes(eng); }
// Unfailed owned-image BOTH-GATED COUNT (batch 196, #206):
    // the per-document unfailed owned count at both dims,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 318 counts records with
    // `failed == 0` AND `dom_dense != NONE_U32` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed owned records behind the
    // both gate — NO img_id term: the unfailed-owned count
    // twin of `owned_both_image_count` op 309 on the failed
    // word, exactly as `failed_owned_both_image_count`
    // op 315 twins op 309 on the failed word and this count
    // twins op 315 on the failed word — the unfailed-owned
    // twin of op 309. This count and op 315 partition
    // op 309 on every stamp (pinned 1+1==2 with the owned
    // record itself stamp-failed at img_id 9 nat 5x5
    // dec 3x7, 0+1==1 with the unfailed owned record
    // re-stamped failed at dec_w 0 — the dec gate drops it
    // there — 0+1==1 in chrome with the owned record
    // stamp-failed), and this count and the unfailed
    // ownerless records at both dims partition op 261 on
    // every stamp (pinned 1+0==1 at the owned-failed stamp,
    // 1+1==2 at the background-adopted stamp, 0+1==1 in
    // chrome).
    // Until op 318 a host auditing live element resources
    // could count the owned records at both dims (op 309 —
    // the same stamps count 2 there while counting 1 here
    // at the owned-failed stamp), count the failed owned
    // records at both dims (op 315 — the same stamps count
    // 1 there while counting 0 here in chrome), count the
    // unfailed records at both dims (op 261 — the same
    // stamps count 2 there while counting 1 here at the
    // background-adopted stamp), count the failed records
    // (op 211), count every record at both dims (op 253),
    // and read one record's raw `failed`/`dom_dense` words
    // (ops 117/118 — the per-record parents) yet never how
    // many UNFAILED owned records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 318 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch196.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero dims), a failed owned record never counts here
    // (the failed gate — pinned at the owned-failed stamp
    // below), and an adopted owned record counts here only
    // while its unfailed stamp stands (the failed separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 318 in the stamped document only when the restamped
    // record stands unfailed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-317 keep exact semantics (op 317 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 318 { return unfailed_owned_both_image_count(eng); }
// Unfailed owned-image BOTH-GATED NATURAL BYTES (batch 197, #206):
    // the per-document unfailed owned natural bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 319 sums nat_w*nat_h*4 over
    // records with `failed == 0` AND `dom_dense != NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed owned records behind the
    // both gate weighed by natural pixels — NO img_id term:
    // the natural-bytes twin of `unfailed_owned_both_image_count`
    // op 318 on the charge, exactly as
    // `failed_owned_both_natural_image_bytes` op 316 twins
    // `failed_owned_both_image_count` op 315 on the charge
    // and this sum twins op 316 on the failed word — the
    // unfailed-owned twin of op 310. This sum and op 316
    // partition op 310 on every stamp (pinned 800+100==900
    // with the owned record itself stamp-failed at img_id 9
    // nat 5x5 dec 3x7, 0+100==100 with the unfailed owned
    // record re-stamped failed at dec_w 0 — the dec gate
    // drops it there — 0+64==64 in chrome with the owned
    // record stamp-failed), and this sum and the unfailed
    // ownerless records at both dims partition op 262 on
    // every stamp (pinned 800+0==800 at the owned-failed
    // stamp, 800+36==836 at the background-adopted stamp,
    // 0+72==72 in chrome).
    // Until op 319 a host auditing live element resources
    // could weigh the owned records at both dims by natural
    // bytes (op 310 — the same stamps weigh 900 there while
    // weighing 800 here at the owned-failed stamp), weigh
    // the failed owned records at both dims by natural bytes
    // (op 316 — the same stamps weigh 100 there), weigh the
    // unfailed records at both dims by natural bytes (op 262
    // — the same stamps weigh 836 there while weighing 800
    // here at the background-adopted stamp), weigh the failed
    // records (op 233), weigh every record at both dims by
    // natural bytes (op 254), count the unfailed owned
    // records at both dims (op 318), and read one record's
    // raw `failed`/`dom_dense` words (ops 117/118 — the
    // per-record parents) yet never how many NATURAL BYTES
    // the UNFAILED owned records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 319 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch197.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims), a failed owned record never weighs here
    // (the failed gate — pinned at the owned-failed stamp
    // below), and an adopted owned record weighs here only
    // while its unfailed stamp stands (the failed separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 319 in the stamped document only when the restamped
    // record stands unfailed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-318 keep exact semantics (op 318 keeps its count —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 319 { return unfailed_owned_both_natural_image_bytes(eng); }
// Unfailed owned-image BOTH-GATED DECODED BYTES (batch 198, #206):
    // the per-document unfailed owned decoded bytes at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 320 sums dec_w*dec_h*4 over
    // records with `failed == 0` AND `dom_dense != NONE_U32`
    // AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed owned records behind the
    // both gate weighed by decoded pixels — NO img_id term:
    // the decoded-bytes twin of
    // `unfailed_owned_both_natural_image_bytes` op 319 on the
    // charge, exactly as `failed_owned_both_decoded_image_bytes`
    // op 317 twins `failed_owned_both_natural_image_bytes`
    // op 316 on the charge and this sum twins op 317 on the
    // failed word — the unfailed-owned twin of op 311. This
    // sum and op 317 partition op 311 on every stamp (pinned
    // 160+84==244 with the owned record itself stamp-failed
    // at img_id 9 nat 5x5 dec 3x7, 0+84==84 with the unfailed
    // owned record re-stamped failed at dec_w 0 — the dec
    // gate drops it there — 0+48==48 in chrome with the owned
    // record stamp-failed), and this sum and the unfailed
    // ownerless records at both dims partition op 263 on
    // every stamp (pinned 160+0==160 at the owned-failed
    // stamp, 160+24==184 at the background-adopted stamp,
    // 0+8==8 in chrome).
    // Until op 320 a host auditing live element resources
    // could weigh the owned records at both dims by decoded
    // bytes (op 311 — the same stamps weigh 244 there while
    // weighing 160 here at the owned-failed stamp), weigh
    // the failed owned records at both dims by decoded bytes
    // (op 317 — the same stamps weigh 84 there), weigh the
    // unfailed records at both dims by decoded bytes (op 263
    // — the same stamps weigh 184 there while weighing 160
    // here at the background-adopted stamp), weigh the failed
    // records (op 234), weigh every record at both dims by
    // decoded bytes (op 255), weigh the unfailed owned
    // records at both dims by natural bytes (op 319), and
    // read one record's raw `failed`/`dom_dense` words (ops
    // 117/118 — the per-record parents) yet never how many
    // DECODED BYTES the UNFAILED owned records stand AT BOTH
    // DIMS in the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 320 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch198.c/.log): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims), a failed owned record never weighs here
    // (the failed gate — pinned at the owned-failed stamp
    // below), and an adopted owned record weighs here only
    // while its unfailed stamp stands (the failed separation
    // pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 320 in the stamped document only when the restamped
    // record stands unfailed, owned, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-319 keep exact semantics (op 319 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 320 { return unfailed_owned_both_decoded_image_bytes(eng); }
// Unfailed background-image BOTH-GATED COUNT (batch 199, #206):
    // the per-document unfailed ownerless count at both
    // dims, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 321 counts records with
    // `failed == 0` AND `dom_dense == NONE_U32` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed CSS background-image
    // resources `css_compute_styles` (core/css.goose)
    // registers with no owning `<img>` node, behind the both
    // gate — NO img_id term: the unfailed-background count
    // twin of `background_both_image_count` op 306 on the
    // failed word, exactly as
    // `failed_background_both_image_count` op 312 twins
    // op 306 on the failed word and this count twins
    // `unfailed_owned_both_image_count` op 318 on the owner
    // gate — the unfailed-background twin of op 306. This
    // count and op 312 partition op 306 on every stamp
    // (pinned 0+1==1 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 1+0==1 with
    // the background record adopted not-failed at img 77,
    // 1+0==1 in chrome with the background record adopted
    // not-failed at nat 6x3 dec 2x1), and this count and op
    // 318 partition op 261 on every stamp (pinned 0+1==1 at
    // the background-failed stamp, 1+1==2 at the
    // background-adopted stamp, 1+0==1 in chrome).
    // Until op 321 a host auditing live background resources
    // could count the ownerless records at both dims (op 306
    // — the same stamps count 1 there while counting 0 here
    // at the background-failed stamp), count the failed
    // ownerless records at both dims (op 312 — the same
    // stamps count 1 there while counting 0 here), count the
    // unfailed owned records at both dims (op 318 — the same
    // stamps count 1 there while counting 0 here at the
    // owned stamps, and count 1 there while counting 1 here
    // at the background-adopted stamp), count the unfailed
    // records at both dims (op 261 — the same stamps count 1
    // there while counting 0 here at the background-failed
    // stamp), count the failed records (op 211), and read
    // one record's raw `failed`/`dom_dense` words (ops
    // 117/118 — the per-record parents) yet never how many
    // UNFAILED ownerless records stand AT BOTH DIMS in the
    // document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 321 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch199.c/.log): a fresh
    // background record counts 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never counts here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record counts here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 321 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-320 keep exact semantics (op 320 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 321 { return unfailed_background_both_image_count(eng); }
// Unfailed background-image BOTH-GATED NATURAL BYTES (batch 200, #206):
    // the per-document unfailed ownerless natural bytes at
    // both dims, keyed by nothing (arg1/arg2/arg_bytes unused
    // — the op-92/op-190 precedent). Op 322 sums nat_w*nat_h*4
    // over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate weighed by
    // natural pixels — NO img_id term: the
    // unfailed-background natural-bytes twin of
    // `background_both_natural_image_bytes` op 307 on the
    // failed word, exactly as
    // `failed_background_both_natural_image_bytes` op 313
    // twins op 307 on the failed word and this sum twins
    // `unfailed_owned_both_natural_image_bytes` op 319 on the
    // owner gate — the unfailed-background twin of op 307.
    // This sum and op 313 partition op 307 on every stamp
    // (pinned 0+36==36 with the background record itself
    // stamp-failed at img_id 0 nat 9x1 dec 2x3, 36+0==36 with
    // the background record adopted not-failed at img 77,
    // 72+0==72 in chrome with the background record adopted
    // not-failed at nat 6x3 dec 2x1), and this sum and op 319
    // partition op 262 on every stamp (pinned 0+800==800 at
    // the background-failed stamp, 36+800==836 at the
    // background-adopted stamp, 72+0==72 in chrome).
    // Until op 322 a host auditing live background resources
    // could weigh the ownerless records at both dims by
    // natural bytes (op 307 — the same stamps weigh 36 there
    // while weighing 0 here at the background-failed stamp),
    // weigh the failed ownerless records at both dims by
    // natural bytes (op 313 — the same stamps weigh 36 there
    // while weighing 0 here), weigh the unfailed owned
    // records at both dims by natural bytes (op 319 — the
    // same stamps weigh 800 there while weighing 0 here at
    // the owned stamps, and weigh 800 there while weighing
    // 36 here at the background-adopted stamp), weigh the
    // unfailed records at both dims by natural bytes (op 262
    // — the same stamps weigh 800 there while weighing 0
    // here at the background-failed stamp), weigh the failed
    // records (op 233), count the unfailed ownerless records
    // at both dims (op 321), and read one record's raw
    // `failed`/`dom_dense` words (ops 117/118 — the
    // per-record parents) yet never how many NATURAL BYTES
    // the UNFAILED ownerless records stand AT BOTH DIMS in
    // the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 322 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch200.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 322 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-321 keep exact semantics (op 321 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 322 { return unfailed_background_both_natural_image_bytes(eng); }
// Unfailed background-image BOTH-GATED DECODED BYTES (batch 201, #206):
    // the per-document unfailed ownerless decoded bytes at
    // both dims, keyed by nothing (arg1/arg2/arg_bytes unused
    // — the op-92/op-190 precedent). Op 323 sums dec_w*dec_h*4
    // over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate weighed by
    // decoded pixels — NO img_id term: the decoded-bytes
    // twin of `unfailed_background_both_natural_image_bytes`
    // op 322 (batch 200, #206) on the charge, exactly as
    // `failed_background_both_decoded_image_bytes` op 314
    // (batch 192) twins `failed_background_both_natural_image_bytes`
    // op 313 on the charge and this sum twins op 314 on the
    // failed word — the unfailed-background twin of op 308.
    // This sum twins `unfailed_owned_both_decoded_image_bytes`
    // op 320 (batch 198) on the owner gate. This sum and op
    // 314 partition op 308 on every stamp (pinned 0+24==24
    // with the background record itself stamp-failed at
    // img_id 0 nat 9x1 dec 2x3, 24+0==24 with the background
    // record adopted not-failed at img 77, 8+0==8 in chrome
    // with the background record adopted not-failed at nat
    // 6x3 dec 2x1), and this sum and op 320 partition op 263
    // on every stamp (pinned 0+160==160 at the
    // background-failed stamp, 24+160==184 at the
    // background-adopted stamp, 8+0==8 in chrome).
    // Until op 323 a host auditing live background resources
    // could weigh the ownerless records at both dims by
    // decoded bytes (op 308 — the same stamps weigh 24 there
    // while weighing 0 here at the background-failed stamp),
    // weigh the failed ownerless records at both dims by
    // decoded bytes (op 314 — the same stamps weigh 24 there
    // while weighing 0 here), weigh the unfailed owned
    // records at both dims by decoded bytes (op 320 — the
    // same stamps weigh 160 there while weighing 0 here at
    // the owned stamps, and weigh 160 there while weighing
    // 24 here at the background-adopted stamp), weigh the
    // unfailed records at both dims by decoded bytes (op 263
    // — the same stamps weigh 160 there while weighing 0
    // here at the background-failed stamp), weigh the failed
    // records (op 234), weigh the unfailed ownerless records
    // at both dims by natural bytes (op 322), and read one
    // record's raw `failed`/`dom_dense` words (ops 117/118 —
    // the per-record parents) yet never how many DECODED
    // BYTES the UNFAILED ownerless records stand AT BOTH
    // DIMS in the document without an op-117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 323 sums the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch201.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp stands (the failed separation pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 323 in the stamped document only when the restamped
    // record stands unfailed, ownerless, and at both dims;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-322 keep exact semantics (op 322 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 323 { return unfailed_background_both_decoded_image_bytes(eng); }
// Unfailed background-image IMG_ID+BOTH-GATED COUNT (batch 202, #206):
    // the per-document unfailed ownerless adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 324 counts records with
    // `failed == 0` AND `dom_dense == NONE_U32` AND
    // `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
    // `dec_w != 0` AND `dec_h != 0` — the unfailed CSS
    // background-image resources `css_compute_styles`
    // (core/css.goose) registers with no owning `<img>` node,
    // behind the both gate, that the host has adopted with an
    // identity — the count twin of
    // `unfailed_background_both_image_count` op 321 (batch 199,
    // #206) on the img_id term — the first owner x img_id cell
    // on the both gate. This count twins
    // `unfailed_id_nat_dec_image_count` op 277 (batch 155) on
    // the owner gate. This count and the unfailed owned
    // img_id+both-gated scan partition op 277 on every stamp
    // (pinned 0+0==0 fresh, 0+1==1 at the owned stamps, 1+1==2
    // with the background record adopted not-failed at img 77,
    // 0+1==1 with the background record adopted not-failed at
    // img 0 — the img_id gate drops it here while op 321 still
    // counts it — 1+0==1 in chrome with the background record
    // adopted not-failed at img 5).
    // Until op 324 a host auditing live background resources
    // could count the unfailed ownerless records at both dims
    // (op 321 — the same stamps count 1 there while counting 0
    // here at the img_id-0 stamp), count the unfailed adopted
    // records at both dims (op 277 — the same stamps count 1
    // there while counting 0 here at the owned stamps), count
    // the failed ownerless records at both dims (op 312),
    // count every record at both dims (op 253), weigh the
    // unfailed ownerless records at both dims by decoded bytes
    // (op 323), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many UNFAILED
    // ownerless records stand ADOPTED AT BOTH DIMS in the
    // document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 324 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word
    // op 118 reports as NONE_U32, whose `img_id` word op 112
    // reports as nonzero, and whose nat/dec words ops
    // 113/114/115/116 report as nonzero; values probe-verified,
    // probe-batch202.c/.log): a fresh background record counts
    // 0 here (page 0 / chrome 0 at load, behind zero dims), a
    // failed background record never counts here (the failed
    // gate — pinned at the background-failed stamp below), and
    // an adopted background record counts here only while its
    // unfailed stamp AND its nonzero img_id both stand (the
    // failed and img_id separations pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 324 in the stamped document only when the restamped
    // record stands unfailed, ownerless, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records in
    // that document.
    // Ops 0-323 keep exact semantics (op 323 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 324 { return unfailed_background_id_both_image_count(eng); }
// Unfailed background-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 203, #206):
    // the per-document unfailed ownerless adopted both-gated
    // natural bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 325 sums
    // nat_w*nat_h*4 over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND `nat_w != 0`
    // AND `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate, that the host
    // has adopted with an identity — the natural-bytes twin of
    // `unfailed_background_id_both_image_count` op 324 (batch
    // 202, #206) on the charge, exactly as
    // `unfailed_background_both_natural_image_bytes` op 322
    // (batch 200) twins op 321 on the charge and this sum twins
    // op 322 on the img_id term. This sum twins
    // `unfailed_id_nat_dec_natural_image_bytes` op 275 (batch
    // 154) on the owner gate. This sum and the unfailed owned
    // img_id+both-gated natural scan partition op 275 on every
    // stamp (pinned 0+0==0 fresh, 0+800==800 at the owned
    // stamps, 36+800==836 with the background record adopted
    // not-failed at img 77, 0+800==800 with the background
    // record adopted not-failed at img 0 — the img_id gate
    // drops it here while op 322 still weighs it at 36 —
    // 72+0==72 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 325 a host auditing live background resources
    // could weigh the unfailed ownerless records at both dims
    // by natural bytes (op 322 — the same stamps weigh 36
    // there while weighing 0 here at the img_id-0 stamp),
    // weigh the unfailed adopted records at both dims by
    // natural bytes (op 275 — the same stamps weigh 800 there
    // while weighing 0 here at the owned stamps), count the
    // unfailed ownerless adopted records at both dims (op 324),
    // count the unfailed ownerless records at both dims
    // (op 321), weigh the failed ownerless records at both
    // dims by natural bytes (op 313), and read one record's
    // raw `img_id`/`failed`/`dom_dense` words (ops 112/117/118
    // — the per-record parents) yet never how many natural
    // bytes UNFAILED ownerless records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 325 sums nat_w*nat_h*4 over the records
    // whose `failed` word op 117 reports as zero, whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch203.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp AND its nonzero img_id both stand (the failed and
    // img_id separations pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 325 in the stamped document only when the restamped
    // record stands unfailed, ownerless, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the background records in that
    // document.
    // Ops 0-324 keep exact semantics (op 324 keeps its count —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 325 { return unfailed_background_id_both_natural_image_bytes(eng); }
// Unfailed background-image IMG_ID+BOTH-GATED DECODED BYTES (batch 204, #206):
    // the per-document unfailed ownerless adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 326 sums
    // dec_w*dec_h*4 over records with `failed == 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND `nat_w != 0`
    // AND `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // unfailed CSS background-image resources
    // `css_compute_styles` (core/css.goose) registers with no
    // owning `<img>` node, behind the both gate, that the host
    // has adopted with an identity — the decoded-bytes twin of
    // `unfailed_background_id_both_natural_image_bytes` op 325
    // (batch 203, #206) on the charge, exactly as
    // `unfailed_background_both_decoded_image_bytes` op 323
    // (batch 201) twins `unfailed_background_both_natural_image_bytes`
    // op 322 (batch 200) on the charge and this sum twins op 323
    // on the img_id term. This sum twins
    // `unfailed_id_nat_dec_decoded_image_bytes` op 276 (batch
    // 154) on the owner gate. This sum and the unfailed owned
    // img_id+both-gated decoded scan partition op 276 on every
    // stamp (pinned 0+0==0 fresh, 0+160==160 at the owned
    // stamps, 24+160==184 with the background record adopted
    // not-failed at img 77, 0+160==160 with the background
    // record adopted not-failed at img 0 — the img_id gate
    // drops it here while op 323 still weighs it at 24 —
    // 8+0==8 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 326 a host auditing live background resources
    // could weigh the unfailed ownerless records at both dims
    // by decoded bytes (op 323 — the same stamps weigh 24
    // there while weighing 0 here at the img_id-0 stamp),
    // weigh the unfailed adopted records at both dims by
    // decoded bytes (op 276 — the same stamps weigh 160 there
    // while weighing 0 here at the owned stamps), weigh the
    // unfailed ownerless adopted records at both dims by
    // natural bytes (op 325), count the unfailed ownerless
    // adopted records at both dims (op 324), weigh the failed
    // ownerless records at both dims by decoded bytes
    // (op 314), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many decoded
    // bytes UNFAILED ownerless records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 326 sums dec_w*dec_h*4 over the records
    // whose `failed` word op 117 reports as zero, whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch204.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), a failed background record
    // never weighs here (the failed gate — pinned at the
    // background-failed stamp below), and an adopted
    // background record weighs here only while its unfailed
    // stamp AND its nonzero img_id both stand (the failed and
    // img_id separations pinned below).
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 326 in the stamped document only when the restamped
    // record stands unfailed, ownerless, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the background records in that
    // document.
    // Ops 0-325 keep exact semantics (op 325 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 326 { return unfailed_background_id_both_decoded_image_bytes(eng); }
// Unfailed owned-image IMG_ID+BOTH-GATED COUNT (batch 205, #206):
    // the per-document unfailed owned adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 327 counts records with
    // `failed == 0` AND `dom_dense != NONE_U32` AND
    // `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
    // `dec_w != 0` AND `dec_h != 0` — the unfailed `<img>`-owned
    // resources behind the both gate that the host has adopted
    // with an identity — the count twin of
    // `unfailed_owned_both_image_count` op 318 (batch 196,
    // #206) on the img_id term, exactly as
    // `unfailed_background_id_both_image_count` op 324 (batch
    // 202) twins `unfailed_background_both_image_count` op 321
    // (batch 199) on the img_id term and this count twins op 324
    // on the owner gate — the first cell of the owned mirror
    // of the unfailed background family (324/325/326). This
    // count twins `unfailed_id_nat_dec_image_count` op 277
    // (batch 155) on the owner gate. This count and op 324
    // partition op 277 on every stamp (pinned 0+0==0 fresh,
    // 1+0==1 at the owned stamps, 1+1==2 with the background
    // record adopted not-failed at img 77, 1+0==1 with the
    // background record adopted not-failed at img 0 — the
    // img_id gate drops the background record from op 324
    // while op 321 still counts it and this count holds at 1
    // — 0+1==1 in chrome with the background record adopted
    // not-failed at img 5 and no owned record at both dims).
    // Until op 327 a host auditing live owned resources could
    // count the unfailed owned records at both dims (op 318 —
    // the same stamps count 1 there while counting 0 here at
    // the img_id-0 owned stamp), count the unfailed adopted
    // records at both dims (op 277 — the same stamps count 1
    // there while counting 0 here at the background-adopted
    // stamps beside the owned hold), count the unfailed
    // ownerless adopted records at both dims (op 324), count
    // the failed owned records at both dims (op 315), count
    // every record at both dims (op 253), and read one
    // record's raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how many
    // UNFAILED owned records stand ADOPTED AT BOTH DIMS in the
    // document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 327 counts the records whose `failed`
    // word op 117 reports as zero, whose `dom_dense` word op
    // 118 reports as not NONE_U32, whose `img_id` word op 112
    // reports as nonzero, and whose nat/dec words ops
    // 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch205.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero dims), a failed owned record never counts here
    // (the failed gate — pinned at the owned-failed stamp
    // below), a background record never counts here (the
    // owner gate — pinned at the background stamps below),
    // and an adopted owned record counts here only while its
    // unfailed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 327 in the stamped document only when the restamped
    // record stands unfailed, owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at the
    // at-length index, never NONE_U32) and only an explicit
    // reload re-registers the owned records in that document.
    // Ops 0-326 keep exact semantics (op 326 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 327 { return unfailed_owned_id_both_image_count(eng); }
// Unfailed owned-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 206, #206):
    // the per-document unfailed owned adopted both-gated
    // natural bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 328 sums
    // nat_w*nat_h*4 over records with `failed == 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity — the natural-bytes twin of
    // `unfailed_owned_id_both_image_count` op 327 (batch
    // 205, #206) on the charge, exactly as
    // `unfailed_background_id_both_natural_image_bytes`
    // op 325 (batch 203) twins
    // `unfailed_background_id_both_image_count` op 324
    // (batch 202) on the charge and this sum twins op 327
    // on the charge. This sum twins
    // `unfailed_owned_both_natural_image_bytes` op 319
    // (batch 197) on the img_id term and
    // `unfailed_id_nat_dec_natural_image_bytes` op 275
    // (batch 154) on the owner gate. This sum twins op 325
    // on the owner gate. This sum and op 325 partition
    // op 275 on every stamp (pinned 0+0==0 fresh, 800+0==800
    // at the owned stamps, 800+36==836 with the background
    // record adopted not-failed at img 77, 800+0==800 with
    // the background record adopted not-failed at img 0 —
    // the img_id gate drops the background record from
    // op 325 while op 322 still weighs it at 36 and this sum
    // holds at 800 — 0+72==72 in chrome with the background
    // record adopted not-failed at img 5 and no owned record
    // at both dims).
    // Until op 328 a host auditing live owned resources
    // could weigh the unfailed owned records at both dims
    // by natural bytes (op 319 — the same stamps weigh 800
    // there while weighing 0 here at the img_id-0 owned
    // stamp), weigh the unfailed adopted records at both
    // dims by natural bytes (op 275 — the same stamps weigh
    // 800 there while weighing 0 here at the
    // background-adopted stamps beside the owned hold),
    // weigh the unfailed ownerless adopted records at both
    // dims by natural bytes (op 325), count the unfailed
    // owned adopted records at both dims (op 327), weigh
    // the failed owned records at both dims by natural
    // bytes (op 316), weigh every record at both dims by
    // natural bytes (op 254), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many natural
    // bytes UNFAILED owned records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 328 sums nat_w*nat_h*4 over the
    // records whose `failed` word op 117 reports as zero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values probe-verified,
    // probe-batch206.c/.log): a fresh owned record weighs
    // 0 here (page 0 / chrome 0 at load, behind zero dims),
    // a failed owned record never weighs here (the failed
    // gate — pinned at the owned-failed stamp below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and an
    // adopted owned record weighs here only while its
    // unfailed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 328 in the stamped document only when the
    // restamped record stands unfailed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-327 keep exact semantics (op 327 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 328 { return unfailed_owned_id_both_natural_image_bytes(eng); }
// Unfailed owned-image IMG_ID+BOTH-GATED DECODED BYTES (batch 207, #206):
    // the per-document unfailed owned adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 329 sums
    // dec_w*dec_h*4 over records with `failed == 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the unfailed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity — the decoded-bytes twin of
    // `unfailed_owned_id_both_natural_image_bytes` op 328
    // (batch 206, #206) on the charge, exactly as
    // `unfailed_background_id_both_decoded_image_bytes`
    // op 326 (batch 204) twins
    // `unfailed_background_id_both_natural_image_bytes`
    // op 325 (batch 203) on the charge and this sum twins
    // op 328 on the charge. This sum twins
    // `unfailed_owned_both_decoded_image_bytes` op 320
    // (batch 198) on the img_id term and
    // `unfailed_id_nat_dec_decoded_image_bytes` op 276
    // (batch 154) on the owner gate. This sum twins op 326
    // on the owner gate. This sum and op 326 partition
    // op 276 on every stamp (pinned 0+0==0 fresh, 160+0==160
    // at the owned stamps, 160+24==184 with the background
    // record adopted not-failed at img 77, 160+0==160 with
    // the background record adopted not-failed at img 0 —
    // the img_id gate drops the background record from
    // op 326 while op 323 still weighs it at 24 and this sum
    // holds at 160 — 0+8==8 in chrome with the background
    // record adopted not-failed at img 5 and no owned record
    // at both dims).
    // Until op 329 a host auditing live owned resources
    // could weigh the unfailed owned records at both dims
    // by decoded bytes (op 320 — the same stamps weigh 160
    // there while weighing 0 here at the img_id-0 owned
    // stamp), weigh the unfailed adopted records at both
    // dims by decoded bytes (op 276 — the same stamps weigh
    // 160 there while weighing 0 here at the
    // background-adopted stamps beside the owned hold),
    // weigh the unfailed ownerless adopted records at both
    // dims by decoded bytes (op 326), weigh the unfailed
    // owned adopted records at both dims by natural bytes
    // (op 328), count the unfailed owned adopted records at
    // both dims (op 327), weigh the failed owned records at
    // both dims by decoded bytes (op 317), weigh every
    // record at both dims by decoded bytes (op 255), and
    // read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many decoded
    // bytes UNFAILED owned records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 329 sums dec_w*dec_h*4 over the
    // records whose `failed` word op 117 reports as zero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values probe-verified,
    // probe-batch207.c/.log): a fresh owned record weighs
    // 0 here (page 0 / chrome 0 at load, behind zero dims),
    // a failed owned record never weighs here (the failed
    // gate — pinned at the owned-failed stamp below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and an
    // adopted owned record weighs here only while its
    // unfailed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 329 in the stamped document only when the
    // restamped record stands unfailed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-328 keep exact semantics (op 328 keeps its
    // natural charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 329 { return unfailed_owned_id_both_decoded_image_bytes(eng); }
// Failed background-image IMG_ID+BOTH-GATED COUNT (batch 208, #206):
    // the per-document failed background adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 330 counts
    // records with `failed != 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed CSS background-image
    // resources behind the both gate that the host has
    // adopted with an identity — the count twin of
    // `failed_background_both_image_count` op 312
    // (batch 190, #206) on the img_id term, opening the
    // failed background img_id+both family on the both
    // gate (count op 330, then natural and decoded charges;
    // the failed mirror of the unfailed background family
    // 324/325/326). This count twins
    // `failed_id_nat_dec_image_count` op 227 (batch 106,
    // #206) on the owner gate and
    // `unfailed_background_id_both_image_count` op 324
    // (batch 202) on the failed gate. This count and the
    // failed owned img_id+both-gated scan partition op 227
    // on every stamp (pinned 0+0==0 fresh, 0+1==1 at the
    // owned stamps, 1+1==2 with the background record
    // failed at img 77, 0+1==1 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 312 still counts it — 0+1==1 with the
    // background record adopted not-failed at img 77 — the
    // failed gate drops it here while op 324 counts it —
    // 0+1==1 in chrome with the failed owned record and
    // the background record adopted not-failed at img 5).
    // Until op 330 a host auditing failed background
    // resources could count the failed background records
    // at both dims (op 312 — the same stamp counts 1 there
    // while counting 0 here at the img_id-0 stamp), count
    // the failed adopted records at both dims (op 227 —
    // the same stamps count 1 there while counting 0 here
    // at the owned stamps), count the unfailed background
    // adopted records at both dims (op 324), count the
    // unfailed background records at both dims (op 321),
    // weigh the unfailed owned adopted records at both
    // dims by decoded bytes (op 329), and read one record's
    // raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many FAILED background records stand ADOPTED AT BOTH
    // DIMS in the document without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 330 counts the records whose
    // `failed` word op 117 reports as nonzero, whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values probe-verified, probe-batch208.c/.log): a
    // fresh background record counts 0 here (page 0 /
    // chrome 0 at load, behind zero dims), an unfailed
    // background record never counts here (the failed
    // gate — pinned at the background-adopted stamps
    // below), an owned record never counts here (the
    // owner gate — pinned at the owned stamps below), and
    // a failed background record counts here only while
    // its failed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 330 in the stamped document only when the
    // restamped record stands failed, background, adopted,
    // and at both dims; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index,
    // never NONE_U32) and only an explicit reload
    // re-registers the background records in that document.
    // Ops 0-329 keep exact semantics (op 329 keeps its
    // decoded charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 330 { return failed_background_id_both_image_count(eng); }
// Failed background-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 209, #206):
    // the per-document failed background adopted both-gated
    // natural bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 331 sums
    // nat_w*nat_h*4 over records with `failed != 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed CSS background-image
    // resources behind the both gate that the host has
    // adopted with an identity, weighed by natural bytes —
    // the natural-bytes twin of
    // `failed_background_id_both_image_count` op 330
    // (batch 208, #206) on the charge, exactly as
    // `failed_background_both_natural_image_bytes` op 313
    // (batch 191) twins `failed_background_both_image_count`
    // op 312 (batch 190) on the charge, continuing the
    // failed background img_id+both family on the both
    // gate (count op 330 / natural op 331 / decoded follows;
    // the failed mirror of the unfailed background family
    // 324/325/326). This sum twins
    // `failed_id_nat_dec_natural_image_bytes` op 228
    // (batch 107, #206) on the owner gate and
    // `unfailed_background_id_both_natural_image_bytes`
    // op 325 (batch 203) on the failed gate. This sum and
    // the failed owned img_id+both-gated natural scan
    // partition op 228 on every stamp (pinned 0+0==0 fresh,
    // 0+100==100 at the owned stamps, 36+100==136 with the
    // background record failed at img 77, 0+100==100 with
    // the background record failed at img 0 — the img_id
    // gate drops it here while op 313 still weighs it at
    // 36 — 0+100==100 with the background record adopted
    // not-failed at img 77 — the failed gate drops it here
    // while op 325 weighs it at 36 — 72+64==136 in chrome
    // with the background record failed at img 5 beside the
    // failed owned record — 0+64==64 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 331 a host auditing failed background
    // resources could count the failed background records
    // at both dims with an identity (op 330 — the same
    // stamp counts 1 there while weighing 36 here), weigh
    // the failed background records at both dims by natural
    // bytes (op 313 — the same stamp weighs 36 there while
    // weighing 0 here at the img_id-0 stamp), weigh the
    // failed adopted records at both dims by natural bytes
    // (op 228 — the same stamps weigh 100 there while
    // weighing 0 here at the owned stamps), weigh the
    // unfailed background adopted records at both dims by
    // natural bytes (op 325), weigh the unfailed background
    // records at both dims by natural bytes (op 322), weigh
    // the unfailed owned adopted records at both dims by
    // decoded bytes (op 329), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many NATURAL
    // BYTES the FAILED background records stand at ADOPTED
    // AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 331 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense`
    // word op 118 reports as NONE_U32, whose `img_id` word
    // op 112 reports as nonzero, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch209.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), an unfailed background
    // record never weighs here (the failed gate — pinned
    // at the background-adopted stamps below), an owned
    // record never weighs here (the owner gate — pinned at
    // the owned stamps below), and a failed background
    // record weighs here only while its failed stamp AND
    // its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 331 in the stamped document only when the
    // restamped record stands failed, background, adopted,
    // and at both dims; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index,
    // never NONE_U32) and only an explicit reload
    // re-registers the background records in that document.
    // Ops 0-330 keep exact semantics (op 330 keeps its
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 331 { return failed_background_id_both_natural_image_bytes(eng); }
// Failed background-image IMG_ID+BOTH-GATED DECODED BYTES (batch 210, #206):
    // the per-document failed background adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 332 sums
    // dec_w*dec_h*4 over records with `failed != 0` AND
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed CSS background-image
    // resources behind the both gate that the host has
    // adopted with an identity, weighed by decoded bytes —
    // the decoded-bytes twin of
    // `failed_background_id_both_image_count` op 330
    // (batch 208, #206) on the charge and of
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209, #206) on the charge, exactly as
    // `failed_background_both_decoded_image_bytes` op 314
    // (batch 192) twins `failed_background_both_image_count`
    // op 312 (batch 190) on the charge, completing the
    // failed background img_id+both family on the both
    // gate (count op 330 / natural op 331 / decoded op 332;
    // the failed mirror of the unfailed background family
    // 324/325/326). This sum twins
    // `failed_id_nat_dec_decoded_image_bytes` op 229
    // (batch 107, #206) on the owner gate and
    // `unfailed_background_id_both_decoded_image_bytes`
    // op 326 (batch 204, #206) on the failed gate. This sum
    // and the failed owned img_id+both-gated decoded scan
    // partition op 229 on every stamp (pinned 0+0==0 fresh,
    // 0+84==84 at the owned stamps, 24+84==108 with the
    // background record failed at img 77, 0+84==84 with
    // the background record failed at img 0 — the img_id
    // gate drops it here while op 314 still weighs it at
    // 24 — 0+84==84 with the background record adopted
    // not-failed at img 77 — the failed gate drops it here
    // while op 326 weighs it at 24 — 8+48==56 in chrome
    // with the background record failed at img 5 beside the
    // failed owned record — 0+48==48 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 332 a host auditing failed background
    // resources could count the failed background records
    // at both dims with an identity (op 330 — the same
    // stamp counts 1 there while weighing 24 here), weigh
    // the failed background records at both dims with an
    // identity by natural bytes (op 331 — the same stamp
    // weighs 36 there while weighing 24 here), weigh the
    // failed background records at both dims by decoded
    // bytes (op 314 — the same stamp weighs 24 there while
    // weighing 0 here at the img_id-0 stamp), weigh the
    // failed adopted records at both dims by decoded bytes
    // (op 229 — the same stamps weigh 84 there while
    // weighing 0 here at the owned stamps), weigh the
    // unfailed background adopted records at both dims by
    // decoded bytes (op 326), weigh the unfailed background
    // records at both dims by decoded bytes (op 323), weigh
    // the unfailed owned adopted records at both dims by
    // decoded bytes (op 329), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many DECODED
    // BYTES the FAILED background records stand at ADOPTED
    // AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 332 sums the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense`
    // word op 118 reports as NONE_U32, whose `img_id` word
    // op 112 reports as nonzero, and whose nat/dec words
    // ops 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch210.c/.log): a fresh
    // background record weighs 0 here (page 0 / chrome 0 at
    // load, behind zero dims), an unfailed background
    // record never weighs here (the failed gate — pinned
    // at the background-adopted stamps below), an owned
    // record never weighs here (the owner gate — pinned at
    // the owned stamps below), and a failed background
    // record weighs here only while its failed stamp AND
    // its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 332 in the stamped document only when the
    // restamped record stands failed, background, adopted,
    // and at both dims; `dom_reset` clears `images`
    // outright, so a closed document answers gated 0
    // (with op 118 answering 0 at the at-length index,
    // never NONE_U32) and only an explicit reload
    // re-registers the background records in that document.
    // Ops 0-332 keep exact semantics (op 332 keeps its
    // decoded charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 332 { return failed_background_id_both_decoded_image_bytes(eng); }
// Failed owned-image IMG_ID+BOTH-GATED COUNT (batch 211, #206):
    // the per-document failed owned adopted both-gated
    // count, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 333 counts records
    // with `failed != 0` AND `dom_dense != NONE_U32` AND
    // `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
    // `dec_w != 0` AND `dec_h != 0` — the failed `<img>`-owned
    // resources behind the both gate that the host has
    // adopted with an identity, each counting 1 — the count
    // twin of `failed_owned_both_image_count` op 315
    // (batch 193, #206) on the img_id term, exactly as
    // `failed_background_id_both_image_count` op 330
    // (batch 208, #206) twins `failed_background_both_image_
    // count` op 312 (batch 190, #206) on the img_id term and
    // this count twins op 330 on the owner gate — opening
    // the failed owned img_id+both family on the both gate
    // (count op 333, then natural and decoded charges; the
    // failed mirror of the unfailed owned family 327/328/329).
    // This count twins `failed_id_nat_dec_image_count` op 227
    // (batch 106, #206) on the owner gate and
    // `unfailed_owned_id_both_image_count` op 327 (batch 205,
    // #206) on the failed gate. This count and op 330
    // partition op 227 on every stamp (pinned 0+0==0 fresh,
    // 0+0==0 at the owned adopted stamp, 1+0==1 with the owned
    // record itself stamp-failed at img 9, 1+0==1 with the
    // background record failed at img 0 — the owner gate
    // holds it out here while op 330 still holds at 0 and op
    // 312 counts it — 1+0==1 with the background record
    // adopted not-failed at img 77 — the owner gate holds it
    // out here while op 324 counts it — 1+0==1 with the
    // background record adopted not-failed at img 0 — 1+1==2
    // with the background record failed at img 77 — 1+0==1
    // with the background record failed at img 0 again —
    // 2+0==2 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record — 1+0==1
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 315 still counts 2 —
    // 1+1==2 in chrome with the background record failed at
    // img 5 beside the failed owned record — 1+0==1 in chrome
    // with the background record adopted not-failed at img 5).
    // Until op 333 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // without an identity (op 315 — the same stamp counts 2
    // there while counting 1 here at the img_id-0 stamp),
    // count the failed background records at both dims with
    // an identity (op 330), count the failed adopted records
    // at both dims without the owner split (op 227 — the same
    // stamps count 1 there while counting 0 here at the owned
    // adopted stamp), count the unfailed owned records at
    // both dims with an identity (op 327), count the unfailed
    // owned records at both dims (op 318), count the failed
    // background records at both dims with an identity by
    // decoded bytes (op 332), and read one record's raw
    // `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
    // the per-record parents) yet never how many FAILED OWNED
    // records stand at ADOPTED AT BOTH DIMS in the document
    // without an op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 333 counts the records whose `failed`
    // word op 117 reports as nonzero, whose `dom_dense` word
    // op 118 reports as not NONE_U32, whose `img_id` word op
    // 112 reports as nonzero, and whose nat/dec words ops
    // 113/114/115/116 report as nonzero; values
    // probe-verified, probe-batch211.c/.log): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load, behind
    // zero dims), an unfailed owned record never counts here
    // (the failed gate — pinned at the owned adopted stamps
    // below), a background record never counts here (the
    // owner gate — pinned at the background stamps below),
    // and a failed owned record counts here only while its
    // failed stamp AND its nonzero img_id both stand.
    // Lifecycle (probe-verified): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 333 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118 answering
    // 0 at the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in that
    // document.
    // Ops 0-333 keep exact semantics (op 333 keeps its count —
    // pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 333 { return failed_owned_id_both_image_count(eng); }
// Failed owned-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 212, #206):
    // the per-document failed owned adopted both-gated
    // natural bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 334 sums
    // nat_w*nat_h*4 over records with `failed != 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity, weighed by natural bytes — the
    // natural-bytes twin of
    // `failed_owned_id_both_image_count` op 333 (batch 211,
    // #206) on the charge, exactly as
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209) twins
    // `failed_background_id_both_image_count` op 330
    // (batch 208) on the charge, continuing the failed owned
    // img_id+both family on the both gate (count op 333 /
    // natural op 334 / decoded follows; the failed mirror of
    // the unfailed owned family 327/328/329). This sum twins
    // `failed_id_nat_dec_natural_image_bytes` op 228
    // (batch 107, #206) on the owner gate and
    // `unfailed_owned_id_both_natural_image_bytes` op 328
    // (batch 206) on the failed gate. This sum twins op 331
    // on the owner gate. This sum and op 331 partition
    // op 228 on every stamp (pinned 0+0==0 fresh, 0+0==0 at
    // the owned adopted stamp, 100+0==100 with the owned
    // record itself stamp-failed at img 9, 100+0==100 with
    // the background record failed at img 0 — the owner
    // gate holds it out here while op 331 still holds at 0
    // and op 313 weighs it at 36 — 100+0==100 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 325 weighs it
    // at 36 — 100+0==100 with the background record adopted
    // not-failed at img 0 — 100+36==136 with the background
    // record failed at img 77 — 100+0==100 with the
    // background record failed at img 0 again — 900+0==900
    // with the second owned record stamp-failed at img 7
    // beside the surviving failed owned record — 100+0==100
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 316 still weighs
    // 900 — 64+72==136 in chrome with the background record
    // failed at img 5 beside the failed owned record —
    // 64+0==64 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 334 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // with an identity (op 333 — the same stamp counts 1
    // there while weighing 100 here), weigh the failed
    // owned records at both dims by natural bytes (op 316
    // — the same stamp weighs 900 there while weighing 100
    // here at the img_id-0 stamp), weigh the failed
    // background records at both dims with an identity by
    // natural bytes (op 331), weigh the failed adopted
    // records at both dims by natural bytes without the
    // owner split (op 228 — the same stamps weigh 100 there
    // while weighing 0 here at the owned adopted stamp),
    // weigh the unfailed owned records at both dims with an
    // identity by natural bytes (op 328), and read one
    // record's raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many NATURAL BYTES the FAILED OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 334 sums nat_w*nat_h*4 over the
    // records whose `failed` word op 117 reports as nonzero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch212.py): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero dims), an
    // unfailed owned record never weighs here (the failed
    // gate — pinned at the owned adopted stamps below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and a failed
    // owned record weighs here only while its failed stamp
    // AND its nonzero img_id both stand.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 334 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-334 keep exact semantics (op 334 keeps its natural
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 334 { return failed_owned_id_both_natural_image_bytes(eng); }
// Failed owned-image IMG_ID+BOTH-GATED DECODED BYTES (batch 213, #206):
    // the per-document failed owned adopted both-gated
    // decoded bytes, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 335 sums
    // dec_w*dec_h*4 over records with `failed != 0` AND
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the failed `<img>`-owned resources
    // behind the both gate that the host has adopted with an
    // identity, weighed by decoded bytes — the
    // decoded-bytes twin of
    // `failed_owned_id_both_natural_image_bytes` op 334
    // (batch 212, #206) on the charge, exactly as
    // `failed_background_id_both_decoded_image_bytes`
    // op 332 (batch 210) twins
    // `failed_background_id_both_natural_image_bytes`
    // op 331 (batch 209) on the charge, completing the failed
    // owned img_id+both family on the both gate (count op 333 /
    // natural op 334 / decoded op 335; the failed mirror of
    // the unfailed owned family 327/328/329). This sum twins
    // `failed_id_nat_dec_decoded_image_bytes` op 229
    // (batch 107, #206) on the owner gate and
    // `unfailed_owned_id_both_decoded_image_bytes` op 329
    // (batch 207) on the failed gate. This sum twins op 332
    // on the owner gate. This sum and op 332 partition
    // op 229 on every stamp (pinned 0+0==0 fresh, 0+0==0 at
    // the owned adopted stamp, 84+0==84 with the owned
    // record itself stamp-failed at img 9, 84+0==84 with
    // the background record failed at img 0 — the owner
    // gate holds it out here while op 332 still holds at 0
    // and op 314 weighs it at 24 — 84+0==84 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 326 weighs
    // it at 24 — 84+0==84 with the background record adopted
    // not-failed at img 0 — 84+24==108 with the background
    // record failed at img 77 — 84+0==84 with the
    // background record failed at img 0 again — 244+0==244
    // with the second owned record stamp-failed at img 7
    // beside the surviving failed owned record — 84+0==84
    // with that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 317 still weighs
    // 244 — 48+8==56 in chrome with the background record
    // failed at img 5 beside the failed owned record —
    // 48+0==48 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 335 a host auditing failed owned resources
    // could count the failed owned records at both dims
    // with an identity (op 333 — the same stamp counts 1
    // there while weighing 84 here), weigh the failed
    // owned records at both dims by natural bytes with an
    // identity (op 334 — the same stamp weighs 100 there
    // while weighing 84 here), weigh the failed owned
    // records at both dims by decoded bytes (op 317 — the
    // same stamp weighs 244 there while weighing 84 here
    // at the img_id-0 stamp), weigh the failed background
    // records at both dims with an identity by decoded
    // bytes (op 332), weigh the failed adopted records at
    // both dims by decoded bytes without the owner split
    // (op 229 — the same stamps weigh 84 there while
    // weighing 0 here at the owned adopted stamp), weigh
    // the unfailed owned records at both dims with an
    // identity by decoded bytes (op 329), and read one
    // record's raw `img_id`/`failed`/`dom_dense` words (ops
    // 112/117/118 — the per-record parents) yet never how
    // many DECODED BYTES the FAILED OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/117/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 335 sums dec_w*dec_h*4 over the
    // records whose `failed` word op 117 reports as nonzero,
    // whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch213.py): a fresh owned record weighs 0
    // here (page 0 / chrome 0 at load, behind zero dims), an
    // unfailed owned record never weighs here (the failed
    // gate — pinned at the owned adopted stamps below), a
    // background record never weighs here (the owner gate —
    // pinned at the background stamps below), and a failed
    // owned record weighs here only while its failed stamp
    // AND its nonzero img_id both stand.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 335 in the stamped document only when the
    // restamped record stands failed, owned, adopted, and
    // at both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-335 keep exact semantics (op 335 keeps its decoded
    // charge — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 335 { return failed_owned_id_both_decoded_image_bytes(eng); }
// Background-image IMG_ID+BOTH-GATED COUNT (batch 214, #206):
    // the per-document background adopted both-gated count,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 336 counts records with
    // `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The plain-count twin of
    // `unfailed_background_id_both_image_count` op 324
    // (batch 202, #206) on the failed gate and of
    // `failed_background_id_both_image_count` op 330
    // (batch 208) on the failed gate, exactly as
    // `background_both_image_count` op 306 (batch 184) twins
    // `unfailed_background_both_image_count` op 321
    // (batch 199) on the failed gate, opening the plain
    // background img_id+both family on the both gate (count
    // op 336; natural and decoded charges follow). This
    // count twins op 324 and op 330 on the failed gate. This
    // count partitions op 306's img_id slice with op 324 and
    // op 330 on every stamp (pinned 0==0+0 fresh, 0==0+0 at
    // the owned adopted stamp, 0==0+0 with the owned record
    // itself stamp-failed at img 9, 0==0+0 with the background
    // record failed at img 0 — the img_id gate drops it here
    // while op 306 still counts it and op 312 counts it —
    // 1==1+0 with the background record adopted not-failed
    // at img 77 — 0==0+0 with the background record adopted
    // not-failed at img 0 — the img_id gate drops it here
    // while op 323 still weighs it — 1==0+1 with the
    // background record failed at img 77 — 0==0+0 with the
    // background record failed at img 0 again — 0==0+0 with
    // the background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 0==0+0 at the owned zero-dims stamps —
    // 0==0+0 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record —
    // 1==0+1 in chrome with the background record failed at
    // img 5 beside the failed owned record — 1==1+0 in
    // chrome with the background record adopted not-failed
    // at img 5).
    // Until op 336 a host auditing background resources
    // could count the unfailed background records at both
    // dims with an identity (op 324 — the same stamp counts
    // 1 there while counting 1 here at the adopted stamps),
    // count the failed background records at both dims with
    // an identity (op 330 — the same stamp counts 1 there
    // while counting 1 here at the failed stamps), count
    // the background records at both dims without the
    // img_id split (op 306 — the same stamp counts 1 there
    // while counting 0 here at the img_id-0 stamps), count
    // the owned records at both dims with an identity (op
    // 327 — the same stamps count 0 here), and read one
    // record's raw `img_id`/`dom_dense` words (ops 112/118 —
    // the per-record parents) yet never how many BACKGROUND
    // records stand at ADOPTED AT BOTH DIMS in the document
    // without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 336 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch214.py): a fresh background record
    // counts 0 here (page 0 / chrome 0 at load, behind zero
    // dims), an owned record never counts here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never counts here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record counts here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 336 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-336 keep exact semantics (op 336 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 336 { return background_id_both_image_count(eng); }
// Background-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 215, #206):
    // the per-document background adopted both-gated natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 337 sums nat_w*nat_h*4 over
    // records with `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The natural-bytes twin of
    // `background_id_both_image_count` op 336 (batch 214, #206)
    // on the charge, exactly as
    // `background_both_natural_image_bytes` op 307 twins
    // `background_both_image_count` op 306 (batch 184) on the
    // charge and this sum twins op 307 on the img_id term —
    // the natural-bytes twin of op 336. This sum twins op 325
    // and op 331 on the failed gate. This sum partitions
    // op 307's img_id slice with op 325 and op 331 on every
    // stamp (pinned 0==0+0 fresh, 0==0+0 at the owned adopted
    // stamp, 0==0+0 with the owned record itself stamp-failed
    // at img 9, 0==0+0 with the background record failed at
    // img 0 — the img_id gate drops it here while op 307 still
    // weighs it at 36 and op 313 weighs it at 36 — 36==36+0
    // with the background record adopted not-failed at img 77
    // — 0==0+0 with the background record adopted not-failed
    // at img 0 — the img_id gate drops it here while op 322
    // still weighs it at 36 — 36==0+36 with the background
    // record failed at img 77 — 0==0+0 with the background
    // record failed at img 0 again — 0==0+0 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 0==0+0 at the owned zero-dims stamps —
    // 0==0+0 with the second owned record stamp-failed at
    // img 7 beside the surviving failed owned record —
    // 72==0+72 in chrome with the background record failed at
    // img 5 beside the failed owned record — 72==72+0 in
    // chrome with the background record adopted not-failed at
    // img 5).
    // Until op 337 a host auditing background resources
    // could weigh the unfailed background records at both
    // dims with an identity (op 325 — the same stamp weighs
    // 36 there while weighing 36 here at the adopted stamps),
    // weigh the failed background records at both dims with
    // an identity (op 331 — the same stamp weighs 36 there
    // while weighing 36 here at the failed stamps), weigh
    // the background records at both dims without the
    // img_id split (op 307 — the same stamp weighs 36 there
    // while weighing 0 here at the img_id-0 stamps), weigh
    // the owned records at both dims with an identity (op
    // 328 — the same stamps weigh 0 here), count the
    // background records at both dims with an identity
    // (op 336 — the same stamps count 1 here while weighing
    // 36), and read one record's raw
    // `nat_w`/`nat_h`/`img_id`/`dom_dense` words (ops
    // 113/114/112/118 — the per-record parents) yet never how
    // many NATURAL BYTES the BACKGROUND records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/113/114/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 337 sums nat_w*nat_h*4 over the records
    // whose `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch215.py): a fresh background record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), an owned record never weighs here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never weighs here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record weighs here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 337 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-337 keep exact semantics (op 337 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 337 { return background_id_both_natural_image_bytes(eng); }
// Background-image IMG_ID+BOTH-GATED DECODED BYTES (batch 216, #206):
    // the per-document background adopted both-gated decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 338 sums dec_w*dec_h*4 over
    // records with `dom_dense == NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the ownerless resources behind the both
    // gate that the host has adopted with an identity —
    // with NO failed term. The decoded-bytes twin of
    // `background_id_both_natural_image_bytes` op 337 (batch
    // 215, #206) on the charge, exactly as
    // `background_both_decoded_image_bytes` op 308 twins
    // `background_both_natural_image_bytes` op 307 (batch 185)
    // on the charge and this sum twins op 308 on the img_id
    // term — the decoded-bytes twin of op 337. This sum twins
    // op 326 and op 332 on the failed gate. This sum partitions
    // op 308's img_id slice with op 326 and op 332 on every
    // stamp (pinned 0==0+0 fresh, 0==0+0 at the owned adopted
    // stamp, 0==0+0 with the owned record itself stamp-failed
    // at img 9, 0==0+0 with the background record failed at
    // img 0 — the img_id gate drops it here while op 308 still
    // weighs it at 24 and op 314 weighs it at 24 — 24==24+0
    // with the background record adopted not-failed at img 77
    // — 0==0+0 with the background record adopted not-failed
    // at img 0 — the img_id gate drops it here while op 323
    // still weighs it at 24 — 24==0+24 with the background
    // record failed at img 77 — 0==0+0 with the background
    // record failed at img 0 again — 0==0+0 with the background
    // record at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 —
    // 0==0+0 at the owned zero-dims stamps — 0==0+0 with the
    // second owned record stamp-failed at img 7 beside the
    // surviving failed owned record — 8==0+8 in chrome with
    // the background record failed at img 5 beside the failed
    // owned record — 8==8+0 in chrome with the background
    // record adopted not-failed at img 5).
    // Until op 338 a host auditing background resources
    // could weigh the unfailed background records at both
    // dims with an identity (op 326 — the same stamp weighs
    // 24 there while weighing 24 here at the adopted stamps),
    // weigh the failed background records at both dims with
    // an identity (op 332 — the same stamp weighs 24 there
    // while weighing 24 here at the failed stamps), weigh
    // the background records at both dims without the
    // img_id split (op 308 — the same stamp weighs 24 there
    // while weighing 0 here at the img_id-0 stamps), weigh
    // the owned records at both dims with an identity (op
    // 329 — the same stamps weigh 0 here), weigh the natural
    // bytes at both dims with an identity (op 337 — the same
    // stamps weigh 36 there while weighing 24 here), and read
    // one record's raw
    // `dec_w`/`dec_h`/`img_id`/`dom_dense` words (ops
    // 115/116/112/118 — the per-record parents) yet never how
    // many DECODED BYTES the BACKGROUND records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/115/116/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 338 sums dec_w*dec_h*4 over the records
    // whose `dom_dense` word op 118 reports as NONE_U32, whose
    // `img_id` word op 112 reports as nonzero, and whose
    // nat/dec words ops 113/114/115/116 report as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch216-decoded.py): a fresh background
    // record weighs 0 here (page 0 / chrome 0 at load, behind
    // zero dims), an owned record never weighs here (the owner
    // gate — pinned at the owned stamps below), a background
    // record at img_id 0 never weighs here (the img_id gate
    // — pinned at the img_id-0 stamps below), and a
    // background record weighs here only while its img_id
    // AND both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 338 in the stamped document only when the
    // restamped record stands background, adopted, and at
    // both dims; `dom_reset` clears `images` outright, so
    // a closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-338 keep exact semantics (op 338 keeps its decoded
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 338 { return background_id_both_decoded_image_bytes(eng); }
// Owned-image IMG_ID+BOTH-GATED COUNT (batch 217, #206):
    // the per-document owned adopted both-gated count,
    // keyed by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 339 counts records with
    // `dom_dense != NONE_U32` AND `img_id != 0` AND
    // `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
    // `dec_h != 0` — the `<img>`-owned resources behind the
    // both gate that the host has adopted with an identity
    // — with NO failed term. The plain-count twin of
    // `unfailed_owned_id_both_image_count` op 327 (batch
    // 205, #206) on the failed gate and of
    // `failed_owned_id_both_image_count` op 333 (batch
    // 211, #206) on the failed gate, exactly as
    // `owned_both_image_count` op 309 (batch 187) twins
    // `unfailed_owned_both_image_count` op 318 (batch 196)
    // and `failed_owned_both_image_count` op 315 (batch
    // 193) on the failed gate, opening the plain owned
    // img_id+both family on the both gate (count op 339;
    // natural and decoded charges follow; the owned mirror
    // of the plain background family 336/337/338). This
    // count twins op 327 and op 333 on the failed gate.
    // This count partitions op 309's img_id slice with op
    // 327 and op 333 on every stamp (pinned 0==0+0 fresh,
    // 1==1+0 at the owned adopted stamp, 2==1+1 with the
    // owned record itself stamp-failed at img 9, 2==1+1
    // with the background record failed at img 0 — the
    // owner gate drops it here while op 330 still holds at
    // 0 and op 312 counts it — 2==1+1 with the background
    // record adopted not-failed at img 77 — the owner gate
    // holds it out here while op 324 counts 1 — 2==1+1 with
    // the background record adopted not-failed at img 0 —
    // 2==1+1 with the background record failed at img 77 —
    // 2==1+1 with the background record failed at img 0
    // again — 2==1+1 with the background record at dec_w 0
    // / dec_h 0 / nat_w 0 / nat_h 0 — 1==0+1 at the owned
    // zero-dims stamps beside the surviving failed owned
    // record — 2==1+1 at the owned restored stamps —
    // 2==0+2 with the second owned record stamp-failed at
    // img 7 — 1==0+1 with that record re-stamped failed at
    // img_id 0 — the img_id gate drops it here while op
    // 309 still counts 2 — 1==0+1 in chrome with the failed
    // owned record beside the background record failed at
    // img 5 — 1==0+1 in chrome with the background record
    // adopted not-failed at img 5).
    // Until op 339 a host auditing owned resources could
    // count the unfailed owned records at both dims with
    // an identity (op 327 — the same stamps count 1 there
    // while counting 1 here at the adopted stamps), count
    // the failed owned records at both dims with an
    // identity (op 333 — the same stamps count 1 there
    // while the plain count holds at 2 at the failed-owned
    // stamps), count the owned records at both dims
    // without the img_id split (op 309 — the same stamp
    // counts 2 there while counting 1 here at the
    // img_id-0 stamp), count the background records at
    // both dims with an identity (op 336 — the same stamps
    // count 0 here), and read one record's raw
    // `img_id`/`dom_dense` words (ops 112/118 — the
    // per-record parents) yet never how many OWNED records
    // stand at ADOPTED AT BOTH DIMS in the document without
    // an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 339 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32,
    // whose `img_id` word op 112 reports as nonzero, and
    // whose nat/dec words ops 113/114/115/116 report as
    // nonzero; values derived from probe-batch211.c/.log
    // per-record words, derive-batch217-count.py): a fresh
    // owned record counts 0 here (page 0 / chrome 0 at load,
    // behind zero dims), a background record never counts
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // counts here (the img_id gate — pinned at the
    // img_id-0 stamp below), and an owned record counts
    // here only while its img_id AND both dims all stand,
    // failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 339 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-339 keep exact semantics (op 339 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 339 { return owned_id_both_image_count(eng); }
// Owned-image IMG_ID+BOTH-GATED NATURAL BYTES (batch 218, #206):
    // the per-document owned adopted both-gated natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 340 sums
    // nat_w*nat_h*4 over records with `dom_dense !=
    // NONE_U32` AND `img_id != 0` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned resources behind the both gate that the
    // host has adopted with an identity — with NO failed
    // term. The natural-bytes twin of
    // `owned_id_both_image_count` op 339 (batch 217, #206)
    // on the charge, exactly as
    // `owned_both_natural_image_bytes` op 310 (batch 188)
    // twins `owned_both_image_count` op 309 (batch 187) on
    // the charge and this sum twins op 310 on the img_id
    // term — the natural-bytes twin of op 339. This sum
    // twins op 328 and op 334 on the failed gate. This sum
    // partitions op 310's img_id slice with op 328 and op
    // 334 on every stamp (pinned 0==0+0 fresh, 800==800+0
    // at the owned adopted stamp, 900==800+100 with the
    // owned record itself stamp-failed at img 9,
    // 900==800+100 with the background record failed at
    // img 0 — the owner gate drops it here while op 330
    // still holds at 0 and op 313 weighs it at 36 —
    // 900==800+100 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 325 weighs it at 36 — 900==800+100 with
    // the background record adopted not-failed at img 0 —
    // 900==800+100 with the background record failed at
    // img 77 — 900==800+100 with the background record
    // failed at img 0 again — 900==800+100 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 100==0+100 at the owned zero-dims stamps
    // beside the surviving failed owned record —
    // 900==800+100 at the owned restored stamps —
    // 900==0+900 with the second owned record stamp-failed
    // at img 7 — 100==0+100 with that record re-stamped
    // failed at img_id 0 — the img_id gate drops it here
    // while op 310 still weighs 900 — 64==0+64 in chrome
    // with the failed owned record beside the background
    // record failed at img 5 — 64==0+64 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 340 a host auditing owned resources could
    // weigh the unfailed owned records at both dims by
    // natural bytes with an identity (op 328 — the same
    // stamps weigh 800 there while weighing 800 here at the
    // adopted stamps), weigh the failed owned records at
    // both dims by natural bytes with an identity (op 334 —
    // the same stamps weigh 100 there while the plain sum
    // holds at 900 at the failed-owned stamps), weigh the
    // owned records at both dims by natural bytes without
    // the img_id split (op 310 — the same stamp weighs 900
    // there while weighing 100 here at the img_id-0 stamp),
    // weigh the background records at both dims by natural
    // bytes with an identity (op 337 — the same stamps
    // weigh 0 here), count the owned records at both dims
    // with an identity (op 339 — the same stamps count 2
    // here while weighing 900), and read one record's raw
    // `nat_w`/`nat_h`/`img_id`/`dom_dense` words (ops
    // 113/114/112/118 — the per-record parents) yet never
    // how many NATURAL BYTES the OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/113/114/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 340 sums nat_w*nat_h*4 over the
    // records whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch218-natural.py): a fresh owned record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), a background record never weighs here (the
    // owner gate — pinned at the background stamps below),
    // an owned record at img_id 0 never weighs here (the
    // img_id gate — pinned at the img_id-0 stamp below), and
    // an owned record weighs here only while its img_id AND
    // both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 340 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-340 keep exact semantics (op 340 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 340 { return owned_id_both_natural_image_bytes(eng); }
// Owned-image IMG_ID+BOTH-GATED DECODED BYTES (batch 219, #206):
    // the per-document owned adopted both-gated decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 341 sums
    // dec_w*dec_h*4 over records with `dom_dense !=
    // NONE_U32` AND `img_id != 0` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned resources behind the both gate that the
    // host has adopted with an identity — with NO failed
    // term. The decoded-bytes twin of
    // `owned_id_both_natural_image_bytes` op 340 (batch
    // 218, #206) on the charge, exactly as
    // `owned_both_decoded_image_bytes` op 311 (batch 189)
    // twins `owned_both_natural_image_bytes` op 310 (batch
    // 188) on the charge and this sum twins op 311 on the
    // img_id term — the decoded-bytes twin of op 340,
    // completing the plain owned img_id+both family (339
    // count / 340 natural / this decoded sum; the owned
    // mirror of the plain background family 336/337/338).
    // This sum twins op 329 and op 335 on the failed gate.
    // This sum partitions op 311's img_id slice with op 329
    // and op 335 on every stamp (pinned 0==0+0 fresh,
    // 160==160+0 at the owned adopted stamp, 244==160+84
    // with the owned record itself stamp-failed at img 9,
    // 244==160+84 with the background record failed at
    // img 0 — the owner gate drops it here while op 330
    // still holds at 0 and op 314 weighs it at 24 —
    // 244==160+84 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 326 weighs it at 24 — 244==160+84 with
    // the background record adopted not-failed at img 0 —
    // 244==160+84 with the background record failed at
    // img 77 — 244==160+84 with the background record
    // failed at img 0 again — 244==160+84 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 84==0+84 at the owned zero-dims stamps
    // beside the surviving failed owned record —
    // 244==160+84 at the owned restored stamps —
    // 244==0+244 with the second owned record stamp-failed
    // at img 7 — 84==0+84 with that record re-stamped
    // failed at img_id 0 — the img_id gate drops it here
    // while op 311 still weighs 244 — 48==0+48 in chrome
    // with the failed owned record beside the background
    // record failed at img 5 — 48==0+48 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 341 a host auditing owned resources could
    // weigh the unfailed owned records at both dims by
    // decoded bytes with an identity (op 329 — the same
    // stamps weigh 160 there while weighing 160 here at the
    // adopted stamps), weigh the failed owned records at
    // both dims by decoded bytes with an identity (op 335 —
    // the same stamps weigh 84 there while the plain sum
    // holds at 244 at the failed-owned stamps), weigh the
    // owned records at both dims by decoded bytes without
    // the img_id split (op 311 — the same stamp weighs 244
    // there while weighing 84 here at the img_id-0 stamp),
    // weigh the background records at both dims by decoded
    // bytes with an identity (op 338 — the same stamps
    // weigh 0 here), weigh the natural bytes at both dims
    // with an identity (op 340 — the same stamps weigh 900
    // there while weighing 244 here), and read one record's
    // raw `dec_w`/`dec_h`/`img_id`/`dom_dense` words (ops
    // 115/116/112/118 — the per-record parents) yet never
    // how many DECODED BYTES the OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/115/116/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 341 sums dec_w*dec_h*4 over the
    // records whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch219-decoded.py): a fresh owned record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), a background record never weighs here (the
    // owner gate — pinned at the background stamps below),
    // an owned record at img_id 0 never weighs here (the
    // img_id gate — pinned at the img_id-0 stamp below), and
    // an owned record weighs here only while its img_id AND
    // both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 341 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-340 keep exact semantics (op 340 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 341 { return owned_id_both_decoded_image_bytes(eng); }
// Owned-image IMG_ID-GATED COUNT (batch 220, #206):
    // the per-document owned adopted count, keyed by
    // nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 342 counts records with
    // `dom_dense != NONE_U32` AND `img_id != 0` — the
    // `<img>`-owned resources the host has adopted with an
    // identity — with NO failed term and NO nat/dec terms.
    // The count twin of `owned_id_both_image_count` op 339
    // (batch 217, #206) on the dims gate, exactly as
    // `id_image_count` op 243 (batch 121) twins
    // `id_natural_image_count` op 285 (batch 163) on the
    // charge and this count twins op 243 on the owner term
    // — the plain owned img_id-gated family count. This
    // count partitions op 243's owned slice with its
    // background complement on every stamp (pinned 0 fresh,
    // 1 at the owned adopted stamp, 2 with the owned record
    // itself stamp-failed at img 9, 2 with the background
    // record failed at img 0 — the owner gate drops it here
    // while op 306 still counts it and op 314 weighs it at
    // 24 — 2+1==3 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 324 counts it — 2 with the background
    // record adopted at img 0 and failed at img 77 — 2 at
    // every zero-dims stamp — the dims gate drops nothing
    // here while op 339 falls to 1 — 2 with the second
    // owned record stamp-failed at img 7 — 1 with that
    // record re-stamped failed at img_id 0 — the img_id
    // gate drops it here while op 309 still counts 2 — 1
    // in chrome with the failed owned record beside the
    // background record failed at img 5 — 1 in chrome with
    // the background record adopted not-failed at img 5).
    // Until op 342 a host auditing owned resources could
    // count the owned records at both dims with an identity
    // (op 339 — the same zero-dims stamps count 1 there
    // while counting 2 here), count the owned records with
    // no identity split (op 291 — the same img_id-0 stamp
    // counts 2 there while counting 1 here), count every
    // record with an identity (op 243 — the same
    // background-adopted stamps count 3 there while
    // counting 2 here), count the background records at
    // both dims (op 306 — the same bg dec_w-0 stamp falls
    // to 0 there while holding at 2 here), weigh the owned
    // records at both dims by natural bytes with an
    // identity (op 340 — the same stamps weigh 900 there
    // while counting 2 here), and read one record's raw
    // `img_id`/`dom_dense` words (ops 112/118 — the
    // per-record parents) yet never how many OWNED records
    // stand ADOPTED in the document without an
    // op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 342 counts the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch220-count.py): a fresh owned
    // record counts 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never counts
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // counts here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record counts here only
    // while its img_id stands, whatever its dims, failed
    // or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 342 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-341 keep exact semantics (op 341 keeps its
    // decoded bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 342 { return owned_id_image_count(eng); }
// Owned-image IMG_ID-GATED NATURAL BYTES (batch 221, #206):
    // the per-document owned adopted natural charge, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 343 charges nat_w*nat_h*4
    // over records with `dom_dense != NONE_U32` AND
    // `img_id != 0` — the `<img>`-owned resources the host
    // has adopted with an identity — with NO failed term
    // and NO nat/dec terms. The natural-bytes twin of
    // `owned_id_image_count` op 342 (batch 220, #206) on
    // the charge, exactly as `id_natural_image_bytes`
    // op 244 (batch 122) twins `id_image_count` op 243
    // (batch 121) on the charge and this sum twins op 244
    // on the owner term. This sum partitions op 244's
    // owned slice with its background complement on every
    // stamp (pinned 0 fresh, 800 at the owned adopted
    // stamp, 900 with the owned record itself stamp-failed
    // at img 9, 900 with the background record failed at
    // img 0 — the owner gate drops it here while op 307
    // still weighs it at 36 — 900+36==936 with the
    // background record adopted not-failed at img 77 — the
    // owner gate holds it out here while op 325 weighs it
    // at 36 — 900 with the background record adopted at
    // img 0 and failed at img 77 — 900 at every dec-zero
    // stamp — the dims gate drops nothing here while op 340
    // falls to 100 — 100 at the owned nat_w-0 stamp — the
    // nat charge rides the product — 800 at the owned
    // nat_h-0 stamps of the failed record — 900 with the
    // second owned record stamp-failed at img 7 — 100 with
    // that record re-stamped failed at img_id 0 — the
    // img_id gate drops it here while op 292 still weighs
    // 900 — 64 in chrome with the failed owned record
    // beside the background record failed at img 5 — 64 in
    // chrome with the background record adopted not-failed
    // at img 5).
    // Until op 343 a host auditing owned resources could
    // count the owned records with an identity (op 342 —
    // the same nat-zero stamps count 2 there while weighing
    // 100 here), weigh the owned records at both dims with
    // an identity (op 340 — the same dec-zero stamps weigh
    // 100 there while weighing 900 here), weigh every
    // record with an identity (op 244 — the same
    // background-adopted stamps weigh 936 there while
    // weighing 900 here), weigh the owned records with no
    // identity split (op 292 — the same img_id-0 stamp
    // weighs 900 there while weighing 100 here), weigh the
    // background records (op 289 — the same bg stamps weigh
    // 36 there while weighing 900 here), and read one
    // record's raw `img_id`/`nat_w`/`nat_h`/`dom_dense`
    // words (ops 112/113/114/118 — the per-record parents)
    // yet never how many natural bytes the OWNED adopted
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 343 charges the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch221-natural.py): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never weighs
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // weighs here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record weighs here only
    // while its img_id stands, whatever its dec dims,
    // failed or not (a zero natural dim charges a zero
    // term — the product rides the charge, not the gate).
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 343 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-342 keep exact semantics (op 342 keeps its
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 343 { return owned_id_natural_image_bytes(eng); }
// Owned-image IMG_ID-GATED DECODED BYTES (batch 222, #206):
    // the per-document owned adopted decoded charge, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 344 charges dec_w*dec_h*4
    // over records with `dom_dense != NONE_U32` AND
    // `img_id != 0` — the `<img>`-owned resources the host
    // has adopted with an identity — with NO failed term
    // and NO nat/dec terms. The decoded-bytes twin of
    // `owned_id_natural_image_bytes` op 343 (batch 221,
    // #206) on the charge, exactly as
    // `id_decoded_image_bytes` op 245 (batch 123) twins
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // charge and this sum twins op 245 on the owner term.
    // This sum partitions op 245's owned slice with its
    // background complement on every stamp (pinned 0 fresh,
    // 160 at the owned adopted stamp, 244 with the owned
    // record itself stamp-failed at img 9, 244 with the
    // background record failed at img 0 — the owner gate
    // drops it here while op 314 still weighs it at 24 —
    // 244+24==268 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 326 weighs it at 24 — 244 with the
    // background record adopted at img 0 and failed at
    // img 77 — 84 at every owned dec-zero stamp — the dec
    // charge rides the product — 244 at every owned nat-zero
    // stamp — no nat dims term here while op 343 falls to
    // 100 — 244 with the second owned record stamp-failed
    // at img 7 — 84 with that record re-stamped failed at
    // img_id 0 — the img_id gate drops it here while op 293
    // still weighs 244 — 48 in chrome with the failed owned
    // record beside the background record failed at img 5 —
    // 48 in chrome with the background record adopted
    // not-failed at img 5).
    // Until op 344 a host auditing owned resources could
    // weigh the owned records by natural bytes with an
    // identity (op 343 — the same nat-zero stamps weigh 100
    // there while weighing 244 here), weigh the owned
    // records at both dims with an identity (op 341 — the
    // same dec-zero stamps weigh 84 there by the gate while
    // weighing 84 here by the product), weigh every record
    // with an identity (op 245 — the same
    // background-adopted stamps weigh 268 there while
    // weighing 244 here), weigh the owned records with no
    // identity split (op 293 — the same img_id-0 stamp
    // weighs 244 there while weighing 84 here), weigh the
    // background records (op 290 — the same bg stamps weigh
    // 24 there while weighing 244 here), and read one
    // record's raw `img_id`/`dec_w`/`dec_h`/`dom_dense`
    // words (ops 112/115/116/118 — the per-record parents)
    // yet never how many decoded bytes the OWNED adopted
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 344 charges the records whose
    // `dom_dense` word op 118 reports as not NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch222-decoded.py): a fresh owned
    // record weighs 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), a background record never weighs
    // here (the owner gate — pinned at the background
    // stamps below), an owned record at img_id 0 never
    // weighs here (the img_id gate — pinned at the img_id-0
    // stamp below), and an owned record weighs here only
    // while its img_id stands, whatever its nat dims,
    // failed or not (a zero decoded dim charges a zero
    // term — the product rides the charge, not the gate).
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 344 in the stamped document only when the
    // restamped record stands owned and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the owned records in
    // that document.
    // Ops 0-343 keep exact semantics (op 343 keeps its
    // natural bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 344 { return owned_id_decoded_image_bytes(eng); }
// Background-image IMG_ID-GATED COUNT (batch 223, #206):
    // the per-document background adopted count, keyed
    // by nothing (arg1/arg2/arg_bytes unused — the
    // op-92/op-190 precedent). Op 345 counts records with
    // `dom_dense == NONE_U32` AND `img_id != 0` — the
    // CSS background-image resources the host has adopted
    // with an identity — with NO failed term and NO
    // nat/dec terms. The count twin of
    // `background_id_both_image_count` op 336 (batch 214,
    // #206) on the dims gate, exactly as `id_image_count`
    // op 243 (batch 121) twins `id_natural_image_count`
    // op 285 (batch 163) on the charge and this count
    // twins op 243 on the owner term. This count partitions
    // op 243's background slice with its owned complement
    // on every stamp (pinned 0 fresh, 0 at the owned
    // adopted stamp, 0 with the owned record itself
    // stamp-failed at img 9, 0 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 306 still counts it — 1==1+0 with the
    // background record adopted not-failed at img 77 — the
    // failed word drops it from the failed scan while
    // op 324 counts it — 0 with the background record
    // adopted at img 0 — the img_id gate drops it here
    // while op 306 still counts it — 1==0+1 with the
    // background record failed at img 77 — 0 at every bg
    // zero-dims stamp — the bg stamps there all stand at
    // img_id 0 — 0 at the owned zero-dims stamps — 0 with
    // the second owned record stamp-failed at img 7 — 0
    // with that record re-stamped failed at img_id 0 —
    // 1==0+1 in chrome with the failed owned record beside
    // the background record failed at img 5 — 1==1+0 in
    // chrome with the background record adopted at img 5).
    // Until op 345 a host auditing background resources
    // could count the background records at both dims with
    // an identity (op 336 — the same zero-dims stamps hold
    // at 1 here while falling to 0 there), count every
    // record with an identity (op 243 — the same
    // owned-adopted stamps count 1 there while counting 0
    // here), count the background records with no identity
    // split (op 288 — the same bg-img0 stamps count 1 there
    // while counting 0 here), count the owned records
    // with an identity (op 342 — the same owned stamps
    // count 2 there while counting 0 here), and read one
    // record's raw `img_id`/`dom_dense` words (ops
    // 112/118 — the per-record parents) yet never how many
    // background records stand adopted without an
    // op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 345 counts the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch223-count.py): a fresh background
    // record counts 0 here (page 0 / chrome 0 at load,
    // behind img_id 0), an owned record never counts here
    // (the owner gate — pinned at the owned stamps below),
    // a background record at img_id 0 never counts here
    // (the img_id gate — pinned at the img_id-0 stamps
    // below), and a background record counts here only
    // while its img_id stands, whatever its nat/dec dims,
    // failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 345 in the stamped document only when the
    // restamped record stands background and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records
    // in that document.
    // Ops 0-344 keep exact semantics (op 344 keeps its
    // decoded bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 345 { return background_id_image_count(eng); }
// Background-image IMG_ID-GATED NATURAL BYTES (batch 224,
    // #206): the per-document background adopted natural
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 346 charges
    // nat_w*nat_h*4 over records with `dom_dense ==
    // NONE_U32` AND `img_id != 0` — the CSS background-image
    // resources the host has adopted with an identity —
    // with NO failed term and NO nat/dec terms. The
    // natural-bytes twin of `background_id_image_count`
    // op 345 (batch 223, #206) on the charge, exactly as
    // `id_natural_image_bytes` op 244 (batch 122) twins
    // `id_image_count` op 243 (batch 121) on the charge and
    // this sum twins op 244 on the owner term. This sum
    // partitions op 244's background slice with its owned
    // complement on every stamp (pinned 0 fresh, 0 at the
    // owned adopted stamp, 0 with the owned record itself
    // stamp-failed at img 9, 0 with the background record
    // failed at img 0 — the img_id gate drops it here
    // while op 289 still weighs it at 36 — 36==36+0 with
    // the background record adopted not-failed at img 77 —
    // the failed word drops it from the failed scan while
    // op 325 weighs it at 36 — 0 with the background record
    // adopted at img 0 — the img_id gate drops it here
    // while op 289 still weighs it at 36 — 36==0+36 with
    // the background record failed at img 77 — 0 at every
    // bg zero-dims stamp — the bg stamps there all stand
    // at img_id 0 — 0 at the owned zero-dims stamps — 0
    // with the second owned record stamp-failed at img 7 —
    // 0 with that record re-stamped failed at img_id 0 —
    // 72==0+72 in chrome with the failed owned record
    // beside the background record failed at img 5 —
    // 72==72+0 in chrome with the background record adopted
    // at img 5).
    // Until op 346 a host auditing background resources
    // could weigh the background records at both dims with
    // an identity (op 337 — the same dec-zero stamps hold
    // at 36 here while falling to 0 there), count the
    // background records with an identity (op 345 — the
    // same nat-zero stamps count 1 there while charging 0
    // here), weigh every record with an identity (op 244 —
    // the same owned-adopted stamps weigh 800 there while
    // weighing 0 here), weigh the background records with
    // no identity split (op 289 — the same bg-img0 stamps
    // weigh 36 there while weighing 0 here), weigh the
    // owned records with an identity (op 343 — the same
    // owned stamps weigh 900 there while weighing 0 here),
    // and read one record's raw `img_id`/`dom_dense` words
    // (ops 112/118 — the per-record parents) yet never how
    // many natural bytes the adopted background records
    // stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 346 charges the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch224-natural.py): a fresh
    // background record charges 0 here (page 0 / chrome 0
    // at load, behind img_id 0), an owned record never
    // charges here (the owner gate — pinned at the owned
    // stamps below), a background record at img_id 0 never
    // charges here (the img_id gate — pinned at the
    // img_id-0 stamps below), and a background record
    // charges here its nat_w*nat_h*4 only while its img_id
    // stands, whatever its dec dims, failed or not (a
    // nat-zero stamp charges a zero term here).
    // Lifecycle (probe-verified via probe-batch211): a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 346 in the stamped document only when
    // the restamped record stands background and adopted;
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 (with op 118 answering 0 at
    // the at-length index, never NONE_U32) and only an
    // explicit reload re-registers the background records
    // in that document.
    // Ops 0-345 keep exact semantics (op 345 keeps its
    // count — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 346 { return background_id_natural_image_bytes(eng); }
// Background-image IMG_ID-GATED DECODED BYTES (batch 225,
    // #206): the per-document background adopted decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 347 charges
    // dec_w*dec_h*4 over records with `dom_dense ==
    // NONE_U32` AND `img_id != 0` — the CSS background-image
    // resources the host has adopted with an identity —
    // with NO failed term and NO nat/dec terms. The
    // decoded-bytes twin of
    // `background_id_natural_image_bytes` op 346 (batch
    // 224, #206) on the charge, exactly as
    // `id_decoded_image_bytes` op 245 (batch 123) twins
    // `id_natural_image_bytes` op 244 (batch 122) on the
    // charge and this sum twins op 245 on the owner term.
    // This sum completes the plain background img_id-gated
    // family (op 345 count / op 346 natural / op 347
    // decoded) and partitions op 245's background slice
    // with its owned complement on every stamp (pinned
    // 0 fresh, 0 at the owned adopted stamp, 0 with the
    // owned record itself stamp-failed at img 9, 0 with
    // the background record failed at img 0 — the img_id
    // gate drops it here while op 290 still weighs it at
    // 24 — 24==24+0 with the background record adopted
    // not-failed at img 77 — the failed word drops it
    // from the failed scan while op 326 weighs it at 24 —
    // 0 with the background record adopted at img 0 — the
    // img_id gate drops it here while op 290 still
    // weighs it at 24 — 24==0+24 with the background
    // record failed at img 77 — 0 at every bg zero-dims
    // stamp — the bg stamps there all stand at img_id 0 —
    // 0 at the owned zero-dims stamps — 0 with the second
    // owned record stamp-failed at img 7 — 0 with that
    // record re-stamped failed at img_id 0 — 8==0+8 in
    // chrome with the failed owned record beside the
    // background record failed at img 5 — 8==8+0 in
    // chrome with the background record adopted at img 5).
    // Until op 347 a host auditing background resources
    // could weigh the background records at both dims with
    // an identity (op 338 — the same nat-zero stamps hold
    // at 24 here while falling to 0 there), weigh the
    // background records natural bytes with an identity
    // (op 346 — the same dec-zero stamps hold at 36 there
    // while charging 0 here, and the same nat-zero stamps
    // fall to 0 there while holding 24 here), count the
    // background records with an identity (op 345 — the
    // same dec-zero stamps count 1 there while charging
    // 0 here), weigh every record with an identity
    // decoded (op 245 — the same owned-adopted stamps
    // weigh 160 there while weighing 0 here), weigh the
    // background records decoded with no identity split
    // (op 290 — the same bg-img0 stamps weigh 24 there
    // while weighing 0 here), weigh the owned records
    // with an identity decoded (op 344 — the same owned
    // stamps weigh 244 there while weighing 0 here), and
    // read one record's raw `img_id`/`dom_dense` words
    // (ops 112/118 — the per-record parents) yet never
    // how many decoded bytes the adopted background
    // records stand for without an op-112/118 scan.
    // The read is PURE (never a decode, restamp, format,
    // or dirty stamp — op 347 charges the records whose
    // `dom_dense` word op 118 reports as NONE_U32 and
    // whose `img_id` word op 112 reports as nonzero;
    // values derived from probe-batch211.c/.log per-record
    // words, derive-batch225-decoded.py): a fresh
    // background record charges 0 here (page 0 / chrome 0
    // at load, behind img_id 0), an owned record never
    // charges here (the owner gate — pinned at the owned
    // stamps below), a background record at img_id 0
    // never charges here (the img_id gate — pinned at the
    // img_id-0 stamps below), and a background record
    // charges here its dec_w*dec_h*4 only while its img_id
    // stands, whatever its nat dims, failed or not (a
    // dec-zero stamp charges a zero term here).
    // Lifecycle (probe-verified via probe-batch211): a
    // routed `hokka_image_set_meta_decoded` stamp (image
    // op 4) moves op 347 in the stamped document only
    // when the restamped record stands background and
    // adopted; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the
    // background records in that document.
    // Ops 0-346 keep exact semantics (op 346 keeps its
    // natural bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 347 { return background_id_decoded_image_bytes(eng); }
// Failed background-image IMG_ID-GATED COUNT (batch 226,
// #206): the per-document failed background count, keyed by
// nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
// precedent). Op 348 counts records with `dom_dense ==
// NONE_U32` AND `img_id != 0` AND failed — the CSS
// background-image resources the host has stamped failed
// with an identity — with NO nat/dec terms. The failed
// twin of `background_id_image_count` op 345 (batch 223,
// #206) on the failed term, exactly as
// `failed_background_id_both_image_count` op 330 (batch
// 208, #206) twins `unfailed_background_id_both_image_count`
// op 324 (batch 202, #206) on the failed term and this
// count twins op 345 on the failed term. This count
// partitions op 345's failed slice with its unfailed
// complement on every stamp (pinned 0 fresh, 0 at the
// owned adopted stamp, 0 with the owned record itself
// stamp-failed at img 9 — the owner gate drops it here
// while op 333 counts it — 0 with the background record
// failed at img 0 — the img_id gate drops it here while
// op 312 counts it — 1==1+0 with the background record
// adopted not-failed at img 77 — the failed word drops it
// here while op 324 counts it — 0 with the background
// record adopted at img 0 — the img_id gate drops it here
// while op 306 counts it — 1==0+1 with the background
// record failed at img 77 — 0 at every bg zero-dims stamp
// — the bg stamps there all stand at img_id 0 — 0 at the
// owned zero-dims stamps — 0 with the second owned record
// stamp-failed at img 7 — 0 with that record re-stamped
// failed at img_id 0 — 1==0+1 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 1==1+0 in chrome with the background record
// adopted at img 5).
// Until op 348 a host auditing failed background resources
// could count the failed background records at both dims
// with an identity (op 330 — the same zero-dims failed
// stamps count 1 here while falling to 0 there), count
// every background record with an identity (op 345 — the
// same adopted stamps count 1 there while counting 0
// here), count the failed background records at both dims
// without the identity split (op 312 — the same img_id-0
// stamps count 1 there while counting 0 here), count every
// background record (op 288 — the same img_id-0 stamps
// count 1 there while counting 0 here), and read one
// record's raw `img_id`/`failed`/`dom_dense` words
// (ops 112/117/118 — the per-record parents) yet never how
// many failed background records stand with an identity
// without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 348 counts the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch226-failedcount.py): a fresh background
// record counts 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), an owned record never counts
// here (the owner gate — pinned at the owned stamps
// below), a background record at img_id 0 never counts
// here (the img_id gate — pinned at the img_id-0 stamps
// below), an adopted background record never counts here
// (the failed gate — pinned 1==1+0 at the adopted stamps
// below), and a failed background record counts here at 1
// only while its img_id stands, whatever its nat/dec dims
// (a zero-dims failed stamp still counts here).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 348 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-347 keep exact semantics (op 347 keeps its decoded
// bytes — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 348 { return failed_background_id_image_count(eng); }
// Failed background-image IMG_ID-GATED NATURAL BYTES
// (batch 227, #206): the per-document failed background
// natural charge, keyed by nothing (arg1/arg2/arg_bytes
// unused — the op-92/op-190 precedent). Op 349 charges
// records with `dom_dense == NONE_U32` AND `img_id != 0`
// AND failed — the CSS background-image resources the host
// has stamped failed with an identity — at
// nat_w*nat_h*4, with NO dec term and NO dims gate. The
// natural-bytes twin of `failed_background_id_image_count`
// op 348 (batch 226, #206) on the charge, exactly as
// `background_id_natural_image_bytes` op 346 (batch 224)
// twins `background_id_image_count` op 345 (batch 223) on
// the charge and this charge twins op 346 on the failed
// term. This charge partitions op 346's failed slice with
// its unfailed complement on every stamp (pinned 0 fresh,
// 0 at the owned adopted stamp, 0 with the owned record
// itself stamp-failed at img 9 — the owner gate drops it
// here while op 334 charges it — 0 with the background
// record failed at img 0 — the img_id gate drops it here
// while op 313 charges it — 36==36+0 with the background
// record adopted not-failed at img 77 — the failed word
// drops it here while op 325 charges it — 0 with the
// background record adopted at img 0 — the img_id gate
// drops it here while op 289 charges it — 36==0+36 with
// the background record failed at img 77 — 0 at every bg
// zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 72==0+72 in
// chrome with the failed owned record beside the
// background record failed at img 5 — 72==72+0 in chrome
// with the background record adopted at img 5).
// Until op 349 a host auditing the natural bytes of failed
// background resources could charge the failed background
// records at both dims with an identity (op 331 — the same
// zero-dec-dims failed stamps charge 36 here while falling
// to 0 there), charge every background record with an
// identity (op 346 — the same adopted stamps charge 36
// there while charging 0 here), count the failed
// background records with an identity (op 348 — the same
// stamps count 1 there while charging 36 here), charge
// every background record (op 289 — the same img_id-0
// stamps charge 36 there while charging 0 here), and read
// one record's raw `img_id`/`failed`/`dom_dense` words
// (ops 112/117/118 — the per-record parents) yet never how
// many natural bytes failed background records stand with
// an identity without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 349 charges the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch227-failednat.py): a fresh background
// record charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), an owned record never charges
// here (the owner gate — pinned at the owned stamps
// below), a background record at img_id 0 never charges
// here (the img_id gate — pinned at the img_id-0 stamps
// below), an adopted background record never charges here
// (the failed gate — pinned 36==36+0 at the adopted stamps
// below), and a failed background record charges here at
// nat_w*nat_h*4 only while its img_id stands, whatever its
// dec dims (a zero-dec-dims failed stamp still charges
// here; a zero-nat-dim failed stamp charges 0 by the
// product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 349 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-348 keep exact semantics (op 348 keeps its count —
// pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 349 { return failed_background_id_natural_image_bytes(eng); }
// Failed background-image IMG_ID-GATED DECODED BYTES
// (batch 228, #206): the per-document failed background
// decoded charge, keyed by nothing (arg1/arg2/arg_bytes
// unused — the op-92/op-190 precedent). Op 350 charges
// records with `dom_dense == NONE_U32` AND `img_id != 0`
// AND failed — the CSS background-image resources the host
// has stamped failed with an identity — at
// dec_w*dec_h*4, with NO nat term and NO dims gate. The
// decoded-bytes twin of
// `failed_background_id_natural_image_bytes` op 349 (batch
// 227, #206) on the charge, exactly as
// `background_id_decoded_image_bytes` op 347 (batch 225)
// twins `background_id_natural_image_bytes` op 346 (batch
// 224) on the charge and this charge twins op 347 on the
// failed term. This charge partitions op 347's failed slice
// with its unfailed complement on every stamp (pinned 0
// fresh, 0 at the owned adopted stamp, 0 with the owned
// record itself stamp-failed at img 9 — the owner gate
// drops it here while op 335 charges it — 0 with the
// background record failed at img 0 — the img_id gate drops
// it here while op 314 charges it — 24==24+0 with the
// background record adopted not-failed at img 77 — the
// failed word drops it here while op 326 charges it — 0
// with the background record adopted at img 0 — the img_id
// gate drops it here while op 290 charges it — 24==0+24
// with the background record failed at img 77 — 0 at every
// bg zero-dims stamp — the bg stamps there all stand at
// img_id 0 — 0 at the owned zero-dims stamps — 0 with the
// second owned record stamp-failed at img 7 — 0 with that
// record re-stamped failed at img_id 0 — 8==0+8 in chrome
// with the failed owned record beside the background record
// failed at img 5 — 8==8+0 in chrome with the background
// record adopted at img 5).
// Until op 350 a host auditing the decoded bytes of failed
// background resources could charge the failed background
// records at both dims with an identity (op 332 — the same
// zero-nat-dims failed stamps charge 24 here while falling
// to 0 there), charge every background record with an
// identity (op 347 — the same adopted stamps charge 24
// there while charging 0 here), charge the failed
// background records' natural bytes with an identity (op
// 349 — the same stamps charge 36 there while charging 24
// here), charge every background record (op 290 — the same
// img_id-0 stamps charge 24 there while charging 0 here),
// and read one record's raw `img_id`/`failed`/`dom_dense`
// words (ops 112/117/118 — the per-record parents) yet
// never how many decoded bytes failed background records
// stand with an identity without an op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 350 charges the records whose
// `dom_dense` word op 118 reports as NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch228-faileddec.py): a fresh background record
// charges 0 here (page 0 / chrome 0 at load, behind img_id
// 0 and not failed), an owned record never charges here
// (the owner gate — pinned at the owned stamps below), a
// background record at img_id 0 never charges here (the
// img_id gate — pinned at the img_id-0 stamps below), an
// adopted background record never charges here (the failed
// gate — pinned 24==24+0 at the adopted stamps below), and
// a failed background record charges here at dec_w*dec_h*4
// only while its img_id stands, whatever its nat dims (a
// zero-nat-dims failed stamp still charges here; a
// zero-dec-dim failed stamp charges 0 by the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 350 in the stamped document only when the restamped
// record stands background, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the background records in that
// document.
// Ops 0-349 keep exact semantics (op 349 keeps its natural
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 350 { return failed_background_id_decoded_image_bytes(eng); }
// Op 351 counts records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — with NO
// dims term. The failed twin of `owned_id_image_count`
// op 342 (batch 220, #206) on the failed term, exactly as
// `failed_background_id_image_count` op 348 (batch 226)
// twins `background_id_image_count` op 345 (batch 223)
// on the failed term and this count twins op 342 on the
// failed term. This count partitions op 342's failed
// slice with its unfailed complement on every stamp
// (pinned 0==0+0 fresh, 1==1+0 at the owned adopted
// stamp, 2==1+1 with the owned record itself stamp-failed
// at img 9, 2==1+1 with the background record failed at
// img 0 — the owner gate drops the background record
// here while op 312 counts it — 2==1+1 with the
// background record adopted at img 77, 2==1+1 with the
// background record failed at img 77, 2==0+2 with the
// owned idx0 record itself stamp-failed at dec_w 0 /
// nat_w 0 beside the surviving failed owned record,
// 1==0+1 with that record re-stamped failed at img_id 0
// while op 309 still counts 2, 1==0+1 in chrome with the
// failed owned record beside the background record
// failed/adopted at img 5).
// Until op 351 a host auditing failed owned resources
// could count the failed owned records at both dims with
// an identity (op 333 — the same zero-dims failed stamps
// count 2 here while falling to 1 there), count every
// owned record with an identity (op 342 — the same
// adopted stamps count there while counting 0 here),
// count the failed background records with an identity
// (op 348 — the same bg stamps count there while counting
// here at the owned stamps), count every owned record
// (op 291 — the same img_id-0 stamps count 2 there while
// counting 1 here), and read one record's raw
// `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
// the per-record parents) yet never how many failed
// owned records stand with an identity without an
// op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 351 counts the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, and whose
// `failed` word op 117 reports as set; values derived
// from probe-batch211.c/.log per-record words,
// derive-batch229-failedowncount.py): a fresh owned record
// counts 0 here (page 0 / chrome 0 at load, behind img_id
// 0 and not failed), a background record never counts
// here (the owner gate — pinned at the background stamps
// below), an owned record at img_id 0 never counts here
// (the img_id gate — pinned at the img_id-0 stamp below),
// an adopted owned record never counts here (the failed
// gate — pinned 1==1+0 at the adopted stamp below), and a
// failed owned record counts here whatever its dims (a
// zero-dims failed stamp still counts here).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 351 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-350 keep exact semantics (op 350 keeps its decoded
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 351 { return failed_owned_id_image_count(eng); }
// Op 352 charges records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — at
// nat_w*nat_h*4, with NO dec term and NO dims gate. The
// natural-bytes twin of `failed_owned_id_image_count`
// op 351 (batch 229, #206) on the charge, exactly as
// `owned_id_natural_image_bytes` op 343 (batch 221)
// twins `owned_id_image_count` op 342 (batch 220) on
// the charge and this charge twins op 343 on the failed
// term. This charge partitions op 343's failed slice
// with its unfailed complement on every stamp (pinned
// 0==0+0 fresh, 800==800+0 at the owned adopted stamp,
// 900==800+100 with the owned record itself stamp-failed
// at img 9, 900==800+100 with the background record
// failed at img 0 — the owner gate drops the background
// record here while op 313 charges it — 900==800+100 with
// the background record adopted at img 77, 900==800+100
// with the background record failed at img 77,
// 900==0+900 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record, 100==0+100 with that record re-stamped
// failed at img_id 0 while op 292 still charges 900,
// 64==0+64 in chrome with the failed owned record beside
// the background record failed/adopted at img 5).
// Until op 352 a host auditing failed owned resources
// could charge the failed owned records at both dims
// with an identity (op 334 — the same zero-dims failed
// stamps charge 900 here while falling to 100 there),
// charge every owned record with an identity (op 343 —
// the same adopted stamps charge there while charging 0
// here), charge the failed background records with an
// identity (op 349 — the same bg stamps charge there
// while charging here at the owned stamps), charge every
// owned record (op 292 — the same img_id-0 stamps charge
// 900 there while charging 100 here), count the failed
// owned records with an identity (op 351 — the same
// stamps count there while charging nat bytes here), and
// read one record's raw `img_id`/`nat_w`/`nat_h`/
// `failed`/`dom_dense` words (ops 112/113/114/117/118 —
// the per-record parents) yet never how many natural
// bytes failed owned records stand for with an identity
// without an op-112/113/114/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 352 charges the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as set, at the `nat_w`/`nat_h`
// words ops 113/114 report; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch230-failednatown.py): a fresh owned record
// charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), a background record never
// charges here (the owner gate — pinned at the background
// stamps below), an owned record at img_id 0 never
// charges here (the img_id gate — pinned at the img_id-0
// stamp below), an adopted owned record never charges
// here (the failed gate — pinned 800==800+0 at the adopted
// stamp below), and a failed owned record charges here
// whatever its dec dims (a zero-dec failed stamp still
// charges its natural bytes), falling to a zero term at
// a zero nat dim (the charge rides the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 352 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-351 keep exact semantics (op 351 keeps its count
// — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 352 { return failed_owned_id_natural_image_bytes(eng); }
// Op 353 charges records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND failed — the `<img>`-owned resources
// the host has stamped failed with an identity — at
// dec_w*dec_h*4, with NO nat term and NO dims gate. The
// decoded-bytes twin of
// `failed_owned_id_natural_image_bytes` op 352 (batch
// 230, #206) on the charge, exactly as
// `owned_id_decoded_image_bytes` op 344 (batch 222)
// twins `owned_id_natural_image_bytes` op 343 (batch
// 221) on the charge and this charge twins op 344 on
// the failed term. This charge partitions op 344's
// failed slice with its unfailed complement on every
// stamp (pinned 0==0+0 fresh, 160==160+0 at the owned
// adopted stamp, 244==160+84 with the owned record
// itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate
// drops the background record here while op 314 charges
// it — 244==160+84 with the background record adopted at
// img 77, 244==160+84 with the background record failed
// at img 77, 84==0+84 with the owned idx0 record itself
// stamp-failed at dec_w 0 beside the surviving failed
// owned record, 244==0+244 with that record failed at
// nat_w 0, 84==0+84 with that record re-stamped failed
// at img_id 0 while op 293 still charges 244, 48==0+48
// in chrome with the failed owned record beside the
// background record failed/adopted at img 5).
// Until op 353 a host auditing failed owned resources
// could charge the failed owned records at both dims
// with an identity (op 335 — the same zero-nat-dims
// failed stamps charge 244 here while falling to 84
// there), charge every owned record with an identity
// (op 344 — the same adopted stamps charge there while
// charging 0 here), charge the failed background
// records with an identity (op 350 — the same bg stamps
// charge there while charging here at the owned
// stamps), charge every owned record (op 293 — the
// same img_id-0 stamps charge 244 there while charging
// 84 here), charge the failed owned records' natural
// bytes with an identity (op 352 — the same stamps
// charge 100 there while charging 84 here), count the
// failed owned records with an identity (op 351 — the
// same stamps count there while charging decoded bytes
// here), and read one record's raw `img_id`/`dec_w`/
// `dec_h`/`failed`/`dom_dense` words (ops
// 112/115/116/117/118 — the per-record parents) yet
// never how many decoded bytes failed owned records
// stand for with an identity without an
// op-112/115/116/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 353 charges the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as set, at the `dec_w`/`dec_h`
// words ops 115/116 report; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch231-faileddecown.py): a fresh owned record
// charges 0 here (page 0 / chrome 0 at load, behind
// img_id 0 and not failed), a background record never
// charges here (the owner gate — pinned at the background
// stamps below), an owned record at img_id 0 never
// charges here (the img_id gate — pinned at the img_id-0
// stamp below), an adopted owned record never charges
// here (the failed gate — pinned 160==160+0 at the adopted
// stamp below), and a failed owned record charges here
// whatever its nat dims (a zero-nat failed stamp still
// charges its decoded bytes), falling to a zero term at
// a zero dec dim (the charge rides the product).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 353 in the stamped document only when the restamped
// record stands owned, failed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-352 keep exact semantics (op 352 keeps its natural
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 353 { return failed_owned_id_decoded_image_bytes(eng); }
// Op 354 counts records with `dom_dense != NONE_U32` AND
// `img_id != 0` AND NOT failed — the `<img>`-owned
// resources the host has stamped adopted with an
// identity — each charging 1, with NO dims gate. The
// unfailed twin of `failed_owned_id_image_count` op 351
// (batch 229, #206) on the failed term, exactly as
// `unfailed_owned_id_both_image_count` op 327 (batch
// 205) twins `failed_owned_id_both_image_count` op 333
// (batch 211) on the failed term and this count twins
// op 342 on the failed term. This count partitions
// op 342 with op 351 on every stamp (pinned 0==0+0
// fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with
// the owned record itself stamp-failed at img 9,
// 2==1+1 with the background record failed at img 0 —
// the owner gate drops the background record here while
// op 312 counts it — 2==1+1 with the background record
// adopted at img 77, 2==1+1 with the background record
// failed at img 77, 2==0+2 with the owned idx0 record
// itself stamp-failed at dec_w 0 beside the surviving
// failed owned record, 1==0+1 with that record re-stamped
// failed at img_id 0 while op 291 still counts 2,
// 1==0+1 in chrome with the failed owned record beside
// the background record failed at img 5).
// Until op 354 a host auditing unfailed owned resources
// could count the unfailed owned records at both dims
// with an identity (op 327 — the same zero-dim unfailed
// stamps count 1 here while falling to 0 there), count
// every owned record with an identity (op 342 — the same
// failed stamps count there while counting 0 here),
// count the failed owned records with an identity
// (op 351 — the same stamps count there while counting
// here at the adopted stamps), count every owned record
// (op 291 — the same img_id-0 stamps count 2 there while
// counting 0 here), and read one record's raw
// `img_id`/`failed`/`dom_dense` words (ops 112/117/118 —
// the per-record parents) yet never how many unfailed
// owned records stand with an identity without an
// op-112/117/118 scan.
// The read is PURE (never a decode, restamp, format, or
// dirty stamp — op 354 counts the records whose
// `dom_dense` word op 118 reports as not NONE_U32, whose
// `img_id` word op 112 reports as nonzero, whose `failed`
// word op 117 reports as clear; values derived from
// probe-batch211.c/.log per-record words,
// derive-batch232-unfailedowncount.py): a fresh owned
// record counts 0 here (page 0 / chrome 0 at load, behind
// img_id 0), a background record never counts here (the
// owner gate — pinned at the background stamps below),
// an owned record at img_id 0 never counts here (the
// img_id gate — pinned at the img_id-0 stamp below), a
// failed owned record never counts here (the failed
// gate — pinned 1==1+0 at the adopted stamp below), and
// an unfailed owned record counts here whatever its
// dims (a zero-dim unfailed stamp still counts).
// Lifecycle (probe-verified via probe-batch211): a routed
// `hokka_image_set_meta_decoded` stamp (image op 4) moves
// op 354 in the stamped document only when the restamped
// record stands owned, unfailed, and with an identity;
// `dom_reset` clears `images` outright, so a closed
// document answers gated 0 (with op 118 answering 0 at the
// at-length index, never NONE_U32) and only an explicit
// reload re-registers the owned records in that document.
// Ops 0-353 keep exact semantics (op 353 keeps its decoded
// charge — pinned, with the legacy ledger).
// No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 354 { return unfailed_owned_id_image_count(eng); }
    0
}

// Multiplexed per-document state text query (batch 16, #206). Slice
// reads and slice-carrying writes for the document-state family:
// 0 title, 1 ext-css href (arg1 = index), 2 script src (arg1),
// 3 script code (arg1), 4 font-face family (arg1), 5 font-face src
// (arg1), 6 image src (arg1), 7 scene JSON, 8 semantic JSON,
// 9 dom dump, 10 ledger JSON, 11 css-add (text = CSS bytes appended
// without restyling; returns ""), 12 script-set-code (arg1 = script
// index, text = source; returns the boolean as "1"/"0" through the
// existing per-document body), 13 append-css (text = CSS bytes;
// restyles and relayouts the named document at the legacy 900.0
// floor; returns ""), 14 semantic table (text = attribute name),
// 15 scene text (arg1 = scene index; batch 19), 16 scene font
// family (arg1 = scene index; batch 19), 17 tab reason (arg1 =
// tab id; batch 19), 18 html5lib tree dump (batch 19),
// 19 append-css-width (arg1 = viewport width milli-px, 0 -> the
// legacy 900.0 floor; text = CSS bytes; batch 25: op 13 hardcodes
// 900.0, so a host appending a late sheet to the named document
// relayouts it at the wrong width — @media (max-width:500px) rules
// never fire). Op 13 keeps its pinned 900.0 semantics.
// 20 append-css-height (arg1 = viewport height milli-px, 0 -> keep
// the document's current height; text = CSS bytes; batch 27: the
// text multiplex carries one numeric arg, so the height rides
// arg1 and the append relayouts at the document's current width).
// 21 lang, 22 description, 23 canonical, 24 robots (batch 36: the
// four remaining `DocMeta` stamped ranges — `<html lang>`, meta
// description/robots, canonical href — answered in the named
// document from either selection; ops 0-20 keep their pinned
// semantics, so a closed document answers "" for every meta slice
// after `dom_reset` restamps `DocMeta { .. }`).
// 25 charset hint (batch 37: the named document's live armed
// transport charset label in `Engine.doc_charset` — written by
// the legacy `hokka_set_doc_charset` / batch-18 lifecycle text
// op 2, consumed then cleared by its next load, and NOT cleared
// by `dom_reset`, so a closed document still reports the hint it
// was armed with; unarmed answers "").
// 26 rule selector, 27 rule declaration (arg1 = rule record index;
// batch 70: the `css_buf` slices batch 56's range words ops
// 119-122 point at — selector with the `::before`/`::after` suffix
// already stripped from the stamp, declaration-block interior with
// braces excluded; `dom_reset` clears both records and arena, so a
// closed document answers "" at every index).
// 28 doctype name, 29 doctype public id, 30 doctype system id
// (arg1 = doctype record index; batch 71: the `text_buf` slices
// batch 57's range words ops 127-132 point at — an absent id stamps
// length 0, so a live record answers "" for that slice; `dom_reset`
// clears both records and `text_buf`, so a closed document answers
// "" at every index).
// 31 style font-family, 32 style content, 33 style bg-image url
// (arg1 = style record index; batch 72: the `text_buf` slices the
// batch-67 record words `font_family_*` / `content_*` /
// `bg_img_*` point at), 34 style grid columns, 35 style grid rows,
// 36 style grid areas, 37 style grid-area name (arg1 = style
// record index; batch 72: the `grid_text` slices the batch-67
// record words `grid_*_off`/`grid_*_len` point at — a record
// without the slice stamps length 0, so a live record answers ""
// for that slice; `dom_reset` clears both records and both
// arenas, so a closed document answers "" at every index).
// 38 attr-pool name, 39 attr-pool value (arg1 = pool record
// index; batch 73: the `text_buf` slices the batch-59 record
// words `name_*` / `val_*` point at — the tree builder stamps
// value first, then name, so records stand name-after-value
// contiguous; a record without the slice stamps length 0, so a
// live record answers "" for that slice; `dom_reset` clears both
// the pool and `text_buf`, so a closed document answers ""
// at every index).
// 40 css-layer name (arg1 = layer record index; batch 74: the
// `text_buf` slice the batch-58 record words `name_*` point at —
// `intern_css_layer` stamps it at intern time and matches
// against it on re-intern), 41 css-var name, 42 css-var value
// (arg1 = lockstep row index; batch 74: the `text_buf` slices
// the batch-58 record words `val_*` point at —
// `collect_node_css_vars` stores BOTH the name (`--x`) and the
// value in val_* of the parallel `css_var_names` /
// `css_var_vals` rows, name_off/name_len a 0/0 stamp; batch 60
// routed the per-node windows, batch 58 the rows by value),
// 43 atom bytes (arg1 = atom record index; batch 74: the
// `atom_bytes` slice the batch-58 record words `start`/`len`
// point at — the exact slice `atom_slice` answers under
// selection), 44 node text (arg1 = DENSE node index; batch 74:
// the `text_buf` slice the batch-68 record words
// `text_off`/`text_len` point at — the slice the style-info
// body answers for a text node under selection; dense-keyed
// like batch 60's windows, never handle-keyed — this multiplex
// does no handle resolution). `dom_reset` clears `css_layers`,
// the atom table (`atom_spans`/`atom_bytes`), `nodes` and
// `text_buf` outright, so a closed document answers "" at every
// layer/atom/node index; the css-var rows are NOT cleared by
// `dom_reset` (the batch-48 residue idiom — cleared only by the
// next `css_compute_styles`), but `text_buf` IS cleared, so a
// closed document answers "" at every var row while numeric ops
// 54/55 keep reporting the residue counts.
// 45 semantic name, 46 semantic href (arg1 = semantic record
// index; batch 75: the slices the batch-66 record words
// `name_off`/`name_len` / `href_off`/`href_len` (numeric ops
// 181-184) point at — op 45 answers the record's accessible
// name under the dual-arena rule `semantic_to_json` /
// `semantic_table` apply under selection (record 0, role
// Engine: the DocMeta title span in `text_buf`; every later
// record: the `sem_text` span), op 46 the `text_buf` href span
// (a link's href val slice; off-links stamp 0/0, so a live
// non-link record answers ""). `dom_reset` clears `semantic`,
// `sem_text` and `text_buf` outright, so a closed document
// answers "" at every index; a freshly loaded document nobody
// has built yet (records empty until the first `ensure_semantic`
// consumer) likewise answers "" — the reads never build.
// 47 var() substitution scratch (batch 76: the whole
// `var_sub_buf` byte string — arg1 unused, the text-op-0
// whole-document precedent; the residue `substitute_vars`
// (core/css.goose) leaves standing in the scratch, holding the
// LAST raw declaration value it staged while resolving `var()`
// references through it, up to 8 passes). Until op 47 batch 50
// had routed only the scratch LENGTH (numeric op 72), so a host
// composing page+chrome under one selection could measure
// either document's residue yet never learn the bytes the
// cascade staged without switching selection and re-deriving
// them from the substitution results themselves. The read is
// PURE (never a re-substitution); an empty scratch (a cascade
// that never staged a `var()`-bearing declaration) answers "".
// Residue: `dom_reset` NEVER clears `var_sub_buf` (the
// batch-48/50 idiom — cleared only by the next
// `substitute_vars` staging pass, which also re-stages fresh
// bytes on the next cascade), so a closed document keeps
// answering its last residue exactly (op 72 pins the length).
// 48 decoded-html copy (batch 77: the whole `decoded_html`
// byte string — arg1 unused, the text-op-0 whole-document
// precedent; the non-UTF-8 decode copy `decode_html_to_utf8`
// (core/encoding.goose) fills standing in the engine, holding
// the exact UTF-8 body `html_parse` / `parse_html_into_eng`
// consumed when the raw transport bytes transcoded). Until
// op 48 batch 50 had routed only the copy LENGTH (numeric op
// 75), so a host composing page+chrome under one selection
// could measure either document's copy yet never learn its
// bytes without switching selection and re-deriving them from
// a second decode of the raw transport bytes the host may no
// longer hold. The read is PURE (never a re-decode); a
// borrowed valid-UTF-8 buffer leaves the copy EMPTY (the
// decode clears before its validity check), answering "".
// Residue: `dom_reset` NEVER clears `decoded_html` (the
// batch-50 idiom — cleared only inside `decode_html_to_utf8`
// at the next load, which re-decodes fresh bytes or borrows
// and leaves it empty), so a closed document keeps answering
// its last copy exactly (op 75 pins the length).
// 49 stress buffer (batch 78: the whole `stress_buf` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the judged-memory allocation buffer
// `hokka_stress_alloc__doc` clears then fills with
// deterministic bytes (`((i >> 12) & 255)` per index) in the
// SELECTED document). Until op 49 batch 50 had routed only
// the allocation LENGTH (numeric op 74), so a host composing
// page+chrome under one selection could measure either
// document's allocation yet never learn the bytes it holds
// without switching selection and re-deriving them. The read
// is PURE (never a re-allocation); a never-allocated document
// answers "". Residue: `dom_reset` NEVER clears `stress_buf`
// (the batch-50 idiom — cleared only by `hokka_stress_alloc`
// itself, 0 or the clear inside the next allocation), so a
// closed document keeps answering its last allocation exactly
// (op 74 pins the length).
// 50 result buffer (batch 79: the whole `out_buf` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the shared result buffer the selection-bound
// format exports (`hokka_dom_dump__doc` via `dom_to_text`,
// `hokka_html5lib_tree_dump__doc`, the semantic/scene JSON
// bridges, the URL/title/form reads) clear then fill in the
// SELECTED document, left standing holding the LAST formatted
// result). Until op 50 batch 50 had routed only the standing
// LENGTH (numeric op 73), so a host composing page+chrome
// under one selection could measure either document's last
// result yet never learn its bytes without switching selection
// and re-formatting — which itself restamps the buffer. The
// read is PURE (never a re-format); a cleared buffer (fresh
// load, closed document) answers "". Residue (the mirror
// image of batches 76-78): `dom_reset` CLEARS `out_buf`
// outright (core/dom.goose), so a closed document answers ""
// (op 73 at 0) and only its next dump restamps fresh bytes in
// that document.
// 51 semantic name arena (batch 80: the whole `sem_text` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the Semantic IR name arena `ensure_semantic`
// (core/semantic.goose) clears then fills by appending each
// projected record's accessible name — the exact concatenation
// of the non-Engine records' name spans, record 0's title
// span living in `text_buf` instead). Until op 51 batch 49
// had routed only the arena LENGTH (numeric op 61) and batch
// 75 only the per-record name slices (text op 45), so a host
// composing page+chrome under one selection could measure
// either document's arena and read its names one at a time
// yet never learn the arena's bytes — offsets, order and
// gaps included — without switching selection and
// re-deriving them record by record. The read is PURE (never
// an `ensure_semantic` build — the op-61 precedent: a freshly
// loaded document nobody has built yet answers ""); a
// cleared arena (fresh load, closed document) answers "".
// Residue: `dom_reset` CLEARS `sem_text` outright
// (core/dom.goose), so a closed document answers "" (op 61
// at 0) and only its next semantic build restamps fresh
// bytes in that document.
// 52 DOM text arena (batch 81: the whole `text_buf` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the arena the parser (`append_text` /
// `append_lower` / the entity decoder, core/html.goose), the
// DOM mutation bodies (`append_text_bytes`, core/dom.goose)
// and style collection append every tag name, text run,
// attribute name/value, title/meta span and stylesheet token
// into — the exact concatenation of every interned byte in
// append order, the single arena nearly every other routed
// slice family (ops 0/21-24/26-46) indexes). Until op 52
// batch 48 had routed only the arena LENGTH (numeric op 48),
// and batches 70-80 only record slices and scratch/result
// buffers, so a host composing page+chrome under one
// selection could measure either document's arena and audit
// every slice's off/len yet never learn the arena's bytes —
// offsets, order and gaps included — without switching
// selection and re-deriving them record by record. The read
// is PURE (never a re-parse or re-intern); unlike `sem_text`
// (op 51) no build gate stands in front of it — every parse
// appends, so a freshly loaded document answers its standing
// arena. Residue: `dom_reset` CLEARS `text_buf` outright
// (core/dom.goose), so a closed document answers "" (op 48
// at 0) and only its next parse restamps fresh bytes in that
// document.
// 53 stylesheet arena (batch 82: the whole `css_buf` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the arena the parser appends every `<style>`
// body into (core/html.goose), the append-css / css-add
// bodies append into (core/hokka.goose — stylesheet bytes
// plus a trailing newline per append), every CSS range stamp
// (ops 26/27, batch 70) and every cascade re-read indexes —
// the exact concatenation of every appended stylesheet in
// append order). Until op 53 batch 48 had routed only the
// arena LENGTH (numeric op 49), batch 56 only the range
// words and batch 70 only the per-rule slices pointing into
// it, so a host composing page+chrome under one selection
// could measure either document's arena and audit every
// slice's off/len yet never learn the arena's bytes — the
// raw `p::before` spelling a selector slice strips, the
// `@layer` wrapper braces a slice excludes, gaps and append
// order included — without switching selection and
// re-deriving them record by record. The read is PURE
// (never a re-parse); unlike `sem_text` (op 51) no build gate
// stands in front of it — every parse appends, so a freshly
// loaded document answers its standing arena. Residue:
// `dom_reset` CLEARS `css_buf` outright (core/dom.goose), so
// a closed document answers "" (op 49 at 0) and only its next
// parse restamps fresh bytes in that document.
// 54 grid-text arena (batch 83: the whole `grid_text` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the arena `store_grid_text` appends the trimmed
// value bytes of every applied grid declaration into
// (core/css.goose — columns, rows, areas, area name, NO
// separator), every batch-67 record word and every routed
// grid slice (ops 34-37, batch 72) indexes and grid placement
// re-reads — the exact concatenation of every stored grid
// value in declaration order). Until op 54 batch 49 had
// routed only the arena LENGTH (numeric op 57), batch 67
// only the record words and batch 72 only the per-record
// slices pointing into it, so a host composing page+chrome
// under one selection could measure either document's arena
// and audit every slice's off/len yet never learn the arena's
// bytes — declaration order and tiling included — without
// switching selection and re-deriving them record by record.
// The read is PURE (never a restyle); unlike `sem_text` (op
// 51) no lazy-build gate stands in front of it — a freshly
// loaded document has already cascaded during its load, so
// it answers its standing arena. Residue: `dom_reset` CLEARS
// `grid_text` outright (core/dom.goose) and every recompute
// restamps it, so a closed document answers "" (op 57 at 0)
// and only its next cascade restamps fresh bytes in that
// document.
// 55 atom-bytes arena (batch 84: the whole `atom_bytes` byte
// string — arg1 unused, the text-op-0 whole-document
// precedent; the arena `intern_atom` appends each newly
// interned name's bytes into (core/html_dom.goose — the 52
// well-known `seed_well_known_atoms` first at every parse's
// `init_document`, then custom names in encounter order, NO
// separator), every batch-58 span word (ops 157/158), every
// batch-65 bucket value (op 174) and every routed atom slice
// (text op 43, batch 74) indexes and `atom_slice` re-reads —
// the exact concatenation of every interned name in intern
// order). Until op 55 batch 49 had routed only the arena
// LENGTH (numeric op 63), batch 58 only the span words,
// batch 65 only the bucket words and batch 74 only the
// per-span slices pointing into it, so a host composing
// page+chrome under one selection could measure either
// document's arena and audit every span at its start/len yet
// never learn the arena's bytes — intern order and tiling
// included — without switching selection and re-deriving
// them span by span. The read is PURE (never an intern or a
// probe); unlike `sem_text` (op 51) no lazy-build gate
// stands in front of it — a freshly loaded document has
// already seeded and interned during its parse, so it
// answers its standing arena. Residue: `dom_reset` CLEARS
// `atom_bytes` outright with `atom_spans`/`atom_buckets`
// (core/dom.goose), so a closed document answers "" (op 63
// at 0) and only its next parse restamps fresh bytes in that
// document; a routed recompute re-cascades but never
// re-interns, so it restands the arena exactly.
// 56 script-flags column (batch 85: the whole `script_flags`
// byte string — arg1 unused, the text-op-0 whole-document
// precedent; the per-script module-bit column the parser
// pushes in lockstep with `scripts` (`collect_html_resources`
// / `parse_html_into_eng`, core/html.goose — 1 when the
// element's `type` attribute compares case-insensitively to
// "module", else 0, for every script carrying a src or inline
// code), the batch-16 elementwise read (numeric op 28) and the
// selection-bound `hokka_script_is_module` re-read). Until
// op 56 batch 16 had routed the bits only elementwise
// (numeric op 28) and batch 49 only the standing LENGTH
// (numeric op 60), so a host composing page+chrome under one
// selection could count either document's flags and read each
// bit one at a time yet never learn the column's bytes —
// which scripts are modules, in order — without switching
// selection and re-deriving them index by index. The read is
// PURE (never a re-parse); a freshly loaded document has
// already recorded its scripts during its parse, so it
// answers its standing column. Residue: `dom_reset` CLEARS
// `script_flags` outright with `scripts` (core/dom.goose), so
// a closed document answers "" (op 60 at 0) and only its next
// parse restamps fresh bytes in that document; a routed
// recompute re-cascades but never re-records, so it restands
// the column exactly; a pinned set-code write swaps code
// bytes only and moves no flag byte.
// Out-of-range indices and unknown ops/doc_ids answer "" and mutate
// nothing. Script boundary unchanged: no `__hk_*` prim exposes this
// export (#19).
export fn hokka_doc_state_op_text(op: u32, doc_id: u32, arg1: u32, text: const u8[:]) -> const u8[:] {
    if doc_id == DOC_PAGE {
        return hokka_doc_state_op_text__doc(eng_page, op, arg1, text);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_state_op_text__doc(eng_chrome, op, arg1, text);
    }
    ""
}

// Per-document body of hokka_doc_state_op_text; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_doc_state_op_text__doc(eng: Engine&, op: u32, arg1: u32, text: const u8[:]) -> const u8[:] {
    if op == 0 { return hokka_doc_title__doc(eng); }
    if op == 1 { return hokka_ext_css_href__doc(eng, arg1); }
    if op == 2 { return hokka_script_src__doc(eng, arg1); }
    if op == 3 { return hokka_script_code__doc(eng, arg1); }
    if op == 4 { return hokka_font_face_family__doc(eng, arg1); }
    if op == 5 { return hokka_font_face_src__doc(eng, arg1); }
    if op == 6 { return hokka_image_src__doc(eng, arg1); }
    if op == 7 { return hokka_scene_json__doc(eng); }
    if op == 8 { return hokka_semantic_json__doc(eng); }
    if op == 9 { return hokka_dom_dump__doc(eng); }
    if op == 10 { return hokka_ledger_json__doc(eng); }
    if op == 11 {
        hokka_css_add__doc(eng, text);
        return "";
    }
    if op == 12 {
        let ok = hokka_script_set_code__doc(eng, arg1, text);
        if ok != 0 { return "1"; }
        return "0";
    }
    if op == 13 {
        let _ = hokka_append_css__doc(eng, text, 900.0);
        return "";
    }
    if op == 14 {
        semantic_table(eng, text);
        return eng.out_buf[..];
    }
    if op == 15 { return hokka_scene_text__doc(eng, arg1); }
    if op == 16 { return hokka_scene_font_family__doc(eng, arg1); }
    if op == 17 { return hokka_tab_reason__doc(eng, arg1); }
    if op == 18 { return hokka_html5lib_tree_dump__doc(eng); }
    if op == 19 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        let _ = hokka_append_css__doc(eng, text, width);
        return "";
    }
    if op == 20 {
        // Batch 27: stamp the height (0 keeps it standing), then
        // append/restyle/relayout through the existing body at the
        // document's current width — the one numeric arg carries
        // the height (batch-25 op 19 keeps carrying the width).
        if arg1 != 0 {
            eng.viewport_h = (arg1 as f32) / 1000.0;
        }
        let _ = hokka_append_css__doc(eng, text, eng.viewport_w);
        return "";
    }
    if op == 21 { return hokka_doc_lang__doc(eng); }
    if op == 22 { return hokka_doc_description__doc(eng); }
    if op == 23 { return hokka_doc_canonical__doc(eng); }
    if op == 24 { return hokka_doc_robots__doc(eng); }
    if op == 25 { return hokka_doc_charset__doc(eng); }
    // Batch 70 (#206): the CSS rule SELECTOR and DECLARATION bytes
    // by DOCUMENT, keyed by the rule record index in arg1 (the
    // batch-56 record-keyed precedent: arg1 indexes `css_rules`,
    // never a handle — this multiplex does no handle resolution).
    // Op 26 answers `css_buf[sel_off .. sel_off+sel_len]` (the
    // `::before`/`::after` suffix is already stripped from the
    // stamp by `parse_css_range`, so a pseudo record answers `p`,
    // never `p::before`), op 27 answers
    // `css_buf[decl_off .. decl_off+decl_len]` (the raw block
    // interior; braces excluded). Until op 26 batch 56 had routed
    // only the range words (ops 119-122) and batch 48 the arena
    // length (op 49), so a host composing page+chrome under one
    // selection could read either document's rule ranges yet never
    // learn the selector or declarations a record carries — the
    // exact bytes `css_compute_styles` re-reads from `css_buf`
    // under its own selection — without switching selection. Both
    // reads are PURE (never a re-parse); out-of-range indices
    // answer "" for both ops. Lifecycle: `parse_doc_stylesheet`
    // stamps records over the loaded stylesheet, a routed
    // append-css (text op 13) re-parses the named document only
    // (probe-verified: appending `#late{left:2px}` to a 58-byte
    // page arena mints record 3 at range 58/5/64/8), and
    // `dom_reset` clears `css_rules` and `css_buf` outright — so a
    // closed document answers "" at every index. Ops 0-25 keep
    // exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 26 {
        guard arg1 < eng.css_rules.len else { return ""; }
        let rule .= eng.css_rules[arg1];
        guard (rule.sel_off + rule.sel_len) <= eng.css_buf.len else { return ""; }
        return eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)];
    }
    if op == 27 {
        guard arg1 < eng.css_rules.len else { return ""; }
        let rule .= eng.css_rules[arg1];
        guard (rule.decl_off + rule.decl_len) <= eng.css_buf.len else { return ""; }
        return eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
    }
    // Batch 71 (#206): the doctype NAME, PUBLIC-ID and SYSTEM-ID
    // bytes by DOCUMENT, keyed by the doctype record index in arg1
    // (the batch-57 record-keyed precedent: arg1 indexes
    // `doctypes`, never a handle — this multiplex does no handle
    // resolution). Op 28 answers
    // `text_buf[name_start .. name_start+name_len]`, op 29
    // `text_buf[pub_start .. pub_start+pub_len]`, op 30
    // `text_buf[sys_start .. sys_start+sys_len]`. Until op 28
    // batch 57 had routed only the range words (ops 127-132) and
    // batch 48 the record count (op 52), so a host composing
    // page+chrome under one selection could audit either
    // document's doctype ranges yet never learn the name, public
    // id, or system id a record carries — the exact bytes
    // `create_doctype` stamped into `text_buf` (core/html_dom.goose)
    // and `tb_quirks_for_doctype` matched against the quirks tables
    // (core/tree_builder.goose) to stamp `Engine.quirks` — without
    // switching selection. All three reads are PURE (never a
    // re-parse); out-of-range indices answer "" for all three ops.
    // An absent id stamps length 0 at parse, so a LIVE record
    // answers "" for that slice (op 52 distinguishes it from a
    // closed document, whose records and `text_buf` `dom_reset`
    // clears outright — a closed document answers "" at every
    // index and reloads re-parse fresh bytes in that document
    // only). Ops 0-27 keep exact semantics. No `__hk_*` prim
    // exposes `hokka_doc_state_op_text` (#19).
    if op == 28 {
        guard arg1 < eng.doctypes.len else { return ""; }
        let doctype .= eng.doctypes[arg1];
        guard (doctype.name_start + doctype.name_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(doctype.name_start as i64)..((doctype.name_start + doctype.name_len) as i64)];
    }
    if op == 29 {
        guard arg1 < eng.doctypes.len else { return ""; }
        let doctype .= eng.doctypes[arg1];
        guard (doctype.pub_start + doctype.pub_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(doctype.pub_start as i64)..((doctype.pub_start + doctype.pub_len) as i64)];
    }
    if op == 30 {
        guard arg1 < eng.doctypes.len else { return ""; }
        let doctype .= eng.doctypes[arg1];
        guard (doctype.sys_start + doctype.sys_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(doctype.sys_start as i64)..((doctype.sys_start + doctype.sys_len) as i64)];
    }
    // Batch 72 (#206): the computed Style SLICE BYTES by DOCUMENT,
    // keyed by the style record index in arg1 (the batch-67
    // record-keyed precedent: arg1 indexes `styles`, never a
    // handle — this multiplex does no handle resolution). Op 31
    // answers `text_buf[font_family_off .. +font_family_len]`
    // (the raw family list `set_font_family` appended), op 32
    // `text_buf[content_off .. +content_len]` (the generated
    // `::before`/`::after` content `parse_css_content` stamped;
    // a record without content stamps len 0), op 33
    // `text_buf[bg_img_off .. +bg_img_len]` (the `url()` slice
    // `set_bg_image_url` stamped), ops 34/35/36/37 answer the
    // `grid_text` slices `grid_cols_*` / `grid_rows_*` /
    // `grid_areas_*` / `grid_name_*` (`store_grid_text` stamps;
    // op 37 the declared area name only — placement resolves in
    // layout). Until op 31 batch 67 had routed only the record
    // by value (words included) and batches 48/49 only the arena
    // lengths (ops 48/57), so a host composing page+chrome under
    // one selection could read either document's style records
    // yet never learn the family list, generated content,
    // background url, or grid track/area bytes a record carries
    // — the exact bytes font shaping, pseudo layout and grid
    // placement re-read from the arenas under their own
    // selection — without switching selection. All seven reads
    // are PURE (never a restyle, intern, or re-parse);
    // out-of-range indices answer "" for all seven ops. A slice
    // the record never stamped (len 0) answers "" on a LIVE
    // record (op 1 distinguishes it from a closed document);
    // `dom_reset` clears `styles` (re-seeding one defaults-only
    // record, whose slices are all len 0) and both arenas
    // outright — so a closed document answers "" at every index
    // and reloads recompute fresh bytes in that document only.
    // Ops 0-30 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 31 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.font_family_off + style.font_family_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(style.font_family_off as i64)..((style.font_family_off + style.font_family_len) as i64)];
    }
    if op == 32 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.content_off + style.content_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(style.content_off as i64)..((style.content_off + style.content_len) as i64)];
    }
    if op == 33 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.bg_img_off + style.bg_img_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(style.bg_img_off as i64)..((style.bg_img_off + style.bg_img_len) as i64)];
    }
    if op == 34 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.grid_cols_off + style.grid_cols_len) <= eng.grid_text.len else { return ""; }
        return eng.grid_text[(style.grid_cols_off as i64)..((style.grid_cols_off + style.grid_cols_len) as i64)];
    }
    if op == 35 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.grid_rows_off + style.grid_rows_len) <= eng.grid_text.len else { return ""; }
        return eng.grid_text[(style.grid_rows_off as i64)..((style.grid_rows_off + style.grid_rows_len) as i64)];
    }
    if op == 36 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.grid_areas_off + style.grid_areas_len) <= eng.grid_text.len else { return ""; }
        return eng.grid_text[(style.grid_areas_off as i64)..((style.grid_areas_off + style.grid_areas_len) as i64)];
    }
    if op == 37 {
        guard arg1 < eng.styles.len else { return ""; }
        let style .= eng.styles[arg1];
        guard (style.grid_name_off + style.grid_name_len) <= eng.grid_text.len else { return ""; }
        return eng.grid_text[(style.grid_name_off as i64)..((style.grid_name_off + style.grid_name_len) as i64)];
    }
    // Batch 73 (#206): the plain attribute-pool NAME and VALUE
    // BYTES by DOCUMENT, keyed by the pool record index in arg1
    // (the batch-59 record-keyed precedent: arg1 indexes `attrs`,
    // never a handle — this multiplex does no handle resolution).
    // Op 38 answers `text_buf[name_off .. +name_len]`, op 39
    // `text_buf[val_off .. +val_len]` (the tree builder stamps the
    // value slice first, then the name slice, so records stand
    // name-after-value contiguous in `text_buf`). Until op 38
    // batch 59 had routed only the record by value (ops 159-164,
    // off/len words included) and batch 48 the pool length (op 46),
    // so a host composing page+chrome under one selection could
    // read either document's pool records yet never learn the
    // attribute names/values a record carries — the exact slices
    // the handle-keyed enumerations (`hokka_dom_attr_at` /
    // `hokka_dom_get_attr`) answer from the same arena under their
    // own selection — without switching selection. Both reads are
    // PURE (never a re-parse); out-of-range indices answer "" for
    // both ops. A slice the record never stamped (len 0) answers
    // "" on a LIVE record (op 46 distinguishes it from a closed
    // document); `dom_reset` clears `attrs` and `text_buf`
    // outright — so a closed document answers "" at every index
    // and reloads re-parse fresh bytes in that document only.
    // Ops 0-37 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 38 {
        guard arg1 < eng.attrs.len else { return ""; }
        let attr .= eng.attrs[arg1];
        guard (attr.name_off + attr.name_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(attr.name_off as i64)..((attr.name_off + attr.name_len) as i64)];
    }
    if op == 39 {
        guard arg1 < eng.attrs.len else { return ""; }
        let attr .= eng.attrs[arg1];
        guard (attr.val_off + attr.val_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(attr.val_off as i64)..((attr.val_off + attr.val_len) as i64)];
    }
    // Batch 74 (#206): the remaining slice bytes by DOCUMENT —
    // css-layer name, css-var name/value, atom bytes, node
    // text — keyed by the record index in arg1 (the batch-58/60/68
    // record-keyed precedent: arg1 indexes `css_layers` /
    // `css_var_names` / `css_var_vals` / `atom_spans` / `nodes`,
    // never a handle — this multiplex does no handle resolution).
    // Op 40 answers `text_buf[name_off .. +name_len]` of
    // `css_layers[arg1]` (the slice `intern_css_layer` stamps at
    // intern time), op 41 `text_buf[val_off .. +val_len]` of
    // `css_var_names[arg1]` (the `--x` slice
    // `collect_node_css_vars` stores in val_* — its name_* stamp
    // is a declared 0/0), op 42 the same val_* slice of
    // `css_var_vals[arg1]` (the collected value), op 43
    // `atom_bytes[start .. +len]` of `atom_spans[arg1]` (the
    // exact slice `atom_slice` answers under selection), op 44
    // `text_buf[text_off .. +text_len]` of `nodes[arg1]`
    // (dense-keyed; the slice the style-info body answers for a
    // text node). Until op 40 batch 58 had routed only the
    // layer/var/atom records by value (ops 145-158), batch 60
    // only the per-node var windows (ops 165-166), batch 64 only
    // the atom-bucket words (op 174), and batch 68 only the node
    // records by value (`hokka_node_op`, text_off/text_len
    // included), so a host composing page+chrome under one
    // selection could audit every one of those records' ranges
    // yet never learn the layer name, the custom-property
    // name/value, the interned atom bytes, or the node text a
    // record carries — the exact bytes `intern_css_layer` /
    // `css_var_lookup` / `atom_slice` / the style-info body
    // re-read from the arenas under their own selection —
    // without switching selection. All five reads are PURE
    // (never a re-parse, re-cascade, intern, or restyle);
    // out-of-range indices answer "" for all five ops. Lifecycle:
    // `parse_doc_stylesheet` interns layer names over the loaded
    // stylesheet, `css_compute_styles` re-collects the var rows
    // per cascade, the tree builder interns atoms and stamps
    // node text at parse, and `dom_reset` clears `css_layers`,
    // `atom_spans`/`atom_bytes`, `nodes` and `text_buf`
    // outright — so a closed document answers "" at every
    // layer/atom/node index. The var rows survive `dom_reset`
    // (the batch-48 residue idiom) but their `text_buf` does
    // not, so a closed document answers "" at every var row
    // (the arena guard refuses the stale ranges) while numeric
    // ops 54/55 keep reporting the residue counts; reloads
    // re-parse and re-cascade fresh bytes in that document
    // only. Ops 0-39 keep exact semantics. No `__hk_*` prim
    // exposes `hokka_doc_state_op_text` (#19).
    if op == 40 {
        guard arg1 < eng.css_layers.len else { return ""; }
        let layer .= eng.css_layers[arg1];
        guard (layer.name_off + layer.name_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(layer.name_off as i64)..((layer.name_off + layer.name_len) as i64)];
    }
    if op == 41 {
        guard arg1 < eng.css_var_names.len else { return ""; }
        let row .= eng.css_var_names[arg1];
        guard (row.val_off + row.val_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(row.val_off as i64)..((row.val_off + row.val_len) as i64)];
    }
    if op == 42 {
        guard arg1 < eng.css_var_vals.len else { return ""; }
        let row .= eng.css_var_vals[arg1];
        guard (row.val_off + row.val_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(row.val_off as i64)..((row.val_off + row.val_len) as i64)];
    }
    if op == 43 {
        guard arg1 < eng.atom_spans.len else { return ""; }
        let span .= eng.atom_spans[arg1];
        guard (span.start + span.len) <= eng.atom_bytes.len else { return ""; }
        return eng.atom_bytes[(span.start as i64)..((span.start + span.len) as i64)];
    }
    if op == 44 {
        guard arg1 < eng.nodes.len else { return ""; }
        let node .= eng.nodes[arg1];
        guard (node.text_off + node.text_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(node.text_off as i64)..((node.text_off + node.text_len) as i64)];
    }
    // Batch 75 (#206): the Semantic IR NAME and HREF bytes by
    // DOCUMENT, keyed by the semantic record index in arg1 (the
    // batch-66 record-keyed precedent: arg1 indexes `semantic`,
    // never a handle — this multiplex does no handle resolution).
    // Op 45 answers the record's accessible name under the
    // dual-arena rule `semantic_to_json` (core/semantic.goose)
    // applies under selection: the record-0 Engine node (role
    // word 0) answers `text_buf[name_off .. +name_len]` — its
    // span is the DocMeta title span, stamped by
    // `ensure_semantic` at build — while every later record
    // answers `sem_text[name_off .. +name_len]`, the span
    // `append_semantic_accessible_name` appended at projection.
    // The arena selects on the ROLE word, never on arg1 == 0, so
    // the answer follows the record, not its position (only
    // record 0 ever carries role Engine — pinned by the batch-66
    // census). Op 46 answers `text_buf[href_off .. +href_len]`
    // (a link's href val slice; off-links stamp 0/0, so a live
    // non-link record answers ""). Until op 45 batch 66 had
    // routed only the records by value (numeric ops 175-184,
    // name/href off/len words included) and batch 49 only the
    // `sem_text` arena length (op 61), so a host composing
    // page+chrome under one selection could count either
    // document's records and audit every name/href range yet
    // never learn the accessible name or link target a record
    // carries — the exact bytes `semantic_to_json` /
    // `semantic_table` answer under their own selection —
    // without switching selection. Both reads are PURE (never
    // an `ensure_semantic` build — the op-61 precedent: a
    // freshly loaded document nobody has built yet answers ""
    // at every index, and a read never rebuilds, restamps or
    // dirties either engine); out-of-range indices answer ""
    // for both ops. Lifecycle: `ensure_semantic` clears
    // `semantic`/`sem_text`, pushes record 0 (Engine, title span
    // in `text_buf`), then `project_semantic_element` appends
    // each projected element's accessible name to `sem_text`
    // (generic unfocusable nameless elements contribute no
    // record) and stamps a link's href val span, and
    // `dom_reset` clears `semantic` outright (with `sem_text`
    // and `text_buf`) — so a closed document answers "" at
    // every index and reloads re-project on the next consumer
    // build in that document only. Ops 0-44 keep exact
    // semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 45 {
        guard arg1 < eng.semantic.len else { return ""; }
        let record .= eng.semantic[arg1];
        if record.role == A11yRole.Engine {
            guard (record.name_off + record.name_len) <= eng.text_buf.len else { return ""; }
            return eng.text_buf[(record.name_off as i64)..((record.name_off + record.name_len) as i64)];
        }
        guard (record.name_off + record.name_len) <= eng.sem_text.len else { return ""; }
        return eng.sem_text[(record.name_off as i64)..((record.name_off + record.name_len) as i64)];
    }
    if op == 46 {
        guard arg1 < eng.semantic.len else { return ""; }
        let record .= eng.semantic[arg1];
        guard (record.href_off + record.href_len) <= eng.text_buf.len else { return ""; }
        return eng.text_buf[(record.href_off as i64)..((record.href_off + record.href_len) as i64)];
    }
    // Batch 76 (#206): the var() SUBSTITUTION SCRATCH bytes by
    // DOCUMENT — the whole `var_sub_buf[..]` byte string (arg1
    // unused; the text-op-0 whole-document precedent). Each pass
    // of `substitute_vars` (core/css.goose) stages the raw
    // declaration into the scratch before tokenizing it for
    // `var()` references, so the buffer stands holding the LAST
    // value staged; `dom_reset` never clears it (the batch-48/50
    // residue idiom — cleared only by the next staging pass), so
    // a closed document answers its residue exactly. Until op 47
    // batch 50 had routed only the length (numeric op 72), so a
    // host composing page+chrome under one selection could
    // measure either document's residue yet never learn the
    // staged bytes without switching selection. The read is
    // PURE (never a re-substitution); an empty scratch answers
    // "". Ops 0-46 keep exact semantics. No `__hk_*` prim
    // exposes `hokka_doc_state_op_text` (#19).
    if op == 47 { return eng.var_sub_buf[..]; }
    // Batch 77 (#206): the DECODED-HTML COPY bytes by DOCUMENT —
    // the whole `decoded_html[..]` byte string (arg1 unused; the
    // text-op-0 whole-document precedent). `html_parse`
    // (core/html.goose) and `parse_html_into_eng` run every load
    // through `decode_html_to_utf8` (core/encoding.goose), which
    // BORROWS the caller's buffer for valid UTF-8 and fills this
    // copy only when the raw bytes transcoded (e.g. an armed
    // `iso-8859-1` transport charset) — so the buffer stands
    // holding the exact UTF-8 body the parser consumed;
    // `dom_reset` never clears it (the batch-50 idiom — cleared
    // only inside `decode_html_to_utf8` at the next load, which
    // re-decodes fresh bytes or borrows and leaves it empty), so
    // a closed document answers its last copy exactly. Until op
    // 48 batch 50 had routed only the length (numeric op 75), so
    // a host composing page+chrome under one selection could
    // measure either document's copy yet never learn its bytes
    // without switching selection. The read is PURE (never a
    // re-decode); a borrowed buffer answers "". Ops 0-47 keep
    // exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 48 { return eng.decoded_html[..]; }
    // Batch 78 (#206): the STRESS-BUFFER bytes by DOCUMENT —
    // the whole `stress_buf[..]` byte string (arg1 unused; the
    // text-op-0 whole-document precedent).
    // `hokka_stress_alloc__doc` clears then pushes `n_bytes`
    // deterministic bytes (`((i >> 12) & 255)` per index `i`)
    // into the SELECTED document's buffer, so the buffer stands
    // holding exactly the judged allocation; `dom_reset` never
    // clears it (the batch-50 idiom — cleared only by
    // `hokka_stress_alloc` itself, 0 or the clear inside the
    // next allocation), so a closed document answers its last
    // allocation exactly. Until op 49 batch 50 had routed only
    // the length (numeric op 74), so a host composing
    // page+chrome under one selection could measure either
    // document's allocation yet never learn its bytes without
    // switching selection. The read is PURE (never a
    // re-allocation); a never-allocated buffer answers "".
    // Ops 0-48 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 49 { return eng.stress_buf[..]; }
    // Batch 79 (#206): the RESULT-BUFFER bytes by DOCUMENT —
    // the whole `out_buf[..]` byte string (arg1 unused; the
    // text-op-0 whole-document precedent). The selection-bound
    // format exports (`hokka_dom_dump__doc` via `dom_to_text`,
    // `hokka_html5lib_tree_dump__doc`, the semantic/scene JSON
    // bridges, the URL/title/form reads) clear then fill the
    // SELECTED document's buffer and return it, so the buffer
    // stands holding the LAST formatted result; `dom_reset`
    // CLEARS it outright (core/dom.goose — the mirror image of
    // the batches 76-78 residue buffers, which it never
    // touches), so a closed document answers "" (op 73 at 0)
    // and only its next dump restamps fresh bytes in that
    // document. Until op 50 batch 50 had routed only the
    // standing length (numeric op 73), so a host composing
    // page+chrome under one selection could measure either
    // document's last result yet never learn its bytes without
    // switching selection and re-formatting — which itself
    // restamps the buffer. The read is PURE (never a
    // re-format); a cleared buffer answers "".
    // Ops 0-49 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 50 { return eng.out_buf[..]; }
    // Batch 80 (#206): the SEMANTIC NAME-ARENA bytes by
    // DOCUMENT — the whole `sem_text[..]` byte string (arg1
    // unused; the text-op-0 whole-document precedent). The
    // Semantic IR build (`ensure_semantic`,
    // core/semantic.goose) clears `sem_text` then appends
    // each projected record's accessible name in that
    // document, so the arena stands holding the exact
    // concatenation of the non-Engine records' name spans
    // (record 0's title span lives in `text_buf` instead);
    // `dom_reset` CLEARS it outright (core/dom.goose), so a
    // closed document answers "" (op 61 at 0) and only its
    // next semantic build restamps fresh bytes in that
    // document. Until op 51 batch 49 had routed only the
    // arena length (numeric op 61) and batch 75 only the
    // per-record name slices (text op 45), so a host composing
    // page+chrome under one selection could measure either
    // document's arena and read its names one at a time yet
    // never learn the arena's bytes — offsets, order and
    // gaps included — without switching selection and
    // re-deriving them record by record. The read is PURE
    // (never an `ensure_semantic` build — the op-61
    // precedent: a freshly loaded document nobody has built
    // yet answers ""); a cleared arena answers "".
    // Ops 0-50 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 51 { return eng.sem_text[..]; }
    // Batch 81 (#206): the DOM TEXT-ARENA bytes by DOCUMENT —
    // the whole `text_buf[..]` byte string (arg1 unused; the
    // text-op-0 whole-document precedent). The parser
    // (`append_text` / `append_lower` / the entity decoder,
    // core/html.goose), the DOM mutation bodies
    // (`append_text_bytes`, core/dom.goose) and style
    // collection append every tag name, text run, attribute
    // name/value, title/meta span and stylesheet token into
    // the SELECTED document's arena, so the arena stands
    // holding the exact concatenation of every interned byte
    // in that document, in append order — the single arena
    // nearly every other routed slice family (ops 0/21-24/
    // 26-46) indexes; `dom_reset` CLEARS it outright
    // (core/dom.goose), so a closed document answers "" (op
    // 48 at 0) and only its next parse restamps fresh bytes
    // in that document. Until op 52 batch 48 had routed only
    // the arena length (numeric op 48), and batches 70-80
    // only record slices and scratch/result buffers, so a
    // host composing page+chrome under one selection could
    // measure either document's arena and audit every slice's
    // off/len yet never learn the arena's bytes — offsets,
    // order and gaps included — without switching selection
    // and re-deriving them record by record. The read is
    // PURE (never a re-parse or re-intern); unlike `sem_text`
    // (op 51) no build gate stands in front of it — every
    // parse appends, so a freshly loaded document answers its
    // standing arena; a cleared arena answers "".
    // Ops 0-51 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 52 { return eng.text_buf[..]; }
    // Batch 82 (#206): the STYLESHEET-ARENA bytes by DOCUMENT
    // — the whole `css_buf[..]` byte string (arg1 unused; the
    // text-op-0 whole-document precedent). The parser
    // appends every `<style>` body into the SELECTED
    // document's arena (core/html.goose), the append-css /
    // css-add bodies append into it too (core/hokka.goose —
    // stylesheet bytes plus a trailing newline per append),
    // so the arena stands holding the exact concatenation of
    // every appended stylesheet in that document, in append
    // order — the single arena every routed rule slice
    // (ops 26/27, batch 70) indexes and every cascade re-reads
    // (`parse_doc_stylesheet`, core/css.goose); `dom_reset`
    // CLEARS it outright (core/dom.goose), so a closed
    // document answers "" (op 49 at 0) and only its next
    // parse restamps fresh bytes in that document. Until op
    // 53 batch 48 had routed only the arena length (numeric
    // op 49), batch 56 only the range words and batch 70 only
    // the per-rule slices pointing into it, so a host
    // composing page+chrome under one selection could measure
    // either document's arena and audit every slice at its
    // off/len yet never learn the arena's bytes — the raw
    // `p::before` spelling a selector slice strips, the
    // `@layer` wrapper braces a slice excludes, gaps and
    // append order included — without switching selection and
    // re-deriving them record by record. The read is PURE
    // (never a re-parse); unlike `sem_text` (op 51) no build
    // gate stands in front of it — every parse appends, so a
    // freshly loaded document answers its standing arena; a
    // cleared arena answers "".
    // Ops 0-52 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 53 { return eng.css_buf[..]; }
    // Batch 83 (#206): the GRID-TEXT-ARENA bytes by DOCUMENT
    // — the whole `grid_text[..]` byte string (arg1 unused;
    // the text-op-0 whole-document precedent). The cascade
    // (`css_compute_styles`, core/css.goose) clears the arena
    // then `store_grid_text` appends the trimmed value bytes
    // of every applied grid declaration (columns, rows,
    // areas, area name) with NO separator, so the arena
    // stands holding the exact concatenation of every stored
    // grid value in declaration order — the single arena
    // every routed grid slice (ops 34-37, batch 72) indexes
    // and grid placement re-reads; `dom_reset` CLEARS it
    // outright (core/dom.goose) and every recompute restamps
    // it, so a closed document answers "" (op 57 at 0) and
    // only its next cascade restamps fresh bytes in that
    // document. Until op 54 batch 49 had routed only the
    // arena length (numeric op 57), batch 67 only the record
    // words and batch 72 only the per-record slices pointing
    // into it, so a host composing page+chrome under one
    // selection could measure either document's arena and
    // audit every slice at its off/len yet never learn the
    // arena's bytes — declaration order and tiling included —
    // without switching selection and re-deriving them record
    // by record. The read is PURE (never a restyle); unlike
    // `sem_text` (op 51) no lazy-build gate stands in front of
    // it — a freshly loaded document has already cascaded
    // during its load, so it answers its standing arena; a
    // cleared arena answers "".
    // Ops 0-53 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 54 { return eng.grid_text[..]; }
    // Batch 84 (#206): the ATOM-BYTES-ARENA bytes by
    // DOCUMENT — the whole `atom_bytes[..]` byte string
    // (arg1 unused; the text-op-0 whole-document precedent).
    // `intern_atom` (core/html_dom.goose) appends each newly
    // interned name's bytes to the arena with NO separator —
    // the 52 well-known seeds first (`seed_well_known_atoms`
    // at every parse's `init_document`), then custom names in
    // encounter order — so the arena stands holding the exact
    // concatenation of every interned name in intern order:
    // the single arena every batch-58 span word (ops 157/158),
    // every batch-65 bucket value (op 174) and every routed
    // atom slice (text op 43, batch 74) indexes and
    // `atom_slice` re-reads under selection; `dom_reset`
    // CLEARS it outright with `atom_spans`/`atom_buckets`
    // (core/dom.goose), so a closed document answers "" (op
    // 63 at 0) and only its next parse restamps fresh bytes
    // in that document. Until op 55 batch 49 had routed only
    // the arena length (numeric op 63), batch 58 only the
    // span words, batch 65 only the bucket words and batch
    // 74 only the per-span slices pointing into it, so a host
    // composing page+chrome under one selection could measure
    // either document's arena and audit every span at its
    // start/len yet never learn the arena's bytes — intern
    // order and tiling included — without switching selection
    // and re-deriving them span by span. The read is PURE
    // (never an intern or a probe); unlike `sem_text` (op 51)
    // no build gate stands in front of it — a freshly loaded
    // document has already seeded and interned during its
    // parse, so it answers its standing arena; a routed
    // recompute re-cascades but never re-interns, so it
    // restands the arena exactly; a cleared arena answers "".
    // Ops 0-54 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 55 { return eng.atom_bytes[..]; }
    // Batch 85 (#206): the SCRIPT-FLAGS-COLUMN bytes by
    // DOCUMENT — the whole `script_flags[..]` byte string
    // (arg1 unused; the text-op-0 whole-document precedent).
    // The parser (`collect_html_resources` /
    // `parse_html_into_eng`, core/html.goose) pushes one `u8`
    // per recorded script in lockstep with `scripts` — 1 when
    // the element's `type` attribute compares case-
    // insensitively to "module", else 0 — for every script
    // carrying a src or inline code, so the column stands
    // holding the 0x00/0x01 module bits of every recorded
    // script in document order; `dom_reset` CLEARS it outright
    // with `scripts` (core/dom.goose), so a closed document
    // answers "" (op 60 at 0) and only its next parse restamps
    // fresh bytes in that document. Until op 56 batch 16 had
    // routed the bits only elementwise (numeric op 28, the
    // selection-bound `hokka_script_is_module` twin) and batch
    // 49 only the standing length (numeric op 60), so a host
    // composing page+chrome under one selection could count
    // either document's flags and read each bit one at a time
    // yet never learn the column's bytes — which scripts are
    // modules, in order — without switching selection and
    // re-deriving them index by index. The read is PURE
    // (never a re-parse); a freshly loaded document has
    // already recorded its scripts during its parse, so it
    // answers its standing column; a routed recompute re-
    // cascades but never re-records, so it restands the column
    // exactly; a pinned set-code write (text op 12) swaps code
    // bytes only and moves no flag byte; a cleared column
    // answers "".
    // Ops 0-55 keep exact semantics. No `__hk_*` prim exposes
    // `hokka_doc_state_op_text` (#19).
    if op == 56 { return eng.script_flags[..]; }
    ""
}

// Multiplexed per-document pointer query (batch 17, #206). Hover and
// text selection are per-engine state (eng.hover_dense, eng.sel_*),
// but the pointer family in core/pointer.goose resolved only in
// doc_cur's engine, so a trusted host driver hit-testing the chrome
// document under page selection silently got the page's cursor, the
// page's selection text, or a handle minted in the wrong engine.
// This numeric multiplex routes by the explicit doc_id
// (DOC_PAGE/DOC_CHROME) from either selection; the legacy
// selection-bound exports keep their exact semantics (pinned by the
// batch-17 judge). Point coordinates ride arg1/arg2 in milli-pixels
// (x, y); op 3 SELECT_CLICK takes the click count in arg_bytes
// (0 behaves as a plain click). Ops: 0 MOVE (returns the cursor
// kind), 1 LEAVE, 2 NEEDS_LAYOUT, 3 SELECT_CLICK, 4 BEGIN_SELECT,
// 5 EXTEND_SELECT, 6 SELECTION_ALL, 7 SELECTION_CLEAR,
// 8 SELECTION_RECT_COUNT, 10 HIT_TEST_OWNER (handle minted in the
// named document). Batch 41 fills op 11: the named document's live
// selection-active flag (`Engine.sel_active`, stamped true by every
// selection-begin body — a routed BEGIN_SELECT / SELECT_CLICK /
// EXTEND_SELECT / SELECTION_ALL and the legacy selection-bound
// writes alike — and cleared by `selection_clear` on a routed
// SELECTION_CLEAR, a click miss, a reflow or a reset; answered
// 0/1). The selection WRITES already ride ops 3-7 (pinned by the
// batch-17 judge) and the rect count (op 8) plus selected text
// (text op 3) already read the selection's extent, but until this
// op a host composing both documents under one selection could
// not tell whether the other document holds an active selection —
// the rect count answers 0 for an active zero-width caret and the
// text answers "" for an empty-but-active selection, so neither
// distinguishes "no selection" from "active caret" without
// switching selection. Unlike the batch-39 hover handle, the flag
// is document state, not a node gate: destroying the selected
// text's owner still answers 1 (the host clears on reflow); only
// clear/miss/reset clear it, and `dom_reset` clears it beside
// hover/focus, so a closed document answers 0. Ops 0-10 keep
// their exact pinned semantics. No legacy read export exists
// for this handle, so nothing changes semantics. Batch 42 fills
// op 12: the named document's live hover-rules flag
// (`Engine.hover_rules`, stamped true by the selector matcher on
// any `:hover` pseudo during style recompute — core/css.goose —
// and consulted by `pointer_set_hover` so a hover change
// restyles only when a `:hover` rule exists; answered 0/1). The
// hover WRITES already ride ops 0/1 and the hovered node (op 9)
// already reads the hover target, but until this op a host
// composing both documents under one selection could not tell
// whether the other document needs hover restyles on the next
// move without switching selection and probing with a move that
// itself mutates hover state — `hokka_pointer_needs_layout`
// (op 2) answers only after the fact. Like op 11 the flag is
// document state, not a node gate: destroying the only
// `:hover`-matched node still answers 1 (only reset/reload
// restamps it), and `dom_reset` clears it beside hover/focus/
// selection, so a closed document answers 0. Ops 0-11 keep
// their exact pinned semantics. No legacy read export exists
// for this flag (only the needs_layout side effect), so nothing
// changes semantics. Batch 44 fills ops 13-16: the named
// document's live selection endpoints (`Engine.sel_anchor_item` /
// `sel_anchor_off` / `sel_focus_item` / `sel_focus_off`, stamped
// by every selection-begin body and by SELECTION_ALL, with the
// focus pair following EXTEND_SELECT; core/pointer.goose). The
// selection WRITES already ride ops 3-7 and the rect count (op 8),
// selected text (text op 3) and active flag (op 11) already read
// the selection, but until these ops a host composing both
// documents under one selection could not tell WHERE the other
// document's selection starts or ends, which end is the anchor,
// or whether a drag landed backwards — the derived rects/text
// normalize the pair, drop zero-width carets and lose direction.
// The reads return the raw fields ungated (like ops 11/12 the
// flag is not a node gate; unlike op 11 the fields are not gated
// on `sel_active` either): `selection_clear` clears only the flag
// and rects, leaving the last endpoints standing, while
// `dom_reset` restamps them to NONE_U32/0 beside hover/focus/
// selection, so a closed document answers 4294967295/0/
// 4294967295/0 and a cleared-but-loaded document still reports
// where its selection last stood (op 11 reads liveness). Ops
// 0-12 keep their exact pinned semantics. No legacy read export
// exists for the endpoints (only the derived rect/text reads), so
// nothing changes semantics. Unknown ops and
// unknown doc_ids answer 0 and mutate neither engine. Script boundary
// unchanged: no `__hk_*` prim exposes this export (host/js_prims.c
// has no pointer prim, #19).
export fn hokka_pointer_op(op: u32, doc_id: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_pointer_op__doc(eng_page, op, arg1, arg2, arg_bytes);
    }
    if doc_id == DOC_CHROME {
        return hokka_pointer_op__doc(eng_chrome, op, arg1, arg2, arg_bytes);
    }
    0
}

// Per-document body of hokka_pointer_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_pointer_op__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    let point_x = (arg1 as f32) / 1000.0;
    let point_y = (arg2 as f32) / 1000.0;
    if op == 0 { return hokka_pointer_move__doc(eng, point_x, point_y) as u64; }
    if op == 1 { hokka_pointer_leave__doc(eng); return 0; }
    if op == 2 { return hokka_pointer_needs_layout__doc(eng) as u64; }
    if op == 3 {
        let click_count = if arg_bytes == 0 { 1 } else { arg_bytes as u32 };
        return hokka_pointer_select_click__doc(eng, point_x, point_y, click_count) as u64;
    }
    if op == 4 { return hokka_pointer_begin_select__doc(eng, point_x, point_y) as u64; }
    if op == 5 { return hokka_pointer_extend_select__doc(eng, point_x, point_y) as u64; }
    if op == 6 { return hokka_selection_all__doc(eng) as u64; }
    if op == 7 { hokka_selection_clear__doc(eng); return 0; }
    if op == 8 { return hokka_selection_rect_count__doc(eng) as u64; }
    if op == 9 {
        if eng.hover_dense == NONE_U32 { return 0; }
        return node_handle(eng, eng.hover_dense);
    }
    if op == 10 { return hokka_hit_test_owner__doc(eng, point_x, point_y); }
    if op == 11 {
        if eng.sel_active { return 1; }
        return 0;
    }
    if op == 12 {
        if eng.hover_rules { return 1; }
        return 0;
    }
    if op == 13 { return eng.sel_anchor_item as u64; }
    if op == 14 { return eng.sel_anchor_off as u64; }
    if op == 15 { return eng.sel_focus_item as u64; }
    if op == 16 { return eng.sel_focus_off as u64; }
    0
}

// Multiplexed per-document pointer text query (batch 17, #206).
// Slice-returning pointer ops in the document `doc_id` names:
// 0 HIT_TEST_HREF, 1 HIT_TEST_ATTR (text = attribute name),
// 2 HIT_TEST_IMAGE (arg1/arg2 = x/y milli for all three),
// 3 SELECTION_TEXT. Misses, unknown ops and unknown doc_ids answer
// "" and mutate nothing. Script boundary unchanged: no `__hk_*` prim
// exposes this export (#19).
export fn hokka_pointer_op_text(op: u32, doc_id: u32, arg1: u32, arg2: u32, text: const u8[:]) -> const u8[:] {
    if doc_id == DOC_PAGE {
        return hokka_pointer_op_text__doc(eng_page, op, arg1, arg2, text);
    }
    if doc_id == DOC_CHROME {
        return hokka_pointer_op_text__doc(eng_chrome, op, arg1, arg2, text);
    }
    ""
}

// Per-document body of hokka_pointer_op_text; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_pointer_op_text__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, text: const u8[:]) -> const u8[:] {
    let point_x = (arg1 as f32) / 1000.0;
    let point_y = (arg2 as f32) / 1000.0;
    if op == 0 { return hokka_hit_test_href__doc(eng, point_x, point_y); }
    if op == 1 { return hit_test_attr(eng, point_x, point_y, text); }
    if op == 2 { return hokka_hit_test_image__doc(eng, point_x, point_y); }
    if op == 3 { return hokka_selection_text__doc(eng); }
    ""
}

// Multiplexed per-document selection rect query (batch 17, #206).
// SelRect carries signed float geometry and cannot ride the u64
// numeric multiplex without loss, so the rect read gets its own
// struct-returning multiplex: rectangle `idx` of the document
// `doc_id` names, or the zero rect for an unknown doc_id or an
// out-of-range index. Script boundary unchanged: no `__hk_*` prim
// exposes this export (#19).
export fn hokka_pointer_op_rect(doc_id: u32, idx: u32) -> SelRect {
    if doc_id == DOC_PAGE {
        return hokka_selection_rect__doc(eng_page, idx);
    }
    if doc_id == DOC_CHROME {
        return hokka_selection_rect__doc(eng_chrome, idx);
    }
    SelRect { .. }
}

// Multiplexed per-document SceneItem read (batch 19, #206).
// SceneItem is a 150-byte by-value record (geometry, color, doc_id
// stamp, text/font offsets) and cannot ride the u64 numeric
// multiplex without loss, so the item read gets its own
// struct-returning multiplex, mirroring hokka_pointer_op_rect:
// item `idx` of the document `doc_id` names, or the zero item for
// an unknown doc_id or an out-of-range index. The legacy
// selection-bound hokka_scene_item keeps its exact semantics
// (pinned by the batch-19 judge). Script boundary unchanged: no
// `__hk_*` prim exposes this export (#19).
export fn hokka_scene_item_op(doc_id: u32, idx: u32) -> SceneItem {
    if doc_id == DOC_PAGE {
        return hokka_scene_item__doc(eng_page, idx);
    }
    if doc_id == DOC_CHROME {
        return hokka_scene_item__doc(eng_chrome, idx);
    }
    SceneItem { .. }
}

// Multiplexed per-document computed Style read (batch 67, #206).
// Style is a 100+ field by-value record (display, colors, float
// geometry, font/bg/grid slices, flex/grid/table words) and
// cannot ride the u64 numeric multiplex without loss, so the
// record read gets its own struct-returning multiplex, mirroring
// hokka_scene_item_op: `styles[idx]` of the document `doc_id`
// names (record-keyed, never handle-keyed — this multiplex does
// no handle->dense resolution), or the fallback record for an
// unknown doc_id or an out-of-range index. FALLBACK WARNING:
// `Style { .. }` stamps the DECLARED defaults (block, 16px/400,
// opaque black, flex_shrink 1, grid_row_span 1, opacity 1), NOT
// C zeros — unlike SceneItem, whose declared defaults are 0/-1
// — so the fallback is field-identical to the seed/root record
// and to a `dom_reset` record 0; only the count (op 1 /
// `hokka_style_count`) separates closed from live (probe-
// verified; the batch-67 judge pins the exact defaulted shape). Until op 1 (batch 16)
// had routed only the record COUNT, so a host composing
// page+chrome under one selection could count either document's
// computed styles yet never learn a record's fields without
// switching selection and re-deriving them from the node-keyed
// computed-style text bridge (which reports five summary fields
// for a node's record without naming the record or its
// text/font/bg/flex/grid slices). The read is PURE (never a
// `css_compute_styles` restyle, intern, or dirty stamp — a
// document still waiting for its first style pass reads its
// `dom_reset` seed record, and a read never restyles either
// engine). Lifecycle: `hokka_load_html` runs the style pass
// eagerly (record 0 = the root record, every later record
// interned on first use by `intern_style`/`style_eq` and shared
// by equal-styled nodes), and `dom_reset` clears `styles` and
// re-seeds exactly one default record — so a closed document
// answers the seed record at index 0 and the fallback record
// (field-identical to the seed) at every later index; only the
// count (op 1 / `hokka_style_count`) separates closed from
// live. The legacy selection-bound `hokka_style_count` and
// doc-state op 1 keep their exact semantics (pinned by the
// batch-67 judge). Script boundary unchanged: no `__hk_*` prim
// exposes this export (#19).
export fn hokka_style_op(doc_id: u32, idx: u32) -> Style {
    if doc_id == DOC_PAGE {
        return hokka_style_item__doc(eng_page, idx);
    }
    if doc_id == DOC_CHROME {
        return hokka_style_item__doc(eng_chrome, idx);
    }
    Style { .. }
}

// Per-document body of hokka_style_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_style_item__doc(eng: Engine&, idx: u32) -> Style {
    guard idx < eng.styles.len else { return Style { .. }; }
    eng.styles[idx]
}

// Multiplexed per-document DOM Node read (batch 68, #206).
// Node is a 20-field by-value record (dense parent/child/sibling
// links, slot/style/text/attr windows, tag/kind/flags words, ns
// and html_tag enums, tag_atom/template/pseudo/doctype stamps)
// and cannot ride the u64 numeric multiplex without loss, so the
// record read gets its own struct-returning multiplex, mirroring
// hokka_style_op: `nodes[idx]` of the document `doc_id` names
// (dense-keyed, never handle-keyed — this multiplex does no
// handle->dense resolution), or the fallback record for an
// unknown doc_id or an out-of-range index. FALLBACK WARNING:
// `Node { .. }` stamps the DECLARED defaults (parent/children/
// siblings/tag_atom/template/before/after/doctype NONE_U32,
// slot/style/text/attr/tag/kind/flags 0, ns Html, html_tag
// Unknown), so the fallback is field-identical to a fresh
// `alloc_node` record before linking and to no live handle;
// only the count (op 0) separates closed from live (probe-
// verified; the batch-68 judge pins the exact defaulted shape).
// Until op 0 (batch 16) had routed only the record COUNT and
// the handle-keyed `hokka_dom_node_info` seven HANDLE fields
// (kind, parent/first/last/prev/next handles, attr_count) for a
// resolved live handle, so a host composing page+chrome under
// one selection could count either document's nodes and walk
// either tree by handle yet never learn a record's RAW dense
// words (slot_id, style_idx, text_off/text_len, attr_start,
// tag, flags, ns/html_tag, tag_atom, template/pseudo/doctype
// stamps) without switching selection and re-deriving them
// from handle-keyed text bridges that never name the record
// or its arena windows. All fields answer RAW (dense links are
// NONE_U32 when absent, never masked to 0; tag_atom/template/
// pseudo/doctype stamps answer NONE_U32 when unset). The read
// is PURE (never a resolve, compact, restyle, or dirty stamp —
// a destroyed node's record still answers its RAW dead residue
// by dense index, and a read never mints the handle its slot
// would name). Lifecycle: `alloc_node` stamps NONE_U32 links,
// a fresh slot_id, style_idx 0, text 0/0, attr_start at the
// current attrs tail, the minted tag/kind, flags 0 (ns Html /
// html_tag Unknown / tag_atom NONE_U32 from the declared
// defaults unless the tree builder stamps them); linking
// stamps parent/sibling dense words in place; `destroy_node`
// sets the DEAD flag bit but leaves the record standing; and
// `dom_reset` clears `nodes` outright — so a closed document
// answers the fallback record at every index; only the count
// (op 0) separates closed from live. The legacy
// selection-bound node count (op 0) and `hokka_dom_node_info`
// keep their exact semantics (pinned by the batch-68 judge).
// Script boundary unchanged: no `__hk_*` prim exposes this
// export (#19).
export fn hokka_node_op(doc_id: u32, idx: u32) -> Node {
    if doc_id == DOC_PAGE {
        return hokka_node_item__doc(eng_page, idx);
    }
    if doc_id == DOC_CHROME {
        return hokka_node_item__doc(eng_chrome, idx);
    }
    Node { .. }
}

// Per-document body of hokka_node_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_node_item__doc(eng: Engine&, idx: u32) -> Node {
    guard idx < eng.nodes.len else { return Node { .. }; }
    eng.nodes[idx]
}

// Multiplexed per-document stage-timings read (batch 21, #206).
// StageTimings is a 24-byte by-value triple of f64 microseconds and
// cannot ride the u64 numeric multiplex without loss — the batch-16
// numeric ops 16-18 answer each field truncated to u64 — so the
// lossless read gets its own struct-returning multiplex, mirroring
// hokka_scene_item_op: the document `doc_id` names' triple, or the
// zero triple for an unknown doc_id. The legacy selection-bound
// hokka_stage_timings keeps its exact semantics, and ops 16-18 keep
// their truncating semantics (both pinned by the batch-21 judge).
// Script boundary unchanged: no `__hk_*` prim exposes this export
// (host/js_prims.c has no timings prim, #19).
export fn hokka_stage_timings_op(doc_id: u32) -> StageTimings {
    if doc_id == DOC_PAGE {
        return hokka_stage_timings__doc(eng_page);
    }
    if doc_id == DOC_CHROME {
        return hokka_stage_timings__doc(eng_chrome);
    }
    StageTimings { .. }
}

// Multiplexed per-document image operation (batch 20, #206).
// The image family splits across shapes the u64 numeric multiplex
// cannot carry losslessly: hokka_image_set_meta_decoded takes seven
// fields (idx, host img id, natural w/h, decoded w/h, failed) and
// hokka_image_target_size takes idx, natural w/h, viewport width and
// DPR. Both historically resolved only in doc_cur's engine, so a
// host decoding a chrome <img> under page selection stamped the page
// image and sized the decode box from the wrong style. This numeric
// multiplex routes by the explicit doc_id (DOC_PAGE/DOC_CHROME) from
// either selection, delegating to the existing per-document bodies
// unchanged; the legacy selection-bound exports keep their exact
// semantics (pinned by the batch-20 judge).
// Ops: 0 SET_META_DECODED (arg1 = image index, arg2 = failed 0/1,
// arg_bytes packs the full decoded record: img_id in bits 56..63,
// nat_w in bits 40..51, nat_h in bits 24..35, dec_w in bits 12..23,
// dec_h in bits 0..11 — the four dimensions are 12-bit fields
// (0..4095, the layout copy cap), so the record rides the u64
// without loss; returns 0), 1 TARGET_SIZE (arg1 = image index,
// arg2 = nat_w in bits 12..31 and nat_h in bits 0..11, arg_bytes =
// viewport width milli-px (0 -> 900.0, the legacy floor in the body)
// in bits 32..63 and DPR in milli-units in bits 0..11, so 2000 means
// 2.0; returns (width << 32) | height). Batch 26 widens the same
// multiplex without touching ops 0/1: 2 SET_META_DECODED_FULL
// (arg1 = image index, arg2 = failed 0/1, arg_bytes = the FULL u32
// img_id in bits 32..63 — the batch-16 op-25 convention — and
// nat_w/nat_h/dec_w/dec_h clamped to 8 bits each in bits 24/16/8/0;
// returns 0), 3 TARGET_SIZE_FULL (arg1 = image index, arg2 =
// nat_w in bits 16..31 and nat_h in bits 0..15 — 16-bit fields,
// above the decoder cap 4096 and the layout copy cap 16384 —
// arg_bytes = viewport width milli-px (0 -> 900.0, the legacy
// floor in the body) in bits 20..63 and DPR in milli-units in bits
// 0..19, so 1250 means 1.25; returns (width << 32) | height).
// Batch 28 widens the stamp once more without touching ops 0-3:
// 4 SET_META_DECODED_FULL_DIMS (arg1 = image index in bits 0..30
// with the failed flag in bit 31 — the DOC_CHROME_TAG packing
// idiom; an index >= 2^31 is out of range in every engine, so the
// flag can never alias a live image — arg2 = nat_w in bits
// 16..31 and nat_h in bits 0..15, 16-bit fields like op 3's,
// arg_bytes = the FULL u32 img_id in bits 32..63 with dec_w in
// bits 16..31 and dec_h in bits 0..15; returns 0). Op 2's
// dimensions clamp to 8 bits, so op 4 is the only routed stamp
// that carries a real decode's dimensions; ops 0-3 keep their
// pinned semantics.
// Ops 0/1 keep their exact truncating packed semantics (both
// pinned by the batch-26 judge): op 0's 8-bit img_id and 12-bit
// dimensions silently stamp the wrong decoded image for ids or
// dimensions past the field widths, which the host decode router
// (cli/hokka_cli.c) never does on the legacy export. Out-of-range
// indices answer 0. Unknown ops and unknown doc_ids answer 0 and
// mutate neither engine. Script boundary unchanged: no `__hk_*`
// prim exposes this export (host/js_prims.c has no image prim, #19).
export fn hokka_image_op(op: u32, doc_id: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_image_op__doc(eng_page, op, arg1, arg2, arg_bytes);
    }
    if doc_id == DOC_CHROME {
        return hokka_image_op__doc(eng_chrome, op, arg1, arg2, arg_bytes);
    }
    0
}

// Per-document body of hokka_image_op; `eng` is the document `doc_id`
// names [M:I1].
fn hokka_image_op__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if op == 0 {
        let image_id = (arg_bytes >> 56) as u32;
        let natural_w = ((arg_bytes >> 40) & 4095) as u32;
        let natural_h = ((arg_bytes >> 24) & 4095) as u32;
        let decoded_w = ((arg_bytes >> 12) & 4095) as u32;
        let decoded_h = (arg_bytes & 4095) as u32;
        hokka_image_set_meta_decoded__doc(eng, arg1, image_id, natural_w, natural_h,
                                          decoded_w, decoded_h, arg2 as u8);
        return 0;
    }
    if op == 1 {
        let natural_w = arg2 >> 12;
        let natural_h = arg2 & 4095;
        let viewport_milli = (arg_bytes >> 32) as u32;
        let viewport_w = if viewport_milli == 0 { 900.0 } else { (viewport_milli as f32) / 1000.0 };
        let dpr_milli = (arg_bytes & 4095) as u32;
        let dpr = (dpr_milli as f32) / 1000.0;
        return hokka_image_target_size__doc(eng, arg1, natural_w, natural_h, viewport_w, dpr);
    }
    if op == 2 {
        // Full-record stamp (batch 26): the u32 img_id rides all
        // of arg_bytes' high half (the batch-16 op-25 convention),
        // each dimension clamped to the 255 field the low half
        // carries — widened only where the u64 multiplex has room,
        // the batch-20 op-0 ids/dims beyond its fields stay pinned.
        let image_id = (arg_bytes >> 32) as u32;
        let natural_w = ((arg_bytes >> 24) & 255) as u32;
        let natural_h = ((arg_bytes >> 16) & 255) as u32;
        let decoded_w = ((arg_bytes >> 8) & 255) as u32;
        let decoded_h = (arg_bytes & 255) as u32;
        hokka_image_set_meta_decoded__doc(eng, arg1, image_id, natural_w, natural_h,
                                          decoded_w, decoded_h, arg2 as u8);
        return 0;
    }
    if op == 3 {
        // Full-operand target size (batch 26): 16-bit natural dims
        // (above the 4096 decoder cap and the 16384 layout copy
        // cap) and a 20-bit DPR milli field (fractional DPRs ride
        // exactly, unlike op 1's truncated milli share).
        let natural_w = arg2 >> 16;
        let natural_h = arg2 & 65535;
        let viewport_milli = (arg_bytes >> 20) as u32;
        let viewport_w = if viewport_milli == 0 { 900.0 } else { (viewport_milli as f32) / 1000.0 };
        let dpr_milli = (arg_bytes & 1048575) as u32;
        let dpr = (dpr_milli as f32) / 1000.0;
        return hokka_image_target_size__doc(eng, arg1, natural_w, natural_h, viewport_w, dpr);
    }
    if op == 4 {
        // Full-dims stamp (batch 28): the failed flag rides arg1's
        // top bit beside the index (the DOC_CHROME_TAG idiom), so
        // arg2 and arg_bytes carry the full record — 16-bit natural
        // dims in arg2, the full u32 img_id and 16-bit decoded
        // dims in arg_bytes — where op 2 clamped them to 8 bits.
        let image_idx = arg1 & 2147483647;
        let failed: u8 = if (arg1 & 2147483648) != 0 { 1 } else { 0 };
        let image_id = (arg_bytes >> 32) as u32;
        let natural_w = arg2 >> 16;
        let natural_h = arg2 & 65535;
        let decoded_w = ((arg_bytes >> 16) & 65535) as u32;
        let decoded_h = (arg_bytes & 65535) as u32;
        hokka_image_set_meta_decoded__doc(eng, image_idx, image_id, natural_w, natural_h,
                                          decoded_w, decoded_h, failed);
        return 0;
    }
    0
}

// Multiplexed per-document two-slice text operation (batch 20, #206).
// hokka_url_resolve(base, rel) and hokka_html5lib_tokens(src,
// state_id, last_tag) each carry two slices and write the selected
// engine's out_buf: under one selection per engine a host cannot
// resolve a chrome-relative URL or tokenise for the chrome document
// without switching selection, and switching clobbers the caller's
// pending slice (every slice return is valid only until the next
// Goose call). This text multiplex routes by the explicit doc_id
// (DOC_PAGE/DOC_CHROME) from either selection into the NAMED
// document's out_buf, delegating to the existing per-document bodies
// unchanged; the legacy selection-bound exports keep their exact
// semantics (pinned by the batch-20 judge).
// Ops: 0 URL_RESOLVE (text = base, text2 = rel), 1 HTML5LIB_TOKENS
// (text = source, arg1 = tokenizer state id, text2 = last tag;
// unknown states fall back to data, the legacy body behaviour),
// 2 CREATE_NODE2 (batch 24: arg1 = node kind, text = name,
// text2 = data; delegates to hokka_dom_create_node__doc, so a
// named-document PI mint carries both slices — the batch-15 op-4
// one-slice route passes data="" and keeps its pinned semantics).
// Unknown ops and unknown doc_ids answer "" and mutate neither
// engine. Script boundary unchanged: no `__hk_*` prim exposes this
// export (#19).
export fn hokka_doc_url_op_text(op: u32, doc_id: u32, arg1: u32, text: const u8[:], text2: const u8[:]) -> const u8[:] {
    if doc_id == DOC_PAGE {
        return hokka_doc_url_op_text__doc(eng_page, op, arg1, text, text2);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_url_op_text__doc(eng_chrome, op, arg1, text, text2);
    }
    ""
}

// Per-document body of hokka_doc_url_op_text; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_doc_url_op_text__doc(eng: Engine&, op: u32, arg1: u32, text: const u8[:], text2: const u8[:]) -> const u8[:] {
    if op == 0 { return hokka_url_resolve__doc(eng, text, text2); }
    if op == 1 { return hokka_html5lib_tokens__doc(eng, text, arg1, text2); }
    if op == 2 {
        // Handle replies ride out_buf as decimal text, the op-12
        // script-set-code precedent: the multiplex return type is a
        // slice, so the minted handle answers as digits (the host
        // parses it back). An empty data slice still mints (the
        // legacy body stores nothing), never a refusal.
        let minted = hokka_dom_create_node__doc(eng, arg1, text, text2);
        eng.out_buf.clear();
        format(eng.out_buf, minted);
        return eng.out_buf[..];
    }
    ""
}

// Multiplexed per-document lifecycle operation (batch 18, #206).
// The lifecycle family — reset, load, parse-only, charset hint,
// JS-enabled flag, preferred-dark hint, stress allocation — took no
// handle or id, so every export acted only on doc_cur's engine: a
// trusted host driver rebuilding or reconfiguring the chrome
// document under page selection silently rebuilt the page instead.
// This numeric multiplex routes by the explicit doc_id
// (DOC_PAGE/DOC_CHROME) from either selection, delegating to the
// existing per-document bodies unchanged; the legacy selection-bound
// exports keep their exact semantics (pinned by the batch-18 judge).
// Ops: 0 RESET (closes the named document; returns 1), 1 LOAD_HTML
// (arg1 = viewport width milli-px, arg2 unused; arg_bytes = source
// length — the source bytes themselves ride the text multiplex,
// op 0, because a u64 cannot carry a slice; with arg_bytes == 0 the
// numeric shape performs the same empty-source parse the legacy
// body would), 2 PARSE_HTML_ONLY (arg_bytes = source length), 3
// SET_JS_ENABLED (arg1 = 0/1), 4 SET_PREFERRED_DARK (arg1 = 0/1), 5
// STRESS_ALLOC (arg1 = byte count; returns the stored length),
// 6 LOAD_HTML_HEIGHT (arg1 = viewport width milli-px, 0 -> the
// 900.0 floor in the body; arg2 = viewport height milli-px, 0 ->
// the 700.0 Engine default; batch 27 — the height operand the
// width-only load never carried, stamped before styling so vh
// units and height @media features resolve in the named
// document). LOAD_HTML and PARSE_HTML_ONLY return the named
// document's scene/node count from their `__doc` bodies. Unknown ops and unknown doc_ids answer 0 and
// mutate neither engine. Script boundary unchanged: no `__hk_*` prim
// exposes this export (host/js_prims.c has no lifecycle prim, #19).
export fn hokka_doc_lifecycle_op(op: u32, doc_id: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if doc_id == DOC_PAGE {
        return hokka_doc_lifecycle_op__doc(eng_page, op, arg1, arg2, arg_bytes);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_lifecycle_op__doc(eng_chrome, op, arg1, arg2, arg_bytes);
    }
    0
}

// Per-document body of hokka_doc_lifecycle_op; `eng` is the document
// `doc_id` names [M:I1].
fn hokka_doc_lifecycle_op__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, arg_bytes: u64) -> u64 {
    if op == 0 {
        hokka_doc_reset__doc(eng);
        return 1;
    }
    if op == 1 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        return hokka_load_html__doc(eng, "", width) as u64;
    }
    if op == 2 {
        return hokka_parse_html_only__doc(eng, "") as u64;
    }
    if op == 3 {
        hokka_set_js_enabled__doc(eng, arg1 as u8);
        return 0;
    }
    if op == 4 {
        hokka_set_preferred_dark__doc(eng, arg1 as u8);
        return 0;
    }
    if op == 5 {
        return hokka_stress_alloc__doc(eng, arg1) as u64;
    }
    if op == 6 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        let height = if arg2 == 0 { 700.0 } else { (arg2 as f32) / 1000.0 };
        return hokka_load_html__doc_h(eng, "", width, height) as u64;
    }
    0
}

// Multiplexed per-document lifecycle text operation (batch 18, #206).
// Slice-carrying lifecycle ops in the document `doc_id` names:
// 0 LOAD_HTML (text = source bytes; arg1 = viewport width
// milli-px, arg2 unused; returns the scene count as "1" when
// non-zero, "0" when zero — the numeric count rides
// LIFE_LOAD_HTML in the numeric multiplex), 1 PARSE_HTML_ONLY
// (text = source bytes; returns the node count the same way), 2
// SET_DOC_CHARSET (text = charset label; returns ""), 3
// LOAD_HTML_HEIGHT (text = source bytes; arg1 = viewport width
// milli-px, 0 -> the 900.0 floor; arg2 = viewport height
// milli-px, 0 -> the 700.0 Engine default; batch 27; returns the
// scene count as "1"/"0" like op 0). Unknown ops and unknown
// doc_ids answer "" and mutate neither engine. Script boundary unchanged: no `__hk_*` prim exposes
// this export (#19).
export fn hokka_doc_lifecycle_op_text(op: u32, doc_id: u32, arg1: u32, arg2: u32, text: const u8[:]) -> const u8[:] {
    if doc_id == DOC_PAGE {
        return hokka_doc_lifecycle_op_text__doc(eng_page, op, arg1, arg2, text);
    }
    if doc_id == DOC_CHROME {
        return hokka_doc_lifecycle_op_text__doc(eng_chrome, op, arg1, arg2, text);
    }
    ""
}

// Per-document body of hokka_doc_lifecycle_op_text; `eng` is the
// document `doc_id` names [M:I1].
fn hokka_doc_lifecycle_op_text__doc(eng: Engine&, op: u32, arg1: u32, arg2: u32, text: const u8[:]) -> const u8[:] {
    if op == 0 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        let scene_count = hokka_load_html__doc(eng, text, width);
        if scene_count != 0 { return "1"; }
        return "0";
    }
    if op == 1 {
        let node_count = hokka_parse_html_only__doc(eng, text);
        if node_count != 0 { return "1"; }
        return "0";
    }
    if op == 2 {
        hokka_set_doc_charset__doc(eng, text);
        return "";
    }
    if op == 3 {
        let width = if arg1 == 0 { 900.0 } else { (arg1 as f32) / 1000.0 };
        let height = if arg2 == 0 { 700.0 } else { (arg2 as f32) / 1000.0 };
        let scene_count = hokka_load_html__doc_h(eng, text, width, height);
        if scene_count != 0 { return "1"; }
        return "0";
    }
    ""
}

// --- UI locale (#238) ---
// Locale is process-wide, not per-document: the chrome and the page share
// one catalog, and switching must not disturb either Engine. These exports
// therefore ignore doc_cur (unlike the family above) and stay within the
// export budget as one multiplexed family: hokka_ui_locale_get/set/text.

// Returns the active UI locale index (0 = en-US, 1 = tr-TR, 2 = de-DE).
export fn hokka_ui_locale_get() -> i32 {
    ui_locale()
}

// Switches the UI locale from a BCP-47 tag slice ("tr-TR", "de", ...);
// unknown tags fall back to English. Returns the resolved locale index.
// The host then rebuilds chrome from the same catalog; page state is
// untouched (no reload, no restart) [M:HOKKA_UI].
export fn hokka_ui_locale_set(tag: const u8[:]) -> i32 {
    set_ui_locale(tag)
}

// Returns the active-locale text of catalog message `message_id` as a
// borrowed slice (valid until the next locale call). Unknown IDs return
// the semantic name of message 0's slot neighbour, never a crash.
export fn hokka_ui_locale_text(message_id: i32) -> const u8[:] {
    localized_text(message_id)
}
