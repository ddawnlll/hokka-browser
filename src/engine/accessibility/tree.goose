// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Iterative Accessibility Tree builder (`root struct A11yTree`) with hybrid
// leaf-text folding, mixed-inline `Text` nodes, ACCNAME 1.2 resolution, and
// sequential interactive `e1..eN` ref mapping back to `Engine`.

import std;
import base.character_encoding.utf8;
import engine.css.tokenizer;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;
import engine.css.values;
import engine.css.style;
import engine.accessibility.roles;

const MAX_LABELLEDBY_REFS:  i64 = 64;
const A11Y_WORK_SKIP_LABEL: u8  = 1 << 0;
const A11Y_WORK_VIS_HIDDEN: u8  = 1 << 1;

struct A11yNode {
    parent:       u32      = NONE_U32,
    first_child:  u32      = NONE_U32,
    last_child:   u32      = NONE_U32,
    next_sibling: u32      = NONE_U32,
    dom_node:     u32      = NONE_U32,
    ref_id:       u32      = 0, // 0 = non-interactive, 1..N = e1..eN
    role:         A11yRole = A11yRole.Generic,
    level:        u8       = 0,
    flags:        u16      = 0,
    name_start:   u32      = 0,
    name_len:     u32      = 0,
    value_start:  u32      = 0,
    value_len:    u32      = 0,
    href_start:   u32      = 0,
    href_len:     u32      = 0,
    pending_ws:   bool     = false,
}

root struct A11yTree {
    nodes:      A11yNode[>..] = [],
    ref_to_dom: u32[>..]      = [],
    text_buf:   u8[>..]       = [],
}

fn a11y_str(tree: const A11yTree&, start: u32, slen: u32) -> const u8[:] {
    let s: i64 = start;
    let e = s + slen;
    guard s >= 0 && e <= tree.text_buf.len else { return ""; }
    return tree.text_buf[s..e];
}

fn resolve_a11y_ref(tree: const A11yTree&, ref_id: u32) -> u32 {
    guard ref_id >= 1 else { return NONE_U32; }
    let idx: i64 = ref_id - 1;
    guard idx < tree.ref_to_dom.len else { return NONE_U32; }
    return tree.ref_to_dom[idx];
}

fn a11y_push_str(
    tree:   A11yTree&,
    limits: const SandboxLimits&,
    s:      const u8[:],
) -> u32, u32, AnserError {
    let max_b: i64 = limits.max_text_bytes;
    guard tree.text_buf.len + s.len <= max_b else {
        return 0, 0, AnserError.TextLimitExceeded;
    }
    let start = tree.text_buf.len as! u32;
    if s.len > 0 {
        tree.text_buf.append(s);
    }
    return start, s.len as! u32, AnserError.Ok;
}

fn a11y_append_collapsed_ws(raw: const u8[:], out: u8[>..]&) {
    var in_ws = out.len == 0;
    var need_space = out.len > 0 && !is_ascii_whitespace(out[out.len - 1]);
    var wrote_any = false;
    for b in raw {
        if is_ascii_whitespace(b) {
            if wrote_any { in_ws = true; }
        } else {
            if !wrote_any {
                if need_space && out.len > 0 { out.push(' '); }
                wrote_any = true;
            } else if in_ws {
                out.push(' ');
            }
            out.push(b);
            in_ws = false;
        }
    }
}

fn a11y_append_child(tree: A11yTree&, parent: u32, child: u32) {
    tree.nodes[child].parent = parent;
    tree.nodes[child].next_sibling = NONE_U32;
    let last = tree.nodes[parent].last_child;
    if last != NONE_U32 {
        tree.nodes[last].next_sibling = child;
    } else {
        tree.nodes[parent].first_child = child;
    }
    tree.nodes[parent].last_child = child;
}

