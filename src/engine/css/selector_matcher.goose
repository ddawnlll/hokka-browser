// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Iterative right-to-left CSS selector matcher (`matches_selector`,
// `matches_complex_selector`, `query_selector`, `query_selector_all`) over SoA `Engine`.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;
import engine.css.selector_parser;

fn sel_eq_str(a: const u8[:], b: const u8[:], ci: bool) -> bool {
    if ci { return ascii_eq_ignore_case(a, b); }
    return a == b;
}

fn sel_starts_with(hay: const u8[:], needle: const u8[:], ci: bool) -> bool {
    guard needle.len > 0 && needle.len <= hay.len else { return false; }
    return sel_eq_str(hay[0..needle.len], needle, ci);
}

fn sel_ends_with(hay: const u8[:], needle: const u8[:], ci: bool) -> bool {
    guard needle.len > 0 && needle.len <= hay.len else { return false; }
    return sel_eq_str(hay[hay.len - needle.len..hay.len], needle, ci);
}

fn sel_contains(hay: const u8[:], needle: const u8[:], ci: bool) -> bool {
    let nlen = needle.len;
    let hlen = hay.len;
    guard nlen > 0 && nlen <= hlen else { return false; }
    let limit = hlen - nlen;
    var i: i64 = 0;
    while i <= limit {
        if sel_eq_str(hay[i..i + nlen], needle, ci) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn sel_contains_ws_token(hay: const u8[:], token: const u8[:], ci: bool) -> bool {
    guard token.len > 0 else { return false; }
    let n = hay.len;
    var i: i64 = 0;
    while i < n {
        while i < n && is_ascii_whitespace(hay[i]) { i += 1; }
        let start = i;
        while i < n && !is_ascii_whitespace(hay[i]) { i += 1; }
        if i > start && sel_eq_str(hay[start..i], token, ci) {
            return true;
        }
    }
    return false;
}

fn sel_prev_elem_sibling(doc: const Engine&, node_id: u32) -> u32 {
    let n = doc.nodes.len;
    guard node_id < n else { return NONE_U32; }
    var cur = doc.nodes[node_id].prev_sibling;
    while cur != NONE_U32 && cur < n {
        if doc.nodes[cur].kind == NODE_ELEMENT { return cur; }
        cur = doc.nodes[cur].prev_sibling;
    }
    return NONE_U32;
}

fn sel_next_elem_sibling(doc: const Engine&, node_id: u32) -> u32 {
    let n = doc.nodes.len;
    guard node_id < n else { return NONE_U32; }
    var cur = doc.nodes[node_id].next_sibling;
    while cur != NONE_U32 && cur < n {
        if doc.nodes[cur].kind == NODE_ELEMENT { return cur; }
        cur = doc.nodes[cur].next_sibling;
    }
    return NONE_U32;
}

fn sel_same_elem_type(doc: const Engine&, a: u32, b: u32) -> bool {
    guard a < doc.nodes.len && b < doc.nodes.len else { return false; }
    let na = doc.nodes[a];
    let nb = doc.nodes[b];
    if na.ns != nb.ns { return false; }
    if na.ns == Namespace.Html && na.html_tag != HtmlTag.Unknown {
        return na.html_tag == nb.html_tag;
    }
    return node_tag_name(doc, a) == node_tag_name(doc, b);
}

fn sel_matches_an_plus_b(idx: i32, a: i32, b: i32) -> bool {
    if a == 0 { return idx == b; }
    let diff = idx - b;
    if a > 0 {
        return diff >= 0 && (diff % a) == 0;
    }
    return diff <= 0 && ((-diff) % (-a)) == 0;
}

fn sel_child_index(doc: const Engine&, node_id: u32, from_end: bool) -> i32 {
    var idx: i32 = 1;
    var cur = if from_end {
        sel_next_elem_sibling(doc, node_id)
    } else {
        sel_prev_elem_sibling(doc, node_id)
    };
    while cur != NONE_U32 {
        idx += 1;
        cur = if from_end {
            sel_next_elem_sibling(doc, cur)
        } else {
            sel_prev_elem_sibling(doc, cur)
        };
    }
    return idx;
}

fn sel_type_index(doc: const Engine&, node_id: u32, from_end: bool) -> i32 {
    var idx: i32 = 1;
    var cur = if from_end {
        sel_next_elem_sibling(doc, node_id)
    } else {
        sel_prev_elem_sibling(doc, node_id)
    };
    while cur != NONE_U32 {
        if sel_same_elem_type(doc, cur, node_id) {
            idx += 1;
        }
        cur = if from_end {
            sel_next_elem_sibling(doc, cur)
        } else {
            sel_prev_elem_sibling(doc, cur)
        };
    }
    return idx;
}

fn sel_is_disableable(tag: HtmlTag) -> bool {
    return tag == HtmlTag.Button
        || tag == HtmlTag.Input
        || tag == HtmlTag.Select
        || tag == HtmlTag.Textarea
        || tag == HtmlTag.Option
        || tag == HtmlTag.Optgroup
        || tag == HtmlTag.Fieldset;
}

fn sel_is_inside_first_legend(doc: const Engine&, node_id: u32, fieldset_id: u32) -> bool {
    var first_legend = NONE_U32;
    var ch = doc.nodes[fieldset_id].first_child;
    while ch != NONE_U32 {
        let nd = doc.nodes[ch];
        if nd.kind == NODE_ELEMENT && nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Legend {
            first_legend = ch;
            break;
        }
        ch = nd.next_sibling;
    }
    guard first_legend != NONE_U32 else { return false; }
    var cur = node_id;
    while cur != NONE_U32 && cur != fieldset_id {
        if cur == first_legend { return true; }
        cur = doc.nodes[cur].parent;
    }
    return false;
}

fn sel_is_disabled_elem(doc: const Engine&, node_id: u32) -> bool {
    let nd = doc.nodes[node_id];
    guard nd.ns == Namespace.Html && sel_is_disableable(nd.html_tag) else { return false; }
    if tb_has_attr(doc, node_id, ATTR_DISABLED) { return true; }
    if nd.html_tag == HtmlTag.Option || nd.html_tag == HtmlTag.Optgroup {
        let p = nd.parent;
        if p != NONE_U32 && doc.nodes[p].kind == NODE_ELEMENT
            && doc.nodes[p].ns == Namespace.Html && doc.nodes[p].html_tag == HtmlTag.Optgroup
            && tb_has_attr(doc, p, ATTR_DISABLED)
        {
            return true;
        }
        return false;
    }
    var cur = nd.parent;
    while cur != NONE_U32 {
        let anc = doc.nodes[cur];
        if anc.kind == NODE_ELEMENT && anc.ns == Namespace.Html
            && anc.html_tag == HtmlTag.Fieldset && tb_has_attr(doc, cur, ATTR_DISABLED)
        {
            if !sel_is_inside_first_legend(doc, node_id, cur) {
                return true;
            }
        }
        cur = anc.parent;
    }
    return false;
}

fn sel_is_read_write_elem(doc: const Engine&, node_id: u32) -> bool {
    let nd = doc.nodes[node_id];
    guard nd.ns == Namespace.Html else { return false; }
    if nd.html_tag == HtmlTag.Textarea {
        return !tb_has_attr(doc, node_id, ATTR_READONLY) && !sel_is_disabled_elem(doc, node_id);
    }
    if nd.html_tag == HtmlTag.Input {
        guard !tb_has_attr(doc, node_id, ATTR_READONLY) && !sel_is_disabled_elem(doc, node_id) else {
            return false;
        }
        let tv, ok = get_attr(doc, node_id, ATTR_TYPE);
        if ok && (ascii_eq_ignore_case(tv, "hidden")
            || ascii_eq_ignore_case(tv, "checkbox")
            || ascii_eq_ignore_case(tv, "radio")
            || ascii_eq_ignore_case(tv, "button")
            || ascii_eq_ignore_case(tv, "submit")
            || ascii_eq_ignore_case(tv, "reset")
            || ascii_eq_ignore_case(tv, "image")
            || ascii_eq_ignore_case(tv, "file")
            || ascii_eq_ignore_case(tv, "range")
            || ascii_eq_ignore_case(tv, "color"))
        {
            return false;
        }
        return true;
    }
    return false;
}

fn sel_match_lang_token(elem_lang: const u8[:], want: const u8[:]) -> bool {
    guard want.len > 0 && elem_lang.len > 0 else { return false; }
    if want == "*" { return true; }
    if ascii_eq_ignore_case(elem_lang, want) { return true; }
    return elem_lang.len > want.len
        && elem_lang[want.len] == '-'
        && ascii_eq_ignore_case(elem_lang[0..want.len], want);
}

fn sel_match_lang(doc: const Engine&, node_id: u32, raw_arg: const u8[:]) -> bool {
    var cur = node_id;
    var found = false;
    var lang_start: u32 = 0;
    var lang_len:   u32 = 0;
    while cur != NONE_U32 {
        if doc.nodes[cur].kind == NODE_ELEMENT {
            let astart: i64 = doc.nodes[cur].attr_start;
            let alen:   i64 = doc.nodes[cur].attr_count;
            for i in alen {
                let a = doc.attrs[astart + i];
                if a.name_atom == ATTR_LANG {
                    lang_start = a.val_off;
                    lang_len = a.val_len;
                    found = true;
                    break;
                }
            }
            if found { break; }
        }
        cur = doc.nodes[cur].parent;
    }
    guard found && lang_len > 0 else { return false; }
    let ls: i64 = lang_start;
    let le = ls + lang_len;
    guard ls >= 0 && ls <= le && le <= doc.text_buf.len else { return false; }
    let elem_lang = doc.text_buf[ls..le];

    let rn = raw_arg.len;
    var p: i64 = 0;
    while p < rn {
        while p < rn && (is_ascii_whitespace(raw_arg[p]) || raw_arg[p] == ',') {
            p += 1;
        }
        let s0 = p;
        while p < rn && raw_arg[p] != ',' { p += 1; }
        var e0 = p;
        while e0 > s0 && is_ascii_whitespace(raw_arg[e0 - 1]) { e0 -= 1; }
        if e0 - s0 >= 2 && ((raw_arg[s0] == '"' && raw_arg[e0 - 1] == '"')
            || (raw_arg[s0] == '\'' && raw_arg[e0 - 1] == '\''))
        {
            if sel_match_lang_token(elem_lang, raw_arg[s0 + 1..e0 - 1]) { return true; }
        } else if e0 > s0 {
            if sel_match_lang_token(elem_lang, raw_arg[s0..e0]) { return true; }
        }
    }
    return false;
}

fn sel_match_attr(doc: const Engine&, node_id: u32, list: const SelectorList&, s: SimpleSel) -> bool {
    let aname = sel_str(list, s.name_start, s.name_len);
    let astart: i64 = doc.nodes[node_id].attr_start;
    let alen:   i64 = doc.nodes[node_id].attr_count;
    let target_val = sel_str(list, s.val_off, s.val_len);
    let is_html = doc.nodes[node_id].ns == Namespace.Html;

    for i in alen {
        let a = doc.attrs[astart + i];
        let k = atom_slice(doc, a.name_atom);
        let name_ok = if is_html { ascii_eq_ignore_case(k, aname) } else { k == aname };
        if !name_ok { continue; }
        let v = attr_value_slice(doc, a);
        match s.attr_op {
            Exists => { return true; },
            Exact => { if sel_eq_str(v, target_val, s.case_insensitive) { return true; } },
            Includes => { if sel_contains_ws_token(v, target_val, s.case_insensitive) { return true; } },
            DashMatch => {
                if sel_eq_str(v, target_val, s.case_insensitive) { return true; }
                if v.len > target_val.len && v[target_val.len] == '-'
                    && sel_eq_str(v[0..target_val.len], target_val, s.case_insensitive)
                {
                    return true;
                }
            },
            Prefix => { if sel_starts_with(v, target_val, s.case_insensitive) { return true; } },
            Suffix => { if sel_ends_with(v, target_val, s.case_insensitive) { return true; } },
            Substring => { if sel_contains(v, target_val, s.case_insensitive) { return true; } },
        }
    }
    return false;
}

// Dynamic user-action and document-target state for CSS Selectors Level 4
// interactive pseudo-classes (`:hover`, `:active`, `:focus`, `:focus-visible`,
// `:focus-within`, `:target`). All fields default to inactive (`NONE_U32`).
struct InteractionState {
    hovered_node:        u32  = NONE_U32,
    active_node:         u32  = NONE_U32,
    focused_node:        u32  = NONE_U32,
    focus_from_keyboard: bool = false,
    target_node:         u32  = NONE_U32,
}

fn interaction_state_eq(a: InteractionState, b: InteractionState) -> bool {
    return a.hovered_node == b.hovered_node
        && a.active_node == b.active_node
        && a.focused_node == b.focused_node
        && a.focus_from_keyboard == b.focus_from_keyboard
        && a.target_node == b.target_node;
}

fn sel_is_node_or_ancestor(doc: const Engine&, candidate: u32, leaf: u32) -> bool {
    let node_n = doc.nodes.len;
    guard candidate != NONE_U32 && leaf != NONE_U32 && leaf < node_n else { return false; }
    var cur = leaf;
    var steps: u32 = 0;
    while cur != NONE_U32 && cur < node_n && steps <= doc.limits.max_depth {
        if cur == candidate { return true; }
        cur = doc.nodes[cur].parent;
        steps += 1;
    }
    return false;
}

// Implements the Selectors Level 4 `:focus-visible` control-type heuristic:
// text-entry controls always show a visible focus ring regardless of input modality.
fn sel_is_text_input_control(doc: const Engine&, node_id: u32) -> bool {
    guard node_id < doc.nodes.len && doc.nodes[node_id].kind == NODE_ELEMENT else { return false; }
    let nd = doc.nodes[node_id];
    guard nd.ns == Namespace.Html else { return false; }
    if nd.html_tag == HtmlTag.Textarea { return true; }
    if nd.html_tag == HtmlTag.Input {
        let tv, ok = get_attr(doc, node_id, ATTR_TYPE);
        if !ok || tv.len == 0 { return true; }
        if ascii_eq_ignore_case(tv, "button")
            || ascii_eq_ignore_case(tv, "submit")
            || ascii_eq_ignore_case(tv, "reset")
            || ascii_eq_ignore_case(tv, "checkbox")
            || ascii_eq_ignore_case(tv, "radio")
            || ascii_eq_ignore_case(tv, "range")
            || ascii_eq_ignore_case(tv, "color")
            || ascii_eq_ignore_case(tv, "file")
            || ascii_eq_ignore_case(tv, "image")
            || ascii_eq_ignore_case(tv, "hidden")
        {
            return false;
        }
        return true;
    }
    let ce_atom = lookup_atom(doc, "contenteditable");
    if ce_atom != ATOM_NONE {
        let ce, has_ce = get_attr(doc, node_id, ce_atom);
        if has_ce && !ascii_eq_ignore_case(ce, "false") { return true; }
    }
    return false;
}

fn sel_hex_nibble(b: u8) -> i32 {
    if b >= '0' && b <= '9' { return b - '0'; }
    if b >= 'a' && b <= 'f' { return b - 'a' + 10; }
    if b >= 'A' && b <= 'F' { return b - 'A' + 10; }
    return -1;
}

// Resolves the URL `#fragment` target element in `doc` by exact `id` match
// (WHATWG HTML §7.4.6.3), returning `NONE_U32` when absent or unmatched.
//
// Example:
//   url = "https://example.com/page#sec-2" -> node ID of `<section id="sec-2">`
fn sel_resolve_target_node(doc: const Engine&, url: const u8[:]) -> u32 {
    var hash_pos: i64 = -1;
    for i in url.len {
        if url[i] == '#' {
            hash_pos = i;
            break;
        }
    }
    guard hash_pos >= 0 && hash_pos + 1 < url.len else { return NONE_U32; }
    let raw_frag = url[hash_pos + 1..url.len];
    let frag_n = raw_frag.len;
    var decoded: u8[..256] = [];
    var i:       i64       = 0;
    while i < frag_n {
        if decoded.len >= 256 { break; }
        if raw_frag[i] == '%' && i + 2 < frag_n {
            let hi = sel_hex_nibble(raw_frag[i + 1]);
            let lo = sel_hex_nibble(raw_frag[i + 2]);
            if hi >= 0 && lo >= 0 {
                decoded.push(((hi << 4) | lo) as! u8);
                i += 3;
                continue;
            }
        }
        decoded.push(raw_frag[i]);
        i += 1;
    }
    guard decoded.len > 0 else { return NONE_U32; }
    let target_id = decoded[..];
    for ni in doc.nodes.len {
        if doc.nodes[ni].kind != NODE_ELEMENT { continue; }
        let nid = ni as! u32;
        let id_v, ok = get_attr(doc, nid, ATTR_ID);
        if ok && id_v == target_id {
            return nid;
        }
    }
    return NONE_U32;
}

// True when `node_id` matches any selector in the `:nth-child(... of S)` group.
fn sel_matches_sub_group(
    doc:     const Engine&,
    node_id: u32,
    list:    const SelectorList&,
    gid:     u32,
    state:   InteractionState,
) -> bool {
    guard gid < list.groups.len else { return false; }
    let g = list.groups[gid];
    for si in g.sel_start..(g.sel_start + g.sel_len) {
        if matches_complex_selector(doc, node_id, list, si, PseudoElem.None, state) {
            return true;
        }
    }
    return false;
}

// Position among siblings that match the `of S` list (Selectors 4 §6.6.2).
fn sel_nth_of_index(
    doc:      const Engine&,
    node_id:  u32,
    list:     const SelectorList&,
    s:        SimpleSel,
    from_end: bool,
    state:    InteractionState,
) -> i32 {
    guard sel_matches_sub_group(doc, node_id, list, s.sub_group, state) else { return 0; }
    var idx: i32 = 1;
    var cur = if from_end {
        sel_next_elem_sibling(doc, node_id)
    } else {
        sel_prev_elem_sibling(doc, node_id)
    };
    while cur != NONE_U32 {
        if sel_matches_sub_group(doc, cur, list, s.sub_group, state) { idx += 1; }
        cur = if from_end {
            sel_next_elem_sibling(doc, cur)
        } else {
            sel_prev_elem_sibling(doc, cur)
        };
    }
    return idx;
}

fn sel_match_simple_leaf(
    doc:     const Engine&,
    node_id: u32,
    list:    const SelectorList&,
    s:       SimpleSel,
    state:   InteractionState,
) -> bool {
    let nd = doc.nodes[node_id];
    match s.kind {
        Universal => { return true; },
        Tag => {
            if nd.ns == Namespace.Html && s.tag != HtmlTag.Unknown {
                return nd.html_tag == s.tag;
            }
            let want = sel_str(list, s.name_start, s.name_len);
            if nd.ns == Namespace.Html {
                return ascii_eq_ignore_case(node_tag_name(doc, node_id), want);
            }
            return node_tag_name(doc, node_id) == want;
        },
        Id => {
            let v, ok = get_attr(doc, node_id, ATTR_ID);
            return ok && v == sel_str(list, s.name_start, s.name_len);
        },
        Class => {
            let v, ok = get_attr(doc, node_id, ATTR_CLASS);
            return ok && sel_contains_ws_token(v, sel_str(list, s.name_start, s.name_len), false);
        },
        Attr => { return sel_match_attr(doc, node_id, list, s); },
        PseudoRoot => {
            return nd.parent != NONE_U32 && doc.nodes[nd.parent].kind == NODE_DOCUMENT;
        },
        PseudoEmpty => {
            var ch = nd.first_child;
            while ch != NONE_U32 {
                let ck = doc.nodes[ch].kind;
                if ck == NODE_ELEMENT || (ck == NODE_TEXT && doc.nodes[ch].text_len > 0) {
                    return false;
                }
                ch = doc.nodes[ch].next_sibling;
            }
            return true;
        },
        PseudoFirstChild => { return sel_prev_elem_sibling(doc, node_id) == NONE_U32; },
        PseudoLastChild => { return sel_next_elem_sibling(doc, node_id) == NONE_U32; },
        PseudoOnlyChild => {
            return sel_prev_elem_sibling(doc, node_id) == NONE_U32
                && sel_next_elem_sibling(doc, node_id) == NONE_U32;
        },
        PseudoFirstOfType => {
            var cur = sel_prev_elem_sibling(doc, node_id);
            while cur != NONE_U32 {
                if sel_same_elem_type(doc, cur, node_id) { return false; }
                cur = sel_prev_elem_sibling(doc, cur);
            }
            return true;
        },
        PseudoLastOfType => {
            var cur = sel_next_elem_sibling(doc, node_id);
            while cur != NONE_U32 {
                if sel_same_elem_type(doc, cur, node_id) { return false; }
                cur = sel_next_elem_sibling(doc, cur);
            }
            return true;
        },
        PseudoOnlyOfType => {
            return sel_type_index(doc, node_id, false) == 1
                && sel_type_index(doc, node_id, true) == 1;
        },
        PseudoNthChild => {
            if s.sub_group != SEL_GROUP_NONE {
                let idx = sel_nth_of_index(doc, node_id, list, s, false, state);
                return idx > 0 && sel_matches_an_plus_b(idx, s.nth_a, s.nth_b);
            }
            return sel_matches_an_plus_b(sel_child_index(doc, node_id, false), s.nth_a, s.nth_b);
        },
        PseudoNthLastChild => {
            if s.sub_group != SEL_GROUP_NONE {
                let idx = sel_nth_of_index(doc, node_id, list, s, true, state);
                return idx > 0 && sel_matches_an_plus_b(idx, s.nth_a, s.nth_b);
            }
            return sel_matches_an_plus_b(sel_child_index(doc, node_id, true), s.nth_a, s.nth_b);
        },
        PseudoNthOfType => {
            return sel_matches_an_plus_b(sel_type_index(doc, node_id, false), s.nth_a, s.nth_b);
        },
        PseudoNthLastOfType => {
            return sel_matches_an_plus_b(sel_type_index(doc, node_id, true), s.nth_a, s.nth_b);
        },
        PseudoDisabled => { return sel_is_disabled_elem(doc, node_id); },
        PseudoEnabled => {
            return nd.ns == Namespace.Html
                && sel_is_disableable(nd.html_tag)
                && !sel_is_disabled_elem(doc, node_id);
        },
        PseudoChecked => {
            guard nd.ns == Namespace.Html else { return false; }
            if nd.html_tag == HtmlTag.Option { return tb_has_attr(doc, node_id, ATTR_SELECTED); }
            if nd.html_tag == HtmlTag.Input {
                let tv, ok = get_attr(doc, node_id, ATTR_TYPE);
                return ok
                    && (ascii_eq_ignore_case(tv, "checkbox") || ascii_eq_ignore_case(tv, "radio"))
                    && tb_has_attr(doc, node_id, ATTR_CHECKED);
            }
            return false;
        },
        PseudoRequired => {
            return nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.Input || nd.html_tag == HtmlTag.Select || nd.html_tag == HtmlTag.Textarea)
                && tb_has_attr(doc, node_id, ATTR_REQUIRED);
        },
        PseudoOptional => {
            return nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.Input || nd.html_tag == HtmlTag.Select || nd.html_tag == HtmlTag.Textarea)
                && !tb_has_attr(doc, node_id, ATTR_REQUIRED);
        },
        PseudoReadWrite => { return sel_is_read_write_elem(doc, node_id); },
        PseudoReadOnly => { return !sel_is_read_write_elem(doc, node_id); },
        PseudoOpen => {
            return nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.Details || nd.html_tag == HtmlTag.Dialog)
                && tb_has_attr(doc, node_id, ATTR_OPEN);
        },
        PseudoLink, PseudoAnyLink => {
            return nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.A || nd.html_tag == HtmlTag.Area)
                && tb_has_attr(doc, node_id, ATTR_HREF);
        },
        PseudoPlaceholderShown => {
            guard nd.ns == Namespace.Html
                && (nd.html_tag == HtmlTag.Input || nd.html_tag == HtmlTag.Textarea)
            else {
                return false;
            }
            let ph, ph_ok = get_attr(doc, node_id, ATTR_PLACEHOLDER);
            guard ph_ok && ph.len > 0 else { return false; }
            if nd.html_tag == HtmlTag.Input {
                let vv, v_ok = get_attr(doc, node_id, ATTR_VALUE);
                return !v_ok || vv.len == 0;
            }
            var ch = nd.first_child;
            while ch != NONE_U32 {
                if doc.nodes[ch].kind == NODE_TEXT && doc.nodes[ch].text_len > 0 {
                    return false;
                }
                ch = doc.nodes[ch].next_sibling;
            }
            return true;
        },
        PseudoLang => {
            return sel_match_lang(doc, node_id, sel_str(list, s.name_start, s.name_len));
        },
        PseudoHover => {
            return sel_is_node_or_ancestor(doc, node_id, state.hovered_node);
        },
        PseudoActive => {
            return sel_is_node_or_ancestor(doc, node_id, state.active_node);
        },
        PseudoFocus => {
            return state.focused_node != NONE_U32 && node_id == state.focused_node;
        },
        PseudoFocusVisible => {
            return state.focused_node != NONE_U32
                && node_id == state.focused_node
                && (state.focus_from_keyboard || sel_is_text_input_control(doc, node_id));
        },
        PseudoFocusWithin => {
            return sel_is_node_or_ancestor(doc, node_id, state.focused_node);
        },
        PseudoTarget => {
            return state.target_node != NONE_U32 && node_id == state.target_node;
        },
        PseudoNeverMatch => { return false; },
        _ => { return false; },
    }
}

