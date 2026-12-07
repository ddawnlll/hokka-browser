// ============================================================================
// core/semantic.goose — On-demand Semantic IR and diagnostic JSON/DOM dumps
// ============================================================================
//
// WHY
//   Semantic IR answers "what does this page mean?" for screen readers, agents,
//   SEO inspection, and headless mode, separately from Scene IR and computed
//   only on demand [M:I1] [M:Y5] [M:0.5.2§10d].
//
// WHAT
//   - Walks the Indexed DOM, folding away meaningless div/span nodes
//   - Extracts landmarks, headings (h1-h6), links (with href), paragraphs,
//     lists, list items, blockquotes, code blocks, and buttons
//   - Serializes Semantic IR, Scene IR, and DOM diagnostics into eng.out_buf
//
// WHERE
//   core/hokka.goose ──calls──▶ semantic_build(), semantic_to_json(),
//                               scene_to_json(), dom_to_text() (this file)
//                                │ reads  eng.nodes, eng.styles, eng.doc_meta, eng.scene
//                                │ writes eng.semantic, eng.sem_text, eng.out_buf
//
// INVARIANTS
//   - display: none subtrees are excluded from Semantic IR.
//   - Every SemanticNode carries the source DOM slot_id for joining with Scene IR.
//   - All JSON strings are properly escaped; invalid UTF-8 bytes are safe.
//
// MONOGRAPH   [M:I1] [M:Y5] [M:K8] [M:0.5.2§10d] [M:M1c]
// ============================================================================

import types;
import dom;
import html;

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

// Collects normalized visible text of subtree `dense` into `eng.sem_text`.
recursive fn collect_subtree_text(dense: u32, started: bool&, prev_ws: bool&) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard eng.tree_depth < MAX_TREE_DEPTH else { return; }
    let kind = eng.nodes[dense].kind;
    if kind == NODE_ELEMENT && eng.styles[eng.nodes[dense].style_idx].display == DISPLAY_NONE {
        return;
    }
    if kind == NODE_TEXT {
        let s = eng.nodes[dense].text_off as i64;
        let e = (eng.nodes[dense].text_off + eng.nodes[dense].text_len) as i64;
        for i in s..e {
            let c = eng.text_buf[i];
            if is_space(c) {
                if started && !prev_ws {
                    eng.sem_text.push(32);
                    prev_ws = true;
                }
            } else {
                eng.sem_text.push(c);
                started = true;
                prev_ws = false;
            }
        }
        return;
    }
    eng.tree_depth += 1;
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        collect_subtree_text(ch, started, prev_ws);
        ch = eng.nodes[ch].next_sibling;
    }
    eng.tree_depth -= 1;
}

