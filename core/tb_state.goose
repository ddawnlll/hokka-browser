// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// TreeBuilder state, scope checks, foster parenting, active formatting
// elements (Noah's Ark + adoption agency), and quirks detection for WHATWG
// HTML5 13.2.6 tree construction.

import std;
import utf8;
import limits;
import types;
import tags;
import atoms;
import dom;
import html_dom;
import foreign;
import tokenizer;

enum InsertionMode {
    Initial,
    BeforeHtml,
    BeforeHead,
    InHead,
    InHeadNoscript,
    AfterHead,
    InBody,
    Text,
    InTable,
    InTableText,
    InCaption,
    InColumnGroup,
    InTableBody,
    InRow,
    InCell,
    InSelect,
    InSelectInTable,
    InTemplate,
    AfterBody,
    InFrameset,
    AfterFrameset,
    AfterAfterBody,
    AfterAfterFrameset,
}

enum ScopeKind {
    Default,
    ListItem,
    Button,
    Table,
    Select,
}

enum TbStep {
    Done,
    Reprocess,
    DelegateHead,
    DelegateBody,
    DelegateTable,
    DelegateFrameset,
    Stop,
}

struct FormattingEntry {
    is_marker: bool = false,
    node_id:   u32  = NONE_U32,
}

struct InsertLoc {
    parent:      u32 = NONE_U32,
    before_node: u32 = NONE_U32,
}

root struct TreeBuilder {
    mode:                InsertionMode        = InsertionMode.Initial,
    orig_mode:           InsertionMode        = InsertionMode.Initial,
    scripting:           ScriptingMode        = ScriptingMode.Disabled,
    frameset_ok:         bool                 = true,
    foster_parenting:    bool                 = false,
    skip_next_lf:        bool                 = false,
    is_fragment:         bool                 = false,
    fragment_ctx_node:   u32                  = NONE_U32,
    fragment_ctx_tag:    HtmlTag              = HtmlTag.Unknown,
    fragment_ctx_ns:     Namespace            = Namespace.Html,
    head_element:        u32                  = NONE_U32,
    form_element:        u32                  = NONE_U32,
    char_offset:         i64                  = 0,
    open_elements:       u32[>..]             = [],
    active_formatting:   FormattingEntry[>..] = [],
    template_modes:      InsertionMode[>..]   = [],
    pending_table_chars: u8[>..]              = [],
    scratch_text:        u8[>..]              = [],
}

fn tb_init(tb: TreeBuilder&, scripting: ScriptingMode) {
    tb.mode = InsertionMode.Initial;
    tb.orig_mode = InsertionMode.Initial;
    tb.scripting = scripting;
    tb.frameset_ok = true;
    tb.foster_parenting = false;
    tb.skip_next_lf = false;
    tb.is_fragment = false;
    tb.fragment_ctx_node = NONE_U32;
    tb.fragment_ctx_tag = HtmlTag.Unknown;
    tb.fragment_ctx_ns = Namespace.Html;
    tb.head_element = NONE_U32;
    tb.form_element = NONE_U32;
    tb.char_offset = 0;
    if tb.open_elements.len > 0 { tb.open_elements.clear(); }
    if tb.active_formatting.len > 0 { tb.active_formatting.clear(); }
    if tb.template_modes.len > 0 { tb.template_modes.clear(); }
    if tb.pending_table_chars.len > 0 { tb.pending_table_chars.clear(); }
    if tb.scratch_text.len > 0 { tb.scratch_text.clear(); }
}

fn tb_current_node(tb: const TreeBuilder&) -> u32 {
    guard tb.open_elements.len > 0 else { return NONE_U32; }
    return tb.open_elements[tb.open_elements.len - 1];
}

// WHATWG 13.2.4.2 adjusted current node (returns fragment context node when
// open_elements holds only the synthetic root `<html>`).
fn tb_adjusted_current_node(tb: const TreeBuilder&) -> u32 {
    if tb.is_fragment && tb.open_elements.len == 1 && tb.fragment_ctx_node != NONE_U32 {
        return tb.fragment_ctx_node;
    }
    return tb_current_node(tb);
}

fn tb_push_open(tb: TreeBuilder&, doc: const Engine&, node_id: u32) -> AnserError {
    let max_d: i64 = doc.limits.max_depth;
    guard tb.open_elements.len < max_d else {
        return AnserError.DepthLimitExceeded;
    }
    tb.open_elements.push(node_id);
    return AnserError.Ok;
}

fn tb_pop_open(tb: TreeBuilder&) -> u32 {
    guard tb.open_elements.len > 0 else { return NONE_U32; }
    let id = tb.open_elements[tb.open_elements.len - 1];
    tb.open_elements.pop();
    return id;
}