// Explicit evaluation frame for iterative matching of combinators and nested
// `:not()` / `:is()` / `:where()` groups (zero C-stack recursion).
struct MatchFrame {
    sel_cur:    u32  = 0,
    sel_end:    u32  = 0,
    root_node:  u32  = NONE_U32,
    comp_idx:   i64  = 0,
    cur_node:   u32  = NONE_U32,
    simple_idx: i64  = 0,
    negate_sub: bool = false,
    bt_base:    i64  = 0,
}

struct CombBt {
    comp_idx: i64        = 0,
    node_id:  u32        = NONE_U32,
    comb:     Combinator = Combinator.None,
}

fn sel_advance_comb_candidate(
    doc:     const Engine&,
    node_id: u32,
    comb:    Combinator,
) -> u32 {
    guard node_id < doc.nodes.len else { return NONE_U32; }
    if comb == Combinator.Descendant || comb == Combinator.Child {
        let p = doc.nodes[node_id].parent;
        if p != NONE_U32 && p < doc.nodes.len && doc.nodes[p].kind == NODE_ELEMENT { return p; }
        return NONE_U32;
    }
    return sel_prev_elem_sibling(doc, node_id);
}

fn sel_satisfies_scope_comb(
    doc:          const Engine&,
    node_id:      u32,
    scope_anchor: u32,
    scope_comb:   Combinator,
) -> bool {
    if scope_anchor == NONE_U32 { return true; }
    guard node_id < doc.nodes.len else { return false; }
    if scope_comb == Combinator.Child {
        return doc.nodes[node_id].parent == scope_anchor;
    }
    if scope_comb == Combinator.NextSibling {
        return sel_prev_elem_sibling(doc, node_id) == scope_anchor;
    }
    if scope_comb == Combinator.SubseqSibling {
        var cur = sel_prev_elem_sibling(doc, node_id);
        while cur != NONE_U32 {
            if cur == scope_anchor { return true; }
            cur = sel_prev_elem_sibling(doc, cur);
        }
        return false;
    }
    var cur = doc.nodes[node_id].parent;
    while cur != NONE_U32 {
        if cur == scope_anchor { return true; }
        cur = doc.nodes[cur].parent;
    }
    return false;
}

