// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for WHATWG 13.2.5 HTML5 state-machine tokenizer.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn test_tags_attrs_and_entities(t: lit::T&) {
    var tok = anser::Tokenizer { .. };
    anser::init_tokenizer(tok);
    let html: const u8[:] = "<DIV id=\"main\" class='a b' data-x=42 disabled id=\"dup\" />hi</div>";

    let k1, e1 = anser::next_token(tok, html);
    t.assert_true(e1 == anser::AnserError.Ok && k1 == anser::TokKind.StartTag, "StartTag");
    t.assert_true(tok.name_buf[..] == "div", "tag lowercased");
    t.assert_true(tok.self_closing, "self_closing set");
    t.assert_eq(tok.attrs.len, 4, "duplicate id deduplicated to 4 attrs");
    t.assert_true(anser::tok_attr_name(tok, 0) == "id" && anser::tok_attr_val(tok, 0) == "main", "first id kept");
    t.assert_true(anser::tok_attr_name(tok, 1) == "class" && anser::tok_attr_val(tok, 1) == "a b", "single-quoted attr");
    t.assert_true(anser::tok_attr_name(tok, 2) == "data-x" && anser::tok_attr_val(tok, 2) == "42", "unquoted attr");
    t.assert_true(anser::tok_attr_name(tok, 3) == "disabled" && anser::tok_attr_val(tok, 3) == "", "boolean attr");

    let k2, e2 = anser::next_token(tok, html);
    t.assert_true(e2 == anser::AnserError.Ok && k2 == anser::TokKind.Character, "Character");
    t.assert_true(tok.text_buf[..] == "hi", "character payload");

    let k3, e3 = anser::next_token(tok, html);
    t.assert_true(e3 == anser::AnserError.Ok && k3 == anser::TokKind.EndTag, "EndTag");
    t.assert_true(tok.name_buf[..] == "div", "end tag name");

    let k4, e4 = anser::next_token(tok, html);
    t.assert_true(e4 == anser::AnserError.Ok && k4 == anser::TokKind.Eof, "Eof");

    var tok2 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok2);
    let html2: const u8[:] = "<a href=\"/?a=1&copy=2&amp;b=3\">1 < 2 &amp; &copy</a>";
    let a1, _ = anser::next_token(tok2, html2);
    t.assert_true(a1 == anser::TokKind.StartTag, "a start");
    t.assert_true(anser::tok_attr_val(tok2, 0) == "/?a=1&copy=2&b=3", "attr entity boundary respected");

    let a2, _ = anser::next_token(tok2, html2);
    t.assert_true(a2 == anser::TokKind.Character, "text");
    t.assert_true(tok2.text_buf[..] == "1 < 2 & \xC2\xA9", "non-tag < and data entities decoded");
}

fn test_raw_rcdata_script_comments_doctype(t: lit::T&) {
    // RCDATA (<title>) decodes entities, ignores inner tags, closes on </title>.
    var tok1 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok1);
    anser::set_last_start_tag(tok1, "title");
    anser::set_tokenizer_state(tok1, anser::TokState.RcData);
    let src1: const u8[:] = "<b>a &amp; b</b></TITLE>";
    let k1, _ = anser::next_token(tok1, src1);
    t.assert_true(k1 == anser::TokKind.Character && tok1.text_buf[..] == "<b>a & b</b>", "RCDATA text");
    let k2, _ = anser::next_token(tok1, src1);
    t.assert_true(k2 == anser::TokKind.EndTag && tok1.name_buf[..] == "title", "RCDATA end tag");

    // RAWTEXT (<style>) keeps entities literal.
    var tok2 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok2);
    anser::set_last_start_tag(tok2, "style");
    anser::set_tokenizer_state(tok2, anser::TokState.RawText);
    let src2: const u8[:] = "a < b &amp;</style>";
    let k3, _ = anser::next_token(tok2, src2);
    t.assert_true(k3 == anser::TokKind.Character && tok2.text_buf[..] == "a < b &amp;", "RAWTEXT literal");
    let k4, _ = anser::next_token(tok2, src2);
    t.assert_true(k4 == anser::TokKind.EndTag && tok2.name_buf[..] == "style", "RAWTEXT end tag");

    // ScriptData double-escaped: `<!--<script></script>-->` must not close outer script early.
    var tok3 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok3);
    anser::set_last_start_tag(tok3, "script");
    anser::set_tokenizer_state(tok3, anser::TokState.ScriptData);
    let src3: const u8[:] = "<!-- <script>x</script> --></script>";
    let k5, _ = anser::next_token(tok3, src3);
    t.assert_true(k5 == anser::TokKind.Character, "ScriptData text");
    t.assert_true(tok3.text_buf[..] == "<!-- <script>x</script> -->", "double-escaped script preserved");
    let k6, _ = anser::next_token(tok3, src3);
    t.assert_true(k6 == anser::TokKind.EndTag && tok3.name_buf[..] == "script", "outer script closes");

    // CDATA allowed in foreign content.
    var tok4 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok4);
    tok4.allow_cdata = true;
    let k7, _ = anser::next_token(tok4, "<![CDATA[a<b]]>");
    t.assert_true(k7 == anser::TokKind.Character && tok4.text_buf[..] == "a<b", "CDATA character text");

    // Comments, bogus comments, and DOCTYPE.
    var tok = anser::Tokenizer { .. };
    anser::init_tokenizer(tok);
    let html: const u8[:] = "<!DOCTYPE html PUBLIC \"-//W3C//DTD HTML 4.01//EN\" \"http://example.com\"><!-- ok --><!--><!---><?pi?>";

    let c1, _ = anser::next_token(tok, html);
    t.assert_true(c1 == anser::TokKind.Doctype && tok.name_buf[..] == "html" && !tok.force_quirks, "DOCTYPE html");
    t.assert_true(tok.has_pub_id && tok.pub_id_buf[..] == "-//W3C//DTD HTML 4.01//EN", "DOCTYPE public id");
    t.assert_true(tok.has_sys_id && tok.sys_id_buf[..] == "http://example.com", "DOCTYPE system id");

    let c2, _ = anser::next_token(tok, html);
    t.assert_true(c2 == anser::TokKind.Comment && tok.text_buf[..] == " ok ", "normal comment");
    let c3, _ = anser::next_token(tok, html);
    t.assert_true(c3 == anser::TokKind.Comment && tok.text_buf[..] == "", "abrupt <!-->");
    let c4, _ = anser::next_token(tok, html);
    t.assert_true(c4 == anser::TokKind.Comment && tok.text_buf[..] == "", "abrupt <!--->");
    let c5, _ = anser::next_token(tok, html);
    t.assert_true(c5 == anser::TokKind.Comment && tok.text_buf[..] == "?pi?", "bogus PI comment");
}

