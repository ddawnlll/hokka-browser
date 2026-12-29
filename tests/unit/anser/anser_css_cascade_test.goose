// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for Cascade Level 5, UA default stylesheet, rule bucketing,
// inheritance, em/rem units, shorthands, var(), and StyleTree computation.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn parse_html_doc(html: const u8[:], doc: anser::Document&) {
    let _ = anser::init_document(doc);
    let err = anser::parse_html(doc, html);
    assert(err == anser::AnserError.Ok);
}

fn find_id(doc: const anser::Document&, sel: const u8[:]) -> u32 {
    let nid, err = anser::query_selector(doc, doc.doc_node, sel);
    assert(err == anser::AnserError.Ok && nid != anser::NODE_NONE);
    return nid;
}

fn test_ua_defaults(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><title>T</title><script id=\"sc\">1</script></head><body id=\"b1\"><h1 id=\"h1\">Head</h1><div id=\"hid\" hidden>X</div><details><summary id=\"sum1\">S</summary><p id=\"closed-p\">C</p></details><details open><summary>S2</summary><p id=\"open-p\">O</p></details><dialog id=\"dclosed\">D</dialog><dialog id=\"dopen\" open>D2</dialog><table><tr id=\"tr1\"><td id=\"td1\">A</td></tr></table><ul id=\"ul1\"><li id=\"li1\"><em id=\"em1\">i</em><ul id=\"ul2\"><li>sub</li></ul></li></ul><pre id=\"pre1\">x</pre><button id=\"btn1\">B</button></body></html>",
        doc,
    );

    var styles = anser::StyleTree { .. };
    let vp = anser::Viewport { .. };
    let err = anser::compute_document_styles(doc, vp, styles);
    t.assert_true(err == anser::AnserError.Ok, "compute_document_styles ok");

    let body_n = find_id(doc, "#b1");
    let head_n = find_id(doc, "head");
    let sc_n = find_id(doc, "#sc");
    let hid_n = find_id(doc, "#hid");
    let closed_p = find_id(doc, "#closed-p");
    let open_p = find_id(doc, "#open-p");
    let dclosed = find_id(doc, "#dclosed");
    let dopen = find_id(doc, "#dopen");
    let h1_n = find_id(doc, "#h1");
    let td_n = find_id(doc, "#td1");
    let ul1_n = find_id(doc, "#ul1");
    let ul2_n = find_id(doc, "#ul2");
    let li_n = find_id(doc, "#li1");
    let em_n = find_id(doc, "#em1");
    let pre_n = find_id(doc, "#pre1");
    let btn_n = find_id(doc, "#btn1");

    t.assert_true(styles.nodes[head_n].display == anser::CssDisplay.None, "<head> display:none");
    t.assert_true(styles.nodes[sc_n].display == anser::CssDisplay.None, "<script> display:none");
    t.assert_true(styles.nodes[hid_n].display == anser::CssDisplay.None, "[hidden] display:none");
    t.assert_true(styles.nodes[closed_p].display == anser::CssDisplay.None, "closed <details> body display:none");
    t.assert_true(styles.nodes[open_p].display == anser::CssDisplay.Block, "open <details> body display:block");
    t.assert_true(styles.nodes[dclosed].display == anser::CssDisplay.None, "closed <dialog> display:none");
    t.assert_true(styles.nodes[dopen].display == anser::CssDisplay.Block, "open <dialog> display:block");
    t.assert_true(
        styles.nodes[h1_n].display == anser::CssDisplay.Block
            && styles.nodes[h1_n].font_size_px == 32.0
            && styles.nodes[h1_n].font_weight == 700
            && styles.nodes[h1_n].margin_top.kind == anser::LengthKind.Px
            && styles.nodes[h1_n].margin_top.val > 21.0
            && styles.nodes[h1_n].margin_top.val < 22.0,
        "<h1> block 32px bold 0.67em vertical margins",
    );
    t.assert_true(
        styles.nodes[body_n].margin_top.kind == anser::LengthKind.Px
            && styles.nodes[body_n].margin_top.val == 8.0
            && styles.nodes[body_n].margin_left.val == 8.0,
        "<body> UA 8px margin",
    );
    t.assert_true(
        styles.nodes[open_p].margin_top.kind == anser::LengthKind.Px
            && styles.nodes[open_p].margin_top.val == 16.0
            && styles.nodes[open_p].margin_bottom.val == 16.0,
        "<p> UA 1em vertical margin",
    );
    t.assert_true(
        styles.nodes[ul1_n].margin_top.val == 16.0
            && styles.nodes[ul1_n].padding_left.val == 40.0
            && styles.nodes[ul2_n].margin_top.val == 0.0
            && styles.nodes[ul2_n].padding_left.val == 40.0,
        "<ul> UA 40px padding and nested 0 vertical margin",
    );
    t.assert_true(
        styles.nodes[btn_n].padding_top.val == 1.0 && styles.nodes[btn_n].padding_left.val == 6.0,
        "<button> UA 1px 6px padding",
    );
    t.assert_true(styles.nodes[td_n].display == anser::CssDisplay.TableCell, "<td> table-cell");
    t.assert_true(styles.nodes[li_n].display == anser::CssDisplay.ListItem, "<li> list-item");
    t.assert_true(styles.nodes[em_n].font_style == anser::CssFontStyle.Italic, "<em> italic");
    t.assert_true(styles.nodes[pre_n].white_space == anser::CssWhiteSpace.Pre, "<pre> white-space:pre");
}

fn test_cascade_level5_layers_and_specificity(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>@layer base, util; @layer base { #n1 { color: #110000; } #i1 { color: #220000 !important; } } @layer util { #n1 { color: #001100; } #i1 { color: #002200 !important; } #i2 { color: #003300 !important; } } #n2 { color: #000011; } @layer util { #n2 { color: #000022; } } #i2 { color: #330000 !important; } span { color: #444444; } .c { color: #555555; } #sp { color: #666666; } #imp { color: #777777 !important; } #pe::before { display: none; }</style></head><body><p id=\"n1\">1</p><p id=\"n2\">2</p><p id=\"i1\">3</p><p id=\"i2\">4</p><span id=\"sp\" class=\"c\">5</span><p id=\"inl\" style=\"color: #888888\">6</p><p id=\"imp\" style=\"color: #999999\">7</p><p id=\"pe\">8</p></body></html>",
        doc,
    );

    var styles = anser::StyleTree { .. };
    let vp = anser::Viewport { .. };
    let err = anser::compute_document_styles(doc, vp, styles);
    t.assert_true(err == anser::AnserError.Ok, "cascade styles ok");

    // Review Focus: Cascade Level 5 @layer normal vs !important inversion.
    t.assert_eq(styles.nodes[find_id(doc, "#n1")].color.rgba, 0x001100FF, "normal: util beats base");
    t.assert_eq(styles.nodes[find_id(doc, "#n2")].color.rgba, 0x000011FF, "normal: unlayered beats util");
    t.assert_eq(styles.nodes[find_id(doc, "#i1")].color.rgba, 0x220000FF, "!important: base beats util");
    t.assert_eq(styles.nodes[find_id(doc, "#i2")].color.rgba, 0x003300FF, "!important: util beats unlayered");

    // Specificity and inline style precedence.
    t.assert_eq(styles.nodes[find_id(doc, "#sp")].color.rgba, 0x666666FF, "#id beats .class and tag");
    t.assert_eq(styles.nodes[find_id(doc, "#inl")].color.rgba, 0x888888FF, "inline style beats author normal");
    t.assert_eq(styles.nodes[find_id(doc, "#imp")].color.rgba, 0x777777FF, "author !important beats inline normal");
    t.assert_true(styles.nodes[find_id(doc, "#pe")].display == anser::CssDisplay.Block, "::before display:none does not hide real <p>");
}