// Non-reentrant scoped selector matcher for `:has()` relative candidates
// (Selectors Level 4 §4.5 forbids nested `:has()` inside `:has()`).
fn sel_match_range_scoped(
    doc:          const Engine&,
    node_id:      u32,
    scope_anchor: u32,
    scope_comb:   Combinator,
    list:         const SelectorList&,
    sel_start:    u32,
    sel_end:      u32,
    state:        InteractionState = InteractionState { .. },
) -> bool {
    guard node_id < doc.nodes.len && doc.nodes[node_id].kind == NODE_ELEMENT else {
        return false;
    }
    guard sel_start < sel_end && sel_end <= list.selectors.len else {
        return false;
    }

    var frames: MatchFrame[..16] = [];
    var bt:     CombBt[..128]    = [];

    let first_sel = list.selectors[sel_start];
    let first_cidx: i64 = if first_sel.comp_len > 0 { (first_sel.comp_len as i64) - 1 } else { 0 };
    frames.push(MatchFrame {
        sel_cur:    sel_start,
        sel_end:    sel_end,
        root_node:  node_id,
        comp_idx:   first_cidx,
        cur_node:   node_id,
        simple_idx: 0,
        bt_base:    0,
    });

    var child_done = false;
    var child_res = false;

    while frames.len > 0 {
        let fi = frames.len - 1;
        let csel = list.selectors[frames[fi].sel_cur];
        var comp_failed = csel.pseudo_elem != PseudoElem.None || csel.comp_len == 0;

        if !comp_failed && child_done {
            child_done = false;
            let want_ok = if frames[fi].negate_sub { !child_res } else { child_res };
            if !want_ok {
                comp_failed = true;
            } else {
                frames[fi].simple_idx += 1;
            }
        }

        var pushed_child = false;
        if !comp_failed {
            let comp = list.compounds[csel.comp_start + frames[fi].comp_idx];
            while !comp_failed && frames[fi].simple_idx < comp.simple_len {
                let s = list.simples[comp.simple_start + frames[fi].simple_idx];
                if s.kind == SimpleKind.PseudoHas {
                    comp_failed = true;
                    break;
                }
                if s.kind == SimpleKind.PseudoNot || s.kind == SimpleKind.PseudoIs
                    || s.kind == SimpleKind.PseudoWhere
                {
                    let sub_g = list.groups[s.sub_group];
                    if sub_g.sel_len == 0 || frames.len >= 16 {
                        comp_failed = s.kind != SimpleKind.PseudoNot;
                        frames[fi].simple_idx += 1;
                        continue;
                    }
                    frames[fi].negate_sub = s.kind == SimpleKind.PseudoNot;
                    let sub_sel = list.selectors[sub_g.sel_start];
                    let sub_cidx: i64 = if sub_sel.comp_len > 0 {
                        (sub_sel.comp_len as i64) - 1
                    } else {
                        0
                    };
                    frames.push(MatchFrame {
                        sel_cur:    sub_g.sel_start,
                        sel_end:    sub_g.sel_start + sub_g.sel_len,
                        root_node:  frames[fi].cur_node,
                        comp_idx:   sub_cidx,
                        cur_node:   frames[fi].cur_node,
                        simple_idx: 0,
                        bt_base:    bt.len,
                    });
                    pushed_child = true;
                    break;
                }
                if !sel_match_simple_leaf(doc, frames[fi].cur_node, list, s, state) {
                    comp_failed = true;
                    break;
                }
                frames[fi].simple_idx += 1;
            }
            if pushed_child { continue; }

            if !comp_failed {
                if frames[fi].comp_idx == 0 {
                    if fi == 0 && scope_anchor != NONE_U32
                        && !sel_satisfies_scope_comb(doc, frames[fi].cur_node, scope_anchor, scope_comb)
                    {
                        comp_failed = true;
                    } else {
                        let base = frames[fi].bt_base;
                        while bt.len > base { bt.pop(); }
                        frames.pop();
                        if frames.len == 0 { return true; }
                        child_done = true;
                        child_res = true;
                        continue;
                    }
                }
                if !comp_failed {
                    let comb = comp.comb_from_left;
                    let next_node = sel_advance_comb_candidate(doc, frames[fi].cur_node, comb);
                    if next_node == NONE_U32 {
                        comp_failed = true;
                    } else {
                        let next_cidx = frames[fi].comp_idx - 1;
                        if (comb == Combinator.Descendant || comb == Combinator.SubseqSibling)
                            && bt.len < 128
                        {
                            let alt = sel_advance_comb_candidate(doc, next_node, comb);
                            if alt != NONE_U32 {
                                bt.push(CombBt { comp_idx: next_cidx, node_id: alt, comb: comb });
                            }
                        }
                        frames[fi].comp_idx = next_cidx;
                        frames[fi].cur_node = next_node;
                        frames[fi].simple_idx = 0;
                        continue;
                    }
                }
            }
        }

        if bt.len > frames[fi].bt_base {
            let entry = bt[bt.len - 1];
            bt.pop();
            let alt = sel_advance_comb_candidate(doc, entry.node_id, entry.comb);
            if alt != NONE_U32 && bt.len < 128 {
                bt.push(CombBt { comp_idx: entry.comp_idx, node_id: alt, comb: entry.comb });
            }
            frames[fi].comp_idx = entry.comp_idx;
            frames[fi].cur_node = entry.node_id;
            frames[fi].simple_idx = 0;
            continue;
        }

        if frames[fi].sel_cur + 1 < frames[fi].sel_end {
            frames[fi].sel_cur += 1;
            let nxt_sel = list.selectors[frames[fi].sel_cur];
            frames[fi].comp_idx = if nxt_sel.comp_len > 0 {
                (nxt_sel.comp_len as i64) - 1
            } else {
                0
            };
            frames[fi].cur_node = frames[fi].root_node;
            frames[fi].simple_idx = 0;
            continue;
        }

        let base = frames[fi].bt_base;
        while bt.len > base { bt.pop(); }
        frames.pop();
        if frames.len == 0 { return false; }
        child_done = true;
        child_res = false;
    }
    return false;
}

