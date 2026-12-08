// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for WHATWG HTML5 character references and foreign-content tables.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn decode_once(src: const u8[:], in_attr: bool) -> u8[>..], i64, bool {
    var out: u8[>..] = [];
    var pos: i64     = 1; // caller passes string starting with '&'
    let ok = anser::decode_char_ref(src, pos, in_attr, out);
    return out, pos, ok;
}

fn test_named_and_numeric_entities(t: lit::T&) {
    let o1, p1, ok1 = decode_once("&amp;rest", false);
    t.assert_true(ok1 && o1[..] == "&" && p1 == 5, "&amp; -> &");

    let o2, p2, ok2 = decode_once("&lt;&gt;", false);
    t.assert_true(ok2 && o2[..] == "<" && p2 == 4, "&lt; -> <");

    let o3, p3, ok3 = decode_once("&nbsp;", false);
    t.assert_true(ok3 && o3[..] == "\xC2\xA0" && p3 == 6, "&nbsp; -> U+00A0");

    // Multi-codepoint entity: &NotEqualTilde; -> U+2242 (E2 89 82) + U+0338 (CC B8)
    let o4, p4, ok4 = decode_once("&NotEqualTilde;!", false);
    t.assert_true(ok4 && p4 == 15, "&NotEqualTilde; consumed");
    t.assert_true(o4[..] == "\xE2\x89\x82\xCC\xB8", "&NotEqualTilde; 2 codepoints");

    // Unrecognized entity leaves pos untouched (avoid `&not` prefix which is a valid legacy entity).
    let o5, p5, ok5 = decode_once("&nosuchentity;", false);
    t.assert_true(!ok5 && p5 == 1 && o5.len == 0, "unknown entity rejected");

    // Legacy semicolon-less entities and attribute boundary rule.
    let l1, lp1, lok1 = decode_once("&notit;", false);
    t.assert_true(lok1 && l1[..] == "\xC2\xAC" && lp1 == 4, "&notit; in data decodes &not");

    let l2, lp2, lok2 = decode_once("&notit;", true);
    t.assert_true(!lok2 && lp2 == 1 && l2.len == 0, "&notit; in attr stays literal");

    let l3, lp3, lok3 = decode_once("&copy=2", true);
    t.assert_true(!lok3 && lp3 == 1 && l3.len == 0, "&copy=2 in attr stays literal");

    let l4, lp4, lok4 = decode_once("&copy;=2", true);
    t.assert_true(lok4 && l4[..] == "\xC2\xA9" && lp4 == 6, "&copy;=2 in attr decodes");
    let l5, lp5, lok5 = decode_once("&copy&x", true);
    t.assert_true(lok5 && l5[..] == "\xC2\xA9" && lp5 == 5, "&copy& in attr decodes");

    // Numeric decimal/hex, C1 remap, surrogates, and overflow.
    let n1, np1, nok1 = decode_once("&#65;", false);
    t.assert_true(nok1 && n1[..] == "A" && np1 == 5, "&#65; -> A");

    let n2, np2, nok2 = decode_once("&#x1F600;", false);
    t.assert_true(nok2 && n2[..] == "\xF0\x9F\x98\x80" && np2 == 9, "&#x1F600; -> emoji");

    let n3, _, nok3 = decode_once("&#128;", false);
    t.assert_true(nok3 && n3[..] == "\xE2\x82\xAC", "&#128; -> Euro");
    let n4, _, nok4 = decode_once("&#151;", false);
    t.assert_true(nok4 && n4[..] == "\xE2\x80\x94", "&#151; -> em dash");

    let n5, _, nok5 = decode_once("&#0;", false);
    let n6, _, nok6 = decode_once("&#xD800;", false);
    let n7, _, nok7 = decode_once("&#x110000;", false);
    t.assert_true(nok5 && n5[..] == "\xEF\xBF\xBD", "&#0; -> U+FFFD");
    t.assert_true(nok6 && n6[..] == "\xEF\xBF\xBD", "&#xD800; -> U+FFFD");
    t.assert_true(nok7 && n7[..] == "\xEF\xBF\xBD", "&#x110000; -> U+FFFD");
}

fn test_foreign_tables(t: lit::T&) {
    t.assert_true(anser::adjust_svg_tag_name("foreignobject") == "foreignObject", "foreignObject");
    t.assert_true(anser::adjust_svg_tag_name("lineargradient") == "linearGradient", "linearGradient");
    t.assert_true(anser::adjust_svg_tag_name("path") == "path", "unadjusted svg tag");

    t.assert_true(anser::adjust_svg_attr_name("viewbox") == "viewBox", "viewBox");
    t.assert_true(anser::adjust_svg_attr_name("preserveaspectratio") == "preserveAspectRatio", "preserveAspectRatio");
    t.assert_true(anser::adjust_mathml_attr_name("definitionurl") == "definitionURL", "definitionURL");

    let n1, ns1 = anser::adjust_foreign_attr_ns("xlink:href");
    t.assert_true(n1 == "href" && ns1 == anser::AttrNamespace.XLink, "xlink:href");
    let n2, ns2 = anser::adjust_foreign_attr_ns("xml:lang");
    t.assert_true(n2 == "lang" && ns2 == anser::AttrNamespace.Xml, "xml:lang");
    let n3, ns3 = anser::adjust_foreign_attr_ns("xmlns:xlink");
    t.assert_true(n3 == "xlink" && ns3 == anser::AttrNamespace.Xmlns, "xmlns:xlink");
    let n4, ns4 = anser::adjust_foreign_attr_ns("xmlns");
    t.assert_true(n4 == "xmlns" && ns4 == anser::AttrNamespace.Xmlns, "xmlns");
    let n5, ns5 = anser::adjust_foreign_attr_ns("d");
    t.assert_true(n5 == "d" && ns5 == anser::AttrNamespace.None, "plain attr");

    t.assert_true(anser::is_mathml_text_integration_point(anser::Namespace.MathMl, "mi"), "math mi");
    t.assert_true(!anser::is_mathml_text_integration_point(anser::Namespace.Html, "mi"), "html mi false");
}

fn main() {
    var runner = lit::new_runner("Anser Entities & Foreign Content Tables Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Named & Numeric HTML5 Character References", test_named_and_numeric_entities);
    lit::run_case(runner, "2. SVG & MathML Foreign Adjustments", test_foreign_tables);
    let ok = lit::finish(runner);
    assert(ok);
}