fn tb_is_html_tag(doc: const Engine&, node_id: u32, tag: HtmlTag) -> bool {
    guard node_id < doc.nodes.len else { return false; }
    return doc.nodes[node_id].ns == Namespace.Html && doc.nodes[node_id].html_tag == tag;
}

fn tb_has_open_tag(tb: const TreeBuilder&, doc: const Engine&, tag: HtmlTag) -> bool {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        if tb_is_html_tag(doc, tb.open_elements[i], tag) {
            return true;
        }
        i -= 1;
    }
    return false;
}

fn tb_open_index(tb: const TreeBuilder&, node_id: u32) -> i64 {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        if tb.open_elements[i] == node_id {
            return i;
        }
        i -= 1;
    }
    return -1;
}

fn tb_remove_open_at(tb: TreeBuilder&, idx: i64) {
    let n = tb.open_elements.len;
    guard idx >= 0 && idx < n else { return; }
    let last = n - 1;
    var i = idx;
    while i < last {
        tb.open_elements[i] = tb.open_elements[i + 1];
        i += 1;
    }
    tb.open_elements.pop();
}

fn tb_is_scope_boundary(doc: const Engine&, node_id: u32, scope: ScopeKind) -> bool {
    guard node_id < doc.nodes.len else { return true; }
    let nd = doc.nodes[node_id];
    if scope == ScopeKind.Select {
        return !(nd.ns == Namespace.Html
            && (nd.html_tag == HtmlTag.Optgroup || nd.html_tag == HtmlTag.Option));
    }
    if scope == ScopeKind.Table {
        return nd.ns == Namespace.Html
            && (nd.html_tag == HtmlTag.Html || nd.html_tag == HtmlTag.Table || nd.html_tag == HtmlTag.Template);
    }
    if nd.ns == Namespace.Html {
        if nd.html_tag == HtmlTag.Applet || nd.html_tag == HtmlTag.Caption || nd.html_tag == HtmlTag.Html
            || nd.html_tag == HtmlTag.Table || nd.html_tag == HtmlTag.Td || nd.html_tag == HtmlTag.Th
            || nd.html_tag == HtmlTag.Marquee || nd.html_tag == HtmlTag.Object || nd.html_tag == HtmlTag.Template
        {
            return true;
        }
        if scope == ScopeKind.ListItem && (nd.html_tag == HtmlTag.Ol || nd.html_tag == HtmlTag.Ul) {
            return true;
        }
        if scope == ScopeKind.Button && nd.html_tag == HtmlTag.Button {
            return true;
        }
        return false;
    }
    let name = node_tag_name(doc, node_id);
    if nd.ns == Namespace.MathMl {
        return name == "mi" || name == "mo" || name == "mn" || name == "ms"
            || name == "mtext" || name == "annotation-xml";
    }
    if nd.ns == Namespace.Svg {
        return name == "foreignObject" || name == "desc" || name == "title";
    }
    return false;
}

fn tb_in_scope_tag(
    tb:    const TreeBuilder&,
    doc:   const Engine&,
    tag: HtmlTag,
    scope: ScopeKind,
) -> bool {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        let nid = tb.open_elements[i];
        if tb_is_html_tag(doc, nid, tag) {
            return true;
        }
        if tb_is_scope_boundary(doc, nid, scope) {
            return false;
        }
        i -= 1;
    }
    return false;
}

fn tb_in_scope_heading(tb: const TreeBuilder&, doc: const Engine&) -> bool {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        let nid = tb.open_elements[i];
        if doc.nodes[nid].ns == Namespace.Html && tag_is_heading(doc.nodes[nid].html_tag) {
            return true;
        }
        if tb_is_scope_boundary(doc, nid, ScopeKind.Default) {
            return false;
        }
        i -= 1;
    }
    return false;
}

fn tb_in_scope_node(tb: const TreeBuilder&, doc: const Engine&, target: u32) -> bool {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        let nid = tb.open_elements[i];
        if nid == target { return true; }
        if tb_is_scope_boundary(doc, nid, ScopeKind.Default) { return false; }
        i -= 1;
    }
    return false;
}

fn tb_is_table_foster_target(doc: const Engine&, node_id: u32) -> bool {
    guard node_id < doc.nodes.len && doc.nodes[node_id].ns == Namespace.Html else { return false; }
    let t = doc.nodes[node_id].html_tag;
    return t == HtmlTag.Table || t == HtmlTag.Tbody || t == HtmlTag.Tfoot
        || t == HtmlTag.Thead || t == HtmlTag.Tr;
}

