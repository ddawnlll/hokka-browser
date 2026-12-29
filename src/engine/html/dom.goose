// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Flat SoA DOM storage (`root struct Engine`), node/attribute mutations,
// open-addressed atom interning, and iterative text extraction.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.dom.tree;
import engine.html.tags;
import engine.document.atoms;

// Maps Anser HtmlTag to Hokka TAG_* constant for CSS/layout/semantic compatibility.
fn html_tag_to_hokka(t: HtmlTag) -> u16 {
    if t == HtmlTag.Html { return TAG_HTML; }
    if t == HtmlTag.Head { return TAG_HEAD; }
    if t == HtmlTag.Title { return TAG_TITLE; }
    if t == HtmlTag.Meta { return TAG_META; }
    if t == HtmlTag.Link { return TAG_LINK; }
    if t == HtmlTag.Style { return TAG_STYLE; }
    if t == HtmlTag.Script { return TAG_SCRIPT; }
    if t == HtmlTag.Body { return TAG_BODY; }
    if t == HtmlTag.Div { return TAG_DIV; }
    if t == HtmlTag.Span { return TAG_SPAN; }
    if t == HtmlTag.P { return TAG_P; }
    if t == HtmlTag.H1 { return TAG_H1; }
    if t == HtmlTag.H2 { return TAG_H2; }
    if t == HtmlTag.H3 { return TAG_H3; }
    if t == HtmlTag.H4 { return TAG_H4; }
    if t == HtmlTag.H5 { return TAG_H5; }
    if t == HtmlTag.H6 { return TAG_H6; }
    if t == HtmlTag.A { return TAG_A; }
    if t == HtmlTag.Ul { return TAG_UL; }
    if t == HtmlTag.Ol { return TAG_OL; }
    if t == HtmlTag.Li { return TAG_LI; }
    if t == HtmlTag.Pre { return TAG_PRE; }
    if t == HtmlTag.Code { return TAG_CODE; }
    if t == HtmlTag.Blockquote { return TAG_BLOCKQUOTE; }
    if t == HtmlTag.Header { return TAG_HEADER; }
    if t == HtmlTag.Main { return TAG_MAIN; }
    if t == HtmlTag.Footer { return TAG_FOOTER; }
    if t == HtmlTag.Nav { return TAG_NAV; }
    if t == HtmlTag.Section { return TAG_SECTION; }
    if t == HtmlTag.Article { return TAG_ARTICLE; }
    if t == HtmlTag.Strong || t == HtmlTag.B { return TAG_STRONG; }
    if t == HtmlTag.Em || t == HtmlTag.I { return TAG_EM; }
    if t == HtmlTag.Br { return TAG_BR; }
    if t == HtmlTag.Hr { return TAG_HR; }
    if t == HtmlTag.Img { return TAG_IMG; }
    if t == HtmlTag.Button { return TAG_BUTTON; }
    if t == HtmlTag.Input { return TAG_INPUT; }
    if t == HtmlTag.Form { return TAG_FORM; }
    if t == HtmlTag.Textarea { return TAG_TEXTAREA; }
    if t == HtmlTag.Table { return TAG_TABLE; }
    if t == HtmlTag.Tr { return TAG_TR; }
    if t == HtmlTag.Td { return TAG_TD; }
    if t == HtmlTag.Th { return TAG_TH; }
    if t == HtmlTag.Dl { return TAG_DL; }
    if t == HtmlTag.Dt { return TAG_DT; }
    if t == HtmlTag.Dd { return TAG_DD; }
    TAG_UNKNOWN
}

fn atom_bucket_rehash(doc: Engine&, new_cap: i64) {
    let cur = doc.atom_buckets.len;
    let fill = if cur < new_cap { cur } else { new_cap };
    for i in 0..fill {
        doc.atom_buckets[i] = ATOM_NONE;
    }
    for _ in fill..new_cap {
        doc.atom_buckets.push(ATOM_NONE);
    }
    let mask = (new_cap - 1) as! u32;
    for i in doc.atom_spans.len {
        let sp = doc.atom_spans[i];
        let s: i64 = sp.start;
        let e = s + sp.len;
        var slot = fnv1a_bytes(doc.atom_bytes[s..e]) & mask;
        while doc.atom_buckets[slot] != ATOM_NONE {
            slot = (slot + 1) & mask;
        }
        doc.atom_buckets[slot] = i as! u32;
    }
}