// Iteratively collects visible collapsed text under `root_id`, optionally
// skipping form controls (used when extracting `<label>` text).
fn a11y_collect_visible_text(
    doc:           const Engine&,
    styles:        const StyleTree&,
    root_id:       u32,
    skip_controls: bool,
    out:           u8[>..]&,
) {
    guard root_id < doc.nodes.len else { return; }
    let max_b: i64 = doc.limits.max_text_bytes;
    var cur = doc.nodes[root_id].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if out.len > max_b { return; }
        let nd = doc.nodes[cur];
        var descend = true;
        if nd.kind == NODE_ELEMENT {
            if a11y_is_element_pruned_styled(doc, styles, cur) {
                descend = false;
            } else if a11y_is_visibility_hidden(styles, cur) {
                // Hidden element contributes no direct text, but visible descendants may revive.
                descend = true;
            } else if skip_controls && nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.Input || nd.html_tag == HtmlTag.Select
                    || nd.html_tag == HtmlTag.Textarea || nd.html_tag == HtmlTag.Button)
            {
                descend = false;
            } else if nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Img {
                let alt, ok = get_attr(doc, cur, ATTR_ALT);
                if ok && alt.len > 0 { a11y_append_collapsed_ws(alt, out); }
                descend = false;
            } else {
                let al, al_ok = get_attr(doc, cur, ATTR_ARIA_LABEL);
                if al_ok && css_trim_ws(al).len > 0 {
                    a11y_append_collapsed_ws(al, out);
                    descend = false;
                }
            }
        } else if nd.kind == NODE_TEXT {
            let par = nd.parent;
            if !(par != NONE_U32 && a11y_is_visibility_hidden(styles, par)) {
                a11y_append_collapsed_ws(node_text_slice(doc, cur), out);
            }
            descend = false;
        } else {
            descend = false;
        }

        if descend && nd.first_child != NONE_U32 && depth < doc.limits.max_depth {
            cur = nd.first_child;
            depth += 1;
            continue;
        }
        while cur != root_id && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return; }
        }
        if cur == root_id { break; }
        cur = doc.nodes[cur].next_sibling;
    }
}

// Indexes reachable elements rooted at `doc.doc_root` so inert `<template>`
// `DocumentFragment` subtrees and detached nodes never leak into A11y lookups.
fn a11y_index_reachable_dom(
    doc:         const Engine&,
    id_nodes:    u32[>..]&,
    label_nodes: u32[>..]&,
    title_out:   u8[>..]&,
) {
    if title_out.len > 0 { title_out.clear(); }
    guard doc.doc_root < doc.nodes.len else { return; }
    var empty_styles = StyleTree { .. };
    var cur = doc.nodes[doc.doc_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        let nd = doc.nodes[cur];
        if nd.kind == NODE_ELEMENT {
            if title_out.len == 0 && nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Title {
                a11y_collect_visible_text(doc, empty_styles, cur, false, title_out);
            }
            if tb_has_attr(doc, cur, ATTR_ID) {
                id_nodes.push(cur);
            }
            if nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Label
                && tb_has_attr(doc, cur, ATTR_FOR)
            {
                label_nodes.push(cur);
            }
        }
        if nd.first_child != NONE_U32 && depth < doc.limits.max_depth {
            cur = nd.first_child;
            depth += 1;
            continue;
        }
        while cur != doc.doc_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return; }
        }
        if cur == doc.doc_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
}

fn a11y_find_by_id(doc: const Engine&, id_nodes: const u32[:], target_id: const u8[:]) -> u32 {
    guard target_id.len > 0 else { return NONE_U32; }
    for nid in id_nodes {
        let v, ok = get_attr(doc, nid, ATTR_ID);
        if ok && v == target_id { return nid; }
    }
    return NONE_U32;
}

fn a11y_find_label_for(
    doc:         const Engine&,
    label_nodes: const u32[:],
    target_id:   const u8[:],
) -> u32 {
    guard target_id.len > 0 else { return NONE_U32; }
    for nid in label_nodes {
        let v, ok = get_attr(doc, nid, ATTR_FOR);
        if ok && v == target_id { return nid; }
    }
    return NONE_U32;
}

