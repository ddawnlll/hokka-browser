// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for anser flat SoA CSS selector parser and right-to-left matcher.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn parse_doc(html: const u8[:], doc: anser::Document&) {
    let _ = anser::init_document(doc);
    let err = anser::parse_html(doc, html);
    assert(err == anser::AnserError.Ok);
}

fn test_basic_and_attribute_selectors(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_doc(
        "<!DOCTYPE html><html><body><div id=\"app\" class=\"card primary\"><a href=\"https://example.com/doc.pdf\" lang=\"en-US\" title=\"Merlin Legend\">Read</a><input type=\"text\" name=\"q\"></div><template><div id=\"inside-tmpl\" class=\"primary\">hidden</div></template></body></html>",
        doc,
    );

    var out: u32[>..] = [];
    t.assert_true(anser::query_selector_all(doc, doc.doc_node, "DIV", out) == anser::AnserError.Ok, "DIV ok");
    t.assert_eq(out.len, 1, "DIV matches HTML div case-insensitively and skips template");

    let n_id, e_id = anser::query_selector(doc, doc.doc_node, "#app");
    t.assert_true(e_id == anser::AnserError.Ok && n_id != anser::NODE_NONE, "#app matched");
    let id_v, _ = anser::get_attr(doc, n_id, anser::ATTR_ID);
    t.assert_true(id_v == "app", "#app id matches");

    let n_cls, _ = anser::query_selector(doc, doc.doc_node, ".card.primary");
    t.assert_eq(n_cls, n_id, ".card.primary matches #app");

    let n_tmpl_id, _ = anser::query_selector(doc, doc.doc_node, "#inside-tmpl");
    t.assert_eq(n_tmpl_id, anser::NODE_NONE, "template fragment isolated from outer query_selector");

    // Attribute operators: presence, =, ~=, |=, ^=, $=, *= with i flag.
    let a_node, _ = anser::query_selector(doc, doc.doc_node, "a[href]");
    t.assert_true(a_node != anser::NODE_NONE, "a[href]");
    let a1, _ = anser::query_selector(doc, doc.doc_node, "[href^=\"https://\"]");
    let a2, _ = anser::query_selector(doc, doc.doc_node, "[href$=\".pdf\"]");
    let a3, _ = anser::query_selector(doc, doc.doc_node, "[lang|=\"en\"]");
    let a4, _ = anser::query_selector(doc, doc.doc_node, "[title*=\"merlin\" i]");
    let a5, _ = anser::query_selector(doc, doc.doc_node, "[title*=\"merlin\"]");
    let d1, _ = anser::query_selector(doc, doc.doc_node, "[class~=\"primary\"]");
    t.assert_eq(a1, a_node, "^= matches");
    t.assert_eq(a2, a_node, "$= matches");
    t.assert_eq(a3, a_node, "|= matches en-US");
    t.assert_eq(a4, a_node, "*= case-insensitive i matches");
    t.assert_eq(a5, anser::NODE_NONE, "*= case-sensitive does not match");
    t.assert_eq(d1, n_id, "~= matches whitespace token");
}

