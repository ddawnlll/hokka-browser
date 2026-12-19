// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for CSS Syntax Level 3 tokenizer, typed values, colors,
// calc()/min()/max()/clamp(), and cycle-safe var() expansion.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn test_css_tokenizer(t: lit::T&) {
    var tok = anser::CssTokenizer { .. };
    anser::init_css_tokenizer(tok);

    let css = "/* hi */ .\\31 a #app #fff 1.5e2px 50% \"a\\\"b\" url(https://x.test/a.css) <!-- -->";
    let k1, e1 = anser::next_css_token(tok, css);
    t.assert_true(e1 == anser::AnserError.Ok && k1 == anser::CssTokKind.Whitespace, "ws after comment");
    let k2, _ = anser::next_css_token(tok, css);
    t.assert_true(k2 == anser::CssTokKind.Delim && tok.delim == '.', "dot delim");
    let k3, _ = anser::next_css_token(tok, css);
    t.assert_true(k3 == anser::CssTokKind.Ident && tok.text_buf[..] == "1a", "hex escape ident \\31 a -> 1a");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k4, _ = anser::next_css_token(tok, css);
    t.assert_true(k4 == anser::CssTokKind.Hash && tok.is_id && tok.text_buf[..] == "app", "#app id hash");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k5, _ = anser::next_css_token(tok, css);
    t.assert_true(k5 == anser::CssTokKind.Hash && tok.text_buf[..] == "fff", "#fff hash");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k6, _ = anser::next_css_token(tok, css);
    t.assert_true(
        k6 == anser::CssTokKind.Dimension && tok.num_val == 150.0 && tok.unit_buf[..] == "px",
        "1.5e2px scientific dimension",
    );
    let _, _ = anser::next_css_token(tok, css); // ws
    let k7, _ = anser::next_css_token(tok, css);
    t.assert_true(k7 == anser::CssTokKind.Percentage && tok.num_val == 50.0, "50% percentage");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k8, _ = anser::next_css_token(tok, css);
    t.assert_true(k8 == anser::CssTokKind.String && tok.text_buf[..] == "a\"b", "escaped string");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k9, _ = anser::next_css_token(tok, css);
    t.assert_true(k9 == anser::CssTokKind.Url && tok.text_buf[..] == "https://x.test/a.css", "unquoted url()");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k10, _ = anser::next_css_token(tok, css);
    t.assert_true(k10 == anser::CssTokKind.Cdo, "<!-- CDO");
    let _, _ = anser::next_css_token(tok, css); // ws
    let k11, _ = anser::next_css_token(tok, css);
    t.assert_true(k11 == anser::CssTokKind.Cdc, "--> CDC");

    // Token limit enforced fail-closed.
    var lim = anser::SandboxLimits { max_tokens: 2 };
    var ltok = anser::CssTokenizer { .. };
    anser::init_css_tokenizer(ltok, lim);
    let _, le1 = anser::next_css_token(ltok, "a b c d");
    let _, le2 = anser::next_css_token(ltok, "a b c d");
    let _, le3 = anser::next_css_token(ltok, "a b c d");
    t.assert_true(
        le1 == anser::AnserError.Ok && le2 == anser::AnserError.Ok
            && le3 == anser::AnserError.CssLimitExceeded,
        "tokenizer enforces max_tokens fail-closed",
    );
}

