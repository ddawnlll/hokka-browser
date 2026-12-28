// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for iterative CSS stylesheet parser, @media/@layer/@supports/@import,
// declaration list parser, document style source collector, and SandboxLimits.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn test_rules_recovery_and_ignored_at_rules(t: lit::T&) {
    var sheet = anser::StyleSheet { .. };
    var sels = anser::SelectorList { .. };
    anser::init_stylesheet(sheet);
    let vp = anser::Viewport { .. };

    let css = "/* leading */\n@keyframes spin { from { opacity: 0; } to { opacity: 1; } }\n@font-face { font-family: Inter; src: url(inter.woff2); }\n@page { margin: 1cm; }\ndiv > ??? { color: red; }\n.card { display: flex; padding: 8px 16px !important; --gap: 4px; }\np { color: var(--fg, #112233);";

    let err = anser::parse_stylesheet(sheet, sels, css, vp);
    t.assert_true(err == anser::AnserError.Ok, "stylesheet parses with error recovery");
    t.assert_eq(sheet.rules.len, 2, "invalid selector rule dropped, valid .card and unclosed p recovered");
    t.assert_eq(sheet.rules[0].decl_len, 3, ".card has 3 decls");
    t.assert_eq(sheet.rules[0].layer_id, anser::LAYER_UNLAYERED, "unlayered rule has LAYER_UNLAYERED");

    let d1 = sheet.decls[sheet.rules[0].decl_start + 1];
    t.assert_true(d1.prop == anser::CssProp.Padding && d1.important, "padding !important parsed");
    let d2 = sheet.decls[sheet.rules[0].decl_start + 2];
    t.assert_true(d2.prop == anser::CssProp.Custom, "--gap custom prop parsed");

    let dp = sheet.decls[sheet.rules[1].decl_start];
    t.assert_true(dp.prop == anser::CssProp.Color && dp.has_var, "p color decl flagged has_var");
}

fn test_media_and_supports_queries(t: lit::T&) {
    let desktop = anser::Viewport {
        width_px:               1280.0,
        height_px:              800.0,
        prefers_dark:           false,
        prefers_reduced_motion: false,
        scripting:              anser::ScriptingMode.Disabled,
    };
    let mobile_dark = anser::Viewport {
        width_px:               375.0,
        height_px:              812.0,
        prefers_dark:           true,
        prefers_reduced_motion: true,
        scripting:              anser::ScriptingMode.Enabled,
    };

    t.assert_true(anser::eval_media_query("screen and (min-width: 768px)", desktop), "desktop >= 768px");
    t.assert_false(anser::eval_media_query("screen and (min-width: 768px)", mobile_dark), "mobile < 768px");
    t.assert_true(anser::eval_media_query("(width >= 800px)", desktop), "range width >= 800px");
    t.assert_true(anser::eval_media_query("(300px <= width <= 500px)", mobile_dark), "double range on mobile");
    t.assert_false(anser::eval_media_query("(300px <= width <= 500px)", desktop), "double range false on desktop");
    t.assert_true(anser::eval_media_query("(prefers-color-scheme: dark)", mobile_dark), "dark mode true");
    t.assert_false(anser::eval_media_query("(prefers-color-scheme: dark)", desktop), "dark mode false");
    t.assert_true(anser::eval_media_query("(prefers-reduced-motion: reduce)", mobile_dark), "reduced motion");
    t.assert_true(anser::eval_media_query("(orientation: landscape)", desktop), "desktop landscape");
    t.assert_true(anser::eval_media_query("(orientation: portrait)", mobile_dark), "mobile portrait");
    t.assert_true(anser::eval_media_query("(scripting: none)", desktop), "scripting none");
    t.assert_true(anser::eval_media_query("(scripting: enabled)", mobile_dark), "scripting enabled");
    t.assert_false(anser::eval_media_query("print", desktop), "print false");
    t.assert_true(anser::eval_media_query("not print", desktop), "not print true");
    t.assert_true(anser::eval_media_query("print, screen and (max-width: 400px)", mobile_dark), "comma OR media");

    t.assert_true(anser::eval_supports_cond("(display: grid)"), "@supports display:grid");
    t.assert_false(anser::eval_supports_cond("(display: bogus-layout)"), "@supports rejects bogus value");
    t.assert_true(anser::eval_supports_cond("not (bogus-prop: 1)"), "@supports not unknown prop");
    t.assert_true(anser::eval_supports_cond("(--accent: #f00)"), "@supports custom prop");
    t.assert_true(anser::eval_supports_cond("selector(:is(a, b))"), "@supports selector(:is)");
    t.assert_false(anser::eval_supports_cond("selector(:bogus-pseudo)"), "@supports rejects invalid selector");
    t.assert_true(
        anser::eval_supports_cond("(display: flex) and ((gap: 8px) or (bogus: 1))"),
        "@supports nested and/or",
    );
}

