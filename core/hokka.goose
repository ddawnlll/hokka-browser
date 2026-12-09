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
import lifecycle;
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
    if eng.styles.len == 0 {
        eng.styles.push(Style { .. });
    }
}

// --- Document lifecycle & parsing ---

// Resets all document state and trims freed pages back to the OS [M:I1].
export fn hokka_doc_reset() {
    dom_reset();
}

// Sets transport Content-Type / charset hint for the next hokka_load_html() call [M:0.5.2§10d].
export fn hokka_set_doc_charset(charset: const u8[:]) {
    eng.doc_charset.clear();
    if charset.len > 0 {
        eng.doc_charset.append(charset);
    }
}

// Sets whether JS is enabled for <noscript> parsing mode.
export fn hokka_set_js_enabled(enabled: u8) {
    eng.js_enabled = enabled;
}

fn parse_html_into_eng(src: const u8[:]) -> u32 {
    // Valid UTF-8 is parsed straight from `src` with no copy; other encodings from the decoded buffer (#176).
    let borrowed = decode_html_to_utf8(src, eng.doc_charset[..], eng.decoded_html);
    eng.doc_charset.clear();
    let text: const u8[:] = if borrowed >= 0 { src[borrowed..src.len] } else { eng.decoded_html[..] };
    let _ = init_document(eng, SandboxLimits { .. });
    let smode = if eng.js_enabled != 0 { ScriptingMode.Enabled } else { ScriptingMode.Disabled };
    let _ = parse_html(eng, text, smode);
    collect_html_resources();
    eng.nodes.len as u32
}

// Parses HTML bytes only (no CSS or layout) using WHATWG HTML5 parser (#96, #99).
export fn hokka_parse_html_only(src: const u8[:]) -> u32 {
    parse_html_into_eng(src)
}

// Parses HTML bytes, computes styles, and lays out the document for `viewport_w`.
// Returns the number of Scene IR items emitted [M:M1c].
export fn hokka_load_html(src: const u8[:], viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 }; // @media needs the width before styling
    let t0 = hokka_monotonic_us();
    let _ = parse_html_into_eng(src);
    let t1 = hokka_monotonic_us();
    css_compute_styles();
    let t2 = hokka_monotonic_us();
    let n = layout_document(viewport_w);
    let t3 = hokka_monotonic_us();
    eng.timings.html_parse_us = t1 - t0;
    eng.timings.css_compute_us = t2 - t1;
    eng.timings.layout_us = t3 - t2;
    n
}

// Re-runs layout for a new viewport width without re-parsing HTML or CSS [M:0.5.2§9.2].
export fn hokka_layout(viewport_w: f32) -> u32 {
    let vw = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    if !eng.scene_dirty && vw == eng.viewport_w && eng.styles.len > 0 {
        return eng.scene.len as u32;
    }
    let t0 = hokka_monotonic_us();
    let n = layout_document(viewport_w);
    eng.timings.layout_us += hokka_monotonic_us() - t0;
    n
}

// Returns the last recorded core stage timings in microseconds.
export fn hokka_stage_timings() -> StageTimings {
    eng.timings
}

// Returns the document title extracted during HTML parsing [M:0.5.2§10d].
export fn hokka_doc_title() -> const u8[:] {
    eng.text_buf[(eng.doc_meta.title_off as i64)..((eng.doc_meta.title_off + eng.doc_meta.title_len) as i64)]
}

// Returns total laid-out document content height in pixels.
export fn hokka_content_height() -> f32 {
    eng.content_height
}

// Returns the resolved ARGB viewport canvas background color (CSS Backgrounds §2.11.2) [M:0.5.2§10b].
export fn hokka_canvas_bg_color() -> u32 {
    eng.canvas_bg
}

