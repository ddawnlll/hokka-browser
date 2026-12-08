// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for WHATWG 13.2.6 HTML5 tree builder and html5lib tree dump.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn dump_html5lib(
    input:     const u8[:],
    scripting: anser::ScriptingMode = anser::ScriptingMode.Disabled,
) -> u8[>..], anser::QuirksMode, anser::AnserError {
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let err = anser::parse_html(doc, input, scripting);
    var out: u8[>..] = [];
    if err == anser::AnserError.Ok {
        let _ = anser::format_html5lib_tree(doc, out);
    }
    return out, doc.quirks, err;
}

fn test_basic_structure_and_implicit_closing(t: lit::T&) {
    let d1, q1, e1 = dump_html5lib("hello");
    t.assert_true(e1 == anser::AnserError.Ok && q1 == anser::QuirksMode.Quirks, "missing doctype -> Quirks");
    t.assert_true(
        d1[..] == "| <html>\n|   <head>\n|   <body>\n|     \"hello\"\n",
        "minimal html5lib dump matches",
    );

    let d2, q2, e2 = dump_html5lib("<!DOCTYPE html><p>a<p>b");
    t.assert_true(e2 == anser::AnserError.Ok && q2 == anser::QuirksMode.NoQuirks, "<!DOCTYPE html> -> NoQuirks");
    t.assert_true(
        d2[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <p>\n|       \"a\"\n|     <p>\n|       \"b\"\n",
        "implicit <p> close",
    );

    let d3, _, e3 = dump_html5lib("<!DOCTYPE html><ul><li>1<li>2</ul>");
    t.assert_true(e3 == anser::AnserError.Ok, "ul/li ok");
    t.assert_true(
        d3[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <ul>\n|       <li>\n|         \"1\"\n|       <li>\n|         \"2\"\n",
        "implicit li close",
    );

    let d4, _, e4 = dump_html5lib("<!DOCTYPE html><table><tr>hello<td>x</td></tr></table>");
    t.assert_true(e4 == anser::AnserError.Ok, "table foster ok");
    t.assert_true(
        d4[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     \"hello\"\n|     <table>\n|       <tbody>\n|         <tr>\n|           <td>\n|             \"x\"\n",
        "foster parenting moves text before table and inserts tbody",
    );

    let d5, _, e5 = dump_html5lib("<!DOCTYPE html><b>1<i>2</b>3</i>");
    t.assert_true(e5 == anser::AnserError.Ok, "adoption agency ok");
    t.assert_true(
        d5[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <b>\n|       \"1\"\n|       <i>\n|         \"2\"\n|     <i>\n|       \"3\"\n",
        "adoption agency reopens <i> after </b>",
    );
}

fn test_template_noscript_foreign_and_limits(t: lit::T&) {
    let d1, _, e1 = dump_html5lib("<!DOCTYPE html><template><p>inside</p></template>");
    t.assert_true(e1 == anser::AnserError.Ok, "template ok");
    t.assert_true(
        d1[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|     <template>\n|       content\n|         <p>\n|           \"inside\"\n|   <body>\n",
        "template content dumped as DocumentFragment",
    );

    let d_off, _, e_off = dump_html5lib("<!DOCTYPE html><body><noscript><img alt=\"ok\"></noscript></body>", anser::ScriptingMode.Disabled);
    t.assert_true(e_off == anser::AnserError.Ok, "noscript off ok");
    t.assert_true(
        d_off[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <noscript>\n|       <img>\n|         alt=\"ok\"\n",
        "noscript disabled parses children as HTML",
    );

    let d_on, _, e_on = dump_html5lib("<!DOCTYPE html><body><noscript><img alt=\"ok\"></noscript></body>", anser::ScriptingMode.Enabled);
    t.assert_true(e_on == anser::AnserError.Ok, "noscript on ok");
    t.assert_true(
        d_on[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <noscript>\n|       \"<img alt=\"ok\">\"\n",
        "noscript enabled parses children as RAWTEXT",
    );

    let d_svg, _, e_svg = dump_html5lib("<!DOCTYPE html><svg viewbox=\"0 0 10 10\"><a xlink:href=\"/u\"><foreignobject><p>hi</p></foreignobject></a></svg>");
    t.assert_true(e_svg == anser::AnserError.Ok, "svg ok");
    t.assert_true(
        d_svg[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <svg svg>\n|       viewBox=\"0 0 10 10\"\n|       <svg a>\n|         xlink href=\"/u\"\n|         <svg foreignObject>\n|           <p>\n|             \"hi\"\n",
        "svg case/ns adjustments and foreignObject HTML integration",
    );

    let d_sc, _, e_sc = dump_html5lib("<!DOCTYPE html><title><b>x</b></title><script><!-- <script> --></script><p>after</p>");
    t.assert_true(e_sc == anser::AnserError.Ok, "script/title ok");
    t.assert_true(
        d_sc[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|     <title>\n|       \"<b>x</b>\"\n|     <script>\n|       \"<!-- <script> -->\"\n|   <body>\n|     <p>\n|       \"after\"\n",
        "RCDATA title and escaped script preserve inner text",
    );

    // 1,000 nested <div>s must hit DepthLimitExceeded without stack overflow.
    var deep: u8[>..] = [];
    deep.append("<!DOCTYPE html>");
    for _ in 1000 {
        deep.append("<div>");
    }
    var doc = anser::Document { .. };
    var lim = anser::SandboxLimits { .. };
    lim.max_depth = 128;
    let _ = anser::init_document(doc, lim);
    let err = anser::parse_html(doc, deep[..]);
    t.assert_true(err == anser::AnserError.DepthLimitExceeded, "deep nesting fails closed with DepthLimitExceeded");
}

fn test_conformance_regressions(t: lit::T&) {
    let src_q = "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 3.2//EN\" \"http://www.w3.org/TR/html4/strict.dtd\"><p><table>";
    let dq, qq, eq = dump_html5lib(src_q);
    t.assert_true(eq == anser::AnserError.Ok && qq == anser::QuirksMode.Quirks, "HTML 3.2 doctype -> Quirks");
    t.assert_true(
        dq[..] == "| <!DOCTYPE html \"-//W3C//DTD HTML 3.2//EN\" \"http://www.w3.org/TR/html4/strict.dtd\">\n| <html>\n|   <head>\n|   <body>\n|     <p>\n|       <table>\n",
        "table stays inside p in quirks mode",
    );

    let di, _, ei = dump_html5lib("<p><image></p>");
    t.assert_true(ei == anser::AnserError.Ok, "image ok");
    t.assert_true(
        di[..] == "| <html>\n|   <head>\n|   <body>\n|     <p>\n|       <img>\n",
        "<image> becomes <img>",
    );

    let dt1, _, et1 = dump_html5lib("<!doctype html><table><title>X</title></table>");
    t.assert_true(et1 == anser::AnserError.Ok, "table title ok");
    t.assert_true(
        dt1[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <title>\n|       \"X\"\n|     <table>\n",
        "title foster-parented before table",
    );

    let dt2, _, et2 = dump_html5lib("<!doctype html><table><meta></table>");
    t.assert_true(et2 == anser::AnserError.Ok, "table meta ok");
    t.assert_true(
        dt2[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <body>\n|     <meta>\n|     <table>\n",
        "meta foster-parented before table",
    );

    let df1, _, ef1 = dump_html5lib("<!DOCTYPE html><frameset> te st");
    t.assert_true(ef1 == anser::AnserError.Ok, "frameset ws ok");
    t.assert_true(
        df1[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <frameset>\n|     \"  \"\n",
        "both spaces inside frameset preserved",
    );

    let df2, _, ef2 = dump_html5lib("<!doctype html><html><frameset></frameset></html>  ");
    t.assert_true(ef2 == anser::AnserError.Ok, "after-after-frameset ws ok");
    t.assert_true(
        df2[..] == "| <!DOCTYPE html>\n| <html>\n|   <head>\n|   <frameset>\n|   \"  \"\n",
        "trailing spaces after </html> in frameset preserved",
    );

    let dfor1, _, efor1 = dump_html5lib("<svg></p><foo>");
    t.assert_true(efor1 == anser::AnserError.Ok, "svg </p> ok");
    t.assert_true(
        dfor1[..] == "| <html>\n|   <head>\n|   <body>\n|     <svg svg>\n|     <p>\n|     <foo>\n",
        "</p> breaks out of svg",
    );

    let dfor2, _, efor2 = dump_html5lib("<math></br><foo>");
    t.assert_true(efor2 == anser::AnserError.Ok, "math </br> ok");
    t.assert_true(
        dfor2[..] == "| <html>\n|   <head>\n|   <body>\n|     <math math>\n|     <br>\n|     <foo>\n",
        "</br> breaks out of math",
    );
}

fn test_html_fragment_parser_whatwg_13_4(t: lit::T&) {
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let _ = anser::parse_html(doc, "<!doctype html><html><body></body></html>");
    let orig_quirks = doc.quirks;

    var ser: u8[>..] = [];

    // 1. Standard <div> fragment round-trip.
    var r_div = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Div, anser::Namespace.Html, "<div class='a'><b>hi</b></div>", r_div)
            == anser::AnserError.Ok,
        "div fragment ok",
    );
    t.assert_true(anser::serialize_html_children(doc, r_div, ser) == anser::AnserError.Ok, "serialize div frag ok");
    t.assert_true(ser[..] == "<div class=\"a\"><b>hi</b></div>", "div fragment round-trips cleanly");

    // 2. Table row (<tr>), <table>, <tbody>, and <select> context modes.
    var r_tr = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Tr, anser::Namespace.Html, "<td>1</td><td>2</td>", r_tr)
            == anser::AnserError.Ok,
        "tr fragment ok",
    );
    t.assert_true(anser::serialize_html_children(doc, r_tr, ser) == anser::AnserError.Ok, "serialize tr frag ok");
    t.assert_true(ser[..] == "<td>1</td><td>2</td>", "tr context produces two <td> cells");

    var r_tbl = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Table, anser::Namespace.Html, "<tr><td>A</td></tr>", r_tbl)
            == anser::AnserError.Ok,
        "table fragment ok",
    );
    t.assert_true(anser::serialize_html_children(doc, r_tbl, ser) == anser::AnserError.Ok, "serialize table frag ok");
    t.assert_true(ser[..] == "<tbody><tr><td>A</td></tr></tbody>", "table context implies <tbody>");

    var r_tbody = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Tbody, anser::Namespace.Html, "<tr><td>B</td></tr>", r_tbody)
            == anser::AnserError.Ok,
        "tbody fragment ok",
    );
    t.assert_true(anser::serialize_html_children(doc, r_tbody, ser) == anser::AnserError.Ok, "serialize tbody frag ok");
    t.assert_true(ser[..] == "<tr><td>B</td></tr>", "tbody context keeps <tr> direct child");

    var r_sel = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Select, anser::Namespace.Html, "<option>One</option><option>Two</option>", r_sel)
            == anser::AnserError.Ok,
        "select fragment ok",
    );
    t.assert_true(anser::serialize_html_children(doc, r_sel, ser) == anser::AnserError.Ok, "serialize select frag ok");
    t.assert_true(ser[..] == "<option>One</option><option>Two</option>", "select context keeps <option> children");

    // 3. RCDATA (<textarea>), RAWTEXT (<style>), ScriptData (<script>), Plaintext (<plaintext>).
    var r_ta = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Textarea, anser::Namespace.Html, "<b>&amp;</b></textarea>tail", r_ta)
            == anser::AnserError.Ok,
        "textarea fragment ok",
    );
    let ta_c = doc.nodes[r_ta].first_child;
    t.assert_true(
        ta_c != anser::NODE_NONE && doc.nodes[ta_c].kind == anser::NodeKind.Text
            && anser::node_text_slice(doc, ta_c) == "<b>&</b></textarea>tail",
        "textarea RCDATA decodes entities and treats tags literally",
    );

    var r_sty = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Style, anser::Namespace.Html, "a > b &amp; c", r_sty)
            == anser::AnserError.Ok,
        "style fragment ok",
    );
    let sty_c = doc.nodes[r_sty].first_child;
    t.assert_true(
        sty_c != anser::NODE_NONE && anser::node_text_slice(doc, sty_c) == "a > b &amp; c",
        "style RAWTEXT does not decode entities or parse tags",
    );

    var r_scr = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Script, anser::Namespace.Html, "if (a < b && c > d) {}", r_scr)
            == anser::AnserError.Ok,
        "script fragment ok",
    );
    let scr_c = doc.nodes[r_scr].first_child;
    t.assert_true(
        scr_c != anser::NODE_NONE && anser::node_text_slice(doc, scr_c) == "if (a < b && c > d) {}",
        "script ScriptData preserves < and > literally",
    );

    var r_pt = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Plaintext, anser::Namespace.Html, "<p>raw</p>", r_pt)
            == anser::AnserError.Ok,
        "plaintext fragment ok",
    );
    let pt_c = doc.nodes[r_pt].first_child;
    t.assert_true(
        pt_c != anser::NODE_NONE && anser::node_text_slice(doc, pt_c) == "<p>raw</p>",
        "plaintext preserves raw tags as text",
    );

    // 4. Foreign SVG context creates SVG-namespaced child elements.
    var r_svg = anser::NODE_NONE;
    t.assert_true(
        anser::parse_html_fragment(doc, anser::HtmlTag.Svg, anser::Namespace.Svg, "<circle r='5'/>", r_svg)
            == anser::AnserError.Ok,
        "svg fragment ok",
    );
    let svg_c = doc.nodes[r_svg].first_child;
    t.assert_true(
        svg_c != anser::NODE_NONE && doc.nodes[svg_c].ns == anser::Namespace.Svg
            && anser::node_tag_name(doc, svg_c) == "circle",
        "svg context creates SVG-namespaced <circle>",
    );

    t.assert_true(doc.quirks == orig_quirks, "fragment parsing does not alter host document quirks mode");
}