fn test_layers_and_imports(t: lit::T&) {
    var sheet = anser::StyleSheet { .. };
    var sels = anser::SelectorList { .. };
    anser::init_stylesheet(sheet);
    let vp = anser::Viewport { .. };

    let css = "@layer reset, base, util;\n@import \"a.css\" screen layer(base);\n@import url(\"b.css\");\n@layer util { .u { display: flex; } }\n@layer base { @layer forms { input { color: blue; } } }\n.plain { color: green; }\n@import \"too-late.css\";\n";

    let err = anser::parse_stylesheet(sheet, sels, css, vp);
    t.assert_true(err == anser::AnserError.Ok, "layered + import stylesheet ok");
    t.assert_eq(sheet.imports.len, 2, "only top-level @imports before regular rules extracted");
    let imp0 = sheet.imports[0];
    let imp1 = sheet.imports[1];
    t.assert_true(
        anser::sheet_raw_slice(sheet, imp0.url_start, imp0.url_len) == "a.css",
        "first import url a.css",
    );
    t.assert_true(
        imp0.has_layer && anser::sheet_raw_slice(sheet, imp0.layer_start, imp0.layer_len) == "base",
        "first import layer(base)",
    );
    t.assert_true(
        anser::sheet_raw_slice(sheet, imp0.media_start, imp0.media_len) == "screen",
        "first import media screen",
    );
    t.assert_true(
        anser::sheet_raw_slice(sheet, imp1.url_start, imp1.url_len) == "b.css",
        "second import url b.css",
    );

    t.assert_eq(sheet.rules.len, 3, "3 rules parsed (.u, input, .plain)");
    // Layer order: reset (0), base (1), util (2), base.forms (3) -> util (2) > base (1).
    t.assert_true(sheet.rules[0].layer_id == 2, ".u is in util layer (id 2)");
    t.assert_true(sheet.rules[1].layer_id == 3, "nested base.forms gets its own layer id");
    t.assert_true(sheet.rules[2].layer_id == anser::LAYER_UNLAYERED, ".plain is unlayered");
}