// Sets host dark-appearance hint used only when a page opts into `color-scheme: light dark`.
export fn hokka_set_preferred_dark(is_dark: u8) {
    let next: u8 = if is_dark != 0 { 1 } else { 0 };
    if eng.preferred_dark != next {
        eng.preferred_dark = next;
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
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
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    if css.len > 0 {
        eng.css_buf.append(css);
        eng.css_buf.push(10);
        let t0 = hokka_monotonic_us();
        css_compute_styles();
        eng.semantic_dirty = true;
        let t1 = hokka_monotonic_us();
        let n = layout_document(viewport_w);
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
    if css.len > 0 {
        eng.css_buf.append(css);
        eng.css_buf.push(10);
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
}

// Returns the number of <script> entries captured during HTML parsing [M:M3].
export fn hokka_script_count() -> u32 {
    eng.scripts.len as u32
}

// Returns 1 if script `idx` was declared with `type="module"`, else 0 [M:M3].
export fn hokka_script_is_module(idx: u32) -> u32 {
    guard idx < eng.script_flags.len else { return 0; }
    eng.script_flags[idx]
}

// Returns external src URL of script `idx` (empty for inline scripts).
export fn hokka_script_src(idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.name_len == 0 { return ""; }
    eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)]
}

// Returns inline or populated external source code of script `idx`.
export fn hokka_script_code(idx: u32) -> const u8[:] {
    guard idx < eng.scripts.len else { return ""; }
    let a .= eng.scripts[idx];
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Populates fetched external <script src> source code for script `idx` [M:M3].
export fn hokka_script_set_code(idx: u32, code: const u8[:]) -> u32 {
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

// Returns the CSS font-family list slice for Scene IR item `idx` [M:0.5.2§10b].
export fn hokka_scene_font_family(idx: u32) -> const u8[:] {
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
    eng.font_faces.len as u32
}

// Returns the family name for @font-face entry `idx`.
export fn hokka_font_face_family(idx: u32) -> const u8[:] {
    guard idx < eng.font_faces.len else { return ""; }
    let a .= eng.font_faces[idx];
    eng.text_buf[(a.name_off as i64)..((a.name_off + a.name_len) as i64)]
}

// Returns the src URL for @font-face entry `idx`.
export fn hokka_font_face_src(idx: u32) -> const u8[:] {
    guard idx < eng.font_faces.len else { return ""; }
    let a .= eng.font_faces[idx];
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Returns the number of <img> elements with src discovered during HTML parsing [M:M1c].
export fn hokka_image_count() -> u32 {
    eng.images.len as u32
}

// Returns the src URL slice for discovered <img> entry `idx`.
export fn hokka_image_src(idx: u32) -> const u8[:] {
    guard idx < eng.images.len else { return ""; }
    let im .= eng.images[idx];
    eng.text_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)]
}

// Records decoded image id, intrinsic dimensions and decoded variant dimensions
// (or failed=1) from the host decoder [M:Y8] [M:M1c].
export fn hokka_image_set_meta_decoded(idx: u32, img_id: u32, nat_w: u32, nat_h: u32,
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
    hokka_image_set_meta_decoded(idx, img_id, nat_w, nat_h, nat_w, nat_h, failed);
}

// --- Semantic IR & diagnostic dumps ---

// Builds Semantic IR on demand and returns the semantic node count [M:0.5.2§10d].
export fn hokka_semantic_count() -> u32 {
    ensure_semantic();
    eng.semantic.len as u32
}

// Resolves an eN ref (N passed as a 64-bit handle) with its snapshot's
// ref_epoch. Returns 0 for hidden, detached, disabled, or obsolete refs.
export fn hokka_semantic_resolve_ref(epoch: u64, handle: u64) -> u64 {
    resolve_semantic_ref(epoch, handle)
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

// Returns Indexed DOM in html5lib tree-construction format (#96, #99).
export fn hokka_html5lib_tree_dump() -> const u8[:] {
    eng.out_buf.clear();
    let _ = format_html5lib_tree(eng, eng.out_buf);
    eng.out_buf[..]
}

// Runs the WHATWG HTML5 tokenizer and writes html5lib JSON array into eng.out_buf (#98).
// state_id: 0=data, 1=rcdata, 2=rawtext, 3=script, 4=plaintext, 5=cdata.
export fn hokka_html5lib_tokens(src: const u8[:], state_id: u32, last_tag: const u8[:]) -> const u8[:] {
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
    eng.nodes[dense].html_tag = lookup_html_tag(tag_name(tag));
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

// Finds first live element by `id` attribute; returns generational handle or 0 [M:M3].
export fn hokka_dom_get_by_id(id: const u8[:]) -> u64 {
    find_element_by_id(id)
}

// Finds first live element matching CSS selector (`#id`, `.class`, or `tag`); returns handle or 0 [M:M3].
export fn hokka_dom_query_selector(sel: const u8[:]) -> u64 {
    for i in eng.nodes.len {
        if eng.nodes[i].kind != NODE_ELEMENT { continue; }
        if (eng.nodes[i].flags & (NODE_FLAG_DEAD | NODE_FLAG_DETACHED)) != 0 { continue; }
        if match_selector(i as u32, sel) {
            return node_handle(i as u32);
        }
    }
    0
}

// Creates a new element node by tag name string (e.g. "div", "p") and returns its handle [M:M3].
export fn hokka_dom_create_by_name(tag_str: const u8[:]) -> u64 {
    let tag = lookup_tag(tag_str);
    let dense = alloc_node(NODE_ELEMENT, tag);
    eng.nodes[dense].html_tag = lookup_html_tag(tag_str);
    node_handle(dense)
}

// Appends `child_h` as the last child of `parent_h` (unlinking from any old parent first) [M:M3].
export fn hokka_dom_append_child(parent_h: u64, child_h: u64) -> u32 {
    let p = resolve_handle(parent_h);
    let c = resolve_handle(child_h);
    guard p != NONE_U32 && c != NONE_U32 && p != c else { return 0; }
    if eng.nodes[c].parent != NONE_U32 { let _ = unlink_node(c); }
    append_child(p, c);
    1
}

// Returns the textContent of handle `h` in eng.out_buf [M:M3].
export fn hokka_dom_get_text(h: u64) -> const u8[:] {
    eng.out_buf.clear();
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return ""; }
    collect_raw_text(d);
    eng.out_buf[..]
}

// Sets the textContent of handle `h`, invalidating layout and Semantic IR [M:M3].
export fn hokka_dom_set_text(h: u64, txt: const u8[:]) -> u32 {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return 0; }
    if set_node_text(d, txt) { 1 } else { 0 }
}

// Gets attribute `name` on handle `h` (exact match) [M:M3].
export fn hokka_dom_get_attr(h: u64, name: const u8[:]) -> const u8[:] {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return ""; }
    let a = find_attr_exact(d, name);
    if a.val_len == 0 { return ""; }
    eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)]
}