fn intern_atom(doc: Engine&, name: const u8[:]) -> u32, AnserError {
    if doc.atom_buckets.len == 0 {
        atom_bucket_rehash(doc, 128);
    }
    let mask = (doc.atom_buckets.len - 1) as! u32;
    let h = fnv1a_bytes(name);
    var slot = h & mask;
    while true {
        let existing = doc.atom_buckets[slot];
        if existing == ATOM_NONE {
            break;
        }
        let sp = doc.atom_spans[existing];
        if sp.len == name.len {
            let s: i64 = sp.start;
            let e = s + sp.len;
            if doc.atom_bytes[s..e] == name {
                return existing, AnserError.Ok;
            }
        }
        slot = (slot + 1) & mask;
    }

    let max_atoms: i64 = doc.limits.max_atoms;
    guard doc.atom_spans.len < max_atoms else {
        return ATOM_NONE, AnserError.AtomLimitExceeded;
    }
    if doc.atom_spans.len >= WELL_KNOWN_ATOM_COUNT {
        let max_text: i64 = doc.limits.max_text_bytes;
        let custom_bytes = doc.atom_bytes.len - doc.base_atom_bytes;
        guard custom_bytes + name.len <= max_text else {
            return ATOM_NONE, AnserError.TextLimitExceeded;
        }
    }

    // Grow bucket table before load factor exceeds 70%.
    if (doc.atom_spans.len + 1) * 10 >= doc.atom_buckets.len * 7 {
        atom_bucket_rehash(doc, doc.atom_buckets.len * 2);
        let new_mask = (doc.atom_buckets.len - 1) as! u32;
        slot = h & new_mask;
        while doc.atom_buckets[slot] != ATOM_NONE {
            slot = (slot + 1) & new_mask;
        }
    }

    let start = doc.atom_bytes.len as! u32;
    if name.len > 0 {
        doc.atom_bytes.append(name);
    }
    let id = doc.atom_spans.len as! u32;
    doc.atom_spans.push(StrSpan { start: start, len: name.len as! u32 });
    doc.atom_buckets[slot] = id;
    return id, AnserError.Ok;
}

fn lookup_atom(doc: const Engine&, name: const u8[:]) -> u32 {
    guard doc.atom_buckets.len > 0 else { return ATOM_NONE; }
    let mask = (doc.atom_buckets.len - 1) as! u32;
    var slot = fnv1a_bytes(name) & mask;
    while true {
        let existing = doc.atom_buckets[slot];
        if existing == ATOM_NONE {
            return ATOM_NONE;
        }
        let sp = doc.atom_spans[existing];
        if sp.len == name.len {
            let s: i64 = sp.start;
            let e = s + sp.len;
            if doc.atom_bytes[s..e] == name {
                return existing;
            }
        }
        slot = (slot + 1) & mask;
    }
    return ATOM_NONE;
}

fn atom_slice(doc: const Engine&, atom: u32) -> const u8[:] {
    let idx: i64 = atom;
    guard idx >= 0 && idx < doc.atom_spans.len else { return ""; }
    let sp = doc.atom_spans[idx];
    let s: i64 = sp.start;
    let e = s + sp.len;
    guard s >= 0 && s <= e && e <= doc.atom_bytes.len else { return ""; }
    return doc.atom_bytes[s..e];
}

fn seed_well_known_atoms(doc: Engine&) -> AnserError {
    let names: const u8[:][52] = [
        "id",
        "class",
        "href",
        "src",
        "alt",
        "title",
        "type",
        "name",
        "value",
        "placeholder",
        "role",
        "hidden",
        "disabled",
        "checked",
        "selected",
        "readonly",
        "required",
        "for",
        "tabindex",
        "style",
        "lang",
        "dir",
        "rel",
        "target",
        "action",
        "method",
        "colspan",
        "rowspan",
        "content",
        "charset",
        "http-equiv",
        "encoding",
        "aria-label",
        "aria-labelledby",
        "aria-describedby",
        "aria-hidden",
        "aria-expanded",
        "aria-checked",
        "aria-selected",
        "aria-disabled",
        "aria-pressed",
        "aria-current",
        "aria-level",
        "aria-modal",
        "aria-live",
        "aria-controls",
        "aria-haspopup",
        "aria-valuenow",
        "aria-valuemin",
        "aria-valuemax",
        "aria-valuetext",
        "open",
    ];
    for name in names {
        let _, err = intern_atom(doc, name);
        guard err == AnserError.Ok else { return err; }
    }
    return AnserError.Ok;
}