fn a11y_find_enclosing_label(doc: const Engine&, node_id: u32) -> u32 {
    var cur = doc.nodes[node_id].parent;
    var steps: u32 = 0;
    while cur != NONE_U32 && steps < doc.limits.max_depth {
        if doc.nodes[cur].kind == NODE_ELEMENT && doc.nodes[cur].ns == Namespace.Html
            && doc.nodes[cur].html_tag == HtmlTag.Label
        {
            return cur;
        }
        cur = doc.nodes[cur].parent;
        steps += 1;
    }
    return NONE_U32;
}

fn a11y_is_labelable_control(doc: const Engine&, node_id: u32) -> bool {
    let nd = doc.nodes[node_id];
    guard nd.ns == Namespace.Html else { return false; }
    return nd.html_tag == HtmlTag.Input || nd.html_tag == HtmlTag.Textarea
        || nd.html_tag == HtmlTag.Select || nd.html_tag == HtmlTag.Button;
}

// Checks whether a `<label>` contains a nested labelable control (used to skip
// redundant raw label text when the control already adopts that name).
fn a11y_label_wraps_control(doc: const Engine&, label_id: u32) -> bool {
    var cur = doc.nodes[label_id].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if doc.nodes[cur].kind == NODE_ELEMENT && a11y_is_labelable_control(doc, cur) {
            return true;
        }
        let ch = doc.nodes[cur].first_child;
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != label_id && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return false; }
        }
        if cur == label_id { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return false;
}

// Returns true if any non-pruned visible descendant element has a non-Generic role,
// explicit non-negative tabindex, or explicit ARIA label (preventing leaf-text folding).
fn a11y_has_semantic_descendant(
    doc:     const Engine&,
    styles:  const StyleTree&,
    root_id: u32,
) -> bool {
    var cur = doc.nodes[root_id].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        let nd = doc.nodes[cur];
        var descend = false;
        if nd.kind == NODE_ELEMENT && !a11y_is_element_pruned_styled(doc, styles, cur) {
            if a11y_is_visibility_hidden(styles, cur) {
                descend = true;
            } else {
                let role, _, pruned = resolve_element_role(doc, cur);
                if !pruned {
                    if role != A11yRole.Generic { return true; }
                    let ti, has_ti = parse_tabindex_attr(doc, cur);
                    if has_ti && ti >= 0 { return true; }
                    let al, al_ok = get_attr(doc, cur, ATTR_ARIA_LABEL);
                    if al_ok && css_trim_ws(al).len > 0 { return true; }
                    let alb, alb_ok = get_attr(doc, cur, ATTR_ARIA_LABELLEDBY);
                    if alb_ok && css_trim_ws(alb).len > 0 { return true; }
                    descend = true;
                }
            }
        }
        if descend && nd.first_child != NONE_U32 && depth < doc.limits.max_depth {
            cur = nd.first_child;
            depth += 1;
            continue;
        }
        while cur != root_id && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return false; }
        }
        if cur == root_id { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return false;
}