fn test_combinators_and_pseudos(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_doc(
        "<!DOCTYPE html><html><body><article><h1>Title</h1><p class=\"lead\">One</p><p>Two</p><p class=\"last\">Three</p></article><ul><li>A</li><li>B</li><li>C</li><li>D</li></ul><div id=\"empty\"></div><template id=\"t\"></template></body></html>",
        doc,
    );

    var out: u32[>..] = [];
    let _ = anser::query_selector_all(doc, doc.doc_node, "article > p", out);
    t.assert_eq(out.len, 3, "article > p finds 3");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "h1 + p", out);
    t.assert_eq(out.len, 1, "h1 + p finds 1");
    let lead_c, _ = anser::get_attr(doc, out[0], anser::ATTR_CLASS);
    t.assert_true(lead_c == "lead", "h1 + p is .lead");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "h1 ~ p", out);
    t.assert_eq(out.len, 3, "h1 ~ p finds 3");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "ul li:nth-child(odd)", out);
    t.assert_eq(out.len, 2, ":nth-child(odd) matches 1st and 3rd");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "ul li:nth-child(-n+2)", out);
    t.assert_eq(out.len, 2, ":nth-child(-n+2) matches first 2");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "ul li:nth-last-child(1)", out);
    t.assert_eq(out.len, 1, ":nth-last-child(1) matches last");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, "article p:not(.lead)", out);
    t.assert_eq(out.len, 2, ":not(.lead) matches 2");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, ":is(h1, .last)", out);
    t.assert_eq(out.len, 2, ":is(h1, .last) matches 2");

    out.clear();
    let _ = anser::query_selector_all(doc, doc.doc_node, ":where(article, ul) > :first-child", out);
    t.assert_eq(out.len, 2, ":where + :first-child matches 2");

    let root_n, _ = anser::query_selector(doc, doc.doc_node, ":root");
    t.assert_true(root_n != anser::NODE_NONE && doc.nodes[root_n].tag == anser::HtmlTag.Html, ":root is <html>");

    let emp_n, _ = anser::query_selector(doc, doc.doc_node, "#empty:empty");
    t.assert_true(emp_n != anser::NODE_NONE, "#empty:empty matches");
    let tmpl_e, _ = anser::query_selector(doc, doc.doc_node, "#t:empty");
    t.assert_true(tmpl_e != anser::NODE_NONE, "template matches :empty");

    // Review Focus: malformed and deeply nested adversarial selectors fail closed.
    var list = anser::SelectorList { .. };
    t.assert_true(anser::parse_selector(list, "") == anser::AnserError.InvalidSelector, "empty selector invalid");
    t.assert_true(anser::parse_selector(list, "[a=\"unclosed") == anser::AnserError.InvalidSelector, "unclosed attr invalid");
    t.assert_true(anser::parse_selector(list, ":not(") == anser::AnserError.InvalidSelector, "unclosed :not invalid");
    t.assert_true(anser::parse_selector(list, "div >") == anser::AnserError.InvalidSelector, "dangling combinator invalid");
    t.assert_true(anser::parse_selector(list, ":nth-child(abc)") == anser::AnserError.InvalidSelector, "bad An+B invalid");

    // 64-deep nested :not(:not(...)) must hit SelectorLimitExceeded cleanly.
    var deep: u8[>..] = [];
    for _ in 64 {
        deep.append(":not(");
    }
    deep.append("div");
    for _ in 64 {
        deep.push(')');
    }
    let derr = anser::parse_selector(list, deep[..]);
    t.assert_true(
        derr == anser::AnserError.SelectorLimitExceeded || derr == anser::AnserError.InvalidSelector,
        "deep :not nesting fails closed",
    );
}

fn test_foreign_long_values_and_backtracking(t: lit::T&) {
    // Important #1: SVG/MathML camelCase tag and attribute selectors match adjusted foreign DOM names.
    var svg_doc = anser::Document { .. };
    parse_doc("<svg viewBox=\"0 0 10 10\"><foreignObject><p>hi</p></foreignObject></svg>", svg_doc);
    let fo_n, fo_e = anser::query_selector(svg_doc, svg_doc.doc_node, "foreignObject");
    t.assert_true(fo_e == anser::AnserError.Ok && fo_n != anser::NODE_NONE, "SVG foreignObject tag matches");
    let vb_n, vb_e = anser::query_selector(svg_doc, svg_doc.doc_node, "[viewBox]");
    t.assert_true(vb_e == anser::AnserError.Ok && vb_n != anser::NODE_NONE, "SVG [viewBox] attr matches");

    // Important #2: >256-byte attribute selector values must not silently truncate.
    var long_html: u8[>..] = [];
    long_html.append("<a id=\"x\" href=\"https://example.com/");
    for _ in 260 { long_html.push('a'); }
    long_html.append("1\">one</a><a id=\"y\" href=\"https://example.com/");
    for _ in 260 { long_html.push('a'); }
    long_html.append("2\">two</a>");

    var long_sel: u8[>..] = [];
    long_sel.append("[href^=\"https://example.com/");
    for _ in 260 { long_sel.push('a'); }
    long_sel.append("2\"]");

    var ldoc = anser::Document { .. };
    parse_doc(long_html[..], ldoc);
    var lout: u32[>..] = [];
    let lerr = anser::query_selector_all(ldoc, ldoc.doc_node, long_sel[..], lout);
    t.assert_true(lerr == anser::AnserError.Ok, "long attr selector parsed");
    t.assert_eq(lout.len, 1, ">256-byte prefix selector matches only #y");
    if lout.len == 1 {
        let idv, _ = anser::get_attr(ldoc, lout[0], anser::ATTR_ID);
        t.assert_true(idv == "y", "matched element is #y");
    }

    // Backtracking across multiple candidate ancestors and siblings.
    var bt_doc = anser::Document { .. };
    parse_doc("<section class=\"a\"><div class=\"c\"><section class=\"x\"><span class=\"b\">ok</span></section></div></section>", bt_doc);
    let bt_n, bt_e = anser::query_selector(bt_doc, bt_doc.doc_node, "section.a > div.c span.b");
    t.assert_true(bt_e == anser::AnserError.Ok && bt_n != anser::NODE_NONE, "ancestor combinator backtracking matches");
}