// Sets attribute `name` to `val` on handle `h`, invalidating style/layout [M:M3].
export fn hokka_dom_set_attr(h: u64, name: const u8[:], val: const u8[:]) -> u32 {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return 0; }
    if set_attr(d, name, val, lookup_atom(eng, name)) { 1 } else { 0 }
}

// Returns the element tag name or processing instruction target for handle `h` [M:M3].
export fn hokka_dom_tag_name(h: u64) -> const u8[:] {
    let d = resolve_handle(h);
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
    if eng.doc_root == NONE_U32 { return 0; }
    node_handle(eng.doc_root)
}

// Creates any DOM node kind (Document/Element/Text/Comment/Doctype/Fragment/PI) [M:I6].
export fn hokka_dom_create_node(kind: u32, name: const u8[:], data: const u8[:]) -> u64 {
    let k = kind as u8;
    var tag: u16 = TAG_UNKNOWN;
    if k == NODE_ELEMENT {
        tag = lookup_tag(name);
    }
    let dense = alloc_node(k, tag);
    if k == NODE_ELEMENT {
        if name.len > 0 { let _ = set_node_data(dense, name); }
    } else if k == NODE_PI || k == NODE_TEXT || k == NODE_COMMENT {
        if data.len > 0 { let _ = set_node_data(dense, data); }
    } else if data.len > 0 {
        let _ = set_node_data(dense, data);
    } else if name.len > 0 {
        let _ = set_node_data(dense, name);
    }
    node_handle(dense)
}

// Multiplexed DOM node metadata query (op: 0=kind, 1=parent, 2=first, 3=last, 4=prev, 5=next, 6=attr_count).
export fn hokka_dom_node_info(h: u64, op: u32) -> u64 {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return 0; }
    let n .= eng.nodes[d];
    if op == 0 { return n.kind as u64; }
    if op == 1 { return if n.parent == NONE_U32 { 0 } else { node_handle(n.parent) }; }
    if op == 2 { return if n.first_child == NONE_U32 { 0 } else { node_handle(n.first_child) }; }
    if op == 3 { return if n.last_child == NONE_U32 { 0 } else { node_handle(n.last_child) }; }
    if op == 4 { return if n.prev_sibling == NONE_U32 { 0 } else { node_handle(n.prev_sibling) }; }
    if op == 5 { return if n.next_sibling == NONE_U32 { 0 } else { node_handle(n.next_sibling) }; }
    if op == 6 { return n.attr_count as u64; }
    0
}

// Multiplexed DOM tree mutation (op: 0=insert_before, 1=remove_child, 2=contains).
export fn hokka_dom_tree_op(op: u32, parent_h: u64, child_h: u64, ref_h: u64) -> u32 {
    let p = resolve_handle(parent_h);
    let c = resolve_handle(child_h);
    guard p != NONE_U32 && c != NONE_U32 else { return 0; }
    if op == 0 {
        let r = if ref_h == 0 { NONE_U32 } else { resolve_handle(ref_h) };
        if ref_h != 0 && r == NONE_U32 { return 0; }
        return if insert_before_node(p, c, r) { 1 } else { 0 };
    }
    if op == 1 {
        if eng.nodes[c].parent != p { return 0; }
        return if unlink_node(c) { 1 } else { 0 };
    }
    if op == 2 {
        return if contains_node(p, c) { 1 } else { 0 };
    }
    0
}

