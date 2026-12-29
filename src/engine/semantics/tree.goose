// ============================================================================
// src/engine/semantics/tree.goose — On-demand Semantic IR and diagnostic JSON/DOM dumps
// ============================================================================
//
// WHY
//   Semantic IR answers "what does this page mean?" for screen readers, agents,
//   SEO inspection, and headless mode, separately from Scene IR and computed
//   only on demand [M:I1] [M:Y5] [M:0.5.2§10d].
//
// WHAT
//   - Walks the Indexed DOM, projecting HTML-AAM and ARIA roles
//   - Resolves accessible names and stable interactive refs on demand
//   - Serializes Semantic IR, Scene IR, and DOM diagnostics into eng.out_buf
//
// WHERE
//   core/hokka.goose ──calls──▶ semantic_build(), semantic_to_json(),
//                               scene_to_json(), dom_to_text() (this file)
//                                │ reads  eng.nodes, eng.styles, eng.doc_meta, eng.scene
//                                │ writes eng.semantic, eng.sem_text, eng.out_buf
//
// INVARIANTS
//   - Hidden subtrees are excluded; hidden IDREF targets can still name nodes.
//   - Every SemanticNode carries the source DOM slot_id for joining with Scene IR.
//   - All JSON strings are properly escaped; invalid UTF-8 bytes are safe.
//
// MONOGRAPH   [M:I1] [M:Y5] [M:K8] [M:0.5.2§10d] [M:M1c]
// ============================================================================

import engine.document.types;
import engine.dom.tree;
import engine.html.parser;
import engine.accessibility.roles;
import engine.css.cascade;
import engine.css.values;
import engine.html.dom;
import engine.semantics.names;
import engine.css.selector_matcher;
import engine.html.tags;

// Appends a JSON-escaped string (including surrounding quotes) into `out`.
fn append_json_str(out: u8[>..]&, s: const u8[:]) {
    out.push(34); // '"'
    for i in s.len {
        let c = s[i];
        if c == 34 { out.append("\\\""); }
        else if c == 92 { out.append("\\\\"); }
        else if c == 10 { out.append("\\n"); }
        else if c == 13 { out.append("\\r"); }
        else if c == 9 { out.append("\\t"); }
        else if c < 32 {
            let hex = "0123456789abcdef";
            out.append("\\u00");
            out.push(hex[(c >> 4) as i64]);
            out.push(hex[(c & 15) as i64]);
        }
        else { out.push(c); }
    }
    out.push(34); // '"'
}

// Projects one visible DOM element, retaining only an IR record and name span.
fn project_semantic_element(eng: Engine&, 
    dense: u32, parent: u32,
    ids: const dictionary<const u8[:], u32>&, heads: const dictionary<u32, u32>&,
    labels: const SemanticLabel[:],
) -> u32 {
    let node .= eng.nodes[dense];
    let fallback = if node.html_tag == HtmlTag.Unknown && node.tag != TAG_UNKNOWN {
        lookup_html_tag(tag_name(node.tag))
    } else { HtmlTag.Unknown };
    let role, level, pruned = resolve_element_role(eng, dense, fallback);
    if pruned { return parent; }
    let tab, has_tab = parse_tabindex_attr(eng, dense);
    let focusable = a11y_role_is_interactive(role) || (has_tab && tab >= 0);
    let start = eng.sem_text.len;
    append_semantic_accessible_name(eng, ids, heads, labels, dense, role, start);
    if role == A11yRole.Generic && !focusable && start == eng.sem_text.len { return parent; }
    let disabled = sel_is_disabled_elem(eng, dense) || has_attr(eng, dense, "disabled") || ascii_ieq(
        css_trim_ws(attr_value_slice(eng, find_attr(eng, dense, "aria-disabled"))), "true");
    let href = if role == A11yRole.Link { find_attr(eng, dense, "href") } else { Attr { .. } };
    let index = eng.semantic.len as u32;
    eng.semantic.push(SemanticNode {
        role: role, level: level, dom_slot: node.slot_id, parent: parent,
        flags: if focusable && !disabled { SEM_FLAG_FOCUSABLE } else { 0 },
        name_off: start as u32, name_len: (eng.sem_text.len - start) as u32,
        href_off: href.val_off, href_len: href.val_len,
    });
    index
}