fn test_inheritance_units_vars_and_shorthands(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html style=\"font-size: 20px\"><body><div id=\"par\" style=\"color: #123456; visibility: hidden; font-size: 1.5em; --sp: 12px;\"><div id=\"ch\" style=\"visibility: visible; padding: var(--sp); margin: 10px 20px; width: 2em; height: 2rem; border: 2px solid #0000ff; flex: 1 0 auto; gap: 8px 12px; background: #eeeeee; inset: 4px; overflow: hidden auto; border-radius: 6px;\">x</div><div id=\"rev\" style=\"display: flex; display: revert; color: unset;\">r</div></div></body></html>",
        doc,
    );

    var styles = anser::StyleTree { .. };
    let vp = anser::Viewport { .. };
    let err = anser::compute_document_styles(doc, vp, styles);
    t.assert_true(err == anser::AnserError.Ok, "inheritance + shorthands ok");

    let par = styles.nodes[find_id(doc, "#par")];
    let ch = styles.nodes[find_id(doc, "#ch")];
    let rev = styles.nodes[find_id(doc, "#rev")];

    t.assert_true(par.font_size_px == 30.0, "parent 1.5em of 20px root = 30px");
    t.assert_eq(ch.color.rgba, 0x123456FF, "child inherits color");
    t.assert_true(ch.visibility == anser::CssVisibility.Visible, "child overrides visibility:visible");
    t.assert_true(ch.font_size_px == 30.0, "child inherits font-size 30px");
    t.assert_true(ch.width.kind == anser::LengthKind.Px && ch.width.val == 60.0, "2em on width = 2 * 30px = 60px");
    t.assert_true(ch.height.kind == anser::LengthKind.Px && ch.height.val == 40.0, "2rem on height = 2 * 20px = 40px");
    t.assert_true(
        ch.padding_top.val == 12.0 && ch.padding_left.val == 12.0,
        "padding: var(--sp) expanded shorthand -> 12px",
    );
    t.assert_true(
        ch.margin_top.val == 10.0 && ch.margin_right.val == 20.0
            && ch.margin_bottom.val == 10.0 && ch.margin_left.val == 20.0,
        "margin 2-value shorthand",
    );
    t.assert_true(
        ch.border_top_width_px == 2.0 && ch.border_top_style == anser::CssBorderStyle.Solid
            && ch.border_top_color.rgba == 0x0000FFFF,
        "border shorthand",
    );
    t.assert_true(
        ch.flex_grow == 1.0 && ch.flex_shrink == 0.0 && ch.flex_basis.kind == anser::LengthKind.Auto,
        "flex: 1 0 auto shorthand",
    );
    t.assert_true(ch.row_gap.val == 8.0 && ch.column_gap.val == 12.0, "gap 2-value shorthand");
    t.assert_eq(ch.background_color.rgba, 0xEEEEEEFF, "background shorthand color");
    t.assert_true(ch.top.val == 4.0 && ch.left.val == 4.0, "inset shorthand");
    t.assert_true(
        ch.overflow_x == anser::CssOverflow.Hidden && ch.overflow_y == anser::CssOverflow.Auto,
        "overflow 2-value shorthand",
    );
    t.assert_true(ch.border_top_left_radius_px == 6.0 && ch.border_bottom_right_radius_px == 6.0, "border-radius shorthand");
    t.assert_true(rev.display == anser::CssDisplay.Block && rev.color.rgba == 0x123456FF, "revert restores UA block and unset inherits color");
}

fn test_template_isolation_media_external_and_format(t: lit::T&) {
    // Review Focus: <template><style>body { display: none }</style></template> must NOT hide <body>.
    var doc = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>@media (max-width: 600px) { .resp { display: none; } }</style></head><body><template><style>body { display: none !important; }</style></template><div id=\"r\" class=\"resp\">Hi</div></body></html>",
        doc,
    );

    let ext_css = "#r { color: #ff0000; }";
    var ext_sheets: anser::ExternalStyleSheet[..2] = [];
    ext_sheets.push(anser::ExternalStyleSheet {
        css_start:    0,
        css_len:      ext_css.len as! u32,
        source_order: 0,
    });

    var s_desk = anser::StyleTree { .. };
    let err1 = anser::compute_styles(
        doc,
        ext_css,
        ext_sheets[..],
        anser::Viewport { width_px: 1280.0, height_px: 800.0 },
        s_desk,
    );
    t.assert_true(err1 == anser::AnserError.Ok, "desktop compute_styles ok");
    let body_n = find_id(doc, "body");
    let r_n = find_id(doc, "#r");
    t.assert_true(s_desk.nodes[body_n].display == anser::CssDisplay.Block, "template <style> did not hide <body>");
    t.assert_true(s_desk.nodes[r_n].display == anser::CssDisplay.Block, ".resp visible on desktop");
    t.assert_eq(s_desk.nodes[r_n].color.rgba, 0xFF0000FF, "external stylesheet applied");

    var s_mob = anser::StyleTree { .. };
    let err2 = anser::compute_styles(
        doc,
        ext_css,
        ext_sheets[..],
        anser::Viewport { width_px: 375.0, height_px: 812.0 },
        s_mob,
    );
    t.assert_true(err2 == anser::AnserError.Ok, "mobile compute_styles ok");
    t.assert_true(s_mob.nodes[r_n].display == anser::CssDisplay.None, ".resp hidden on mobile @media");

    var fmt_out: u8[>..] = [];
    let ferr = anser::format_computed_style(s_desk, r_n, fmt_out);
    t.assert_true(ferr == anser::AnserError.Ok && fmt_out.len > 0, "format_computed_style emitted text");
}

fn test_review_regressions(t: lit::T&) {
    let vp = anser::Viewport { .. };

    // Review Critical #3: nested @layer ordering (base.forms < base < util) + anonymous @layer across <style> tags.
    var doc1 = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>@layer base, util; @layer base { @layer forms { #x { color: #0000ff; } #y { color: #0000ff; } } #x { color: #00ff00; } #y { color: #00ff00; } } @layer util { #x { color: #ff0000; } }</style><style>@layer { #z { color: #111111; } } @layer mid { #z { color: #222222; } }</style><style>@layer { #z { color: #333333; } }</style></head><body><p id=\"x\">x</p><p id=\"y\">y</p><p id=\"z\">z</p></body></html>",
        doc1,
    );
    var st1 = anser::StyleTree { .. };
    t.assert_true(anser::compute_document_styles(doc1, vp, st1) == anser::AnserError.Ok, "nested layers ok");
    t.assert_eq(st1.nodes[find_id(doc1, "#x")].color.rgba, 0xFF0000FF, "util beats base and base.forms");
    t.assert_eq(st1.nodes[find_id(doc1, "#y")].color.rgba, 0x00FF00FF, "base unlayered beats base.forms");
    t.assert_eq(st1.nodes[find_id(doc1, "#z")].color.rgba, 0x333333FF, "second anonymous @layer is distinct and beats mid");

    // Review Critical #4 & Important #3: forward custom prop refs, self-cycle invalidation, guaranteed-invalid var() -> unset.
    var doc2 = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>:root { --primary: var(--blue); --blue: #0066ff; --d: block; } #fwd { color: var(--primary); } #cyc { --d: var(--d); display: var(--d, none); } div.g { display: none; } div.gshow { display: var(--missing); } #wide { z-index: 9; z-index: initial; }</style></head><body><p id=\"fwd\">f</p><div id=\"cyc\">c</div><div id=\"gi\" class=\"g gshow\">g</div><div id=\"wide\">w</div></body></html>",
        doc2,
    );
    var st2 = anser::StyleTree { .. };
    t.assert_true(anser::compute_document_styles(doc2, vp, st2) == anser::AnserError.Ok, "var review cases ok");
    t.assert_eq(st2.nodes[find_id(doc2, "#fwd")].color.rgba, 0x0066FFFF, "forward --primary: var(--blue) resolves");
    t.assert_true(st2.nodes[find_id(doc2, "#cyc")].display == anser::CssDisplay.None, "self-cycle --d: var(--d) falls back to none");
    t.assert_true(st2.nodes[find_id(doc2, "#gi")].display == anser::CssDisplay.Inline, "guaranteed-invalid display: var(--missing) resets to unset (inline)");
    t.assert_true(st2.nodes[find_id(doc2, "#wide")].z_index_auto, "z-index: initial resets z_index_auto");

    // Review Important #1 & #2 & Critical #1 & Minor #3: <svg> tag bucket, font shorthand 24px/1.5 + em, huge length format, trailing backslash var.
    var doc3 = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>svg { display: none; } #fsh { font: bold 24px/1.5 sans-serif; padding-top: 1em; width: 1e25px; } :root { --q: \"; --bs: \\; } #esc { background: var(--q) var(--bs); }</style></head><body><svg id=\"sv\"></svg><div id=\"fsh\">f</div><div id=\"esc\">e</div></body></html>",
        doc3,
    );
    var st3 = anser::StyleTree { .. };
    t.assert_true(anser::compute_document_styles(doc3, vp, st3) == anser::AnserError.Ok, "svg/font/esc styles ok");
    t.assert_true(st3.nodes[find_id(doc3, "#sv")].display == anser::CssDisplay.None, "svg tag bucket matches <svg>");
    let fsh_n = find_id(doc3, "#fsh");
    t.assert_true(
        st3.nodes[fsh_n].font_weight == 700 && st3.nodes[fsh_n].font_size_px == 24.0
            && st3.nodes[fsh_n].line_height == 1.5 && st3.nodes[fsh_n].padding_top.val == 24.0,
        "font shorthand sets size/line-height and feeds Pass 2 em units",
    );
    var huge_fmt: u8[>..] = [];
    t.assert_true(anser::format_computed_style(st3, fsh_n, huge_fmt) == anser::AnserError.Ok, "format_computed_style handles huge 1e25px safely");

    // Review Critical #3: anonymous `@import ... layer;` (has_layer=true, layer_len=0) loses to unlayered author rule.
    var doc4 = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>p { color: #00aa00; }</style></head><body><p id=\"al\">a</p></body></html>",
        doc4,
    );
    let anon_css = "#al { color: #aa0000; }";
    var anon_ext: anser::ExternalStyleSheet[..1] = [];
    anon_ext.push(anser::ExternalStyleSheet {
        css_start:    0,
        css_len:      anon_css.len as! u32,
        has_layer:    true,
        source_order: 1,
    });
    var st4 = anser::StyleTree { .. };
    t.assert_true(
        anser::compute_styles(doc4, anon_css, anon_ext[..], vp, st4) == anser::AnserError.Ok,
        "anonymous layered external sheet ok",
    );
    t.assert_eq(
        st4.nodes[find_id(doc4, "#al")].color.rgba,
        0x00AA00FF,
        "anonymous @import layer loses to unlayered author rule despite higher specificity",
    );
}