// Evaluates CSS Selectors Level 4 `:has(<relative-selector-list>)` anchored at `anchor_id`.
fn sel_match_has(
    doc:       const Engine&,
    anchor_id: u32,
    list:      const SelectorList&,
    sub_group: u32,
    state:     InteractionState,
) -> bool {
    guard sub_group < list.groups.len && anchor_id < doc.nodes.len else { return false; }
    let grp = list.groups[sub_group];
    for off in grp.sel_len {
        let si: u32 = grp.sel_start + off;
        let csel = list.selectors[si];
        let rcomb = if csel.rel_comb == Combinator.None { Combinator.Descendant } else { csel.rel_comb };

        if rcomb == Combinator.Child && csel.comp_len == 1 {
            var ch = doc.nodes[anchor_id].first_child;
            while ch != NONE_U32 {
                if doc.nodes[ch].kind == NODE_ELEMENT
                    && sel_match_range_scoped(doc, ch, anchor_id, rcomb, list, si, si + 1, state)
                {
                    return true;
                }
                ch = doc.nodes[ch].next_sibling;
            }
            continue;
        }
        if rcomb == Combinator.NextSibling && csel.comp_len == 1 {
            let nxt = sel_next_elem_sibling(doc, anchor_id);
            if nxt != NONE_U32
                && sel_match_range_scoped(doc, nxt, anchor_id, rcomb, list, si, si + 1, state)
            {
                return true;
            }
            continue;
        }
        if rcomb == Combinator.SubseqSibling && csel.comp_len == 1 {
            var sib = sel_next_elem_sibling(doc, anchor_id);
            while sib != NONE_U32 {
                if sel_match_range_scoped(doc, sib, anchor_id, rcomb, list, si, si + 1, state) {
                    return true;
                }
                sib = sel_next_elem_sibling(doc, sib);
            }
            continue;
        }

        // General iterative subtree/sibling walk (bounded to 512 candidate elements).
        var stack: u32[..512] = [];
        if rcomb == Combinator.NextSibling {
            let nxt = sel_next_elem_sibling(doc, anchor_id);
            if nxt != NONE_U32 { stack.push(nxt); }
        } else if rcomb == Combinator.SubseqSibling {
            var sib = sel_next_elem_sibling(doc, anchor_id);
            while sib != NONE_U32 && stack.len < 512 {
                stack.push(sib);
                sib = sel_next_elem_sibling(doc, sib);
            }
        } else {
            var ch = doc.nodes[anchor_id].first_child;
            while ch != NONE_U32 && stack.len < 512 {
                if doc.nodes[ch].kind == NODE_ELEMENT { stack.push(ch); }
                ch = doc.nodes[ch].next_sibling;
            }
        }

        var checked: i64 = 0;
        while stack.len > 0 && checked < 512 {
            let cand = stack[stack.len - 1];
            stack.pop();
            checked += 1;
            if sel_match_range_scoped(doc, cand, anchor_id, rcomb, list, si, si + 1, state) {
                return true;
            }
            var gch = doc.nodes[cand].first_child;
            while gch != NONE_U32 && stack.len < 512 {
                if doc.nodes[gch].kind == NODE_ELEMENT { stack.push(gch); }
                gch = doc.nodes[gch].next_sibling;
            }
        }
    }
    return false;
}