fn tb_insert_loc(tb: const TreeBuilder&, doc: const Engine&, override_target: u32 = NONE_U32) -> InsertLoc {
    var target = if override_target != NONE_U32 { override_target } else { tb_current_node(tb) };
    if target == NONE_U32 {
        return InsertLoc { parent: doc.doc_root, before_node: NONE_U32 };
    }
    if tb.foster_parenting && tb_is_table_foster_target(doc, target) {
        var last_tmpl_idx: i64 = -1;
        var last_tbl_idx:  i64 = -1;
        var i = tb.open_elements.len - 1;
        while i >= 0 {
            let nid = tb.open_elements[i];
            if last_tmpl_idx < 0 && tb_is_html_tag(doc, nid, HtmlTag.Template) {
                last_tmpl_idx = i;
            }
            if last_tbl_idx < 0 && tb_is_html_tag(doc, nid, HtmlTag.Table) {
                last_tbl_idx = i;
            }
            i -= 1;
        }
        if last_tmpl_idx >= 0 && (last_tbl_idx < 0 || last_tmpl_idx > last_tbl_idx) {
            let tmpl = tb.open_elements[last_tmpl_idx];
            return InsertLoc { parent: doc.nodes[tmpl].text_off, before_node: NONE_U32 };
        }
        if last_tbl_idx < 0 {
            return InsertLoc { parent: tb.open_elements[0], before_node: NONE_U32 };
        }
        let tbl = tb.open_elements[last_tbl_idx];
        let tbl_parent = doc.nodes[tbl].parent;
        if tbl_parent != NONE_U32 {
            return InsertLoc { parent: tbl_parent, before_node: tbl };
        }
        let prev_el = tb.open_elements[last_tbl_idx - 1];
        let prev_parent = if tb_is_html_tag(doc, prev_el, HtmlTag.Template) {
            doc.nodes[prev_el].text_off
        } else {
            prev_el
        };
        return InsertLoc { parent: prev_parent, before_node: NONE_U32 };
    }

    if tb_is_html_tag(doc, target, HtmlTag.Template) && doc.nodes[target].text_off != NONE_U32 {
        return InsertLoc { parent: doc.nodes[target].text_off, before_node: NONE_U32 };
    }
    return InsertLoc { parent: target, before_node: NONE_U32 };
}

fn tb_insert_node_at(doc: Engine&, loc: InsertLoc, child: u32) {
    if loc.before_node != NONE_U32 {
        tb_insert_before(doc, loc.parent, child, loc.before_node);
    } else {
        tb_append_child(doc, loc.parent, child);
    }
}

fn tb_insert_text(tb: const TreeBuilder&, doc: Engine&, text: const u8[:]) -> AnserError {
    guard text.len > 0 else { return AnserError.Ok; }
    let loc = tb_insert_loc(tb, doc);
    if loc.parent == doc.doc_root { return AnserError.Ok; }
    let prev = if loc.before_node != NONE_U32 {
        doc.nodes[loc.before_node].prev_sibling
    } else {
        doc.nodes[loc.parent].last_child
    };
    if prev != NONE_U32 && doc.nodes[prev].kind == NODE_TEXT {
        return append_text_to_node(doc, prev, text);
    }
    let tid, err = create_text(doc, text);
    guard err == AnserError.Ok else { return err; }
    tb_insert_node_at(doc, loc, tid);
    return AnserError.Ok;
}

// Inserts a comment or PI using the current insertion location unless the
// insertion mode supplies an explicit parent. Returns any DOM allocation error.
fn tb_insert_comment_or_pi(
    tb:     const TreeBuilder&,
    doc:    Engine&,
    tok:    const Tokenizer&,
    target: u32 = NONE_U32,
) -> AnserError {
    var cid = NONE_U32;
    var err = AnserError.Ok;
    if tok.kind == TokKind.ProcessingInstruction {
        cid, err = create_processing_instruction(doc, tok.name_buf[..], tok.text_buf[..]);
    } else {
        cid, err = create_comment(doc, tok.text_buf[..]);
    }
    guard err == AnserError.Ok else { return err; }
    if target != NONE_U32 {
        tb_append_child(doc, target, cid);
        return AnserError.Ok;
    }
    let loc = tb_insert_loc(tb, doc);
    tb_insert_node_at(doc, loc, cid);
    return AnserError.Ok;
}