fn test_background_image_and_pseudo_elements(t: lit::T&) {
    var doc = anser::Document { .. };
    parse_html_doc(
        "<!DOCTYPE html><html><head><style>#logo:before { content: \"\"; display: inline-block; width: 74px; height: 24px; background-image: url(https://example.com/logo.svg); background-size: contain; background-repeat: no-repeat; background-position: 50%; } #badge::after { content: \"NEW\"; color: #cc0000; } #none::before { content: none; width: 20px; } #sh { background: #112233 url('https://example.com/bg.png') no-repeat center; }</style></head><body><span id=\"logo\"></span><span id=\"badge\"></span><span id=\"none\"></span><div id=\"sh\"></div></body></html>",
        doc,
    );
    var st = anser::StyleTree { .. };
    let vp = anser::Viewport { width_px: 1280.0, height_px: 800.0 };
    t.assert_true(anser::compute_document_styles(doc, vp, st) == anser::AnserError.Ok, "pseudo & bg styles ok");

    let logo_n = find_id(doc, "#logo");
    let before_id = st.before_style[logo_n];
    t.assert_true(before_id != anser::NODE_NONE && before_id >= doc.nodes.len, "#logo:before generated pseudo style");
    let bst = st.nodes[before_id];
    t.assert_true(bst.has_content && bst.content_len == 0, "content: \"\" sets has_content with 0 text bytes");
    t.assert_true(bst.display == anser::CssDisplay.InlineBlock && bst.width.val == 74.0 && bst.height.val == 24.0, "pseudo box dimensions resolved");
    t.assert_true(
        anser::style_bg_url_slice(st, st.nodes[before_id]) == "https://example.com/logo.svg",
        "background-image url() extracted on ::before",
    );
    t.assert_true(bst.bg_size == anser::CssBgSize.Contain && bst.bg_repeat == anser::CssBgRepeat.NoRepeat, "bg size/repeat parsed");
    t.assert_true(bst.bg_pos_x_pct == 0.5 && bst.bg_pos_y_pct == 0.5, "background-position: 50% centers both axes");

    let badge_n = find_id(doc, "#badge");
    let after_id = st.after_style[badge_n];
    t.assert_true(after_id != anser::NODE_NONE, "#badge::after generated pseudo style");
    t.assert_true(anser::style_pseudo_text_slice(st, st.nodes[after_id]) == "NEW", "pseudo content text decoded");
    t.assert_eq(st.nodes[after_id].color.rgba, 0xCC0000FF, "pseudo element color applied");

    let none_n = find_id(doc, "#none");
    t.assert_eq(st.before_style[none_n], anser::NODE_NONE, "content: none suppresses pseudo box");

    let sh_n = find_id(doc, "#sh");
    t.assert_eq(st.nodes[sh_n].background_color.rgba, 0x112233FF, "background shorthand color parsed");
    t.assert_true(
        anser::style_bg_url_slice(st, st.nodes[sh_n]) == "https://example.com/bg.png",
        "background shorthand url() parsed",
    );
    t.assert_true(st.nodes[sh_n].bg_repeat == anser::CssBgRepeat.NoRepeat, "background shorthand repeat parsed");
}

fn test_border_radius_percent_negative_and_wide(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#p { border-radius: 50%; } #inh { border-radius: inherit; } #slash { border-radius: 50% / 50%; } #mix { border-radius: 10px 20% 30px 40%; } #neg { border-radius: 8px; border-radius: -10px; } #neg_part { border-radius: 12px; border-radius: 4px -2px 6px 8px; } #rst { border-radius: 50%; border-top-left-radius: initial; }</style></head><body><div id=\"p\"><div id=\"inh\"></div></div><div id=\"slash\"></div><div id=\"mix\"></div><div id=\"neg\"></div><div id=\"neg_part\"></div><div id=\"rst\"></div></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    var st = anser::StyleTree { .. };
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let err = anser::compute_styles(doc, "", empty_ext[..], anser::Viewport { .. }, st);
    t.assert_true(err == anser::AnserError.Ok, "compute_styles ok");

    let p = st.nodes[find_id(doc, "#p")];
    t.assert_true(p.border_top_left_radius_px == 50.0 && p.border_radius_pct_mask == 0x0F, "border-radius: 50% sets all 4 pct bits");

    let inh = st.nodes[find_id(doc, "#inh")];
    t.assert_true(inh.border_top_left_radius_px == 50.0 && inh.border_radius_pct_mask == 0x0F, "border-radius: inherit copies pct mask");

    let sl = st.nodes[find_id(doc, "#slash")];
    t.assert_true(sl.border_top_left_radius_px == 50.0 && sl.border_radius_pct_mask == 0x0F, "border-radius: 50% / 50% parses horizontal radius");

    let mx = st.nodes[find_id(doc, "#mix")];
    t.assert_true(
        mx.border_top_left_radius_px == 10.0 && mx.border_top_right_radius_px == 20.0
            && mx.border_bottom_right_radius_px == 30.0 && mx.border_bottom_left_radius_px == 40.0
            && mx.border_radius_pct_mask == 0x0A,
        "mixed px and percent corners set exact pct mask bits (TR=2, BL=8)",
    );

    let neg = st.nodes[find_id(doc, "#neg")];
    t.assert_true(neg.border_top_left_radius_px == 8.0 && neg.border_radius_pct_mask == 0, "invalid negative border-radius does not overwrite prior valid value");

    let negp = st.nodes[find_id(doc, "#neg_part")];
    t.assert_true(
        negp.border_top_left_radius_px == 12.0 && negp.border_top_right_radius_px == 12.0,
        "shorthand with any negative corner is rejected atomically",
    );

    let rst = st.nodes[find_id(doc, "#rst")];
    t.assert_true(
        rst.border_top_left_radius_px == 0.0 && rst.border_top_right_radius_px == 50.0
            && rst.border_radius_pct_mask == 0x0E,
        "border-top-left-radius: initial clears only TL value and pct bit",
    );
}

