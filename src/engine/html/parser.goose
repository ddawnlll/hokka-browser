// ============================================================================
// src/engine/html/parser.goose — HTML tokenizer and Indexed DOM tree builder
// ============================================================================
//
// WHY
//   Parses HTML documents directly into Hokka's contiguous Indexed DOM without
//   external parser libraries or scattered heap nodes [M:Y1] [M:I6].
//
// WHAT
//   State-machine HTML tokenizer (tags, attributes, comments, DOCTYPE, rawtext
//   <style>/<script>, character entities) and tree builder with void-element
//   handling, implicit closing, <style> capture, and document metadata extraction.
//
// WHERE
//   core/hokka.goose ──calls──▶ html_parse() (this file)
//                                │ populates eng.nodes, eng.slots, eng.attrs,
//                                │           eng.text_buf, eng.css_buf, eng.doc_meta
//
// INVARIANTS
//   - Malformed or truncated HTML never panics or loops infinitely.
//   - <script> contents are skipped in static v0.1.0 mode (never executed here).
//   - <style> contents are appended into eng.css_buf for core/css.goose.
//   - Document record (title, lang, description, canonical, robots) is filled
//     during parsing [M:0.5.2§10d].
//
// MONOGRAPH   [M:Y1] [M:I6] [M:K1] [M:0.5.2§10d]
// ============================================================================

import engine.document.types;
import engine.dom.tree;
import base.character_encoding.decoding;

// Maps an ASCII HTML tag name slice (case-insensitive) to a compact TAG_* ID.
fn lookup_tag(name: const u8[:]) -> u16 {
    if ascii_ieq(name, "html") { return TAG_HTML; }
    if ascii_ieq(name, "head") { return TAG_HEAD; }
    if ascii_ieq(name, "title") { return TAG_TITLE; }
    if ascii_ieq(name, "meta") { return TAG_META; }
    if ascii_ieq(name, "link") { return TAG_LINK; }
    if ascii_ieq(name, "style") { return TAG_STYLE; }
    if ascii_ieq(name, "script") { return TAG_SCRIPT; }
    if ascii_ieq(name, "body") { return TAG_BODY; }
    if ascii_ieq(name, "div") { return TAG_DIV; }
    if ascii_ieq(name, "span") { return TAG_SPAN; }
    if ascii_ieq(name, "p") { return TAG_P; }
    if ascii_ieq(name, "h1") { return TAG_H1; }
    if ascii_ieq(name, "h2") { return TAG_H2; }
    if ascii_ieq(name, "h3") { return TAG_H3; }
    if ascii_ieq(name, "h4") { return TAG_H4; }
    if ascii_ieq(name, "h5") { return TAG_H5; }
    if ascii_ieq(name, "h6") { return TAG_H6; }
    if ascii_ieq(name, "a") { return TAG_A; }
    if ascii_ieq(name, "ul") { return TAG_UL; }
    if ascii_ieq(name, "ol") { return TAG_OL; }
    if ascii_ieq(name, "li") { return TAG_LI; }
    if ascii_ieq(name, "pre") { return TAG_PRE; }
    if ascii_ieq(name, "code") { return TAG_CODE; }
    if ascii_ieq(name, "blockquote") { return TAG_BLOCKQUOTE; }
    if ascii_ieq(name, "header") { return TAG_HEADER; }
    if ascii_ieq(name, "main") { return TAG_MAIN; }
    if ascii_ieq(name, "footer") { return TAG_FOOTER; }
    if ascii_ieq(name, "nav") { return TAG_NAV; }
    if ascii_ieq(name, "section") { return TAG_SECTION; }
    if ascii_ieq(name, "article") { return TAG_ARTICLE; }
    if ascii_ieq(name, "strong") || ascii_ieq(name, "b") { return TAG_STRONG; }
    if ascii_ieq(name, "em") || ascii_ieq(name, "i") { return TAG_EM; }
    if ascii_ieq(name, "br") { return TAG_BR; }
    if ascii_ieq(name, "hr") { return TAG_HR; }
    if ascii_ieq(name, "img") { return TAG_IMG; }
    if ascii_ieq(name, "button") { return TAG_BUTTON; }
    if ascii_ieq(name, "input") { return TAG_INPUT; }
    if ascii_ieq(name, "table") { return TAG_TABLE; }
    if ascii_ieq(name, "tr") { return TAG_TR; }
    if ascii_ieq(name, "td") { return TAG_TD; }
    if ascii_ieq(name, "th") { return TAG_TH; }
    if ascii_ieq(name, "dl") { return TAG_DL; }
    if ascii_ieq(name, "dt") { return TAG_DT; }
    if ascii_ieq(name, "dd") { return TAG_DD; }
    if ascii_ieq(name, "form") { return TAG_FORM; }
    if ascii_ieq(name, "textarea") { return TAG_TEXTAREA; }
    TAG_UNKNOWN
}