fn tb_copy_tok_attrs(
    doc: Engine&,
    nid: u32,
    tok: const Tokenizer&,
    ns:  Namespace,
) -> AnserError {
    for i in tok.attrs.len {
        let raw_name = tok_attr_name(tok, i);
        let val = tok_attr_val(tok, i);
        var aname = raw_name;
        var ans = AttrNamespace.None;
        if ns != Namespace.Html {
            if ns == Namespace.Svg {
                aname = adjust_svg_attr_name(raw_name);
            } else if ns == Namespace.MathMl {
                aname = adjust_mathml_attr_name(raw_name);
            }
            let local_n, fns = adjust_foreign_attr_ns(aname);
            aname = local_n;
            ans = fns;
        }
        let atom, aerr = intern_atom(doc, aname);
        guard aerr == AnserError.Ok else { return aerr; }
        let serr = tb_set_attr(doc, nid, atom, val, ans);
        guard serr == AnserError.Ok else { return serr; }
    }
    return AnserError.Ok;
}

fn tb_create_element_from_tok(
    doc: Engine&,
    tok: const Tokenizer&,
    ns:  Namespace,
) -> u32, AnserError {
    let raw = tok.name_buf[..];
    var tag = HtmlTag.Unknown;
    var nid = NONE_U32;
    var err = AnserError.Ok;
    if ns == Namespace.Html {
        tag = lookup_html_tag(raw);
        if tag == HtmlTag.Unknown {
            let n, e = create_element(doc, tag, ns, raw);
            nid = n;
            err = e;
        } else {
            let n, e = create_element(doc, tag, ns);
            nid = n;
            err = e;
        }
    } else if ns == Namespace.Svg {
        let adj = adjust_svg_tag_name(raw);
        let svg_tag = if adj == "svg" { HtmlTag.Svg } else { HtmlTag.Unknown };
        let n, e = create_element(doc, svg_tag, ns, adj);
        nid = n;
        err = e;
    } else {
        let n, e = create_element(doc, HtmlTag.Unknown, ns, raw);
        nid = n;
        err = e;
    }
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let aerr = tb_copy_tok_attrs(doc, nid, tok, ns);
    guard aerr == AnserError.Ok else { return NONE_U32, aerr; }
    return nid, AnserError.Ok;
}

fn tb_insert_html_element_tok(
    tb:  TreeBuilder&,
    doc: Engine&,
    tok: const Tokenizer&,
) -> u32, AnserError {
    let nid, err = tb_create_element_from_tok(doc, tok, Namespace.Html);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let loc = tb_insert_loc(tb, doc);
    tb_insert_node_at(doc, loc, nid);
    let perr = tb_push_open(tb, doc, nid);
    guard perr == AnserError.Ok else { return NONE_U32, perr; }
    return nid, AnserError.Ok;
}

fn tb_insert_html_element_tag(
    tb:  TreeBuilder&,
    doc: Engine&,
    tag: HtmlTag,
) -> u32, AnserError {
    let nid, err = create_element(doc, tag, Namespace.Html);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let loc = tb_insert_loc(tb, doc);
    tb_insert_node_at(doc, loc, nid);
    let perr = tb_push_open(tb, doc, nid);
    guard perr == AnserError.Ok else { return NONE_U32, perr; }
    return nid, AnserError.Ok;
}

fn tb_insert_foreign_element_tok(
    tb:  TreeBuilder&,
    doc: Engine&,
    tok: const Tokenizer&,
    ns:  Namespace,
) -> u32, AnserError {
    let nid, err = tb_create_element_from_tok(doc, tok, ns);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let loc = tb_insert_loc(tb, doc);
    tb_insert_node_at(doc, loc, nid);
    if !tok.self_closing {
        let perr = tb_push_open(tb, doc, nid);
        guard perr == AnserError.Ok else { return NONE_U32, perr; }
    }
    return nid, AnserError.Ok;
}

fn tb_copy_missing_attrs_from_tok(doc: Engine&, nid: u32, tok: const Tokenizer&) -> AnserError {
    for i in tok.attrs.len {
        let name = tok_attr_name(tok, i);
        let atom, aerr = intern_atom(doc, name);
        guard aerr == AnserError.Ok else { return aerr; }
        if !tb_has_attr(doc, nid, atom) {
            let serr = tb_set_attr(doc, nid, atom, tok_attr_val(tok, i));
            guard serr == AnserError.Ok else { return serr; }
        }
    }
    return AnserError.Ok;
}

fn tb_pop_until_tag(tb: TreeBuilder&, doc: const Engine&, tag: HtmlTag) {
    while tb.open_elements.len > 0 {
        let popped = tb_pop_open(tb);
        if tb_is_html_tag(doc, popped, tag) {
            return;
        }
    }
}