fn test_grid_auto_flow_svg_paint_and_transform_calc(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#g { display: grid; grid-auto-flow: column dense; } #btn { color: #00aa55; } #btn svg { fill: currentColor; stroke: none; } #btn path { stroke: currentColor; } #tf { transform: translateX(calc(100% - 12px)); }</style></head><body><div id=\"g\"></div><button id=\"btn\"><svg id=\"ic\"><path id=\"pt\"/></svg></button><div id=\"tf\"></div></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    var st = anser::StyleTree { .. };
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let err = anser::compute_styles(doc, "", empty_ext[..], anser::Viewport { .. }, st);
    t.assert_true(err == anser::AnserError.Ok, "compute_styles ok");

    let g = st.nodes[find_id(doc, "#g")];
    t.assert_true(g.grid_auto_flow == anser::CssGridAutoFlow.Column, "grid-auto-flow: column dense parsed");

    let ic = st.nodes[find_id(doc, "#ic")];
    t.assert_true(
        ic.color.rgba == 0x00AA55FF && ic.svg_fill_kind == anser::CssSvgPaintKind.Color
            && ic.svg_fill.kind == anser::ColorKind.CurrentColor
            && ic.svg_stroke_kind == anser::CssSvgPaintKind.None,
        "svg inherits color and parses fill: currentColor + stroke: none",
    );

    let pt = st.nodes[find_id(doc, "#pt")];
    t.assert_true(
        pt.color.rgba == 0x00AA55FF && pt.svg_fill_kind == anser::CssSvgPaintKind.Color
            && pt.svg_fill.kind == anser::ColorKind.CurrentColor
            && pt.svg_stroke_kind == anser::CssSvgPaintKind.Color
            && pt.svg_stroke.kind == anser::ColorKind.CurrentColor,
        "svg <path> inherits fill: currentColor and applies stroke: currentColor",
    );

    let tf = st.nodes[find_id(doc, "#tf")];
    t.assert_true(
        tf.transform_tx_pct == 100.0 && tf.transform_tx_px == -12.0,
        "transform: translateX(calc(100% - 12px)) resolves linear calc components",
    );
}

fn test_text_overflow_line_clamp_word_break_and_overflow_wrap(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#ell { text-overflow: ellipsis; } #ell_inh { text-overflow: inherit; } #clamp { display: -webkit-box; -webkit-line-clamp: 2; } #clamp3 { line-clamp: 3; } #clamp_bad { -webkit-line-clamp: 4; -webkit-line-clamp: 0; -webkit-line-clamp: -1; -webkit-line-clamp: 1.5; } #clamp_none { -webkit-line-clamp: 2; line-clamp: none; } #wb { word-break: break-all; } #ow { word-wrap: break-word; } #ow_any { overflow-wrap: anywhere; }</style></head><body><div id=\"ell\"><span id=\"ell_def\"></span><span id=\"ell_inh\"></span></div><div id=\"clamp\"></div><div id=\"clamp3\"></div><div id=\"clamp_bad\"></div><div id=\"clamp_none\"></div><div id=\"wb\"><span id=\"wb_ch\"></span></div><div id=\"ow\"><span id=\"ow_ch\"></span></div><div id=\"ow_any\"></div></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    var st = anser::StyleTree { .. };
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let err = anser::compute_styles(doc, "", empty_ext[..], anser::Viewport { .. }, st);
    t.assert_true(err == anser::AnserError.Ok, "compute_styles ok");

    t.assert_true(st.nodes[find_id(doc, "#ell")].text_overflow == anser::CssTextOverflow.Ellipsis, "text-overflow: ellipsis parsed");
    t.assert_true(st.nodes[find_id(doc, "#ell_def")].text_overflow == anser::CssTextOverflow.Clip, "text-overflow does not inherit by default");
    t.assert_true(st.nodes[find_id(doc, "#ell_inh")].text_overflow == anser::CssTextOverflow.Ellipsis, "text-overflow: inherit copies parent");

    let cl = st.nodes[find_id(doc, "#clamp")];
    t.assert_true(cl.display == anser::CssDisplay.Block && cl.line_clamp == 2, "display: -webkit-box + -webkit-line-clamp: 2");
    t.assert_eq(st.nodes[find_id(doc, "#clamp3")].line_clamp, 3, "line-clamp: 3 parsed");
    t.assert_eq(st.nodes[find_id(doc, "#clamp_bad")].line_clamp, 4, "invalid line-clamp values (0, -1, 1.5) ignored");
    t.assert_eq(st.nodes[find_id(doc, "#clamp_none")].line_clamp, 0, "line-clamp: none resets to 0");

    t.assert_true(st.nodes[find_id(doc, "#wb_ch")].word_break == anser::CssWordBreak.BreakAll, "word-break: break-all inherits to child");
    t.assert_true(st.nodes[find_id(doc, "#ow_ch")].overflow_wrap == anser::CssOverflowWrap.BreakWord, "word-wrap: break-word aliases overflow-wrap and inherits");
    t.assert_true(st.nodes[find_id(doc, "#ow_any")].overflow_wrap == anser::CssOverflowWrap.Anywhere, "overflow-wrap: anywhere parsed");
}

fn test_container_query_units_and_object_position(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#cq1 { inline-size: calc(100cqw - 64px); block-size: 50cqh; } #cq2 { inline-size: min(calc(100cqw - 32px), calc((100cqh - 64px) * 984 / 840)); } #op_tl { object-position: top left; } #op_bl { object-position: bottom left; } #op_tr { object-position: top right; } #op_pct { object-position: 25% 75%; } #op_rst { object-position: top left; object-position: initial; }</style></head><body><div id=\"cq1\"></div><div id=\"cq2\"></div><img id=\"op_def\"/><img id=\"op_tl\"/><img id=\"op_bl\"/><img id=\"op_tr\"/><img id=\"op_pct\"/><img id=\"op_rst\"/></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    var st = anser::StyleTree { .. };
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let err = anser::compute_styles(doc, "", empty_ext[..], anser::Viewport { .. }, st);
    t.assert_true(err == anser::AnserError.Ok, "compute_styles ok");

    let cq1 = st.nodes[find_id(doc, "#cq1")];
    t.assert_true(
        cq1.width.kind == anser::LengthKind.CalcLinear && cq1.width.pct == 100.0 && cq1.width.val == -64.0,
        "calc(100cqw - 64px) parses as CalcLinear(100%, -64px)",
    );
    t.assert_true(cq1.height.kind == anser::LengthKind.Percent && cq1.height.pct == 50.0, "50cqh parses as 50%");
    let cq2 = st.nodes[find_id(doc, "#cq2")];
    t.assert_true(cq2.width.kind == anser::LengthKind.CalcExpr, "min(calc(100cqw - 32px), ...) parses as CalcExpr");

    let od = st.nodes[find_id(doc, "#op_def")];
    t.assert_true(od.obj_pos_x_pct == 0.5 && od.obj_pos_y_pct == 0.5, "object-position defaults to 50% 50%");
    let tl = st.nodes[find_id(doc, "#op_tl")];
    t.assert_true(tl.obj_pos_x_pct == 0.0 && tl.obj_pos_y_pct == 0.0, "object-position: top left -> (0, 0)");
    let bl = st.nodes[find_id(doc, "#op_bl")];
    t.assert_true(bl.obj_pos_x_pct == 0.0 && bl.obj_pos_y_pct == 1.0, "object-position: bottom left -> (0, 1)");
    let tr = st.nodes[find_id(doc, "#op_tr")];
    t.assert_true(tr.obj_pos_x_pct == 1.0 && tr.obj_pos_y_pct == 0.0, "object-position: top right -> (1, 0)");
    let pc = st.nodes[find_id(doc, "#op_pct")];
    t.assert_true(pc.obj_pos_x_pct == 0.25 && pc.obj_pos_y_pct == 0.75, "object-position: 25% 75% -> (0.25, 0.75)");
    let rs = st.nodes[find_id(doc, "#op_rst")];
    t.assert_true(rs.obj_pos_x_pct == 0.5 && rs.obj_pos_y_pct == 0.5, "object-position: initial resets to (0.5, 0.5)");
}

