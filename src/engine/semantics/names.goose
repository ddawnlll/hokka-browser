// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors
//
// semantic_names.goose — accessible names over the one Indexed DOM.
// Adapts the name precedence, whitespace and label traversal from Anser
// a11y/tree.goose at 85c13db8757725d0ff38fe6c52f4c09fa806e843.
// Writes directly to Semantic IR's bounded text buffer [M:0.5.2§10d].

import engine.accessibility.roles;
import engine.document.atoms;
import engine.css.values;
import dictionary;
import engine.dom.tree;
import engine.html.dom;
import engine.html.tags;
import engine.document.types;
import base.character_encoding.utf8;

const MAX_SEMANTIC_LABEL_REFS: i64 = 64;

// Snapshot-local indexes. ID keys borrow DOM text; links borrow DOM indices.
struct SemanticLabel {
    node: u32,
    control: u32 = NONE_U32,
    next: u32 = NONE_U32,
}

// True for a subtree excluded by markup or computed display.
fn semantic_prunes(eng: Engine&, node: u32) -> bool {
    let nd .= eng.nodes[node];
    if nd.kind != NODE_ELEMENT { return false; }
    let tag = nd.html_tag;
    if tag == HtmlTag.Script || tag == HtmlTag.Style || tag == HtmlTag.Template ||
       tag == HtmlTag.Head || tag == HtmlTag.Title || tag == HtmlTag.Meta || tag == HtmlTag.Link {
        return true;
    }
    let hidden, _ = semantic_attr(eng, node, ATTR_ARIA_HIDDEN);
    if ascii_eq_ignore_case(css_trim_ws(hidden), "true") || has_attr(eng, node, "hidden") { return true; }
    if nd.tag == TAG_INPUT {
        let _, hidden_input = a11y_input_role(eng, node);
        if hidden_input { return true; }
    }
    eng.styles[nd.style_idx].display == DISPLAY_NONE
}

// True for this node's computed visibility; descendants can override it.
fn semantic_visibility_hidden(eng: Engine&, node: u32) -> bool {
    eng.styles[eng.nodes[node].style_idx].vis_hidden != 0
}

// Examines ancestors too: IDREFs can point inside a hidden subtree.
fn semantic_name_hidden(eng: Engine&, node: u32) -> bool {
    if semantic_visibility_hidden(eng, node) { return true; }
    var cur = node;
    for _ in MAX_TREE_DEPTH {
        if cur == NONE_U32 { return false; }
        if semantic_prunes(eng, cur) { return true; }
        cur = eng.nodes[cur].parent;
    }
    false
}