fn init_document(eng: Engine&, doc: Engine&, limits: SandboxLimits = SandboxLimits { .. }) -> AnserError {
    dom_reset(eng);
    doc.limits = limits;
    doc.quirks = QuirksMode.NoQuirks;
    doc.scripting = ScriptingMode.Disabled;
    doc.base_atom_bytes = 0;

    guard limits.max_nodes >= 1 else {
        return AnserError.NodeLimitExceeded;
    }
    atom_bucket_rehash(doc, 128);
    let aerr = seed_well_known_atoms(doc);
    guard aerr == AnserError.Ok else { return aerr; }
    doc.base_atom_bytes = doc.atom_bytes.len;

    doc.doc_root = alloc_node(eng, NODE_DOCUMENT, TAG_UNKNOWN);
    doc.nodes[doc.doc_root].text_off = NONE_U32;
    return AnserError.Ok;
}

fn push_text_bytes(doc: Engine&, data: const u8[:]) -> u32, u32, AnserError {
    let max_bytes: i64 = doc.limits.max_text_bytes;
    guard doc.text_buf.len + data.len <= max_bytes else {
        return 0, 0, AnserError.TextLimitExceeded;
    }
    let start = doc.text_buf.len as! u32;
    if data.len > 0 {
        doc.text_buf.append(data);
    }
    return start, data.len as! u32, AnserError.Ok;
}

fn alloc_dom_node(eng: Engine&, doc: Engine&, node: Node) -> u32, AnserError {
    let max_nodes: i64 = doc.limits.max_nodes;
    guard doc.nodes.len < max_nodes else {
        return NONE_U32, AnserError.NodeLimitExceeded;
    }
    let htag = if node.kind == NODE_ELEMENT && node.ns == Namespace.Html {
        html_tag_to_hokka(node.html_tag)
    } else {
        TAG_UNKNOWN
    };
    let id = alloc_node(eng, node.kind, htag);
    doc.nodes[id].ns = node.ns;
    doc.nodes[id].html_tag = node.html_tag;
    doc.nodes[id].tag_atom = node.tag_atom;
    doc.nodes[id].text_off = node.text_off;
    doc.nodes[id].text_len = node.text_len;
    return id, AnserError.Ok;
}

fn create_fragment(eng: Engine&, doc: Engine&) -> u32, AnserError {
    return alloc_dom_node(eng, doc, Node {
        kind:       NODE_FRAGMENT,
        ns:         Namespace.Html,
        html_tag: HtmlTag.Unknown,
        text_off: NONE_U32,
    });
}

fn create_element(eng: Engine&, 
    doc:         Engine&,
    tag:         HtmlTag,
    ns:          Namespace,
    custom_name: const u8[:] = "",
) -> u32, AnserError {
    let is_html_tmpl = ns == Namespace.Html && tag == HtmlTag.Template;
    let need_nodes: i64 = if is_html_tmpl { 2 } else { 1 };
    let max_nodes:  i64 = doc.limits.max_nodes;
    guard doc.nodes.len + need_nodes <= max_nodes else {
        return NONE_U32, AnserError.NodeLimitExceeded;
    }

    var atom = ATOM_NONE;
    if custom_name.len > 0 || ns != Namespace.Html || tag == HtmlTag.Unknown {
        let cname = if custom_name.len > 0 { custom_name } else { html_tag_name(tag) };
        let aid, aerr = intern_atom(doc, cname);
        guard aerr == AnserError.Ok else { return NONE_U32, aerr; }
        atom = aid;
    }

    var tmpl_frag = NONE_U32;
    if is_html_tmpl {
        let fid, ferr = create_fragment(eng, doc);
        guard ferr == AnserError.Ok else { return NONE_U32, ferr; }
        tmpl_frag = fid;
    }

    return alloc_dom_node(eng, doc, Node {
        kind:       NODE_ELEMENT,
        ns:         ns,
        html_tag: tag,
        tag_atom:   atom,
        text_off: tmpl_frag,
    });
}