recursive fn sel_match_range(
    doc:         const Engine&,
    node_id:     u32,
    list:        const SelectorList&,
    sel_start:   u32,
    sel_end:     u32,
    want_pseudo: PseudoElem       = PseudoElem.None,
    state:       InteractionState = InteractionState { .. },
) -> bool {
    guard node_id < doc.nodes.len && doc.nodes[node_id].kind == NODE_ELEMENT else {
        return false;
    }
    guard sel_start < sel_end && sel_end <= list.selectors.len else {
        return false;
    }

    var frames: MatchFrame[..16] = [];
    var bt:     CombBt[..128]    = [];

    let first_sel = list.selectors[sel_start];
    let first_cidx: i64 = if first_sel.comp_len > 0 { (first_sel.comp_len as i64) - 1 } else { 0 };
    frames.push(MatchFrame {
        sel_cur:    sel_start,
        sel_end:    sel_end,
        root_node:  node_id,
        comp_idx:   first_cidx,
        cur_node:   node_id,
        simple_idx: 0,
        bt_base:    0,
    });

    var child_done = false;
    var child_res = false;

    while frames.len > 0 {
        let fi = frames.len - 1;
        let csel = list.selectors[frames[fi].sel_cur];
        let req_pe = if fi == 0 { want_pseudo } else { PseudoElem.None };
        var comp_failed = csel.pseudo_elem != req_pe || csel.comp_len == 0;

        if !comp_failed && child_done {
            child_done = false;
            let want_ok = if frames[fi].negate_sub { !child_res } else { child_res };
            if !want_ok {
                comp_failed = true;
            } else {
                frames[fi].simple_idx += 1;
            }
        }

        var pushed_child = false;
        if !comp_failed {
            let comp = list.compounds[csel.comp_start + frames[fi].comp_idx];
            while !comp_failed && frames[fi].simple_idx < comp.simple_len {
                let s = list.simples[comp.simple_start + frames[fi].simple_idx];
                if s.kind == SimpleKind.PseudoHas {
                    if !sel_match_has(doc, frames[fi].cur_node, list, s.sub_group, state) {
                        comp_failed = true;
                        break;
                    }
                    frames[fi].simple_idx += 1;
                    continue;
                }
                if s.kind == SimpleKind.PseudoNot || s.kind == SimpleKind.PseudoIs
                    || s.kind == SimpleKind.PseudoWhere
                {
                    let sub_g = list.groups[s.sub_group];
                    if sub_g.sel_len == 0 || frames.len >= 16 {
                        comp_failed = s.kind != SimpleKind.PseudoNot;
                        frames[fi].simple_idx += 1;
                        continue;
                    }
                    frames[fi].negate_sub = s.kind == SimpleKind.PseudoNot;
                    let sub_sel = list.selectors[sub_g.sel_start];
                    let sub_cidx: i64 = if sub_sel.comp_len > 0 {
                        (sub_sel.comp_len as i64) - 1
                    } else {
                        0
                    };
                    frames.push(MatchFrame {
                        sel_cur:    sub_g.sel_start,
                        sel_end:    sub_g.sel_start + sub_g.sel_len,
                        root_node:  frames[fi].cur_node,
                        comp_idx:   sub_cidx,
                        cur_node:   frames[fi].cur_node,
                        simple_idx: 0,
                        bt_base:    bt.len,
                    });
                    pushed_child = true;
                    break;
                }
                if !sel_match_simple_leaf(doc, frames[fi].cur_node, list, s, state) {
                    comp_failed = true;
                    break;
                }
                frames[fi].simple_idx += 1;
            }
            if pushed_child { continue; }

            if !comp_failed {
                if frames[fi].comp_idx == 0 {
                    let base = frames[fi].bt_base;
                    while bt.len > base { bt.pop(); }
                    frames.pop();
                    if frames.len == 0 { return true; }
                    child_done = true;
                    child_res = true;
                    continue;
                }
                let comb = comp.comb_from_left;
                let next_node = sel_advance_comb_candidate(doc, frames[fi].cur_node, comb);
                if next_node == NONE_U32 {
                    comp_failed = true;
                } else {
                    let next_cidx = frames[fi].comp_idx - 1;
                    if (comb == Combinator.Descendant || comb == Combinator.SubseqSibling)
                        && bt.len < 128
                    {
                        let alt = sel_advance_comb_candidate(doc, next_node, comb);
                        if alt != NONE_U32 {
                            bt.push(CombBt { comp_idx: next_cidx, node_id: alt, comb: comb });
                        }
                    }
                    frames[fi].comp_idx = next_cidx;
                    frames[fi].cur_node = next_node;
                    frames[fi].simple_idx = 0;
                    continue;
                }
            }
        }

        if bt.len > frames[fi].bt_base {
            let entry = bt[bt.len - 1];
            bt.pop();
            let alt = sel_advance_comb_candidate(doc, entry.node_id, entry.comb);
            if alt != NONE_U32 && bt.len < 128 {
                bt.push(CombBt { comp_idx: entry.comp_idx, node_id: alt, comb: entry.comb });
            }
            frames[fi].comp_idx = entry.comp_idx;
            frames[fi].cur_node = entry.node_id;
            frames[fi].simple_idx = 0;
            continue;
        }

        if frames[fi].sel_cur + 1 < frames[fi].sel_end {
            frames[fi].sel_cur += 1;
            let nxt_sel = list.selectors[frames[fi].sel_cur];
            frames[fi].comp_idx = if nxt_sel.comp_len > 0 {
                (nxt_sel.comp_len as i64) - 1
            } else {
                0
            };
            frames[fi].cur_node = frames[fi].root_node;
            frames[fi].simple_idx = 0;
            continue;
        }

        let base = frames[fi].bt_base;
        while bt.len > base { bt.pop(); }
        frames.pop();
        if frames.len == 0 { return false; }
        child_done = true;
        child_res = false;
    }
    return false;
}

