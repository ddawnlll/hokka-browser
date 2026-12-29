// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Iterative DOM tree serializers (`format_html5lib_tree` for official
// html5lib-tests `#document` output and `format_dom_debug`).

import std;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;

struct DumpFrame {
    node_id:         u32  = NONE_U32,
    depth:           u32  = 0,
    is_tmpl_content: bool = false,
}

fn dump_indent(out: u8[>..]&, depth: u32) {
    out.append("| ");
    let n: i64 = depth;
    for _ in n {
        out.append("  ");
    }
}

fn attr_ns_prefix(ns: AttrNamespace) -> const u8[:] {
    return match ns {
        XLink => "xlink ",
        Xml => "xml ",
        Xmlns => "xmlns ",
        None => "",
    };
}

// Formats full attribute display key (with foreign namespace prefix if needed).
fn format_attr_key(doc: const Engine&, a: Attr, out: u8[>..]&) {
    let name = atom_slice(doc, a.name_atom);
    if a.ns == AttrNamespace.Xmlns && name == "xmlns" {
        out.append("xmlns");
        return;
    }
    let pfx = attr_ns_prefix(a.ns);
    if pfx.len > 0 {
        out.append(pfx);
    }
    out.append(name);
}

fn cmp_attr_keys(doc: const Engine&, a: Attr, b: Attr) -> i64 {
    var ka: u8[..128] = [];
    var kb: u8[..128] = [];
    let pa = attr_ns_prefix(a.ns);
    let na = atom_slice(doc, a.name_atom);
    let pb = attr_ns_prefix(b.ns);
    let nb = atom_slice(doc, b.name_atom);

    if !(a.ns == AttrNamespace.Xmlns && na == "xmlns") {
        for ch in pa { if ka.len < 128 { ka.push(ch); } }
    }
    for ch in na { if ka.len < 128 { ka.push(ch); } }

    if !(b.ns == AttrNamespace.Xmlns && nb == "xmlns") {
        for ch in pb { if kb.len < 128 { kb.push(ch); } }
    }
    for ch in nb { if kb.len < 128 { kb.push(ch); } }

    let m = if ka.len < kb.len { ka.len } else { kb.len };
    for i in m {
        if ka[i] != kb[i] {
            return if ka[i] < kb[i] { -1 } else { 1 };
        }
    }
    if ka.len == kb.len { return 0; }
    return if ka.len < kb.len { -1 } else { 1 };
}

fn dump_element_attrs(doc: const Engine&, node_id: u32, depth: u32, out: u8[>..]&) {
    let start: i64 = doc.nodes[node_id].attr_start;
    let alen:  i64 = doc.nodes[node_id].attr_count;
    guard alen > 0 else { return; }

    // Insertion-sort attribute indices (typical elements have 1-10 attributes).
    var order: i64[>..] = [];
    for i in alen {
        order.push(start + i);
    }
    var i: i64 = 1;
    while i < alen {
        let key_idx = order[i];
        var j = i - 1;
        while j >= 0 && cmp_attr_keys(doc, doc.attrs[order[j]], doc.attrs[key_idx]) > 0 {
            order[j + 1] = order[j];
            j -= 1;
        }
        order[j + 1] = key_idx;
        i += 1;
    }

    for k in alen {
        let a = doc.attrs[order[k]];
        dump_indent(out, depth);
        format_attr_key(doc, a, out);
        out.append("=\"");
        out.append(attr_value_slice(doc, a));
        out.append("\"\n");
    }
}

fn dump_push_children_rev(
    doc:    const Engine&,
    parent: u32,
    depth:  u32,
    stack:  DumpFrame[>..]&,
) {
    var ch = doc.nodes[parent].last_child;
    while ch != NONE_U32 {
        stack.push(DumpFrame { node_id: ch, depth: depth, is_tmpl_content: false });
        ch = doc.nodes[ch].prev_sibling;
    }
}