fn test_interactive_pseudo_classes_cascade(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#card { background-color: #ffffff; } #card:hover { background-color: #eeeeff; } #card:active { background-color: #ccccff; } #btn { color: #111111; background-color: #dddddd; outline-width: 0px; } #btn:hover { background-color: #1060e0; } #btn:active { background-color: #083090; } #btn:focus { color: #ffffff; } #btn:focus-visible { outline-width: 3px; } #txt { outline-width: 0px; } #txt:focus-visible { outline-width: 2px; } form { border-top-width: 1px; } form:focus-within { border-top-width: 4px; } #sec { background-color: #ffffff; } #sec:target { background-color: #fff8c0; }</style></head><body><form id=\"f\"><div id=\"card\"><button id=\"btn\">Run</button><input id=\"txt\" type=\"text\"></div></form><section id=\"sec\">Target</section></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    let form_n = find_id(doc, "#f");
    let card_n = find_id(doc, "#card");
    let btn_n = find_id(doc, "#btn");
    let txt_n = find_id(doc, "#txt");
    let sec_n = find_id(doc, "#sec");

    var st = anser::StyleTree { .. };
    let vp = anser::Viewport { .. };

    // Default neutral state.
    t.assert_true(anser::compute_document_styles(doc, vp, st) == anser::AnserError.Ok, "neutral style ok");
    t.assert_eq(st.nodes[card_n].background_color.rgba, 0xFFFFFFFF, "neutral #card bg");
    t.assert_eq(st.nodes[btn_n].background_color.rgba, 0xDDDDDDFF, "neutral #btn bg");
    t.assert_eq(st.nodes[form_n].border_top_width_px, 1.0, "neutral form border-top");
    t.assert_eq(st.nodes[sec_n].background_color.rgba, 0xFFFFFFFF, "neutral #sec bg");

    // Hover #btn -> both #btn and ancestor #card restyle.
    let s_hov = anser::InteractionState { hovered_node: btn_n, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_hov) == anser::AnserError.Ok, "hover style ok");
    t.assert_eq(st.nodes[btn_n].background_color.rgba, 0x1060E0FF, "#btn:hover bg applied");
    t.assert_eq(st.nodes[card_n].background_color.rgba, 0xEEEEFFFF, "#card:hover ancestor bg applied");

    // Active + hover #btn -> :active overrides :hover in source order on both target and ancestor.
    let s_act = anser::InteractionState { hovered_node: btn_n, active_node: btn_n, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_act) == anser::AnserError.Ok, "active style ok");
    t.assert_eq(st.nodes[btn_n].background_color.rgba, 0x083090FF, "#btn:active bg overrides :hover");
    t.assert_eq(st.nodes[card_n].background_color.rgba, 0xCCCCFFFF, "#card:active ancestor bg overrides :hover");

    // Pointer focus on #btn -> :focus + form:focus-within apply, :focus-visible does NOT apply.
    let s_pbtn = anser::InteractionState { focused_node: btn_n, focus_from_keyboard: false, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_pbtn) == anser::AnserError.Ok, "ptr focus style ok");
    t.assert_eq(st.nodes[btn_n].color.rgba, 0xFFFFFFFF, "#btn:focus color applied");
    t.assert_eq(st.nodes[btn_n].outline_width_px, 0.0, "#btn:focus-visible suppressed on pointer focus");
    t.assert_eq(st.nodes[form_n].border_top_width_px, 4.0, "form:focus-within applied");

    // Keyboard focus on #btn -> :focus-visible applies.
    let s_kbtn = anser::InteractionState { focused_node: btn_n, focus_from_keyboard: true, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_kbtn) == anser::AnserError.Ok, "kbd focus style ok");
    t.assert_eq(st.nodes[btn_n].outline_width_px, 3.0, "#btn:focus-visible applied on Tab focus");

    // Pointer focus on #txt -> text control still matches :focus-visible + form:focus-within.
    let s_ptxt = anser::InteractionState { focused_node: txt_n, focus_from_keyboard: false, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_ptxt) == anser::AnserError.Ok, "ptr text focus ok");
    t.assert_eq(st.nodes[txt_n].outline_width_px, 2.0, "#txt:focus-visible applied on pointer click");
    t.assert_eq(st.nodes[form_n].border_top_width_px, 4.0, "form:focus-within applied for text input");

    // :target via URL fragment.
    let tgt_nid = anser::sel_resolve_target_node(doc, "https://example.com/doc#sec");
    let s_tgt = anser::InteractionState { target_node: tgt_nid, .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st, s_tgt) == anser::AnserError.Ok, "target style ok");
    t.assert_eq(st.nodes[sec_n].background_color.rgba, 0xFFF8C0FF, "#sec:target highlight applied");
}

fn test_masks_grid_areas_content_escapes_and_pres_hints(t: lit::T&) {
    let html = "<!DOCTYPE html><html><head><style>#tri::before { content: \"\\25b3 a\" / \"alt\"; } #multi::before { content: \"\\25b3\" \"!\"; } #msk { -webkit-mask-image: url(icon.svg); background-color: #112233; } #pg { display: grid; grid-template: min-content 1fr / 12rem minmax(0, 59.25rem); grid-template-areas: \"hdr hdr\" \"nav main\"; } #n_area { grid-area: main; } #ovr { background-color: #abcdef; }</style></head><body><span id=\"tri\"></span><span id=\"multi\"></span><div id=\"msk\"></div><div id=\"pg\"><div id=\"n_area\">M</div></div><center><table id=\"hn\" bgcolor=\"#f6f6ef\" width=\"85%\" cellpadding=\"4\"><tr><td id=\"c1\" align=\"right\">1.</td><td id=\"c2\">Story</td><td id=\"ovr\" bgcolor=\"#112233\">O</td></tr></table></center></body></html>";

    var doc = anser::Document { .. };
    parse_html_doc(html, doc);
    var st = anser::StyleTree { .. };
    let vp = anser::Viewport { .. };
    t.assert_true(anser::compute_document_styles(doc, vp, st) == anser::AnserError.Ok, "compute_document_styles ok");

    // 1. CSS Syntax §4.3.7 hex escapes, multi-string content, and Content Level 3 `/ alt` truncation.
    let tri_before = st.before_style[find_id(doc, "#tri")];
    t.assert_true(tri_before != anser::NODE_NONE, "#tri::before pseudo exists");
    t.assert_true(
        anser::style_pseudo_text_slice(st, st.nodes[tri_before]) == "\xE2\x96\xB3a",
        "hex escape consumes single trailing space and strips / alt text",
    );
    let mul_before = st.before_style[find_id(doc, "#multi")];
    t.assert_true(mul_before != anser::NODE_NONE, "#multi::before pseudo exists");
    t.assert_true(
        anser::style_pseudo_text_slice(st, st.nodes[mul_before]) == "\xE2\x96\xB3!",
        "multi-string content concatenates adjacent quoted strings",
    );

    // 2. -webkit-mask-image sets has_mask_image and preserves mask URL.
    let msk = st.nodes[find_id(doc, "#msk")];
    t.assert_true(msk.has_mask_image, "has_mask_image true for -webkit-mask-image");
    t.assert_true(anser::style_mask_url_slice(st, msk) == "icon.svg", "mask URL stored");

    // 3. grid-template / grid-template-areas / grid-area / minmax(0, 59.25rem).
    let pg = st.nodes[find_id(doc, "#pg")];
    t.assert_eq(pg.grid_cols_len, 2, "grid-template parsed 2 column tracks");
    t.assert_eq(pg.grid_rows_len, 2, "grid-template parsed 2 row tracks");
    t.assert_eq(pg.grid_areas_len, 3, "grid-template-areas parsed 3 named areas");
    let tr_col1 = st.grid_tracks[pg.grid_cols_start + 1];
    t.assert_true(tr_col1.kind == anser::LengthKind.Px && tr_col1.pct == 1.0, "minmax(0, 59.25rem) flagged shrinkable");
    t.assert_true(st.nodes[find_id(doc, "#n_area")].grid_area_hash != 0, "grid-area name hash assigned");

    // 4. HTML presentational hints + <center><table> UA rules + author CSS override.
    let hn = st.nodes[find_id(doc, "#hn")];
    t.assert_true(
        hn.margin_left.kind == anser::LengthKind.Auto && hn.margin_right.kind == anser::LengthKind.Auto,
        "<center> > <table> centers table via auto horizontal margins",
    );
    t.assert_eq(hn.background_color.rgba, 0xF6F6EFFF, "table bgcolor=#f6f6ef presentational hint");
    t.assert_true(hn.width.kind == anser::LengthKind.Percent && hn.width.pct == 85.0, "table width=85% hint");
    let c1 = st.nodes[find_id(doc, "#c1")];
    let c2 = st.nodes[find_id(doc, "#c2")];
    let ovr = st.nodes[find_id(doc, "#ovr")];
    t.assert_true(
        c1.text_align == anser::CssTextAlign.Right && c1.padding_left.kind == anser::LengthKind.Px
            && c1.padding_left.val == 4.0,
        "td align+cellpadding",
    );
    t.assert_true(c2.text_align == anser::CssTextAlign.Start, "table resets <center> text-align inheritance");
    t.assert_eq(ovr.background_color.rgba, 0xABCDEFFF, "author CSS overrides bgcolor presentational hint");
}