fn test_props_and_colors(t: lit::T&) {
    t.assert_true(anser::lookup_css_prop("display") == anser::CssProp.Display, "display prop");
    t.assert_true(anser::lookup_css_prop("BACKGROUND-COLOR") == anser::CssProp.BackgroundColor, "case-insensitive prop");
    t.assert_true(anser::lookup_css_prop("--theme-fg") == anser::CssProp.Custom, "custom prop");
    t.assert_true(anser::lookup_css_prop("not-a-prop") == anser::CssProp.Unknown, "unknown prop");
    t.assert_true(anser::parse_css_wide("revert") == anser::CssWide.Revert, "revert wide keyword");

    let c1, ok1 = anser::parse_css_color("#f0a");
    t.assert_true(ok1 && c1.kind == anser::ColorKind.Rgba && c1.rgba == 0xFF00AAFF, "#f0a");
    let c2, ok2 = anser::parse_css_color("#11223380");
    t.assert_true(ok2 && c2.rgba == 0x11223380, "#11223380");
    let c3, ok3 = anser::parse_css_color("rgb(255, 0, 128)");
    t.assert_true(ok3 && c3.rgba == 0xFF0080FF, "rgb legacy");
    let c4, ok4 = anser::parse_css_color("rgb(255 0 128 / 50%)");
    t.assert_true(ok4 && c4.rgba == 0xFF008080, "rgb modern space + slash alpha");
    let c5, ok5 = anser::parse_css_color("hsl(120, 100%, 50%)");
    t.assert_true(ok5 && c5.rgba == 0x00FF00FF, "hsl green");
    let c6, ok6 = anser::parse_css_color("rebeccapurple");
    t.assert_true(ok6 && c6.rgba == 0x663399FF, "named rebeccapurple");
    let c7, ok7 = anser::parse_css_color("CornflowerBlue");
    t.assert_true(ok7 && c7.rgba == 0x6495EDFF, "named cornflowerblue case-insensitive");
    let c8, ok8 = anser::parse_css_color("transparent");
    t.assert_true(ok8 && c8.kind == anser::ColorKind.Transparent && c8.rgba == 0, "transparent");
    let c9, ok9 = anser::parse_css_color("currentColor");
    t.assert_true(ok9 && c9.kind == anser::ColorKind.CurrentColor, "currentColor");
    let _, ok_bad = anser::parse_css_color("definitely-not-a-color");
    t.assert_false(ok_bad, "invalid color rejected");

    // Review Critical #2: huge / +Inf hue in hsl() must terminate cleanly without hanging.
    let c_big, ok_big = anser::parse_css_color("hsl(1e10, 100%, 50%)");
    t.assert_true(ok_big && c_big.kind == anser::ColorKind.Rgba, "huge hsl hue terminates in O(1)");
    let _, ok_inf = anser::parse_css_color("hsl(1e39, 100%, 50%)");
    t.assert_false(ok_inf, "infinite hsl hue rejected cleanly");
}

fn color_ch(rgba: u32, shift: u32) -> i64 {
    return (rgba >> shift) & 0xFF;
}

fn rgba_within(a: u32, b: u32, tol: i64) -> bool {
    for i in 4 {
        let sh = (i * 8) as! u32;
        let d = color_ch(a, sh) - color_ch(b, sh);
        if d < -tol || d > tol { return false; }
    }
    return true;
}