fn test_specificity_pseudos_and_forgiving(t: lit::T&) {
    // Specificity calculations (Selectors Level 4).
    var l1 = anser::SelectorList { .. };
    t.assert_true(anser::parse_selector(l1, "#app, .a.b, div p, :where(#app, .a), :is(#app, div), :not(.a, #b), p::before") == anser::AnserError.Ok, "spec selectors parsed");
    t.assert_eq(l1.groups[l1.root_group].sel_len, 7, "7 root complex selectors");
    let s0 = l1.selectors[0].spec;
    t.assert_true(s0.id == 1 && s0.class_attr == 0 && s0.tag == 0, "#app -> (1,0,0)");
    let s1 = l1.selectors[1].spec;
    t.assert_true(s1.id == 0 && s1.class_attr == 2 && s1.tag == 0, ".a.b -> (0,2,0)");
    let s2 = l1.selectors[2].spec;
    t.assert_true(s2.id == 0 && s2.class_attr == 0 && s2.tag == 2, "div p -> (0,0,2)");
    let s3 = l1.selectors[3].spec;
    t.assert_true(s3.id == 0 && s3.class_attr == 0 && s3.tag == 0, ":where(#app, .a) -> (0,0,0)");
    let s4 = l1.selectors[4].spec;
    t.assert_true(s4.id == 1 && s4.class_attr == 0 && s4.tag == 0, ":is(#app, div) -> (1,0,0)");
    let s5 = l1.selectors[5].spec;
    t.assert_true(s5.id == 1 && s5.class_attr == 0 && s5.tag == 0, ":not(.a, #b) -> (1,0,0)");
    let s6 = l1.selectors[6].spec;
    t.assert_true(s6.id == 0 && s6.class_attr == 0 && s6.tag == 2 && l1.selectors[6].pseudo_elem == anser::PseudoElem.Before, "p::before -> (0,0,2) Before");

    // State pseudo-classes, :lang(), :nth-of-type(), dynamic pseudos, and pseudo-element isolation.
    var doc = anser::Document { .. };
    parse_doc(
        "<!DOCTYPE html><html lang=\"en-US\"><body><form><button id=\"b1\" disabled>No</button><button id=\"b2\">Yes</button><input id=\"c1\" type=\"checkbox\" checked><input id=\"t1\" type=\"text\" placeholder=\"Name\" required><input id=\"r1\" type=\"text\" readonly value=\"v\"></form><details id=\"d1\" open><summary>S</summary></details><details id=\"d2\"><summary>S2</summary></details><a id=\"a1\" href=\"/x\">Link</a><div><p id=\"p1\">1</p><span>s</span><p id=\"p2\">2</p></div></body></html>",
        doc,
    );

    let dis_n, _ = anser::query_selector(doc, doc.doc_node, "button:disabled");
    let en_n, _ = anser::query_selector(doc, doc.doc_node, "button:enabled");
    let chk_n, _ = anser::query_selector(doc, doc.doc_node, "input:checked");
    let req_n, _ = anser::query_selector(doc, doc.doc_node, "input:required");
    let ro_n, _ = anser::query_selector(doc, doc.doc_node, "#r1:read-only");
    let rw_n, _ = anser::query_selector(doc, doc.doc_node, "#t1:read-write");
    let ph_n, _ = anser::query_selector(doc, doc.doc_node, "input:placeholder-shown");
    let op_n, _ = anser::query_selector(doc, doc.doc_node, "details:open");
    let nop_n, _ = anser::query_selector(doc, doc.doc_node, "details:not(:open)");
    let lnk_n, _ = anser::query_selector(doc, doc.doc_node, ":link");
    let lng_n, _ = anser::query_selector(doc, doc.doc_node, "#p1:lang(en)");
    let nth_t, _ = anser::query_selector(doc, doc.doc_node, "p:nth-of-type(2)");
    let nth_lt, _ = anser::query_selector(doc, doc.doc_node, "p:nth-last-of-type(2)");
    let hov_n, hov_e = anser::query_selector(doc, doc.doc_node, "a:hover");
    let bef_n, bef_e = anser::query_selector(doc, doc.doc_node, "p::before");

    let b1_v, _ = anser::get_attr(doc, dis_n, anser::ATTR_ID);
    let b2_v, _ = anser::get_attr(doc, en_n, anser::ATTR_ID);
    let c1_v, _ = anser::get_attr(doc, chk_n, anser::ATTR_ID);
    let t1_v, _ = anser::get_attr(doc, req_n, anser::ATTR_ID);
    let d1_v, _ = anser::get_attr(doc, op_n, anser::ATTR_ID);
    let d2_v, _ = anser::get_attr(doc, nop_n, anser::ATTR_ID);
    let a1_v, _ = anser::get_attr(doc, lnk_n, anser::ATTR_ID);
    let p2_v, _ = anser::get_attr(doc, nth_t, anser::ATTR_ID);
    let p1_v, _ = anser::get_attr(doc, nth_lt, anser::ATTR_ID);

    t.assert_true(b1_v == "b1", ":disabled matches #b1");
    t.assert_true(b2_v == "b2", ":enabled matches #b2");
    t.assert_true(c1_v == "c1", ":checked matches #c1");
    t.assert_true(t1_v == "t1", ":required matches #t1");
    t.assert_true(ro_n != anser::NODE_NONE && rw_n != anser::NODE_NONE, ":read-only / :read-write match");
    t.assert_eq(ph_n, req_n, ":placeholder-shown matches #t1");
    t.assert_true(d1_v == "d1" && d2_v == "d2", ":open and :not(:open) match details");
    t.assert_true(a1_v == "a1", ":link matches #a1");
    t.assert_true(lng_n != anser::NODE_NONE, ":lang(en) inherits from <html lang=en-US>");
    t.assert_true(p2_v == "p2" && p1_v == "p1", ":nth-of-type and :nth-last-of-type skip <span>");
    t.assert_true(hov_e == anser::AnserError.Ok && hov_n == anser::NODE_NONE, "a:hover parses cleanly and does not match statically");
    t.assert_true(bef_e == anser::AnserError.Ok && bef_n == anser::NODE_NONE, "p::before does not match real <p> element");

    // Forgiving :is() and append + rightmost bucketing key.
    var shared = anser::SelectorList { .. };
    let st0, ln0, e0 = anser::parse_selector_list_append(shared, ":is(:bogus-pseudo, #b2), div .card", false);
    t.assert_true(e0 == anser::AnserError.Ok && st0 == 0 && ln0 == 2, "forgiving :is() parses inside stylesheet rule");
    t.assert_true(anser::matches_complex_selector(doc, en_n, shared, 0), "matches_complex_selector matches :is(:bogus, #b2)");
    let bk0, _, _ = anser::selector_rightmost_key(shared, 0);
    let bk1, _, k1 = anser::selector_rightmost_key(shared, 1);
    t.assert_true(bk0 == anser::RuleBucketKind.Universal, ":is() rightmost bucket is Universal");
    t.assert_true(bk1 == anser::RuleBucketKind.Class && k1 == "card", "div .card rightmost bucket is Class card");
}