fn test_fast_fragment_parser_and_zero_stack_serializer(t: lit::T&) {
    var doc = anser::Document { .. };
    t.assert_true(
        anser::parse_html(doc, "<!doctype html><html><body><ul id=\"list\"></ul><template id=\"tpl\"><span>inside</span><br></template><p id=\"sib\">keep</p></body></html>")
            == anser::AnserError.Ok,
        "parse host doc",
    );
    let ul, _ = anser::query_selector(doc, doc.doc_node, "#list");
    let tpl, _ = anser::query_selector(doc, doc.doc_node, "#tpl");
    let sib, _ = anser::query_selector(doc, doc.doc_node, "#sib");
    t.assert_true(ul != anser::NODE_NONE && tpl != anser::NODE_NONE && sib != anser::NODE_NONE, "found targets");

    // 1. Fast-path balanced fragment parsing directly into `ul`.
    let frag = "<li data-id=\"1\"><div class=\"view\"><input class=\"toggle\" type=\"checkbox\" checked=\"\"><label>Buy milk</label><button class=\"destroy\"></button></div></li>";
    t.assert_true(
        anser::parse_html_fragment_into(doc, ul, anser::HtmlTag.Ul, anser::Namespace.Html, frag)
            == anser::AnserError.Ok,
        "fast fragment parse ok",
    );
    var ser: u8[>..] = [];
    t.assert_true(anser::serialize_html_children(doc, ul, ser) == anser::AnserError.Ok, "serialize ul children");
    t.assert_eq(ser[..], frag, "fast fragment roundtrips identically");

    // 2. Rollback to full HTML5 parser on implicit <li> closing and character references.
    while doc.nodes[ul].first_child != anser::NODE_NONE {
        anser::remove_node(doc, doc.nodes[ul].first_child);
    }
    t.assert_true(
        anser::parse_html_fragment_into(doc, ul, anser::HtmlTag.Ul, anser::Namespace.Html, "<li>a &amp; b<li>c</li>")
            == anser::AnserError.Ok,
        "fallback fragment parse ok",
    );
    t.assert_true(anser::serialize_html_children(doc, ul, ser) == anser::AnserError.Ok, "serialize fallback ul");
    t.assert_eq(ser[..], "<li>a &amp; b</li><li>c</li>", "fallback matches full HTML5 implicit-close semantics");

    // 3. Zero-stack serializer handles <template> content and single-node isolation.
    t.assert_true(anser::serialize_html_children(doc, tpl, ser) == anser::AnserError.Ok, "serialize tpl children");
    t.assert_eq(ser[..], "<span>inside</span><br>", "template innerHTML serializes content fragment");
    t.assert_true(anser::serialize_html_node(doc, tpl, ser) == anser::AnserError.Ok, "serialize tpl node");
    t.assert_eq(ser[..], "<template id=\"tpl\"><span>inside</span><br></template>", "template outerHTML excludes sibling");
    t.assert_true(anser::serialize_html_node(doc, sib, ser) == anser::AnserError.Ok, "serialize sib node");
    t.assert_eq(ser[..], "<p id=\"sib\">keep</p>", "single node outerHTML");
}

fn main() {
    var runner = lit::new_runner("Anser WHATWG HTML5 Tree Builder & Dump Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Structure, Implicit Closing, Tables & Adoption Agency", test_basic_structure_and_implicit_closing);
    lit::run_case(runner, "2. Template, Noscript, Foreign Content & Limits", test_template_noscript_foreign_and_limits);
    lit::run_case(runner, "3. Conformance Regressions (Quirks, Image, Table Foster, Frameset, Foreign)", test_conformance_regressions);
    lit::run_case(runner, "4. WHATWG 13.4 HTML Fragment Parser (Table, Select, RCDATA/RAWTEXT, SVG)", test_html_fragment_parser_whatwg_13_4);
    lit::run_case(runner, "5. Fast Fragment Parser & Zero-Stack HTML Serializer", test_fast_fragment_parser_and_zero_stack_serializer);
    let ok = lit::finish(runner);
    assert(ok);
}