// Returns true if `tag` is an HTML void element that never takes children.
fn is_void_tag(tag: u16) -> bool {
    tag == TAG_BR || tag == TAG_HR || tag == TAG_IMG ||
    tag == TAG_META || tag == TAG_LINK || tag == TAG_INPUT
}

// Returns true if `name` is an HTML void element that this parser has no TAG_* id for.
fn is_void_name(name: const u8[:]) -> bool {
    ascii_ieq(name, "wbr") || ascii_ieq(name, "source") || ascii_ieq(name, "track") ||
    ascii_ieq(name, "area") || ascii_ieq(name, "base") || ascii_ieq(name, "col") ||
    ascii_ieq(name, "embed") || ascii_ieq(name, "param")
}

// Returns true if open element `node` is the element an end tag `</name>` closes (unknown tags match by name).
fn same_open_tag(eng: Engine&, node: u32, tag: u16, name: const u8[:]) -> bool {
    if eng.nodes[node].tag != tag { return false; }
    if tag != TAG_UNKNOWN { return true; }
    let nd .= eng.nodes[node];
    if nd.text_len == 0 { return false; }
    ascii_ieq(eng.text_buf[(nd.text_off as i64)..((nd.text_off + nd.text_len) as i64)], name)
}

// Returns true if `tag` is a block-level element that implicitly closes an open <p> (WHATWG §13.2.6.4.7).
fn closes_p_tag(tag: u16) -> bool {
    tag == TAG_P || tag == TAG_DIV || tag == TAG_H1 || tag == TAG_H2 ||
    tag == TAG_H3 || tag == TAG_H4 || tag == TAG_H5 || tag == TAG_H6 ||
    tag == TAG_UL || tag == TAG_OL || tag == TAG_LI || tag == TAG_PRE ||
    tag == TAG_BLOCKQUOTE || tag == TAG_HEADER || tag == TAG_MAIN ||
    tag == TAG_FOOTER || tag == TAG_NAV || tag == TAG_SECTION ||
    tag == TAG_ARTICLE || tag == TAG_HR || tag == TAG_TABLE ||
    tag == TAG_DL || tag == TAG_DT || tag == TAG_DD
}

// Returns true if `tag` is a scope boundary that stops implicit <p> closing.
fn is_p_scope_boundary(tag: u16) -> bool {
    tag == TAG_HTML || tag == TAG_BODY || tag == TAG_TABLE ||
    tag == TAG_TD || tag == TAG_TH || tag == TAG_BUTTON
}

// Implicitly closes open elements on `stack` before inserting a start tag `tag`
// per WHATWG HTML5 tree construction rules for <p>, <li>, <dt>/<dd>, and table cells.
fn apply_implicit_closes(eng: Engine&, stack: u32[>..]&, tag: u16) {
    // 1. Close an open <p> in button scope when a block-level element starts.
    if closes_p_tag(tag) {
        var k = stack.len - 1;
        while k > 0 {
            let kt = eng.nodes[stack[k]].tag;
            if kt == TAG_P { stack.resize(k); break; }
            if is_p_scope_boundary(kt) { break; }
            k -= 1;
        }
    }
    // 2. Close an open <li> in list scope before another <li>.
    if tag == TAG_LI {
        var k = stack.len - 1;
        while k > 0 {
            let kt = eng.nodes[stack[k]].tag;
            if kt == TAG_LI { stack.resize(k); break; }
            if kt == TAG_UL || kt == TAG_OL || kt == TAG_BODY || kt == TAG_HTML || kt == TAG_TABLE || kt == TAG_TD || kt == TAG_TH { break; }
            k -= 1;
        }
    }
    // 3. Close an open <dt> or <dd> in description-list scope before another <dt>/<dd>.
    if tag == TAG_DT || tag == TAG_DD {
        var k = stack.len - 1;
        while k > 0 {
            let kt = eng.nodes[stack[k]].tag;
            if kt == TAG_DT || kt == TAG_DD { stack.resize(k); break; }
            if kt == TAG_DL || kt == TAG_BODY || kt == TAG_HTML || kt == TAG_TABLE || kt == TAG_TD || kt == TAG_TH { break; }
            k -= 1;
        }
    }
    // 4. Close an open <td>/<th> before another <td>/<th>, or <tr> before <tr>.
    if tag == TAG_TD || tag == TAG_TH {
        var k = stack.len - 1;
        while k > 0 {
            let kt = eng.nodes[stack[k]].tag;
            if kt == TAG_TD || kt == TAG_TH { stack.resize(k); break; }
            if kt == TAG_TR || kt == TAG_TABLE || kt == TAG_BODY || kt == TAG_HTML { break; }
            k -= 1;
        }
    } else if tag == TAG_TR {
        var k = stack.len - 1;
        while k > 0 {
            let kt = eng.nodes[stack[k]].tag;
            if kt == TAG_TR { stack.resize(k); break; }
            if kt == TAG_TABLE || kt == TAG_BODY || kt == TAG_HTML { break; }
            k -= 1;
        }
    }
}