// Recursively walks DOM node `dense` and appends meaningful nodes to `eng.semantic`.
recursive fn build_semantic_walk(dense: u32, sem_parent: u32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard eng.tree_depth < MAX_TREE_DEPTH else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let kind = eng.nodes[dense].kind;
    if kind == NODE_TEXT { return; }

    if kind == NODE_ELEMENT && eng.styles[eng.nodes[dense].style_idx].display == DISPLAY_NONE {
        return;
    }

    var next_parent = sem_parent;
    if kind == NODE_DOCUMENT {
        let idx = eng.semantic.len as u32;
        eng.semantic.push(SemanticNode {
            role: ROLE_DOCUMENT,
            level: 0,
            flags: 0,
            pad0: 0,
            dom_slot: eng.nodes[dense].slot_id,
            parent: NONE_U32,
            name_off: eng.doc_meta.title_off,
            name_len: eng.doc_meta.title_len,
            href_off: 0,
            href_len: 0,
        });
        next_parent = idx;
    } else {
        let tag = eng.nodes[dense].tag;
        let ah = find_attr(dense, "aria-hidden");
        if (ah.val_len > 0 && ascii_ieq(eng.text_buf[(ah.val_off as i64)..((ah.val_off + ah.val_len) as i64)], "true")) || has_attr(dense, "hidden") {
            return;
        }
        var role: u8 = 255;
        var level: u8 = 0;
        var flags: u8 = 0;
        var href_off: u32 = 0;
        var href_len: u32 = 0;
        var want_name = false;

        let erole = find_attr(dense, "role");
        if erole.val_len > 0 {
            let rv = eng.text_buf[(erole.val_off as i64)..((erole.val_off + erole.val_len) as i64)];
            if ascii_ieq(rv, "presentation") || ascii_ieq(rv, "none") {
                role = 255;
            } else if ascii_ieq(rv, "button") {
                role = ROLE_BUTTON; flags = SEM_FLAG_FOCUSABLE; want_name = true;
            } else if ascii_ieq(rv, "link") {
                role = ROLE_LINK; flags = SEM_FLAG_FOCUSABLE; want_name = true;
            } else if ascii_ieq(rv, "textbox") || ascii_ieq(rv, "searchbox") || ascii_ieq(rv, "combobox") {
                role = ROLE_INPUT; flags = SEM_FLAG_FOCUSABLE; want_name = true;
            } else if ascii_ieq(rv, "heading") {
                role = ROLE_HEADING; level = 2; want_name = true;
            } else if ascii_ieq(rv, "img") {
                role = ROLE_IMAGE; want_name = true;
            } else if ascii_ieq(rv, "navigation") || ascii_ieq(rv, "main") || ascii_ieq(rv, "banner") || ascii_ieq(rv, "contentinfo") || ascii_ieq(rv, "region") {
                role = ROLE_LANDMARK;
            } else if ascii_ieq(rv, "list") {
                role = ROLE_LIST;
            } else if ascii_ieq(rv, "listitem") {
                role = ROLE_LISTITEM; want_name = true;
            }
        }
        if erole.val_len == 0 && (tag == TAG_HEADER || tag == TAG_MAIN || tag == TAG_NAV ||
           tag == TAG_FOOTER || tag == TAG_SECTION || tag == TAG_ARTICLE) {
            role = ROLE_LANDMARK;
        } else if tag >= TAG_H1 && tag <= TAG_H6 {
            role = ROLE_HEADING;
            level = ((tag - TAG_H1) + 1) as u8;
            want_name = true;
        } else if tag == TAG_A {
            role = ROLE_LINK;
            flags = SEM_FLAG_FOCUSABLE;
            want_name = true;
            let ha = find_attr(dense, "href");
            href_off = ha.val_off;
            href_len = ha.val_len;
        } else if tag == TAG_P {
            role = ROLE_PARAGRAPH;
            want_name = true;
        } else if tag == TAG_UL || tag == TAG_OL || tag == TAG_DL {
            role = ROLE_LIST;
        } else if tag == TAG_LI || tag == TAG_DT || tag == TAG_DD {
            role = ROLE_LISTITEM;
            want_name = true;
        } else if tag == TAG_BLOCKQUOTE {
            role = ROLE_BLOCKQUOTE;
            want_name = true;
        } else if tag == TAG_PRE {
            role = ROLE_CODE;
            want_name = true;
        } else if tag == TAG_BUTTON {
            role = ROLE_BUTTON;
            flags = SEM_FLAG_FOCUSABLE;
            want_name = true;
        } else if tag == TAG_IMG {
            role = ROLE_IMAGE;
            want_name = true;
        } else if tag == TAG_INPUT || tag == TAG_TEXTAREA {
            let ta = find_attr(dense, "type");
            let tval = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
            if !(tag == TAG_INPUT && ta.val_len > 0 && ascii_ieq(tval, "hidden")) {
                role = if tag == TAG_INPUT && ta.val_len > 0 && (ascii_ieq(tval, "submit") || ascii_ieq(tval, "button") || ascii_ieq(tval, "reset")) {
                    ROLE_BUTTON
                } else {
                    ROLE_INPUT
                };
                flags = SEM_FLAG_FOCUSABLE;
                want_name = true;
            }
        } else if tag == TAG_TABLE {
            role = ROLE_TABLE;
        }

        if role != 255 {
            var noff: u32 = 0;
            var nlen: u32 = 0;
            if want_name {
                // AccName 1.2: aria-labelledby -> aria-label -> element attrs (alt/placeholder/value/title) -> subtree text.
                let alb = find_attr(dense, "aria-labelledby");
                let al = find_attr(dense, "aria-label");
                if alb.val_len > 0 {
                    noff = eng.sem_text.len as u32;
                    let refs = eng.text_buf[(alb.val_off as i64)..((alb.val_off + alb.val_len) as i64)];
                    var p: i64 = 0;
                    while p < refs.len {
                        while p < refs.len && refs[p] <= 32 { p += 1; }
                        let q = p;
                        while p < refs.len && refs[p] > 32 { p += 1; }
                        if p > q {
                            let rh = find_element_by_id(refs[q..p]);
                            let rd = resolve_handle(rh);
                            if rd != NONE_U32 {
                                var st0 = false; var pw0 = false;
                                collect_subtree_text(rd, st0, pw0);
                            }
                        }
                    }
                    if eng.sem_text.len > (noff as i64) && eng.sem_text[eng.sem_text.len - 1] == 32 { eng.sem_text.pop(); }
                    nlen = (eng.sem_text.len as u32) - noff;
                }
                if nlen == 0 && al.val_len > 0 {
                    noff = eng.sem_text.len as u32;
                    eng.sem_text.append(eng.text_buf[(al.val_off as i64)..((al.val_off + al.val_len) as i64)]);
                    nlen = al.val_len;
                } else if nlen == 0 && tag == TAG_IMG {
                    let aa = find_attr(dense, "alt");
                    let srca = if aa.val_len > 0 { aa } else { find_attr(dense, "title") };
                    if srca.val_len > 0 {
                        noff = eng.sem_text.len as u32;
                        eng.sem_text.append(eng.text_buf[(srca.val_off as i64)..((srca.val_off + srca.val_len) as i64)]);
                        nlen = srca.val_len;
                    }
                } else if nlen == 0 && (tag == TAG_INPUT || tag == TAG_TEXTAREA) {
                    let va = find_attr(dense, "value");
                    let pa = find_attr(dense, "placeholder");
                    let ta_a = find_attr(dense, "title");
                    let srca = if va.val_len > 0 { va } else if pa.val_len > 0 { pa } else { ta_a };
                    if srca.val_len > 0 {
                        noff = eng.sem_text.len as u32;
                        eng.sem_text.append(eng.text_buf[(srca.val_off as i64)..((srca.val_off + srca.val_len) as i64)]);
                        nlen = srca.val_len;
                    }
                } else if nlen == 0 {
                    noff = eng.sem_text.len as u32;
                    var started = false;
                    var prev_ws = false;
                    collect_subtree_text(dense, started, prev_ws);
                    if eng.sem_text.len > (noff as i64) && eng.sem_text[eng.sem_text.len - 1] == 32 {
                        eng.sem_text.pop();
                    }
                    nlen = (eng.sem_text.len as u32) - noff;
                }
            }
            let idx = eng.semantic.len as u32;
            eng.semantic.push(SemanticNode {
                role: role,
                level: level,
                flags: flags,
                pad0: 0,
                dom_slot: eng.nodes[dense].slot_id,
                parent: sem_parent,
                name_off: noff,
                name_len: nlen,
                href_off: href_off,
                href_len: href_len,
            });
            next_parent = idx;
        }
    }

    eng.tree_depth += 1;
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        build_semantic_walk(ch, next_parent);
        ch = eng.nodes[ch].next_sibling;
    }
    eng.tree_depth -= 1;
}

