// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors
//
// semantic_names.goose — accessible names over the one Indexed DOM.
// Adapts the name precedence, whitespace and label traversal from Anser
// a11y/tree.goose at 85c13db8757725d0ff38fe6c52f4c09fa806e843.
// Writes directly to Semantic IR's bounded text buffer [M:0.5.2§10d].

import a11y_roles;
import atoms;
import css_values;
import dom;
import html_dom;
import tags;
import types;
import utf8;

const MAX_SEMANTIC_LABEL_REFS: i64 = 64;

// True for a subtree excluded by markup or computed display.
fn semantic_prunes(node: u32) -> bool {
    let nd .= eng.nodes[node];
    if nd.kind != NODE_ELEMENT { return false; }
    let tag = nd.html_tag;
    if tag == HtmlTag.Script || tag == HtmlTag.Style || tag == HtmlTag.Template ||
       tag == HtmlTag.Head || tag == HtmlTag.Title || tag == HtmlTag.Meta || tag == HtmlTag.Link {
        return true;
    }
    let hidden, _ = semantic_attr(eng, node, ATTR_ARIA_HIDDEN);
    if ascii_eq_ignore_case(css_trim_ws(hidden), "true") || has_attr(node, "hidden") { return true; }
    if nd.tag == TAG_INPUT {
        let _, hidden_input = a11y_input_role(eng, node);
        if hidden_input { return true; }
    }
    eng.styles[nd.style_idx].display == DISPLAY_NONE
}

// True for this node's computed visibility; descendants can override it.
fn semantic_visibility_hidden(node: u32) -> bool {
    eng.styles[eng.nodes[node].style_idx].vis_hidden != 0
}

// Examines ancestors too: IDREFs can point inside a hidden subtree.
fn semantic_name_hidden(node: u32) -> bool {
    if semantic_visibility_hidden(node) { return true; }
    var cur = node;
    for _ in MAX_TREE_DEPTH {
        if cur == NONE_U32 { return false; }
        if semantic_prunes(cur) { return true; }
        cur = eng.nodes[cur].parent;
    }
    false
}

// Appends a trimmed, whitespace-collapsed contribution, bounded by the
// document text budget. Never cuts a UTF-8 sequence at the budget boundary.
fn append_semantic_name_text(raw: const u8[:], start: i64, space: bool&) {
    var i: i64 = 0;
    while i < raw.len {
        if is_ascii_whitespace(raw[i]) {
            space = eng.sem_text.len > start;
            i += 1;
            continue;
        }
        let gap = if space && eng.sem_text.len > start { 1 } else { 0 };
        let stop = i + eng.limits.max_text_bytes - eng.sem_text.len - gap;
        var end = i;
        while end < raw.len && end < stop && !is_ascii_whitespace(raw[end]) { end += 1; }
        let truncated = end < raw.len && end == stop;
        if truncated {
            while end > i && (raw[end] & 192) == 128 { end -= 1; }
        }
        if end == i { return; }
        if gap != 0 { eng.sem_text.push(' '); }
        eng.sem_text.append(raw[i..end]);
        if truncated { return; }
        i = end;
        space = false;
    }
}

// Starts an independent name contribution.
fn append_semantic_name(raw: const u8[:], start: i64) {
    var space = true;
    append_semantic_name_text(raw, start, space);
}

// Reads generated strings already materialized for Scene IR by the cascade.
fn append_semantic_generated(style: u32, start: i64, space: bool&) {
    guard style != NONE_U32 && style < eng.styles.len else { return; }
    let st .= eng.styles[style];
    if st.has_content != 0 && st.vis_hidden == 0 {
        let off: i64 = st.content_off;
        append_semantic_name_text(eng.text_buf[off..(off + st.content_len)], start, space);
    }
}

// Collects name-from-content. The labelled control itself is skipped in labels.
recursive fn collect_semantic_name_text(node: u32, skip: u32, start: i64, include_hidden: bool, depth: u32, space: bool&) {
    guard depth < MAX_TREE_DEPTH && node != skip else { return; }
    guard (eng.nodes[node].flags & NODE_FLAG_DEAD) == 0 else { return; }
    guard eng.sem_text.len < eng.limits.max_text_bytes else { return; }
    if eng.nodes[node].kind == NODE_TEXT {
        if include_hidden || !semantic_visibility_hidden(eng.nodes[node].parent) {
            append_semantic_name_text(node_text_slice(eng, node), start, space);
        }
        return;
    }
    if !include_hidden && semantic_prunes(node) { return; }
    if include_hidden || !semantic_visibility_hidden(node) {
        let label, _ = semantic_attr(eng, node, ATTR_ARIA_LABEL);
        let alt, _ = semantic_attr(eng, node, ATTR_ALT);
        let before = eng.sem_text.len;
        append_semantic_name_text(label, start, space);
        if eng.sem_text.len == before && eng.nodes[node].tag == TAG_IMG {
            append_semantic_name_text(alt, start, space);
        }
        if eng.sem_text.len > before { return; }
    }
    append_semantic_generated(eng.nodes[node].before_style, start, space);
    var child = eng.nodes[node].first_child;
    while child != NONE_U32 {
        collect_semantic_name_text(child, skip, start, include_hidden, depth + 1, space);
        child = eng.nodes[child].next_sibling;
    }
    append_semantic_generated(eng.nodes[node].after_style, start, space);
}