// Returns true if byte `c` is valid in an HTML tag or attribute name.
fn is_name_char(c: u8) -> bool {
    (c >= 97 && c <= 122) || (c >= 65 && c <= 90) ||
    (c >= 48 && c <= 57) || c == 45 || c == 95 || c == 58
}

// Appends code point `cp` to eng.text_buf as UTF-8.
fn push_utf8(eng: Engine&, cp: u32) {
    if cp < 128 {
        eng.text_buf.push(cp as u8);
    } else if cp < 2048 {
        eng.text_buf.push((192 | (cp >> 6)) as u8);
        eng.text_buf.push((128 | (cp & 63)) as u8);
    } else if cp < 65536 {
        eng.text_buf.push((224 | (cp >> 12)) as u8);
        eng.text_buf.push((128 | ((cp >> 6) & 63)) as u8);
        eng.text_buf.push((128 | (cp & 63)) as u8);
    } else {
        eng.text_buf.push((240 | (cp >> 18)) as u8);
        eng.text_buf.push((128 | ((cp >> 12) & 63)) as u8);
        eng.text_buf.push((128 | ((cp >> 6) & 63)) as u8);
        eng.text_buf.push((128 | (cp & 63)) as u8);
    }
}

// Returns the UTF-8 text of a common named entity, or "" if unknown.
fn named_entity(ent: const u8[:]) -> const u8[:] {
    if ascii_ieq(ent, "middot") { return "·"; }
    if ascii_ieq(ent, "copy") { return "©"; }
    if ascii_ieq(ent, "reg") { return "®"; }
    if ascii_ieq(ent, "trade") { return "™"; }
    if ascii_ieq(ent, "laquo") { return "«"; }
    if ascii_ieq(ent, "raquo") { return "»"; }
    if ascii_ieq(ent, "bull") { return "•"; }
    if ascii_ieq(ent, "rsquo") { return "’"; }
    if ascii_ieq(ent, "lsquo") { return "‘"; }
    if ascii_ieq(ent, "ldquo") { return "“"; }
    if ascii_ieq(ent, "rdquo") { return "”"; }
    if ascii_ieq(ent, "times") { return "×"; }
    if ascii_ieq(ent, "divide") { return "÷"; }
    if ascii_ieq(ent, "deg") { return "°"; }
    if ascii_ieq(ent, "plusmn") { return "±"; }
    if ascii_ieq(ent, "euro") { return "€"; }
    if ascii_ieq(ent, "pound") { return "£"; }
    if ascii_ieq(ent, "sect") { return "§"; }
    if ascii_ieq(ent, "para") { return "¶"; }
    if ascii_ieq(ent, "larr") { return "←"; }
    if ascii_ieq(ent, "rarr") { return "→"; }
    if ascii_ieq(ent, "uarr") { return "↑"; }
    if ascii_ieq(ent, "darr") { return "↓"; }
    if ascii_ieq(ent, "minus") { return "−"; }
    if ascii_ieq(ent, "thinsp") || ascii_ieq(ent, "ensp") || ascii_ieq(ent, "emsp") { return " "; }
    ""
}