fn test_decl_list_sources_and_limits(t: lit::T&) {
    let lim = anser::SandboxLimits { .. };
    var decls: anser::CssDecl[>..] = [];
    var rbuf:  u8[>..]             = [];
    let derr = anser::parse_declaration_list(
        "color: red !important; --bg: var(--x); margin: 0 10px",
        lim,
        decls,
        rbuf,
    );
    t.assert_true(derr == anser::AnserError.Ok && decls.len == 3, "inline decl list parsed 3 decls");
    t.assert_true(decls[0].prop == anser::CssProp.Color && decls[0].important, "decl 0 important color");
    t.assert_true(decls[1].prop == anser::CssProp.Custom && decls[1].has_var, "decl 1 custom with var()");

    // Review Focus: collect_document_style_sources skips <template><style> and reads <base href>.
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let _ = anser::parse_html(
        doc,
        "<!DOCTYPE html><html><head><base href=\"https://ex.test/app/\"><link rel=\"stylesheet\" href=\"a.css\" media=\"screen\"><style>p { color: red; }</style></head><body><template><style>body { display: none; }</style><link rel=\"stylesheet\" href=\"evil.css\"></template><link rel=\"stylesheet\" href=\"b.css\"></body></html>",
    );
    var sources:   anser::StyleSource[>..] = [];
    var base_href: u8[>..]                 = [];
    let serr = anser::collect_document_style_sources(doc, sources, base_href);
    t.assert_true(serr == anser::AnserError.Ok, "collect_document_style_sources ok");
    t.assert_true(base_href[..] == "https://ex.test/app/", "<base href> extracted");
    t.assert_eq(sources.len, 3, "3 reachable style sources (template skipped)");
    t.assert_true(sources[0].kind == anser::StyleSourceKind.ExternalLink, "source 0 is link a.css");
    t.assert_true(sources[1].kind == anser::StyleSourceKind.InlineStyleTag, "source 1 is inline <style>");
    t.assert_true(sources[2].kind == anser::StyleSourceKind.ExternalLink, "source 2 is link b.css");

    // Fail-closed limits: max_css_rules, max_css_decls, max_css_bytes.
    let vp = anser::Viewport { .. };
    var s_rule = anser::StyleSheet { .. };
    var sels_r = anser::SelectorList { .. };
    anser::init_stylesheet(s_rule, anser::SandboxLimits { max_css_rules: 1 });
    t.assert_true(
        anser::parse_stylesheet(s_rule, sels_r, "a { color: red; } b { color: blue; }", vp)
            == anser::AnserError.CssLimitExceeded,
        "max_css_rules enforced fail-closed",
    );

    var s_decl = anser::StyleSheet { .. };
    var sels_d = anser::SelectorList { .. };
    anser::init_stylesheet(s_decl, anser::SandboxLimits { max_css_decls: 1 });
    t.assert_true(
        anser::parse_stylesheet(s_decl, sels_d, "a { color: red; display: block; }", vp)
            == anser::AnserError.CssLimitExceeded,
        "max_css_decls enforced fail-closed",
    );

    var s_bytes = anser::StyleSheet { .. };
    var sels_b = anser::SelectorList { .. };
    anser::init_stylesheet(s_bytes, anser::SandboxLimits { max_css_bytes: 8 });
    t.assert_true(
        anser::parse_stylesheet(s_bytes, sels_b, "body { color: red; }", vp)
            == anser::AnserError.CssLimitExceeded,
        "max_css_bytes enforced fail-closed",
    );

    // Review Critical #1: unclosed quoted string ending with `\` must not panic OOB.
    var s_esc = anser::StyleSheet { .. };
    var sels_e = anser::SelectorList { .. };
    anser::init_stylesheet(s_esc);
    t.assert_true(
        anser::parse_stylesheet(s_esc, sels_e, "@import \"\\", vp) == anser::AnserError.Ok,
        "unclosed string trailing backslash in @import prelude does not panic",
    );
    var d_esc: anser::CssDecl[>..] = [];
    var b_esc: u8[>..]             = [];
    t.assert_true(
        anser::parse_declaration_list("color:\"\\", lim, d_esc, b_esc) == anser::AnserError.Ok,
        "unclosed string trailing backslash in declaration list does not panic",
    );

    // Tailwind backslash-escaped quotes/brackets in selectors must not swallow subsequent @media rules.
    var s_tw = anser::StyleSheet { .. };
    var sels_tw = anser::SelectorList { .. };
    anser::init_stylesheet(s_tw);
    let tw_vp = anser::Viewport { width_px: 1280.0, .. };
    let tw_css = ".after\\:content-\\[\\'\\'\\]:after{content:\"\"}@media (min-width:640px){.sm\\:w-auto{width:auto}}";
    t.assert_true(
        anser::parse_stylesheet(s_tw, sels_tw, tw_css, tw_vp) == anser::AnserError.Ok,
        "Tailwind escaped quotes/brackets stylesheet parses ok",
    );
    t.assert_eq(s_tw.rules.len, 2, "Tailwind escaped quotes do not swallow @media rule");

    // <noscript> stylesheets are skipped when ScriptingMode.Enabled, included when Disabled.
    let ns_html = "<!DOCTYPE html><html><head><noscript><link rel=\"stylesheet\" href=\"ns.css\"><style>p{color:red}</style></noscript><style>a{color:blue}</style></head><body></body></html>";
    var doc_js = anser::Document { .. };
    let _ = anser::init_document(doc_js);
    let _ = anser::parse_html(doc_js, ns_html, anser::ScriptingMode.Enabled);
    var src_js:  anser::StyleSource[>..] = [];
    var base_js: u8[>..]                 = [];
    t.assert_true(
        anser::collect_document_style_sources(doc_js, src_js, base_js) == anser::AnserError.Ok,
        "collect_document_style_sources scripting-enabled ok",
    );
    t.assert_eq(src_js.len, 1, "noscript stylesheets skipped when scripting enabled");
    t.assert_true(
        src_js[0].kind == anser::StyleSourceKind.InlineStyleTag,
        "only non-noscript <style> collected when scripting enabled",
    );

    var doc_nojs = anser::Document { .. };
    let _ = anser::init_document(doc_nojs);
    let _ = anser::parse_html(doc_nojs, ns_html, anser::ScriptingMode.Disabled);
    var src_nojs:  anser::StyleSource[>..] = [];
    var base_nojs: u8[>..]                 = [];
    t.assert_true(
        anser::collect_document_style_sources(doc_nojs, src_nojs, base_nojs) == anser::AnserError.Ok,
        "collect_document_style_sources scripting-disabled ok",
    );
    t.assert_eq(src_nojs.len, 3, "noscript stylesheets collected when scripting disabled");
}

