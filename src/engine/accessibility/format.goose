// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Deterministic indented plain-text Accessibility Tree serializer for LLM agents.

import std;
import base.character_encoding.utf8;
import engine.css.tokenizer;
import base.limits;
import engine.document.types;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;
import engine.accessibility.roles;
import engine.accessibility.tree;

fn a11y_append_u32(out: u8[>..]&, val: u32) {
    if val == 0 {
        out.push('0');
        return;
    }
    var digits: u8[..16] = [];
    var v = val;
    while v > 0 {
        digits.push(('0' + (v % 10)) as! u8);
        v /= 10;
    }
    var i = digits.len - 1;
    while i >= 0 {
        out.push(digits[i]);
        i -= 1;
    }
}

fn a11y_append_quoted(out: u8[>..]&, s: const u8[:]) {
    out.push('"');
    for b in s {
        if b == '"' {
            out.append("\\\"");
        } else if b == '\\' {
            out.append("\\\\");
        } else if b == '\n' {
            out.append("\\n");
        } else if b == '\r' {
            out.append("\\r");
        } else if b == '\t' {
            out.append("\\t");
        } else {
            out.push(b);
        }
    }
    out.push('"');
}

fn a11y_append_rare_aria_attr(
    doc:       const Engine&,
    dom_node:  u32,
    attr_atom: u32,
    key_label: const u8[:],
    out:       u8[>..]&,
) {
    let raw, ok = get_attr(doc, dom_node, attr_atom);
    guard ok else { return; }
    let v = css_trim_ws(raw);
    guard v.len > 0 && !ascii_eq_ignore_case(v, "false") else { return; }
    out.push(' ');
    out.append(key_label);
    out.push('=');
    a11y_append_quoted(out, v);
}

struct FormatFrame {
    a11y_id: u32 = 0,
    depth:   u32 = 0,
}

fn a11y_push_format_children_rev(
    tree:   const A11yTree&,
    parent: u32,
    depth:  u32,
    stack:  FormatFrame[>..]&,
) {
    // Collect children into a small temporary range and reverse-push for pre-order DFS.
    let base = stack.len;
    var ch = tree.nodes[parent].first_child;
    while ch != NONE_U32 {
        stack.push(FormatFrame { a11y_id: ch, depth: depth });
        ch = tree.nodes[ch].next_sibling;
    }
    var lo = base;
    var hi = stack.len - 1;
    while lo < hi {
        let tmp = stack[lo];
        stack[lo] = stack[hi];
        stack[hi] = tmp;
        lo += 1;
        hi -= 1;
    }
}

// Formats `tree` into compact, deterministic 2-space indented lines for LLM agents.
fn format_a11y_tree(
    tree: const A11yTree&,
    doc:  const Engine&,
    out:  u8[>..]&,
) -> AnserError {
    guard tree.nodes.len > 0 else { return AnserError.Ok; }
    var stack: FormatFrame[>..] = [];
    stack.push(FormatFrame { a11y_id: 0, depth: 0 });

    while stack.len > 0 {
        let fr = stack[stack.len - 1];
        stack.pop();
        let nd = tree.nodes[fr.a11y_id];

        let d: i64 = fr.depth;
        for _ in d { out.append("  "); }
        out.append(a11y_role_name(nd.role));

        if nd.ref_id > 0 {
            out.append("[e");
            a11y_append_u32(out, nd.ref_id);
            out.push(']');
        }
        if nd.name_len > 0 {
            out.push(' ');
            a11y_append_quoted(out, a11y_str(tree, nd.name_start, nd.name_len));
        }
        if nd.level > 0 {
            out.append(" level=");
            a11y_append_u32(out, nd.level);
        }
        if nd.href_len > 0 {
            out.append(" href=");
            a11y_append_quoted(out, a11y_str(tree, nd.href_start, nd.href_len));
        }
        if nd.value_len > 0 {
            out.append(" value=");
            a11y_append_quoted(out, a11y_str(tree, nd.value_start, nd.value_len));
        }

        if (nd.flags & A11Y_FLAG_DISABLED) != 0 { out.append(" disabled"); }
        if (nd.flags & A11Y_FLAG_CHECKED) != 0 { out.append(" checked"); }
        if (nd.flags & A11Y_FLAG_CHECKED_MIXED) != 0 { out.append(" checked=mixed"); }
        if (nd.flags & A11Y_FLAG_SELECTED) != 0 { out.append(" selected"); }
        if (nd.flags & A11Y_FLAG_EXPANDED) != 0 { out.append(" expanded"); }
        if (nd.flags & A11Y_FLAG_COLLAPSED) != 0 { out.append(" collapsed"); }
        if (nd.flags & A11Y_FLAG_PRESSED) != 0 { out.append(" pressed"); }
        if (nd.flags & A11Y_FLAG_REQUIRED) != 0 { out.append(" required"); }
        if (nd.flags & A11Y_FLAG_READONLY) != 0 { out.append(" readonly"); }

        // Rare ARIA attributes fetched directly from `Engine` via `dom_node`.
        if nd.dom_node != NONE_U32 && nd.dom_node < doc.nodes.len
            && doc.nodes[nd.dom_node].kind == NODE_ELEMENT
        {
            a11y_append_rare_aria_attr(doc, nd.dom_node, ATTR_ARIA_CURRENT, "current", out);
            a11y_append_rare_aria_attr(doc, nd.dom_node, ATTR_ARIA_HASPOPUP, "haspopup", out);
            a11y_append_rare_aria_attr(doc, nd.dom_node, ATTR_ARIA_VALUENOW, "valuenow", out);
            a11y_append_rare_aria_attr(doc, nd.dom_node, ATTR_ARIA_VALUETEXT, "valuetext", out);
            a11y_append_rare_aria_attr(doc, nd.dom_node, ATTR_ARIA_LIVE, "live", out);
        }

        out.push('\n');
        a11y_push_format_children_rev(tree, fr.a11y_id, fr.depth + 1, stack);
    }
    return AnserError.Ok;
}