// Evaluates a single indexed complex selector `list.selectors[sel_idx]` against `node_id`.
recursive fn matches_complex_selector(
    doc:         const Engine&,
    node_id:     u32,
    list:        const SelectorList&,
    sel_idx:     u32,
    want_pseudo: PseudoElem       = PseudoElem.None,
    state:       InteractionState = InteractionState { .. },
) -> bool {
    guard sel_idx < list.selectors.len else { return false; }
    return sel_match_range(doc, node_id, list, sel_idx, sel_idx + 1, want_pseudo, state);
}

// Evaluates `list.root_group` against element `node_id` iteratively.
fn matches_selector(
    doc:     const Engine&,
    node_id: u32,
    list:    const SelectorList&,
    state:   InteractionState = InteractionState { .. },
) -> bool {
    guard list.root_group != SEL_GROUP_NONE && list.root_group < list.groups.len else {
        return false;
    }
    let rg = list.groups[list.root_group];
    guard rg.sel_len > 0 else { return false; }
    return sel_match_range(doc, node_id, list, rg.sel_start, rg.sel_start + rg.sel_len, PseudoElem.None, state);
}

enum FastSelKind {
    None,
    Id,
    Class,
    Tag,
    AttrExists,
    AttrEq,
}

fn sel_is_simple_ascii_ident(s: const u8[:]) -> bool {
    let n = s.len;
    guard n > 0 else { return false; }
    let b0 = s[0];
    if b0 == '-' {
        guard n >= 2 && (is_ascii_alpha(s[1]) || s[1] == '_' || s[1] == '-') else { return false; }
    } else {
        guard is_ascii_alpha(b0) || b0 == '_' else { return false; }
    }
    for i in n {
        let b = s[i];
        guard is_ascii_alnum(b) || b == '-' || b == '_' else { return false; }
    }
    return true;
}