fn tb_generate_implied_end_tags(
    tb:      TreeBuilder&,
    doc:     const Engine&,
    exclude: HtmlTag = HtmlTag.Unknown,
) {
    while tb.open_elements.len > 0 {
        let cur = tb_current_node(tb);
        guard doc.nodes[cur].ns == Namespace.Html else { return; }
        let t = doc.nodes[cur].html_tag;
        if t == exclude { return; }
        if t == HtmlTag.Dd || t == HtmlTag.Dt || t == HtmlTag.Li || t == HtmlTag.Optgroup
            || t == HtmlTag.Option || t == HtmlTag.P || t == HtmlTag.Rb || t == HtmlTag.Rp
            || t == HtmlTag.Rt || t == HtmlTag.Rtc
        {
            let _ = tb_pop_open(tb);
        } else {
            return;
        }
    }
}

fn tb_generate_implied_end_tags_thoroughly(tb: TreeBuilder&, doc: const Engine&) {
    while tb.open_elements.len > 0 {
        let cur = tb_current_node(tb);
        guard doc.nodes[cur].ns == Namespace.Html else { return; }
        let t = doc.nodes[cur].html_tag;
        if t == HtmlTag.Caption || t == HtmlTag.Colgroup || t == HtmlTag.Dd || t == HtmlTag.Dt
            || t == HtmlTag.Li || t == HtmlTag.Optgroup || t == HtmlTag.Option || t == HtmlTag.P
            || t == HtmlTag.Rb || t == HtmlTag.Rp || t == HtmlTag.Rt || t == HtmlTag.Rtc
            || t == HtmlTag.Tbody || t == HtmlTag.Td || t == HtmlTag.Tfoot || t == HtmlTag.Th
            || t == HtmlTag.Thead || t == HtmlTag.Tr
        {
            let _ = tb_pop_open(tb);
        } else {
            return;
        }
    }
}

fn tb_close_p_if_in_button_scope(tb: TreeBuilder&, doc: const Engine&) {
    if tb_in_scope_tag(tb, doc, HtmlTag.P, ScopeKind.Button) {
        tb_generate_implied_end_tags(tb, doc, HtmlTag.P);
        tb_pop_until_tag(tb, doc, HtmlTag.P);
    }
}

// ---- Active formatting elements & Adoption Agency (WHATWG 13.2.4.3 / 13.2.6.4.7) ----

fn tb_attrs_equal(doc: const Engine&, a: u32, b: u32) -> bool {
    let al = doc.nodes[a].attr_count;
    if al != doc.nodes[b].attr_count { return false; }
    let sa: i64 = doc.nodes[a].attr_start;
    let sb: i64 = doc.nodes[b].attr_start;
    let n:  i64 = al;
    for i in n {
        let aa = doc.attrs[sa + i];
        var matched = false;
        for j in n {
            let ab = doc.attrs[sb + j];
            if aa.name_atom == ab.name_atom && aa.ns == ab.ns
                && attr_value_slice(doc, aa) == attr_value_slice(doc, ab)
            {
                matched = true;
                break;
            }
        }
        if !matched { return false; }
    }
    return true;
}

fn tb_remove_afe_at(tb: TreeBuilder&, idx: i64) {
    let n = tb.active_formatting.len;
    guard idx >= 0 && idx < n else { return; }
    let last = n - 1;
    var i = idx;
    while i < last {
        tb.active_formatting[i] = tb.active_formatting[i + 1];
        i += 1;
    }
    tb.active_formatting.pop();
}

fn tb_push_afe_marker(tb: TreeBuilder&) {
    tb.active_formatting.push(FormattingEntry { is_marker: true, node_id: NONE_U32 });
}

fn tb_clear_afe_to_marker(tb: TreeBuilder&) {
    while tb.active_formatting.len > 0 {
        let top = tb.active_formatting[tb.active_formatting.len - 1];
        tb.active_formatting.pop();
        if top.is_marker { return; }
    }
}

fn tb_push_afe(tb: TreeBuilder&, doc: const Engine&, node_id: u32) {
    // Noah's Ark clause: at most 3 identical formatting elements since last marker.
    var matches:      i64 = 0;
    var earliest_idx: i64 = -1;
    var i = tb.active_formatting.len - 1;
    while i >= 0 {
        let e = tb.active_formatting[i];
        if e.is_marker { break; }
        let nd_e = doc.nodes[e.node_id];
        let nd_n = doc.nodes[node_id];
        if nd_e.ns == nd_n.ns && nd_e.html_tag == nd_n.html_tag && nd_e.tag_atom == nd_n.tag_atom
            && tb_attrs_equal(doc, e.node_id, node_id)
        {
            matches += 1;
            earliest_idx = i;
        }
        i -= 1;
    }
    if matches >= 3 && earliest_idx >= 0 {
        tb_remove_afe_at(tb, earliest_idx);
    }
    tb.active_formatting.push(FormattingEntry { is_marker: false, node_id: node_id });
}