// Decodes common HTML entities in `raw` and appends UTF-8 bytes into `eng.text_buf`.
// Returns the number of bytes appended.
fn decode_entities_to_text(eng: Engine&, raw: const u8[:]) -> u32 {
    let start = eng.text_buf.len;
    var i: i64 = 0;
    while i < raw.len {
        if raw[i] == 38 { // '&'
            var semi = i + 1;
            while semi < raw.len && semi < i + 12 && raw[semi] != 59 && !is_space(raw[semi]) {
                semi += 1;
            }
            if semi < raw.len && raw[semi] == 59 {
                let ent = raw[(i + 1)..semi];
                if ascii_ieq(ent, "amp") { eng.text_buf.push(38); i = semi + 1; continue; }
                if ascii_ieq(ent, "lt") { eng.text_buf.push(60); i = semi + 1; continue; }
                if ascii_ieq(ent, "gt") { eng.text_buf.push(62); i = semi + 1; continue; }
                if ascii_ieq(ent, "quot") { eng.text_buf.push(34); i = semi + 1; continue; }
                if ascii_ieq(ent, "apos") || ascii_ieq(ent, "#39") { eng.text_buf.push(39); i = semi + 1; continue; }
                if ascii_ieq(ent, "nbsp") { push_utf8(eng, 160); i = semi + 1; continue; }
                if ascii_ieq(ent, "mdash") { eng.text_buf.append("—"); i = semi + 1; continue; }
                if ascii_ieq(ent, "ndash") { eng.text_buf.append("–"); i = semi + 1; continue; }
                if ascii_ieq(ent, "hellip") { eng.text_buf.append("…"); i = semi + 1; continue; }
                let named = named_entity(ent);
                if named.len > 0 { eng.text_buf.append(named); i = semi + 1; continue; }
                if ascii_ieq(ent, "shy") { push_utf8(eng, 0x00AD); i = semi + 1; continue; }
                if ascii_ieq(ent, "zwnj") { push_utf8(eng, 0x200C); i = semi + 1; continue; }
                if ascii_ieq(ent, "zwj") { push_utf8(eng, 0x200D); i = semi + 1; continue; }
                if ascii_ieq(ent, "lrm") { push_utf8(eng, 0x200E); i = semi + 1; continue; }
                if ascii_ieq(ent, "rlm") { push_utf8(eng, 0x200F); i = semi + 1; continue; }
                if ent.len > 1 && ent[0] == 35 { // numeric &#...;
                    var cp: u32 = 0;
                    var ok = true;
                    if ent.len > 2 && (ent[1] == 120 || ent[1] == 88) {
                        for k in 2..ent.len {
                            let c = ent[k];
                            if c >= 48 && c <= 57 { cp = cp * 16 + ((c - 48) as u32); }
                            else if c >= 97 && c <= 102 { cp = cp * 16 + ((c - 87) as u32); }
                            else if c >= 65 && c <= 70 { cp = cp * 16 + ((c - 55) as u32); }
                            else { ok = false; break; }
                        }
                    } else {
                        for k in 1..ent.len {
                            let c = ent[k];
                            if c >= 48 && c <= 57 { cp = cp * 10 + ((c - 48) as u32); }
                            else { ok = false; break; }
                        }
                    }
                    if ok {
                        // WHATWG §13.2.5.72: NUL, surrogates, and > U+10FFFF map to U+FFFD.
                        if cp == 0 || cp > 1114111 || (cp >= 55296 && cp <= 57343) {
                            push_utf8(eng, 65533);
                        } else {
                            push_utf8(eng, cp);
                        }
                        i = semi + 1;
                        continue;
                    }
                }
            }
        }
        eng.text_buf.push(raw[i]);
        i += 1;
    }
    (eng.text_buf.len - start) as u32
}

// Collects metadata, <style>, <link>, <script>, and <img> from a parsed DOM (#99).
fn collect_html_resources(eng: Engine&) {
    let ncount = eng.nodes.len;
    for idx in 0..ncount {
        let n .= eng.nodes[idx];
        if n.kind != NODE_ELEMENT { continue; }
        let dense = idx as u32;
        record_element_meta(eng, dense, n.tag);
        if n.tag == TAG_TITLE && eng.doc_meta.title_len == 0 {
            let ch = n.first_child;
            if ch != NONE_U32 && eng.nodes[ch].kind == NODE_TEXT {
                eng.doc_meta.title_off = eng.nodes[ch].text_off;
                eng.doc_meta.title_len = eng.nodes[ch].text_len;
            }
        } else if n.tag == TAG_STYLE {
            var ch = n.first_child;
            while ch != NONE_U32 {
                let cn .= eng.nodes[ch];
                if cn.kind == NODE_TEXT && cn.text_len > 0 {
                    var s = eng.text_buf[(cn.text_off as i64)..((cn.text_off + cn.text_len) as i64)];
                    // XHTML wraps style bodies in a CDATA section; the markers
                    // are transparent to CSS and must not reach the tokenizer.
                    if s.len >= 9 && s[0..9] == "<![CDATA[" { s = s[9..s.len]; }
                    if s.len >= 3 && s[(s.len - 3)..s.len] == "]]>" { s = s[0..(s.len - 3)]; }
                    eng.css_buf.append(s);
                }
                ch = cn.next_sibling;
            }
            eng.css_buf.push(10);
        } else if n.tag == TAG_SCRIPT {
            let sa = find_attr(eng, dense, "src");
            var code_off: u32 = 0;
            var code_len: u32 = 0;
            let ch = n.first_child;
            if ch != NONE_U32 && eng.nodes[ch].kind == NODE_TEXT {
                code_off = eng.nodes[ch].text_off;
                code_len = eng.nodes[ch].text_len;
            }
            if sa.val_len > 0 || code_len > 0 {
                let ta = find_attr(eng, dense, "type");
                var sflag: u8 = 0;
                if ta.val_len > 0 {
                    let tslice = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
                    if ascii_ieq(tslice, "module") { sflag = 1; }
                }
                eng.scripts.push(Attr {
                    name_off: sa.val_off,
                    name_len: sa.val_len,
                    val_off: code_off,
                    val_len: code_len,
                });
                eng.script_flags.push(sflag);
            }
        }
    }
}

