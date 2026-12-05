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
//   document loading, HTML/CSS/layout, Scene IR queries, Semantic IR JSON,
//   DOM/handles, V0 resumable event dispatch, and memory compaction/trim.
//
// WHERE
//   C CLI / Rust V8 host / macOS AppKit ──calls──▶ core/hokka.goose (this file)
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

// Initializes default style table on goose_init startup.
fn main() {
    if eng.styles.len == 0 {
        eng.styles.push(Style { .. });
    }
}

// --- Document lifecycle & parsing ---

// Resets all document state and trims freed pages back to the OS [M:I1].
export fn hokka_doc_reset() {
    dom_reset();
}

// Parses HTML bytes, computes styles, and lays out the document for `viewport_w`.
// Returns the number of Scene IR items emitted [M:M1c].
export fn hokka_load_html(src: const u8[:], viewport_w: f32) -> u32 {
    let _ = html_parse(src);
    css_compute_styles();
    layout_document(viewport_w)
}

// Re-runs layout for a new viewport width without re-parsing HTML or CSS.
export fn hokka_layout(viewport_w: f32) -> u32 {
    layout_document(viewport_w)
}

// Returns the document title extracted during HTML parsing [M:0.5.2§10d].
export fn hokka_doc_title() -> const u8[:] {
    eng.text_buf[(eng.doc_meta.title_off as i64)..((eng.doc_meta.title_off + eng.doc_meta.title_len) as i64)]
}

// Returns total laid-out document content height in pixels.
export fn hokka_content_height() -> f32 {
    eng.content_height
}

// Hit-tests `(x, y)` against Scene IR and returns the enclosing link href, or empty [M:M2].
export fn hokka_hit_test_href(x: f32, y: f32) -> const u8[:] {
    hit_test_href(x, y)
}

// Resolves relative URL `rel` against `base` into eng.out_buf [M:M2].
export fn hokka_url_resolve(base: const u8[:], rel: const u8[:]) -> const u8[:] {
    url_resolve(base, rel);
    eng.out_buf[..]
}

// Returns the number of external <link rel="stylesheet"> hrefs discovered during parse [M:M2].
export fn hokka_ext_css_count() -> u32 {
    eng.ext_css.len as u32
}

// Returns the href slice for external stylesheet `idx`.
export fn hokka_ext_css_href(idx: u32) -> const u8[:] {
    guard idx < eng.ext_css.len else { return ""; }
    let a .= eng.ext_css[idx];
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Appends fetched external CSS bytes, recomputes styles, and re-layouts for `viewport_w` [M:M2].
export fn hokka_append_css(css: const u8[:], viewport_w: f32) -> u32 {
    if css.len > 0 {
        eng.css_buf.append(css);
        eng.css_buf.push(10);
        css_compute_styles();
        return layout_document(viewport_w);
    }
    eng.scene.len as u32
}

// Returns the number of <script> entries captured during HTML parsing [M:M3].
export fn hokka_script_count() -> u32 {
    eng.scripts.len as u32
}

// Returns external src URL of script `idx` (empty for inline scripts).
export fn hokka_script_src(idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.name_len == 0 { return ""; }
    eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)]
}