// Parses a simple `[attr]` or `[attr="val"]` selector without escapes or flags.
//
// Example:
//   s = "[data-id=\"7\"]" -> FastSelKind.AttrEq, "data-id", "7"
fn sel_parse_fast_attr(s: const u8[:]) -> FastSelKind, const u8[:], const u8[:] {
    let n = s.len;
    guard n >= 3 && s[0] == '[' && s[n - 1] == ']' else { return FastSelKind.None, "", ""; }
    var p: i64 = 1;
    let end = n - 1;
    while p < end && is_ascii_whitespace(s[p]) { p += 1; }
    let ns = p;
    while p < end && (is_ascii_alnum(s[p]) || s[p] == '-' || s[p] == '_') { p += 1; }
    let name = s[ns..p];
    guard sel_is_simple_ascii_ident(name) else { return FastSelKind.None, "", ""; }
    while p < end && is_ascii_whitespace(s[p]) { p += 1; }
    if p == end { return FastSelKind.AttrExists, name, ""; }
    guard s[p] == '=' else { return FastSelKind.None, "", ""; }
    p += 1;
    while p < end && is_ascii_whitespace(s[p]) { p += 1; }
    guard p < end else { return FastSelKind.None, "", ""; }
    if s[p] == '"' || s[p] == '\'' {
        let q = s[p];
        p += 1;
        let vs = p;
        while p < end && s[p] != q {
            if s[p] == '\\' { return FastSelKind.None, "", ""; }
            p += 1;
        }
        guard p < end && s[p] == q else { return FastSelKind.None, "", ""; }
        let val = s[vs..p];
        p += 1;
        while p < end && is_ascii_whitespace(s[p]) { p += 1; }
        guard p == end else { return FastSelKind.None, "", ""; }
        return FastSelKind.AttrEq, name, val;
    }
    let vs = p;
    while p < end && !is_ascii_whitespace(s[p]) { p += 1; }
    let val = s[vs..p];
    guard sel_is_simple_ascii_ident(val) else { return FastSelKind.None, "", ""; }
    while p < end && is_ascii_whitespace(s[p]) { p += 1; }
    guard p == end else { return FastSelKind.None, "", ""; }
    return FastSelKind.AttrEq, name, val;
}

// Classifies simple zero-parse selectors (`#id`, `.class`, `tag`, `[attr]`, `[attr="val"]`).
//
// Example:
//   css = "[data-id=\"42\"]" -> FastSelKind.AttrEq, "data-id", "42"
fn sel_classify_fast(css: const u8[:]) -> FastSelKind, const u8[:], const u8[:] {
    let n = css.len;
    var s: i64 = 0;
    while s < n && is_ascii_whitespace(css[s]) { s += 1; }
    var e = n;
    while e > s && is_ascii_whitespace(css[e - 1]) { e -= 1; }
    guard s < e else { return FastSelKind.None, "", ""; }
    let t = css[s..e];
    let b0 = t[0];
    if b0 == '#' && sel_is_simple_ascii_ident(t[1..t.len]) {
        return FastSelKind.Id, t[1..t.len], "";
    }
    if b0 == '.' && sel_is_simple_ascii_ident(t[1..t.len]) {
        return FastSelKind.Class, t[1..t.len], "";
    }
    if b0 == '[' {
        return sel_parse_fast_attr(t);
    }
    if is_ascii_alpha(b0) && sel_is_simple_ascii_ident(t) {
        return FastSelKind.Tag, t, "";
    }
    return FastSelKind.None, "", "";
}

fn sel_fast_prepare(
    doc:  const Engine&,
    kind: FastSelKind,
    name: const u8[:],
) -> HtmlTag, u32, u32, bool {
    if kind == FastSelKind.Id || kind == FastSelKind.Class {
        return HtmlTag.Unknown, ATOM_NONE, ATOM_NONE, doc.quirks != QuirksMode.Quirks;
    }
    if kind == FastSelKind.Tag {
        guard name.len <= 64 else { return HtmlTag.Unknown, ATOM_NONE, ATOM_NONE, false; }
        var low: u8[..64] = [];
        for b in name { low.push(if b >= 'A' && b <= 'Z' { b + 32 } else { b }); }
        return lookup_html_tag(low[..]), ATOM_NONE, ATOM_NONE, true;
    }
    if kind == FastSelKind.AttrExists || kind == FastSelKind.AttrEq {
        guard name.len <= 64 else { return HtmlTag.Unknown, ATOM_NONE, ATOM_NONE, false; }
        var low: u8[..64] = [];
        var has_upper = false;
        for b in name {
            if b >= 'A' && b <= 'Z' {
                low.push(b + 32);
                has_upper = true;
            } else {
                low.push(b);
            }
        }
        let a_low = lookup_atom(doc, low[..]);
        let a_exact = if has_upper { lookup_atom(doc, name) } else { a_low };
        return HtmlTag.Unknown, a_low, a_exact, true;
    }
    return HtmlTag.Unknown, ATOM_NONE, ATOM_NONE, false;
}

fn sel_match_fast_node(
    doc:        const Engine&,
    nid:        u32,
    kind:       FastSelKind,
    name:       const u8[:],
    val:        const u8[:],
    tag:        HtmlTag,
    attr_atom:  u32,
    attr_exact: u32,
) -> bool {
    let nd = doc.nodes[nid];
    guard nd.kind == NODE_ELEMENT else { return false; }
    match kind {
        Id => {
            let v, ok = get_attr(doc, nid, ATTR_ID);
            return ok && v == name;
        },
        Class => {
            let v, ok = get_attr(doc, nid, ATTR_CLASS);
            return ok && sel_contains_ws_token(v, name, false);
        },
        Tag => {
            if nd.ns == Namespace.Html {
                if tag != HtmlTag.Unknown { return nd.html_tag == tag; }
                return ascii_eq_ignore_case(node_tag_name(doc, nid), name);
            }
            return node_tag_name(doc, nid) == name;
        },
        AttrExists => {
            let atom = if nd.ns == Namespace.Html { attr_atom } else { attr_exact };
            return atom != ATOM_NONE && tb_has_attr(doc, nid, atom);
        },
        AttrEq => {
            let atom = if nd.ns == Namespace.Html { attr_atom } else { attr_exact };
            guard atom != ATOM_NONE else { return false; }
            let v, ok = get_attr(doc, nid, atom);
            return ok && v == val;
        },
        None => { return false; },
    }
}

fn query_selector_fast_first(
    doc:        const Engine&,
    scope_root: u32,
    kind:       FastSelKind,
    name:       const u8[:],
    val:        const u8[:],
    tag:        HtmlTag,
    attr_atom:  u32,
    attr_exact: u32,
) -> u32 {
    guard scope_root < doc.nodes.len else { return NONE_U32; }
    var cur = doc.nodes[scope_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if sel_match_fast_node(doc, cur, kind, name, val, tag, attr_atom, attr_exact) { return cur; }
        let ch = doc.nodes[cur].first_child;
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != scope_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return NONE_U32; }
        }
        if cur == scope_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return NONE_U32;
}

