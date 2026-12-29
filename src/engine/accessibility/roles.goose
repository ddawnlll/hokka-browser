// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// WAI-ARIA and HTML-AAM mapping from Anser a11y/roles.goose at
// 85c13db8757725d0ff38fe6c52f4c09fa806e843, adapted for Hokka's Indexed DOM.
// Semantic IR consumes these mappings without constructing Anser's tree.
// MONOGRAPH [M:0.5.2§10d]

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

// Reads well-known attributes on parsed and dynamically mutated elements.
fn semantic_attr(doc: const Engine&, node_id: u32, atom: u32) -> const u8[:], bool {
    let value, found = get_attr(doc, node_id, atom);
    if found { return value, true; }
    let name = atom_slice(doc, atom);
    guard name.len > 0 else { return "", false; }
    let node = doc.nodes[node_id];
    for i in node.attr_count {
        let attr = doc.attrs[node.attr_start + i];
        if attr.name_atom != ATOM_NONE { continue; }
        let begin: i64 = attr.name_off;
        if doc.text_buf[begin..(begin + attr.name_len)] == name {
            return attr_value_slice(doc, attr), true;
        }
    }
    return "", false;
}


const A11Y_FLAG_DISABLED:      u16 = 1 << 0;
const A11Y_FLAG_CHECKED:       u16 = 1 << 1;
const A11Y_FLAG_CHECKED_MIXED: u16 = 1 << 2;
const A11Y_FLAG_SELECTED:      u16 = 1 << 3;
const A11Y_FLAG_EXPANDED:      u16 = 1 << 4;
const A11Y_FLAG_COLLAPSED:     u16 = 1 << 5;
const A11Y_FLAG_PRESSED:       u16 = 1 << 6;
const A11Y_FLAG_REQUIRED:      u16 = 1 << 7;
const A11Y_FLAG_READONLY:      u16 = 1 << 8;
const A11Y_FLAG_CURRENT:       u16 = 1 << 9;

fn a11y_role_name(role: A11yRole) -> const u8[:] {
    return match role {
        Engine => "document",
        Heading => "heading",
        Navigation => "navigation",
        Main => "main",
        Banner => "banner",
        ContentInfo => "contentinfo",
        Complementary => "complementary",
        Region => "region",
        Article => "article",
        Form => "form",
        Link => "link",
        Button => "button",
        Textbox => "textbox",
        Searchbox => "searchbox",
        Checkbox => "checkbox",
        Radio => "radio",
        Combobox => "combobox",
        Listbox => "listbox",
        Option => "option",
        MenuItem => "menuitem",
        Tab => "tab",
        Switch => "switch",
        Slider => "slider",
        Spinbutton => "spinbutton",
        Summary => "summary",
        Img => "img",
        List => "list",
        ListItem => "listitem",
        Table => "table",
        Row => "row",
        Cell => "cell",
        ColumnHeader => "columnheader",
        Paragraph => "paragraph",
        Blockquote => "blockquote",
        Dialog => "dialog",
        Group => "group",
        Generic => "generic",
        Text => "text",
        Code => "code",
    };
}

fn a11y_role_is_interactive(role: A11yRole) -> bool {
    return match role {
        Link, Button, Textbox, Searchbox, Checkbox, Radio, Combobox, Listbox,
        Option, MenuItem, Tab, Switch, Slider, Spinbutton, Summary => true,
        _ => false,
    };
}

fn a11y_role_allows_leaf_fold(role: A11yRole) -> bool {
    return match role {
        Heading, Link, Button, Paragraph, ListItem, Cell, ColumnHeader,
        Option, Tab, MenuItem, Summary, Generic => true,
        _ => false,
    };
}