fn create_text(eng: Engine&, doc: Engine&, text: const u8[:]) -> u32, AnserError {
    let max_nodes: i64 = doc.limits.max_nodes;
    guard doc.nodes.len < max_nodes else { return NONE_U32, AnserError.NodeLimitExceeded; }
    let start, tlen, err = push_text_bytes(doc, text);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    return alloc_dom_node(eng, doc, Node {
        kind:       NODE_TEXT,
        text_off: start,
        text_len:   tlen,
    });
}

fn create_comment(eng: Engine&, doc: Engine&, text: const u8[:]) -> u32, AnserError {
    let max_nodes: i64 = doc.limits.max_nodes;
    guard doc.nodes.len < max_nodes else { return NONE_U32, AnserError.NodeLimitExceeded; }
    let start, tlen, err = push_text_bytes(doc, text);
    guard err == AnserError.Ok else { return NONE_U32, err; }
    return alloc_dom_node(eng, doc, Node {
        kind:       NODE_COMMENT,
        text_off: start,
        text_len:   tlen,
    });
}

// Stores a PI on the Indexed DOM with an interned, case-preserving target [M:I6].
// Returns the dense node index or a resource-limit error before linking it.
fn create_processing_instruction(eng: Engine&, doc: Engine&, target: const u8[:], data: const u8[:]) -> u32, AnserError {
    guard doc.nodes.len < doc.limits.max_nodes else { return NONE_U32, AnserError.NodeLimitExceeded; }
    let atom, atom_err = intern_atom(doc, target);
    guard atom_err == AnserError.Ok else { return NONE_U32, atom_err; }
    let start, len, text_err = push_text_bytes(doc, data);
    guard text_err == AnserError.Ok else { return NONE_U32, text_err; }
    return alloc_dom_node(eng, doc, Node {
        kind: NODE_PI,
        tag_atom: atom,
        text_off: start,
        text_len: len,
    });
}

fn create_doctype(eng: Engine&, 
    doc:    Engine&,
    name:   const u8[:],
    pub_id: const u8[:],
    sys_id: const u8[:],
) -> u32, AnserError {
    let max_nodes: i64 = doc.limits.max_nodes;
    guard doc.nodes.len < max_nodes else { return NONE_U32, AnserError.NodeLimitExceeded; }
    let max_bytes: i64 = doc.limits.max_text_bytes;
    guard doc.text_buf.len + name.len + pub_id.len + sys_id.len <= max_bytes else {
        return NONE_U32, AnserError.TextLimitExceeded;
    }
    let ns, nl, e1 = push_text_bytes(doc, name);
    guard e1 == AnserError.Ok else { return NONE_U32, e1; }
    let ps, pl, e2 = push_text_bytes(doc, pub_id);
    guard e2 == AnserError.Ok else { return NONE_U32, e2; }
    let ss, sl, e3 = push_text_bytes(doc, sys_id);
    guard e3 == AnserError.Ok else { return NONE_U32, e3; }
    let dt_idx = doc.doctypes.len as! u32;
    doc.doctypes.push(DoctypeData {
        name_start: ns,
        name_len:   nl,
        pub_start:  ps,
        pub_len:    pl,
        sys_start:  ss,
        sys_len:    sl,
    });
    return alloc_dom_node(eng, doc, Node {
        kind:       NODE_DOCTYPE,
        text_off: dt_idx,
    });
}

// Appends extra text directly to an existing Text node if it sits at the tail
// of `text_buf`, or reallocates its span inside `text_buf`.
fn append_text_to_node(doc: Engine&, text_node: u32, more: const u8[:]) -> AnserError {
    guard more.len > 0 else { return AnserError.Ok; }
    guard text_node < doc.nodes.len && doc.nodes[text_node].kind == NODE_TEXT else {
        return AnserError.Ok;
    }
    let old_start: i64 = doc.nodes[text_node].text_off;
    let old_len:   i64 = doc.nodes[text_node].text_len;
    let max_bytes: i64 = doc.limits.max_text_bytes;
    if old_start + old_len == doc.text_buf.len {
        guard doc.text_buf.len + more.len <= max_bytes else {
            return AnserError.TextLimitExceeded;
        }
        doc.text_buf.append(more);
        doc.nodes[text_node].text_len = (old_len + more.len) as! u32;
        return AnserError.Ok;
    }
    guard doc.text_buf.len + old_len + more.len <= max_bytes else {
        return AnserError.TextLimitExceeded;
    }
    let new_start = doc.text_buf.len as! u32;
    for i in old_len {
        doc.text_buf.push(doc.text_buf[old_start + i]);
    }
    doc.text_buf.append(more);
    doc.nodes[text_node].text_off = new_start;
    doc.nodes[text_node].text_len = (old_len + more.len) as! u32;
    return AnserError.Ok;
}