fn query_selector_fast_all(
    doc:        const Engine&,
    scope_root: u32,
    kind:       FastSelKind,
    name:       const u8[:],
    val:        const u8[:],
    tag:        HtmlTag,
    attr_atom:  u32,
    attr_exact: u32,
    out:        u32[>..]&,
) {
    guard scope_root < doc.nodes.len else { return; }
    var cur = doc.nodes[scope_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if sel_match_fast_node(doc, cur, kind, name, val, tag, attr_atom, attr_exact) { out.push(cur); }
        let ch = doc.nodes[cur].first_child;
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != scope_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return; }
        }
        if cur == scope_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
}

fn query_selector_walk_first(
    doc:        const Engine&,
    scope_root: u32,
    list:       const SelectorList&,
    state:      InteractionState = InteractionState { .. },
) -> u32 {
    guard scope_root < doc.nodes.len else { return NONE_U32; }
    var cur = doc.nodes[scope_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if doc.nodes[cur].kind == NODE_ELEMENT && matches_selector(doc, cur, list, state) {
            return cur;
        }
        let ch = doc.nodes[cur].first_child;
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != scope_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return NONE_U32; }
        }
        if cur == scope_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return NONE_U32;
}

fn query_selector_walk_all(
    doc:        const Engine&,
    scope_root: u32,
    list:       const SelectorList&,
    out:        u32[>..]&,
    state:      InteractionState = InteractionState { .. },
) {
    guard scope_root < doc.nodes.len else { return; }
    var cur = doc.nodes[scope_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if doc.nodes[cur].kind == NODE_ELEMENT && matches_selector(doc, cur, list, state) {
            out.push(cur);
        }
        let ch = doc.nodes[cur].first_child;
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != scope_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return; }
        }
        if cur == scope_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
}

fn query_selector_slow(
    doc:        const Engine&,
    scope_root: u32,
    css:        const u8[:],
    state:      InteractionState,
) -> u32, AnserError {
    var list = SelectorList { .. };
    let err = parse_selector(list, css);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    return query_selector_walk_first(doc, scope_root, list, state), AnserError.Ok;
}

fn query_selector(
    doc:        const Engine&,
    scope_root: u32,
    css:        const u8[:],
    state:      InteractionState = InteractionState { .. },
) -> u32, AnserError {
    let fkind, fname, fval = sel_classify_fast(css);
    if fkind != FastSelKind.None {
        let ftag, fatom, fexact, fok = sel_fast_prepare(doc, fkind, fname);
        if fok {
            if (fkind == FastSelKind.AttrExists || fkind == FastSelKind.AttrEq)
                && fatom == ATOM_NONE && fexact == ATOM_NONE
            {
                return NONE_U32, AnserError.Ok;
            }
            return query_selector_fast_first(doc, scope_root, fkind, fname, fval, ftag, fatom, fexact),
                AnserError.Ok;
        }
    }
    return query_selector_slow(doc, scope_root, css, state);
}

fn query_selector_all_slow(
    doc:        const Engine&,
    scope_root: u32,
    css:        const u8[:],
    out:        u32[>..]&,
    state:      InteractionState,
) -> AnserError {
    var list = SelectorList { .. };
    let err = parse_selector(list, css);
    guard err == AnserError.Ok else { return err; }
    query_selector_walk_all(doc, scope_root, list, out, state);
    return AnserError.Ok;
}

fn query_selector_all(
    doc:        const Engine&,
    scope_root: u32,
    css:        const u8[:],
    out:        u32[>..]&,
    state:      InteractionState = InteractionState { .. },
) -> AnserError {
    let fkind, fname, fval = sel_classify_fast(css);
    if fkind != FastSelKind.None {
        let ftag, fatom, fexact, fok = sel_fast_prepare(doc, fkind, fname);
        if fok {
            if (fkind == FastSelKind.AttrExists || fkind == FastSelKind.AttrEq)
                && fatom == ATOM_NONE && fexact == ATOM_NONE
            {
                return AnserError.Ok;
            }
            query_selector_fast_all(doc, scope_root, fkind, fname, fval, ftag, fatom, fexact, out);
            return AnserError.Ok;
        }
    }
    return query_selector_all_slow(doc, scope_root, css, out, state);
}

fn matches_selector_str_slow(
    doc:     const Engine&,
    node_id: u32,
    css:     const u8[:],
    state:   InteractionState,
) -> bool, AnserError {
    var list = SelectorList { .. };
    let err = parse_selector(list, css);
    guard err == AnserError.Ok else { return false, err; }
    return matches_selector(doc, node_id, list, state), AnserError.Ok;
}

// Evaluates raw CSS selector `css` against `node_id` with zero-stack fast paths
// for `#id`, `.class`, `tag`, `[attr]`, and `[attr="val"]`.
fn matches_selector_str(
    doc:     const Engine&,
    node_id: u32,
    css:     const u8[:],
    state:   InteractionState = InteractionState { .. },
) -> bool, AnserError {
    guard node_id < doc.nodes.len else { return false, AnserError.Ok; }
    let fkind, fname, fval = sel_classify_fast(css);
    if fkind != FastSelKind.None {
        let ftag, fatom, fexact, fok = sel_fast_prepare(doc, fkind, fname);
        if fok {
            return sel_match_fast_node(doc, node_id, fkind, fname, fval, ftag, fatom, fexact),
                AnserError.Ok;
        }
    }
    return matches_selector_str_slow(doc, node_id, css, state);
}

fn closest_selector_str_slow(
    doc:     const Engine&,
    node_id: u32,
    css:     const u8[:],
    state:   InteractionState,
) -> u32, AnserError {
    var list = SelectorList { .. };
    let err = parse_selector(list, css);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let node_count = doc.nodes.len;
    var cur = node_id;
    var steps: u32 = 0;
    while cur != NONE_U32 && cur < node_count && steps < 256 {
        if doc.nodes[cur].kind == NODE_ELEMENT && matches_selector(doc, cur, list, state) {
            return cur, AnserError.Ok;
        }
        cur = doc.nodes[cur].parent;
        steps += 1;
    }
    return NONE_U32, AnserError.Ok;
}

// Finds the closest inclusive ancestor of `node_id` matching raw CSS selector `css`.
fn closest_selector_str(
    doc:     const Engine&,
    node_id: u32,
    css:     const u8[:],
    state:   InteractionState = InteractionState { .. },
) -> u32, AnserError {
    let node_count = doc.nodes.len;
    guard node_id < node_count else { return NONE_U32, AnserError.Ok; }
    let fkind, fname, fval = sel_classify_fast(css);
    if fkind != FastSelKind.None {
        let ftag, fatom, fexact, fok = sel_fast_prepare(doc, fkind, fname);
        if fok {
            var cur = node_id;
            var steps: u32 = 0;
            while cur != NONE_U32 && cur < node_count && steps < 256 {
                if sel_match_fast_node(doc, cur, fkind, fname, fval, ftag, fatom, fexact) {
                    return cur, AnserError.Ok;
                }
                cur = doc.nodes[cur].parent;
                steps += 1;
            }
            return NONE_U32, AnserError.Ok;
        }
    }
    return closest_selector_str_slow(doc, node_id, css, state);
}
