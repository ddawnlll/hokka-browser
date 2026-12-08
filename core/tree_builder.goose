// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// WHATWG 13.2.6 HTML5 tree construction insertion modes, foreign content
// dispatch, and non-recursive `parse_html` driver.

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
import tb_state;

// Returns `(leading_ws_len)` of `s` for ASCII whitespace splitting.
fn leading_ws_len(s: const u8[:]) -> i64 {
    let n = s.len;
    var i: i64 = 0;
    while i < n && is_ascii_whitespace(s[i]) {
        i += 1;
    }
    return i;
}

fn tb_remaining_text(tb: const TreeBuilder&, tok: const Tokenizer&) -> const u8[:] {
    guard tb.char_offset >= 0 && tb.char_offset < tok.text_buf.len else { return ""; }
    return tok.text_buf[tb.char_offset..tok.text_buf.len];
}

// Comments and processing instructions share insertion-mode placement rules.
fn tb_is_comment_or_pi(kind: TokKind) -> bool {
    return kind == TokKind.Comment || kind == TokKind.ProcessingInstruction;
}

fn tb_enter_raw_element(
    tb:       TreeBuilder&,
    doc:      Engine&,
    tok:      Tokenizer&,
    raw_mode: TokState,
) -> TbStep, AnserError {
    let _, err = tb_insert_html_element_tok(tb, doc, tok);
    guard err == AnserError.Ok else { return TbStep.Stop, err; }
    set_tokenizer_state(tok, raw_mode);
    tb.orig_mode = tb.mode;
    tb.mode = InsertionMode.Text;
    return TbStep.Done, AnserError.Ok;
}