fn test_modern_colors_and_new_props(t: lit::T&) {
    t.assert_true(anser::lookup_css_prop("color-scheme") == anser::CssProp.ColorScheme, "prop color-scheme");
    t.assert_true(anser::lookup_css_prop("container") == anser::CssProp.Container, "prop container");
    t.assert_true(anser::lookup_css_prop("container-name") == anser::CssProp.ContainerName, "prop container-name");
    t.assert_true(anser::lookup_css_prop("container-type") == anser::CssProp.ContainerType, "prop container-type");
    t.assert_true(anser::lookup_css_prop("-webkit-line-clamp") == anser::CssProp.LineClamp, "prop boundary low");
    t.assert_true(anser::lookup_css_prop("display") == anser::CssProp.Display, "prop boundary mid");
    t.assert_true(anser::lookup_css_prop("z-index") == anser::CssProp.ZIndex, "prop boundary high");

    let ow, ok_w = anser::parse_css_color("oklab(1 0 0)");
    t.assert_true(ok_w && rgba_within(ow.rgba, 0xFFFFFFFF, 1), "oklab white");
    let ob, ok_b = anser::parse_css_color("oklab(0% 0 0 / 50%)");
    t.assert_true(ok_b && rgba_within(ob.rgba, 0x00000080, 1), "oklab black 50% alpha");

    let red_lch, ok_rl = anser::parse_css_color("oklch(0.62796 0.25768 29.234deg)");
    t.assert_true(ok_rl && rgba_within(red_lch.rgba, 0xFF0000FF, 3), "oklch pure sRGB red");
    let blue_turn, ok_bt = anser::parse_css_color("oklch(45.201% 0.31321 0.73345turn)");
    t.assert_true(ok_bt && rgba_within(blue_turn.rgba, 0x0000FFFF, 4), "oklch % L + turn hue blue");
    let ok_none, ok_n = anser::parse_css_color("oklch(50% 0 none / none)");
    t.assert_true(ok_n && (ok_none.rgba & 0xFF) == 0, "oklch none alpha -> 0");
    let _, ok_bad = anser::parse_css_color("oklch(0.5 0.2)");
    t.assert_false(ok_bad, "oklch with 2 args rejected");

    let cm_srgb, ok_cm1 = anser::parse_css_color("color-mix(in srgb, #ff0000 50%, #0000ff)");
    t.assert_true(ok_cm1 && rgba_within(cm_srgb.rgba, 0x800080FF, 2), "color-mix in srgb red+blue");
    let cm_lin, ok_cm2 = anser::parse_css_color("color-mix(in srgb-linear, #ffffff, #000000)");
    t.assert_true(ok_cm2 && color_ch(cm_lin.rgba, 24) > 170, "color-mix in srgb-linear brighter midpoint");
    let cm_oklch, ok_cm3 = anser::parse_css_color("color-mix(in oklch longer hue, oklch(0.7 0.2 30deg), oklch(0.7 0.2 90deg))");
    t.assert_true(ok_cm3 && cm_oklch.kind == anser::ColorKind.Rgba, "color-mix in oklch longer hue valid");
    let cm_under, ok_cm4 = anser::parse_css_color("color-mix(in oklab, #ff0000 20%, #00ff00 20%)");
    t.assert_true(ok_cm4 && rgba_within(cm_under.rgba & 0xFF, 0x66, 2), "color-mix <100% scales alpha to 40%");
    let _, bad_sp = anser::parse_css_color("color-mix(in srgb longer hue, red, blue)");
    t.assert_false(bad_sp, "hue interp rejected for rectangular color space");

    let ld_l, ok_ld1 = anser::parse_css_color("light-dark(#112233, oklch(0.9 0.05 240))", false);
    let ld_d, ok_ld2 = anser::parse_css_color("light-dark(#112233, oklch(0.9 0.05 240))", true);
    t.assert_true(ok_ld1 && ld_l.rgba == 0x112233FF, "light-dark light mode selects first arg");
    t.assert_true(
        ok_ld2 && color_ch(ld_d.rgba, 24) > 180 && color_ch(ld_d.rgba, 8) > 240,
        "light-dark dark mode selects second arg",
    );
    let _, bad_ld = anser::parse_css_color("light-dark(#112233, not-valid)");
    t.assert_false(bad_ld, "light-dark rejects if either branch is invalid");

    var gt: anser::CssLength[>..] = [];
    var cn: anser::CalcNode[>..]  = [];
    let u0 = anser::UnitCtx { .. };
    let _, _, rep_fill, ok_f = anser::css_parse_grid_template("repeat(auto-fill, minmax(100px, 1fr))", u0, cn, gt);
    let _, _, rep_fit, ok_ft = anser::css_parse_grid_template("repeat(auto-fit, minmax(100px, 1fr))", u0, cn, gt);
    t.assert_true(ok_f && rep_fill == anser::CssGridAutoRepeat.AutoFill, "auto-fill parsed distinctly");
    t.assert_true(ok_ft && rep_fit == anser::CssGridAutoRepeat.AutoFit, "auto-fit parsed distinctly");

    // Issue #68 security regression checks: huge / non-finite oklch and color-mix inputs.
    let huge_deg, ok_huge_deg = anser::parse_css_color("oklch(0.5 0.2 1e25deg)");
    t.assert_true(ok_huge_deg && huge_deg.kind == anser::ColorKind.Rgba, "oklch 1e25deg terminates cleanly");
    let _, bad_inf_hue = anser::parse_css_color("oklch(0.5 0.2 1e40)");
    t.assert_false(bad_inf_hue, "oklch 1e40 rejected fail-closed");
    let _, bad_inf_l = anser::parse_css_color("oklab(1e40 0 0)");
    t.assert_false(bad_inf_l, "oklab 1e40 rejected fail-closed");
    let _, bad_mix_inf1 = anser::parse_css_color("color-mix(in oklch, red 1e40%, blue 50%)");
    t.assert_false(bad_mix_inf1, "color-mix 1e40% rejected fail-closed");
    let _, bad_mix_inf2 = anser::parse_css_color("color-mix(in srgb, red 1e40%, blue 1e40%)");
    t.assert_false(bad_mix_inf2, "color-mix double 1e40% rejected fail-closed");
    let _, bad_mix_zero = anser::parse_css_color("color-mix(in oklch, red 0%, blue 0%)");
    t.assert_false(bad_mix_zero, "color-mix 0% weights rejected fail-closed");
}