fn test_media_calc_math_expressions(t: lit::T&) {
    var css_buf: u8[>..] = [];
    css_buf.append("@media (width >= calc(48rem + 2 * 16rem)) { .desk { display: grid; } } ");
    css_buf.append("@media (width >= min(900px, 60rem)) { .minok { color: red; } } ");
    css_buf.append("@media (width <= clamp(600px, 50rem, 1000px)) { .clampok { color: blue; } }");
    let css = css_buf[..];

    var sh1 = anser::StyleSheet { .. };
    var sl1 = anser::SelectorList { .. };
    let e1 = anser::parse_stylesheet(
        sh1,
        sl1,
        css,
        anser::Viewport { width_px: 1280.0, height_px: 800.0 },
    );
    t.assert_true(e1 == anser::AnserError.Ok, "1280px media calc stylesheet ok");
    t.assert_eq(sh1.rules.len, 2, "1280px matches calc(>=1280) and min(>=900), skips clamp(<=800)");

    var sh2 = anser::StyleSheet { .. };
    var sl2 = anser::SelectorList { .. };
    let e2 = anser::parse_stylesheet(
        sh2,
        sl2,
        css,
        anser::Viewport { width_px: 750.0, height_px: 800.0 },
    );
    t.assert_true(e2 == anser::AnserError.Ok, "750px media calc stylesheet ok");
    t.assert_eq(sh2.rules.len, 1, "750px matches only clamp(<=800)");
}