// Replaces the character data of an existing Text or Comment node.
fn tb_set_node_text(doc: Engine&, node_id: u32, text: const u8[:]) -> AnserError {
    guard node_id < doc.nodes.len else { return AnserError.Ok; }
    let k = doc.nodes[node_id].kind;
    guard k == NODE_TEXT || k == NODE_COMMENT else { return AnserError.Ok; }
    let start, tlen, err = push_text_bytes(doc, text);
    guard err == AnserError.Ok else { return err; }
    doc.nodes[node_id].text_off = start;
    doc.nodes[node_id].text_len = tlen;
    return AnserError.Ok;
}

fn tb_remove_node(doc: Engine&, node_id: u32) {
    guard node_id < doc.nodes.len else { return; }
    let parent = doc.nodes[node_id].parent;
    guard parent != NONE_U32 && parent < doc.nodes.len else { return; }
    let prev = doc.nodes[node_id].prev_sibling;
    let next = doc.nodes[node_id].next_sibling;
    if prev != NONE_U32 {
        doc.nodes[prev].next_sibling = next;
    } else {
        doc.nodes[parent].first_child = next;
    }
    if next != NONE_U32 {
        doc.nodes[next].prev_sibling = prev;
    } else {
        doc.nodes[parent].last_child = prev;
    }
    doc.nodes[node_id].parent = NONE_U32;
    doc.nodes[node_id].prev_sibling = NONE_U32;
    doc.nodes[node_id].next_sibling = NONE_U32;
}

fn tb_append_child(doc: Engine&, parent: u32, child: u32) {
    guard parent < doc.nodes.len && child < doc.nodes.len && parent != child else { return; }
    if doc.nodes[child].parent != NONE_U32 {
        tb_remove_node(doc, child);
    }
    let last = doc.nodes[parent].last_child;
    doc.nodes[child].parent = parent;
    doc.nodes[child].prev_sibling = last;
    doc.nodes[child].next_sibling = NONE_U32;
    if last != NONE_U32 {
        doc.nodes[last].next_sibling = child;
    } else {
        doc.nodes[parent].first_child = child;
    }
    doc.nodes[parent].last_child = child;
}

fn tb_insert_before(doc: Engine&, parent: u32, child: u32, ref_node: u32) {
    if ref_node == NONE_U32 {
        tb_append_child(doc, parent, child);
        return;
    }
    guard parent < doc.nodes.len && child < doc.nodes.len && ref_node < doc.nodes.len else {
        return;
    }
    guard doc.nodes[ref_node].parent == parent && child != ref_node else { return; }
    if doc.nodes[child].parent != NONE_U32 {
        tb_remove_node(doc, child);
    }
    let prev = doc.nodes[ref_node].prev_sibling;
    doc.nodes[child].parent = parent;
    doc.nodes[child].prev_sibling = prev;
    doc.nodes[child].next_sibling = ref_node;
    doc.nodes[ref_node].prev_sibling = child;
    if prev != NONE_U32 {
        doc.nodes[prev].next_sibling = child;
    } else {
        doc.nodes[parent].first_child = child;
    }
}

fn reparent_children(doc: Engine&, from_parent: u32, to_parent: u32) {
    guard from_parent < doc.nodes.len && to_parent < doc.nodes.len && from_parent != to_parent else {
        return;
    }
    while doc.nodes[from_parent].first_child != NONE_U32 {
        let ch = doc.nodes[from_parent].first_child;
        tb_append_child(doc, to_parent, ch);
    }
}