// Separates independent IDREF and native label contributions with a space.
fn collect_semantic_name(node: u32, skip: u32, start: i64, include_hidden: bool) {
    var space = true;
    collect_semantic_name_text(node, skip, start, include_hidden, 0, space);
}

// Indexes reachable native labels once in tree order using local scratch.
recursive fn index_semantic_labels(cur: u32, labels: u32[>..]&, depth: u32) {
    guard depth < MAX_TREE_DEPTH && labels.len < eng.limits.max_nodes else { return; }
    guard !semantic_prunes(cur) else { return; }
    if eng.nodes[cur].html_tag == HtmlTag.Label { labels.push(cur); }
    var child = eng.nodes[cur].first_child;
    while child != NONE_U32 {
        index_semantic_labels(child, labels, depth + 1);
        child = eng.nodes[child].next_sibling;
    }
}

// Reads associated native labels, including wrapping labels without `for`.
fn collect_semantic_labels(labels: const u32[:], control: u32, id: const u8[:], start: i64) {
    for label in labels {
        let target, explicit = semantic_attr(eng, label, ATTR_FOR);
        var matches = explicit && id.len > 0 && target == id;
        if !explicit {
            var ancestor = eng.nodes[control].parent;
            for _ in MAX_TREE_DEPTH {
                if ancestor == NONE_U32 { break; }
                if ancestor == label { matches = true; break; }
                ancestor = eng.nodes[ancestor].parent;
            }
        }
        if matches { collect_semantic_name(label, control, start, false); }
    }
}

// Resolves IDREFs once (including self-reference), in the supplied order.
// A hidden target includes its subtree; hidden descendants of visible targets
// stay excluded. Returns true even for an empty name if a target was valid.
fn append_semantic_idrefs(node: u32, start: i64) -> bool {
    let refs, _ = semantic_attr(eng, node, ATTR_ARIA_LABELLEDBY);
    var i: i64 = 0;
    var found = false;
    for _ in MAX_SEMANTIC_LABEL_REFS {
        while i < refs.len && is_ascii_whitespace(refs[i]) { i += 1; }
        if i == refs.len { break; }
        let first = i;
        while i < refs.len && !is_ascii_whitespace(refs[i]) { i += 1; }
        let target = resolve_handle(find_element_by_id(refs[first..i]));
        if target != NONE_U32 {
            found = true;
            collect_semantic_name(target, NONE_U32, start, semantic_name_hidden(target));
        }
    }
    found
}

// Applies donor ACCNAME precedence with Hokka's existing content folding.
fn append_semantic_accessible_name(node: u32, role: A11yRole, labels: const u32[:], start: i64) {
    if append_semantic_idrefs(node, start) { return; }
    let label, _ = semantic_attr(eng, node, ATTR_ARIA_LABEL);
    append_semantic_name(label, start);
    if eng.sem_text.len > start { return; }

    let nd .= eng.nodes[node];
    let input = nd.tag == TAG_INPUT;
    let labelable = input || nd.tag == TAG_TEXTAREA || nd.tag == TAG_BUTTON || nd.html_tag == HtmlTag.Select;
    if labelable {
        let id, _ = semantic_attr(eng, node, ATTR_ID);
        collect_semantic_labels(labels, node, id, start);
    }
    if eng.sem_text.len > start { return; }
    if role == A11yRole.Img || (input && role == A11yRole.Button) {
        let alt, has_alt = semantic_attr(eng, node, ATTR_ALT);
        if has_alt { append_semantic_name(alt, start); return; }
    }
    if input && role == A11yRole.Button {
        let value, _ = semantic_attr(eng, node, ATTR_VALUE);
        append_semantic_name(value, start);
    }
    if eng.sem_text.len == start && (a11y_role_allows_leaf_fold(role) || role == A11yRole.Blockquote || nd.tag == TAG_PRE) &&
       role != A11yRole.Generic {
        collect_semantic_name(node, NONE_U32, start, false);
    }
    if eng.sem_text.len > start { return; }
    if role != A11yRole.Generic {
        let title, _ = semantic_attr(eng, node, ATTR_TITLE);
        append_semantic_name(title, start);
    }
    if eng.sem_text.len == start && (input || nd.tag == TAG_TEXTAREA) {
        let placeholder, _ = semantic_attr(eng, node, ATTR_PLACEHOLDER);
        append_semantic_name(placeholder, start);
    }
}