fn test_font_face_parsing(t: lit::T&) {
    var css_buf: u8[>..] = [];
    css_buf.append("@font-face { font-family: Source Sans\\ 3; font-weight: 600; font-style: italic; ");
    css_buf.append("src: url('a.woff2') format('woff2'), url('a.woff') format('woff'); unicode-range: u+00??; } ");
    css_buf.append("@font-face { font-family: 'Source Sans 3'; font-weight: 400 700; ");
    css_buf.append("src: url('c.woff'); unicode-range: u+0400-045f; } ");
    css_buf.append("@font-face { font-family: \"Font Awesome 7 Free\"; font-weight: 900; src: url('fa.woff2'); }");

    var sh = anser::StyleSheet { .. };
    var sl = anser::SelectorList { .. };
    let err = anser::parse_stylesheet(
        sh,
        sl,
        css_buf[..],
        anser::Viewport { width_px: 1280.0, height_px: 800.0 },
    );
    t.assert_true(err == anser::AnserError.Ok, "@font-face stylesheet parsed ok");
    t.assert_eq(sh.font_faces.len, 3, "parsed 3 @font-face descriptors");

    let f0 = sh.font_faces[0];
    let f1 = sh.font_faces[1];
    let f2 = sh.font_faces[2];
    t.assert_eq(f0.family_hash, f1.family_hash, "escaped space matches quoted family hash");
    t.assert_eq(f0.weight, 600, "font-weight 600");
    t.assert_true(f0.italic, "font-style italic");
    t.assert_eq(f0.urange, anser::FONT_URANGE_LATIN, "u+00?? classified as LATIN");
    let u0_s: i64 = f0.url_start;
    t.assert_true(sh.raw_buf[u0_s..u0_s + f0.url_len] == "a.woff", ".woff prioritized over .woff2");
    t.assert_eq(f1.weight, 400, "variable weight range spanning 400 picks 400");
    t.assert_eq(f1.urange, anser::FONT_URANGE_CYRILLIC, "u+0400-045f classified as CYRILLIC");
    t.assert_eq(f2.weight, 900, "FA Solid weight 900");
    t.assert_eq(f2.urange, anser::FONT_URANGE_ALL, "omitted unicode-range defaults to ALL");
}

fn test_property_at_rule_and_font_size_adjust(t: lit::T&) {
    var css_buf: u8[>..] = [];
    css_buf.append("@property --tw-inset-shadow { syntax: \"*\"; inherits: false; initial-value: 0 0 #0000; } ");
    css_buf.append("@property --tw-accent { syntax: \"<color>\"; inherits: true; initial-value: #112233; } ");
    css_buf.append("@font-face { font-family: 'JetBrains Mono'; src: url('jb.woff2'); size-adjust: 95%; } ");
    css_buf.append("@font-face { font-family: 'DefaultFace'; src: url('d.woff2'); }");

    var sh = anser::StyleSheet { .. };
    var sl = anser::SelectorList { .. };
    let err = anser::parse_stylesheet(
        sh,
        sl,
        css_buf[..],
        anser::Viewport { width_px: 1280.0, height_px: 800.0 },
    );
    t.assert_true(err == anser::AnserError.Ok, "@property and size-adjust stylesheet parsed ok");
    t.assert_eq(sh.reg_props.len, 2, "parsed 2 @property descriptors");

    let p0 = sh.reg_props[0];
    let p1 = sh.reg_props[1];
    let n0_s: i64 = p0.name_start;
    let v0_s: i64 = p0.val_start;
    t.assert_true(sh.raw_buf[n0_s..n0_s + p0.name_len] == "--tw-inset-shadow", "first @property name");
    t.assert_true(p0.has_initial && !p0.inherits, "first @property inherits: false with initial-value");
    t.assert_true(sh.raw_buf[v0_s..v0_s + p0.val_len] == "0 0 #0000", "first @property initial-value");
    t.assert_true(p1.has_initial && p1.inherits, "second @property inherits: true with initial-value");

    t.assert_eq(sh.font_faces.len, 2, "parsed 2 @font-face descriptors");
    t.assert_true(sh.font_faces[0].size_adjust > 0.94 && sh.font_faces[0].size_adjust < 0.96, "size-adjust: 95%");
    t.assert_true(sh.font_faces[1].size_adjust > 0.99 && sh.font_faces[1].size_adjust < 1.01, "default size-adjust 1.0");
}