fn mode_initial(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        tb.char_offset += ws;
        if tb.char_offset >= tok.text_buf.len {
            return TbStep.Done, AnserError.Ok;
        }
    }
    if tb_is_comment_or_pi(tok.kind) {
        let err = tb_insert_comment_or_pi(tb, doc, tok, doc.doc_root);
        return TbStep.Done, err;
    }
    if tok.kind == TokKind.Doctype {
        let dt_id, err = create_doctype(doc, tok.name_buf[..], tok.pub_id_buf[..], tok.sys_id_buf[..]);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb_append_child(doc, doc.doc_root, dt_id);
        doc.quirks = tb_quirks_for_doctype(tok);
        tb.mode = InsertionMode.BeforeHtml;
        return TbStep.Done, AnserError.Ok;
    }
    doc.quirks = QuirksMode.Quirks;
    tb.mode = InsertionMode.BeforeHtml;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_before_html(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok, doc.doc_root);
    }
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        tb.char_offset += ws;
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tok.kind == TokKind.StartTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Html {
        let nid, err = tb_create_element_from_tok(doc, tok, Namespace.Html);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb_append_child(doc, doc.doc_root, nid);
        let perr = tb_push_open(tb, doc, nid);
        guard perr == AnserError.Ok else { return TbStep.Stop, perr; }
        tb.mode = InsertionMode.BeforeHead;
        return TbStep.Done, AnserError.Ok;
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t != HtmlTag.Head && t != HtmlTag.Body && t != HtmlTag.Html && t != HtmlTag.Br {
            return TbStep.Done, AnserError.Ok;
        }
    }
    let hid, err = create_element(doc, HtmlTag.Html, Namespace.Html);
    guard err == AnserError.Ok else { return TbStep.Stop, err; }
    tb_append_child(doc, doc.doc_root, hid);
    let perr = tb_push_open(tb, doc, hid);
    guard perr == AnserError.Ok else { return TbStep.Stop, perr; }
    tb.mode = InsertionMode.BeforeHead;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_before_head(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        tb.char_offset += ws;
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Head {
            let nid, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.head_element = nid;
            tb.mode = InsertionMode.InHead;
            return TbStep.Done, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t != HtmlTag.Head && t != HtmlTag.Body && t != HtmlTag.Html && t != HtmlTag.Br {
            return TbStep.Done, AnserError.Ok;
        }
    }
    let hid, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Head);
    guard err == AnserError.Ok else { return TbStep.Stop, err; }
    tb.head_element = hid;
    tb.mode = InsertionMode.InHead;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_in_head(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws > 0 {
            let err = tb_insert_text(tb, doc, rem[0..ws]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.char_offset += ws;
        }
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Base || t == HtmlTag.Basefont || t == HtmlTag.Bgsound
            || t == HtmlTag.Link || t == HtmlTag.Meta
        {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            let _ = tb_pop_open(tb);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Title { return tb_enter_raw_element(tb, doc, tok, TokState.RcData); }
        if t == HtmlTag.Noframes || t == HtmlTag.Style {
            return tb_enter_raw_element(tb, doc, tok, TokState.RawText);
        }
        if t == HtmlTag.Noscript {
            if tb.scripting == ScriptingMode.Enabled {
                return tb_enter_raw_element(tb, doc, tok, TokState.RawText);
            }
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.mode = InsertionMode.InHeadNoscript;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Script {
            return tb_enter_raw_element(tb, doc, tok, TokState.ScriptData);
        }
        if t == HtmlTag.Template {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb_push_afe_marker(tb);
            tb.frameset_ok = false;
            tb.mode = InsertionMode.InTemplate;
            tb.template_modes.push(InsertionMode.InTemplate);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Head { return TbStep.Done, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Head {
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.AfterHead;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Template {
            if !tb_has_open_tag(tb, doc, HtmlTag.Template) { return TbStep.Done, AnserError.Ok; }
            tb_generate_implied_end_tags_thoroughly(tb, doc);
            tb_pop_until_tag(tb, doc, HtmlTag.Template);
            tb_clear_afe_to_marker(tb);
            if tb.template_modes.len > 0 { tb.template_modes.pop(); }
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Done, AnserError.Ok;
        }
        if t != HtmlTag.Body && t != HtmlTag.Html && t != HtmlTag.Br {
            return TbStep.Done, AnserError.Ok;
        }
    }
    let _ = tb_pop_open(tb);
    tb.mode = InsertionMode.AfterHead;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_in_head_noscript(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tb_is_comment_or_pi(tok.kind) { return TbStep.DelegateHead, AnserError.Ok; }
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws > 0 {
            let err = tb_insert_text(tb, doc, rem[0..ws]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.char_offset += ws;
        }
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Basefont || t == HtmlTag.Bgsound || t == HtmlTag.Link
            || t == HtmlTag.Meta || t == HtmlTag.Noframes || t == HtmlTag.Style
        {
            return TbStep.DelegateHead, AnserError.Ok;
        }
        if t == HtmlTag.Head || t == HtmlTag.Noscript { return TbStep.Done, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Noscript {
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InHead;
            return TbStep.Done, AnserError.Ok;
        }
        if t != HtmlTag.Br { return TbStep.Done, AnserError.Ok; }
    }
    let _ = tb_pop_open(tb);
    tb.mode = InsertionMode.InHead;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_after_head(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws > 0 {
            let err = tb_insert_text(tb, doc, rem[0..ws]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.char_offset += ws;
        }
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Body {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.frameset_ok = false;
            tb.mode = InsertionMode.InBody;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Frameset {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.mode = InsertionMode.InFrameset;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Base || t == HtmlTag.Basefont || t == HtmlTag.Bgsound || t == HtmlTag.Link
            || t == HtmlTag.Meta || t == HtmlTag.Noframes || t == HtmlTag.Script
            || t == HtmlTag.Style || t == HtmlTag.Template || t == HtmlTag.Title
        {
            if tb.head_element != NONE_U32 {
                let perr = tb_push_open(tb, doc, tb.head_element);
                guard perr == AnserError.Ok else { return TbStep.Stop, perr; }
            }
            let step, err = mode_in_head(tb, doc, tok);
            if tb.head_element != NONE_U32 {
                let hi = tb_open_index(tb, tb.head_element);
                if hi >= 0 { tb_remove_open_at(tb, hi); }
            }
            return step, err;
        }
        if t == HtmlTag.Head { return TbStep.Done, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
        if t != HtmlTag.Body && t != HtmlTag.Html && t != HtmlTag.Br {
            return TbStep.Done, AnserError.Ok;
        }
    }
    let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Body);
    guard err == AnserError.Ok else { return TbStep.Stop, err; }
    tb.mode = InsertionMode.InBody;
    return TbStep.Reprocess, AnserError.Ok;
}

fn tb_insert_body_chars(tb: TreeBuilder&, doc: Engine&, text: const u8[:]) -> AnserError {
    // Strip NUL bytes per WHATWG 13.2.6.4.7; update `frameset_ok` on non-whitespace.
    var has_nul = false;
    var has_non_ws = false;
    for b in text {
        if b == 0 {
            has_nul = true;
        } else if !is_ascii_whitespace(b) {
            has_non_ws = true;
        }
    }
    let rerr = tb_reconstruct_afe(tb, doc);
    guard rerr == AnserError.Ok else { return rerr; }
    if has_non_ws {
        tb.frameset_ok = false;
    }
    if !has_nul {
        return tb_insert_text(tb, doc, text);
    }
    var seg_start: i64 = 0;
    for i in text.len {
        if text[i] == 0 {
            if i > seg_start {
                let err = tb_insert_text(tb, doc, text[seg_start..i]);
                guard err == AnserError.Ok else { return err; }
            }
            seg_start = i + 1;
        }
    }
    if seg_start < text.len {
        return tb_insert_text(tb, doc, text[seg_start..text.len]);
    }
    return AnserError.Ok;
}

fn mode_in_body_start_tag_block(
    tb:  TreeBuilder&,
    doc: Engine&,
    tok: Tokenizer&,
    t:   HtmlTag,
) -> TbStep, AnserError, bool {
    if t == HtmlTag.Html {
        if tb.open_elements.len > 0 && !tb_has_open_tag(tb, doc, HtmlTag.Template) {
            return TbStep.Done, tb_copy_missing_attrs_from_tok(doc, tb.open_elements[0], tok), true;
        }
        return TbStep.Done, AnserError.Ok, true;
    }
    if t == HtmlTag.Base || t == HtmlTag.Basefont || t == HtmlTag.Bgsound || t == HtmlTag.Link
        || t == HtmlTag.Meta || t == HtmlTag.Noframes || t == HtmlTag.Script || t == HtmlTag.Style
        || t == HtmlTag.Template || t == HtmlTag.Title
    {
        return TbStep.DelegateHead, AnserError.Ok, true;
    }
    if t == HtmlTag.Body {
        if tb.open_elements.len >= 2 && tb_is_html_tag(doc, tb.open_elements[1], HtmlTag.Body)
            && !tb_has_open_tag(tb, doc, HtmlTag.Template)
        {
            tb.frameset_ok = false;
            return TbStep.Done, tb_copy_missing_attrs_from_tok(doc, tb.open_elements[1], tok), true;
        }
        return TbStep.Done, AnserError.Ok, true;
    }
    if t == HtmlTag.Frameset {
        if !tb.frameset_ok || tb.open_elements.len < 2
            || !tb_is_html_tag(doc, tb.open_elements[1], HtmlTag.Body)
        {
            return TbStep.Done, AnserError.Ok, true;
        }
        tb_remove_node(doc, tb.open_elements[1]);
        while tb.open_elements.len > 1 { let _ = tb_pop_open(tb); }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err, true; }
        tb.mode = InsertionMode.InFrameset;
        return TbStep.Done, AnserError.Ok, true;
    }
    if t == HtmlTag.Address || t == HtmlTag.Article || t == HtmlTag.Aside || t == HtmlTag.Blockquote
        || t == HtmlTag.Center || t == HtmlTag.Details || t == HtmlTag.Dialog || t == HtmlTag.Dir
        || t == HtmlTag.Div || t == HtmlTag.Dl || t == HtmlTag.Fieldset || t == HtmlTag.Figcaption
        || t == HtmlTag.Figure || t == HtmlTag.Footer || t == HtmlTag.Header || t == HtmlTag.Hgroup
        || t == HtmlTag.Main || t == HtmlTag.Menu || t == HtmlTag.Nav || t == HtmlTag.Ol
        || t == HtmlTag.P || t == HtmlTag.Search || t == HtmlTag.Section || t == HtmlTag.Summary
        || t == HtmlTag.Ul
    {
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err, true;
    }
    if tag_is_heading(t) {
        tb_close_p_if_in_button_scope(tb, doc);
        let cur = tb_current_node(tb);
        if cur != NONE_U32 && doc.nodes[cur].ns == Namespace.Html
            && tag_is_heading(doc.nodes[cur].html_tag)
        {
            let _ = tb_pop_open(tb);
        }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err, true;
    }
    if t == HtmlTag.Pre || t == HtmlTag.Listing {
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        tb.skip_next_lf = true;
        tb.frameset_ok = false;
        return TbStep.Done, err, true;
    }
    if t == HtmlTag.Form {
        let in_tmpl = tb_has_open_tag(tb, doc, HtmlTag.Template);
        if tb.form_element != NONE_U32 && !in_tmpl {
            return TbStep.Done, AnserError.Ok, true;
        }
        tb_close_p_if_in_button_scope(tb, doc);
        let nid, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err, true; }
        if !in_tmpl { tb.form_element = nid; }
        return TbStep.Done, AnserError.Ok, true;
    }
    if t == HtmlTag.Li {
        tb.frameset_ok = false;
        var i = tb.open_elements.len - 1;
        while i >= 0 {
            let nid = tb.open_elements[i];
            if tb_is_html_tag(doc, nid, HtmlTag.Li) {
                tb_generate_implied_end_tags(tb, doc, HtmlTag.Li);
                tb_pop_until_tag(tb, doc, HtmlTag.Li);
                break;
            }
            if doc.nodes[nid].ns == Namespace.Html && tag_is_special(doc.nodes[nid].html_tag)
                && doc.nodes[nid].html_tag != HtmlTag.Address && doc.nodes[nid].html_tag != HtmlTag.Div
                && doc.nodes[nid].html_tag != HtmlTag.P
            {
                break;
            }
            i -= 1;
        }
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err, true;
    }
    if t == HtmlTag.Dd || t == HtmlTag.Dt {
        tb.frameset_ok = false;
        var i = tb.open_elements.len - 1;
        while i >= 0 {
            let nid = tb.open_elements[i];
            if tb_is_html_tag(doc, nid, HtmlTag.Dd) {
                tb_generate_implied_end_tags(tb, doc, HtmlTag.Dd);
                tb_pop_until_tag(tb, doc, HtmlTag.Dd);
                break;
            }
            if tb_is_html_tag(doc, nid, HtmlTag.Dt) {
                tb_generate_implied_end_tags(tb, doc, HtmlTag.Dt);
                tb_pop_until_tag(tb, doc, HtmlTag.Dt);
                break;
            }
            if doc.nodes[nid].ns == Namespace.Html && tag_is_special(doc.nodes[nid].html_tag)
                && doc.nodes[nid].html_tag != HtmlTag.Address && doc.nodes[nid].html_tag != HtmlTag.Div
                && doc.nodes[nid].html_tag != HtmlTag.P
            {
                break;
            }
            i -= 1;
        }
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err, true;
    }
    return TbStep.Done, AnserError.Ok, false;
}

fn mode_in_body_start_tag_inline(
    tb:  TreeBuilder&,
    doc: Engine&,
    tok: Tokenizer&,
    t:   HtmlTag,
) -> TbStep, AnserError {
    if t == HtmlTag.Plaintext {
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        set_tokenizer_state(tok, TokState.Plaintext);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Button {
        if tb_in_scope_tag(tb, doc, HtmlTag.Button, ScopeKind.Default) {
            tb_generate_implied_end_tags(tb, doc);
            tb_pop_until_tag(tb, doc, HtmlTag.Button);
        }
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        tb.frameset_ok = false;
        return TbStep.Done, err;
    }
    if t == HtmlTag.A {
        let prev_a = tb_find_afe_by_tag(tb, doc, HtmlTag.A);
        if prev_a >= 0 {
            let prev_id = tb.active_formatting[prev_a].node_id;
            let aerr = tb_run_adoption_agency(tb, doc, HtmlTag.A);
            guard aerr == AnserError.Ok else { return TbStep.Stop, aerr; }
            let still_afe = tb_find_afe_by_node(tb, prev_id);
            if still_afe >= 0 { tb_remove_afe_at(tb, still_afe); }
            let still_open = tb_open_index(tb, prev_id);
            if still_open >= 0 { tb_remove_open_at(tb, still_open); }
        }
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let nid, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb_push_afe(tb, doc, nid);
        return TbStep.Done, AnserError.Ok;
    }
    if tag_is_formatting(t) && t != HtmlTag.A {
        if t == HtmlTag.Nobr && tb_in_scope_tag(tb, doc, HtmlTag.Nobr, ScopeKind.Default) {
            let aerr = tb_run_adoption_agency(tb, doc, HtmlTag.Nobr);
            guard aerr == AnserError.Ok else { return TbStep.Stop, aerr; }
        }
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let nid, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb_push_afe(tb, doc, nid);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Applet || t == HtmlTag.Marquee || t == HtmlTag.Object {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb_push_afe_marker(tb);
        tb.frameset_ok = false;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Table {
        if doc.quirks != QuirksMode.Quirks {
            tb_close_p_if_in_button_scope(tb, doc);
        }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb.frameset_ok = false;
        tb.mode = InsertionMode.InTable;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Unknown && tok.name_buf[..] == "image" {
        tok.name_buf.clear();
        tok.name_buf.append("img");
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        let _ = tb_pop_open(tb);
        tb.frameset_ok = false;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Area || t == HtmlTag.Br || t == HtmlTag.Embed || t == HtmlTag.Img
        || t == HtmlTag.Keygen || t == HtmlTag.Wbr || t == HtmlTag.Input
    {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let nid, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        let _ = tb_pop_open(tb);
        if t == HtmlTag.Input {
            let tv, ok = get_attr(doc, nid, ATTR_TYPE);
            if !(ok && ascii_eq_ignore_case(tv, "hidden")) {
                tb.frameset_ok = false;
            }
        } else {
            tb.frameset_ok = false;
        }
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Param || t == HtmlTag.Source || t == HtmlTag.Track {
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        let _ = tb_pop_open(tb);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Hr {
        tb_close_p_if_in_button_scope(tb, doc);
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        let _ = tb_pop_open(tb);
        tb.frameset_ok = false;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Textarea {
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb.skip_next_lf = true;
        set_tokenizer_state(tok, TokState.RcData);
        tb.orig_mode = tb.mode;
        tb.frameset_ok = false;
        tb.mode = InsertionMode.Text;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Xmp {
        tb_close_p_if_in_button_scope(tb, doc);
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        tb.frameset_ok = false;
        return tb_enter_raw_element(tb, doc, tok, TokState.RawText);
    }
    if t == HtmlTag.Iframe || t == HtmlTag.Noembed
        || (t == HtmlTag.Noscript && tb.scripting == ScriptingMode.Enabled)
    {
        if t == HtmlTag.Iframe { tb.frameset_ok = false; }
        return tb_enter_raw_element(tb, doc, tok, TokState.RawText);
    }
    if t == HtmlTag.Select {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        tb.frameset_ok = false;
        if tb.mode == InsertionMode.InTable || tb.mode == InsertionMode.InCaption
            || tb.mode == InsertionMode.InTableBody || tb.mode == InsertionMode.InRow
            || tb.mode == InsertionMode.InCell
        {
            tb.mode = InsertionMode.InSelectInTable;
        } else {
            tb.mode = InsertionMode.InSelect;
        }
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Optgroup || t == HtmlTag.Option {
        if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) {
            let _ = tb_pop_open(tb);
        }
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Rb || t == HtmlTag.Rtc {
        if tb_in_scope_tag(tb, doc, HtmlTag.Ruby, ScopeKind.Default) {
            tb_generate_implied_end_tags(tb, doc);
        }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Rp || t == HtmlTag.Rt {
        if tb_in_scope_tag(tb, doc, HtmlTag.Ruby, ScopeKind.Default) {
            tb_generate_implied_end_tags(tb, doc, HtmlTag.Rtc);
        }
        let _, err = tb_insert_html_element_tok(tb, doc, tok);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Math {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_foreign_element_tok(tb, doc, tok, Namespace.MathMl);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Svg {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_foreign_element_tok(tb, doc, tok, Namespace.Svg);
        return TbStep.Done, err;
    }
    if t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup || t == HtmlTag.Frame
        || t == HtmlTag.Head || t == HtmlTag.Tbody || t == HtmlTag.Td || t == HtmlTag.Tfoot
        || t == HtmlTag.Th || t == HtmlTag.Thead || t == HtmlTag.Tr
    {
        return TbStep.Done, AnserError.Ok;
    }
    let rerr = tb_reconstruct_afe(tb, doc);
    guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
    let _, err = tb_insert_html_element_tok(tb, doc, tok);
    return TbStep.Done, err;
}

fn mode_in_body_end_tag(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    let raw = tok.name_buf[..];
    let t = lookup_html_tag(raw);
    if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
    if t == HtmlTag.Body {
        if !tb_in_scope_tag(tb, doc, HtmlTag.Body, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb.mode = InsertionMode.AfterBody;
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Html {
        if !tb_in_scope_tag(tb, doc, HtmlTag.Body, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb.mode = InsertionMode.AfterBody;
        return TbStep.Reprocess, AnserError.Ok;
    }
    if t == HtmlTag.Address || t == HtmlTag.Article || t == HtmlTag.Aside || t == HtmlTag.Blockquote
        || t == HtmlTag.Button || t == HtmlTag.Center || t == HtmlTag.Details || t == HtmlTag.Dialog
        || t == HtmlTag.Dir || t == HtmlTag.Div || t == HtmlTag.Dl || t == HtmlTag.Fieldset
        || t == HtmlTag.Figcaption || t == HtmlTag.Figure || t == HtmlTag.Footer
        || t == HtmlTag.Header || t == HtmlTag.Hgroup || t == HtmlTag.Listing || t == HtmlTag.Main
        || t == HtmlTag.Menu || t == HtmlTag.Nav || t == HtmlTag.Ol || t == HtmlTag.Pre
        || t == HtmlTag.Search || t == HtmlTag.Section || t == HtmlTag.Summary || t == HtmlTag.Ul
    {
        if !tb_in_scope_tag(tb, doc, t, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_generate_implied_end_tags(tb, doc);
        tb_pop_until_tag(tb, doc, t);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Form {
        if !tb_has_open_tag(tb, doc, HtmlTag.Template) {
            let f = tb.form_element;
            tb.form_element = NONE_U32;
            if f == NONE_U32 || !tb_in_scope_node(tb, doc, f) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_generate_implied_end_tags(tb, doc);
            let fi = tb_open_index(tb, f);
            if fi >= 0 { tb_remove_open_at(tb, fi); }
            return TbStep.Done, AnserError.Ok;
        }
        if !tb_in_scope_tag(tb, doc, HtmlTag.Form, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_generate_implied_end_tags(tb, doc);
        tb_pop_until_tag(tb, doc, HtmlTag.Form);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.P {
        if !tb_in_scope_tag(tb, doc, HtmlTag.P, ScopeKind.Button) {
            let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.P);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
        }
        tb_generate_implied_end_tags(tb, doc, HtmlTag.P);
        tb_pop_until_tag(tb, doc, HtmlTag.P);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Li {
        if !tb_in_scope_tag(tb, doc, HtmlTag.Li, ScopeKind.ListItem) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_generate_implied_end_tags(tb, doc, HtmlTag.Li);
        tb_pop_until_tag(tb, doc, HtmlTag.Li);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Dd || t == HtmlTag.Dt {
        if !tb_in_scope_tag(tb, doc, t, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_generate_implied_end_tags(tb, doc, t);
        tb_pop_until_tag(tb, doc, t);
        return TbStep.Done, AnserError.Ok;
    }
    if tag_is_heading(t) {
        if !tb_in_scope_heading(tb, doc) { return TbStep.Done, AnserError.Ok; }
        tb_generate_implied_end_tags(tb, doc);
        while tb.open_elements.len > 0 {
            let p = tb_pop_open(tb);
            if doc.nodes[p].ns == Namespace.Html && tag_is_heading(doc.nodes[p].html_tag) {
                break;
            }
        }
        return TbStep.Done, AnserError.Ok;
    }
    if tag_is_formatting(t) {
        return TbStep.Done, tb_run_adoption_agency(tb, doc, t);
    }
    if t == HtmlTag.Applet || t == HtmlTag.Marquee || t == HtmlTag.Object {
        if !tb_in_scope_tag(tb, doc, t, ScopeKind.Default) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_generate_implied_end_tags(tb, doc);
        tb_pop_until_tag(tb, doc, t);
        tb_clear_afe_to_marker(tb);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Br {
        let rerr = tb_reconstruct_afe(tb, doc);
        guard rerr == AnserError.Ok else { return TbStep.Stop, rerr; }
        let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Br);
        guard err == AnserError.Ok else { return TbStep.Stop, err; }
        let _ = tb_pop_open(tb);
        tb.frameset_ok = false;
        return TbStep.Done, AnserError.Ok;
    }
    // Any other end tag.
    var idx = tb.open_elements.len - 1;
    while idx >= 0 {
        let nid = tb.open_elements[idx];
        let nd = doc.nodes[nid];
        if nd.ns == Namespace.Html && node_tag_name(doc, nid) == raw {
            tb_generate_implied_end_tags(tb, doc, t);
            while tb.open_elements.len > idx {
                let _ = tb_pop_open(tb);
            }
            return TbStep.Done, AnserError.Ok;
        }
        if nd.ns == Namespace.Html && tag_is_special(nd.html_tag) {
            return TbStep.Done, AnserError.Ok;
        }
        idx -= 1;
    }
    return TbStep.Done, AnserError.Ok;
}

fn mode_in_body(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        if rem.len > 0 {
            let err = tb_insert_body_chars(tb, doc, rem);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
        }
        tb.char_offset = tok.text_buf.len;
        return TbStep.Done, AnserError.Ok;
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.Eof {
        if tb.template_modes.len > 0 {
            return mode_in_template(tb, doc, tok);
        }
        return TbStep.Stop, AnserError.Ok;
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        let st, err, handled = mode_in_body_start_tag_block(tb, doc, tok, t);
        if handled { return st, err; }
        return mode_in_body_start_tag_inline(tb, doc, tok, t);
    }
    return mode_in_body_end_tag(tb, doc, tok);
}

fn mode_text(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let err = tb_insert_text(tb, doc, rem);
        tb.char_offset = tok.text_buf.len;
        return TbStep.Done, err;
    }
    if tok.kind == TokKind.Eof {
        let _ = tb_pop_open(tb);
        tb.mode = tb.orig_mode;
        return TbStep.Reprocess, AnserError.Ok;
    }
    if tok.kind == TokKind.EndTag {
        let _ = tb_pop_open(tb);
        tb.mode = tb.orig_mode;
        return TbStep.Done, AnserError.Ok;
    }
    return TbStep.Done, AnserError.Ok;
}

fn tb_clear_stack_back_to_table_context(tb: TreeBuilder&, doc: const Engine&) {
    while tb.open_elements.len > 0 {
        let cur = tb_current_node(tb);
        if tb_is_html_tag(doc, cur, HtmlTag.Table) || tb_is_html_tag(doc, cur, HtmlTag.Template)
            || tb_is_html_tag(doc, cur, HtmlTag.Html)
        {
            return;
        }
        let _ = tb_pop_open(tb);
    }
}

fn tb_clear_stack_back_to_table_body_context(tb: TreeBuilder&, doc: const Engine&) {
    while tb.open_elements.len > 0 {
        let cur = tb_current_node(tb);
        if tb_is_html_tag(doc, cur, HtmlTag.Tbody) || tb_is_html_tag(doc, cur, HtmlTag.Tfoot)
            || tb_is_html_tag(doc, cur, HtmlTag.Thead) || tb_is_html_tag(doc, cur, HtmlTag.Template)
            || tb_is_html_tag(doc, cur, HtmlTag.Html)
        {
            return;
        }
        let _ = tb_pop_open(tb);
    }
}

fn tb_clear_stack_back_to_table_row_context(tb: TreeBuilder&, doc: const Engine&) {
    while tb.open_elements.len > 0 {
        let cur = tb_current_node(tb);
        if tb_is_html_tag(doc, cur, HtmlTag.Tr) || tb_is_html_tag(doc, cur, HtmlTag.Template)
            || tb_is_html_tag(doc, cur, HtmlTag.Html)
        {
            return;
        }
        let _ = tb_pop_open(tb);
    }
}

fn mode_in_table(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character && tb_is_table_foster_target(doc, tb_current_node(tb)) {
        if tb.pending_table_chars.len > 0 { tb.pending_table_chars.clear(); }
        tb.orig_mode = tb.mode;
        tb.mode = InsertionMode.InTableText;
        return TbStep.Reprocess, AnserError.Ok;
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.Eof { return TbStep.DelegateBody, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Caption {
            tb_clear_stack_back_to_table_context(tb, doc);
            tb_push_afe_marker(tb);
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            tb.mode = InsertionMode.InCaption;
            return TbStep.Done, err;
        }
        if t == HtmlTag.Colgroup {
            tb_clear_stack_back_to_table_context(tb, doc);
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            tb.mode = InsertionMode.InColumnGroup;
            return TbStep.Done, err;
        }
        if t == HtmlTag.Col {
            tb_clear_stack_back_to_table_context(tb, doc);
            let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Colgroup);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.mode = InsertionMode.InColumnGroup;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Tbody || t == HtmlTag.Tfoot || t == HtmlTag.Thead {
            tb_clear_stack_back_to_table_context(tb, doc);
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Done, err;
        }
        if t == HtmlTag.Td || t == HtmlTag.Th || t == HtmlTag.Tr {
            tb_clear_stack_back_to_table_context(tb, doc);
            let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Tbody);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Table {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Table, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_pop_until_tag(tb, doc, HtmlTag.Table);
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Style || t == HtmlTag.Script || t == HtmlTag.Template {
            return TbStep.DelegateHead, AnserError.Ok;
        }
        if t == HtmlTag.Input {
            let tv, ok = tok_find_attr_val(tok, "type");
            if ok && ascii_eq_ignore_case(tv, "hidden") {
                let nid, err = tb_create_element_from_tok(doc, tok, Namespace.Html);
                guard err == AnserError.Ok else { return TbStep.Stop, err; }
                let loc = tb_insert_loc(tb, doc);
                tb_insert_node_at(doc, loc, nid);
                return TbStep.Done, AnserError.Ok;
            }
            // Fall through to foster parenting via InBody (zero orphan allocation).
        }
        if t == HtmlTag.Form {
            if tb.form_element != NONE_U32 || tb_has_open_tag(tb, doc, HtmlTag.Template) {
                return TbStep.Done, AnserError.Ok;
            }
            let nid, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.form_element = nid;
            let _ = tb_pop_open(tb);
            return TbStep.Done, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Table {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Table, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_pop_until_tag(tb, doc, HtmlTag.Table);
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Body || t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup
            || t == HtmlTag.Html || t == HtmlTag.Tbody || t == HtmlTag.Td || t == HtmlTag.Tfoot
            || t == HtmlTag.Th || t == HtmlTag.Thead || t == HtmlTag.Tr
        {
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
    }
    // Anything else: process in InBody with foster parenting enabled.
    tb.foster_parenting = true;
    var st, err = mode_in_body(tb, doc, tok);
    if st == TbStep.DelegateHead && err == AnserError.Ok {
        let hs, herr = mode_in_head(tb, doc, tok);
        st = hs;
        err = herr;
    }
    tb.foster_parenting = false;
    return st, err;
}

fn mode_in_table_text(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        for b in rem {
            if b != 0 {
                tb.pending_table_chars.push(b);
            }
        }
        tb.char_offset = tok.text_buf.len;
        return TbStep.Done, AnserError.Ok;
    }
    var has_non_ws = false;
    for b in tb.pending_table_chars[..] {
        if !is_ascii_whitespace(b) {
            has_non_ws = true;
            break;
        }
    }
    if tb.pending_table_chars.len > 0 {
        if has_non_ws {
            tb.foster_parenting = true;
            let err = tb_insert_body_chars(tb, doc, tb.pending_table_chars[..]);
            tb.foster_parenting = false;
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
        } else {
            let err = tb_insert_text(tb, doc, tb.pending_table_chars[..]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
        }
        tb.pending_table_chars.clear();
    }
    tb.mode = tb.orig_mode;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_in_caption(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Caption {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Caption, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_generate_implied_end_tags(tb, doc);
            tb_pop_until_tag(tb, doc, HtmlTag.Caption);
            tb_clear_afe_to_marker(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Table {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Caption, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_generate_implied_end_tags(tb, doc);
            tb_pop_until_tag(tb, doc, HtmlTag.Caption);
            tb_clear_afe_to_marker(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Body || t == HtmlTag.Col || t == HtmlTag.Colgroup || t == HtmlTag.Html
            || t == HtmlTag.Tbody || t == HtmlTag.Td || t == HtmlTag.Tfoot || t == HtmlTag.Th
            || t == HtmlTag.Thead || t == HtmlTag.Tr
        {
            return TbStep.Done, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup || t == HtmlTag.Tbody
            || t == HtmlTag.Td || t == HtmlTag.Tfoot || t == HtmlTag.Th || t == HtmlTag.Thead
            || t == HtmlTag.Tr
        {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Caption, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_generate_implied_end_tags(tb, doc);
            tb_pop_until_tag(tb, doc, HtmlTag.Caption);
            tb_clear_afe_to_marker(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    return TbStep.DelegateBody, AnserError.Ok;
}

fn mode_in_colgroup(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws > 0 {
            let err = tb_insert_text(tb, doc, rem[0..ws]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.char_offset += ws;
        }
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.Eof { return TbStep.DelegateBody, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Col {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            let _ = tb_pop_open(tb);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Colgroup {
            if !tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Colgroup) {
                return TbStep.Done, AnserError.Ok;
            }
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Col { return TbStep.Done, AnserError.Ok; }
        if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
    }
    if !tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Colgroup) {
        return TbStep.Done, AnserError.Ok;
    }
    let _ = tb_pop_open(tb);
    tb.mode = InsertionMode.InTable;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_in_table_body(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Tr {
            tb_clear_stack_back_to_table_body_context(tb, doc);
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            tb.mode = InsertionMode.InRow;
            return TbStep.Done, err;
        }
        if t == HtmlTag.Th || t == HtmlTag.Td {
            tb_clear_stack_back_to_table_body_context(tb, doc);
            let _, err = tb_insert_html_element_tag(tb, doc, HtmlTag.Tr);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.mode = InsertionMode.InRow;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup
            || t == HtmlTag.Tbody || t == HtmlTag.Tfoot || t == HtmlTag.Thead
        {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Tbody, ScopeKind.Table)
                && !tb_in_scope_tag(tb, doc, HtmlTag.Thead, ScopeKind.Table)
                && !tb_in_scope_tag(tb, doc, HtmlTag.Tfoot, ScopeKind.Table)
            {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_body_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Tbody || t == HtmlTag.Tfoot || t == HtmlTag.Thead {
            if !tb_in_scope_tag(tb, doc, t, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_body_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Table {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Tbody, ScopeKind.Table)
                && !tb_in_scope_tag(tb, doc, HtmlTag.Thead, ScopeKind.Table)
                && !tb_in_scope_tag(tb, doc, HtmlTag.Tfoot, ScopeKind.Table)
            {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_body_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTable;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Body || t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup
            || t == HtmlTag.Html || t == HtmlTag.Td || t == HtmlTag.Th || t == HtmlTag.Tr
        {
            return TbStep.Done, AnserError.Ok;
        }
    }
    return TbStep.DelegateTable, AnserError.Ok;
}

fn mode_in_row(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Th || t == HtmlTag.Td {
            tb_clear_stack_back_to_table_row_context(tb, doc);
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            tb.mode = InsertionMode.InCell;
            tb_push_afe_marker(tb);
            return TbStep.Done, err;
        }
        if t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup || t == HtmlTag.Tbody
            || t == HtmlTag.Tfoot || t == HtmlTag.Thead || t == HtmlTag.Tr
        {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Tr, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_row_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Tr {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Tr, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_row_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Table {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Tr, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_row_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Tbody || t == HtmlTag.Tfoot || t == HtmlTag.Thead {
            if !tb_in_scope_tag(tb, doc, t, ScopeKind.Table)
                || !tb_in_scope_tag(tb, doc, HtmlTag.Tr, ScopeKind.Table)
            {
                return TbStep.Done, AnserError.Ok;
            }
            tb_clear_stack_back_to_table_row_context(tb, doc);
            let _ = tb_pop_open(tb);
            tb.mode = InsertionMode.InTableBody;
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Body || t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup
            || t == HtmlTag.Html || t == HtmlTag.Td || t == HtmlTag.Th
        {
            return TbStep.Done, AnserError.Ok;
        }
    }
    return TbStep.DelegateTable, AnserError.Ok;
}

fn tb_close_cell(tb: TreeBuilder&, doc: const Engine&) {
    tb_generate_implied_end_tags(tb, doc);
    while tb.open_elements.len > 0 {
        let p = tb_pop_open(tb);
        if tb_is_html_tag(doc, p, HtmlTag.Td) || tb_is_html_tag(doc, p, HtmlTag.Th) {
            break;
        }
    }
    tb_clear_afe_to_marker(tb);
    tb.mode = InsertionMode.InRow;
}

fn mode_in_cell(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Td || t == HtmlTag.Th {
            if !tb_in_scope_tag(tb, doc, t, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_generate_implied_end_tags(tb, doc);
            tb_pop_until_tag(tb, doc, t);
            tb_clear_afe_to_marker(tb);
            tb.mode = InsertionMode.InRow;
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Body || t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup
            || t == HtmlTag.Html
        {
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Table || t == HtmlTag.Tbody || t == HtmlTag.Tfoot || t == HtmlTag.Thead
            || t == HtmlTag.Tr
        {
            if !tb_in_scope_tag(tb, doc, t, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_close_cell(tb, doc);
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Caption || t == HtmlTag.Col || t == HtmlTag.Colgroup || t == HtmlTag.Tbody
            || t == HtmlTag.Td || t == HtmlTag.Tfoot || t == HtmlTag.Th || t == HtmlTag.Thead
            || t == HtmlTag.Tr
        {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Td, ScopeKind.Table)
                && !tb_in_scope_tag(tb, doc, HtmlTag.Th, ScopeKind.Table)
            {
                return TbStep.Done, AnserError.Ok;
            }
            tb_close_cell(tb, doc);
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    return TbStep.DelegateBody, AnserError.Ok;
}

fn mode_in_select(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        if tb.scratch_text.len > 0 { tb.scratch_text.clear(); }
        for b in rem {
            if b != 0 { tb.scratch_text.push(b); }
        }
        tb.char_offset = tok.text_buf.len;
        if tb.scratch_text.len > 0 {
            return TbStep.Done, tb_insert_text(tb, doc, tb.scratch_text[..]);
        }
        return TbStep.Done, AnserError.Ok;
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.Eof { return TbStep.DelegateBody, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Option {
            if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) {
                let _ = tb_pop_open(tb);
            }
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            return TbStep.Done, err;
        }
        if t == HtmlTag.Optgroup {
            if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) {
                let _ = tb_pop_open(tb);
            }
            if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Optgroup) {
                let _ = tb_pop_open(tb);
            }
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            return TbStep.Done, err;
        }
        if t == HtmlTag.Hr {
            if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) {
                let _ = tb_pop_open(tb);
            }
            if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Optgroup) {
                let _ = tb_pop_open(tb);
            }
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            let _ = tb_pop_open(tb);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Select {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Select, ScopeKind.Select) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_pop_until_tag(tb, doc, HtmlTag.Select);
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Input || t == HtmlTag.Keygen || t == HtmlTag.Textarea {
            if !tb_in_scope_tag(tb, doc, HtmlTag.Select, ScopeKind.Select) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_pop_until_tag(tb, doc, HtmlTag.Select);
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Reprocess, AnserError.Ok;
        }
        if t == HtmlTag.Script || t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
        return TbStep.Done, AnserError.Ok;
    }
    let t = lookup_html_tag(tok.name_buf[..]);
    if t == HtmlTag.Optgroup {
        if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) && tb.open_elements.len >= 2
            && tb_is_html_tag(doc, tb.open_elements[tb.open_elements.len - 2], HtmlTag.Optgroup)
        {
            let _ = tb_pop_open(tb);
        }
        if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Optgroup) {
            let _ = tb_pop_open(tb);
        }
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Option {
        if tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Option) {
            let _ = tb_pop_open(tb);
        }
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Select {
        if !tb_in_scope_tag(tb, doc, HtmlTag.Select, ScopeKind.Select) {
            return TbStep.Done, AnserError.Ok;
        }
        tb_pop_until_tag(tb, doc, HtmlTag.Select);
        tb_reset_insertion_mode(tb, doc);
        return TbStep.Done, AnserError.Ok;
    }
    if t == HtmlTag.Template { return TbStep.DelegateHead, AnserError.Ok; }
    return TbStep.Done, AnserError.Ok;
}

fn mode_in_select_in_table(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.StartTag || tok.kind == TokKind.EndTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Caption || t == HtmlTag.Table || t == HtmlTag.Tbody || t == HtmlTag.Tfoot
            || t == HtmlTag.Thead || t == HtmlTag.Tr || t == HtmlTag.Td || t == HtmlTag.Th
        {
            if tok.kind == TokKind.EndTag && !tb_in_scope_tag(tb, doc, t, ScopeKind.Table) {
                return TbStep.Done, AnserError.Ok;
            }
            tb_pop_until_tag(tb, doc, HtmlTag.Select);
            tb_reset_insertion_mode(tb, doc);
            return TbStep.Reprocess, AnserError.Ok;
        }
    }
    return mode_in_select(tb, doc, tok);
}

fn mode_in_template(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character || tb_is_comment_or_pi(tok.kind) || tok.kind == TokKind.Doctype {
        return TbStep.DelegateBody, AnserError.Ok;
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Base || t == HtmlTag.Basefont || t == HtmlTag.Bgsound || t == HtmlTag.Link
            || t == HtmlTag.Meta || t == HtmlTag.Noframes || t == HtmlTag.Script || t == HtmlTag.Style
            || t == HtmlTag.Template || t == HtmlTag.Title
        {
            return TbStep.DelegateHead, AnserError.Ok;
        }
        var next_m = InsertionMode.InBody;
        if t == HtmlTag.Caption || t == HtmlTag.Colgroup || t == HtmlTag.Tbody
            || t == HtmlTag.Tfoot || t == HtmlTag.Thead
        {
            next_m = InsertionMode.InTable;
        } else if t == HtmlTag.Col {
            next_m = InsertionMode.InColumnGroup;
        } else if t == HtmlTag.Tr {
            next_m = InsertionMode.InTableBody;
        } else if t == HtmlTag.Td || t == HtmlTag.Th {
            next_m = InsertionMode.InRow;
        }
        if tb.template_modes.len > 0 { tb.template_modes.pop(); }
        tb.template_modes.push(next_m);
        tb.mode = next_m;
        return TbStep.Reprocess, AnserError.Ok;
    }
    if tok.kind == TokKind.EndTag {
        if lookup_html_tag(tok.name_buf[..]) == HtmlTag.Template {
            return TbStep.DelegateHead, AnserError.Ok;
        }
        return TbStep.Done, AnserError.Ok;
    }
    // EOF in template.
    if !tb_has_open_tag(tb, doc, HtmlTag.Template) {
        return TbStep.Stop, AnserError.Ok;
    }
    tb_pop_until_tag(tb, doc, HtmlTag.Template);
    tb_clear_afe_to_marker(tb);
    if tb.template_modes.len > 0 { tb.template_modes.pop(); }
    tb_reset_insertion_mode(tb, doc);
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_after_body(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws > 0 {
            let err = tb_insert_text(tb, doc, rem[0..ws]);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            tb.char_offset += ws;
        }
        if tb.char_offset >= tok.text_buf.len { return TbStep.Done, AnserError.Ok; }
    }
    if tb_is_comment_or_pi(tok.kind) && tb.open_elements.len > 0 {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok, tb.open_elements[0]);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.Eof { return TbStep.Stop, AnserError.Ok; }
    if tok.kind == TokKind.StartTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Html {
        return TbStep.DelegateBody, AnserError.Ok;
    }
    if tok.kind == TokKind.EndTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Html {
        tb.mode = InsertionMode.AfterAfterBody;
        return TbStep.Done, AnserError.Ok;
    }
    tb.mode = InsertionMode.InBody;
    return TbStep.Reprocess, AnserError.Ok;
}

fn tb_insert_ascii_ws_only(tb: TreeBuilder&, doc: Engine&, tok: const Tokenizer&) -> AnserError {
    let rem = tb_remaining_text(tb, tok);
    if tb.scratch_text.len > 0 { tb.scratch_text.clear(); }
    for b in rem {
        if is_ascii_whitespace(b) {
            tb.scratch_text.push(b);
        }
    }
    tb.char_offset = tok.text_buf.len;
    if tb.scratch_text.len > 0 {
        return tb_insert_text(tb, doc, tb.scratch_text[..]);
    }
    return AnserError.Ok;
}

fn mode_in_frameset(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        return TbStep.Done, tb_insert_ascii_ws_only(tb, doc, tok);
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype || tok.kind == TokKind.Eof {
        return if tok.kind == TokKind.Eof { TbStep.Stop } else { TbStep.Done }, AnserError.Ok;
    }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Frameset {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            return TbStep.Done, err;
        }
        if t == HtmlTag.Frame {
            let _, err = tb_insert_html_element_tok(tb, doc, tok);
            guard err == AnserError.Ok else { return TbStep.Stop, err; }
            let _ = tb_pop_open(tb);
            return TbStep.Done, AnserError.Ok;
        }
        if t == HtmlTag.Noframes { return TbStep.DelegateHead, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Frameset {
        if tb.open_elements.len > 1 {
            let _ = tb_pop_open(tb);
            if !tb_is_html_tag(doc, tb_current_node(tb), HtmlTag.Frameset) {
                tb.mode = InsertionMode.AfterFrameset;
            }
        }
    }
    return TbStep.Done, AnserError.Ok;
}

fn mode_after_frameset(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        return TbStep.Done, tb_insert_ascii_ws_only(tb, doc, tok);
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Eof { return TbStep.Stop, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Noframes { return TbStep.DelegateHead, AnserError.Ok; }
    }
    if tok.kind == TokKind.EndTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Html {
        tb.mode = InsertionMode.AfterAfterFrameset;
    }
    return TbStep.Done, AnserError.Ok;
}

fn mode_after_after_body(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok, doc.doc_root);
    }
    if tok.kind == TokKind.Doctype || tok.kind == TokKind.Eof {
        return if tok.kind == TokKind.Eof { TbStep.Stop } else { TbStep.Done }, AnserError.Ok;
    }
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        let ws = leading_ws_len(rem);
        if ws == rem.len {
            let err = tb_insert_text(tb, doc, rem);
            tb.char_offset = tok.text_buf.len;
            return TbStep.Done, err;
        }
    }
    if tok.kind == TokKind.StartTag && lookup_html_tag(tok.name_buf[..]) == HtmlTag.Html {
        return TbStep.DelegateBody, AnserError.Ok;
    }
    tb.mode = InsertionMode.InBody;
    return TbStep.Reprocess, AnserError.Ok;
}

fn mode_after_after_frameset(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        return TbStep.Done, tb_insert_ascii_ws_only(tb, doc, tok);
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok, doc.doc_root);
    }
    if tok.kind == TokKind.Eof { return TbStep.Stop, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let t = lookup_html_tag(tok.name_buf[..]);
        if t == HtmlTag.Html { return TbStep.DelegateBody, AnserError.Ok; }
        if t == HtmlTag.Noframes { return TbStep.DelegateHead, AnserError.Ok; }
    }
    return TbStep.Done, AnserError.Ok;
}

// WHATWG 13.2.6.5 Rules for parsing tokens in foreign content (SVG / MathML).
fn tb_should_use_foreign(tb: const TreeBuilder&, doc: const Engine&, tok: const Tokenizer&) -> bool {
    guard tb.open_elements.len > 0 else { return false; }
    let cur = tb_adjusted_current_node(tb);
    guard cur < doc.nodes.len else { return false; }
    let nd = doc.nodes[cur];
    guard nd.ns != Namespace.Html else { return false; }
    if tok.kind == TokKind.Eof { return false; }

    let cur_name = node_tag_name(doc, cur);
    if is_mathml_text_integration_point(nd.ns, cur_name) {
        if tok.kind == TokKind.Character { return false; }
        if tok.kind == TokKind.StartTag {
            let tn = tok.name_buf[..];
            if tn != "mglyph" && tn != "malignmark" { return false; }
        }
    }
    if nd.ns == Namespace.MathMl && cur_name == "annotation-xml"
        && tok.kind == TokKind.StartTag && tok.name_buf[..] == "svg"
    {
        return false;
    }
    if is_html_integration_point(doc, cur)
        && (tok.kind == TokKind.StartTag || tok.kind == TokKind.Character)
    {
        return false;
    }
    return true;
}

fn tb_process_foreign(tb: TreeBuilder&, doc: Engine&, tok: Tokenizer&) -> TbStep, AnserError {
    if tok.kind == TokKind.Character {
        let rem = tb_remaining_text(tb, tok);
        if tb.scratch_text.len > 0 { tb.scratch_text.clear(); }
        for b in rem {
            if b == 0 {
                append_utf8(tb.scratch_text, UTF8_REPLACEMENT);
            } else {
                if !is_ascii_whitespace(b) { tb.frameset_ok = false; }
                tb.scratch_text.push(b);
            }
        }
        tb.char_offset = tok.text_buf.len;
        return TbStep.Done, tb_insert_text(tb, doc, tb.scratch_text[..]);
    }
    if tb_is_comment_or_pi(tok.kind) {
        return TbStep.Done, tb_insert_comment_or_pi(tb, doc, tok);
    }
    if tok.kind == TokKind.Doctype { return TbStep.Done, AnserError.Ok; }
    if tok.kind == TokKind.StartTag {
        let raw = tok.name_buf[..];
        let adj = tb_adjusted_current_node(tb);
        var breakout = is_foreign_breakout_tag(raw);
        if raw == "font" {
            for i in tok.attrs.len {
                let an = tok_attr_name(tok, i);
                if an == "color" || an == "face" || an == "size" {
                    breakout = true;
                    break;
                }
            }
        }
        if breakout {
            if tb.is_fragment && tb.open_elements.len == 1 {
                let _, err = tb_insert_foreign_element_tok(tb, doc, tok, doc.nodes[adj].ns);
                return TbStep.Done, err;
            }
            while tb.open_elements.len > 0 {
                let top = tb_current_node(tb);
                if doc.nodes[top].ns == Namespace.Html
                    || is_mathml_text_integration_point(doc.nodes[top].ns, node_tag_name(doc, top))
                    || is_html_integration_point(doc, top)
                {
                    break;
                }
                let _ = tb_pop_open(tb);
            }
            return TbStep.Reprocess, AnserError.Ok;
        }
        let _, err = tb_insert_foreign_element_tok(tb, doc, tok, doc.nodes[adj].ns);
        return TbStep.Done, err;
    }
    // EndTag in foreign content.
    let raw = tok.name_buf[..];
    if raw == "br" || raw == "p" {
        while tb.open_elements.len > 0 {
            let top = tb_current_node(tb);
            if doc.nodes[top].ns == Namespace.Html
                || is_mathml_text_integration_point(doc.nodes[top].ns, node_tag_name(doc, top))
                || is_html_integration_point(doc, top)
            {
                break;
            }
            let _ = tb_pop_open(tb);
        }
        return TbStep.Reprocess, AnserError.Ok;
    }
    var i = tb.open_elements.len - 1;
    while i >= 0 {
        let nid = tb.open_elements[i];
        if i == 0 || doc.nodes[nid].ns == Namespace.Html {
            return TbStep.Reprocess, AnserError.Ok;
        }
        if ascii_eq_ignore_case(node_tag_name(doc, nid), raw) {
            while tb.open_elements.len > i {
                let _ = tb_pop_open(tb);
            }
            return TbStep.Done, AnserError.Ok;
        }
        i -= 1;
    }
    return TbStep.Done, AnserError.Ok;
}

fn tb_run_mode(
    tb:   TreeBuilder&,
    doc:  Engine&,
    tok:  Tokenizer&,
    mode: InsertionMode,
) -> TbStep, AnserError {
    match mode {
        Initial => { return mode_initial(tb, doc, tok); },
        BeforeHtml => { return mode_before_html(tb, doc, tok); },
        BeforeHead => { return mode_before_head(tb, doc, tok); },
        InHead => { return mode_in_head(tb, doc, tok); },
        InHeadNoscript => { return mode_in_head_noscript(tb, doc, tok); },
        AfterHead => { return mode_after_head(tb, doc, tok); },
        InBody => { return mode_in_body(tb, doc, tok); },
        Text => { return mode_text(tb, doc, tok); },
        InTable => { return mode_in_table(tb, doc, tok); },
        InTableText => { return mode_in_table_text(tb, doc, tok); },
        InCaption => { return mode_in_caption(tb, doc, tok); },
        InColumnGroup => { return mode_in_colgroup(tb, doc, tok); },
        InTableBody => { return mode_in_table_body(tb, doc, tok); },
        InRow => { return mode_in_row(tb, doc, tok); },
        InCell => { return mode_in_cell(tb, doc, tok); },
        InSelect => { return mode_in_select(tb, doc, tok); },
        InSelectInTable => { return mode_in_select_in_table(tb, doc, tok); },
        InTemplate => { return mode_in_template(tb, doc, tok); },
        AfterBody => { return mode_after_body(tb, doc, tok); },
        InFrameset => { return mode_in_frameset(tb, doc, tok); },
        AfterFrameset => { return mode_after_frameset(tb, doc, tok); },
        AfterAfterBody => { return mode_after_after_body(tb, doc, tok); },
        AfterAfterFrameset => { return mode_after_after_frameset(tb, doc, tok); },
    }
}

fn tb_run_loop(
    tb:    TreeBuilder&,
    doc:   Engine&,
    tok:   Tokenizer&,
    input: const u8[:],
) -> AnserError {
    while true {
        let adj = tb_adjusted_current_node(tb);
        tok.allow_cdata = adj != NONE_U32 && adj < doc.nodes.len && doc.nodes[adj].ns != Namespace.Html;

        let kind, terr = next_token(tok, input);
        guard terr == AnserError.Ok else { return terr; }

        tb.char_offset = 0;
        if tb.skip_next_lf {
            tb.skip_next_lf = false;
            if kind == TokKind.Character && tok.text_buf.len > 0 && tok.text_buf[0] == '\n' {
                tb.char_offset = 1;
                if tb.char_offset >= tok.text_buf.len {
                    continue;
                }
            }
        }

        var use_mode = tb.mode;
        var force_html = false;
        var hops: i64 = 0;
        while hops < 32 {
            hops += 1;
            var step = TbStep.Done;
            var err = AnserError.Ok;
            if !force_html && tb_should_use_foreign(tb, doc, tok) {
                let fs, fe = tb_process_foreign(tb, doc, tok);
                step = fs;
                err = fe;
                if step == TbStep.Reprocess {
                    force_html = true;
                    use_mode = tb.mode;
                    continue;
                }
            } else {
                let ms, me = tb_run_mode(tb, doc, tok, use_mode);
                step = ms;
                err = me;
            }
            guard err == AnserError.Ok else { return err; }
            match step {
                Done => { break; },
                Stop => { return AnserError.Ok; },
                Reprocess => {
                    use_mode = tb.mode;
                    force_html = false;
                },
                DelegateHead => {
                    use_mode = InsertionMode.InHead;
                    force_html = true;
                },
                DelegateBody => {
                    use_mode = InsertionMode.InBody;
                    force_html = true;
                },
                DelegateTable => {
                    use_mode = InsertionMode.InTable;
                    force_html = true;
                },
                DelegateFrameset => {
                    use_mode = InsertionMode.InFrameset;
                    force_html = true;
                },
            }
        }
        if kind == TokKind.Eof {
            break;
        }
    }
    return AnserError.Ok;
}

// Parses a complete UTF-8 HTML5 document into `doc` using WHATWG 13.2.5/13.2.6.
// Fails closed with `AnserError` on any `SandboxLimits` violation.
fn parse_html(
    doc:       Engine&,
    input:     const u8[:],
    scripting: ScriptingMode = ScriptingMode.Disabled,
) -> AnserError {
    if doc.nodes.len == 0 {
        let ierr = init_document(doc, doc.limits);
        guard ierr == AnserError.Ok else { return ierr; }
    }
    doc.scripting = scripting;

    var tok = Tokenizer { .. };
    init_tokenizer(tok, doc.limits);
    var tb = TreeBuilder { .. };
    tb_init(tb, scripting);

    return tb_run_loop(tb, doc, tok, input);
}

// Parses an HTML5 fragment in the context of `(context_tag, context_ns)` per
// WHATWG 13.4, placing the parsed child nodes under a detached `out_root`
// container inside `doc` without mutating `doc.quirks` or `doc.doc_root`.
//
fn html_fast_frag_ctx_ok(tag: HtmlTag) -> bool {
    match tag {
        Div, Span, Ul, Ol, Li, Section, Article, Main, Header, Footer, Nav, Aside,
        P, Body, Form, Label, Button, Td, Th, Figure, Figcaption, Dl, Dt, Dd,
        Dialog, Details, Summary => { return true; },
        _ => { return false; },
    }
}

fn html_fast_frag_tag_ok(tag: HtmlTag) -> bool, bool {
    match tag {
        Div, Span, Ul, Ol, Li, Label, Button, A, P, Strong, Em, B, I, Small, Code,
        Section, Article, Main, Header, Footer, Nav, Aside, H1, H2, H3, H4, H5, H6 => {
            return true, false;
        },
        Input, Img, Br, Hr => { return true, true; },
        _ => { return false, false; },
    }
}

fn html_fast_frag_has_open(open_tags: const HtmlTag[:], tag: HtmlTag) -> bool {
    for t in open_tags {
        if t == tag { return true; }
    }
    return false;
}

fn html_fast_frag_decode_entity(markup: const u8[:], pos: i64) -> u8, i64 {
    let rem = markup.len - pos;
    if rem >= 5 && markup[pos..pos + 5] == "&amp;" { return '&', 5; }
    if rem >= 4 && markup[pos..pos + 4] == "&lt;" { return '<', 4; }
    if rem >= 4 && markup[pos..pos + 4] == "&gt;" { return '>', 4; }
    if rem >= 6 && markup[pos..pos + 6] == "&quot;" { return '"', 6; }
    return 0, 0;
}

// Reads plain text (decoding basic entities) up to `<` or EOF and appends under `parent`.
//
// Example:
//   markup = "hello &amp; world</p>", pos = 0 -> appends "hello & world", pos = 17, true, Ok
fn html_fast_frag_append_text(
    doc:    Engine&,
    parent: u32,
    markup: const u8[:],
    pos:    i64&,
) -> bool, AnserError {
    let n = markup.len;
    let start = pos;
    var p = pos;
    var has_amp = false;
    while p < n && markup[p] != '<' {
        let b = markup[p];
        if b == '\r' || b == 0 { return false, AnserError.Ok; }
        if b == '&' { has_amp = true; }
        p += 1;
    }
    pos = p;
    if p <= start { return true, AnserError.Ok; }
    if !has_amp {
        let tid, terr = create_text(doc, markup[start..p]);
        guard terr == AnserError.Ok else { return false, terr; }
        tb_append_child(doc, parent, tid);
        return true, AnserError.Ok;
    }
    var dec: u8[..1024] = [];
    var k = start;
    while k < p {
        if markup[k] == '&' {
            let ch, step = html_fast_frag_decode_entity(markup, k);
            guard step > 0 && dec.len < 1024 else { return false, AnserError.Ok; }
            dec.push(ch);
            k += step;
            continue;
        }
        guard dec.len < 1024 else { return false, AnserError.Ok; }
        dec.push(markup[k]);
        k += 1;
    }
    let tid, terr = create_text(doc, dec[..]);
    guard terr == AnserError.Ok else { return false, terr; }
    tb_append_child(doc, parent, tid);
    return true, AnserError.Ok;
}

// Reads an HTML attribute value (quoted or simple unquoted) at `markup[pos]`, advancing `pos`.
//
// Example:
//   markup = "\"toggle\" checked>", pos = 0 -> returns 1, 7, true, pos = 8
fn html_fast_frag_read_attr_val(markup: const u8[:], pos: i64&) -> i64, i64, bool {
    let n = markup.len;
    var p = pos;
    while p < n && is_ascii_whitespace(markup[p]) { p += 1; }
    guard p < n else { return 0, 0, false; }
    if markup[p] == '"' || markup[p] == '\'' {
        let q = markup[p];
        p += 1;
        let vstart = p;
        while p < n && markup[p] != q {
            let b = markup[p];
            if b == '&' || b == '\r' || b == 0 { return 0, 0, false; }
            p += 1;
        }
        guard p < n && markup[p] == q else { return 0, 0, false; }
        pos = p + 1;
        return vstart, p, true;
    }
    let vstart = p;
    while p < n && !is_ascii_whitespace(markup[p]) && markup[p] != '>' {
        let b = markup[p];
        if b == '&' || b == '"' || b == '\'' || b == '=' || b == '<'
            || b == '`' || b == '/' || b == '\r' || b == 0
        {
            return 0, 0, false;
        }
        p += 1;
    }
    pos = p;
    return vstart, p, true;
}

// Parses start-tag attributes at `markup[pos]` directly onto `el_id`, advancing `pos`.
//
// Example:
//   markup = " class=\"view\">", pos = 0 -> sets class="view", pos = 14, true, Ok
fn html_fast_frag_parse_attrs(
    doc:    Engine&,
    el_id:  u32,
    markup: const u8[:],
    pos:    i64&,
    is_sc:  bool&,
) -> bool, AnserError {
    let n = markup.len;
    var p = pos;
    is_sc = false;
    while p < n {
        while p < n && is_ascii_whitespace(markup[p]) { p += 1; }
        guard p < n else { return false, AnserError.Ok; }
        if markup[p] == '>' { pos = p + 1; return true, AnserError.Ok; }
        if markup[p] == '/' {
            guard p + 1 < n && markup[p + 1] == '>' else { return false, AnserError.Ok; }
            is_sc = true;
            pos = p + 2;
            return true, AnserError.Ok;
        }
        var aname: u8[..64] = [];
        while p < n {
            let b = markup[p];
            if !(is_ascii_alnum(b) || b == '-' || b == '_') { break; }
            guard aname.len < 64 else { return false, AnserError.Ok; }
            aname.push(if b >= 'A' && b <= 'Z' { b + 32 } else { b });
            p += 1;
        }
        guard aname.len > 0 else { return false, AnserError.Ok; }
        while p < n && is_ascii_whitespace(markup[p]) { p += 1; }
        var vstart = p;
        var vend = p;
        if p < n && markup[p] == '=' {
            p += 1;
            let vs, ve, vok = html_fast_frag_read_attr_val(markup, p);
            guard vok else { return false, AnserError.Ok; }
            vstart = vs;
            vend = ve;
        }
        let atom, aerr = intern_atom(doc, aname[..]);
        guard aerr == AnserError.Ok else { return false, aerr; }
        if !tb_has_attr(doc, el_id, atom) {
            let serr = tb_set_attr(doc, el_id, atom, markup[vstart..vend]);
            guard serr == AnserError.Ok else { return false, serr; }
        }
    }
    return false, AnserError.Ok;
}

// Reads an ASCII HTML tag name at `markup[pos]` and advances `pos`.
//
// Example:
//   markup = "div class=\"x\">", pos = 0 -> returns HtmlTag.Div, true, pos = 3
fn html_fast_frag_read_tag(markup: const u8[:], pos: i64&) -> HtmlTag, bool {
    let n = markup.len;
    var p = pos;
    guard p < n && is_ascii_alpha(markup[p]) else { return HtmlTag.Unknown, false; }
    var tname: u8[..32] = [];
    while p < n && is_ascii_alnum(markup[p]) {
        guard tname.len < 32 else { return HtmlTag.Unknown, false; }
        let b = markup[p];
        tname.push(if b >= 'A' && b <= 'Z' { b + 32 } else { b });
        p += 1;
    }
    pos = p;
    return lookup_html_tag(tname[..]), true;
}

// Steps a single start or end tag starting right after `<` at `markup[pos]`, advancing `pos`.
//
// Example:
//   markup = "span class=\"a\">", pos = 0 -> appends <span>, pushes to open_nodes, pos = 15
fn html_fast_frag_step_tag(
    doc:        Engine&,
    cur_parent: u32,
    markup:     const u8[:],
    pos:        i64&,
    open_nodes: u32[..64]&,
    open_tags:  HtmlTag[..64]&,
) -> bool, AnserError {
    let n = markup.len;
    var p = pos;
    guard p < n else { return false, AnserError.Ok; }
    if markup[p] == '/' {
        p += 1;
        let etag, eok = html_fast_frag_read_tag(markup, p);
        guard eok else { return false, AnserError.Ok; }
        while p < n && is_ascii_whitespace(markup[p]) { p += 1; }
        guard p < n && markup[p] == '>' else { return false, AnserError.Ok; }
        pos = p + 1;
        guard open_tags.len > 0 && open_tags[open_tags.len - 1] == etag else {
            return false, AnserError.Ok;
        }
        open_nodes.pop();
        open_tags.pop();
        return true, AnserError.Ok;
    }
    let stag, sok = html_fast_frag_read_tag(markup, p);
    guard sok else { return false, AnserError.Ok; }
    let tag_ok, is_void = html_fast_frag_tag_ok(stag);
    guard tag_ok else { return false, AnserError.Ok; }
    if (stag == HtmlTag.Li || stag == HtmlTag.P || stag == HtmlTag.A || stag == HtmlTag.Button)
        && html_fast_frag_has_open(open_tags[..], stag)
    {
        return false, AnserError.Ok;
    }
    let el_id, cerr = create_element(doc, stag, Namespace.Html);
    guard cerr == AnserError.Ok else { return false, cerr; }
    var is_sc = false;
    let aok, aerr = html_fast_frag_parse_attrs(doc, el_id, markup, p, is_sc);
    guard aerr == AnserError.Ok else { return false, aerr; }
    guard aok && (!is_sc || is_void) else { return false, AnserError.Ok; }
    pos = p;
    tb_append_child(doc, cur_parent, el_id);
    if !is_void {
        guard open_nodes.len < 64 else { return false, AnserError.Ok; }
        open_nodes.push(el_id);
        open_tags.push(stag);
    }
    return true, AnserError.Ok;
}

// Zero-stack single-pass fast HTML fragment parser for balanced ordinary HTML tags.
// Rolls back `doc` transactionally and returns `false, Ok` on any complex construct
// so `parse_html_fragment` falls back cleanly to the full WHATWG HTML5 parser.
//
// Example:
//   markup = "<li data-id=\"1\"><label>Task</label></li>" -> appends under target_parent, true, Ok
fn html_try_parse_simple_fragment(
    doc:           Engine&,
    target_parent: u32,
    context_tag:   HtmlTag,
    context_ns:    Namespace,
    markup:        const u8[:],
) -> bool, AnserError {
    guard context_ns == Namespace.Html && html_fast_frag_ctx_ok(context_tag) else {
        return false, AnserError.Ok;
    }
    let saved_nodes = doc.nodes.len;
    let saved_attrs = doc.attrs.len;
    let saved_text = doc.text_buf.len;
    let saved_first = doc.nodes[target_parent].first_child;
    let saved_last = doc.nodes[target_parent].last_child;
    var committed = false;
    defer if !committed {
        doc.nodes[target_parent].first_child = saved_first;
        doc.nodes[target_parent].last_child = saved_last;
        if saved_last != NONE_U32 && saved_last < saved_nodes {
            doc.nodes[saved_last].next_sibling = NONE_U32;
        }
        while doc.nodes.len > saved_nodes { doc.nodes.pop(); }
        while doc.attrs.len > saved_attrs { doc.attrs.pop(); }
        while doc.text_buf.len > saved_text { doc.text_buf.pop(); }
    };

    var open_nodes: u32[..64]     = [];
    var open_tags:  HtmlTag[..64] = [];
    let n = markup.len;
    var p: i64 = 0;
    while p < n {
        let cur_parent = if open_nodes.len > 0 { open_nodes[open_nodes.len - 1] } else { target_parent };
        if markup[p] != '<' {
            let tok_ok, terr = html_fast_frag_append_text(doc, cur_parent, markup, p);
            guard terr == AnserError.Ok else { return false, terr; }
            guard tok_ok else { return false, AnserError.Ok; }
            continue;
        }
        p += 1;
        let tag_ok, terr = html_fast_frag_step_tag(doc, cur_parent, markup, p, open_nodes, open_tags);
        guard terr == AnserError.Ok else { return false, terr; }
        guard tag_ok else { return false, AnserError.Ok; }
    }
    guard open_nodes.len == 0 else { return false, AnserError.Ok; }
    committed = true;
    return true, AnserError.Ok;
}

// Full WHATWG HTML5 fragment parser fallback allocating Tokenizer and TreeBuilder.
//
// Example:
//   context_tag = HtmlTag.Tr, markup = "<td>1</td>" -> appends <td> under root_id, returns Ok
fn parse_html_fragment_slow(
    doc:         Engine&,
    context_tag: HtmlTag,
    context_ns:  Namespace,
    markup:      const u8[:],
    root_id:     u32,
    scripting:   ScriptingMode,
) -> AnserError {
    var ctx_node = NONE_U32;
    if context_ns != Namespace.Html {
        let cn, cerr = create_element(doc, context_tag, context_ns);
        guard cerr == AnserError.Ok else { return cerr; }
        ctx_node = cn;
    }

    var tok = Tokenizer { .. };
    init_tokenizer(tok, doc.limits);
    if context_ns == Namespace.Html {
        match context_tag {
            Title, Textarea => { set_tokenizer_state(tok, TokState.RcData); },
            Style, Xmp, Iframe, Noembed, Noframes => { set_tokenizer_state(tok, TokState.RawText); },
            Script => { set_tokenizer_state(tok, TokState.ScriptData); },
            Noscript => {
                if scripting == ScriptingMode.Enabled {
                    set_tokenizer_state(tok, TokState.RawText);
                }
            },
            Plaintext => { set_tokenizer_state(tok, TokState.Plaintext); },
            _ => {},
        }
    }

    var tb = TreeBuilder { .. };
    tb_init(tb, scripting);
    tb.is_fragment = true;
    tb.fragment_ctx_node = ctx_node;
    tb.fragment_ctx_tag = context_tag;
    tb.fragment_ctx_ns = context_ns;
    let perr = tb_push_open(tb, doc, root_id);
    guard perr == AnserError.Ok else { return perr; }
    if context_ns == Namespace.Html && context_tag == HtmlTag.Template {
        tb.template_modes.push(InsertionMode.InTemplate);
    }
    tb_reset_insertion_mode(tb, doc);
    return tb_run_loop(tb, doc, tok, markup);
}

// Parses HTML fragment `markup` directly into `target_parent` using the zero-stack
// fast path when possible, falling back to full WHATWG HTML5 fragment parsing.
//
// Example:
//   context_tag = HtmlTag.Ul, markup = "<li>a</li><li>b</li>" -> appends 2 `<li>` children
fn parse_html_fragment_into(
    doc:           Engine&,
    target_parent: u32,
    context_tag:   HtmlTag,
    context_ns:    Namespace,
    markup:        const u8[:],
    scripting:     ScriptingMode = ScriptingMode.Disabled,
) -> AnserError {
    let fast_ok, ferr = html_try_parse_simple_fragment(
        doc, target_parent, context_tag, context_ns, markup,
    );
    guard ferr == AnserError.Ok else { return ferr; }
    if fast_ok { return AnserError.Ok; }
    var frag_root = NONE_U32;
    let perr = parse_html_fragment(doc, context_tag, context_ns, markup, frag_root, scripting);
    guard perr == AnserError.Ok else { return perr; }
    if frag_root != NONE_U32 {
        while doc.nodes[frag_root].first_child != NONE_U32 {
            let ch = doc.nodes[frag_root].first_child;
            tb_remove_node(doc, ch);
            tb_append_child(doc, target_parent, ch);
        }
    }
    return AnserError.Ok;
}

// Example:
//   context_tag = HtmlTag.Tr, markup = "<td>1</td><td>2</td>"
//   -> out_root has children [<td>"1"</td>, <td>"2"</td>]
fn parse_html_fragment(
    doc:         Engine&,
    context_tag: HtmlTag,
    context_ns:  Namespace,
    markup:      const u8[:],
    out_root:    u32&,
    scripting:   ScriptingMode = ScriptingMode.Disabled,
) -> AnserError {
    out_root = NONE_U32;
    if doc.nodes.len == 0 {
        let ierr = init_document(doc, doc.limits);
        guard ierr == AnserError.Ok else { return ierr; }
    }
    let saved_quirks = doc.quirks;
    let saved_scripting = doc.scripting;
    defer {
        doc.quirks = saved_quirks;
        doc.scripting = saved_scripting;
    };

    let root_id, rerr = create_element(doc, HtmlTag.Html, Namespace.Html);
    guard rerr == AnserError.Ok else { return rerr; }

    let fast_ok, ferr = html_try_parse_simple_fragment(doc, root_id, context_tag, context_ns, markup);
    guard ferr == AnserError.Ok else { return ferr; }
    if fast_ok {
        out_root = root_id;
        return AnserError.Ok;
    }
    let serr = parse_html_fragment_slow(doc, context_tag, context_ns, markup, root_id, scripting);
    guard serr == AnserError.Ok else { return serr; }
    out_root = root_id;
    return AnserError.Ok;
}