fn test_utf8_crlf_nul_and_limits(t: lit::T&) {
    // Review Focus: invalid UTF-8 bytes [0xFF, 0xC3, 0x28] -> U+FFFD, U+FFFD, '('
    var bad: u8[>..] = [];
    bad.push(0xFF);
    bad.push(0xC3);
    bad.push(0x28);
    bad.push('\r');
    bad.push('\n');
    bad.push('x');
    bad.push('\r');
    bad.push('y');
    var tok = anser::Tokenizer { .. };
    anser::init_tokenizer(tok);
    let k1, e1 = anser::next_token(tok, bad[..]);
    t.assert_true(e1 == anser::AnserError.Ok && k1 == anser::TokKind.Character, "bad UTF-8 tokenized");
    t.assert_true(tok.text_buf[..] == "\xEF\xBF\xBD\xEF\xBF\xBD(\nx\ny", "invalid UTF-8 -> U+FFFD and CRLF/CR -> LF");

    // NUL in comment replaced with U+FFFD.
    var nul_comment: u8[>..] = [];
    nul_comment.append("<!--a");
    nul_comment.push(0);
    nul_comment.append("b-->");
    var tok2 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok2);
    let k2, _ = anser::next_token(tok2, nul_comment[..]);
    t.assert_true(k2 == anser::TokKind.Comment && tok2.text_buf[..] == "a\xEF\xBF\xBDb", "NUL in comment -> U+FFFD");

    // TokenLimitExceeded
    var lim = anser::SandboxLimits { .. };
    lim.max_tokens = 2;
    var tok3 = anser::Tokenizer { .. };
    anser::init_tokenizer(tok3, lim);
    let src: const u8[:] = "<a><b><c>";
    let _, te1 = anser::next_token(tok3, src);
    let _, te2 = anser::next_token(tok3, src);
    let _, te3 = anser::next_token(tok3, src);
    t.assert_true(te1 == anser::AnserError.Ok && te2 == anser::AnserError.Ok, "2 tokens ok");
    t.assert_true(te3 == anser::AnserError.TokenLimitExceeded, "3rd token exceeds max_tokens");

    // Important #5: ScriptData overlapping `<!-->` and `<!--->` exit escaped state immediately.
    var tok_sc = anser::Tokenizer { .. };
    anser::init_tokenizer(tok_sc);
    anser::set_last_start_tag(tok_sc, "script");
    anser::set_tokenizer_state(tok_sc, anser::TokState.ScriptData);
    let sc_src: const u8[:] = "<!--><script>x</script><p>after</p>";
    let sk1, se1 = anser::next_token(tok_sc, sc_src);
    t.assert_true(se1 == anser::AnserError.Ok && sk1 == anser::TokKind.Character, "script <!--> text");
    t.assert_true(tok_sc.text_buf[..] == "<!--><script>x", "<!--> exits escaped so first </script> closes");
    let sk2, se2 = anser::next_token(tok_sc, sc_src);
    t.assert_true(se2 == anser::AnserError.Ok && sk2 == anser::TokKind.EndTag && tok_sc.name_buf[..] == "script", "closes on first </script>");

    // Important #4: Tokenizer enforces max_attrs and max_text_bytes ceilings fail-closed.
    var lim_a = anser::SandboxLimits { .. };
    lim_a.max_attrs = 2;
    var tok_a = anser::Tokenizer { .. };
    anser::init_tokenizer(tok_a, lim_a);
    let _, ea = anser::next_token(tok_a, "<div a=1 b=2 c=3>");
    t.assert_true(ea == anser::AnserError.AttrLimitExceeded, "tokenizer enforces max_attrs");

    var lim_t = anser::SandboxLimits { .. };
    lim_t.max_text_bytes = 8;
    var tok_t = anser::Tokenizer { .. };
    anser::init_tokenizer(tok_t, lim_t);
    let _, et = anser::next_token(tok_t, "<!-- 1234567890 -->");
    t.assert_true(et == anser::AnserError.TextLimitExceeded, "tokenizer enforces max_text_bytes in comments");
}

fn main() {
    var runner = lit::new_runner("Anser WHATWG HTML5 Tokenizer Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Tags, Attrs & Entities", test_tags_attrs_and_entities);
    lit::run_case(runner, "2. RCDATA, RAWTEXT, ScriptData, Comments & DOCTYPE", test_raw_rcdata_script_comments_doctype);
    lit::run_case(runner, "3. UTF-8, CRLF, NUL & Token Limits", test_utf8_crlf_nul_and_limits);
    let ok = lit::finish(runner);
    assert(ok);
}
