// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Verification suite for anser Accessibility Tree builder and LLM snapshot serializer.
//
// RUN: goose build -o %t.exe %s
// RUN: %t.exe
import std;
import anser from "..";
import lit from "github.com/Lemon4ksan/goose-lit@v0.1.0";

fn build_snapshot(
    html:      const u8[:],
    scripting: anser::ScriptingMode = anser::ScriptingMode.Disabled,
) -> u8[>..], anser::AnserError {
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let perr = anser::parse_html(doc, html, scripting);
    if perr != anser::AnserError.Ok {
        var empty: u8[>..] = [];
        return empty, perr;
    }
    var tree = anser::A11yTree { .. };
    let berr = anser::build_a11y_tree(doc, tree);
    var out: u8[>..] = [];
    if berr == anser::AnserError.Ok {
        let _ = anser::format_a11y_tree(tree, doc, out);
    }
    return out, berr;
}

fn str_contains(hay: const u8[:], needle: const u8[:]) -> bool {
    guard needle.len <= hay.len else { return false; }
    var i: i64 = 0;
    while i + needle.len <= hay.len {
        if hay[i..i + needle.len] == needle { return true; }
        i += 1;
    }
    return false;
}

fn test_article_mixed_text_and_refs(t: lit::T&) {
    let html: const u8[:] = "<!DOCTYPE html><html><head><title>Merlin - Wikipedia</title><style>body{color:black}</style></head><body><nav><a href=\"/wiki/Merlin\">Article</a><a href=\"/wiki/Talk\">Talk</a></nav><main><h1>Merlin</h1><p>Plain paragraph.</p><aside><img alt=\"The Enchanter Merlin\" src=\"/m.jpg\"></aside></main></body></html>";
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let _ = anser::parse_html(doc, html);
    var tree = anser::A11yTree { .. };
    let err = anser::build_a11y_tree(doc, tree);
    t.assert_true(err == anser::AnserError.Ok, "build_a11y_tree ok");

    var out: u8[>..] = [];
    let ferr = anser::format_a11y_tree(tree, doc, out);
    t.assert_true(ferr == anser::AnserError.Ok, "format_a11y_tree ok");

    t.assert_true(str_contains(out[..], "document \"Merlin - Wikipedia\"\n"), "doc title");
    t.assert_true(str_contains(out[..], "  navigation\n"), "navigation landmark");
    t.assert_true(str_contains(out[..], "    link[e1] \"Article\" href=\"/wiki/Merlin\"\n"), "e1 Article");
    t.assert_true(str_contains(out[..], "    link[e2] \"Talk\" href=\"/wiki/Talk\"\n"), "e2 Talk");
    t.assert_true(str_contains(out[..], "    heading \"Merlin\" level=1\n"), "h1 level=1");
    t.assert_true(str_contains(out[..], "    paragraph \"Plain paragraph.\"\n"), "leaf p folded");
    t.assert_true(str_contains(out[..], "      img \"The Enchanter Merlin\"\n"), "img alt");
    t.assert_true(!str_contains(out[..], "body{color:black}"), "style pruned");

    // Verify ref_to_dom maps e1 and e2 back to the exact <a> nodes in Document.
    let dom_e1 = anser::resolve_a11y_ref(tree, 1);
    let dom_e2 = anser::resolve_a11y_ref(tree, 2);
    t.assert_true(dom_e1 != anser::NODE_NONE && doc.nodes[dom_e1].tag == anser::HtmlTag.A, "e1 -> <a>");
    let h1, _ = anser::get_attr(doc, dom_e1, anser::ATTR_HREF);
    let h2, _ = anser::get_attr(doc, dom_e2, anser::ATTR_HREF);
    t.assert_true(h1 == "/wiki/Merlin" && h2 == "/wiki/Talk", "e1/e2 href round-trip");
    t.assert_eq(anser::resolve_a11y_ref(tree, 99), anser::NODE_NONE, "unknown ref -> NODE_NONE");

    // Review Focus: mixed inline prose and flattened div/span text preservation.
    let html_mix: const u8[:] = "<!DOCTYPE html><html><body><p>Click <a href=\"/x\">here</a> now.</p><div><span>Hello</span> <span>world</span></div></body></html>";
    let out_mix, err_mix = build_snapshot(html_mix);
    t.assert_true(err_mix == anser::AnserError.Ok, "mixed inline ok");
    t.assert_true(str_contains(out_mix[..], "  paragraph\n    text \"Click\"\n    link[e1] \"here\" href=\"/x\"\n    text \"now.\"\n"), "mixed paragraph preserves ordered children without duplication");
    t.assert_true(str_contains(out_mix[..], "  text \"Hello world\"\n"), "flattened div/span prose coalesced");
}