fn test_parity_spec_cascade_rules(t: lit::T&) {
    var h: u8[>..] = [];
    h.append("<!DOCTYPE html><html><head><style>");
    h.append("#flx { display: flex; } #grd { display: grid; } #abs { position: absolute; } ");
    h.append("#flt { float: left; } #bgl { background: url(top.svg) no-repeat, linear-gradient(#000, #fff); ");
    h.append("background-position: center right; background-size: 10px; } #bgs { background-size: 12px 24px; ");
    h.append("background-position: center left; } #rot { transform: rotate(90deg); } ");
    h.append("#rotr { transform: rotate(0.5turn); } #ng { display: grid; ");
    h.append("grid-template-columns: [sb] minmax(15rem, 1fr) [main] minmax(0, 48rem) [end] 16rem; } ");
    h.append("#srf { font-family: Georgia, \"Times New Roman\", serif; } ");
    h.append("#sns { font-family: Inter, sans-serif; }</style></head><body>");
    h.append("<details open><summary id=\"sum\">S</summary></details>");
    h.append("<table><tbody id=\"tb\"><tr id=\"tr\"><td id=\"td\">C</td></tr></tbody></table>");
    h.append("<img id=\"im\" src=\"a.png\"><input id=\"chk\" type=\"checkbox\"><input id=\"rad\" type=\"radio\">");
    h.append("<div id=\"flx\"><span id=\"fi\">x</span><span id=\"fif\" style=\"display:inline-flex\">y</span></div>");
    h.append("<div id=\"grd\"><span id=\"gi\">z</span></div>");
    h.append("<span id=\"abs\">a</span><span id=\"flt\">f</span>");
    h.append("<div id=\"bgl\"></div><div id=\"bgs\"></div><div id=\"rot\"></div><div id=\"rotr\"></div>");
    h.append("<div id=\"ng\"></div><p id=\"srf\">Serif</p><p id=\"sns\">Sans</p></body></html>");
    let html = h[..];

    var doc = anser::Document { .. };
    var st = anser::StyleTree { .. };
    t.assert_true(anser::parse_html(doc, html) == anser::AnserError.Ok, "parse_html ok");
    let err = anser::compute_styles(doc, "", [], anser::Viewport { width_px: 1280.0, height_px: 800.0 }, st);
    t.assert_true(err == anser::AnserError.Ok, "compute_styles ok");

    // 1. WHATWG HTML UA defaults.
    t.assert_true(st.nodes[find_id(doc, "#sum")].display == anser::CssDisplay.ListItem, "summary is list-item");
    t.assert_true(st.nodes[find_id(doc, "#td")].vertical_align == anser::CssVerticalAlign.Middle, "td vertical-align middle");
    t.assert_true(st.nodes[find_id(doc, "#tb")].vertical_align == anser::CssVerticalAlign.Middle, "tbody vertical-align middle");
    t.assert_true(st.nodes[find_id(doc, "#im")].display == anser::CssDisplay.Inline, "img defaults to inline");
    let chk = st.nodes[find_id(doc, "#chk")];
    t.assert_true(
        chk.padding_top.val == 0.0 && chk.border_top_width_px == 0.0
            && chk.background_color.kind == anser::ColorKind.Transparent && chk.font_size_px < 14.0,
        "checkbox UA clears padding/border/bg and uses 13.333px font",
    );
    let rad = st.nodes[find_id(doc, "#rad")];
    t.assert_true(rad.padding_left.val == 0.0 && rad.border_left_width_px == 0.0, "radio UA clears padding/border");

    // 2. CSS Display Level 3 §2.7 blockification.
    t.assert_true(st.nodes[find_id(doc, "#fi")].display == anser::CssDisplay.Block, "flex item inline blockifies");
    t.assert_true(st.nodes[find_id(doc, "#fif")].display == anser::CssDisplay.Flex, "flex item inline-flex -> flex");
    t.assert_true(st.nodes[find_id(doc, "#gi")].display == anser::CssDisplay.Block, "grid item inline blockifies");
    t.assert_true(st.nodes[find_id(doc, "#abs")].display == anser::CssDisplay.Block, "abspos inline blockifies");
    t.assert_true(st.nodes[find_id(doc, "#flt")].display == anser::CssDisplay.Block, "float inline blockifies");

    // 3. Multi-layer background, background-size lengths, and `center right` / `center left` position order.
    let bgl = st.nodes[find_id(doc, "#bgl")];
    t.assert_true(anser::style_bg_url_slice(st, bgl) == "top.svg", "first background layer url() wins");
    t.assert_true(bgl.bg_size == anser::CssBgSize.Length && bgl.bg_size_w.val == 10.0, "bg-size 10px parsed");
    t.assert_true(
        bgl.bg_pos_x_pct > 0.99 && bgl.bg_pos_y_pct > 0.49 && bgl.bg_pos_y_pct < 0.51,
        "center right -> (1.0, 0.5)",
    );
    let bgs = st.nodes[find_id(doc, "#bgs")];
    t.assert_true(
        bgs.bg_size == anser::CssBgSize.Length && bgs.bg_size_w.val == 12.0 && bgs.bg_size_h.val == 24.0
            && bgs.bg_pos_x_pct < 0.01 && bgs.bg_pos_y_pct > 0.49 && bgs.bg_pos_y_pct < 0.51,
        "bg-size 12px 24px and center left -> (0.0, 0.5)",
    );

    // 4. transform: rotate(<angle>), named grid lines + minmax(min, 1fr), and serif family detection.
    t.assert_true(st.nodes[find_id(doc, "#rot")].transform_rotate_deg == 90.0, "rotate(90deg) parsed");
    t.assert_true(st.nodes[find_id(doc, "#rotr")].transform_rotate_deg == 180.0, "rotate(0.5turn) -> 180deg");
    let ng = st.nodes[find_id(doc, "#ng")];
    t.assert_eq(ng.grid_cols_len, 3, "bracketed [named-lines] skipped cleanly -> 3 tracks");
    let tr0 = st.grid_tracks[ng.grid_cols_start];
    t.assert_true(tr0.kind == anser::LengthKind.Fr && tr0.val == 1.0 && tr0.pct == 240.0, "minmax(15rem, 1fr) keeps 240px floor");
    t.assert_true(st.nodes[find_id(doc, "#srf")].font_serif, "Georgia, serif sets font_serif");
    t.assert_false(st.nodes[find_id(doc, "#sns")].font_serif, "Inter, sans-serif keeps font_serif false");
}

fn test_wide_parity_cascade_regressions(t: lit::T&) {
    var html_buf: u8[>..] = [];
    html_buf.append("<!doctype html><html><head><style>");
    html_buf.append("@font-face { font-family: 'MySans'; font-weight: 400; src: url('m.ttf'); }");
    html_buf.append("body { font-size: 12.96px; font-family: 'MySans', sans-serif; }");
    html_buf.append("#modal { position: fixed; z-index: 2147483644; }");
    html_buf.append("#over { position: fixed; z-index: 9999999999; }");
    html_buf.append(".hero-h2 { font-size: 28px; }");
    html_buf.append("h2 { font: inherit; }");
    html_buf.append("#gi { grid-area: 1 / 9 / span 2 / span 16; }");
    html_buf.append("#fa { font: normal 900 1em/1 'Font Awesome 7 Free'; }");
    html_buf.append("</style></head><body>");
    html_buf.append("<h1 id=\"h1\">T</h1><h2 id=\"h2\">S</h2>");
    html_buf.append("<a id=\"lnk\" href=\"/\">L</a>");
    html_buf.append("<div id=\"modal\"></div><div id=\"over\"></div>");
    html_buf.append("<h2 id=\"hh\" class=\"hero-h2\">Hero</h2>");
    html_buf.append("<div id=\"gi\"></div><i id=\"fa\"></i>");
    html_buf.append("</body></html>");

    var doc = anser::Document { .. };
    parse_html_doc(html_buf[..], doc);
    var st = anser::StyleTree { .. };
    let _ = anser::compute_document_styles(doc, anser::Viewport { .. }, st);

    // 1. WHATWG §15.3.6 relative em heading sizes & #0000ee link color.
    let h1_fs = st.nodes[find_id(doc, "#h1")].font_size_px;
    t.assert_true(h1_fs > 25.8 && h1_fs < 26.1, "h1 uses 2em of 12.96px body (~25.92px)");
    let h2_fs = st.nodes[find_id(doc, "#h2")].font_size_px;
    t.assert_true(h2_fs > 12.9 && h2_fs < 13.0, "h2 with font:inherit inherits 12.96px");
    let lnk = st.nodes[find_id(doc, "#lnk")];
    t.assert_eq(lnk.color.rgba, 0x0000EEFF, "UA a:any-link defaults to #0000ee");

    // 2. CSS 2.2 §9.9.1 z-index clamping without f32->i32 wraparound.
    let m_st = st.nodes[find_id(doc, "#modal")];
    t.assert_false(m_st.z_index_auto, "z-index: 2147483644 not auto");
    t.assert_eq(m_st.z_index, 2147483644, "z-index: 2147483644 exact without wraparound");
    let o_st = st.nodes[find_id(doc, "#over")];
    t.assert_eq(o_st.z_index, 2147483647, "z-index overflow clamps to INT32_MAX");

    // 3. Pass-2 `font: inherit` does not clobber Pass-1 higher-specificity `font-size: 28px`.
    let hh = st.nodes[find_id(doc, "#hh")];
    t.assert_true(hh.font_size_px > 27.9 && hh.font_size_px < 28.1, ".hero-h2 28px survives h2 { font: inherit }");

    // 4. CSS Grid §8.4 `grid-area: r1 / c1 / span R / span C` preserves span counts.
    let gi = st.nodes[find_id(doc, "#gi")];
    t.assert_eq(gi.grid_row_start, 1, "grid-area row start 1");
    t.assert_eq(gi.grid_col_start, 9, "grid-area col start 9");
    t.assert_eq(gi.grid_row_span, 2, "grid-area row span 2");
    t.assert_eq(gi.grid_col_span, 16, "grid-area col span 16");

    // 5. @font-face propagation and `font:` shorthand family hash.
    t.assert_eq(st.font_faces.len, 1, "StyleTree carries parsed @font-face");
    t.assert_true(anser::style_font_face_url(st, st.font_faces[0]) == "m.ttf", "font face URL preserved");
    let fa = st.nodes[find_id(doc, "#fa")];
    t.assert_eq(
        fa.font_family_hash,
        anser::css_hash_font_family_name("Font Awesome 7 Free"),
        "font shorthand populates font_family_hash",
    );
}