fn a11y_compute_explicit_name(
    doc:         const Engine&,
    styles:      const StyleTree&,
    id_nodes:    const u32[:],
    label_nodes: const u32[:],
    node_id:     u32,
    role:        A11yRole,
    scratch:     u8[>..]&,
) {
    if scratch.len > 0 { scratch.clear(); }
    let max_b: i64 = doc.limits.max_text_bytes;
    var empty_styles = StyleTree { .. };

    // 1. aria-labelledby (capped at MAX_LABELLEDBY_REFS and max_text_bytes)
    let lb, lb_ok = get_attr(doc, node_id, ATTR_ARIA_LABELLEDBY);
    let lbn = lb.len;
    if lb_ok && lbn > 0 {
        var i:    i64 = 0;
        var refs: i64 = 0;
        while i < lbn && refs < MAX_LABELLEDBY_REFS {
            if scratch.len > max_b { break; }
            while i < lbn && is_ascii_whitespace(lb[i]) { i += 1; }
            let start = i;
            while i < lbn && !is_ascii_whitespace(lb[i]) { i += 1; }
            if i > start {
                refs += 1;
                let ref_dom = a11y_find_by_id(doc, id_nodes, lb[start..i]);
                if ref_dom != NONE_U32 {
                    a11y_collect_visible_text(doc, empty_styles, ref_dom, false, scratch);
                }
            }
        }
        if scratch.len > 0 { return; }
    }

    // 2. aria-label
    let al, al_ok = get_attr(doc, node_id, ATTR_ARIA_LABEL);
    if al_ok {
        a11y_append_collapsed_ws(al, scratch);
        if scratch.len > 0 { return; }
    }

    // 3. Associated <label for="id"> or enclosing <label>
    if a11y_is_labelable_control(doc, node_id) {
        let id_v, id_ok = get_attr(doc, node_id, ATTR_ID);
        if id_ok && id_v.len > 0 {
            let lbl = a11y_find_label_for(doc, label_nodes, id_v);
            if lbl != NONE_U32 {
                a11y_collect_visible_text(doc, styles, lbl, true, scratch);
                if scratch.len > 0 { return; }
            }
        }
        let enc_lbl = a11y_find_enclosing_label(doc, node_id);
        if enc_lbl != NONE_U32 {
            a11y_collect_visible_text(doc, styles, enc_lbl, true, scratch);
            if scratch.len > 0 { return; }
        }
    }

    // 4. Native attributes (alt / submit value / placeholder)
    if role == A11yRole.Img {
        let alt, ok = get_attr(doc, node_id, ATTR_ALT);
        if ok {
            a11y_append_collapsed_ws(alt, scratch);
            if scratch.len > 0 { return; }
        }
    }
    if doc.nodes[node_id].ns == Namespace.Html && doc.nodes[node_id].html_tag == HtmlTag.Input {
        if role == A11yRole.Button {
            let vv, ok = get_attr(doc, node_id, ATTR_VALUE);
            if ok {
                a11y_append_collapsed_ws(vv, scratch);
                if scratch.len > 0 { return; }
            }
        }
        let ph, ph_ok = get_attr(doc, node_id, ATTR_PLACEHOLDER);
        if ph_ok {
            a11y_append_collapsed_ws(ph, scratch);
            if scratch.len > 0 { return; }
        }
    }
}

fn a11y_compute_flags(doc: const Engine&, node_id: u32) -> u16 {
    var f: u16 = 0;
    if tb_has_attr(doc, node_id, ATTR_DISABLED) {
        f |= A11Y_FLAG_DISABLED;
    } else {
        let ad, ok = get_attr(doc, node_id, ATTR_ARIA_DISABLED);
        if ok && ascii_eq_ignore_case(css_trim_ws(ad), "true") {
            f |= A11Y_FLAG_DISABLED;
        }
    }
    if tb_has_attr(doc, node_id, ATTR_CHECKED) {
        f |= A11Y_FLAG_CHECKED;
    } else {
        let ac, ok = get_attr(doc, node_id, ATTR_ARIA_CHECKED);
        if ok {
            let v = css_trim_ws(ac);
            if ascii_eq_ignore_case(v, "true") { f |= A11Y_FLAG_CHECKED; }
            else if ascii_eq_ignore_case(v, "mixed") { f |= A11Y_FLAG_CHECKED_MIXED; }
        }
    }
    if tb_has_attr(doc, node_id, ATTR_SELECTED) {
        f |= A11Y_FLAG_SELECTED;
    } else {
        let asel, ok = get_attr(doc, node_id, ATTR_ARIA_SELECTED);
        if ok && ascii_eq_ignore_case(css_trim_ws(asel), "true") {
            f |= A11Y_FLAG_SELECTED;
        }
    }
    let ae, ae_ok = get_attr(doc, node_id, ATTR_ARIA_EXPANDED);
    if ae_ok {
        let v = css_trim_ws(ae);
        if ascii_eq_ignore_case(v, "true") { f |= A11Y_FLAG_EXPANDED; }
        else if ascii_eq_ignore_case(v, "false") { f |= A11Y_FLAG_COLLAPSED; }
    } else if doc.nodes[node_id].ns == Namespace.Html && doc.nodes[node_id].html_tag == HtmlTag.Details {
        if tb_has_attr(doc, node_id, ATTR_OPEN) {
            f |= A11Y_FLAG_EXPANDED;
        } else {
            f |= A11Y_FLAG_COLLAPSED;
        }
    }
    let ap, ap_ok = get_attr(doc, node_id, ATTR_ARIA_PRESSED);
    if ap_ok && ascii_eq_ignore_case(css_trim_ws(ap), "true") {
        f |= A11Y_FLAG_PRESSED;
    }
    if tb_has_attr(doc, node_id, ATTR_REQUIRED) { f |= A11Y_FLAG_REQUIRED; }
    if tb_has_attr(doc, node_id, ATTR_READONLY) { f |= A11Y_FLAG_READONLY; }
    let acur, acur_ok = get_attr(doc, node_id, ATTR_ARIA_CURRENT);
    if acur_ok {
        let v = css_trim_ws(acur);
        if v.len > 0 && !ascii_eq_ignore_case(v, "false") {
            f |= A11Y_FLAG_CURRENT;
        }
    }
    return f;
}