fn match_aria_role_token(tok: const u8[:]) -> A11yRole, bool, bool {
    // Returns `(role, recognized, is_presentational)`.
    if ascii_eq_ignore_case(tok, "none") || ascii_eq_ignore_case(tok, "presentation") {
        return A11yRole.Generic, true, true;
    }
    if ascii_eq_ignore_case(tok, "button") { return A11yRole.Button, true, false; }
    if ascii_eq_ignore_case(tok, "link") { return A11yRole.Link, true, false; }
    if ascii_eq_ignore_case(tok, "heading") { return A11yRole.Heading, true, false; }
    if ascii_eq_ignore_case(tok, "navigation") { return A11yRole.Navigation, true, false; }
    if ascii_eq_ignore_case(tok, "main") { return A11yRole.Main, true, false; }
    if ascii_eq_ignore_case(tok, "banner") { return A11yRole.Banner, true, false; }
    if ascii_eq_ignore_case(tok, "contentinfo") { return A11yRole.ContentInfo, true, false; }
    if ascii_eq_ignore_case(tok, "complementary") { return A11yRole.Complementary, true, false; }
    if ascii_eq_ignore_case(tok, "region") { return A11yRole.Region, true, false; }
    if ascii_eq_ignore_case(tok, "article") { return A11yRole.Article, true, false; }
    if ascii_eq_ignore_case(tok, "form") { return A11yRole.Form, true, false; }
    if ascii_eq_ignore_case(tok, "textbox") { return A11yRole.Textbox, true, false; }
    if ascii_eq_ignore_case(tok, "searchbox") { return A11yRole.Searchbox, true, false; }
    if ascii_eq_ignore_case(tok, "checkbox") { return A11yRole.Checkbox, true, false; }
    if ascii_eq_ignore_case(tok, "radio") { return A11yRole.Radio, true, false; }
    if ascii_eq_ignore_case(tok, "combobox") { return A11yRole.Combobox, true, false; }
    if ascii_eq_ignore_case(tok, "listbox") { return A11yRole.Listbox, true, false; }
    if ascii_eq_ignore_case(tok, "option") { return A11yRole.Option, true, false; }
    if ascii_eq_ignore_case(tok, "menuitem") { return A11yRole.MenuItem, true, false; }
    if ascii_eq_ignore_case(tok, "tab") { return A11yRole.Tab, true, false; }
    if ascii_eq_ignore_case(tok, "switch") { return A11yRole.Switch, true, false; }
    if ascii_eq_ignore_case(tok, "slider") { return A11yRole.Slider, true, false; }
    if ascii_eq_ignore_case(tok, "spinbutton") { return A11yRole.Spinbutton, true, false; }
    if ascii_eq_ignore_case(tok, "img") { return A11yRole.Img, true, false; }
    if ascii_eq_ignore_case(tok, "list") { return A11yRole.List, true, false; }
    if ascii_eq_ignore_case(tok, "listitem") { return A11yRole.ListItem, true, false; }
    if ascii_eq_ignore_case(tok, "table") { return A11yRole.Table, true, false; }
    if ascii_eq_ignore_case(tok, "row") { return A11yRole.Row, true, false; }
    if ascii_eq_ignore_case(tok, "cell") || ascii_eq_ignore_case(tok, "gridcell") {
        return A11yRole.Cell, true, false;
    }
    if ascii_eq_ignore_case(tok, "columnheader") { return A11yRole.ColumnHeader, true, false; }
    if ascii_eq_ignore_case(tok, "paragraph") { return A11yRole.Paragraph, true, false; }
    if ascii_eq_ignore_case(tok, "blockquote") { return A11yRole.Blockquote, true, false; }
    if ascii_eq_ignore_case(tok, "dialog") || ascii_eq_ignore_case(tok, "alertdialog") {
        return A11yRole.Dialog, true, false;
    }
    if ascii_eq_ignore_case(tok, "group") { return A11yRole.Group, true, false; }
    if ascii_eq_ignore_case(tok, "generic") { return A11yRole.Generic, true, false; }
    return A11yRole.Generic, false, false;
}

// Walks a WAI-ARIA fallback role list (`role="foo button"`) and returns the
// first recognized role.
fn parse_explicit_aria_role(raw: const u8[:]) -> A11yRole, bool, bool {
    let n = raw.len;
    var i: i64 = 0;
    while i < n {
        while i < n && is_ascii_whitespace(raw[i]) { i += 1; }
        let start = i;
        while i < n && !is_ascii_whitespace(raw[i]) { i += 1; }
        if i > start {
            let role, ok, pres = match_aria_role_token(raw[start..i]);
            if ok { return role, true, pres; }
        }
    }
    return A11yRole.Generic, false, false;
}

fn a11y_input_role(doc: const Engine&, node_id: u32) -> A11yRole, bool {
    // Returns `(role, is_hidden_input)`.
    let tv, ok = semantic_attr(doc, node_id, ATTR_TYPE);
    if !ok || tv.len == 0 { return A11yRole.Textbox, false; }
    if ascii_eq_ignore_case(tv, "hidden") { return A11yRole.Generic, true; }
    if ascii_eq_ignore_case(tv, "checkbox") { return A11yRole.Checkbox, false; }
    if ascii_eq_ignore_case(tv, "radio") { return A11yRole.Radio, false; }
    if ascii_eq_ignore_case(tv, "search") { return A11yRole.Searchbox, false; }
    if ascii_eq_ignore_case(tv, "number") { return A11yRole.Spinbutton, false; }
    if ascii_eq_ignore_case(tv, "range") { return A11yRole.Slider, false; }
    if ascii_eq_ignore_case(tv, "submit") || ascii_eq_ignore_case(tv, "button")
        || ascii_eq_ignore_case(tv, "reset") || ascii_eq_ignore_case(tv, "image")
    {
        return A11yRole.Button, false;
    }
    return A11yRole.Textbox, false;
}