fn test_parity_v4_cascade_inset_mask_list_and_property(t: lit::T&) {
    var html_buf: u8[>..] = [];
    html_buf.append("<!doctype html><html><head><style>");
    html_buf.append("@property --tw-inset-shadow { syntax: \"*\"; inherits: false; initial-value: 0 0 #0000; }");
    html_buf.append("@property --tw-ring-shadow { syntax: \"*\"; inherits: false; initial-value: 0 0 #0000; }");
    html_buf.append("#pill { --tw-inset-ring-shadow: inset 0 0 0 1px #03071214; ");
    html_buf.append("box-shadow: var(--tw-inset-shadow), var(--tw-inset-ring-shadow), var(--tw-ring-shadow), ");
    html_buf.append("0 2px 4px #11223380; }");
    html_buf.append("#msk { -webkit-mask-image: url('icon.svg'); background-color: currentColor; }");
    html_buf.append("#ico::before { content: url('data:image/svg+xml,\\\n<svg/>'); }");
    html_buf.append("#ls { list-style: square; }");
    html_buf.append("#trk { font-size: 20px; letter-spacing: -0.05em; }");
    html_buf.append("* { box-sizing: border-box; } summary { box-sizing: inherit; }");
    html_buf.append("#af { display: grid; grid-template-columns: repeat(auto-fill, minmax(100px, 1fr)); }");
    html_buf.append("</style></head><body>");
    html_buf.append("<button id=\"pill\">Search</button>");
    html_buf.append("<div id=\"msk\"></div><span id=\"ico\"></span>");
    html_buf.append("<ul id=\"u1\"><li id=\"li1\">A<ul id=\"u2\"><li id=\"li2\">B</li></ul></li></ul>");
    html_buf.append("<ol id=\"o1\"><li id=\"li3\">C</li></ol>");
    html_buf.append("<li id=\"ls\">D</li><p id=\"trk\">Tight</p>");
    html_buf.append("<details id=\"det\"><summary id=\"sum\">Info</summary></details>");
    html_buf.append("<div id=\"af\"></div>");
    html_buf.append("</body></html>");

    var doc = anser::Document { .. };
    parse_html_doc(html_buf[..], doc);
    var st = anser::StyleTree { .. };
    let _ = anser::compute_document_styles(doc, anser::Viewport { .. }, st);

    // 1. @property initial-value fallback + coexisting outer & inset box-shadow.
    let pill = st.nodes[find_id(doc, "#pill")];
    t.assert_true(pill.has_inset_shadow, "inset box-shadow resolved via @property defaults");
    t.assert_true(pill.inset_shadow_spread_px > 0.99 && pill.inset_shadow_spread_px < 1.01, "inset spread 1px");
    t.assert_eq(pill.inset_shadow_color.rgba, 0x03071214, "inset shadow color #03071214");
    t.assert_true(pill.has_box_shadow && pill.box_shadow_color.rgba == 0x11223380, "outer shadow coexists");

    // 2. mask-image URL extraction & content: url(...) with CSS backslash-newline unescaping.
    let msk = st.nodes[find_id(doc, "#msk")];
    t.assert_true(msk.has_mask_image, "mask-image sets has_mask_image");
    t.assert_true(anser::style_mask_url_slice(st, msk) == "icon.svg", "mask URL extracted cleanly");
    let ico_nid = find_id(doc, "#ico");
    let bef_idx = st.before_style[ico_nid];
    t.assert_true(bef_idx != anser::NODE_NONE, "#ico::before generated");
    let bef_st = st.nodes[bef_idx];
    t.assert_true(bef_st.content_is_url, "content: url(...) sets content_is_url");
    t.assert_true(
        anser::style_content_url_slice(st, bef_st) == "data:image/svg+xml,<svg/>",
        "backslash-newline continuation stripped from content: url(...)",
    );

    // 3. list-style-type UA defaults, inheritance, and shorthand.
    t.assert_true(st.nodes[find_id(doc, "#li1")].list_style_type == anser::CssListStyleType.Disc, "ul li -> disc");
    t.assert_true(st.nodes[find_id(doc, "#li2")].list_style_type == anser::CssListStyleType.Circle, "ul ul li -> circle");
    t.assert_true(st.nodes[find_id(doc, "#li3")].list_style_type == anser::CssListStyleType.Decimal, "ol li -> decimal");
    t.assert_true(st.nodes[find_id(doc, "#ls")].list_style_type == anser::CssListStyleType.Square, "list-style: square");
    t.assert_true(st.nodes[find_id(doc, "#sum")].list_style_type == anser::CssListStyleType.None, "summary -> none");

    // 4. letter-spacing, <details>/<summary> box-sizing shadow slot boundary & repeat(auto-fill).
    let trk = st.nodes[find_id(doc, "#trk")];
    t.assert_true(trk.letter_spacing_px > -1.05 && trk.letter_spacing_px < -0.95, "letter-spacing: -0.05em == -1px");
    t.assert_true(
        st.nodes[find_id(doc, "#sum")].box_sizing == anser::CssBoxSizing.ContentBox,
        "summary box-sizing: inherit crosses details UA shadow slot as content-box",
    );
    t.assert_true(st.nodes[find_id(doc, "#af")].grid_cols_len >= 1, "repeat(auto-fill, minmax(100px, 1fr)) parsed");
}