fn test_roles_accname_pruning_and_aria(t: lit::T&) {
    let html_spa: const u8[:] = "<!DOCTYPE html><html><body><div role=\"button\" aria-haspopup=\"menu\">Apply</div><button disabled>Save</button><div role=\"button\" aria-disabled=\"true\">Nope</div><div tabindex=\"0\">Focusable</div><div tabindex=\"-1\">Target</div><a href=\"/cur\" aria-current=\"page\">Home</a><div role=\"slider\" aria-label=\"Volume\" aria-valuenow=\"42\"></div></body></html>";
    let out_spa, err_spa = build_snapshot(html_spa);
    t.assert_true(err_spa == anser::AnserError.Ok, "spa widgets ok");
    t.assert_true(str_contains(out_spa[..], "button[e1] \"Apply\" haspopup=\"menu\""), "SPA div role=button gets e1 + haspopup");
    t.assert_true(str_contains(out_spa[..], "button \"Save\" disabled"), "disabled button has no eN");
    t.assert_true(str_contains(out_spa[..], "button \"Nope\" disabled"), "aria-disabled button has no eN");
    t.assert_true(str_contains(out_spa[..], "generic[e2] \"Focusable\""), "tabindex=0 gets e2");
    t.assert_true(!str_contains(out_spa[..], "[e3] \"Target\""), "tabindex=-1 does NOT get eN");
    t.assert_true(str_contains(out_spa[..], "link[e3] \"Home\" href=\"/cur\" current=\"page\""), "link gets e3 + aria-current");
    t.assert_true(str_contains(out_spa[..], "slider[e4] \"Volume\" valuenow=\"42\""), "slider gets e4 + valuenow");

    let html_acc: const u8[:] = "<!DOCTYPE html><html><body><span id=\"l1\">First</span><span id=\"l2\">Name</span><input id=\"u\" aria-labelledby=\"l1 l2\" aria-label=\"ignored\"><label for=\"em\">Email</label><input id=\"em\" type=\"email\" required><label>Pass <input type=\"password\"></label><div hidden>Secret1</div><div aria-hidden=\"true\">Secret2</div><div style=\"color: red; display : none !important\">Secret3</div><template><button>Ghost</button></template><noscript><img alt=\"FallbackImg\"></noscript></body></html>";
    let out_off, e1 = build_snapshot(html_acc, anser::ScriptingMode.Disabled);
    t.assert_true(e1 == anser::AnserError.Ok, "accname off ok");
    t.assert_true(str_contains(out_off[..], "textbox[e1] \"First Name\""), "aria-labelledby wins over aria-label");
    t.assert_true(str_contains(out_off[..], "textbox[e2] \"Email\" required"), "label[for] + required");
    t.assert_true(str_contains(out_off[..], "textbox[e3] \"Pass\""), "enclosing label");
    t.assert_true(!str_contains(out_off[..], "Secret1"), "hidden pruned");
    t.assert_true(!str_contains(out_off[..], "Secret2"), "aria-hidden pruned");
    t.assert_true(!str_contains(out_off[..], "Secret3"), "inline style display:none pruned");
    t.assert_true(!str_contains(out_off[..], "Ghost"), "template pruned");
    t.assert_true(str_contains(out_off[..], "img \"FallbackImg\""), "noscript visible when scripting disabled");

    let out_on, e2 = build_snapshot(html_acc, anser::ScriptingMode.Enabled);
    t.assert_true(e2 == anser::AnserError.Ok, "accname on ok");
    t.assert_true(!str_contains(out_on[..], "FallbackImg"), "noscript pruned when scripting enabled");
}