fn tb_clone_element_shallow(doc: Engine&, src_id: u32) -> u32, AnserError {
    let nd = doc.nodes[src_id];
    let cname = if nd.tag_atom != ATOM_NONE { atom_slice(doc, nd.tag_atom) } else { "" };
    let cid, err = create_element(doc, nd.html_tag, nd.ns, cname);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    let astart: i64 = nd.attr_start;
    let alen:   i64 = nd.attr_count;
    for i in alen {
        let a = doc.attrs[astart + i];
        let val = attr_value_slice(doc, a);
        let serr = tb_set_attr(doc, cid, a.name_atom, val, a.ns);
        guard serr == AnserError.Ok else { return NONE_U32, serr; }
    }
    return cid, AnserError.Ok;
}

fn tb_reconstruct_afe(tb: TreeBuilder&, doc: Engine&) -> AnserError {
    guard tb.active_formatting.len > 0 else { return AnserError.Ok; }
    let last_idx = tb.active_formatting.len - 1;
    let last = tb.active_formatting[last_idx];
    if last.is_marker || tb_open_index(tb, last.node_id) >= 0 {
        return AnserError.Ok;
    }
    var idx = last_idx;
    while idx > 0 {
        let prev = tb.active_formatting[idx - 1];
        if prev.is_marker || tb_open_index(tb, prev.node_id) >= 0 {
            break;
        }
        idx -= 1;
    }
    let afe_n = tb.active_formatting.len;
    while idx < afe_n {
        let entry = tb.active_formatting[idx];
        let clone_id, err = tb_clone_element_shallow(doc, entry.node_id);
        guard err == AnserError.Ok else { return err; }
        let loc = tb_insert_loc(tb, doc);
        tb_insert_node_at(doc, loc, clone_id);
        let perr = tb_push_open(tb, doc, clone_id);
        guard perr == AnserError.Ok else { return perr; }
        tb.active_formatting[idx].node_id = clone_id;
        idx += 1;
    }
    return AnserError.Ok;
}

fn tb_find_afe_by_tag(tb: const TreeBuilder&, doc: const Engine&, tag: HtmlTag) -> i64 {
    var i = tb.active_formatting.len - 1;
    while i >= 0 {
        let e = tb.active_formatting[i];
        if e.is_marker { return -1; }
        if tb_is_html_tag(doc, e.node_id, tag) { return i; }
        i -= 1;
    }
    return -1;
}

fn tb_find_afe_by_node(tb: const TreeBuilder&, node_id: u32) -> i64 {
    var i = tb.active_formatting.len - 1;
    while i >= 0 {
        let e = tb.active_formatting[i];
        if !e.is_marker && e.node_id == node_id { return i; }
        i -= 1;
    }
    return -1;
}

fn tb_insert_open_at(tb: TreeBuilder&, doc: const Engine&, idx: i64, node_id: u32) -> AnserError {
    let max_d: i64 = doc.limits.max_depth;
    guard tb.open_elements.len < max_d else { return AnserError.DepthLimitExceeded; }
    tb.open_elements.push(node_id);
    var i = tb.open_elements.len - 1;
    while i > idx {
        tb.open_elements[i] = tb.open_elements[i - 1];
        i -= 1;
    }
    tb.open_elements[idx] = node_id;
    return AnserError.Ok;
}