// Extracts document metadata from <html lang>, <meta>, and <link rel="canonical"> [M:0.5.2§10d].
fn record_element_meta(eng: Engine&, dense: u32, tag: u16) {
    if tag == TAG_HTML {
        let a = find_attr(eng, dense, "lang");
        if a.val_len > 0 {
            eng.doc_meta.lang_off = a.val_off;
            eng.doc_meta.lang_len = a.val_len;
        }
    } else if tag == TAG_META {
        let n = find_attr(eng, dense, "name");
        let c = find_attr(eng, dense, "content");
        if n.val_len > 0 && c.val_len > 0 {
            let nval = eng.text_buf[(n.val_off as i64)..((n.val_off + n.val_len) as i64)];
            if ascii_ieq(nval, "description") {
                eng.doc_meta.desc_off = c.val_off;
                eng.doc_meta.desc_len = c.val_len;
            } else if ascii_ieq(nval, "robots") {
                eng.doc_meta.robots_off = c.val_off;
                eng.doc_meta.robots_len = c.val_len;
            }
        }
    } else if tag == TAG_LINK {
        let r = find_attr(eng, dense, "rel");
        let h = find_attr(eng, dense, "href");
        if r.val_len > 0 && h.val_len > 0 {
            let rval = eng.text_buf[(r.val_off as i64)..((r.val_off + r.val_len) as i64)];
            if ascii_ieq(rval, "canonical") {
                eng.doc_meta.canonical_off = h.val_off;
                eng.doc_meta.canonical_len = h.val_len;
            } else if ascii_ieq(rval, "stylesheet") {
                let m = find_attr(eng, dense, "media");
                if m.val_len > 0 && find_ci(eng.text_buf[(m.val_off as i64)..((m.val_off + m.val_len) as i64)], "print") >= 0 { return; }
                eng.ext_css.push(Attr {
                    name_off: 0,
                    name_len: 0,
                    val_off: h.val_off,
                    val_len: h.val_len,
                });
            }
        }
    } else if tag == TAG_IMG {
        var s = find_attr(eng, dense, "src");
        if s.val_len == 0 {
            let ss = find_attr(eng, dense, "srcset");
            if ss.val_len > 0 { s = ss; }
        }
        let par = eng.nodes[dense].parent;
        if par != NONE_U32 && eng.nodes[par].html_tag == HtmlTag.Picture {
            var ch = eng.nodes[par].first_child;
            while ch != NONE_U32 {
                if eng.nodes[ch].kind == NODE_ELEMENT && eng.nodes[ch].html_tag == HtmlTag.Source {
                    let psrc = find_attr(eng, ch, "srcset");
                    if psrc.val_len > 0 { s = psrc; break; }
                }
                ch = eng.nodes[ch].next_sibling;
            }
        }
        if s.val_len > 0 {
            var p = s.val_off as i64;
            let lim = (s.val_off + s.val_len) as i64;
            while p < lim && eng.text_buf[p] != 32 && eng.text_buf[p] != 44 { p += 1; }
            let ulen = (p as u32) - s.val_off;
            if ulen > 0 {
                eng.images.push(ImageMeta {
                    dom_dense: dense,
                    src_off: s.val_off,
                    src_len: ulen,
                    img_id: 0,
                    nat_w: 0,
                    nat_h: 0,
                    failed: 0,
                });
            }
        }
    }
}

// Finds the closing tag `</name>` starting at `pos`, returning its index or `src.len`.
fn find_rawtext_end(src: const u8[:], pos: i64, tag_name: const u8[:]) -> i64 {
    var i = pos;
    let tlen = tag_name.len;
    while i + 2 + tlen <= src.len {
        if src[i] == 60 && src[i + 1] == 47 { // "</"
            let cand = src[(i + 2)..(i + 2 + tlen)];
            if ascii_ieq(cand, tag_name) {
                let after = i + 2 + tlen;
                if after == src.len || src[after] == 62 || is_space(src[after]) {
                    return i;
                }
            }
        }
        i += 1;
    }
    src.len
}