// Appends a trimmed, whitespace-collapsed contribution, bounded by the
// document text budget. Never cuts a UTF-8 sequence at the budget boundary.
fn append_semantic_name_text(eng: Engine&, raw: const u8[:], start: i64, space: bool&) {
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
fn append_semantic_name(eng: Engine&, raw: const u8[:], start: i64) {
    var space = true;
    append_semantic_name_text(eng, raw, start, space);
}

// Reads generated strings already materialized for Scene IR by the cascade.
fn append_semantic_generated(eng: Engine&, style: u32, start: i64, space: bool&) {
    guard style != NONE_U32 && style < eng.styles.len else { return; }
    let st .= eng.styles[style];
    if st.has_content != 0 && st.vis_hidden == 0 {
        let off: i64 = st.content_off;
        append_semantic_name_text(eng, eng.text_buf[off..(off + st.content_len)], start, space);
    }
}

// Collects name-from-content. The labelled control itself is skipped in labels.
recursive fn collect_semantic_name_text(eng: Engine&, node: u32, skip: u32, start: i64, include_hidden: bool, depth: u32, space: bool&) {
    guard depth < MAX_TREE_DEPTH && node != skip else { return; }
    guard (eng.nodes[node].flags & NODE_FLAG_DEAD) == 0 else { return; }
    guard eng.sem_text.len < eng.limits.max_text_bytes else { return; }
    if eng.nodes[node].kind == NODE_TEXT {
        if include_hidden || !semantic_visibility_hidden(eng, eng.nodes[node].parent) {
            append_semantic_name_text(eng, node_text_slice(eng, node), start, space);
        }
        return;
    }
    if !include_hidden && semantic_prunes(eng, node) { return; }
    if include_hidden || !semantic_visibility_hidden(eng, node) {
        let label, _ = semantic_attr(eng, node, ATTR_ARIA_LABEL);
        let alt, _ = semantic_attr(eng, node, ATTR_ALT);
        let before = eng.sem_text.len;
        append_semantic_name_text(eng, label, start, space);
        if eng.sem_text.len == before && eng.nodes[node].tag == TAG_IMG {
            append_semantic_name_text(eng, alt, start, space);
        }
        if eng.sem_text.len > before { return; }
    }
    append_semantic_generated(eng, eng.nodes[node].before_style, start, space);
    var child = eng.nodes[node].first_child;
    while child != NONE_U32 {
        collect_semantic_name_text(eng, child, skip, start, include_hidden, depth + 1, space);
        child = eng.nodes[child].next_sibling;
    }
    append_semantic_generated(eng, eng.nodes[node].after_style, start, space);
}

// Separates independent IDREF and native label contributions with a space.
fn collect_semantic_name(eng: Engine&, node: u32, skip: u32, start: i64, include_hidden: bool) {
    var space = true;
    collect_semantic_name_text(eng, node, skip, start, include_hidden, 0, space);
}

// Restricts native label associations to HTML labelable controls.
fn semantic_labelable(eng: Engine&, node: u32) -> bool {
    let nd .= eng.nodes[node];
    guard nd.ns == Namespace.Html else { return false; }
    if nd.tag == TAG_INPUT {
        let _, hidden = a11y_input_role(eng, node);
        return !hidden;
    }
    nd.tag == TAG_TEXTAREA || nd.tag == TAG_BUTTON || nd.html_tag == HtmlTag.Select
}

// Indexes the first element for each ID and the first labelable descendant of
// each implicit label. Visit hidden elements too: IDREF lookup is independent
// of the visibility of the target.
recursive fn index_semantic_names(eng: Engine&, 
    cur: u32, enclosing: u32, depth: u32, visited: u32&,
    ids: dictionary<const u8[:], u32>&, labels: SemanticLabel[>..]&,
) {
    guard depth < MAX_TREE_DEPTH && visited < eng.limits.max_nodes else { return; }
    visited += 1;
    let node .= eng.nodes[cur];
    var enclosing_label = enclosing;
    if node.kind == NODE_ELEMENT {
        let id, _ = semantic_attr(eng, cur, ATTR_ID);
        if id.len > 0 { let _ = ids.get_or_insert(id, cur); }
        if enclosing != NONE_U32 && labels[enclosing].control == NONE_U32 && semantic_labelable(eng, cur) {
            labels[enclosing].control = cur;
        }
        if node.ns == Namespace.Html && node.html_tag == HtmlTag.Label {
            enclosing_label = labels.len as u32;
            labels.push(SemanticLabel { node: cur, .. });
        }
    }
    var child = eng.nodes[cur].first_child;
    while child != NONE_U32 {
        index_semantic_names(eng, child, enclosing_label, depth + 1, visited, ids, labels);
        child = eng.nodes[child].next_sibling;
    }
}

// Associates each label once. Prepending in reverse DOM order preserves
// ordering when collecting multiple labels for one control.
fn link_semantic_labels(eng: Engine&, 
    ids: dictionary<const u8[:], u32>&, heads: dictionary<u32, u32>&,
    labels: SemanticLabel[>..]&,
) {
    for offset in labels.len {
        let i = (labels.len - 1 - offset) as u32;
        let label = labels[i].node;
        let target, explicit = semantic_attr(eng, label, ATTR_FOR);
        var control = labels[i].control;
        if explicit {
            control = NONE_U32;
            let found_control = ids.get(target);
            if found_control { control = found_control; }
        }
        if control != NONE_U32 && semantic_labelable(eng, control) && !semantic_name_hidden(eng, label) {
            var next_label = NONE_U32;
            let head = heads.get(control);
            if head { next_label = head; }
            labels[i].next = next_label;
            let _ = heads.insert(control, i);
        }
    }
}

// Reads only the labels already associated with this control.
fn collect_semantic_labels(eng: Engine&, 
    heads: const dictionary<u32, u32>&, labels: const SemanticLabel[:],
    control: u32, start: i64,
) {
    var label = NONE_U32;
    let head = heads.get(control);
    if head { label = head; }
    while label != NONE_U32 {
        collect_semantic_name(eng, labels[label].node, control, start, false);
        label = labels[label].next;
    }
}

// Resolves IDREFs once (including self-reference), in the supplied order.
// A hidden target includes its subtree; hidden descendants of visible targets
// stay excluded. Returns true even for an empty name if a target was valid.
fn append_semantic_idrefs(eng: Engine&, ids: const dictionary<const u8[:], u32>&, node: u32, start: i64) -> bool {
    let refs, _ = semantic_attr(eng, node, ATTR_ARIA_LABELLEDBY);
    var i: i64 = 0;
    var found = false;
    for _ in MAX_SEMANTIC_LABEL_REFS {
        while i < refs.len && is_ascii_whitespace(refs[i]) { i += 1; }
        if i == refs.len { break; }
        let first = i;
        while i < refs.len && !is_ascii_whitespace(refs[i]) { i += 1; }
        var target = NONE_U32;
        let found_target = ids.get(refs[first..i]);
        if found_target { target = found_target; }
        if target != NONE_U32 {
            found = true;
            collect_semantic_name(eng, target, NONE_U32, start, semantic_name_hidden(eng, target));
        }
    }
    found
}

// Applies donor ACCNAME precedence with Hokka's existing content folding.
fn append_semantic_accessible_name(eng: Engine&, 
    ids: const dictionary<const u8[:], u32>&, heads: const dictionary<u32, u32>&,
    labels: const SemanticLabel[:], node: u32, role: A11yRole, start: i64,
) {
    if append_semantic_idrefs(eng, ids, node, start) { return; }
    let label, _ = semantic_attr(eng, node, ATTR_ARIA_LABEL);
    append_semantic_name(eng, label, start);
    if eng.sem_text.len > start { return; }

    let nd .= eng.nodes[node];
    let input = nd.tag == TAG_INPUT;
    if semantic_labelable(eng, node) {
        collect_semantic_labels(eng, heads, labels, node, start);
    }
    if eng.sem_text.len > start { return; }
    if role == A11yRole.Img || (input && role == A11yRole.Button) {
        let alt, has_alt = semantic_attr(eng, node, ATTR_ALT);
        if has_alt { append_semantic_name(eng, alt, start); return; }
    }
    if input && role == A11yRole.Button {
        let value, _ = semantic_attr(eng, node, ATTR_VALUE);
        append_semantic_name(eng, value, start);
    }
    if eng.sem_text.len == start && (a11y_role_allows_leaf_fold(role) || role == A11yRole.Blockquote || nd.tag == TAG_PRE) &&
       role != A11yRole.Generic {
        collect_semantic_name(eng, node, NONE_U32, start, false);
    }
    if eng.sem_text.len > start { return; }
    if role != A11yRole.Generic {
        let title, _ = semantic_attr(eng, node, ATTR_TITLE);
        append_semantic_name(eng, title, start);
    }
    if eng.sem_text.len == start && (input || nd.tag == TAG_TEXTAREA) {
        let placeholder, _ = semantic_attr(eng, node, ATTR_PLACEHOLDER);
        append_semantic_name(eng, placeholder, start);
    }
}