fn test_review_regressions(t: lit::T&) {
    // Critical #1: <template> DocumentFragment must not leak title, id, or label[for] into A11yTree.
    let html_tmpl: const u8[:] = "<!DOCTYPE html><html><head><template><title>LEAKED_TITLE</title></template></head><body><template><span id=\"lbl\">LEAKED_LABEL</span><label for=\"inp\">LEAKED_FOR</label></template><input id=\"inp\" aria-labelledby=\"lbl\"></body></html>";
    let out_tmpl, e_tmpl = build_snapshot(html_tmpl);
    t.assert_true(e_tmpl == anser::AnserError.Ok, "template isolation build ok");
    t.assert_true(!str_contains(out_tmpl[..], "LEAKED_TITLE"), "template title must not leak");
    t.assert_true(!str_contains(out_tmpl[..], "LEAKED_LABEL"), "template id must not leak into aria-labelledby");
    t.assert_true(!str_contains(out_tmpl[..], "LEAKED_FOR"), "template label[for] must not leak");

    // Important #3: explicitly-named Generic descendants must not be dropped by leaf folding.
    let html_aria: const u8[:] = "<!DOCTYPE html><html><body><a href=\"/x\"><span aria-label=\"Home\"></span></a><p>Click <span aria-label=\"note\"></span> here</p></body></html>";
    let out_aria, e_aria = build_snapshot(html_aria);
    t.assert_true(e_aria == anser::AnserError.Ok, "aria generic child ok");
    t.assert_true(str_contains(out_aria[..], "\"Home\""), "span aria-label inside link preserved");
    t.assert_true(str_contains(out_aria[..], "\"note\""), "span aria-label inside paragraph preserved");

    // Important #7: <details> group + expanded/collapsed state, and <textarea> child text -> value.
    let html_dt: const u8[:] = "<!DOCTYPE html><html><body><details open><summary>More</summary><p>Body</p></details><details><summary>Closed</summary></details><textarea aria-label=\"Bio\">hello world</textarea></body></html>";
    let out_dt, e_dt = build_snapshot(html_dt);
    t.assert_true(e_dt == anser::AnserError.Ok, "details and textarea ok");
    t.assert_true(str_contains(out_dt[..], "group expanded\n"), "open details emits group expanded");
    t.assert_true(str_contains(out_dt[..], "group collapsed\n"), "closed details emits group collapsed");
    t.assert_true(str_contains(out_dt[..], "textbox[e3] \"Bio\" value=\"hello world\"\n"), "textarea text bound to value");
    t.assert_true(!str_contains(out_dt[..], "text \"hello world\""), "textarea does not duplicate text child");

    // Important #4: A11yTree enforces max_text_bytes ceiling.
    var doc = anser::Document { .. };
    var lim = anser::SandboxLimits { .. };
    lim.max_text_bytes = 64;
    let ierr = anser::init_document(doc, lim);
    t.assert_true(ierr == anser::AnserError.Ok, "small max_text_bytes init ok");
    let perr = anser::parse_html(doc, "<span id=\"a\">1234567890</span><input aria-labelledby=\"a a a a a a a a\">");
    t.assert_true(perr == anser::AnserError.Ok, "small doc parses under 64 bytes");
    var tree = anser::A11yTree { .. };
    let berr = anser::build_a11y_tree(doc, tree);
    t.assert_true(berr == anser::AnserError.TextLimitExceeded, "a11y tree text ceiling enforced");
}

fn build_styled_snapshot(
    html: const u8[:],
    vp:   anser::Viewport,
) -> u8[>..], anser::AnserError {
    var doc = anser::Document { .. };
    let _ = anser::init_document(doc);
    let perr = anser::parse_html(doc, html);
    if perr != anser::AnserError.Ok {
        var empty: u8[>..] = [];
        return empty, perr;
    }
    var styles = anser::StyleTree { .. };
    let serr = anser::compute_document_styles(doc, vp, styles);
    if serr != anser::AnserError.Ok {
        var empty: u8[>..] = [];
        return empty, serr;
    }
    var tree = anser::A11yTree { .. };
    let berr = anser::build_a11y_tree_styled(doc, styles, tree);
    var out: u8[>..] = [];
    if berr == anser::AnserError.Ok {
        let _ = anser::format_a11y_tree(tree, doc, out);
    }
    return out, berr;
}