fn test_interactive_pseudo_classes(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_doc(
        "<!DOCTYPE html><html><body><form id=\"f\"><div id=\"wrap\"><button id=\"btn\">Go</button><input id=\"txt\" type=\"text\"><input id=\"chk\" type=\"checkbox\"><textarea id=\"ta\"></textarea><div id=\"ce\" contenteditable=\"true\">edit</div></div></form><section id=\"sec-2\">S2</section><section id=\"hello world\">HW</section></body></html>",
        doc,
    );

    let form_n, _ = anser::query_selector(doc, doc.doc_node, "#f");
    let wrap_n, _ = anser::query_selector(doc, doc.doc_node, "#wrap");
    let btn_n, _ = anser::query_selector(doc, doc.doc_node, "#btn");
    let txt_n, _ = anser::query_selector(doc, doc.doc_node, "#txt");
    let chk_n, _ = anser::query_selector(doc, doc.doc_node, "#chk");
    let ta_n, _ = anser::query_selector(doc, doc.doc_node, "#ta");
    let ce_n, _ = anser::query_selector(doc, doc.doc_node, "#ce");
    let sec2_n, _ = anser::query_selector(doc, doc.doc_node, "#sec-2");
    let hw_n = anser::sel_resolve_target_node(doc, "https://example.com/p#hello%20world");

    // 1. Specificity of interactive pseudo-classes is (0, 1, 0).
    var sl = anser::SelectorList { .. };
    t.assert_true(
        anser::parse_selector(sl, "button:hover, :focus-visible, form:focus-within, :target") == anser::AnserError.Ok,
        "interactive pseudo selectors parse cleanly",
    );
    t.assert_true(
        sl.selectors[0].spec.id == 0 && sl.selectors[0].spec.class_attr == 1 && sl.selectors[0].spec.tag == 1,
        "button:hover specificity is (0,1,1)",
    );
    t.assert_true(
        sl.selectors[1].spec.id == 0 && sl.selectors[1].spec.class_attr == 1 && sl.selectors[1].spec.tag == 0,
        ":focus-visible specificity is (0,1,0)",
    );

    // 2. :hover propagates to ancestors and :not(:hover) excludes hovered subtree.
    let hov_state = anser::InteractionState { hovered_node: btn_n, .. };
    let h_btn, _ = anser::query_selector(doc, doc.doc_node, "#btn:hover", hov_state);
    let h_wrap, _ = anser::query_selector(doc, doc.doc_node, "#wrap:hover", hov_state);
    let h_form, _ = anser::query_selector(doc, doc.doc_node, "#f:hover", hov_state);
    let h_txt, _ = anser::query_selector(doc, doc.doc_node, "#txt:hover", hov_state);
    let nh_txt, _ = anser::query_selector(doc, doc.doc_node, "#txt:not(:hover)", hov_state);
    let nh_btn, _ = anser::query_selector(doc, doc.doc_node, "#btn:not(:hover)", hov_state);
    t.assert_eq(h_btn, btn_n, ":hover matches hovered button");
    t.assert_eq(h_wrap, wrap_n, ":hover matches ancestor #wrap");
    t.assert_eq(h_form, form_n, ":hover matches ancestor #f");
    t.assert_eq(h_txt, anser::NODE_NONE, ":hover does not match sibling #txt");
    t.assert_eq(nh_txt, txt_n, ":not(:hover) matches non-hovered #txt");
    t.assert_eq(nh_btn, anser::NODE_NONE, ":not(:hover) excludes hovered #btn");

    // 3. :active propagates to ancestors.
    let act_state = anser::InteractionState { active_node: btn_n, .. };
    let a_btn, _ = anser::query_selector(doc, doc.doc_node, "#btn:active", act_state);
    let a_form, _ = anser::query_selector(doc, doc.doc_node, "#f:active", act_state);
    let a_sec, _ = anser::query_selector(doc, doc.doc_node, "#sec-2:active", act_state);
    t.assert_eq(a_btn, btn_n, ":active matches active button");
    t.assert_eq(a_form, form_n, ":active propagates to enclosing form");
    t.assert_eq(a_sec, anser::NODE_NONE, ":active does not match unrelated section");

    // 4. :focus vs :focus-within vs :focus-visible (pointer vs keyboard modality).
    let ptr_btn = anser::InteractionState { focused_node: btn_n, focus_from_keyboard: false, .. };
    let fb_f, _ = anser::query_selector(doc, doc.doc_node, "#btn:focus", ptr_btn);
    let fb_fv, _ = anser::query_selector(doc, doc.doc_node, "#btn:focus-visible", ptr_btn);
    let fb_fw, _ = anser::query_selector(doc, doc.doc_node, "form:focus-within", ptr_btn);
    let fb_f_form, _ = anser::query_selector(doc, doc.doc_node, "form:focus", ptr_btn);
    t.assert_eq(fb_f, btn_n, ":focus matches pointer-focused button");
    t.assert_eq(fb_fv, anser::NODE_NONE, ":focus-visible does NOT match pointer-focused button");
    t.assert_eq(fb_fw, form_n, ":focus-within matches enclosing form");
    t.assert_eq(fb_f_form, anser::NODE_NONE, ":focus does NOT propagate to enclosing form");

    let kbd_btn = anser::InteractionState { focused_node: btn_n, focus_from_keyboard: true, .. };
    let k_fv, _ = anser::query_selector(doc, doc.doc_node, "#btn:focus-visible", kbd_btn);
    t.assert_eq(k_fv, btn_n, ":focus-visible matches keyboard-focused button");

    let ptr_txt = anser::InteractionState { focused_node: txt_n, focus_from_keyboard: false, .. };
    let pt_fv, _ = anser::query_selector(doc, doc.doc_node, "#txt:focus-visible", ptr_txt);
    t.assert_eq(pt_fv, txt_n, ":focus-visible matches pointer-focused text input");

    let ptr_ta = anser::InteractionState { focused_node: ta_n, focus_from_keyboard: false, .. };
    let pta_fv, _ = anser::query_selector(doc, doc.doc_node, "#ta:focus-visible", ptr_ta);
    t.assert_eq(pta_fv, ta_n, ":focus-visible matches pointer-focused textarea");

    let ptr_ce = anser::InteractionState { focused_node: ce_n, focus_from_keyboard: false, .. };
    let pce_fv, _ = anser::query_selector(doc, doc.doc_node, "#ce:focus-visible", ptr_ce);
    t.assert_eq(pce_fv, ce_n, ":focus-visible matches pointer-focused contenteditable");

    let ptr_chk = anser::InteractionState { focused_node: chk_n, focus_from_keyboard: false, .. };
    let pchk_fv, _ = anser::query_selector(doc, doc.doc_node, "#chk:focus-visible", ptr_chk);
    t.assert_eq(pchk_fv, anser::NODE_NONE, ":focus-visible does NOT match pointer-focused checkbox");

    // 5. :target & URL #fragment resolution (including %20 decoding).
    t.assert_eq(anser::sel_resolve_target_node(doc, "https://example.com/page#sec-2"), sec2_n, "resolves #sec-2");
    t.assert_true(hw_n != anser::NODE_NONE, "resolves percent-decoded #hello%20world");
    t.assert_eq(anser::sel_resolve_target_node(doc, "https://example.com/page#missing"), anser::NODE_NONE, "missing fragment -> NODE_NONE");
    t.assert_eq(anser::sel_resolve_target_node(doc, "https://example.com/page"), anser::NODE_NONE, "no fragment -> NODE_NONE");
    let tgt_state = anser::InteractionState { target_node: sec2_n, .. };
    let t_sec, _ = anser::query_selector(doc, doc.doc_node, "section:target", tgt_state);
    t.assert_eq(t_sec, sec2_n, "section:target matches #sec-2");

    // 6. Functional :is() and :has() with interactive state.
    let combo_state = anser::InteractionState { hovered_node: btn_n, focused_node: txt_n, .. };
    let is_hits_btn, _ = anser::query_selector(doc, doc.doc_node, "#btn:is(:hover, :focus)", combo_state);
    let is_hits_txt, _ = anser::query_selector(doc, doc.doc_node, "#txt:is(:hover, :focus)", combo_state);
    let has_form, _ = anser::query_selector(doc, doc.doc_node, "form:has(button:hover)", combo_state);
    t.assert_eq(is_hits_btn, btn_n, ":is(:hover, :focus) matches hovered #btn");
    t.assert_eq(is_hits_txt, txt_n, ":is(:hover, :focus) matches focused #txt");
    t.assert_eq(has_form, form_n, "form:has(button:hover) matches enclosing form");
}