// Returns inline source code of script `idx` (empty for external scripts).
export fn hokka_script_code(idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// --- Scene IR read API (consumed by macOS WebGPU renderer and headless CLI) ---

// Returns the number of persistent Scene IR items [M:I9] [M:0.5.2§10b].
export fn hokka_scene_count() -> u32 {
    eng.scene.len as u32
}

// Returns Scene IR item `idx` by value (or an empty item if out of range).
export fn hokka_scene_item(idx: u32) -> SceneItem {
    guard idx < eng.scene.len else { return SceneItem { .. }; }
    eng.scene[idx]
}

// Returns the UTF-8 text slice referenced by Scene IR item `idx`.
export fn hokka_scene_text(idx: u32) -> const u8[:] {
    guard idx < eng.scene.len else { return ""; }
    let it .= eng.scene[idx];
    if it.text_len == 0 { return ""; }
    let s = it.text_off as i64;
    let e = (it.text_off + it.text_len) as i64;
    if e > eng.text_buf.len { return ""; }
    eng.text_buf[s..e]
}

// --- Semantic IR & diagnostic dumps ---

// Builds Semantic IR on demand and returns the semantic node count [M:0.5.2§10d].
export fn hokka_semantic_count() -> u32 {
    if eng.semantic_dirty { let _ = semantic_build(); }
    eng.semantic.len as u32
}

// Returns Semantic IR + Document record serialized as UTF-8 JSON [M:M1c].
export fn hokka_semantic_json() -> const u8[:] {
    semantic_to_json();
    eng.out_buf[..]
}

// Returns Scene IR serialized as UTF-8 JSON.
export fn hokka_scene_json() -> const u8[:] {
    scene_to_json();
    eng.out_buf[..]
}

// Returns human-readable Indexed DOM dump.
export fn hokka_dom_dump() -> const u8[:] {
    dom_to_text();
    eng.out_buf[..]
}

// Returns shared style table size (for deduplication verification) [M:I6].
export fn hokka_style_count() -> u32 {
    eng.styles.len as u32
}

// Returns parsed CSS rule count.
export fn hokka_css_rule_count() -> u32 {
    eng.css_rules.len as u32
}

// --- Indexed DOM, generational handles, compaction, and trim ---

// Returns the number of node slots currently in eng.nodes.
export fn hokka_dom_node_count() -> u32 {
    eng.nodes.len as u32
}

// Creates a new element node with `tag` and appends it to `parent_h` (0 for root).
// Returns the new node's 64-bit generational handle.
export fn hokka_dom_create_element(parent_h: u64, tag: u16) -> u64 {
    let dense = alloc_node(NODE_ELEMENT, tag);
    if parent_h != 0 {
        let p = resolve_handle(parent_h);
        if p != NONE_U32 { append_child(p, dense); }
    } else if eng.doc_root == NONE_U32 {
        eng.doc_root = dense;
    }
    node_handle(dense)
}

// Detaches a node from its parent while keeping its generational handle valid [M:0.5.2§5].
export fn hokka_dom_unlink(h: u64) -> u32 {
    let dense = resolve_handle(h);
    guard dense != NONE_U32 else { return 0; }
    if unlink_node(dense) { 1 } else { 0 }
}

// Destroys a node and bumps its slot generation so stale handles fail [M:HANDLE].
export fn hokka_dom_destroy(h: u64) -> u32 {
    let dense = resolve_handle(h);
    guard dense != NONE_U32 else { return 0; }
    if destroy_node(dense) { 1 } else { 0 }
}

// Returns 1 if generational handle `h` still refers to a live node, else 0.
export fn hokka_dom_is_alive(h: u64) -> u32 {
    if resolve_handle(h) != NONE_U32 { 1 } else { 0 }
}

// Compacts dead holes out of eng.nodes and returns the number of removed slots.
export fn hokka_compact() -> u32 {
    compact_nodes()
}

// Trims unused pages from all Goose data stacks back to the OS [M:0.5.2§9.2].
export fn hokka_trim() -> u32 {
    if trim_memory() { 1 } else { 0 }
}

// Allocates `n_bytes` into eng.stress_buf (or clears it when n_bytes == 0) for
// memory-reclamation judges [M:V0_EVIDENCE].
export fn hokka_stress_alloc(n_bytes: u32) -> u32 {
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
export fn hokka_listener_add(h: u64, kind: u32, capture: u32, once: u32) -> u32 {
    listener_add(h, kind, capture != 0, once != 0)
}

// Removes listener `lid`. Returns 1 if removed, 0 if not found.
export fn hokka_listener_remove(lid: u32) -> u32 {
    if listener_remove(lid) { 1 } else { 0 }
}

// Begins an event dispatch on `target_h`. Returns frame_id, or 0 on invalid target [M:DISPATCH_SM].
export fn hokka_dispatch_begin(target_h: u64, kind: u32) -> u32 {
    dispatch_begin(target_h, kind)
}

// Returns the next listener ID for `frame_id`, or 0 when dispatch is complete [M:DISPATCH_SM].
export fn hokka_dispatch_next(frame_id: u32) -> u32 {
    dispatch_next(frame_id)
}

// Ends `frame_id` normally; returns 1 if default action ran, 0 if canceled.
export fn hokka_dispatch_end(frame_id: u32) -> u32 {
    dispatch_end(frame_id)
}

// Tears down all dispatch frames above `saved_depth` on abnormal exit [M:Y8].
export fn hokka_dispatch_abort_to(saved_depth: u32) {
    dispatch_abort_to(saved_depth);
}

// Returns current dispatch stack depth.
export fn hokka_dispatch_depth() -> u32 {
    eng.frames.len as u32
}

// Stops propagation of the top dispatch frame.
export fn hokka_dispatch_stop() {
    dispatch_stop();
}

// Prevents default action of the top dispatch frame.
export fn hokka_dispatch_cancel() {
    dispatch_cancel();
}

// Returns the count of protocol-error orphan frame polls.
export fn hokka_dispatch_orphans() -> u32 {
    eng.orphan_frames
}

// Returns the count of completed default actions.
export fn hokka_dispatch_default_runs() -> u32 {
    eng.default_runs
}

// Queues an intent for the blind trampoline [M:TRAMPOLINE].
export fn hokka_step_queue(kind: u32, arg: u64) {
    queue_intent(kind, arg);
}

// Returns the next trampoline intent [M:Y8] [M:TRAMPOLINE].
export fn hokka_step() -> u32 {
    step_next()
}

// Returns the argument associated with the last queued intent.
export fn hokka_step_arg() -> u64 {
    eng.pending_arg
}