// Walks DOM preorder, preserving visible descendants of visibility:hidden nodes.
recursive fn build_semantic_walk(eng: Engine&, 
    dense: u32, parent: u32, depth: u32,
    ids: const dictionary<const u8[:], u32>&, heads: const dictionary<u32, u32>&,
    labels: const SemanticLabel[:],
) {
    guard depth < MAX_TREE_DEPTH && (eng.nodes[dense].flags & NODE_FLAG_DEAD) == 0 else { return; }
    guard eng.semantic.len < eng.limits.max_nodes && !semantic_prunes(eng, dense) else { return; }
    let kind = eng.nodes[dense].kind;
    guard kind == NODE_ELEMENT || kind == NODE_DOCUMENT else { return; }
    let next_parent = if dense == eng.doc_root || semantic_visibility_hidden(eng, dense) {
        parent
    } else { project_semantic_element(eng, dense, parent, ids, heads, labels) };
    var child = eng.nodes[dense].first_child;
    while child != NONE_U32 {
        build_semantic_walk(eng, child, next_parent, depth + 1, ids, heads, labels);
        child = eng.nodes[child].next_sibling;
    }
}

// Refreshes styles and rebuilds the one Semantic IR when a consumer asks.
fn ensure_semantic(eng: Engine&) {
    if eng.style_dirty && eng.doc_root != NONE_U32 {
        css_compute_styles(eng);
        eng.semantic_dirty = true;
    }
    guard eng.semantic_dirty else { return; }
    eng.semantic.clear();
    eng.sem_text.clear();
    eng.semantic_dirty = false;
    guard eng.doc_root != NONE_U32 else { return; }
    eng.semantic.push(SemanticNode {
        role: A11yRole.Engine, dom_slot: eng.nodes[eng.doc_root].slot_id,
        name_off: eng.doc_meta.title_off, name_len: eng.doc_meta.title_len,
    });
    var ids = dictionary<const u8[:], u32> {};
    var heads = dictionary<u32, u32> {};
    var labels: SemanticLabel[>..] = [];
    var visited: u32 = 0;
    index_semantic_names(eng, eng.doc_root, NONE_U32, 0, visited, ids, labels);
    link_semantic_labels(eng, ids, heads, labels);
    build_semantic_walk(eng, eng.doc_root, 0, 0, ids, heads, labels);
}

// Grows node `si`'s box [x0,y0,x1,y1] in `b` to cover scene item `it`.
fn grow_sem_box(b: f32[>..]&, si: u32, it: SceneItem&) {
    let k = (si * 4) as i64;
    if b[k + 2] < b[k] {
        b[k] = it.x; b[k + 1] = it.y; b[k + 2] = it.x + it.w; b[k + 3] = it.y + it.h;
        return;
    }
    if it.x < b[k] { b[k] = it.x; }
    if it.y < b[k + 1] { b[k + 1] = it.y; }
    if it.x + it.w > b[k + 2] { b[k + 2] = it.x + it.w; }
    if it.y + it.h > b[k + 3] { b[k + 3] = it.y + it.h; }
}