fn test_styled_a11y_visibility(t: lit::T&) {
    let vp_desk = anser::Viewport { width_px: 1280.0, height_px: 800.0 };
    let vp_mob = anser::Viewport { width_px: 375.0, height_px: 812.0 };

    // 1. display: none prunes entire subtree even if descendant sets display: block.
    let h1 = "<!DOCTYPE html><html><head><style>.hide { display: none; } .show { display: block; }</style></head><body><div class=\"hide\"><button>Gone</button><button class=\"show\">StillGone</button></div><p>Kept</p></body></html>";
    let out1, e1 = build_styled_snapshot(h1, vp_desk);
    t.assert_true(e1 == anser::AnserError.Ok, "styled display:none ok");
    t.assert_true(!str_contains(out1[..], "Gone"), "display:none prunes descendant button");
    t.assert_true(!str_contains(out1[..], "StillGone"), "child display:block cannot escape parent display:none");
    t.assert_true(str_contains(out1[..], "Kept"), "visible sibling preserved");

    // 2. Review Focus: visibility: hidden skips direct text while reviving visibility: visible children.
    let h2 = "<!DOCTYPE html><html><head><style>.vh { visibility: hidden; } .vv { visibility: visible; }</style></head><body><div class=\"vh\">Hidden text <button class=\"vv\">VisibleBtn</button></div></body></html>";
    let out2, e2 = build_styled_snapshot(h2, vp_desk);
    t.assert_true(e2 == anser::AnserError.Ok, "styled visibility ok");
    t.assert_true(!str_contains(out2[..], "Hidden text"), "visibility:hidden omits direct text");
    t.assert_true(str_contains(out2[..], "button[e1] \"VisibleBtn\""), "visibility:visible descendant revived");

    // 3. CSS var() + @media responsive visibility.
    let h3 = "<!DOCTYPE html><html><head><style>:root { --d: none; } .v { display: var(--d); } .mobile-only { display: none; } @media (max-width: 600px) { .mobile-only { display: block; } }</style></head><body><p class=\"v\">VarHidden</p><p class=\"mobile-only\">MobileMenu</p></body></html>";
    let out3_d, e3d = build_styled_snapshot(h3, vp_desk);
    let out3_m, e3m = build_styled_snapshot(h3, vp_mob);
    t.assert_true(e3d == anser::AnserError.Ok && e3m == anser::AnserError.Ok, "var + media styled ok");
    t.assert_true(!str_contains(out3_d[..], "VarHidden"), "var(--d) display:none pruned");
    t.assert_true(!str_contains(out3_d[..], "MobileMenu"), "@media hides mobile-only on desktop");
    t.assert_true(str_contains(out3_m[..], "MobileMenu"), "@media reveals mobile-only on mobile");

    // 4. Closed <details> body pruned via UA stylesheet; open <details> body shown.
    let h4 = "<!DOCTYPE html><html><body><details><summary>Toggle</summary><p>HiddenBody</p></details><details open><summary>OpenSum</summary><p>ShownBody</p></details></body></html>";
    let out4, e4 = build_styled_snapshot(h4, vp_desk);
    t.assert_true(e4 == anser::AnserError.Ok, "details styled ok");
    t.assert_true(str_contains(out4[..], "group collapsed\n"), "closed details group collapsed");
    t.assert_true(str_contains(out4[..], "summary[e1] \"Toggle\""), "closed details summary visible");
    t.assert_true(!str_contains(out4[..], "HiddenBody"), "closed details body pruned via UA CSS");
    t.assert_true(str_contains(out4[..], "ShownBody"), "open details body visible");

    // 5. Review Focus: <template><style>body { display: none; }</style></template> must not hide <body>.
    let h5 = "<!DOCTYPE html><html><body><template><style>body { display: none; }</style></template><p>Safe</p></body></html>";
    let out5, e5 = build_styled_snapshot(h5, vp_desk);
    t.assert_true(e5 == anser::AnserError.Ok, "template isolation styled ok");
    t.assert_true(str_contains(out5[..], "Safe"), "template style does not hide body");
}

fn main() {
    var runner = lit::new_runner("Anser Accessibility Tree & LLM Snapshot Suite", lit::Verbosity.Verbose);
    lit::run_case(runner, "1. Article Hierarchy, Mixed Inline & Refs", test_article_mixed_text_and_refs);
    lit::run_case(runner, "2. Roles, ACCNAME, Pruning & Rare ARIA", test_roles_accname_pruning_and_aria);
    lit::run_case(runner, "3. Review Regressions (Template Isolation, ARIA Children, Details/Textarea, Limits)", test_review_regressions);
    lit::run_case(runner, "4. Styled A11yTree Visibility, var(), @media & Details", test_styled_a11y_visibility);
    let ok = lit::finish(runner);
    assert(ok);
}