// Maps an HTML element to its implicit HTML-AAM role and heading level.
fn resolve_element_role(doc: const Engine&, node_id: u32, fallback: HtmlTag = HtmlTag.Unknown) -> A11yRole, u8, bool {
    // Returns `(role, level, is_pruned_element)`.
    let nd = doc.nodes[node_id];
    let tag = if nd.html_tag == HtmlTag.Unknown { fallback } else { nd.html_tag };
    if nd.ns == Namespace.Html && tag == HtmlTag.Input {
        let ir, is_hid = a11y_input_role(doc, node_id);
        if is_hid { return A11yRole.Generic, 0, true; }
        let rv, has_r = semantic_attr(doc, node_id, ATTR_ROLE);
        if has_r {
            let er, ok, pres = parse_explicit_aria_role(rv);
            if ok && !pres { return er, 0, false; }
        }
        return ir, 0, false;
    }

    let rv, has_r = semantic_attr(doc, node_id, ATTR_ROLE);
    if has_r {
        let er, ok, pres = parse_explicit_aria_role(rv);
        if ok {
            let _, href = semantic_attr(doc, node_id, ATTR_HREF);
            if pres && (tag == HtmlTag.Button || tag == HtmlTag.Textarea ||
                        (tag == HtmlTag.A && href)) {
                return resolve_native_semantic_role(doc, tag, node_id);
            }
            if pres { return A11yRole.Generic, 0, false; }
            var lvl: u8 = 0;
            if er == A11yRole.Heading {
                let lv, lok = semantic_attr(doc, node_id, ATTR_ARIA_LEVEL);
                if lok && lv.len == 1 && lv[0] >= '1' && lv[0] <= '6' {
                    lvl = lv[0] - '0';
                } else {
                    lvl = 2;
                }
            }
            return er, lvl, false;
        }
    }

    if nd.ns != Namespace.Html {
        if nd.ns == Namespace.Svg && node_tag_name(doc, node_id) == "svg"
            && (tb_has_attr(doc, node_id, ATTR_ARIA_LABEL)
                || tb_has_attr(doc, node_id, ATTR_ARIA_LABELLEDBY)
                || tb_has_attr(doc, node_id, ATTR_TITLE))
        {
            return A11yRole.Img, 0, false;
        }
        return A11yRole.Generic, 0, false;
    }

    return resolve_native_semantic_role(doc, tag, node_id);
}

// Maps parsed and host-created HTML elements using the donor HTML-AAM table.
fn resolve_native_semantic_role(doc: const Engine&, tag: HtmlTag, node_id: u32) -> A11yRole, u8, bool {
    if tag_is_heading(tag) {
        return A11yRole.Heading, tag_heading_level(tag), false;
    }
    match tag {
        A => {
            let _, href = semantic_attr(doc, node_id, ATTR_HREF);
            if href { return A11yRole.Link, 0, false; }
            return A11yRole.Generic, 0, false;
        },
        Button => { return A11yRole.Button, 0, false; },
        Nav => { return A11yRole.Navigation, 0, false; },
        Main => { return A11yRole.Main, 0, false; },
        Header => { return A11yRole.Banner, 0, false; },
        Footer => { return A11yRole.ContentInfo, 0, false; },
        Aside => { return A11yRole.Complementary, 0, false; },
        Article => { return A11yRole.Article, 0, false; },
        Section => {
            let _, label = semantic_attr(doc, node_id, ATTR_ARIA_LABEL);
            let _, labelledby = semantic_attr(doc, node_id, ATTR_ARIA_LABELLEDBY);
            if label || labelledby {
                return A11yRole.Region, 0, false;
            }
            return A11yRole.Generic, 0, false;
        },
        Form => { return A11yRole.Form, 0, false; },
        Textarea => { return A11yRole.Textbox, 0, false; },
        Select => { return A11yRole.Combobox, 0, false; },
        Option => { return A11yRole.Option, 0, false; },
        Summary => { return A11yRole.Summary, 0, false; },
        Img => { return A11yRole.Img, 0, false; },
        Ul, Ol, Dl => { return A11yRole.List, 0, false; },
        Li, Dt, Dd => { return A11yRole.ListItem, 0, false; },
        Pre => { return A11yRole.Code, 0, false; },
        Table => { return A11yRole.Table, 0, false; },
        Tr => { return A11yRole.Row, 0, false; },
        Th => { return A11yRole.ColumnHeader, 0, false; },
        Td => { return A11yRole.Cell, 0, false; },
        P => { return A11yRole.Paragraph, 0, false; },
        Blockquote => { return A11yRole.Blockquote, 0, false; },
        Dialog => { return A11yRole.Dialog, 0, false; },
        Details, Fieldset => { return A11yRole.Group, 0, false; },
        _ => { return A11yRole.Generic, 0, false; },
    }
}