fn a11y_emit_text_leaf(
    tree:        A11yTree&,
    limits:      const SandboxLimits&,
    a11y_parent: u32,
    dom_node:    u32,
    raw:         const u8[:],
    scratch:     u8[>..]&,
) -> AnserError {
    if scratch.len > 0 { scratch.clear(); }
    a11y_append_collapsed_ws(raw, scratch);
    let starts_ws = raw.len > 0 && is_ascii_whitespace(raw[0]);
    let ends_ws = raw.len > 0 && is_ascii_whitespace(raw[raw.len - 1]);

    if scratch.len == 0 {
        if raw.len > 0 && tree.nodes[a11y_parent].last_child != NONE_U32 {
            tree.nodes[a11y_parent].pending_ws = true;
        }
        return AnserError.Ok;
    }

    let max_b: i64 = limits.max_text_bytes;
    let last = tree.nodes[a11y_parent].last_child;
    if last != NONE_U32 && tree.nodes[last].role == A11yRole.Text {
        let need_sp = tree.nodes[a11y_parent].pending_ws || starts_ws;
        let sp_len: i64 = if need_sp { 1 } else { 0 };
        let old_s:  i64 = tree.nodes[last].name_start;
        let old_l:  i64 = tree.nodes[last].name_len;
        if old_s + old_l == tree.text_buf.len {
            guard tree.text_buf.len + sp_len + scratch.len <= max_b else {
                return AnserError.TextLimitExceeded;
            }
            if need_sp {
                tree.text_buf.push(' ');
                tree.nodes[last].name_len += 1;
            }
            tree.text_buf.append(scratch[..]);
            tree.nodes[last].name_len += scratch.len as! u32;
        } else {
            guard tree.text_buf.len + old_l + sp_len + scratch.len <= max_b else {
                return AnserError.TextLimitExceeded;
            }
            let ns = tree.text_buf.len as! u32;
            for i in old_l { tree.text_buf.push(tree.text_buf[old_s + i]); }
            if need_sp { tree.text_buf.push(' '); }
            tree.text_buf.append(scratch[..]);
            tree.nodes[last].name_start = ns;
            tree.nodes[last].name_len = (tree.text_buf.len - ns) as! u32;
        }
        tree.nodes[a11y_parent].pending_ws = ends_ws;
        return AnserError.Ok;
    }

    let max_n: i64 = limits.max_nodes;
    guard tree.nodes.len < max_n else { return AnserError.NodeLimitExceeded; }
    let ns, nl, serr = a11y_push_str(tree, limits, scratch[..]);
    guard serr == AnserError.Ok else { return serr; }
    let nid = tree.nodes.len as! u32;
    tree.nodes.push(A11yNode {
        dom_node:   dom_node,
        role:       A11yRole.Text,
        name_start: ns,
        name_len:   nl,
    });
    a11y_append_child(tree, a11y_parent, nid);
    tree.nodes[a11y_parent].pending_ws = ends_ws;
    return AnserError.Ok;
}

struct A11yWork {
    dom_node:    u32 = NONE_U32,
    a11y_parent: u32 = 0,
    depth:       u32 = 0,
    work_flags:  u8  = 0,
}