// Serializes `doc` into the official `html5lib-tests` `#document` tree format.
fn format_html5lib_tree(doc: const Engine&, out: u8[>..]&) -> AnserError {
    guard doc.doc_root < doc.nodes.len else { return AnserError.Ok; }
    var stack: DumpFrame[>..] = [];
    dump_push_children_rev(doc, doc.doc_root, 0, stack);

    while stack.len > 0 {
        let frame = stack[stack.len - 1];
        stack.pop();

        if frame.is_tmpl_content {
            dump_indent(out, frame.depth);
            out.append("content\n");
            dump_push_children_rev(doc, frame.node_id, frame.depth + 1, stack);
            continue;
        }

        let nid = frame.node_id;
        guard nid < doc.nodes.len else { continue; }
        let nd = doc.nodes[nid];
        dump_indent(out, frame.depth);

        match nd.kind {
            NODE_DOCTYPE => {
                let dname = doctype_name_slice(doc, nd.text_off);
                let pub_id = doctype_pub_slice(doc, nd.text_off);
                let sys_id = doctype_sys_slice(doc, nd.text_off);
                out.append("<!DOCTYPE ");
                out.append(dname);
                if pub_id.len > 0 || sys_id.len > 0 {
                    out.append(" \"");
                    out.append(pub_id);
                    out.append("\" \"");
                    out.append(sys_id);
                    out.push('"');
                }
                out.append(">\n");
            },
            NODE_COMMENT => {
                out.append("<!-- ");
                out.append(node_text_slice(doc, nid));
                out.append(" -->\n");
            },
            NODE_PI => {
                out.append("<?");
                out.append(node_tag_name(doc, nid));
                out.push(' ');
                out.append(node_text_slice(doc, nid));
                out.append("?>\n");
            },
            NODE_TEXT => {
                out.push('"');
                out.append(node_text_slice(doc, nid));
                out.append("\"\n");
            },
            NODE_ELEMENT => {
                out.push('<');
                if nd.ns == Namespace.Svg {
                    out.append("svg ");
                } else if nd.ns == Namespace.MathMl {
                    out.append("math ");
                }
                out.append(node_tag_name(doc, nid));
                out.append(">\n");
                dump_element_attrs(doc, nid, frame.depth + 1, out);

                // Push normal children first (LIFO), then template content on top?
                // In html5lib format, `content` appears before any direct children.
                dump_push_children_rev(doc, nid, frame.depth + 1, stack);
                if nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Template
                    && nd.text_off != NONE_U32
                {
                    stack.push(DumpFrame {
                        node_id:         nd.text_off,
                        depth:           frame.depth + 1,
                        is_tmpl_content: true,
                    });
                }
            },
            _ => {
                out.append("#fragment\n");
                dump_push_children_rev(doc, nid, frame.depth + 1, stack);
            },
        }
    }
    return AnserError.Ok;
}

fn format_dom_debug(doc: const Engine&, out: u8[>..]&) -> AnserError {
    return format_html5lib_tree(doc, out);
}

// ---- WHATWG 13.3 HTML Fragment Serializer ----------------------------------

fn ser_append_bounded(out: u8[>..]&, s: const u8[:], max_bytes: i64) -> AnserError {
    guard out.len + s.len <= max_bytes else { return AnserError.TextLimitExceeded; }
    if s.len > 0 { out.append(s); }
    return AnserError.Ok;
}

fn ser_push_bounded(out: u8[>..]&, b: u8, max_bytes: i64) -> AnserError {
    guard out.len + 1 <= max_bytes else { return AnserError.TextLimitExceeded; }
    out.push(b);
    return AnserError.Ok;
}