fn test_lengths_calc_and_supports(t: lit::T&) {
    var calc_nodes: anser::CalcNode[>..] = [];
    let uctx = anser::UnitCtx {
        font_size_px:      20.0,
        root_font_size_px: 16.0,
        vw_px:             1280.0,
        vh_px:             800.0,
    };

    let l1, ok1 = anser::parse_css_length("16px", uctx, calc_nodes);
    t.assert_true(ok1 && l1.kind == anser::LengthKind.Px && l1.val == 16.0, "16px");
    let l2, ok2 = anser::parse_css_length("2rem", uctx, calc_nodes);
    t.assert_true(ok2 && l2.kind == anser::LengthKind.Px && l2.val == 32.0, "2rem -> 32px");
    let l3, ok3 = anser::parse_css_length("1.5em", uctx, calc_nodes);
    t.assert_true(ok3 && l3.kind == anser::LengthKind.Px && l3.val == 30.0, "1.5em -> 30px");
    let l4, ok4 = anser::parse_css_length("50vw", uctx, calc_nodes);
    t.assert_true(ok4 && l4.kind == anser::LengthKind.Px && l4.val == 640.0, "50vw -> 640px");

    let l5, ok5 = anser::parse_css_length("calc(100% - 2rem)", uctx, calc_nodes);
    t.assert_true(
        ok5 && l5.kind == anser::LengthKind.CalcLinear && l5.pct == 100.0 && l5.val == -32.0,
        "calc(100% - 2rem)",
    );

    let u800 = anser::UnitCtx {
        font_size_px:      16.0,
        root_font_size_px: 16.0,
        vw_px:             800.0,
        vh_px:             600.0,
    };
    let l6, ok6 = anser::parse_css_length("clamp(1rem, 2.5vw, 2rem)", u800, calc_nodes);
    t.assert_true(ok6 && l6.kind == anser::LengthKind.Px && l6.val == 20.0, "clamp pure px folds inline");

    let l7, ok7 = anser::parse_css_length("min(90%, 1200px)", uctx, calc_nodes);
    t.assert_true(ok7 && l7.kind == anser::LengthKind.CalcExpr, "min(90%, 1200px) emits CalcExpr");
    let ev_big = anser::eval_calc_length(calc_nodes[..], l7, 2000.0);
    let ev_sml = anser::eval_calc_length(calc_nodes[..], l7, 1000.0);
    t.assert_true(ev_big == 1200.0 && ev_sml == 900.0, "eval_calc_length resolves mixed %/px min()");

    let _, bad_div0 = anser::parse_css_length("calc(10px / 0)", uctx, calc_nodes);
    t.assert_false(bad_div0, "calc div-by-zero rejected");
    let _, bad_mul = anser::parse_css_length("calc(10px * 2px)", uctx, calc_nodes);
    t.assert_false(bad_mul, "calc px*px rejected");

    // Review Minor #1 & #2: clamp(min > max) yields min; trailing ops outside calc() rejected.
    let cl_inv, ok_cl_inv = anser::parse_css_length("clamp(100px, 200px, 20px)", uctx, calc_nodes);
    t.assert_true(ok_cl_inv && cl_inv.kind == anser::LengthKind.Px && cl_inv.val == 100.0, "clamp(min>max) returns min");
    let _, bad_trail = anser::parse_css_length("calc(10px) + 20px", uctx, calc_nodes);
    t.assert_false(bad_trail, "trailing arithmetic outside calc() rejected");

    t.assert_true(anser::is_supported_css_decl(anser::CssProp.Display, "grid"), "@supports display:grid");
    t.assert_false(anser::is_supported_css_decl(anser::CssProp.Display, "totally-invalid"), "@supports rejects invalid val");
    t.assert_true(anser::is_supported_css_decl(anser::CssProp.Custom, "123"), "@supports custom prop always true");
}