fn test_css_nesting_and_container_at_rules(t: lit::T&) {
    var css_buf: u8[>..] = [];
    css_buf.append(".card { color: #111111; ");
    css_buf.append("  &.active { color: #222222; } ");
    css_buf.append("  & > .title { font-weight: 700; } ");
    css_buf.append("  span { opacity: 0.5; } ");
    css_buf.append("  @media (min-width: 800px) { width: 320px; } ");
    css_buf.append("  color: #333333; ");
    css_buf.append("} ");
    css_buf.append("a, button { &:hover { opacity: 0.8; } } ");
    css_buf.append("@container card (min-width: 300px) { .body { display: flex; } }");

    var sh = anser::StyleSheet { .. };
    var sl = anser::SelectorList { .. };
    let err = anser::parse_stylesheet(
        sh,
        sl,
        css_buf[..],
        anser::Viewport { width_px: 1280.0, height_px: 800.0 },
    );
    t.assert_true(err == anser::AnserError.Ok, "nested CSS and @container parsed cleanly");
    t.assert_eq(sh.rules.len, 8, "expected 8 desugared + scoped rules in source order");
    t.assert_eq(sh.container_conds.len, 1, "expected 1 preserved @container condition");
    t.assert_eq(sh.container_conds[0].name_hash, anser::fnv1a_bytes("card"), "@container name_hash matches card");
    t.assert_true(sh.rules[7].container_idx == 0, "@container rule stamped with container_idx 0");
    t.assert_true(sh.rules[0].order < sh.rules[1].order, "outer pre-decls order < inner rule");
    t.assert_true(sh.rules[1].order < sh.rules[5].order, "inner rule order < outer trailing decls");

    t.assert_true(anser::eval_container_query("card (min-width: 300px)", anser::Viewport { width_px: 400.0 }), "eval_container_query matches 400px");
    t.assert_false(anser::eval_container_query("card (min-width: 300px)", anser::Viewport { width_px: 200.0 }), "eval_container_query rejects 200px");

    // Deep >16 nesting must be capped cleanly without overflow or crash.
    var deep: u8[>..] = [];
    for _ in 20 { deep.append(".a { "); }
    deep.append("color: red;");
    for _ in 20 { deep.append(" }"); }
    var dsh = anser::StyleSheet { .. };
    var dsl = anser::SelectorList { .. };
    let derr = anser::parse_stylesheet(dsh, dsl, deep[..], anser::Viewport { .. });
    t.assert_true(derr == anser::AnserError.Ok, "deep >16 CSS nesting caps fail-closed cleanly");
    t.assert_true(dsh.rules.len <= 16, "depth capped at MAX_NEST_DEPTH");
}

fn main() {
    var runner = lit::new_runner("Anser CSS Stylesheet, At-Rules & Source Collector Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Style Rules, Error Recovery & Ignored At-Rules", test_rules_recovery_and_ignored_at_rules);
    lit::run_case(runner, "2. @media & @supports Query Evaluation", test_media_and_supports_queries);
    lit::run_case(runner, "3. @layer Ordering & Top-Level @import", test_layers_and_imports);
    lit::run_case(runner, "4. Declaration List, Style Sources & Limits", test_decl_list_sources_and_limits);
    lit::run_case(runner, "5. Media Queries Level 4 calc()/min()/clamp()", test_media_calc_math_expressions);
    lit::run_case(runner, "6. @font-face Descriptors, Priority & Unicode-Range", test_font_face_parsing);
    lit::run_case(runner, "7. @property Registration & @font-face size-adjust", test_property_at_rule_and_font_size_adjust);
    lit::run_case(runner, "8. CSS Nesting (&, At-Rules, Depth Cap) & @container Preservation", test_css_nesting_and_container_at_rules);
    let ok = lit::finish(runner);
    assert(ok);
}