fn tb_set_attr(
    doc:       Engine&,
    node_id:   u32,
    name_atom: u32,
    val:       const u8[:],
    ns:        AttrNamespace = AttrNamespace.None,
) -> AnserError {
    guard node_id < doc.nodes.len else { return AnserError.Ok; }
    let start: i64 = doc.nodes[node_id].attr_start;
    let alen:  i64 = doc.nodes[node_id].attr_count;

    // Overwrite in place if attribute with matching (name_atom, ns) already exists.
    for i in alen {
        if doc.attrs[start + i].name_atom == name_atom && doc.attrs[start + i].ns == ns {
            let vs, vl, err = push_text_bytes(doc, val);
            guard err == AnserError.Ok else { return err; }
            doc.attrs[start + i].val_off = vs;
            doc.attrs[start + i].val_len = vl;
            return AnserError.Ok;
        }
    }

    let max_attrs: i64 = doc.limits.max_attrs;
    let fast_tail = alen == 0 || start + alen == doc.attrs.len;
    let need_attrs: i64 = if fast_tail { 1 } else { alen + 1 };
    guard doc.attrs.len + need_attrs <= max_attrs else {
        return AnserError.AttrLimitExceeded;
    }

    let vs, vl, verr = push_text_bytes(doc, val);
    guard verr == AnserError.Ok else { return verr; }
    let noff, nlen, nerr = push_text_bytes(doc, atom_slice(doc, name_atom));
    guard nerr == AnserError.Ok else { return nerr; }

    // Fast path: extend contiguous tail directly when node owns the end of `doc.attrs`.
    if fast_tail {
        if alen == 0 {
            doc.nodes[node_id].attr_start = doc.attrs.len as! u32;
        }
        doc.attrs.push(Attr {
            name_off:  noff,
            name_len:  nlen,
            name_atom: name_atom,
            val_off:   vs,
            val_len:   vl,
            ns:        ns,
        });
        doc.nodes[node_id].attr_count = (alen + 1) as! u32;
        return AnserError.Ok;
    }

    // Relocate existing attributes contiguously and append the new entry.
    let new_start = doc.attrs.len as! u32;
    for i in alen {
        doc.attrs.push(doc.attrs[start + i]);
    }
    doc.attrs.push(Attr {
        name_off:  noff,
        name_len:  nlen,
        name_atom: name_atom,
        val_off:   vs,
        val_len:   vl,
        ns:        ns,
    });
    doc.nodes[node_id].attr_start = new_start;
    doc.nodes[node_id].attr_count = (alen + 1) as! u32;
    return AnserError.Ok;
}

fn get_attr(
    doc:       const Engine&,
    node_id:   u32,
    name_atom: u32,
) -> const u8[:], bool {
    guard node_id < doc.nodes.len && name_atom != ATOM_NONE else { return "", false; }
    let start: i64 = doc.nodes[node_id].attr_start;
    let alen:  i64 = doc.nodes[node_id].attr_count;
    for i in alen {
        let a = doc.attrs[start + i];
        if a.name_atom == name_atom {
            let s: i64 = a.val_off;
            let e = s + a.val_len;
            guard s >= 0 && e <= doc.text_buf.len else { return "", true; }
            return doc.text_buf[s..e], true;
        }
    }
    return "", false;
}

fn tb_has_attr(doc: const Engine&, node_id: u32, name_atom: u32) -> bool {
    let _, ok = get_attr(doc, node_id, name_atom);
    return ok;
}

fn attr_value_slice(doc: const Engine&, attr: Attr) -> const u8[:] {
    let s: i64 = attr.val_off;
    let e = s + attr.val_len;
    guard s >= 0 && s <= e && e <= doc.text_buf.len else { return ""; }
    return doc.text_buf[s..e];
}

fn node_text_slice(doc: const Engine&, node_id: u32) -> const u8[:] {
    guard node_id < doc.nodes.len else { return ""; }
    let nd = doc.nodes[node_id];
    guard nd.kind == NODE_TEXT || nd.kind == NODE_COMMENT || nd.kind == NODE_PI else { return ""; }
    let s: i64 = nd.text_off;
    let e = s + nd.text_len;
    guard s >= 0 && s <= e && e <= doc.text_buf.len else { return ""; }
    return doc.text_buf[s..e];
}

fn node_tag_name(doc: const Engine&, node_id: u32) -> const u8[:] {
    guard node_id < doc.nodes.len else { return ""; }
    let nd = doc.nodes[node_id];
    if nd.tag_atom != ATOM_NONE {
        return atom_slice(doc, nd.tag_atom);
    }
    return html_tag_name(nd.html_tag);
}

fn doctype_name_slice(doc: const Engine&, dt_idx: u32) -> const u8[:] {
    guard dt_idx < doc.doctypes.len else { return ""; }
    let dt = doc.doctypes[dt_idx];
    let s: i64 = dt.name_start;
    let e = s + dt.name_len;
    guard s >= 0 && s <= e && e <= doc.text_buf.len else { return ""; }
    return doc.text_buf[s..e];
}