// Serializes Semantic IR as one tab-separated line per node into eng.out_buf,
// for platform accessibility bridges (UIA, AX, AT-SPI) [M:0.5.2§10d]:
//   aria_role \t parent \t x \t y \t w \t h \t focusable \t attr \t name \n
// Boxes are the union of the node's Scene IR items in document px (0 0 0 0
// when it paints nothing); `attr` is the nearest-ancestor value of `attr_name`
// ("" if none); tabs and newlines inside text become spaces.
// Cost: O(scene items x tree depth); built only when a bridge asks.
fn semantic_table(eng: Engine&, attr_name: const u8[:]) {
    ensure_semantic(eng);
    eng.out_buf.clear();

    // 1. Map each projected DOM node to its semantic index.
    var sem_of = dictionary<u32, u32> {};
    for i in eng.semantic.len {
        let slot = eng.semantic[i].dom_slot;
        if slot < eng.slots.len && eng.slots[slot].alive {
            let _ = sem_of.insert(eng.slots[slot].dense, i as u32);
        }
    }

    // 2. Every painted item grows the box of each semantic ancestor (empty = x1 < x0).
    var b: f32[>..] = [];
    for i in eng.semantic.len { b.push(1.0); b.push(1.0); b.push(0.0); b.push(0.0); }
    for i in eng.scene.len {
        let it .= eng.scene[i];
        guard it.w > 0.0 && it.h > 0.0 && it.dom_slot < eng.slots.len && eng.slots[it.dom_slot].alive else { continue; }
        var cur = eng.slots[it.dom_slot].dense;
        var hops: i32 = 0;
        while cur != NONE_U32 && cur < eng.nodes.len && hops < 128 {
            let si = sem_of.get(cur);
            if si { grow_sem_box(b, si, it); }
            cur = eng.nodes[cur].parent;
            hops += 1;
        }
    }

    // 3. One line per node.
    for i in eng.semantic.len {
        let sn .= eng.semantic[i];
        let k = (i * 4) as i64;
        let has_box = b[k + 2] >= b[k];
        let parent = if sn.parent == NONE_U32 { -1 } else { sn.parent as i64 };
        eng.out_buf.append(a11y_role_name(sn.role));
        format(eng.out_buf, "\t", parent,
               "\t", if has_box { b[k] as i32 } else { 0 }, "\t", if has_box { b[k + 1] as i32 } else { 0 },
               "\t", if has_box { (b[k + 2] - b[k]) as i32 } else { 0 },
               "\t", if has_box { (b[k + 3] - b[k + 1]) as i32 } else { 0 },
               "\t", if (sn.flags & SEM_FLAG_FOCUSABLE) != 0 { 1 } else { 0 }, "\t");
        var attr: const u8[:] = "";
        var cur = if sn.dom_slot < eng.slots.len { eng.slots[sn.dom_slot].dense } else { NONE_U32 };
        var hops: i32 = 0;
        while attr.len == 0 && cur != NONE_U32 && cur < eng.nodes.len && hops < 128 {
            if eng.nodes[cur].kind == NODE_ELEMENT { attr = attr_value_slice(eng, find_attr(eng, cur, attr_name)); }
            cur = eng.nodes[cur].parent;
            hops += 1;
        }
        append_table_text(eng.out_buf, attr);
        eng.out_buf.push(9);
        let name = if sn.role == A11yRole.Engine {
            eng.text_buf[(sn.name_off as i64)..((sn.name_off + sn.name_len) as i64)]
        } else {
            eng.sem_text[(sn.name_off as i64)..((sn.name_off + sn.name_len) as i64)]
        };
        append_table_text(eng.out_buf, name);
        eng.out_buf.push(10);
    }
}

// Appends `s` with tabs, CR and LF turned into spaces (one table field).
fn append_table_text(out: u8[>..]&, s: const u8[:]) {
    for i in s.len {
        let c = s[i];
        if c == 9 || c == 10 || c == 13 { out.push(32); } else { out.push(c); }
    }
}

// Keeps the #62 role vocabulary for existing clients with specialized ARIA
// roles available via the additive `aria_role` field.
fn semantic_export_role(role: A11yRole) -> const u8[:] {
    return match role {
        Navigation, Main, Banner, ContentInfo, Complementary, Region, Article => "landmark",
        Textbox, Searchbox, Combobox => "input",
        Img => "image",
        _ => a11y_role_name(role),
    };
}