// Builds Semantic IR on demand and returns the semantic node count [M:0.5.2§10d].
fn semantic_build() -> u32 {
    eng.semantic.clear();
    eng.sem_text.clear();
    guard eng.doc_root != NONE_U32 else {
        eng.semantic_dirty = false;
        return 0;
    }
    build_semantic_walk(eng.doc_root, NONE_U32);
    eng.semantic_dirty = false;
    eng.semantic.len as u32
}

// Returns the human-readable role name string for a ROLE_* constant.
fn role_name(role: u8) -> const u8[:] {
    if role == ROLE_DOCUMENT { return "document"; }
    if role == ROLE_LANDMARK { return "landmark"; }
    if role == ROLE_HEADING { return "heading"; }
    if role == ROLE_LINK { return "link"; }
    if role == ROLE_PARAGRAPH { return "paragraph"; }
    if role == ROLE_LIST { return "list"; }
    if role == ROLE_LISTITEM { return "listitem"; }
    if role == ROLE_BLOCKQUOTE { return "blockquote"; }
    if role == ROLE_CODE { return "code"; }
    if role == ROLE_BUTTON { return "button"; }
    if role == ROLE_IMAGE { return "image"; }
    if role == ROLE_INPUT { return "input"; }
    if role == ROLE_TABLE { return "table"; }
    "unknown"
}

// Serializes the Semantic IR + Document record into eng.out_buf as JSON [M:M1c].
fn semantic_to_json() {
    if eng.semantic_dirty { let _ = semantic_build(); }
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
    eng.out_buf.append("\n  },\n  \"nodes\": [\n");

    for i in eng.semantic.len {
        let sn .= eng.semantic[i];
        if i > 0 { eng.out_buf.append(",\n"); }
        eng.out_buf.append("    {\"role\": ");
        append_json_str(eng.out_buf, role_name(sn.role));
        format(eng.out_buf, ", \"level\": ", sn.level, ", \"dom_slot\": ", sn.dom_slot);
        if sn.role == ROLE_DOCUMENT {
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
fn scene_to_json() {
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
recursive fn dom_dump_walk(dense: u32, depth: i32) {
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
        dom_dump_walk(ch, depth + 1);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Formats the full DOM diagnostic dump into eng.out_buf.
fn dom_to_text() {
    eng.out_buf.clear();
    guard eng.doc_root != NONE_U32 else {
        eng.out_buf.append("(empty document)\n");
        return;
    }
    dom_dump_walk(eng.doc_root, 0);
}

// Appends a node in html5lib tree-construction format (`| <tag>`, `| "text"`).
recursive fn html5lib_tree_walk(dense: u32, depth: i32) {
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
        html5lib_tree_walk(ch, child_depth);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Formats the Indexed DOM into eng.out_buf in html5lib tree-construction format (#96).
fn dom_to_html5lib_tree() {
    eng.out_buf.clear();
    guard eng.doc_root != NONE_U32 else { return; }
    html5lib_tree_walk(eng.doc_root, 0);
}