fn test_fast_selector_paths(t: lit::T&) {
    var doc = anser::Document { .. };
    let html = "<!doctype html><html><body><ul class=\"todo-list\"><li id=\"item-1\" class=\"done\" data-id=\"42\"><input class=\"toggle\" type=\"checkbox\" checked><label>Milk</label></li><li data-id=\"99\"><input class=\"toggle\" type=\"checkbox\"></li></ul></body></html>";
    t.assert_true(anser::parse_html(doc, html) == anser::AnserError.Ok, "parse fast-path doc");

    let li1, e1 = anser::query_selector(doc, doc.doc_node, "#item-1");
    let ul, e2 = anser::query_selector(doc, doc.doc_node, ".todo-list");
    let li2, e3 = anser::query_selector(doc, ul, "[data-id=\"99\"]");
    let inp1, e4 = anser::query_selector(doc, li1, "input");
    let chk, e5 = anser::query_selector(doc, ul, "[checked]");
    let miss, e6 = anser::query_selector(doc, ul, "[data-missing=\"1\"]");
    t.assert_true(e1 == anser::AnserError.Ok && li1 != anser::NODE_NONE, "#item-1 fast qs");
    t.assert_true(e2 == anser::AnserError.Ok && ul != anser::NODE_NONE, ".todo-list fast qs");
    t.assert_true(e3 == anser::AnserError.Ok && li2 != anser::NODE_NONE && li2 != li1, "[data-id=\"99\"] fast qs");
    t.assert_true(e4 == anser::AnserError.Ok && inp1 != anser::NODE_NONE, "tag input fast qs");
    t.assert_true(e5 == anser::AnserError.Ok && chk == inp1, "[checked] fast qs");
    t.assert_true(e6 == anser::AnserError.Ok && miss == anser::NODE_NONE, "missing attr fast qs");

    var toggles: u32[>..] = [];
    t.assert_true(anser::query_selector_all(doc, ul, ".toggle", toggles) == anser::AnserError.Ok, ".toggle qsa");
    t.assert_eq(toggles.len, 2, ".toggle matches both inputs");

    let m_ok, me1 = anser::matches_selector_str(doc, inp1, ".toggle");
    let m_no, me2 = anser::matches_selector_str(doc, inp1, ".destroy");
    let m_attr, me3 = anser::matches_selector_str(doc, li1, "[data-id=\"42\"]");
    let m_cplx, me4 = anser::matches_selector_str(doc, inp1, "li.done > input[type=\"checkbox\"]");
    t.assert_true(me1 == anser::AnserError.Ok && m_ok, "matches_selector_str .toggle");
    t.assert_true(me2 == anser::AnserError.Ok && !m_no, "matches_selector_str .destroy false");
    t.assert_true(me3 == anser::AnserError.Ok && m_attr, "matches_selector_str [data-id=\"42\"]");
    t.assert_true(me4 == anser::AnserError.Ok && m_cplx, "matches_selector_str complex fallback");

    let cl_li, ce1 = anser::closest_selector_str(doc, inp1, "li");
    let cl_id, ce2 = anser::closest_selector_str(doc, inp1, "[data-id=\"42\"]");
    let cl_ul, ce3 = anser::closest_selector_str(doc, inp1, ".todo-list");
    t.assert_true(ce1 == anser::AnserError.Ok && cl_li == li1, "closest_selector_str li");
    t.assert_true(ce2 == anser::AnserError.Ok && cl_id == li1, "closest_selector_str [data-id=\"42\"]");
    t.assert_true(ce3 == anser::AnserError.Ok && cl_ul == ul, "closest_selector_str .todo-list");
}

fn main() {
    var runner = lit::new_runner("Anser CSS Selector Parser & Matcher Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Type, ID, Class & Attribute Selectors", test_basic_and_attribute_selectors);
    lit::run_case(runner, "2. Combinators, Pseudos & Adversarial Inputs", test_combinators_and_pseudos);
    lit::run_case(runner, "3. Foreign Case, >256-Byte Values & Backtracking", test_foreign_long_values_and_backtracking);
    lit::run_case(runner, "4. Specificity, State Pseudos, Pseudo-Elements & Bucketing", test_specificity_pseudos_and_forgiving);
    lit::run_case(runner, "5. Interactive Pseudo-Classes (:hover/:active/:focus*/:target)", test_interactive_pseudo_classes);
    lit::run_case(runner, "6. Zero-Stack Simple Selector Fast Paths", test_fast_selector_paths);
    let ok = lit::finish(runner);
    assert(ok);
}