// Escapes text or attribute values per WHATWG 13.3 "escaping a string".
fn ser_append_escaped(
    out:       u8[>..]&,
    s:         const u8[:],
    in_attr:   bool,
    max_bytes: i64,
) -> AnserError {
    let n = s.len;
    var i: i64 = 0;
    while i < n {
        let b = s[i];
        if b == '&' {
            let err = ser_append_bounded(out, "&amp;", max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 1;
        } else if b == 0xC2 && i + 1 < n && s[i + 1] == 0xA0 {
            let err = ser_append_bounded(out, "&nbsp;", max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 2;
        } else if in_attr && b == '"' {
            let err = ser_append_bounded(out, "&quot;", max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 1;
        } else if !in_attr && b == '<' {
            let err = ser_append_bounded(out, "&lt;", max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 1;
        } else if !in_attr && b == '>' {
            let err = ser_append_bounded(out, "&gt;", max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 1;
        } else {
            let err = ser_push_bounded(out, b, max_bytes);
            guard err == AnserError.Ok else { return err; }
            i += 1;
        }
    }
    return AnserError.Ok;
}

// Returns true when direct Text children of `parent_id` must be emitted raw
// without HTML entity escaping per WHATWG 13.3.
fn ser_parent_is_literal_text(doc: const Engine&, parent_id: u32) -> bool {
    guard parent_id < doc.nodes.len else { return false; }
    let nd = doc.nodes[parent_id];
    guard nd.kind == NODE_ELEMENT && nd.ns == Namespace.Html else { return false; }
    return match nd.html_tag {
        Style, Script, Xmp, Iframe, Noembed, Noframes, Plaintext => true,
        Noscript => doc.scripting == ScriptingMode.Enabled,
        _ => false,
    };
}

fn ser_emit_close_tag(doc: const Engine&, nid: u32, out: u8[>..]&, max_bytes: i64) -> AnserError {
    let e1 = ser_append_bounded(out, "</", max_bytes);
    guard e1 == AnserError.Ok else { return e1; }
    let e2 = ser_append_bounded(out, node_tag_name(doc, nid), max_bytes);
    guard e2 == AnserError.Ok else { return e2; }
    return ser_push_bounded(out, '>', max_bytes);
}

fn ser_emit_attr(doc: const Engine&, a: Attr, out: u8[>..]&, max_bytes: i64) -> AnserError {
    let aname = atom_slice(doc, a.name_atom);
    let ea1 = ser_push_bounded(out, ' ', max_bytes);
    guard ea1 == AnserError.Ok else { return ea1; }
    if a.ns == AttrNamespace.XLink {
        let ep = ser_append_bounded(out, "xlink:", max_bytes);
        guard ep == AnserError.Ok else { return ep; }
    } else if a.ns == AttrNamespace.Xml {
        let ep = ser_append_bounded(out, "xml:", max_bytes);
        guard ep == AnserError.Ok else { return ep; }
    } else if a.ns == AttrNamespace.Xmlns && aname != "xmlns" {
        let ep = ser_append_bounded(out, "xmlns:", max_bytes);
        guard ep == AnserError.Ok else { return ep; }
    }
    let ea2 = ser_append_bounded(out, aname, max_bytes);
    guard ea2 == AnserError.Ok else { return ea2; }
    let ea3 = ser_append_bounded(out, "=\"", max_bytes);
    guard ea3 == AnserError.Ok else { return ea3; }
    let ea4 = ser_append_escaped(out, attr_value_slice(doc, a), true, max_bytes);
    guard ea4 == AnserError.Ok else { return ea4; }
    return ser_push_bounded(out, '"', max_bytes);
}

fn ser_emit_open_or_leaf(doc: const Engine&, nid: u32, out: u8[>..]&, max_bytes: i64) -> AnserError {
    let nd = doc.nodes[nid];
    match nd.kind {
        NODE_TEXT => {
            let txt = node_text_slice(doc, nid);
            if ser_parent_is_literal_text(doc, nd.parent) {
                return ser_append_bounded(out, txt, max_bytes);
            }
            return ser_append_escaped(out, txt, false, max_bytes);
        },
        NODE_COMMENT => {
            let e1 = ser_append_bounded(out, "<!--", max_bytes);
            guard e1 == AnserError.Ok else { return e1; }
            let e2 = ser_append_bounded(out, node_text_slice(doc, nid), max_bytes);
            guard e2 == AnserError.Ok else { return e2; }
            return ser_append_bounded(out, "-->", max_bytes);
        },
        NODE_DOCTYPE => {
            let e1 = ser_append_bounded(out, "<!DOCTYPE ", max_bytes);
            guard e1 == AnserError.Ok else { return e1; }
            let e2 = ser_append_bounded(out, doctype_name_slice(doc, nd.text_off), max_bytes);
            guard e2 == AnserError.Ok else { return e2; }
            return ser_push_bounded(out, '>', max_bytes);
        },
        NODE_ELEMENT => {
            let e1 = ser_push_bounded(out, '<', max_bytes);
            guard e1 == AnserError.Ok else { return e1; }
            let e2 = ser_append_bounded(out, node_tag_name(doc, nid), max_bytes);
            guard e2 == AnserError.Ok else { return e2; }
            let astart: i64 = nd.attr_start;
            let alen:   i64 = nd.attr_count;
            for ai in alen {
                let aerr = ser_emit_attr(doc, doc.attrs[astart + ai], out, max_bytes);
                guard aerr == AnserError.Ok else { return aerr; }
            }
            return ser_push_bounded(out, '>', max_bytes);
        },
        _ => { return AnserError.Ok; },
    }
    return AnserError.Ok;
}

fn ser_try_descend(
    doc:       const Engine&,
    cur:       u32,
    tpl_frag:  u32[..516]&,
    tpl_owner: u32[..516]&,
    out:       u8[>..]&,
    max_bytes: i64,
) -> u32, AnserError {
    let nd = doc.nodes[cur];
    if nd.kind == NODE_DOCUMENT || nd.kind == NODE_FRAGMENT {
        return nd.first_child, AnserError.Ok;
    }
    guard nd.kind == NODE_ELEMENT else { return NONE_U32, AnserError.Ok; }
    guard !(nd.ns == Namespace.Html && tag_is_void(nd.html_tag)) else { return NONE_U32, AnserError.Ok; }
    let is_tpl = nd.ns == Namespace.Html && nd.html_tag == HtmlTag.Template
        && nd.text_off != NONE_U32 && nd.text_off < doc.nodes.len;
    let cp = if is_tpl { nd.text_off } else { cur };
    let fc = doc.nodes[cp].first_child;
    if fc == NONE_U32 {
        return NONE_U32, ser_emit_close_tag(doc, cur, out, max_bytes);
    }
    if is_tpl {
        guard tpl_frag.len < 516 else { return NONE_U32, AnserError.NodeLimitExceeded; }
        tpl_frag.push(cp);
        tpl_owner.push(cur);
    }
    return fc, AnserError.Ok;
}

fn ser_ascend_next(
    doc:         const Engine&,
    start:       u32,
    stop_at:     u32,
    single_root: bool,
    tpl_frag:    u32[..516]&,
    tpl_owner:   u32[..516]&,
    out:         u8[>..]&,
    max_bytes:   i64,
) -> u32, AnserError {
    if single_root && start == stop_at { return NONE_U32, AnserError.Ok; }
    var cur = start;
    while cur != NONE_U32 {
        if doc.nodes[cur].next_sibling != NONE_U32 {
            return doc.nodes[cur].next_sibling, AnserError.Ok;
        }
        var par = doc.nodes[cur].parent;
        if tpl_frag.len > 0 && par == tpl_frag[tpl_frag.len - 1] {
            par = tpl_owner[tpl_owner.len - 1];
            tpl_frag.pop();
            tpl_owner.pop();
        }
        if par == NONE_U32 || par >= doc.nodes.len { return NONE_U32, AnserError.Ok; }
        if !single_root && par == stop_at { return NONE_U32, AnserError.Ok; }
        if doc.nodes[par].kind == NODE_ELEMENT {
            let cerr = ser_emit_close_tag(doc, par, out, max_bytes);
            guard cerr == AnserError.Ok else { return NONE_U32, cerr; }
        }
        if single_root && par == stop_at { return NONE_U32, AnserError.Ok; }
        cur = par;
    }
    return NONE_U32, AnserError.Ok;
}

fn ser_serialize_range(
    doc:         const Engine&,
    start_nid:   u32,
    stop_at:     u32,
    single_root: bool,
    out:         u8[>..]&,
) -> AnserError {
    let max_bytes: i64 = doc.limits.max_text_bytes;
    let max_steps: i64 = (doc.limits.max_nodes as i64) * 2 + 16;
    var tpl_frag:  u32[..516] = [];
    var tpl_owner: u32[..516] = [];
    var cur = start_nid;
    var steps: i64 = 0;

    while cur != NONE_U32 {
        guard steps < max_steps else { return AnserError.NodeLimitExceeded; }
        steps += 1;
        guard cur < doc.nodes.len else { break; }

        let oerr = ser_emit_open_or_leaf(doc, cur, out, max_bytes);
        guard oerr == AnserError.Ok else { return oerr; }

        let child, derr = ser_try_descend(doc, cur, tpl_frag, tpl_owner, out, max_bytes);
        guard derr == AnserError.Ok else { return derr; }
        if child != NONE_U32 {
            cur = child;
            continue;
        }
        let next_n, aerr = ser_ascend_next(doc, cur, stop_at, single_root, tpl_frag, tpl_owner, out, max_bytes);
        guard aerr == AnserError.Ok else { return aerr; }
        cur = next_n;
    }
    return AnserError.Ok;
}

// Serializes the children of `parent_id` per WHATWG 13.3 (`innerHTML`).
fn serialize_html_children(doc: const Engine&, parent_id: u32, out: u8[>..]&) -> AnserError {
    if out.len > 0 { out.clear(); }
    guard parent_id < doc.nodes.len else { return AnserError.Ok; }
    let nd = doc.nodes[parent_id];
    let child_parent = if nd.kind == NODE_ELEMENT && nd.ns == Namespace.Html
        && nd.html_tag == HtmlTag.Template && nd.text_off != NONE_U32 && nd.text_off < doc.nodes.len
    {
        nd.text_off
    } else {
        parent_id
    };
    let first = doc.nodes[child_parent].first_child;
    guard first != NONE_U32 else { return AnserError.Ok; }
    return ser_serialize_range(doc, first, child_parent, false, out);
}

// Serializes `root_id` and its descendants per WHATWG 13.3 (`outerHTML`).
fn serialize_html_node(doc: const Engine&, root_id: u32, out: u8[>..]&) -> AnserError {
    if out.len > 0 { out.clear(); }
    guard root_id < doc.nodes.len else { return AnserError.Ok; }
    return ser_serialize_range(doc, root_id, root_id, true, out);
}