fn doctype_pub_slice(doc: const Engine&, dt_idx: u32) -> const u8[:] {
    guard dt_idx < doc.doctypes.len else { return ""; }
    let dt = doc.doctypes[dt_idx];
    let s: i64 = dt.pub_start;
    let e = s + dt.pub_len;
    guard s >= 0 && s <= e && e <= doc.text_buf.len else { return ""; }
    return doc.text_buf[s..e];
}

fn doctype_sys_slice(doc: const Engine&, dt_idx: u32) -> const u8[:] {
    guard dt_idx < doc.doctypes.len else { return ""; }
    let dt = doc.doctypes[dt_idx];
    let s: i64 = dt.sys_start;
    let e = s + dt.sys_len;
    guard s >= 0 && s <= e && e <= doc.text_buf.len else { return ""; }
    return doc.text_buf[s..e];
}

// Iteratively collects concatenated descendant text of `root_id` (parent-pointer
// DFS with zero heap stack allocation).
fn collect_text_content(doc: const Engine&, root_id: u32, out: u8[>..]&) -> AnserError {
    guard root_id < doc.nodes.len else { return AnserError.Ok; }
    let root_kind = doc.nodes[root_id].kind;
    if root_kind == NODE_TEXT {
        let s = node_text_slice(doc, root_id);
        if s.len > 0 { out.append(s); }
        return AnserError.Ok;
    }

    var cur = doc.nodes[root_id].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        if doc.nodes[cur].kind == NODE_TEXT {
            let s = node_text_slice(doc, cur);
            if s.len > 0 { out.append(s); }
        }
        let child = doc.nodes[cur].first_child;
        if child != NONE_U32 {
            guard depth < doc.limits.max_depth else {
                return AnserError.DepthLimitExceeded;
            }
            cur = child;
            depth += 1;
            continue;
        }
        while cur != root_id && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 {
                return AnserError.Ok;
            }
        }
        if cur == root_id {
            break;
        }
        cur = doc.nodes[cur].next_sibling;
    }
    return AnserError.Ok;
}