fn a11y_push_children_rev(
    doc:         const Engine&,
    dom_parent:  u32,
    a11y_parent: u32,
    depth:       u32,
    work_flags:  u8,
    stack:       A11yWork[>..]&,
) {
    var ch = doc.nodes[dom_parent].last_child;
    while ch != NONE_U32 {
        stack.push(A11yWork {
            dom_node:    ch,
            a11y_parent: a11y_parent,
            depth:       depth,
            work_flags:  work_flags,
        });
        ch = doc.nodes[ch].prev_sibling;
    }
}

fn build_a11y_tree_impl(
    doc:    const Engine&,
    styles: const StyleTree&,
    tree:   A11yTree&,
) -> AnserError {
    if tree.nodes.len > 0 { tree.nodes.clear(); }
    if tree.ref_to_dom.len > 0 { tree.ref_to_dom.clear(); }
    if tree.text_buf.len > 0 { tree.text_buf.clear(); }
    guard doc.doc_root < doc.nodes.len else { return AnserError.Ok; }
    let max_n: i64 = doc.limits.max_nodes;
    guard max_n >= 1 else { return AnserError.NodeLimitExceeded; }

    var id_nodes:    u32[>..] = [];
    var label_nodes: u32[>..] = [];
    var scratch:     u8[>..]  = [];
    var val_scratch: u8[>..]  = [];
    a11y_index_reachable_dom(doc, id_nodes, label_nodes, scratch);

    let ts, tl, terr = a11y_push_str(tree, doc.limits, scratch[..]);
    guard terr == AnserError.Ok else { return terr; }
    tree.nodes.push(A11yNode {
        dom_node:   doc.doc_root,
        role:       A11yRole.Engine,
        name_start: ts,
        name_len:   tl,
    });

    var stack: A11yWork[>..] = [];
    a11y_push_children_rev(doc, doc.doc_root, 0, 1, 0, stack);

    while stack.len > 0 {
        let item = stack[stack.len - 1];
        stack.pop();
        let did = item.dom_node;
        guard did < doc.nodes.len else { continue; }
        let nd = doc.nodes[did];

        if nd.kind == NODE_TEXT {
            if (item.work_flags & (A11Y_WORK_SKIP_LABEL | A11Y_WORK_VIS_HIDDEN)) == 0 {
                let lerr = a11y_emit_text_leaf(
                    tree,
                    doc.limits,
                    item.a11y_parent,
                    did,
                    node_text_slice(doc, did),
                    scratch,
                );
                guard lerr == AnserError.Ok else { return lerr; }
            }
            continue;
        }
        if nd.kind != NODE_ELEMENT { continue; }
        if a11y_is_element_pruned_styled(doc, styles, did) { continue; }

        // CSS `visibility: hidden|collapse`: omit this element and direct text,
        // but descend so `visibility: visible` children revive cleanly.
        if a11y_is_visibility_hidden(styles, did) {
            if item.depth < doc.limits.max_depth {
                a11y_push_children_rev(
                    doc,
                    did,
                    item.a11y_parent,
                    item.depth + 1,
                    item.work_flags | A11Y_WORK_VIS_HIDDEN,
                    stack,
                );
            }
            continue;
        }

        let role, level, pruned_el = resolve_element_role(doc, did);
        if pruned_el { continue; }

        let ti, has_ti = parse_tabindex_attr(doc, did);
        let focusable = has_ti && ti >= 0;
        let flags = a11y_compute_flags(doc, did);
        a11y_compute_explicit_name(doc, styles, id_nodes[..], label_nodes[..], did, role, scratch);

        // Flatten pure generic wrappers (<div>, <span>, <label>, role=none) unless
        // explicitly focusable (`tabindex >= 0`) or explicitly named.
        let base_child_flags = item.work_flags & A11Y_WORK_SKIP_LABEL;
        if role == A11yRole.Generic && !focusable && scratch.len == 0 {
            if item.depth < doc.limits.max_depth {
                var child_wf = base_child_flags;
                if nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Label
                    && (tb_has_attr(doc, did, ATTR_FOR) || a11y_label_wraps_control(doc, did))
                {
                    child_wf |= A11Y_WORK_SKIP_LABEL;
                }
                a11y_push_children_rev(doc, did, item.a11y_parent, item.depth + 1, child_wf, stack);
            }
            continue;
        }

        let has_sem_child = a11y_has_semantic_descendant(doc, styles, did);
        var folded = false;
        if !has_sem_child && a11y_role_allows_leaf_fold(role) {
            if scratch.len == 0 {
                a11y_collect_visible_text(doc, styles, did, false, scratch);
            }
            folded = true;
        }
        // Title attribute fallback when no explicit or leaf-folded name exists.
        if scratch.len == 0 {
            let tv, tok = get_attr(doc, did, ATTR_TITLE);
            if tok { a11y_append_collapsed_ws(tv, scratch); }
        }

        guard tree.nodes.len < max_n else { return AnserError.NodeLimitExceeded; }
        let ns, nl, nerr = a11y_push_str(tree, doc.limits, scratch[..]);
        guard nerr == AnserError.Ok else { return nerr; }

        // Extract href (for links) and value (for textboxes/combos/textarea).
        var hs: u32 = 0;
        var hl: u32 = 0;
        if role == A11yRole.Link {
            let hv, hok = get_attr(doc, did, ATTR_HREF);
            if hok && hv.len > 0 {
                let s, l, herr = a11y_push_str(tree, doc.limits, hv);
                guard herr == AnserError.Ok else { return herr; }
                hs = s;
                hl = l;
            }
        }
        var vs: u32 = 0;
        var vl: u32 = 0;
        if role == A11yRole.Textbox || role == A11yRole.Searchbox || role == A11yRole.Spinbutton {
            let vv, vok = get_attr(doc, did, ATTR_VALUE);
            if vok && vv.len > 0 {
                let s, l, verr = a11y_push_str(tree, doc.limits, vv);
                guard verr == AnserError.Ok else { return verr; }
                vs = s;
                vl = l;
            } else if nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Textarea {
                if val_scratch.len > 0 { val_scratch.clear(); }
                a11y_collect_visible_text(doc, styles, did, false, val_scratch);
                if val_scratch.len > 0 {
                    let s, l, verr = a11y_push_str(tree, doc.limits, val_scratch[..]);
                    guard verr == AnserError.Ok else { return verr; }
                    vs = s;
                    vl = l;
                }
                folded = true;
            }
        }

        // Interactive ref assignment: non-disabled widget roles or tabindex >= 0.
        var ref_id: u32 = 0;
        let is_disabled = (flags & A11Y_FLAG_DISABLED) != 0;
        if !is_disabled && (a11y_role_is_interactive(role) || focusable) {
            tree.ref_to_dom.push(did);
            ref_id = tree.ref_to_dom.len as! u32;
        }

        let aid = tree.nodes.len as! u32;
        tree.nodes.push(A11yNode {
            dom_node:    did,
            ref_id:      ref_id,
            role:        role,
            level:       level,
            flags:       flags,
            name_start:  ns,
            name_len:    nl,
            value_start: vs,
            value_len:   vl,
            href_start:  hs,
            href_len:    hl,
        });
        a11y_append_child(tree, item.a11y_parent, aid);
        tree.nodes[item.a11y_parent].pending_ws = false;

        if !folded && role != A11yRole.Img && item.depth < doc.limits.max_depth {
            a11y_push_children_rev(doc, did, aid, item.depth + 1, 0, stack);
        }
    }
    return AnserError.Ok;
}

// Builds a flat `A11yTree` from `doc` using lightweight inline style visibility fallback.
fn build_a11y_tree(doc: const Engine&, tree: A11yTree&) -> AnserError {
    var empty_styles = StyleTree { .. };
    return build_a11y_tree_impl(doc, empty_styles, tree);
}

// Builds a flat `A11yTree` from `doc` honoring computed CSS `display` and `visibility`
// from `styles`.
fn build_a11y_tree_styled(
    doc:    const Engine&,
    styles: const StyleTree&,
    tree:   A11yTree&,
) -> AnserError {
    return build_a11y_tree_impl(doc, styles, tree);
}
