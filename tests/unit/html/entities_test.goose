// ============================================================================
// entities_test.goose — donor entity and UTF-8 unit assertions
// ============================================================================
//
// WHY
//   #97 imports Anser's 2231-entry entity table and UTF-8 primitives. The
//   donor suite must keep running against the imported copies, not only the
//   donor checkout.
//
// WHAT
//   Replays tests/entities_test.goose (Anser 85c13db) for named/numeric
//   references, attribute ambiguity, missing semicolons, C1 remapping, and
//   malformed UTF-8, plus Turkish/CJK/Arabic round-trips.
//
// WHERE
//   Lives beside src/base/character_encoding/utf8.goose and src/engine/html/entities.goose because Goose only
//   resolves same-directory imports; it is built standalone by `make
//   entities-test` and is not reachable from core/hokka.goose.
//
// RUN  make entities-test
// ============================================================================
import std;
import engine.html.entities;
import engine.html.foreign_content;
import base.character_encoding.utf8;

fn decode_once(src: const u8[:], in_attr: bool) -> u8[>..], i64, bool {
    var out: u8[>..] = [];
    var pos: i64 = 1;
    let ok = decode_char_ref(src, pos, in_attr, out);
    return out, pos, ok;
}

fn test_named_and_numeric_entities() {
    let o1, p1, ok1 = decode_once("&amp;rest", false);
    assert(ok1 && o1[..] == "&" && p1 == 5);

    let o2, p2, ok2 = decode_once("&lt;&gt;", false);
    assert(ok2 && o2[..] == "<" && p2 == 4);

    let o3, p3, ok3 = decode_once("&nbsp;", false);
    assert(ok3 && o3[..] == "\xC2\xA0" && p3 == 6);

    let o4, p4, ok4 = decode_once("&NotEqualTilde;!", false);
    assert(ok4 && p4 == 15 && o4[..] == "\xE2\x89\x82\xCC\xB8");

    let o5, p5, ok5 = decode_once("&nosuchentity;", false);
    assert(!ok5 && p5 == 1 && o5.len == 0);

    let l1, lp1, lok1 = decode_once("&notit;", false);
    assert(lok1 && l1[..] == "\xC2\xAC" && lp1 == 4);

    let l2, lp2, lok2 = decode_once("&notit;", true);
    assert(!lok2 && lp2 == 1 && l2.len == 0);

    let l3, lp3, lok3 = decode_once("&copy=2", true);
    assert(!lok3 && lp3 == 1 && l3.len == 0);

    let l4, lp4, lok4 = decode_once("&copy;=2", true);
    assert(lok4 && l4[..] == "\xC2\xA9" && lp4 == 6);

    let l5, lp5, lok5 = decode_once("&copy&x", true);
    assert(lok5 && l5[..] == "\xC2\xA9" && lp5 == 5);

    let n1, np1, nok1 = decode_once("&#65;", false);
    assert(nok1 && n1[..] == "A" && np1 == 5);

    let n2, np2, nok2 = decode_once("&#x1F600;", false);
    assert(nok2 && n2[..] == "\xF0\x9F\x98\x80" && np2 == 9);

    let n3, _, nok3 = decode_once("&#128;", false);
    assert(nok3 && n3[..] == "\xE2\x82\xAC");

    let n4, _, nok4 = decode_once("&#151;", false);
    assert(nok4 && n4[..] == "\xE2\x80\x94");

    let n5, _, nok5 = decode_once("&#0;", false);
    let n6, _, nok6 = decode_once("&#xD800;", false);
    let n7, _, nok7 = decode_once("&#x110000;", false);
    assert(nok5 && n5[..] == "\xEF\xBF\xBD");
    assert(nok6 && n6[..] == "\xEF\xBF\xBD");
    assert(nok7 && n7[..] == "\xEF\xBF\xBD");
}

fn test_utf8_primitives() {
    // Turkish, CJK and Arabic round-trip through append_utf8.
    var out: u8[>..] = [];
    append_utf8(out, 0x15E); // Ş
    append_utf8(out, 0x131); // ı
    append_utf8(out, 0x4E2D); // 中
    append_utf8(out, 0x6587); // 文
    append_utf8(out, 0x645); // ع
    append_utf8(out, 0x631); // ر
    append_utf8(out, 0x628); // ب
    assert(out[..] == "\xC5\x9E\xC4\xB1\xE4\xB8\xAD\xE6\x96\x87\xD9\x85\xD8\xB1\xD8\xA8");

    // Valid 2/3/4-byte decoding.
    var pos: i64 = 0;
    let c2, ok2 = decode_utf8("\xC5\x9E", pos);
    assert(ok2 && c2 == 0x15E && pos == 2);
    pos = 0;
    let c3, ok3 = decode_utf8("\xE4\xB8\xAD", pos);
    assert(ok3 && c3 == 0x4E2D && pos == 3);
    pos = 0;
    let c4, ok4 = decode_utf8("\xF0\x9F\x98\x80", pos);
    assert(ok4 && c4 == 0x1F600 && pos == 4);

    // Malformed: lone continuation, truncated 3-byte, overlong, surrogate.
    pos = 0;
    let m1, mok1 = decode_utf8("\x80", pos);
    assert(!mok1 && m1 == 0xFFFD && pos == 1);
    pos = 0;
    let m2, mok2 = decode_utf8("\xE4\xB8", pos);
    assert(!mok2 && m2 == 0xFFFD && pos == 2);
    pos = 0;
    let m3, mok3 = decode_utf8("\xC0\xAF", pos);
    assert(!mok3 && m3 == 0xFFFD && pos == 1);
    pos = 0;
    let m4, mok4 = decode_utf8("\xED\xA0\x80", pos);
    assert(!mok4 && m4 == 0xFFFD && pos == 1);
}

// Replays the donor foreign-content table assertions.
fn test_foreign_tables() {
    assert(adjust_svg_tag_name("foreignobject") == "foreignObject");
    assert(adjust_svg_tag_name("lineargradient") == "linearGradient");
    assert(adjust_svg_tag_name("path") == "path");
    assert(adjust_svg_attr_name("viewbox") == "viewBox");
    assert(adjust_svg_attr_name("preserveaspectratio") == "preserveAspectRatio");
    assert(adjust_mathml_attr_name("definitionurl") == "definitionURL");

    let n1, ns1 = adjust_foreign_attr_ns("xlink:href");
    assert(n1 == "href" && ns1 == AttrNamespace.XLink);
    let n2, ns2 = adjust_foreign_attr_ns("xml:lang");
    assert(n2 == "lang" && ns2 == AttrNamespace.Xml);
    let n3, ns3 = adjust_foreign_attr_ns("xmlns:xlink");
    assert(n3 == "xlink" && ns3 == AttrNamespace.Xmlns);
    let n4, ns4 = adjust_foreign_attr_ns("xmlns");
    assert(n4 == "xmlns" && ns4 == AttrNamespace.Xmlns);
    let n5, ns5 = adjust_foreign_attr_ns("d");
    assert(n5 == "d" && ns5 == AttrNamespace.None);

    assert(is_mathml_text_integration_point(Namespace.MathMl, "mi"));
    assert(!is_mathml_text_integration_point(Namespace.Html, "mi"));
}

fn main() {
    test_named_and_numeric_entities();
    test_utf8_primitives();
    test_foreign_tables();
    print("PASS: donor entities, UTF-8 primitives and foreign tables");
}