fn test_modern_css_nesting_container_and_colors(t: lit::T&) {
    var html: u8[>..] = [];
    engine.html.append("<!DOCTYPE html><html><head><style>");
    engine.html.append(":root { --accent: 210; }");
    engine.html.append(".card { color: light-dark(#111111, #eeeeee); ");
    engine.html.append("  &.active { border-top-color: oklch(0.628 0.258 29.234deg); } ");
    engine.html.append("  .title { background-color: color-mix(in srgb, #ff0000 50%, #0000ff); } ");
    engine.html.append("  .dyn { color: oklch(0.7 0.1 var(--accent)); } ");
    engine.html.append("} ");
    engine.html.append("#dark-box { color-scheme: dark; } ");
    engine.html.append("#wide-wrap { container: card / inline-size; width: 400px; } ");
    engine.html.append("#narrow-wrap { container: card / inline-size; width: 200px; } ");
    engine.html.append("#inner-anon { container-type: inline-size; width: 150px; } ");
    engine.html.append(".target { width: 100px; } ");
    engine.html.append("@container (min-width: 300px) { .target { width: 250px; } } ");
    engine.html.append("@container card (inline-size >= 300px) { .named { color: #00aa00; } }");
    engine.html.append("</style></head><body>");
    engine.html.append("<div id=\"c1\" class=\"card active\"><span class=\"title\">T</span><span class=\"dyn\">D</span></div>");
    engine.html.append("<div id=\"dark-box\"><div id=\"c2\" class=\"card\"><span class=\"title\">D</span></div></div>");
    engine.html.append("<div id=\"wide-wrap\"><div id=\"inner-anon\"><div id=\"w_tgt\" class=\"target\"></div><div id=\"w_named\" class=\"named\"></div></div></div>");
    engine.html.append("<div id=\"narrow-wrap\"><div id=\"n_tgt\" class=\"target\"></div><div id=\"n_named\" class=\"named\"></div></div>");
    engine.html.append("<div id=\"plain-wrap\"><div id=\"p_tgt\" class=\"target\"></div></div>");
    engine.html.append("</body></html>");

    var doc = anser::Document { .. };
    parse_html_doc(html[..], doc);
    var st = anser::StyleTree { .. };
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let err = anser::compute_styles(
        doc, "", empty_ext[..], anser::Viewport { width_px: 1280.0, height_px: 800.0, prefers_dark: false }, st,
    );
    t.assert_true(err == anser::AnserError.Ok, "modern CSS cascade computed cleanly");

    let c1 = st.nodes[find_id(doc, "#c1")];
    let c2 = st.nodes[find_id(doc, "#c2")];
    t.assert_eq(c1.color.rgba, 0x111111FF, "light-dark defaults to light under light viewport");
    t.assert_eq(c2.color.rgba, 0xEEEEEEFF, "color-scheme: dark overrides light-dark for subtree");
    t.assert_true(((c1.border_top_color.rgba >> 24) & 0xFF) >= 250, "&.active oklch() border red");
    t.assert_eq(st.nodes[find_id(doc, "#c1 .title")].background_color.rgba & 0xFF, 0xFF, "nested .title color-mix resolved");
    t.assert_true(st.nodes[find_id(doc, "#c1 .dyn")].color.kind == anser::ColorKind.Rgba, "var() inside oklch() resolved");

    t.assert_true(st.nodes[find_id(doc, "#w_tgt")].width.val == 100.0, "unnamed @container sees inner 150px container, not 300px");
    t.assert_eq(st.nodes[find_id(doc, "#w_named")].color.rgba, 0x00AA00FF, "named @container card skips unnamed inner 150px and matches 400px");
    t.assert_true(st.nodes[find_id(doc, "#n_tgt")].width.val == 100.0, "200px container does not match min-width: 300px");
    t.assert_true(st.nodes[find_id(doc, "#n_named")].color.rgba != 0x00AA00FF, "200px named container does not match >=300px");
    t.assert_true(st.nodes[find_id(doc, "#p_tgt")].width.val == 100.0, "element without container-type ancestor does not match @container");
}

fn test_hover_bitset_filter(t: lit::T&) {
    let empty_ext: anser::ExternalStyleSheet[0] = [];
    let vp = anser::Viewport { width_px: 800.0, height_px: 600.0 };

    // 1. Page without any :hover rules returns false for every element.
    var doc1 = anser::Document { .. };
    parse_html_doc(
        "<!doctype html><html><head><style>.btn{color:red;}</style></head><body><button id=\"b1\" class=\"btn\">OK</button></body></html>",
        doc1,
    );
    var st1 = anser::StyleTree { .. };
    t.assert_true(anser::compute_styles(doc1, "", empty_ext[..], vp, st1) == anser::AnserError.Ok, "no-hover styles");
    t.assert_false(st1.has_hover_rules, "has_hover_rules false without :hover");
    t.assert_false(anser::style_node_or_ancestor_may_hover(doc1, st1, find_id(doc1, "#b1")), "no-hover skips restyle");

    // 2. Targeted .btn:hover and .card:hover .label match target + descendant, skipping unrelated nodes.
    var doc2 = anser::Document { .. };
    parse_html_doc(
        "<!doctype html><html><head><style>.btn:hover{color:blue;} .card:hover .label{color:green;}</style></head><body><button id=\"b2\" class=\"btn\">Go</button><div id=\"c2\" class=\"card\"><span id=\"lbl\" class=\"label\">Hi</span></div><p id=\"plain\" class=\"unrelated_cls\">Text</p></body></html>",
        doc2,
    );
    var st2 = anser::StyleTree { .. };
    t.assert_true(anser::compute_styles(doc2, "", empty_ext[..], vp, st2) == anser::AnserError.Ok, "targeted hover styles");
    t.assert_true(st2.has_hover_rules, "has_hover_rules true");
    t.assert_false(st2.hover_universal, "targeted hover does not trigger universal fallback");
    t.assert_true(anser::style_node_or_ancestor_may_hover(doc2, st2, find_id(doc2, "#b2")), ".btn matches hover filter");
    t.assert_true(anser::style_node_or_ancestor_may_hover(doc2, st2, find_id(doc2, "#lbl")), ".card descendant matches hover filter via ancestor");
    t.assert_false(anser::style_node_or_ancestor_may_hover(doc2, st2, find_id(doc2, "#plain")), "unrelated p skips hover restyle");

    // 3. Universal :hover sets hover_universal fallback cleanly.
    var doc3 = anser::Document { .. };
    parse_html_doc(
        "<!doctype html><html><head><style>:hover{opacity:0.9;}</style></head><body><p id=\"p3\">U</p></body></html>",
        doc3,
    );
    var st3 = anser::StyleTree { .. };
    t.assert_true(anser::compute_styles(doc3, "", empty_ext[..], vp, st3) == anser::AnserError.Ok, "universal hover styles");
    t.assert_true(st3.has_hover_rules && st3.hover_universal, "universal :hover sets hover_universal");
    t.assert_true(anser::style_node_or_ancestor_may_hover(doc3, st3, find_id(doc3, "#p3")), "universal :hover returns true");
}

fn main() {
    var runner = lit::new_runner("Anser CSS Cascade Level 5, Shorthands & StyleTree Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. UA Stylesheet Defaults", test_ua_defaults);
    lit::run_case(runner, "2. Cascade Level 5, @layer Inversion & Specificity", test_cascade_level5_layers_and_specificity);
    lit::run_case(runner, "3. Inheritance, Units, var() & Shorthands", test_inheritance_units_vars_and_shorthands);
    lit::run_case(runner, "4. Template Isolation, @media, External CSS & Format", test_template_isolation_media_external_and_format);
    lit::run_case(runner, "5. Review Regressions (Layers, Vars, SVG Bucket, Font Shorthand, Safety)", test_review_regressions);
    lit::run_case(runner, "6. Background-Image url(), Sizing/Position & ::before/::after Pseudo-Elements", test_background_image_and_pseudo_elements);
    lit::run_case(runner, "7. Border-Radius Percentage, Slash, Mixed, Negative & Wide Keywords", test_border_radius_percent_negative_and_wide);
    lit::run_case(runner, "8. Grid Auto-Flow, SVG fill/stroke currentColor & Transform calc()", test_grid_auto_flow_svg_paint_and_transform_calc);
    lit::run_case(runner, "9. text-overflow, -webkit-line-clamp, word-break & overflow-wrap", test_text_overflow_line_clamp_word_break_and_overflow_wrap);
    lit::run_case(runner, "10. Container Query Units (cqw/cqh) & object-position", test_container_query_units_and_object_position);
    lit::run_case(runner, "11. Interactive Pseudo-Classes (:hover/:active/:focus*/:target) Live Restyle", test_interactive_pseudo_classes_cascade);
    lit::run_case(
        runner,
        "12. Masks, Grid Template Areas, Content Escapes & HTML Presentational Hints",
        test_masks_grid_areas_content_escapes_and_pres_hints,
    );
    lit::run_case(
        runner,
        "13. UA Controls, Blockification, Multi-Layer Bg, Rotate, Named Grid & Serif",
        test_parity_spec_cascade_rules,
    );
    lit::run_case(
        runner,
        "14. Wide Parity Regressions (z-index Clamp, Relative em, Font Cascade, grid-area Span, @font-face)",
        test_wide_parity_cascade_regressions,
    );
    lit::run_case(
        runner,
        "15. Parity v4 Cascade (@property, Inset Shadow, Masks, List Markers, Letter-Spacing & Summary)",
        test_parity_v4_cascade_inset_mask_list_and_property,
    );
    lit::run_case(
        runner,
        "16. Modern CSS Nesting, Element-Scoped @container, light-dark() & oklch/color-mix (#8, #9)",
        test_modern_css_nesting_container_and_colors,
    );
    lit::run_case(
        runner,
        "17. Hover Bitset Filter (Zero False Negatives & Non-Hover Element Skip)",
        test_hover_bitset_filter,
    );
    let ok = lit::finish(runner);
    assert(ok);
}