// Appends ASCII-lowercased bytes of `s` to eng.text_buf and returns starting offset.
fn append_lower_bytes(eng: Engine&, s: const u8[:]) -> u32 {
    let off = eng.text_buf.len as u32;
    for k in s.len {
        var c = s[k];
        if c >= 65 && c <= 90 { c += 32; }
        eng.text_buf.push(c);
    }
    off
}

// Returns true if `tag` belongs in <head> before implicit <body> creation.
fn is_head_tag(tag: u16) -> bool {
    tag == TAG_TITLE || tag == TAG_META || tag == TAG_LINK || tag == TAG_STYLE || tag == TAG_SCRIPT
}

// Parses HTML bytes `raw_src` (decoding via WHATWG encoding sniffing) into a fresh Indexed DOM [M:K1].
// Returns the number of nodes created.
fn html_parse(eng: Engine&, raw_src: const u8[:]) -> u32 {
    let borrowed = decode_html_to_utf8(raw_src, eng.doc_charset[..], eng.decoded_html, eng.doc_encoding);
    eng.doc_charset.clear();
    let sniffed_encoding = eng.doc_encoding;
    dom_reset(eng);
    eng.doc_encoding = sniffed_encoding; // dom_reset clears it; the sniffed encoding survives into this document (#243)
    // Valid UTF-8 is parsed straight from the input; other encodings from the decoded copy [M:K1].
    let src: const u8[:] = if borrowed >= 0 { raw_src[borrowed..raw_src.len] } else { eng.decoded_html[..] };
    let doc = alloc_node(eng, NODE_DOCUMENT, TAG_UNKNOWN);
    eng.doc_root = doc;

    var html_node: u32 = NONE_U32;
    var head_node: u32 = NONE_U32;
    var body_node: u32 = NONE_U32;

    var stack: u32[>..] = [];
    stack.push(doc);

    var i: i64 = 0;
    while i < src.len {
        // 1. Plain text until next '<'.
        if src[i] != 60 {
            let tstart = i;
            while i < src.len && src[i] != 60 { i += 1; }
            let raw = src[tstart..i];
            let parent = stack[stack.len - 1];
            let ptag = eng.nodes[parent].tag;
            let off = eng.text_buf.len as u32;
            let nbytes = decode_entities_to_text(eng, raw);
            if nbytes > 0 {
                if ptag == TAG_TITLE && eng.doc_meta.title_len == 0 {
                    eng.doc_meta.title_off = off;
                    eng.doc_meta.title_len = nbytes;
                }
                // Only attach non-whitespace text directly under doc/html by opening <body>.
                var target = parent;
                if target == doc || target == html_node {
                    var only_ws = true;
                    for wi in raw.len {
                        if !is_space(raw[wi]) { only_ws = false; break; }
                    }
                    if only_ws { continue; }
                    if html_node == NONE_U32 {
                        html_node = alloc_node(eng, NODE_ELEMENT, TAG_HTML);
                        append_child(eng, doc, html_node);
                        stack.push(html_node);
                    }
                    if head_node == NONE_U32 {
                        head_node = alloc_node(eng, NODE_ELEMENT, TAG_HEAD);
                        append_child(eng, html_node, head_node);
                    }
                    if body_node == NONE_U32 {
                        body_node = alloc_node(eng, NODE_ELEMENT, TAG_BODY);
                        append_child(eng, html_node, body_node);
                        stack.resize(2);
                        stack.push(body_node);
                    }
                    target = body_node;
                }
                let tn = alloc_node(eng, NODE_TEXT, TAG_UNKNOWN);
                eng.nodes[tn].text_off = off;
                eng.nodes[tn].text_len = nbytes;
                append_child(eng, target, tn);
            }
            continue;
        }

        // 2. Comment <!-- ... -->
        if i + 3 < src.len && src[i + 1] == 33 && src[i + 2] == 45 && src[i + 3] == 45 {
            i += 4;
            let cs = i;
            while i + 2 < src.len && !(src[i] == 45 && src[i + 1] == 45 && src[i + 2] == 62) {
                i += 1;
            }
            let ce = i;
            let cn = alloc_node(eng, NODE_COMMENT, TAG_UNKNOWN);
            if ce > cs { let _ = set_node_data(eng, cn, src[cs..ce]); }
            append_child(eng, stack[stack.len - 1], cn);
            if i + 2 < src.len { i += 3; } else { i = src.len; }
            continue;
        }

        // 3. DOCTYPE or processing instruction <! ... > / <? ... >
        if i + 1 < src.len && (src[i + 1] == 33 || src[i + 1] == 63) {
            let is_dt = src[i + 1] == 33;
            let ds = i + 2;
            while i < src.len && src[i] != 62 { i += 1; }
            if is_dt && i >= ds + 7 && ascii_ieq(src[ds..(ds + 7)], "doctype") {
                let dt = alloc_node(eng, NODE_DOCTYPE, TAG_UNKNOWN);
                let _ = set_node_data(eng, dt, "html");
                append_child(eng, doc, dt);
            }
            if i < src.len { i += 1; }
            continue;
        }

        // 4. End tag </name>
        if i + 1 < src.len && src[i + 1] == 47 {
            i += 2;
            let ns = i;
            while i < src.len && is_name_char(src[i]) { i += 1; }
            let tag = lookup_tag(src[ns..i]);
            let ename = src[ns..i];
            while i < src.len && src[i] != 62 { i += 1; }
            if i < src.len { i += 1; }

            // Pop matching open element if present on stack (never pop doc root).
            var k = stack.len - 1;
            while k > 0 {
                if same_open_tag(eng, stack[k], tag, ename) {
                    stack.resize(k);
                    break;
                }
                k -= 1;
            }
            continue;
        }

        // 5. Start tag <name attr="val" ...>
        i += 1;
        let ns = i;
        while i < src.len && is_name_char(src[i]) { i += 1; }
        if i == ns {
            // Bare '<' not starting a tag: emit as literal text.
            let off = eng.text_buf.len as u32;
            eng.text_buf.push(60);
            let tn = alloc_node(eng, NODE_TEXT, TAG_UNKNOWN);
            eng.nodes[tn].text_off = off;
            eng.nodes[tn].text_len = 1;
            append_child(eng, stack[stack.len - 1], tn);
            continue;
        }
        let tag_slice = src[ns..i];
        let tag = lookup_tag(tag_slice);

        // Implicit closing rules for <p>, <li>, <dt>/<dd>, and table rows/cells.
        apply_implicit_closes(eng, stack, tag);

        // Ignore duplicate <html>, <head>, or <body> start tags (e.g. legacy <HEADER>...</HEADER><BODY>)
        // per WHATWG HTML5 §13.2.6.4.7: skip their tag attributes without creating a second element.
        if (tag == TAG_HTML && html_node != NONE_U32) ||
           (tag == TAG_HEAD && head_node != NONE_U32) ||
           (tag == TAG_BODY && body_node != NONE_U32) {
            while i < src.len && src[i] != 62 { i += 1; }
            if i < src.len { i += 1; }
            continue;
        }

        let elem = alloc_node(eng, NODE_ELEMENT, tag);
        if tag == TAG_UNKNOWN && tag_slice.len > 0 {
            let off = append_lower_bytes(eng, tag_slice);
            eng.nodes[elem].text_off = off;
            eng.nodes[elem].text_len = tag_slice.len as u32;
        }
        // Track html/head/body and ensure implicit HTML5 document structure.
        if tag == TAG_HTML {
            html_node = elem;
        } else if tag == TAG_HEAD {
            if html_node == NONE_U32 {
                html_node = alloc_node(eng, NODE_ELEMENT, TAG_HTML);
                append_child(eng, doc, html_node);
                stack.push(html_node);
            }
            head_node = elem;
        } else if tag == TAG_BODY {
            if html_node == NONE_U32 {
                html_node = alloc_node(eng, NODE_ELEMENT, TAG_HTML);
                append_child(eng, doc, html_node);
                stack.push(html_node);
            }
            if head_node == NONE_U32 {
                head_node = alloc_node(eng, NODE_ELEMENT, TAG_HEAD);
                append_child(eng, html_node, head_node);
            }
            while stack.len > 2 { stack.pop(); }
            body_node = elem;
        } else if stack.len == 1 || (stack.len == 2 && stack[1] == html_node) || (head_node != NONE_U32 && stack[stack.len - 1] == head_node && !is_head_tag(tag)) {
            if html_node == NONE_U32 {
                html_node = alloc_node(eng, NODE_ELEMENT, TAG_HTML);
                append_child(eng, doc, html_node);
                stack.push(html_node);
            }
            if is_head_tag(tag) && body_node == NONE_U32 {
                if head_node == NONE_U32 {
                    head_node = alloc_node(eng, NODE_ELEMENT, TAG_HEAD);
                    append_child(eng, html_node, head_node);
                }
                stack.push(head_node);
            } else {
                if head_node == NONE_U32 {
                    head_node = alloc_node(eng, NODE_ELEMENT, TAG_HEAD);
                    append_child(eng, html_node, head_node);
                }
                if body_node == NONE_U32 {
                    body_node = alloc_node(eng, NODE_ELEMENT, TAG_BODY);
                    append_child(eng, html_node, body_node);
                }
                while stack.len > 2 { stack.pop(); }
                stack.push(body_node);
            }
        }
        let attr_start = eng.attrs.len as u32;
        var self_closing = false;

        // Parse attributes until '>' or '/>'.
        while i < src.len {
            while i < src.len && is_space(src[i]) { i += 1; }
            if i >= src.len { break; }
            if src[i] == 62 { i += 1; break; } // '>'
            if src[i] == 47 { // '/>'
                self_closing = true;
                i += 1;
                if i < src.len && src[i] == 62 { i += 1; }
                break;
            }
            let as_ = i;
            while i < src.len && !is_space(src[i]) && src[i] != 61 && src[i] != 62 && src[i] != 47 {
                i += 1;
            }
            if i == as_ { i += 1; continue; }
            let aname_off = append_lower_bytes(eng, src[as_..i]);
            let aname_len = (i - as_) as u32;

            while i < src.len && is_space(src[i]) { i += 1; }
            var aval_off: u32 = 0;
            var aval_len: u32 = 0;
            if i < src.len && src[i] == 61 { // '='
                i += 1;
                while i < src.len && is_space(src[i]) { i += 1; }
                if i < src.len && (src[i] == 34 || src[i] == 39) {
                    let quote = src[i];
                    i += 1;
                    let vs = i;
                    while i < src.len && src[i] != quote { i += 1; }
                    aval_off = eng.text_buf.len as u32;
                    aval_len = decode_entities_to_text(eng, src[vs..i]);
                    if i < src.len { i += 1; }
                } else {
                    let vs = i;
                    while i < src.len && !is_space(src[i]) && src[i] != 62 { i += 1; }
                    aval_off = eng.text_buf.len as u32;
                    aval_len = decode_entities_to_text(eng, src[vs..i]);
                }
            }
            eng.attrs.push(Attr {
                name_off: aname_off,
                name_len: aname_len,
                val_off: aval_off,
                val_len: aval_len,
            });
        }
        eng.nodes[elem].attr_start = attr_start;
        eng.nodes[elem].attr_count = (eng.attrs.len as u32) - attr_start;

        append_child(eng, stack[stack.len - 1], elem);
        record_element_meta(eng, elem, tag);

        // Rawtext handling for <style> and <script>.
        if tag == TAG_STYLE && !self_closing {
            let end_pos = find_rawtext_end(src, i, "style");
            if end_pos > i {
                eng.css_buf.append(src[i..end_pos]);
                eng.css_buf.push(10);
            }
            i = end_pos;
            while i < src.len && src[i] != 62 { i += 1; }
            if i < src.len { i += 1; }
            continue;
        }
        if tag == TAG_SCRIPT && !self_closing {
            let end_pos = find_rawtext_end(src, i, "script");
            let sa = find_attr(eng, elem, "src");
            var code_off: u32 = 0;
            var code_len: u32 = 0;
            if end_pos > i {
                code_off = append_text_bytes(eng, src[i..end_pos]);
                code_len = (end_pos - i) as u32;
            }
            if sa.val_len > 0 || code_len > 0 {
                // Attr.name_* stores external src URL; Attr.val_* stores inline script text [M:M3].
                let ta = find_attr(eng, elem, "type");
                var sflag: u8 = 0;
                if ta.val_len > 0 {
                    let tslice = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
                    if ascii_ieq(tslice, "module") { sflag = 1; }
                }
                eng.scripts.push(Attr {
                    name_off: sa.val_off,
                    name_len: sa.val_len,
                    val_off: code_off,
                    val_len: code_len,
                });
                eng.script_flags.push(sflag);
            }
            i = end_pos;
            while i < src.len && src[i] != 62 { i += 1; }
            if i < src.len { i += 1; }
            continue;
        }

        if !self_closing && !is_void_tag(tag) && !(tag == TAG_UNKNOWN && is_void_name(tag_slice)) {
            stack.push(elem);
        }
    }

    // Ensure implicit <html>/<head>/<body> exist even on minimal HTML documents.
    if html_node == NONE_U32 {
        html_node = alloc_node(eng, NODE_ELEMENT, TAG_HTML);
        append_child(eng, doc, html_node);
    }
    if head_node == NONE_U32 {
        head_node = alloc_node(eng, NODE_ELEMENT, TAG_HEAD);
        append_child(eng, html_node, head_node);
    }
    if body_node == NONE_U32 {
        body_node = alloc_node(eng, NODE_ELEMENT, TAG_BODY);
        append_child(eng, html_node, body_node);
    }

    eng.style_dirty = true;
    eng.scene_dirty = true;
    eng.semantic_dirty = true;
    eng.nodes.len as u32
}