// Tree-order case-sensitive getElementById rooted at `root_h` (Document or DocumentFragment).
export fn hokka_dom_find_by_id_in(root_h: u64, id: const u8[:]) -> u64 {
    if id.len == 0 { return 0; }
    let r = resolve_handle(root_h);
    guard r != NONE_U32 else { return 0; }
    find_element_by_id_in(r, id)
}

// Multiplexed attribute presence/removal (op: 0=has_attr, 1=remove_attr).
export fn hokka_dom_attr_mut(op: u32, h: u64, name: const u8[:]) -> u32 {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return 0; }
    if op == 0 { return if has_attr(d, name) { 1 } else { 0 }; }
    if op == 1 { return if remove_attr(d, name) { 1 } else { 0 }; }
    0
}

// Multiplexed attribute enumeration (op: 0=name at idx, 1=val at idx).
export fn hokka_dom_attr_at(op: u32, h: u64, idx: u32) -> const u8[:] {
    let d = resolve_handle(h);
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
export fn hokka_dom_data_op(op: u32, h: u64, data: const u8[:]) -> const u8[:] {
    let d = resolve_handle(h);
    guard d != NONE_U32 else { return ""; }
    if op == 1 {
        let _ = set_node_data(d, data);
        return "";
    }
    if op == 2 {
        // Recompute styles & layout if scene is empty, then find bounding box for `d`.
        if eng.scene.len == 0 {
            css_compute_styles();
            eng.semantic_dirty = true;
            let _ = layout_document(eng.viewport_w);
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
    let vw = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    let vp_changed = vw != eng.viewport_w;
    eng.viewport_w = vw;
    if eng.style_dirty || vp_changed || eng.styles.len == 0 {
        css_compute_styles();
        eng.semantic_dirty = true;
    }
    if eng.scene_dirty || vp_changed {
        return layout_document(viewport_w);
    }
    eng.scene.len as u32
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

// --- M4 Tab Lifecycle & Hokka Resource Ledger ---

// Registers a tab in Active state with its initial GPU surface byte estimate [M:HOKKA_LEDGER].
export fn hokka_tab_register(gpu_surface_bytes: u64) -> u32 {
    tab_register(gpu_surface_bytes)
}

// Transitions `tab_id` to `new_state` (0=Active, 1=KeepAlive, 2=Frozen, 3=OnDisk, 4=Discarded) [M:M4].
export fn hokka_tab_transition(tab_id: u32, new_state: u8) -> u32 {
    tab_transition(tab_id, new_state)
}

// Returns the current lifecycle state of `tab_id` [M:M4].
export fn hokka_tab_state(tab_id: u32) -> u8 {
    tab_get_state(tab_id)
}

// Returns the human-readable lifecycle reason for `tab_id` [M:M4].
export fn hokka_tab_reason(tab_id: u32) -> const u8[:] {
    tab_get_reason(tab_id)
}

// Sets a specific lifecycle reason code on `tab_id` [M:M4].
export fn hokka_tab_set_reason(tab_id: u32, reason: u8) -> u32 {
    tab_set_reason(tab_id, reason)
}

// Returns accounted GPU surface bytes for `tab_id` [M:HOKKA_LEDGER].
export fn hokka_tab_gpu_bytes(tab_id: u32) -> u64 {
    tab_get_gpu_bytes(tab_id)
}

// Sets accounted GPU surface bytes for `tab_id` [M:HOKKA_LEDGER].
export fn hokka_tab_set_gpu_bytes(tab_id: u32, bytes: u64) -> u32 {
    tab_set_gpu_bytes(tab_id, bytes)
}

// Transitions all background Active tabs to Frozen, leaving active_tab_id and KeepAlive awake [M:M4].
export fn hokka_tabs_sleep_background(active_tab_id: u32) -> u32 {
    tabs_sleep_background(active_tab_id)
}

// Returns total accounted core + GPU bytes in Hokka's ledger [M:HOKKA_LEDGER].
export fn hokka_ledger_total_bytes() -> u64 {
    ledger_total_bytes()
}

// Returns the live Hokka Resource Ledger serialized as JSON [M:HOKKA_LEDGER].
export fn hokka_ledger_json() -> const u8[:] {
    ledger_to_json();
    eng.out_buf[..]
}