// WHATWG 13.2.6.4.7 Adoption Agency Algorithm (capped at 8 outer / 3 inner iterations).
fn tb_run_adoption_agency(tb: TreeBuilder&, doc: Engine&, tag: HtmlTag) -> AnserError {
    let cur = tb_current_node(tb);
    if tb_is_html_tag(doc, cur, tag) && tb_find_afe_by_node(tb, cur) < 0 {
        let _ = tb_pop_open(tb);
        return AnserError.Ok;
    }
    var outer: i64 = 0;
    while outer < 8 {
        outer += 1;
        let fmt_afe_idx = tb_find_afe_by_tag(tb, doc, tag);
        if fmt_afe_idx < 0 {
            // Fallback: close matching element in open elements if not in AFE.
            var k = tb.open_elements.len - 1;
            while k >= 0 {
                let nid = tb.open_elements[k];
                if tb_is_html_tag(doc, nid, tag) {
                    tb_generate_implied_end_tags(tb, doc, tag);
                    tb_pop_until_tag(tb, doc, tag);
                    return AnserError.Ok;
                }
                if doc.nodes[nid].ns == Namespace.Html && tag_is_special(doc.nodes[nid].html_tag) {
                    return AnserError.Ok;
                }
                k -= 1;
            }
            return AnserError.Ok;
        }
        let fmt_el = tb.active_formatting[fmt_afe_idx].node_id;
        let fmt_open_idx = tb_open_index(tb, fmt_el);
        if fmt_open_idx < 0 {
            tb_remove_afe_at(tb, fmt_afe_idx);
            return AnserError.Ok;
        }
        if !tb_in_scope_node(tb, doc, fmt_el) {
            return AnserError.Ok;
        }

        // Find furthest block: first special element after `fmt_el` in open_elements.
        var fb_open_idx: i64 = -1;
        let open_n = tb.open_elements.len;
        var s = fmt_open_idx + 1;
        while s < open_n {
            let cand = tb.open_elements[s];
            if doc.nodes[cand].ns == Namespace.Html && tag_is_special(doc.nodes[cand].html_tag) {
                fb_open_idx = s;
                break;
            }
            s += 1;
        }
        if fb_open_idx < 0 {
            while tb.open_elements.len > fmt_open_idx {
                let _ = tb_pop_open(tb);
            }
            tb_remove_afe_at(tb, fmt_afe_idx);
            return AnserError.Ok;
        }

        let fb = tb.open_elements[fb_open_idx];
        let common_ancestor = tb.open_elements[fmt_open_idx - 1];
        var bookmark = fmt_afe_idx;
        var node_open_idx = fb_open_idx;
        var last_node = fb;
        var inner: i64 = 0;

        while true {
            inner += 1;
            node_open_idx -= 1;
            let node = tb.open_elements[node_open_idx];
            if node == fmt_el { break; }
            var node_afe_idx = tb_find_afe_by_node(tb, node);
            if inner > 3 && node_afe_idx >= 0 {
                tb_remove_afe_at(tb, node_afe_idx);
                if node_afe_idx < bookmark { bookmark -= 1; }
                node_afe_idx = -1;
            }
            if node_afe_idx < 0 {
                tb_remove_open_at(tb, node_open_idx);
                continue;
            }
            let clone_id, cerr = tb_clone_element_shallow(doc, node);
            guard cerr == AnserError.Ok else { return cerr; }
            tb.active_formatting[node_afe_idx].node_id = clone_id;
            tb.open_elements[node_open_idx] = clone_id;
            if last_node == fb {
                bookmark = node_afe_idx + 1;
            }
            tb_remove_node(doc, last_node);
            tb_append_child(doc, clone_id, last_node);
            last_node = clone_id;
        }

        tb_remove_node(doc, last_node);
        let ins_loc = tb_insert_loc(tb, doc, common_ancestor);
        tb_insert_node_at(doc, ins_loc, last_node);

        let new_fmt, ferr = tb_clone_element_shallow(doc, fmt_el);
        guard ferr == AnserError.Ok else { return ferr; }
        reparent_children(doc, fb, new_fmt);
        tb_append_child(doc, fb, new_fmt);

        // Move formatting entry in AFE to bookmark.
        let cur_fmt_afe = tb_find_afe_by_node(tb, fmt_el);
        if cur_fmt_afe >= 0 {
            tb_remove_afe_at(tb, cur_fmt_afe);
            if cur_fmt_afe < bookmark { bookmark -= 1; }
        }
        tb.active_formatting.push(FormattingEntry { is_marker: false, node_id: new_fmt });
        var bi = tb.active_formatting.len - 1;
        while bi > bookmark {
            tb.active_formatting[bi] = tb.active_formatting[bi - 1];
            bi -= 1;
        }
        tb.active_formatting[bookmark] = FormattingEntry { is_marker: false, node_id: new_fmt };

        // Remove `fmt_el` from open_elements and insert `new_fmt` right after `fb`.
        let cur_fmt_open = tb_open_index(tb, fmt_el);
        if cur_fmt_open >= 0 { tb_remove_open_at(tb, cur_fmt_open); }
        let new_fb_open = tb_open_index(tb, fb);
        let ierr = tb_insert_open_at(tb, doc, new_fb_open + 1, new_fmt);
        guard ierr == AnserError.Ok else { return ierr; }
    }
    return AnserError.Ok;
}