// Resolves only current, interactive semantic members of this document epoch.
fn resolve_semantic_ref(eng: Engine&, epoch: u64, handle: u64) -> u64 {
    guard epoch == eng.semantic_epoch && resolve_handle(eng, handle) != NONE_U32 else { return 0; }
    ensure_semantic(eng);
    let slot = handle_slot(handle);
    for node in eng.semantic {
        if node.dom_slot == slot && (node.flags & SEM_FLAG_FOCUSABLE) != 0 { return handle; }
    }
    0
}

// Serializes the Semantic IR + Document record into eng.out_buf as JSON [M:M1c].
fn semantic_to_json(eng: Engine&) {
    ensure_semantic(eng);
    eng.out_buf.clear();
    eng.out_buf.append("{\n  \"document\": {\n    \"title\": ");
    append_json_str(eng.out_buf, eng.text_buf[(eng.doc_meta.title_off as i64)..((eng.doc_meta.title_off + eng.doc_meta.title_len) as i64)]);
    eng.out_buf.append(",\n    \"lang\": ");
    append_json_str(eng.out_buf, eng.text_buf[(eng.doc_meta.lang_off as i64)..((eng.doc_meta.lang_off + eng.doc_meta.lang_len) as i64)]);
    eng.out_buf.append(",\n    \"description\": ");
    append_json_str(eng.out_buf, eng.text_buf[(eng.doc_meta.desc_off as i64)..((eng.doc_meta.desc_off + eng.doc_meta.desc_len) as i64)]);
    eng.out_buf.append(",\n    \"canonical\": ");
    append_json_str(eng.out_buf, eng.text_buf[(eng.doc_meta.canonical_off as i64)..((eng.doc_meta.canonical_off + eng.doc_meta.canonical_len) as i64)]);
    eng.out_buf.append(",\n    \"robots\": ");
    append_json_str(eng.out_buf, eng.text_buf[(eng.doc_meta.robots_off as i64)..((eng.doc_meta.robots_off + eng.doc_meta.robots_len) as i64)]);
    format(eng.out_buf, "\n  },\n  \"ref_epoch\": ", eng.semantic_epoch, ",\n  \"nodes\": [\n");

    for i in eng.semantic.len {
        let sn .= eng.semantic[i];
        if i > 0 { eng.out_buf.append(",\n"); }
        eng.out_buf.append("    {\"role\": ");
        append_json_str(eng.out_buf, semantic_export_role(sn.role));
        eng.out_buf.append(", \"aria_role\": ");
        append_json_str(eng.out_buf, a11y_role_name(sn.role));
        format(eng.out_buf, ", \"level\": ", sn.level, ", \"dom_slot\": ", sn.dom_slot);
        if (sn.flags & SEM_FLAG_FOCUSABLE) != 0 {
            let handle = make_handle(eng, sn.dom_slot, eng.slots[sn.dom_slot].gen);
            format(eng.out_buf, ", \"ref\": \"e", handle, "\"");
        }
        if sn.role == A11yRole.Engine {
            eng.out_buf.append(", \"name\": ");
            append_json_str(eng.out_buf, eng.text_buf[(sn.name_off as i64)..((sn.name_off + sn.name_len) as i64)]);
        } else {
            eng.out_buf.append(", \"name\": ");
            append_json_str(eng.out_buf, eng.sem_text[(sn.name_off as i64)..((sn.name_off + sn.name_len) as i64)]);
        }
        if sn.href_len > 0 {
            eng.out_buf.append(", \"href\": ");
            append_json_str(eng.out_buf, eng.text_buf[(sn.href_off as i64)..((sn.href_off + sn.href_len) as i64)]);
        }
        eng.out_buf.append("}");
    }
    eng.out_buf.append("\n  ]\n}\n");
}