// Lightweight inline `style` declaration scan for `display: none` or
// `visibility: hidden|collapse` (ignoring trailing `!important`).
fn style_declares_hidden(style_val: const u8[:]) -> bool {
    let n = style_val.len;
    var i: i64 = 0;
    while i < n {
        let start = i;
        while i < n && style_val[i] != ';' { i += 1; }
        let decl = style_val[start..i];
        if i < n { i += 1; }

        var colon: i64 = -1;
        for j in decl.len {
            if decl[j] == ':' {
                colon = j;
                break;
            }
        }
        if colon < 0 { continue; }
        let prop = css_trim_ws(decl[0..colon]);
        var val = css_trim_ws(decl[colon + 1..decl.len]);
        // Strip optional `!important`.
        for j in val.len {
            if val[j] == '!' {
                val = css_trim_ws(val[0..j]);
                break;
            }
        }
        if ascii_eq_ignore_case(prop, "display")
            && ascii_eq_ignore_case(val, "none")
        {
            return true;
        }
        if ascii_eq_ignore_case(prop, "visibility")
            && (ascii_eq_ignore_case(val, "hidden")
                || ascii_eq_ignore_case(val, "collapse"))
        {
            return true;
        }
    }
    return false;
}

fn parse_tabindex_attr(doc: const Engine&, node_id: u32) -> i32, bool {
    let raw, ok = semantic_attr(doc, node_id, ATTR_TABINDEX);
    guard ok else { return 0, false; }
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return 0, false; }
    var p:    i64 = 0;
    var sign: i32 = 1;
    if s[p] == '+' || s[p] == '-' {
        if s[p] == '-' { sign = -1; }
        p += 1;
    }
    let dstart = p;
    var acc: i64 = 0;
    while p < n && is_ascii_digit(s[p]) {
        if acc < 1000000 { acc = acc * 10 + (s[p] - '0'); }
        p += 1;
    }
    guard p > dstart && p == n else { return 0, false; }
    return (acc as! i32) * sign, true;
}

fn a11y_is_element_pruned(doc: const Engine&, node_id: u32) -> bool {
    let nd = doc.nodes[node_id];
    if nd.ns == Namespace.Html {
        match nd.html_tag {
            Script, Style, Template, Head, Meta, Link, Title => { return true; },
            Noscript => { return doc.scripting == ScriptingMode.Enabled; },
            _ => {},
        }
    }
    if tb_has_attr(doc, node_id, ATTR_HIDDEN) { return true; }
    let ah, ah_ok = get_attr(doc, node_id, ATTR_ARIA_HIDDEN);
    if ah_ok && ascii_eq_ignore_case(css_trim_ws(ah), "true") { return true; }
    let st, st_ok = get_attr(doc, node_id, ATTR_STYLE);
    if st_ok && style_declares_hidden(st) { return true; }
    return false;
}

fn a11y_is_element_pruned_styled(
    doc:     const Engine&,
    styles:  const StyleTree&,
    node_id: u32,
) -> bool {
    if styles.nodes.len == 0 {
        return a11y_is_element_pruned(doc, node_id);
    }
    let nd = doc.nodes[node_id];
    if nd.ns == Namespace.Html {
        match nd.html_tag {
            Script, Style, Template, Head, Meta, Link, Title => { return true; },
            Noscript => { return doc.scripting == ScriptingMode.Enabled; },
            _ => {},
        }
    }
    let ah, ah_ok = get_attr(doc, node_id, ATTR_ARIA_HIDDEN);
    if ah_ok && ascii_eq_ignore_case(css_trim_ws(ah), "true") { return true; }
    if node_id < styles.nodes.len && styles.nodes[node_id].display == CssDisplay.None {
        return true;
    }
    return false;
}

fn a11y_is_visibility_hidden(styles: const StyleTree&, node_id: u32) -> bool {
    return styles.nodes.len > 0
        && node_id < styles.nodes.len
        && styles.nodes[node_id].visibility != CssVisibility.Visible;
}