// Collects up to 512 bytes of descendant text into a stack-backed buffer without
// reserving a separate resizable data stack (used by form control sizing/painting).
fn collect_text_content_bounded(doc: const Engine&, root_id: u32, out: u8[..512]&) {
    guard root_id < doc.nodes.len else { return; }
    if doc.nodes[root_id].kind == NODE_TEXT {
        let s = node_text_slice(doc, root_id);
        let rem = 512 - out.len;
        let take = if s.len < rem { s.len } else { rem };
        for i in take { out.push(s[i]); }
        return;
    }

    var cur = doc.nodes[root_id].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 && out.len < 512 {
        if doc.nodes[cur].kind == NODE_TEXT {
            let s = node_text_slice(doc, cur);
            let rem = 512 - out.len;
            let take = if s.len < rem { s.len } else { rem };
            for i in take { out.push(s[i]); }
        }
        let child = doc.nodes[cur].first_child;
        if child != NONE_U32 && depth < doc.limits.max_depth {
            cur = child;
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

struct DomClonePair {
    src:   u32 = NONE_U32,
    dst:   u32 = NONE_U32,
    depth: u32 = 0,
}

fn clone_single_dom_node(eng: Engine&, doc: Engine&, src_id: u32, scratch: u8[>..]&) -> u32, AnserError {
    guard src_id < doc.nodes.len else { return NONE_U32, AnserError.Ok; }
    let nd = doc.nodes[src_id];
    match nd.kind {
        NODE_TEXT => {
            if scratch.len > 0 { scratch.clear(); }
            let txt = node_text_slice(doc, src_id);
            if txt.len > 0 { scratch.append(txt); }
            return create_text(eng, doc, scratch[..]);
        },
        NODE_COMMENT => {
            if scratch.len > 0 { scratch.clear(); }
            let txt = node_text_slice(doc, src_id);
            if txt.len > 0 { scratch.append(txt); }
            return create_comment(eng, doc, scratch[..]);
        },
        NODE_FRAGMENT => {
            return create_fragment(eng, doc);
        },
        NODE_ELEMENT => {
            let tname = node_tag_name(doc, src_id);
            var tcopy: u8[..128] = [];
            for b in tname {
                if tcopy.len < 128 { tcopy.push(b); }
            }
            let cid, cerr = create_element(eng, doc, nd.html_tag, nd.ns, tcopy[..]);
            guard cerr == AnserError.Ok else { return NONE_U32, cerr; }
            let astart: i64 = doc.nodes[src_id].attr_start;
            let alen:   i64 = doc.nodes[src_id].attr_count;
            for ai in alen {
                let a = doc.attrs[astart + ai];
                if scratch.len > 0 { scratch.clear(); }
                let av = attr_value_slice(doc, a);
                if av.len > 0 { scratch.append(av); }
                let aerr = tb_set_attr(doc, cid, a.name_atom, scratch[..], a.ns);
                guard aerr == AnserError.Ok else { return NONE_U32, aerr; }
            }
            return cid, AnserError.Ok;
        },
        _ => {
            return NONE_U32, AnserError.Ok;
        },
    }
}

// Clones `src_id` within `doc` (shallow when `deep == false`, iterative deep
// subtree clone including Element, Text, Comment, DocumentFragment, and
// `<template>` content when `deep == true`). Enforces `SandboxLimits`.
fn clone_dom_node(eng: Engine&, doc: Engine&, src_id: u32, deep: bool) -> u32, AnserError {
    guard src_id < doc.nodes.len else { return NONE_U32, AnserError.Ok; }
    var scratch: u8[>..] = [];
    let root_clone, rerr = clone_single_dom_node(eng, doc, src_id, scratch);
    guard rerr == AnserError.Ok else { return NONE_U32, rerr; }
    if !deep || root_clone == NONE_U32 {
        return root_clone, AnserError.Ok;
    }

    let max_nodes: i64 = doc.limits.max_nodes;
    var work: DomClonePair[>..] = [];
    work.push(DomClonePair { src: src_id, dst: root_clone, depth: 0 });
    var steps: i64 = 0;

    while work.len > 0 {
        guard steps < max_nodes else { return NONE_U32, AnserError.NodeLimitExceeded; }
        steps += 1;
        let pair = work[work.len - 1];
        work.pop();

        // Clone `<template>` content DocumentFragment when present.
        let snd = doc.nodes[pair.src];
        if snd.kind == NODE_ELEMENT && snd.ns == Namespace.Html && snd.html_tag == HtmlTag.Template
            && snd.text_off != NONE_U32 && snd.text_off < doc.nodes.len
        {
            let dst_frag = doc.nodes[pair.dst].text_off;
            if dst_frag != NONE_U32 && dst_frag < doc.nodes.len {
                guard pair.depth < doc.limits.max_depth else { return NONE_U32, AnserError.DepthLimitExceeded; }
                work.push(DomClonePair { src: snd.text_off, dst: dst_frag, depth: pair.depth + 1 });
            }
        }

        // Clone children in exact document order; push container pairs onto work stack.
        let batch_start = work.len;
        var ch = doc.nodes[pair.src].first_child;
        while ch != NONE_U32 {
            let cclone, cerr = clone_single_dom_node(eng, doc, ch, scratch);
            guard cerr == AnserError.Ok else { return NONE_U32, cerr; }
            if cclone != NONE_U32 {
                tb_append_child(doc, pair.dst, cclone);
                let has_sub = doc.nodes[ch].first_child != NONE_U32
                    || (doc.nodes[ch].kind == NODE_ELEMENT && doc.nodes[ch].ns == Namespace.Html
                        && doc.nodes[ch].html_tag == HtmlTag.Template && doc.nodes[ch].text_off != NONE_U32);
                if has_sub {
                    guard pair.depth + 1 < doc.limits.max_depth else {
                        return NONE_U32, AnserError.DepthLimitExceeded;
                    }
                    work.push(DomClonePair { src: ch, dst: cclone, depth: pair.depth + 1 });
                }
            }
            ch = doc.nodes[ch].next_sibling;
        }
        // Reverse newly pushed work entries so LIFO visits subtrees in document order.
        var lo = batch_start;
        var hi = work.len - 1;
        while lo < hi {
            let tmp = work[lo];
            work[lo] = work[hi];
            work[hi] = tmp;
            lo += 1;
            hi -= 1;
        }
    }
    return root_clone, AnserError.Ok;
}