// Serializes the Scene IR into eng.out_buf as JSON for diagnostics and judges.
fn scene_to_json(eng: Engine&) {
    eng.out_buf.clear();
    format(eng.out_buf, "{\n  \"viewport_w\": ", eng.viewport_w as i32,
           ",\n  \"content_height\": ", eng.content_height as i32,
           ",\n  \"canvas_bg\": ", eng.canvas_bg,
           ",\n  \"item_count\": ", eng.scene.len,
           ",\n  \"items\": [\n");
    for i in eng.scene.len {
        let it .= eng.scene[i];
        if i > 0 { eng.out_buf.append(",\n"); }
        let kname = if it.kind == SCENE_RECT { "rect" }
                    else if it.kind == SCENE_RANGE_TRACK { "range_track" }
                    else if it.kind == SCENE_RANGE_THUMB { "range_thumb" }
                    else if it.kind == SCENE_IMAGE { "image" }
                    else if it.kind == SCENE_GROUP_BEGIN { "group_begin" }
                    else if it.kind == SCENE_GROUP_END { "group_end" }
                    else { "text" };
        eng.out_buf.append("    {\"kind\": ");
        append_json_str(eng.out_buf, kname);
        format(eng.out_buf, ", \"x\": ", it.x as i32, ", \"y\": ", it.y as i32,
               ", \"w\": ", it.w as i32, ", \"h\": ", it.h as i32,
               ", \"color\": ", it.color, ", \"dom_slot\": ", it.dom_slot);
        if it.clip_w >= 0.0 && it.clip_h >= 0.0 {
            format(eng.out_buf, ", \"clip_x\": ", it.clip_x as i32, ", \"clip_y\": ", it.clip_y as i32,
                   ", \"clip_w\": ", it.clip_w as i32, ", \"clip_h\": ", it.clip_h as i32);
        }
        if it.kind == SCENE_IMAGE {
            format(eng.out_buf, ", \"img_id\": ", it.img_id,
                   ", \"src_x\": ", it.src_x as i32, ", \"src_y\": ", it.src_y as i32,
                   ", \"src_w\": ", it.src_w as i32, ", \"src_h\": ", it.src_h as i32);
        } else if it.kind == SCENE_TEXT {
            format(eng.out_buf, ", \"font_size\": ", it.font_size as i32);
            if it.text_deco != 0 {
                format(eng.out_buf, ", \"text_deco\": ", it.text_deco);
            }
            eng.out_buf.append(", \"text\": ");
            append_json_str(eng.out_buf, eng.text_buf[(it.text_off as i64)..((it.text_off + it.text_len) as i64)]);
        }
        eng.out_buf.append("}");
    }
    eng.out_buf.append("\n  ]\n}\n");
}

// Returns a printable tag name for DOM diagnostic dumps.
fn tag_name(tag: u16) -> const u8[:] {
    if tag == TAG_HTML { return "html"; }
    if tag == TAG_HEAD { return "head"; }
    if tag == TAG_TITLE { return "title"; }
    if tag == TAG_META { return "meta"; }
    if tag == TAG_LINK { return "link"; }
    if tag == TAG_STYLE { return "style"; }
    if tag == TAG_SCRIPT { return "script"; }
    if tag == TAG_BODY { return "body"; }
    if tag == TAG_DIV { return "div"; }
    if tag == TAG_SPAN { return "span"; }
    if tag == TAG_P { return "p"; }
    if tag == TAG_H1 { return "h1"; }
    if tag == TAG_H2 { return "h2"; }
    if tag == TAG_H3 { return "h3"; }
    if tag == TAG_H4 { return "h4"; }
    if tag == TAG_H5 { return "h5"; }
    if tag == TAG_H6 { return "h6"; }
    if tag == TAG_A { return "a"; }
    if tag == TAG_UL { return "ul"; }
    if tag == TAG_OL { return "ol"; }
    if tag == TAG_LI { return "li"; }
    if tag == TAG_PRE { return "pre"; }
    if tag == TAG_CODE { return "code"; }
    if tag == TAG_BLOCKQUOTE { return "blockquote"; }
    if tag == TAG_HEADER { return "header"; }
    if tag == TAG_MAIN { return "main"; }
    if tag == TAG_FOOTER { return "footer"; }
    if tag == TAG_NAV { return "nav"; }
    if tag == TAG_SECTION { return "section"; }
    if tag == TAG_ARTICLE { return "article"; }
    if tag == TAG_STRONG { return "strong"; }
    if tag == TAG_EM { return "em"; }
    if tag == TAG_BR { return "br"; }
    if tag == TAG_HR { return "hr"; }
    if tag == TAG_IMG { return "img"; }
    if tag == TAG_BUTTON { return "button"; }
    if tag == TAG_INPUT { return "input"; }
    if tag == TAG_TABLE { return "table"; }
    if tag == TAG_TR { return "tr"; }
    if tag == TAG_TD { return "td"; }
    if tag == TAG_TH { return "th"; }
    if tag == TAG_DL { return "dl"; }
    if tag == TAG_DT { return "dt"; }
    if tag == TAG_DD { return "dd"; }
    if tag == TAG_FORM { return "form"; }
    if tag == TAG_TEXTAREA { return "textarea"; }
    "elem"
}