// WHATWG 13.2.4.1 Reset the insertion mode appropriately.
fn tb_reset_insertion_mode(tb: TreeBuilder&, doc: const Engine&) {
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        let last = i == 0;
        let nid = tb.open_elements[i];
        var eff_ns = doc.nodes[nid].ns;
        var eff_tag = doc.nodes[nid].html_tag;
        if last && tb.is_fragment {
            eff_ns = tb.fragment_ctx_ns;
            eff_tag = tb.fragment_ctx_tag;
        }
        if eff_ns == Namespace.Html {
            match eff_tag {
                Select => {
                    var anc = i;
                    while anc > 0 {
                        anc -= 1;
                        let an = doc.nodes[tb.open_elements[anc]];
                        if an.ns == Namespace.Html && an.html_tag == HtmlTag.Template { break; }
                        if an.ns == Namespace.Html && an.html_tag == HtmlTag.Table {
                            tb.mode = InsertionMode.InSelectInTable;
                            return;
                        }
                    }
                    tb.mode = InsertionMode.InSelect;
                    return;
                },
                Td, Th => {
                    if !last {
                        tb.mode = InsertionMode.InCell;
                        return;
                    }
                },
                Tr => { tb.mode = InsertionMode.InRow; return; },
                Tbody, Thead, Tfoot => { tb.mode = InsertionMode.InTableBody; return; },
                Caption => { tb.mode = InsertionMode.InCaption; return; },
                Colgroup => { tb.mode = InsertionMode.InColumnGroup; return; },
                Table => { tb.mode = InsertionMode.InTable; return; },
                Template => {
                    if tb.template_modes.len > 0 {
                        tb.mode = tb.template_modes[tb.template_modes.len - 1];
                        return;
                    }
                },
                Head => {
                    if !last {
                        tb.mode = InsertionMode.InHead;
                        return;
                    }
                },
                Body => { tb.mode = InsertionMode.InBody; return; },
                Frameset => { tb.mode = InsertionMode.InFrameset; return; },
                Html => {
                    if tb.head_element == NONE_U32 {
                        tb.mode = InsertionMode.BeforeHead;
                    } else {
                        tb.mode = InsertionMode.AfterHead;
                    }
                    return;
                },
                _ => {},
            }
        }
        if last {
            tb.mode = InsertionMode.InBody;
            return;
        }
        i -= 1;
    }
    tb.mode = InsertionMode.InBody;
}

fn tb_starts_with_ci(s: const u8[:], pref: const u8[:]) -> bool {
    guard s.len >= pref.len else { return false; }
    return ascii_eq_ignore_case(s[0..pref.len], pref);
}

fn tb_quirks_for_doctype(tok: const Tokenizer&) -> QuirksMode {
    if tok.force_quirks || !tok.has_name || tok.name_buf[..] != "html" {
        return QuirksMode.Quirks;
    }
    if !tok.has_pub_id && !tok.has_sys_id {
        return QuirksMode.NoQuirks;
    }
    let pub_s = tok.pub_id_buf[..];
    let sys_s = tok.sys_id_buf[..];
    if tok.has_pub_id {
        if ascii_eq_ignore_case(pub_s, "-//W3O//DTD W3 HTML Strict 3.0//EN//")
            || ascii_eq_ignore_case(pub_s, "-/W3C/DTD HTML 4.0 Transitional/EN")
            || ascii_eq_ignore_case(pub_s, "HTML")
        {
            return QuirksMode.Quirks;
        }
        if tb_starts_with_ci(pub_s, "-//W3C//DTD XHTML 1.0 Frameset//")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD XHTML 1.0 Transitional//")
        {
            return QuirksMode.LimitedQuirks;
        }
        if tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.01 Frameset//")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.01 Transitional//")
        {
            return if tok.has_sys_id { QuirksMode.LimitedQuirks } else { QuirksMode.Quirks };
        }
        if tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.0 Frameset//")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.0 Transitional//")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 3.")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 2.")
            || tb_starts_with_ci(pub_s, "-//W3C//DTD HTML Experimental ")
            || tb_starts_with_ci(pub_s, "-//IETF//DTD ")
            || tb_starts_with_ci(pub_s, "+//Silmaril//dtd html Pro v0r11 19970101//")
        {
            return QuirksMode.Quirks;
        }
        if tb_starts_with_ci(pub_s, "-//W3C//DTD H")
            && !ascii_eq_ignore_case(pub_s, "-//W3C//DTD HTML 4.01//EN")
            && !ascii_eq_ignore_case(pub_s, "-//W3C//DTD HTML 4.0//EN")
            && !tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.01 Strict//")
            && !tb_starts_with_ci(pub_s, "-//W3C//DTD HTML 4.0 Strict//")
        {
            return QuirksMode.Quirks;
        }
    }
    if tok.has_sys_id
        && ascii_eq_ignore_case(
            sys_s,
            "http://www.ibm.com/data/dtd/v11/ibmxhtml1-transitional.dtd",
        )
    {
        return QuirksMode.Quirks;
    }
    return QuirksMode.NoQuirks;
}