fn push_cp(
    entries: anser::CustomPropEntry[>..]&,
    buf:     u8[>..]&,
    prev:    u32,
    name:    const u8[:],
    val:     const u8[:],
) -> u32 {
    let ns = buf.len as! u32;
    buf.append(name);
    let vs = buf.len as! u32;
    buf.append(val);
    let idx = entries.len as! u32;
    entries.push(anser::CustomPropEntry {
        parent_prev: prev,
        name_hash:   anser::fnv1a_bytes(name),
        name_start:  ns,
        name_len:    name.len as! u32,
        val_start:   vs,
        val_len:     val.len as! u32,
    });
    return idx;
}

fn test_var_expansion_cycles_and_bombs(t: lit::T&) {
    var entries: anser::CustomPropEntry[>..] = [];
    var buf:     u8[>..]                     = [];
    var head:    u32                         = anser::CUSTOM_PROP_NONE;

    head = push_cp(entries, buf, head, "--b", "12px");
    head = push_cp(entries, buf, head, "--a", "var(--b)");
    head = push_cp(entries, buf, head, "--c", "red");
    head = push_cp(entries, buf, head, "--cyc1", "var(--cyc2)");
    head = push_cp(entries, buf, head, "--cyc2", "var(--cyc1)");

    var out: u8[>..] = [];
    t.assert_true(
        anser::expand_css_vars("padding: var(--a)", head, entries[..], buf[..], out)
            && out[..] == "padding: 12px",
        "nested var(--a) -> 12px",
    );

    out.clear();
    t.assert_true(
        anser::expand_css_vars("var(--missing, 1px solid var(--c, blue))", head, entries[..], buf[..], out)
            && out[..] == "1px solid red",
        "fallback with nested var()",
    );

    out.clear();
    t.assert_false(
        anser::expand_css_vars("var(--missing)", head, entries[..], buf[..], out),
        "missing var without fallback returns false",
    );

    // Review Focus: cyclic var() must fail closed cleanly.
    out.clear();
    t.assert_false(
        anser::expand_css_vars("var(--cyc1)", head, entries[..], buf[..], out),
        "indirect var() cycle detected and fails closed",
    );

    // Review Focus: exponential billion-laughs var() chain capped at 4096 bytes.
    var b_entries: anser::CustomPropEntry[>..] = [];
    var b_buf:     u8[>..]                     = [];
    var b_head:    u32                         = anser::CUSTOM_PROP_NONE;
    b_head = push_cp(b_entries, b_buf, b_head, "--v0", "aaaaaaaaaaaaaaaa");
    b_head = push_cp(b_entries, b_buf, b_head, "--v1", "var(--v0) var(--v0) var(--v0) var(--v0)");
    b_head = push_cp(b_entries, b_buf, b_head, "--v2", "var(--v1) var(--v1) var(--v1) var(--v1)");
    b_head = push_cp(b_entries, b_buf, b_head, "--v3", "var(--v2) var(--v2) var(--v2) var(--v2)");
    b_head = push_cp(b_entries, b_buf, b_head, "--v4", "var(--v3) var(--v3) var(--v3) var(--v3)");
    b_head = push_cp(b_entries, b_buf, b_head, "--v5", "var(--v4) var(--v4) var(--v4) var(--v4)");
    out.clear();
    t.assert_false(
        anser::expand_css_vars("var(--v5)", b_head, b_entries[..], b_buf[..], out),
        "billion-laughs var() chain capped fail-closed at 4096 bytes",
    );
}

fn main() {
    var runner = lit::new_runner("Anser CSS Tokens, Values, Calc & Var Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. CSS Syntax L3 Tokenizer & Limits", test_css_tokenizer);
    lit::run_case(runner, "2. Property LUT & CSS Color 4", test_props_and_colors);
    lit::run_case(runner, "3. Lengths, Calc/Min/Max/Clamp & Supports", test_lengths_calc_and_supports);
    lit::run_case(runner, "4. Custom Properties, Cycles & Billion-Laughs Cap", test_var_expansion_cycles_and_bombs);
    lit::run_case(runner, "5. Modern CSS Colors (#8), Container Props & Grid Repeat Enum", test_modern_colors_and_new_props);
    let ok = lit::finish(runner);
    assert(ok);
}