// Appends a human-readable indented DOM tree into eng.out_buf.
recursive fn dom_dump_walk(eng: Engine&, dense: u32, depth: i32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard depth < 256 else { return; }
    for _ in depth { eng.out_buf.append("  "); }
    let n .= eng.nodes[dense];
    if n.kind == NODE_DOCUMENT {
        format(eng.out_buf, "#document (nodes=", eng.nodes.len, ", styles=", eng.styles.len, ", rules=", eng.css_rules.len, ")\n");
    } else if n.kind == NODE_ELEMENT {
        format(eng.out_buf, "<", tag_name(n.tag), "> [slot=", n.slot_id, " style=", n.style_idx, "]\n");
    } else {
        eng.out_buf.append("#text ");
        append_json_str(eng.out_buf, eng.text_buf[(n.text_off as i64)..((n.text_off + n.text_len) as i64)]);
        eng.out_buf.push(10);
    }
    var ch = n.first_child;
    while ch != NONE_U32 {
        dom_dump_walk(eng, ch, depth + 1);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Formats the full DOM diagnostic dump into eng.out_buf.
fn dom_to_text(eng: Engine&) {
    eng.out_buf.clear();
    guard eng.doc_root != NONE_U32 else {
        eng.out_buf.append("(empty document)\n");
        return;
    }
    dom_dump_walk(eng, eng.doc_root, 0);
}

// Appends a node in html5lib tree-construction format (`| <tag>`, `| "text"`).
recursive fn html5lib_tree_walk(eng: Engine&, dense: u32, depth: i32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard depth < 256 else { return; }
    let n .= eng.nodes[dense];
    if n.kind != NODE_DOCUMENT {
        eng.out_buf.append("| ");
        for _ in depth { eng.out_buf.append("  "); }
        if n.kind == NODE_ELEMENT {
            format(eng.out_buf, "<", tag_name(n.tag), ">\n");
        } else {
            eng.out_buf.append("\"");
            eng.out_buf.append(eng.text_buf[(n.text_off as i64)..((n.text_off + n.text_len) as i64)]);
            eng.out_buf.append("\"\n");
        }
    }
    let child_depth = if n.kind == NODE_DOCUMENT { 0 } else { depth + 1 };
    var ch = n.first_child;
    while ch != NONE_U32 {
        html5lib_tree_walk(eng, ch, child_depth);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Formats the Indexed DOM into eng.out_buf in html5lib tree-construction format (#96).
fn dom_to_html5lib_tree(eng: Engine&) {
    eng.out_buf.clear();
    guard eng.doc_root != NONE_U32 else { return; }
    html5lib_tree_walk(eng, eng.doc_root, 0);
}
