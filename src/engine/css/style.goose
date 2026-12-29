// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS Cascade Level 5, rightmost-selector rule bucketing, var() resolution,
// flat SoA StyleTree computation, and ComputedStyle formatter.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;
import engine.css.selector_parser;
import engine.css.selector_matcher;
import engine.css.tokenizer;
import engine.css.values;
import engine.css.color;
import engine.css.length;
import engine.css.keywords;
import engine.css.parser;
import engine.css.style_types;
import engine.css.shorthands;
import engine.css.apply;

const RULE_LINK_NONE: u32 = 0xFFFFFFFF;

struct RuleEntry {
    rule_idx:      u32        = 0,
    sel_idx:       u32        = 0,
    key_hash:      u32        = 0,
    next:          u32        = RULE_LINK_NONE,
    anc_mask:      u64        = 0,
    key_start:     u32        = 0,
    key_len:       u32        = 0,
    pseudo:        PseudoElem = PseudoElem.None,
    trivial_match: bool       = false,
}

const BLOOM_EMPTY: u64 = 0;
const BLOOM_ALL:   u64 = 0xFFFFFFFFFFFFFFFF;

const MATCH_FLAG_CUSTOM:       u8 = 1;
const MATCH_FLAG_FONT_SIZE:    u8 = 2;
const MATCH_FLAG_HAS_VAR:      u8 = 4;
const MATCH_FLAG_HAS_WIDE:     u8 = 8;
const MATCH_FLAG_HAS_REVERT:   u8 = 16;
const MATCH_FLAG_COLOR_SCHEME: u8 = 32;

struct AncContainer {
    depth:     u32  = 0,
    name_hash: u32  = 0,
    is_size:   bool = false,
    width_px:  f32  = 0.0,
    height_px: f32  = 0.0,
}

struct ContainerCtx {
    containers: AncContainer[..64] = [],
    viewport:   Viewport           = Viewport { .. },
}

fn style_effective_prefers_dark(cs: CssColorScheme, vp_dark: bool) -> bool {
    if cs == CssColorScheme.Dark { return true; }
    if cs == CssColorScheme.Light { return false; }
    return vp_dark;
}

fn style_cond_needs_block_size(cond: const u8[:]) -> bool {
    let n = cond.len;
    for i in n {
        if i + 6 <= n && ascii_eq_ignore_case(cond[i..i + 6], "height") { return true; }
        if i + 10 <= n && ascii_eq_ignore_case(cond[i..i + 10], "block-size") { return true; }
    }
    return false;
}

fn style_eval_single_container_cond(
    cc:       CssContainerCond,
    cond_raw: const u8[:],
    cctx:     const ContainerCtx&,
) -> bool {
    let needs_block = style_cond_needs_block_size(cond_raw);
    var ci = cctx.containers.len;
    while ci > 0 {
        ci -= 1;
        let c = cctx.containers[ci];
        if cc.name_hash != 0 && c.name_hash != cc.name_hash { continue; }
        if needs_block && !c.is_size { continue; }
        if cond_raw.len == 0 { return true; }
        let cvp = Viewport {
            width_px:               c.width_px,
            height_px:              c.height_px,
            prefers_dark:           cctx.viewport.prefers_dark,
            prefers_reduced_motion: cctx.viewport.prefers_reduced_motion,
            scripting:              cctx.viewport.scripting,
        };
        return eval_media_cond_expr(cond_raw, cvp);
    }
    return false;
}

fn style_eval_container_chain(
    sheet:    const StyleSheet&,
    cond_idx: i32,
    cctx:     const ContainerCtx&,
) -> bool {
    var ci = cond_idx;
    var steps: i64 = 0;
    let clen = sheet.container_conds.len;
    while ci >= 0 && ci < clen && steps < 32 {
        let cc = sheet.container_conds[ci];
        let cond_raw = sheet_raw_slice(sheet, cc.cond_start, cc.cond_len);
        guard style_eval_single_container_cond(cc, cond_raw, cctx) else { return false; }
        ci = cc.parent_idx;
        steps += 1;
    }
    return true;
}

fn style_resolve_len_px(l: CssLength, basis: f32) -> f32, bool {
    if l.kind == LengthKind.Px { return l.val, true; }
    if l.kind == LengthKind.Percent { return basis * l.pct * 0.01, true; }
    if l.kind == LengthKind.CalcLinear { return basis * l.pct * 0.01 + l.val, true; }
    return 0.0, false;
}

fn style_len_px_or_zero(l: CssLength, basis: f32) -> f32 {
    let v, ok = style_resolve_len_px(l, basis);
    return if ok { v } else { 0.0 };
}

fn style_estimate_container_size(
    st:        const ComputedStyle&,
    avail_w:   f32,
    avail_h:   f32,
    has_def_h: bool,
) -> f32, f32, bool {
    let pad_h = style_len_px_or_zero(st.padding_left, avail_w)
        + style_len_px_or_zero(st.padding_right, avail_w)
        + st.border_left_width_px + st.border_right_width_px;
    let mar_h = style_len_px_or_zero(st.margin_left, avail_w)
        + style_len_px_or_zero(st.margin_right, avail_w);
    let w_val, w_ok = style_resolve_len_px(st.width, avail_w);
    var w: f32 = if w_ok {
        if st.box_sizing == CssBoxSizing.BorderBox { w_val - pad_h } else { w_val }
    } else {
        avail_w - mar_h - pad_h
    };
    let max_wv, max_wok = style_resolve_len_px(st.max_width, avail_w);
    if max_wok {
        let mw = if st.box_sizing == CssBoxSizing.BorderBox { max_wv - pad_h } else { max_wv };
        if w > mw { w = mw; }
    }
    let min_wv, min_wok = style_resolve_len_px(st.min_width, avail_w);
    if min_wok {
        let nw = if st.box_sizing == CssBoxSizing.BorderBox { min_wv - pad_h } else { min_wv };
        if w < nw { w = nw; }
    }
    if w < 0.0 { w = 0.0; }

    let pad_v = style_len_px_or_zero(st.padding_top, avail_w)
        + style_len_px_or_zero(st.padding_bottom, avail_w)
        + st.border_top_width_px + st.border_bottom_width_px;
    var h: f32 = 0.0;
    var out_has_h = false;
    if st.height.kind == LengthKind.Px || (has_def_h && st.height.kind != LengthKind.Auto) {
        let hv, hok = style_resolve_len_px(st.height, avail_h);
        if hok {
            h = if st.box_sizing == CssBoxSizing.BorderBox { hv - pad_v } else { hv };
            if h < 0.0 { h = 0.0; }
            out_has_h = true;
        }
    }
    return w, h, out_has_h;
}

// Compile-time Bloom bits (`css_bloom_bits(fnv1a_ascii_lower(HTML_TAG_NAMES[t]))`)
// for all 137 known HTML5 tags so element cascade never hashes tag names per node.
const HTML_TAG_BLOOM: u64[137] = [
    0x0000000000000000, 0x0000101000000000, 0x4000000000040000, 0x0000002000080000,
    0x0040000000020000, 0x0000000000000030, 0x0000000022000000, 0x0008000000000080,
    0x0000004002000000, 0x0080002000000000, 0x0000000001080000, 0x0000002000020000,
    0x0000000001004000, 0x0010001000000000, 0x0020000000000020, 0x0240000000000000,
    0x0000000440000000, 0x0020002000000000, 0x0020000000040000, 0x0002000000020000,
    0x0002000000000200, 0x0002002000000000, 0x0000000000040010, 0x0200000040000000,
    0x0018000000000000, 0x0002000000020000, 0x0000000000000100, 0x0000002000000400,
    0x0000000202000000, 0x0020000000000001, 0x0200000000000400, 0x0000002000004000,
    0x4008000000000000, 0x0200000000000004, 0x0000000000100040, 0x0000200000000100,
    0x0008000000002000, 0x0000000010000020, 0x0080000000008000, 0x0000000002004000,
    0x2000800000000000, 0x0000040000200000, 0x0000000000100200, 0x0000000000010400,
    0x0004000000400000, 0x0000000020000080, 0x0000004000000040, 0x0800000040000000,
    0x0000000000440000, 0x8000000000008000, 0x0000100000000200, 0x0000000002000008,
    0x2000000000000040, 0x0048000000000000, 0x0000800000000008, 0x0000000100020000,
    0x1000000040000000, 0x9000000000000000, 0x0000000080010000, 0x0000000000800010,
    0x0000000200400000, 0x0000000000100010, 0x2800000000000000, 0x0000000000801000,
    0x0010000000000000, 0x0041000000000000, 0x2000000080000000, 0x0002001000000000,
    0x0020000000000040, 0x0000020002000000, 0x0000008080000000, 0x0000000000000100,
    0x4002000000000000, 0x0000000100040000, 0x0000000200000800, 0x0000004000008000,
    0x0410000000000000, 0x2000000001000000, 0x8000000400000000, 0x0084000000000000,
    0x2000000000004000, 0x0000008000000004, 0x0000000000000104, 0x0000400000020000,
    0x0404000000000000, 0x0040000000000800, 0x0000200000000080, 0x0000400000100000,
    0x1000000000000010, 0x0000800000008000, 0x0004000001000000, 0x0000000000004200,
    0x0000000100100000, 0x0000004080000000, 0x0200000000000040, 0x0000000010000200,
    0x0000000000200002, 0x8000000000008000, 0x0048000000000000, 0x0201000000000000,
    0x0000200000002000, 0x0000000000400004, 0x0000000000800010, 0x4000040000000000,
    0x0000020400000000, 0x0008000000001000, 0x0000200001000000, 0x0002000020000000,
    0x0000000000041000, 0x0000008001000000, 0x0000000000000802, 0x2000000000008000,
    0x0420000000000000, 0x0800000000400000, 0x0000001000200000, 0x0000000010080000,
    0x8004000000000000, 0x0400000200000000, 0x0000800080000000, 0x0000080000002000,
    0x0000000000000022, 0x0000010000000800, 0x0800008000000000, 0x0000000008010000,
    0x0000000004020000, 0x0400000002000000, 0x0000801000000000, 0x0000000000100200,
    0x0000000000000009, 0x1001000000000000, 0x0020002000000000, 0x0001000000010000,
    0x0010000010000000, 0x4000000040000000, 0x0000300000000000, 0x0080000000000400,
    0x0000040200000000,
];

inline fn css_bloom_bits(h: u32) -> u64 {
    let b0: u64 = (1 as u64) << (h & 63);
    let b1: u64 = (1 as u64) << ((h >> 6) & 63);
    return b0 | b1;
}

fn selector_ancestor_bloom(
    sels:         const SelectorList&,
    sel_idx:      u32,
    has_anc_attr: bool&,
) -> u64 {
    guard sel_idx < sels.selectors.len else { return BLOOM_EMPTY; }
    let csel = sels.selectors[sel_idx];
    guard csel.comp_len >= 2 else { return BLOOM_EMPTY; }
    var mask = BLOOM_EMPTY;
    let comp_len: i64 = csel.comp_len;
    for ci in 1..comp_len {
        let right = sels.compounds[csel.comp_start + ci];
        if right.comb_from_left != Combinator.Descendant && right.comb_from_left != Combinator.Child {
            continue;
        }
        let anc = sels.compounds[csel.comp_start + ci - 1];
        for si in anc.simple_len {
            let s = sels.simples[(anc.simple_start as i64) + si];
            if s.kind == SimpleKind.Id || s.kind == SimpleKind.Class {
                let name = sel_str(sels, s.name_start, s.name_len);
                if name.len > 0 { mask |= css_bloom_bits(fnv1a_bytes(name)); }
                continue;
            }
            if s.kind == SimpleKind.Attr && s.name_len > 0 {
                let aname = sel_str(sels, s.name_start, s.name_len);
                if aname.len == 0 { continue; }
                mask |= css_bloom_bits(fnv1a_ascii_lower(aname));
                has_anc_attr = true;
                continue;
            }
            if s.kind != SimpleKind.Tag { continue; }
            if s.tag != HtmlTag.Unknown && s.name_len == 0 {
                mask |= HTML_TAG_BLOOM[html_tag_idx(s.tag)];
                continue;
            }
            let tname = if s.name_len > 0 { sel_str(sels, s.name_start, s.name_len) }
            else { html_tag_name(s.tag) };
            if tname.len > 0 { mask |= css_bloom_bits(fnv1a_ascii_lower(tname)); }
        }
    }
    return mask;
}

fn rule_entry_trivial_info(
    sels: const SelectorList&,
    si:   u32,
    kind: RuleBucketKind,
    tag:  HtmlTag,
) -> bool, u32, u32 {
    guard si < sels.selectors.len else { return false, 0, 0; }
    let csel = sels.selectors[si];
    guard csel.comp_len == 1 else { return false, 0, 0; }
    let comp = sels.compounds[csel.comp_start];
    guard comp.simple_len == 1 else { return false, 0, 0; }
    let s = sels.simples[comp.simple_start];
    match kind {
        Universal => { return s.kind == SimpleKind.Universal, 0, 0; },
        Root => { return s.kind == SimpleKind.PseudoRoot, 0, 0; },
        Tag => { return tag != HtmlTag.Unknown && s.kind == SimpleKind.Tag && s.tag == tag, 0, 0; },
        Class => { return s.kind == SimpleKind.Class, s.name_start, s.name_len; },
        Id => { return s.kind == SimpleKind.Id, s.name_start, s.name_len; },
        _ => { return false, 0, 0; },
    }
}

fn rule_index_insert_tag_entry(
    idx:      RuleIndex&,
    ri:       u32,
    si:       u32,
    ei:       u32,
    anc_mask: u64,
    pseudo:   PseudoElem,
    tag:      HtmlTag,
    key:      const u8[:],
    is_triv:  bool,
) {
    if tag != HtmlTag.Unknown {
        let ti = html_tag_idx(tag);
        idx.entries.push(RuleEntry {
            rule_idx: ri, sel_idx: si, key_hash: 0,
            next:     idx.known_tag_heads[ti], anc_mask: anc_mask,
            pseudo:   pseudo, trivial_match: is_triv,
        });
        idx.known_tag_heads[ti] = ei;
        return;
    }
    let h = fnv1a_ascii_lower(key);
    let slot = h & 63;
    idx.entries.push(RuleEntry {
        rule_idx: ri, sel_idx: si, key_hash: h,
        next:     idx.tag_heads[slot], anc_mask: anc_mask, pseudo: pseudo,
    });
    idx.tag_heads[slot] = ei;
}

fn rule_index_insert_entry(
    idx:      RuleIndex&,
    sels:     const SelectorList&,
    ri:       u32,
    si:       u32,
    anc_mask: u64,
    pseudo:   PseudoElem,
    kind:     RuleBucketKind,
    tag:      HtmlTag,
    key:      const u8[:],
) {
    if kind == RuleBucketKind.NeverMatch { return; }
    let ei = idx.entries.len as! u32;
    let is_triv, ks, kl = rule_entry_trivial_info(sels, si, kind, tag);
    match kind {
        Id => {
            idx.has_id_rules = true;
            let h = fnv1a_bytes(key);
            let slot = h & 255;
            idx.entries.push(RuleEntry {
                rule_idx:      ri,
                sel_idx:       si,
                key_hash:      h,
                next:          idx.id_heads[slot],
                anc_mask:      anc_mask,
                key_start:     ks,
                key_len:       kl,
                pseudo:        pseudo,
                trivial_match: is_triv,
            });
            idx.id_heads[slot] = ei;
        },
        Class => {
            let h = fnv1a_bytes(key);
            let slot = h & 1023;
            idx.entries.push(RuleEntry {
                rule_idx:      ri,
                sel_idx:       si,
                key_hash:      h,
                next:          idx.class_heads[slot],
                anc_mask:      anc_mask,
                key_start:     ks,
                key_len:       kl,
                pseudo:        pseudo,
                trivial_match: is_triv,
            });
            idx.class_heads[slot] = ei;
        },
        Attr => {
            idx.has_attr_rules = true;
            let h = fnv1a_ascii_lower(key);
            let slot = h & 255;
            idx.entries.push(RuleEntry {
                rule_idx: ri,
                sel_idx:  si,
                key_hash: h,
                next:     idx.attr_heads[slot],
                anc_mask: anc_mask,
                pseudo:   pseudo,
            });
            idx.attr_heads[slot] = ei;
        },
        Tag => {
            rule_index_insert_tag_entry(idx, ri, si, ei, anc_mask, pseudo, tag, key, is_triv);
        },
        Root => {
            idx.entries.push(RuleEntry {
                rule_idx:      ri,
                sel_idx:       si,
                key_hash:      0,
                next:          idx.root_head,
                anc_mask:      anc_mask,
                pseudo:        pseudo,
                trivial_match: is_triv,
            });
            idx.root_head = ei;
        },
        Universal => {
            idx.entries.push(RuleEntry {
                rule_idx:      ri,
                sel_idx:       si,
                key_hash:      0,
                next:          idx.univ_head,
                anc_mask:      anc_mask,
                pseudo:        pseudo,
                trivial_match: is_triv,
            });
            idx.univ_head = ei;
        },
        NeverMatch => {},
    }
}

struct RuleIndex {
    id_heads:        u32[256]       = [0; 256],
    class_heads:     u32[1024]      = [0; 1024],
    attr_heads:      u32[256]       = [0; 256],
    tag_heads:       u32[64]        = [0; 64],
    known_tag_heads: u32[137]       = [0; 137],
    root_head:       u32            = RULE_LINK_NONE,
    univ_head:       u32            = RULE_LINK_NONE,
    has_id_rules:    bool           = false,
    has_attr_rules:  bool           = false,
    has_anc_attr:    bool           = false,
    entries:         RuleEntry[>..] = [],
}

fn init_rule_index(idx: RuleIndex&) {
    if idx.entries.len > 0 { idx.entries.clear(); }
    for i in 256 {
        idx.id_heads[i] = RULE_LINK_NONE;
        idx.attr_heads[i] = RULE_LINK_NONE;
    }
    for i in 64 { idx.tag_heads[i] = RULE_LINK_NONE; }
    for i in 137 { idx.known_tag_heads[i] = RULE_LINK_NONE; }
    for i in 1024 {
        idx.class_heads[i] = RULE_LINK_NONE;
    }
    idx.root_head = RULE_LINK_NONE;
    idx.univ_head = RULE_LINK_NONE;
    idx.has_id_rules = false;
    idx.has_attr_rules = false;
    idx.has_anc_attr = false;
}

fn fnv1a_ascii_lower(s: const u8[:]) -> u32 {
    var h: u32 = 2166136261;
    for b in s {
        let lb: u32 = if b >= 'A' && b <= 'Z' { b + 32 } else { b };
        h = (h ^ lb) * 16777619;
    }
    return h;
}

fn rule_index_unwrap_group(
    idx:      RuleIndex&,
    sels:     const SelectorList&,
    ri:       u32,
    si:       u32,
    pe:       PseudoElem,
    grp:      SelGroup,
    anc_mask: u64,
    kind:     RuleBucketKind,
    tag:      HtmlTag,
    key:      const u8[:],
) -> RuleBucketKind, HtmlTag, const u8[:], u64, bool, bool {
    var live_cnt:  u32 = 0;
    var last_live: u32 = 0;
    var all_tags = grp.sel_len > 0 && grp.sel_len <= 16;
    let blen: i64 = grp.sel_len;
    for bi in blen {
        let bsi = grp.sel_start + (bi as! u32);
        let bk, _, _ = selector_rightmost_key(sels, bsi);
        if bk == RuleBucketKind.NeverMatch { continue; }
        live_cnt += 1;
        last_live = bsi;
        if bk != RuleBucketKind.Tag { all_tags = false; }
    }
    if live_cnt == 0 {
        return RuleBucketKind.NeverMatch, tag, key, anc_mask, false, true;
    }
    if live_cnt == 1 {
        let ik, itag, ikey = selector_rightmost_key(sels, last_live);
        guard ik != RuleBucketKind.Universal else { return kind, tag, key, anc_mask, false, false; }
        let nmask = anc_mask | selector_ancestor_bloom(sels, last_live, idx.has_anc_attr);
        return ik, itag, ikey, nmask, false, true;
    }
    guard all_tags else { return kind, tag, key, anc_mask, false, false; }
    for bi in blen {
        let bsi = grp.sel_start + (bi as! u32);
        let bk, btag, bkey = selector_rightmost_key(sels, bsi);
        if bk != RuleBucketKind.Tag { continue; }
        let bmask = anc_mask | selector_ancestor_bloom(sels, bsi, idx.has_anc_attr);
        rule_index_insert_entry(idx, sels, ri, si, bmask, pe, bk, btag, bkey);
    }
    return kind, tag, key, anc_mask, true, true;
}

fn rule_index_index_selector(
    idx:  RuleIndex&,
    sels: const SelectorList&,
    ri:   u32,
    si:   u32,
) {
    guard si < sels.selectors.len else { return; }
    let pe = sels.selectors[si].pseudo_elem;
    guard pe == PseudoElem.None || pe == PseudoElem.Before || pe == PseudoElem.After else { return; }
    var kind, tag, key = selector_rightmost_key(sels, si);
    guard kind != RuleBucketKind.NeverMatch else { return; }
    var anc_mask = selector_ancestor_bloom(sels, si, idx.has_anc_attr);
    if kind == RuleBucketKind.Universal && sels.selectors[si].comp_len > 0 {
        let csel = sels.selectors[si];
        let comp = sels.compounds[(csel.comp_start as i64) + csel.comp_len - 1];
        for k in comp.simple_len {
            let s = sels.simples[(comp.simple_start as i64) + k];
            let is_grp = s.kind == SimpleKind.PseudoWhere || s.kind == SimpleKind.PseudoIs;
            if !is_grp || s.sub_group == SEL_GROUP_NONE || s.sub_group >= sels.groups.len {
                continue;
            }
            let nk, nt, nkey, nm, inserted, stop = rule_index_unwrap_group(
                idx, sels, ri, si, pe, sels.groups[s.sub_group], anc_mask, kind, tag, key,
            );
            kind = nk;
            tag = nt;
            key = nkey;
            anc_mask = nm;
            if inserted { return; }
            if stop { break; }
        }
    }
    guard kind != RuleBucketKind.NeverMatch else { return; }
    rule_index_insert_entry(idx, sels, ri, si, anc_mask, pe, kind, tag, key);
}

fn build_rule_index(sheet: const StyleSheet&, sels: const SelectorList&, idx: RuleIndex&) {
    init_rule_index(idx);
    for ri in sheet.rules.len {
        let r = sheet.rules[ri];
        for off in r.sel_len {
            rule_index_index_selector(idx, sels, ri as! u32, r.sel_start + off);
        }
    }
}

struct MatchedDecl {
    band_layer: u64  = 0,
    spec_key:   u64  = 0,
    ord_key:    u64  = 0,
    decl_idx:   u32  = 0,
    is_inline:  bool = false,
}

inline fn matched_decl_lt(a: MatchedDecl, b: MatchedDecl) -> bool {
    if a.band_layer != b.band_layer { return a.band_layer < b.band_layer; }
    if a.spec_key != b.spec_key { return a.spec_key < b.spec_key; }
    return a.ord_key < b.ord_key;
}

fn sort_matched_decls(arr: MatchedDecl[:]) {
    let n = arr.len;
    if n <= 1 { return; }
    if n <= 16 {
        var i: i64 = 1;
        while i < n {
            let tmp = arr[i];
            var j = i;
            while j > 0 && matched_decl_lt(tmp, arr[j - 1]) {
                arr[j] = arr[j - 1];
                j -= 1;
            }
            arr[j] = tmp;
            i += 1;
        }
        return;
    }
    var gap = n / 2;
    while gap > 0 {
        var i = gap;
        while i < n {
            let tmp = arr[i];
            var j = i;
            while j >= gap && matched_decl_lt(tmp, arr[j - gap]) {
                arr[j] = arr[j - gap];
                j -= gap;
            }
            arr[j] = tmp;
            i += 1;
        }
        gap /= 2;
    }
}

fn calc_cascade_band(origin: CssOrigin, layer_id: u32, important: bool, is_inline: bool) -> u8, u32 {
    if is_inline {
        if important { return 6, 0; }
        return 3, 0;
    }
    if origin == CssOrigin.UserAgent {
        if important { return 7, 0; }
        return 0, 0;
    }
    // Author origin — CSS Cascade Level 5 @layer priority and !important inversion.
    if !important {
        if layer_id == LAYER_UNLAYERED { return 2, 0; }
        return 1, layer_id;
    }
    if layer_id == LAYER_UNLAYERED { return 4, 0; }
    return 5, 0xFFFFFFFF - layer_id;
}

fn find_layer_id(sheet: const StyleSheet&, name: const u8[:]) -> u32 {
    for i in sheet.layers.len {
        let lay = sheet.layers[i];
        if lay.name_len == name.len && sheet_raw_slice(sheet, lay.name_start, lay.name_len) == name
        {
            return lay.id;
        }
    }
    return LAYER_UNLAYERED;
}

fn layer_name_lt(sheet: const StyleSheet&, id_a: u32, id_b: u32) -> bool {
    if id_a == id_b { return false; }
    let la = sheet.layers[id_a];
    let lb = sheet.layers[id_b];
    let na = sheet_raw_slice(sheet, la.name_start, la.name_len);
    let nb = sheet_raw_slice(sheet, lb.name_start, lb.name_len);

    let na_len = na.len;
    let nb_len = nb.len;
    var pa: i64 = 0;
    var pb: i64 = 0;
    while pa < na_len && pb < nb_len {
        var ea = pa;
        while ea < na_len && na[ea] != '.' { ea += 1; }
        var eb = pb;
        while eb < nb_len && nb[eb] != '.' { eb += 1; }
        if na[pa..ea] != nb[pb..eb] {
            return find_layer_id(sheet, na[0..ea]) < find_layer_id(sheet, nb[0..eb]);
        }
        pa = if ea < na_len { ea + 1 } else { na_len };
        pb = if eb < nb_len { eb + 1 } else { nb_len };
    }
    // Nested sub-layers have lower priority than unlayered rules directly in their parent layer.
    return na_len > nb_len;
}

fn compute_layer_ranks(sheet: const StyleSheet&, ranks: u32[..256]&) {
    if ranks.len > 0 { ranks.clear(); }
    let n = sheet.layers.len;
    if n == 0 { return; }
    let limit = if n < 256 { n } else { 256 };
    for i in limit {
        var r: u32 = 0;
        let id_i = i as! u32;
        for j in limit {
            if layer_name_lt(sheet, j as! u32, id_i) { r += 1; }
        }
        ranks.push(r);
    }
}

inline fn css_decl_match_flags(decl: CssDecl) -> u8 {
    var f: u8 = 0;
    if decl.prop == CssProp.Custom { f |= MATCH_FLAG_CUSTOM; }
    else if decl.prop == CssProp.FontSize || decl.prop == CssProp.Font { f |= MATCH_FLAG_FONT_SIZE; }
    else if decl.prop == CssProp.ColorScheme { f |= MATCH_FLAG_COLOR_SCHEME; }
    if decl.has_var { f |= MATCH_FLAG_HAS_VAR; }
    if decl.wide != CssWide.None { f |= MATCH_FLAG_HAS_WIDE; }
    if decl.wide == CssWide.Revert { f |= MATCH_FLAG_HAS_REVERT; }
    return f;
}

fn collect_bucket_matches(
    doc:            const Engine&,
    node_id:        u32,
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    idx:            const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    head:           u32,
    want_h:         u32,
    check_h:        bool,
    want_key:       const u8[:],
    allow_triv:     bool,
    anc_bloom:      u64,
    interaction:    InteractionState,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) {
    let elen = idx.entries.len;
    var cur = head;
    while cur != RULE_LINK_NONE && cur < elen {
        let ent = idx.entries[cur];
        cur = ent.next;
        if check_h && ent.key_hash != want_h { continue; }
        if (ent.anc_mask & anc_bloom) != ent.anc_mask { continue; }
        if allow_triv && ent.trivial_match {
            if ent.key_len > 0 && sel_str(sels, ent.key_start, ent.key_len) != want_key {
                continue;
            }
        } else if !matches_complex_selector(doc, node_id, sels, ent.sel_idx, ent.pseudo, interaction) {
            continue;
        }

        let rule = sheet.rules[ent.rule_idx];
        if rule.container_idx >= 0 && !style_eval_container_chain(sheet, rule.container_idx, cctx) {
            continue;
        }
        let spec = sels.selectors[ent.sel_idx].spec;
        let spec_key: u64 = ((spec.id as u64) << 32) | ((spec.class_attr as u64) << 16)
            | spec.tag;
        let eff_layer = if rule.layer_id != LAYER_UNLAYERED && rule.layer_id < layer_ranks.len {
            layer_ranks[rule.layer_id]
        } else {
            rule.layer_id
        };
        for di in rule.decl_len {
            let d_idx = rule.decl_start + di;
            let decl = sheet.decls[d_idx];
            let band, lkey = calc_cascade_band(rule.origin, eff_layer, decl.important, false);
            let md = MatchedDecl {
                band_layer: ((band as u64) << 32) | lkey,
                spec_key:   spec_key,
                ord_key:    ((rule.order as u64) << 32) | di,
                decl_idx:   d_idx,
                is_inline:  false,
            };
            if ent.pseudo == PseudoElem.None {
                matched.push(md);
                match_flags |= css_decl_match_flags(decl);
            } else if ent.pseudo == PseudoElem.Before {
                if before_matched.len < 64 { before_matched.push(md); }
            } else if ent.pseudo == PseudoElem.After {
                if after_matched.len < 64 { after_matched.push(md); }
            }
        }
    }
}

fn resolve_pseudo_elem_style(
    sheet:           const StyleSheet&,
    cur_node:        u32,
    parent_style:    const ComputedStyle&,
    cur_custom_head: u32,
    root_cp_heads:   const u32[:],
    root_cp_end:     u32,
    root_font_size:  f32,
    viewport:        Viewport,
    pmatched:        MatchedDecl[:],
    var_scratch:     u8[>..]&,
    out_styles:      StyleTree&,
) -> u32 {
    guard pmatched.len > 0 else { return NONE_U32; }
    sort_matched_decls(pmatched);
    var pstyle = inherit_style_from_parent(parent_style);
    let empty_inline: u8[0] = [];
    let phints = ParentStyleHints {
        color:        parent_style.color,
        font_size_px: parent_style.font_size_px,
        font_weight:  parent_style.font_weight,
    };

    let parent_uctx = UnitCtx {
        font_size_px:      parent_style.font_size_px,
        root_font_size_px: root_font_size,
        vw_px:             viewport.width_px,
        vh_px:             viewport.height_px,
    };
    var ua_fs = pstyle.font_size_px;
    for mi in pmatched.len {
        let m = pmatched[mi];
        let d = sheet.decls[m.decl_idx];
        if d.prop != CssProp.FontSize && d.prop != CssProp.Font { continue; }
        let raw_v = style_decl_slice(sheet, empty_inline[..], false, d.val_off, d.val_len);
        if !d.has_var {
            let _ = style_apply_font_size_decl(
                d.prop, raw_v, phints, ua_fs, parent_uctx,
                out_styles.calc_nodes, pstyle.font_size_px,
            );
            if (m.band_layer >> 32) == 0 { ua_fs = pstyle.font_size_px; }
            continue;
        }
        if var_scratch.len > 0 { var_scratch.clear(); }
        let expanded = expand_css_vars_indexed(
            raw_v, cur_custom_head, CUSTOM_PROP_NONE,
            out_styles.custom_props[..], out_styles.custom_buf[..],
            root_cp_heads, root_cp_end, var_scratch, cur_node,
        );
        if expanded {
            let _ = style_apply_font_size_decl(
                d.prop, var_scratch[..], phints, ua_fs, parent_uctx,
                out_styles.calc_nodes, pstyle.font_size_px,
            );
        }
        if (m.band_layer >> 32) == 0 { ua_fs = pstyle.font_size_px; }
    }

    let self_uctx = UnitCtx {
        font_size_px:      pstyle.font_size_px,
        root_font_size_px: root_font_size,
        vw_px:             viewport.width_px,
        vh_px:             viewport.height_px,
        prefers_dark:      style_effective_prefers_dark(parent_style.color_scheme, viewport.prefers_dark),
    };
    let ua_snap = pstyle;
    for mi in pmatched.len {
        let m = pmatched[mi];
        let d = sheet.decls[m.decl_idx];
        if d.prop == CssProp.Custom || d.prop == CssProp.FontSize { continue; }
        let saved_fs = pstyle.font_size_px;
        let raw_v = style_decl_slice(sheet, empty_inline[..], false, d.val_off, d.val_len);
        if d.has_var {
            if var_scratch.len > 0 { var_scratch.clear(); }
            if !expand_css_vars_indexed(
                raw_v,
                cur_custom_head,
                CUSTOM_PROP_NONE,
                out_styles.custom_props[..],
                out_styles.custom_buf[..],
                root_cp_heads,
                root_cp_end,
                var_scratch,
                cur_node,
            ) {
                apply_wide_keyword(pstyle, parent_style, ua_snap, d.prop, CssWide.Unset);
                if d.prop == CssProp.Font { pstyle.font_size_px = saved_fs; }
                continue;
            }
            let vwide = parse_css_wide(var_scratch[..]);
            if vwide != CssWide.None {
                apply_wide_keyword(pstyle, parent_style, ua_snap, d.prop, vwide);
            } else if !apply_css_prop_value(
                pstyle,
                phints,
                d.prop,
                var_scratch[..],
                self_uctx,
                out_styles.calc_nodes,
                out_styles.grid_tracks,
                out_styles.grid_areas,
                out_styles.gradients,
                out_styles.bg_url_buf,
                out_styles.pseudo_text_buf,
            ) {
                apply_wide_keyword(pstyle, parent_style, ua_snap, d.prop, CssWide.Unset);
            }
        } else if d.wide != CssWide.None {
            apply_wide_keyword(pstyle, parent_style, ua_snap, d.prop, d.wide);
        } else {
            let _ = apply_css_prop_value(
                pstyle,
                phints,
                d.prop,
                raw_v,
                self_uctx,
                out_styles.calc_nodes,
                out_styles.grid_tracks,
                out_styles.grid_areas,
                out_styles.gradients,
                out_styles.bg_url_buf,
                out_styles.pseudo_text_buf,
            );
        }
        if d.prop == CssProp.Font { pstyle.font_size_px = saved_fs; }
    }
    guard pstyle.has_content && pstyle.display != CssDisplay.None else { return NONE_U32; }
    let pid = out_styles.nodes.len as! u32;
    out_styles.nodes.push(pstyle);
    return pid;
}

fn style_stamp_font_face_base(
    sheet:     StyleSheet&,
    extra_buf: const u8[:],
    es:        ExternalStyleSheet,
    ff_start:  i64,
) {
    guard es.base_url_len > 0 && sheet.font_faces.len > ff_start else { return; }
    let bs: i64 = es.base_url_start;
    let be = bs + es.base_url_len;
    guard bs >= 0 && be <= extra_buf.len else { return; }
    let bu = extra_buf[bs..be];
    let max_b: i64 = sheet.limits.max_css_bytes;
    guard sheet.raw_buf.len + bu.len <= max_b else { return; }
    let rs = sheet.raw_buf.len as! u32;
    let rl = bu.len as! u32;
    sheet.raw_buf.append(bu);
    for i in ff_start..sheet.font_faces.len {
        sheet.font_faces[i].base_url_start = rs;
        sheet.font_faces[i].base_url_len = rl;
    }
}

// Parses one external stylesheet descriptor (respecting media queries and `@layer`)
// and stamps its `base_url` onto any parsed `@font-face` descriptors.
//
// Example:
//   err = parse_external_sheet_entry(sh, sels, buf, es, vp) -> err == AnserError.Ok
fn parse_external_sheet_entry(
    sheet:     StyleSheet&,
    sels:      SelectorList&,
    extra_buf: const u8[:],
    es:        ExternalStyleSheet,
    viewport:  Viewport,
) -> AnserError {
    if es.media_len > 0 {
        let ms: i64 = es.media_start;
        let me = ms + es.media_len;
        if ms >= 0 && me <= extra_buf.len && !eval_media_query(extra_buf[ms..me], viewport) {
            return AnserError.Ok;
        }
    }
    let cs: i64 = es.css_start;
    let ce = cs + es.css_len;
    guard cs >= 0 && ce <= extra_buf.len else { return AnserError.Ok; }
    let ff_before = sheet.font_faces.len;
    if !es.has_layer {
        let err = parse_stylesheet(sheet, sels, extra_buf[cs..ce], viewport, CssOrigin.Author, "");
        if err == AnserError.Ok { style_stamp_font_face_base(sheet, extra_buf, es, ff_before); }
        return err;
    }
    if es.layer_len > 0 {
        let ls: i64 = es.layer_start;
        let le = ls + es.layer_len;
        if ls >= 0 && le <= extra_buf.len {
            let err = parse_stylesheet(
                sheet, sels, extra_buf[cs..ce], viewport, CssOrigin.Author, extra_buf[ls..le],
            );
            if err == AnserError.Ok { style_stamp_font_face_base(sheet, extra_buf, es, ff_before); }
            return err;
        }
    }
    var anon_name: u8[..64] = [];
    sheet_next_anon_layer_name(sheet, anon_name);
    let err = parse_stylesheet(
        sheet, sels, extra_buf[cs..ce], viewport, CssOrigin.Author, anon_name[..],
    );
    if err == AnserError.Ok { style_stamp_font_face_base(sheet, extra_buf, es, ff_before); }
    return err;
}

fn style_decl_slice(
    sheet:      const StyleSheet&,
    inline_buf: const u8[:],
    is_inline:  bool,
    start:      u32,
    slen:       u32,
) -> const u8[:] {
    let s: i64 = start;
    let e = s + slen;
    if is_inline {
        guard s >= 0 && e <= inline_buf.len else { return ""; }
        return inline_buf[s..e];
    }
    guard s >= 0 && e <= sheet.raw_buf.len else { return ""; }
    return sheet.raw_buf[s..e];
}

struct ElemCpSlot {
    entry_idx:        u32  = 0,
    name_hash:        u32  = 0,
    next_slot:        i32  = -1,
    has_var:          bool = false,
    resolved_ok:      bool = false,
    resolved_invalid: bool = false,
    new_val_off:    u32  = 0,
    new_val_len:      u32  = 0,
}

fn style_elem_cp_find(
    slots:      const ElemCpSlot[:],
    heads:      const i32[256]&,
    entries:    const CustomPropEntry[:],
    custom_buf: const u8[:],
    name:       const u8[:],
    h:          u32,
) -> i64 {
    let slen = slots.len;
    var si: i64 = heads[h & 255];
    while si >= 0 && si < slen {
        if slots[si].name_hash == h {
            let e = entries[slots[si].entry_idx];
            let ns: i64 = e.name_start;
            let ne = ns + e.name_len;
            if e.name_len == name.len && ns >= 0 && ne <= custom_buf.len && custom_buf[ns..ne] == name {
                return si;
            }
        }
        si = slots[si].next_slot;
    }
    return -1;
}

fn style_apply_font_size_decl(
    prop:          CssProp,
    val:           const u8[:],
    phints:        ParentStyleHints,
    ua_font_size:  f32,
    parent_uctx:   UnitCtx,
    calc_nodes:    CalcNode[>..]&,
    cur_font_size: f32&,
) -> bool {
    let wide = parse_css_wide(val);
    if wide == CssWide.Revert { cur_font_size = ua_font_size; return true; }
    if wide == CssWide.Initial { cur_font_size = 16.0; return true; }
    if wide == CssWide.Inherit || wide == CssWide.Unset {
        cur_font_size = phints.font_size_px;
        return true;
    }
    if prop == CssProp.FontSize {
        let fs, ok = parse_css_font_size(val, parent_uctx, calc_nodes);
        if ok { cur_font_size = fs; }
        return ok;
    }
    let pf = css_parse_font_shorthand(val, phints.font_weight, parent_uctx, calc_nodes);
    if pf.ok { cur_font_size = pf.font_size_px; }
    return pf.ok;
}

fn style_parse_document_sheets(
    doc:          const Engine&,
    extra_buf:    const u8[:],
    extra_sheets: const ExternalStyleSheet[:],
    viewport:     Viewport,
    sheet:        StyleSheet&,
    sels:         SelectorList&,
) -> AnserError {
    // 1. Parse UA default stylesheet.
    let ua_err = parse_stylesheet(sheet, sels, ua_default_css(), viewport, CssOrigin.UserAgent);
    guard ua_err == AnserError.Ok else { return ua_err; }
    if doc.scripting == ScriptingMode.Enabled {
        let ns_err = parse_stylesheet(
            sheet,
            sels,
            "noscript { display: none; }",
            viewport,
            CssOrigin.UserAgent,
        );
        guard ns_err == AnserError.Ok else { return ns_err; }
    }

    // 2. Collect document style sources (<style>, <link>) and interleave with extra_sheets.
    var sources:   StyleSource[>..] = [];
    var base_href: u8[>..]          = [];
    let cerr = collect_document_style_sources(doc, sources, base_href);
    guard cerr == AnserError.Ok else { return cerr; }

    var style_text: u8[>..] = [];
    for si in sources.len {
        for ei in extra_sheets.len {
            if extra_sheets[ei].source_order == (si as! u32) {
                let perr = parse_external_sheet_entry(
                    sheet,
                    sels,
                    extra_buf,
                    extra_sheets[ei],
                    viewport,
                );
                guard perr == AnserError.Ok else { return perr; }
            }
        }
        if sources[si].kind == StyleSourceKind.InlineStyleTag {
            let nid = sources[si].node_id;
            if style_text.len > 0 { style_text.clear(); }
            let terr = collect_text_content(doc, nid, style_text);
            guard terr == AnserError.Ok else { return terr; }
            if style_text.len > 0 {
                // Honor optional `media` attribute on <style>.
                let media_atom = lookup_atom(doc, "media");
                var media_ok = true;
                if media_atom != ATOM_NONE {
                    let mv, mok = get_attr(doc, nid, media_atom);
                    if mok && mv.len > 0 { media_ok = eval_media_query(mv, viewport); }
                }
                if media_ok {
                    let perr = parse_stylesheet(
                        sheet,
                        sels,
                        style_text[..],
                        viewport,
                        CssOrigin.Author,
                    );
                    guard perr == AnserError.Ok else { return perr; }
                }
            }
        }
    }
    for ei in extra_sheets.len {
        if extra_sheets[ei].source_order >= (sources.len as! u32) {
            let perr = parse_external_sheet_entry(
                sheet,
                sels,
                extra_buf,
                extra_sheets[ei],
                viewport,
            );
            guard perr == AnserError.Ok else { return perr; }
        }
    }
    return AnserError.Ok;
}

fn style_collect_class_matches(
    doc:            const Engine&,
    cur:            u32,
    cls_v:          const u8[:],
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    ridx:           const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    anc_bloom:      u64,
    interaction:    InteractionState,
    self_bloom:     u64&,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) {
    let clen = cls_v.len;
    var cp: i64 = 0;
    while cp < clen {
        while cp < clen && is_ascii_whitespace(cls_v[cp]) { cp += 1; }
        let cs = cp;
        while cp < clen && !is_ascii_whitespace(cls_v[cp]) { cp += 1; }
        if cp <= cs { continue; }
        let tok = cls_v[cs..cp];
        let h = fnv1a_bytes(tok);
        self_bloom |= css_bloom_bits(h);
        let chead = ridx.class_heads[h & 1023];
        if chead == RULE_LINK_NONE { continue; }
        collect_bucket_matches(
            doc, cur, sheet, sels, ridx, layer_ranks, cctx,
            chead, h, true, tok, true, anc_bloom, interaction,
            matched, match_flags, before_matched, after_matched,
        );
    }
}

fn style_collect_id_attr(
    doc:            const Engine&,
    cur:            u32,
    id_v:           const u8[:],
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    ridx:           const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    anc_bloom:      u64,
    interaction:    InteractionState,
    self_bloom:     u64&,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) {
    guard id_v.len > 0 else { return; }
    let h = fnv1a_bytes(id_v);
    self_bloom |= css_bloom_bits(h);
    guard ridx.has_id_rules else { return; }
    let ihead = ridx.id_heads[h & 255];
    guard ihead != RULE_LINK_NONE else { return; }
    collect_bucket_matches(
        doc, cur, sheet, sels, ridx, layer_ranks, cctx,
        ihead, h, true, id_v, true, anc_bloom, interaction,
        matched, match_flags, before_matched, after_matched,
    );
}

fn style_collect_attr_name(
    doc:            const Engine&,
    cur:            u32,
    natom:          u32,
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    ridx:           const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    anc_bloom:      u64,
    interaction:    InteractionState,
    self_bloom:     u64&,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) {
    let aname = atom_slice(doc, natom);
    guard aname.len > 0 else { return; }
    let ah = fnv1a_ascii_lower(aname);
    self_bloom |= css_bloom_bits(ah);
    let ahead = ridx.attr_heads[ah & 255];
    guard ahead != RULE_LINK_NONE else { return; }
    collect_bucket_matches(
        doc, cur, sheet, sels, ridx, layer_ranks, cctx,
        ahead, ah, true, "", false, anc_bloom, interaction,
        matched, match_flags, before_matched, after_matched,
    );
}

fn style_collect_attrs_matches(
    doc:            const Engine&,
    cur:            u32,
    astart:         i64,
    alen:           i64,
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    ridx:           const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    anc_bloom:      u64,
    interaction:    InteractionState,
    self_bloom:     u64&,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) -> i64 {
    var style_attr_idx: i64 = -1;
    let check_attr = ridx.has_attr_rules || ridx.has_anc_attr;
    for ai in alen {
        let a = doc.attrs[astart + ai];
        let natom = a.name_atom;
        if natom == ATTR_ID {
            style_collect_id_attr(
                doc, cur, attr_value_slice(doc, a), sheet, sels, ridx, layer_ranks,
                cctx, anc_bloom, interaction, self_bloom, matched, match_flags,
                before_matched, after_matched,
            );
        } else if natom == ATTR_CLASS {
            style_collect_class_matches(
                doc, cur, attr_value_slice(doc, a), sheet, sels, ridx, layer_ranks,
                cctx, anc_bloom, interaction, self_bloom, matched, match_flags,
                before_matched, after_matched,
            );
        } else if natom == ATTR_STYLE {
            style_attr_idx = astart + ai;
        }
        if check_attr {
            style_collect_attr_name(
                doc, cur, natom, sheet, sels, ridx, layer_ranks, cctx, anc_bloom,
                interaction, self_bloom, matched, match_flags,
                before_matched, after_matched,
            );
        }
    }
    return style_attr_idx;
}

fn style_collect_unknown_tag(
    doc:            const Engine&,
    cur:            u32,
    sheet:          const StyleSheet&,
    sels:           const SelectorList&,
    ridx:           const RuleIndex&,
    layer_ranks:    const u32[:],
    cctx:           const ContainerCtx&,
    anc_bloom:      u64,
    interaction:    InteractionState,
    self_bloom:     u64&,
    matched:        MatchedDecl[>..]&,
    match_flags:    u8&,
    before_matched: MatchedDecl[..64]&,
    after_matched:  MatchedDecl[..64]&,
) {
    let tname = node_tag_name(doc, cur);
    guard tname.len > 0 else { return; }
    let h = fnv1a_ascii_lower(tname);
    self_bloom |= css_bloom_bits(h);
    let thead = ridx.tag_heads[h & 63];
    guard thead != RULE_LINK_NONE else { return; }
    collect_bucket_matches(
        doc, cur, sheet, sels, ridx, layer_ranks, cctx,
        thead, h, true, "", false, anc_bloom, interaction,
        matched, match_flags, before_matched, after_matched,
    );
}

fn style_collect_inline_attr(
    doc:          const Engine&,
    attr_idx:     i64,
    matched:      MatchedDecl[>..]&,
    match_flags:  u8&,
    inline_decls: CssDecl[>..]&,
    inline_buf:   u8[>..]&,
) -> AnserError {
    let st_v = attr_value_slice(doc, doc.attrs[attr_idx]);
    guard st_v.len > 0 else { return AnserError.Ok; }
    let ierr = parse_declaration_list(st_v, doc.limits, inline_decls, inline_buf);
    guard ierr == AnserError.Ok else { return ierr; }
    for di in inline_decls.len {
        let idecl = inline_decls[di];
        let band, lkey = calc_cascade_band(
            CssOrigin.Author, LAYER_UNLAYERED, idecl.important, true,
        );
        matched.push(MatchedDecl {
            band_layer: ((band as u64) << 32) | lkey,
            spec_key:   0,
            ord_key:    ((0xFFFFFFFF as u64) << 32) | (di as! u64),
            decl_idx:   di as! u32,
            is_inline:  true,
        });
        match_flags |= css_decl_match_flags(idecl);
    }
    return AnserError.Ok;
}

fn style_collect_element_matches(
    doc:             const Engine&,
    cur:             u32,
    has_elem_parent: bool,
    sheet:           const StyleSheet&,
    sels:            const SelectorList&,
    ridx:            const RuleIndex&,
    layer_ranks:     const u32[:],
    cctx:            const ContainerCtx&,
    anc_bloom:       u64,
    interaction:     InteractionState,
    matched:         MatchedDecl[>..]&,
    before_matched:  MatchedDecl[..64]&,
    after_matched:   MatchedDecl[..64]&,
    inline_decls:    CssDecl[>..]&,
    inline_buf:      u8[>..]&,
) -> u64, u8, AnserError {
    var self_bloom = BLOOM_EMPTY;
    var match_flags: u8 = 0;
    let nd = doc.nodes[cur];
    var style_attr_idx: i64 = -1;

    if nd.attr_count > 0 {
        style_attr_idx = style_collect_attrs_matches(
            doc, cur, nd.attr_start, nd.attr_count, sheet, sels, ridx, layer_ranks,
            cctx, anc_bloom, interaction, self_bloom, matched, match_flags,
            before_matched, after_matched,
        );
    }

    if nd.html_tag != HtmlTag.Unknown {
        let ti = html_tag_idx(nd.html_tag);
        self_bloom |= HTML_TAG_BLOOM[ti];
        let thead = ridx.known_tag_heads[ti];
        if thead != RULE_LINK_NONE {
            collect_bucket_matches(
                doc, cur, sheet, sels, ridx, layer_ranks, cctx,
                thead, 0, false, "", nd.ns == Namespace.Html, anc_bloom, interaction,
                matched, match_flags, before_matched, after_matched,
            );
        }
    } else {
        style_collect_unknown_tag(
            doc, cur, sheet, sels, ridx, layer_ranks, cctx, anc_bloom, interaction,
            self_bloom, matched, match_flags, before_matched, after_matched,
        );
    }
    if !has_elem_parent && ridx.root_head != RULE_LINK_NONE {
        let is_doc_root = nd.parent != NONE_U32 && doc.nodes[nd.parent].kind == NODE_DOCUMENT;
        collect_bucket_matches(
            doc, cur, sheet, sels, ridx, layer_ranks, cctx,
            ridx.root_head, 0, false, "", is_doc_root, anc_bloom, interaction,
            matched, match_flags, before_matched, after_matched,
        );
    }
    if ridx.univ_head != RULE_LINK_NONE {
        collect_bucket_matches(
            doc, cur, sheet, sels, ridx, layer_ranks, cctx,
            ridx.univ_head, 0, false, "", true, anc_bloom, interaction,
            matched, match_flags, before_matched, after_matched,
        );
    }

    if style_attr_idx >= 0 {
        let ierr = style_collect_inline_attr(
            doc, style_attr_idx, matched, match_flags, inline_decls, inline_buf,
        );
        guard ierr == AnserError.Ok else { return self_bloom, match_flags, ierr; }
    }

    if matched.len > 1 {
        sort_matched_decls(matched[..]);
    }
    return self_bloom, match_flags, AnserError.Ok;
}

fn style_seed_registered_props(
    doc:           const Engine&,
    sheet:         const StyleSheet&,
    out_styles:    StyleTree&,
    root_cp_heads: u32[512]&,
    root_cp_end:   u32&,
    base_cp_head:  u32&,
) -> AnserError {
    let max_b: i64 = doc.limits.max_css_bytes;
    for i in sheet.reg_props.len {
        let rp = sheet.reg_props[i];
        let pname = sheet_raw_slice(sheet, rp.name_start, rp.name_len);
        let pval = if rp.has_initial { sheet_raw_slice(sheet, rp.val_off, rp.val_len) } else { "" };
        guard out_styles.custom_buf.len + pname.len + pval.len <= max_b else {
            return AnserError.CssLimitExceeded;
        }
        let ns = out_styles.custom_buf.len as! u32;
        out_styles.custom_buf.append(pname);
        let vs = out_styles.custom_buf.len as! u32;
        if pval.len > 0 { out_styles.custom_buf.append(pval); }
        let h = fnv1a_bytes(pname);
        let rb = h & 511;
        let eidx = out_styles.custom_props.len as! u32;
        out_styles.custom_props.push(CustomPropEntry {
            parent_prev: base_cp_head,
            root_next:   root_cp_heads[rb],
            owner_node:  NONE_U32,
            name_hash:   h,
            name_start:  ns,
            name_len:    pname.len as! u32,
            val_start:   vs,
            val_len:     pval.len as! u32,
            invalid:     !rp.has_initial,
            no_inherit:  !rp.inherits,
        });
        base_cp_head = eidx;
        root_cp_heads[rb] = eidx;
        root_cp_end = eidx;
    }
    return AnserError.Ok;
}

fn style_lookup_registered_prop(
    cname:         const u8[:],
    chash:         u32,
    out_styles:    const StyleTree&,
    root_cp_heads: const u32[512]&,
) -> u32, bool {
    var rcur = root_cp_heads[chash & 511];
    let elen = out_styles.custom_props.len;
    var steps: i64 = 0;
    while rcur != CUSTOM_PROP_NONE && rcur < elen && steps < 4096 {
        let re = out_styles.custom_props[rcur];
        if re.owner_node == NONE_U32 && re.name_hash == chash && re.name_len == cname.len {
            let ns: i64 = re.name_start;
            let ne = ns + re.name_len;
            if ns >= 0 && ne <= out_styles.custom_buf.len && out_styles.custom_buf[ns..ne] == cname {
                return rcur, re.no_inherit;
            }
        }
        rcur = re.root_next;
        steps += 1;
    }
    return CUSTOM_PROP_NONE, false;
}

fn style_apply_custom_prop_wide(
    cur_node:           u32,
    cname:              const u8[:],
    chash:              u32,
    cwide:              CssWide,
    existing:           i64,
    reg_idx:            u32,
    is_no_inh:          bool,
    parent_custom_head: u32,
    max_b:              i64,
    out_styles:         StyleTree&,
    elem_cps:           ElemCpSlot[>..]&,
    elem_cp_heads:      i32[256]&,
    root_cp_heads:      const u32[512]&,
    root_cp_end:        u32,
    cur_custom_head:    u32&,
) -> AnserError {
    let use_initial = cwide == CssWide.Initial || (cwide == CssWide.Unset && is_no_inh);
    if !use_initial {
        guard existing >= 0 else { return AnserError.Ok; }
        let eidx = elem_cps[existing].entry_idx;
        let owner_q = if cwide == CssWide.Inherit { NONE_U32 } else { cur_node };
        let pidx = css_lookup_custom_prop_fast(
            cname,
            parent_custom_head,
            out_styles.custom_props[..],
            out_styles.custom_buf[..],
            root_cp_heads[..],
            root_cp_end,
            owner_q,
        );
        if pidx != CUSTOM_PROP_NONE {
            out_styles.custom_props[eidx].val_start = out_styles.custom_props[pidx].val_start;
            out_styles.custom_props[eidx].val_len = out_styles.custom_props[pidx].val_len;
            out_styles.custom_props[eidx].invalid = out_styles.custom_props[pidx].invalid;
        } else {
            out_styles.custom_props[eidx].invalid = true;
        }
        elem_cps[existing].has_var = false;
        return AnserError.Ok;
    }

    let init_ok = reg_idx != CUSTOM_PROP_NONE && !out_styles.custom_props[reg_idx].invalid;
    let ivs: u32 = if init_ok { out_styles.custom_props[reg_idx].val_start } else { 0 };
    let ivl: u32 = if init_ok { out_styles.custom_props[reg_idx].val_len } else { 0 };
    if existing >= 0 {
        let eidx = elem_cps[existing].entry_idx;
        out_styles.custom_props[eidx].val_start = ivs;
        out_styles.custom_props[eidx].val_len = ivl;
        out_styles.custom_props[eidx].invalid = !init_ok;
        elem_cps[existing].has_var = false;
        return AnserError.Ok;
    }
    guard out_styles.custom_buf.len + cname.len <= max_b else {
        return AnserError.CssLimitExceeded;
    }
    let ns = out_styles.custom_buf.len as! u32;
    out_styles.custom_buf.append(cname);
    let eidx = out_styles.custom_props.len as! u32;
    out_styles.custom_props.push(CustomPropEntry {
        parent_prev: cur_custom_head,
        owner_node:  cur_node,
        name_hash:   chash,
        name_start:  ns,
        name_len:    cname.len as! u32,
        val_start:   ivs,
        val_len:     ivl,
        invalid:     !init_ok,
        no_inherit:  is_no_inh,
    });
    cur_custom_head = eidx;
    let hb = chash & 255;
    let new_si = elem_cps.len as! i32;
    elem_cps.push(ElemCpSlot {
        entry_idx: eidx,
        name_hash: chash,
        next_slot: elem_cp_heads[hb],
        has_var:   false,
    });
    elem_cp_heads[hb] = new_si;
    return AnserError.Ok;
}

fn style_resolve_custom_props(
    doc:                const Engine&,
    cur_node:           u32,
    is_html_root:       bool,
    sheet:              const StyleSheet&,
    inline_decls:       const CssDecl[:],
    inline_buf:         const u8[:],
    matched:            const MatchedDecl[:],
    parent_custom_head: u32,
    out_styles:         StyleTree&,
    elem_cps:           ElemCpSlot[>..]&,
    elem_cp_heads:      i32[256]&,
    var_scratch:        u8[>..]&,
    root_cp_heads:      u32[512]&,
    root_cp_end:        u32&,
    cur_custom_head:    u32&,
) -> AnserError {
    // Pass 1a: collect winning raw custom properties (`--*`) on this element first
    // so forward references and cycles on the same element resolve in full scope.
    let max_b: i64 = doc.limits.max_css_bytes;
    for mi in matched.len {
        let m = matched[mi];
        let d = if m.is_inline { inline_decls[m.decl_idx] } else { sheet.decls[m.decl_idx] };
        if d.prop != CssProp.Custom { continue; }
        let cname = style_decl_slice(
            sheet, inline_buf, m.is_inline, d.custom_name_start, d.custom_name_len,
        );
        let cval = style_decl_slice(sheet, inline_buf, m.is_inline, d.val_off, d.val_len);
        let chash = fnv1a_bytes(cname);
        let existing = style_elem_cp_find(
            elem_cps[..],
            elem_cp_heads,
            out_styles.custom_props[..],
            out_styles.custom_buf[..],
            cname,
            chash,
        );
        let cwide = parse_css_wide(cval);
        let reg_idx, is_no_inh = style_lookup_registered_prop(cname, chash, out_styles, root_cp_heads);
        if cwide != CssWide.None {
            let werr = style_apply_custom_prop_wide(
                cur_node,
                cname,
                chash,
                cwide,
                existing,
                reg_idx,
                is_no_inh,
                parent_custom_head,
                max_b,
                out_styles,
                elem_cps,
                elem_cp_heads,
                root_cp_heads,
                root_cp_end,
                cur_custom_head,
            );
            guard werr == AnserError.Ok else { return werr; }
            continue;
        }

        if existing >= 0 {
            guard out_styles.custom_buf.len + cval.len <= max_b else {
                return AnserError.CssLimitExceeded;
            }
            let vs = out_styles.custom_buf.len as! u32;
            if cval.len > 0 { out_styles.custom_buf.append(cval); }
            let eidx = elem_cps[existing].entry_idx;
            out_styles.custom_props[eidx].val_start = vs;
            out_styles.custom_props[eidx].val_len = cval.len as! u32;
            out_styles.custom_props[eidx].invalid = false;
            elem_cps[existing].has_var = d.has_var;
        } else {
            guard out_styles.custom_buf.len + cname.len + cval.len <= max_b else {
                return AnserError.CssLimitExceeded;
            }
            let ns = out_styles.custom_buf.len as! u32;
            out_styles.custom_buf.append(cname);
            let vs = out_styles.custom_buf.len as! u32;
            if cval.len > 0 { out_styles.custom_buf.append(cval); }
            let eidx = out_styles.custom_props.len as! u32;
            out_styles.custom_props.push(CustomPropEntry {
                parent_prev: cur_custom_head,
                owner_node:  cur_node,
                name_hash:   chash,
                name_start:  ns,
                name_len:    cname.len as! u32,
                val_start:   vs,
                val_len:     cval.len as! u32,
                no_inherit:  is_no_inh,
            });
            cur_custom_head = eidx;
            let hb = chash & 255;
            let new_si = elem_cps.len as! i32;
            elem_cps.push(ElemCpSlot {
                entry_idx: eidx,
                name_hash: chash,
                next_slot: elem_cp_heads[hb],
                has_var:   d.has_var,
            });
            elem_cp_heads[hb] = new_si;
        }
    }

    // Build O(1) `:root` custom-property hash table immediately after collecting
    // `<html>`'s custom properties so both Pass 1b on `<html>` and every descendant
    // `var()` lookup run in O(1) instead of walking hundreds of tokens linearly.
    if is_html_root && cur_custom_head != CUSTOM_PROP_NONE {
        root_cp_end = cur_custom_head;
        for si in elem_cps.len {
            let eidx = elem_cps[si].entry_idx;
            let rb = elem_cps[si].name_hash & 511;
            out_styles.custom_props[eidx].root_next = root_cp_heads[rb];
            root_cp_heads[rb] = eidx;
        }
    }

    // Pass 1b: expand `var()` inside this element's custom properties against the full
    // unmutated element scope so cycles invalidate every participant cleanly.
    for si in elem_cps.len {
        if !elem_cps[si].has_var { continue; }
        let eidx = elem_cps[si].entry_idx;
        let entry = out_styles.custom_props[eidx];
        if entry.invalid { continue; }

        let vs: i64 = entry.val_start;
        let ve = vs + entry.val_len;
        let raw_cp: const u8[:] = if vs >= 0 && ve <= out_styles.custom_buf.len && ve > vs {
            out_styles.custom_buf[vs..ve]
        } else {
            ""
        };
        if var_scratch.len > 0 { var_scratch.clear(); }
        if !expand_css_vars_indexed(
            raw_cp,
            cur_custom_head,
            eidx,
            out_styles.custom_props[..],
            out_styles.custom_buf[..],
            root_cp_heads[..],
            root_cp_end,
            var_scratch,
            cur_node,
        ) {
            elem_cps[si].resolved_invalid = true;
            continue;
        }
        guard out_styles.custom_buf.len + var_scratch.len <= max_b else {
            return AnserError.CssLimitExceeded;
        }
        let nvs = out_styles.custom_buf.len as! u32;
        if var_scratch.len > 0 { out_styles.custom_buf.append(var_scratch[..]); }
        elem_cps[si].resolved_ok = true;
        elem_cps[si].new_val_off = nvs;
        elem_cps[si].new_val_len = var_scratch.len as! u32;
    }
    for si in elem_cps.len {
        let eidx = elem_cps[si].entry_idx;
        if elem_cps[si].resolved_invalid {
            out_styles.custom_props[eidx].invalid = true;
        } else if elem_cps[si].resolved_ok {
            out_styles.custom_props[eidx].val_start = elem_cps[si].new_val_off;
            out_styles.custom_props[eidx].val_len = elem_cps[si].new_val_len;
        }
    }
    return AnserError.Ok;
}

struct PresHintAtoms {
    bgcolor:     u32  = ATOM_NONE,
    cellspacing: u32  = ATOM_NONE,
    cellpadding: u32  = ATOM_NONE,
    valign:      u32  = ATOM_NONE,
    align:       u32  = ATOM_NONE,
    dir:         u32  = ATOM_NONE,
    width:       u32  = ATOM_NONE,
    height:      u32  = ATOM_NONE,
    any_present: bool = false,
}

fn lookup_pres_hint_atoms(doc: const Engine&) -> PresHintAtoms {
    let bg = lookup_atom(doc, "bgcolor");
    let cs = lookup_atom(doc, "cellspacing");
    let cp = lookup_atom(doc, "cellpadding");
    let va = lookup_atom(doc, "valign");
    let al = lookup_atom(doc, "align");
    let dr = lookup_atom(doc, "dir");
    let w = lookup_atom(doc, "width");
    let h = lookup_atom(doc, "height");
    let any = bg != ATOM_NONE || cs != ATOM_NONE || cp != ATOM_NONE || va != ATOM_NONE
        || al != ATOM_NONE || dr != ATOM_NONE || w != ATOM_NONE || h != ATOM_NONE;
    return PresHintAtoms {
        bgcolor:     bg,
        cellspacing: cs,
        cellpadding: cp,
        valign:      va,
        align:       al,
        dir:         dr,
        width:       w,
        height:      h,
        any_present: any,
    };
}

fn css_parse_html_color(raw: const u8[:]) -> CssColor, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssColor { .. }, false; }
    let c, ok = parse_css_color(s);
    if ok { return c, true; }
    return css_parse_hex_color(s);
}

fn css_parse_html_dim(raw: const u8[:]) -> CssLength, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssLength { .. }, false; }
    let fnum, funit, fpct, fok = css_fast_parse_num_unit(s);
    guard fok && fnum >= 0.0 else { return CssLength { .. }, false; }
    if fpct { return CssLength { kind: LengthKind.Percent, pct: fnum }, true; }
    if funit.len == 0 || ascii_eq_ignore_case(funit, "px") {
        return CssLength { kind: LengthKind.Px, val: fnum }, true;
    }
    return CssLength { .. }, false;
}

fn style_apply_table_cellpadding(
    doc:       const Engine&,
    cur:       u32,
    cp_atom:   u32,
    cur_style: ComputedStyle&,
) {
    guard cp_atom != ATOM_NONE else { return; }
    let node_n = doc.nodes.len;
    var anc = doc.nodes[cur].parent;
    var steps: i64 = 0;
    while anc != NONE_U32 && anc < node_n && steps < 4 {
        let nd = doc.nodes[anc];
        if nd.kind != NODE_ELEMENT || nd.html_tag != HtmlTag.Table {
            anc = nd.parent;
            steps += 1;
            continue;
        }
        let cp, ok = get_attr(doc, anc, cp_atom);
        guard ok else { return; }
        let l, lok = css_parse_html_dim(cp);
        guard lok && l.kind == LengthKind.Px else { return; }
        cur_style.padding_top = l;
        cur_style.padding_right = l;
        cur_style.padding_bottom = l;
        cur_style.padding_left = l;
        return;
    }
}

fn style_apply_presentational_hints(
    doc:       const Engine&,
    cur:       u32,
    pres:      PresHintAtoms,
    cur_style: ComputedStyle&,
) {
    guard pres.any_present && cur < doc.nodes.len else { return; }
    let nd = doc.nodes[cur];
    let tag = nd.html_tag;
    let has_own_attrs = nd.attr_count > 0;

    let is_bg_tag = tag == HtmlTag.Body || tag == HtmlTag.Table || tag == HtmlTag.Thead
        || tag == HtmlTag.Tbody || tag == HtmlTag.Tfoot || tag == HtmlTag.Tr
        || tag == HtmlTag.Td || tag == HtmlTag.Th;
    if has_own_attrs && pres.bgcolor != ATOM_NONE && is_bg_tag {
        let bg_raw, has_bg = get_attr(doc, cur, pres.bgcolor);
        if has_bg {
            let bgc, ok = css_parse_html_color(bg_raw);
            if ok { cur_style.background_color = bgc; }
        }
    }

    if has_own_attrs && tag == HtmlTag.Table && pres.cellspacing != ATOM_NONE {
        let cs_raw, has_cs = get_attr(doc, cur, pres.cellspacing);
        if has_cs {
            let l, lok = css_parse_html_dim(cs_raw);
            if lok && l.kind == LengthKind.Px { cur_style.border_spacing_px = l.val; }
        }
    }
    if has_own_attrs && tag == HtmlTag.Table && pres.align != ATOM_NONE {
        let al_raw, has_al = get_attr(doc, cur, pres.align);
        let al = if has_al { css_trim_ws(al_raw) } else { "" };
        if ascii_eq_ignore_case(al, "center") {
            cur_style.margin_left = CssLength { kind: LengthKind.Auto };
            cur_style.margin_right = CssLength { kind: LengthKind.Auto };
        } else if ascii_eq_ignore_case(al, "right") {
            cur_style.margin_left = CssLength { kind: LengthKind.Auto };
        }
    }

    let is_dim_tag = tag == HtmlTag.Table || tag == HtmlTag.Td || tag == HtmlTag.Th || tag == HtmlTag.Hr;
    if has_own_attrs && is_dim_tag && pres.width != ATOM_NONE {
        let w_raw, has_w = get_attr(doc, cur, pres.width);
        if has_w {
            let wl, wok = css_parse_html_dim(w_raw);
            if wok { cur_style.width = wl; }
        }
    }
    if has_own_attrs && is_dim_tag && pres.height != ATOM_NONE {
        let h_raw, has_h = get_attr(doc, cur, pres.height);
        if has_h {
            let hl, hok = css_parse_html_dim(h_raw);
            if hok { cur_style.height = hl; }
        }
    }

    if tag == HtmlTag.Td || tag == HtmlTag.Th {
        style_apply_table_cellpadding(doc, cur, pres.cellpadding, cur_style);
        if pres.valign != ATOM_NONE {
            var va_raw, has_va = get_attr(doc, cur, pres.valign);
            if !has_va && nd.parent != NONE_U32 && nd.parent < doc.nodes.len
                && doc.nodes[nd.parent].html_tag == HtmlTag.Tr
            {
                va_raw, has_va = get_attr(doc, nd.parent, pres.valign);
            }
            if has_va {
                let va, vok = parse_css_vertical_align(va_raw);
                if vok { cur_style.vertical_align = va; }
            }
        }
    }

    let is_align_tag = tag == HtmlTag.Td || tag == HtmlTag.Th || tag == HtmlTag.Tr
        || tag == HtmlTag.Div || tag == HtmlTag.P || tag == HtmlTag.H1 || tag == HtmlTag.H2
        || tag == HtmlTag.H3 || tag == HtmlTag.H4 || tag == HtmlTag.H5 || tag == HtmlTag.H6;
    if has_own_attrs && pres.align != ATOM_NONE && is_align_tag {
        let al_raw, has_al = get_attr(doc, cur, pres.align);
        if has_al {
            let ta, tok = parse_css_text_align(al_raw);
            if tok { cur_style.text_align = ta; }
        }
    }
    if has_own_attrs && pres.dir != ATOM_NONE {
        let dr_raw, has_dr = get_attr(doc, cur, pres.dir);
        if has_dr {
            let dr, dok = parse_css_direction(dr_raw);
            if dok { cur_style.direction = dr; }
        }
    }
}

fn style_apply_wide_for_node(
    nodes:             ComputedStyle[:],
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    ua_snap:           const ComputedStyle&,
    prop:              CssProp,
    wide:              CssWide,
) {
    let ps = if parent_id != NONE_U32 && parent_id < nodes.len {
        if parent_is_details { inherit_style_from_parent(nodes[parent_id]) } else { nodes[parent_id] }
    } else {
        ComputedStyle { .. }
    };
    apply_wide_keyword(nodes[cur_node], ps, ua_snap, prop, wide);
}

fn style_apply_unset_for_node(
    nodes:             ComputedStyle[:],
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    prop:              CssProp,
) {
    let empty_ua = ComputedStyle { .. };
    style_apply_wide_for_node(
        nodes, cur_node, parent_id, parent_is_details, empty_ua, prop, CssWide.Unset,
    );
}

fn style_build_ua_snapshot(
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    ua_font_size:      f32,
    self_uctx:         UnitCtx,
    out_styles:        StyleTree&,
) -> ComputedStyle {
    var ua = if parent_id != NONE_U32 && parent_id < out_styles.nodes.len {
        inherit_style_from_parent(out_styles.nodes[parent_id])
    } else {
        ComputedStyle { .. }
    };
    ua.font_size_px = ua_font_size;
    let empty_ua = ua;
    for mi in matched.len {
        let m = matched[mi];
        if (m.band_layer >> 32) > 0 { break; }
        let d = if m.is_inline { inline_decls[m.decl_idx] } else { sheet.decls[m.decl_idx] };
        if d.prop == CssProp.Custom || d.prop == CssProp.FontSize { continue; }
        let raw_v = style_decl_slice(sheet, inline_buf, m.is_inline, d.val_off, d.val_len);
        if d.wide != CssWide.None {
            let ps = style_parent_for_wide(out_styles.nodes[..], parent_id, parent_is_details);
            apply_wide_keyword(ua, ps, empty_ua, d.prop, d.wide);
        } else {
            let _ = apply_css_prop_value(
                ua,
                phints,
                d.prop,
                raw_v,
                self_uctx,
                out_styles.calc_nodes,
                out_styles.grid_tracks,
                out_styles.grid_areas,
                out_styles.gradients,
                out_styles.bg_url_buf,
                out_styles.pseudo_text_buf,
            );
        }
    }
    return ua;
}

fn style_parent_for_wide(
    nodes:             const ComputedStyle[:],
    parent_id:         u32,
    parent_is_details: bool,
) -> ComputedStyle {
    guard parent_id != NONE_U32 && parent_id < nodes.len else { return ComputedStyle { .. }; }
    if parent_is_details { return inherit_style_from_parent(nodes[parent_id]); }
    return nodes[parent_id];
}

fn style_apply_wide_or_revert(
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    ua_font_size:      f32,
    self_uctx:         UnitCtx,
    prop:              CssProp,
    wide:              CssWide,
    out_styles:        StyleTree&,
) {
    let ua_ref = if wide == CssWide.Revert {
        style_build_ua_snapshot(
            cur_node, parent_id, parent_is_details, sheet, inline_decls,
            inline_buf, matched, phints, ua_font_size, self_uctx, out_styles,
        )
    } else {
        ComputedStyle { .. }
    };
    style_apply_wide_for_node(
        out_styles.nodes[..], cur_node, parent_id, parent_is_details, ua_ref, prop, wide,
    );
}

fn style_apply_font_size_pass(
    cur_node:          u32,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    cur_custom_head:   u32,
    root_cp_heads:     const u32[:],
    root_cp_end:       u32,
    root_font_size_px: f32,
    viewport:          Viewport,
    var_scratch:       u8[>..]&,
    out_styles:        StyleTree&,
) -> f32 {
    var ua_font_size = out_styles.nodes[cur_node].font_size_px;
    let parent_uctx = UnitCtx {
        font_size_px:      phints.font_size_px,
        root_font_size_px: root_font_size_px,
        vw_px:             viewport.width_px,
        vh_px:             viewport.height_px,
    };
    for mi in matched.len {
        let m = matched[mi];
        let d = if m.is_inline { inline_decls[m.decl_idx] } else { sheet.decls[m.decl_idx] };
        if d.prop != CssProp.FontSize && d.prop != CssProp.Font { continue; }
        let raw_v = style_decl_slice(sheet, inline_buf, m.is_inline, d.val_off, d.val_len);
        if d.has_var {
            if var_scratch.len > 0 { var_scratch.clear(); }
            let ok_v = expand_css_vars_indexed(
                raw_v, cur_custom_head, CUSTOM_PROP_NONE,
                out_styles.custom_props[..], out_styles.custom_buf[..],
                root_cp_heads, root_cp_end, var_scratch, cur_node,
            );
            let ok_f = ok_v && style_apply_font_size_decl(
                d.prop, var_scratch[..], phints, ua_font_size, parent_uctx,
                out_styles.calc_nodes, out_styles.nodes[cur_node].font_size_px,
            );
            if !ok_f { out_styles.nodes[cur_node].font_size_px = phints.font_size_px; }
        } else {
            let _ = style_apply_font_size_decl(
                d.prop, raw_v, phints, ua_font_size, parent_uctx,
                out_styles.calc_nodes, out_styles.nodes[cur_node].font_size_px,
            );
        }
        if (m.band_layer >> 32) == 0 { ua_font_size = out_styles.nodes[cur_node].font_size_px; }
    }
    return ua_font_size;
}

fn style_apply_var_prop_decl(
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    ua_font_size:      f32,
    self_uctx:         UnitCtx,
    prop:              CssProp,
    raw_v:             const u8[:],
    cur_custom_head:   u32,
    root_cp_heads:     const u32[:],
    root_cp_end:       u32,
    var_scratch:       u8[>..]&,
    out_styles:        StyleTree&,
) {
    if var_scratch.len > 0 { var_scratch.clear(); }
    if !expand_css_vars_indexed(
        raw_v, cur_custom_head, CUSTOM_PROP_NONE,
        out_styles.custom_props[..], out_styles.custom_buf[..],
        root_cp_heads, root_cp_end, var_scratch, cur_node,
    ) {
        style_apply_unset_for_node(
            out_styles.nodes[..], cur_node, parent_id, parent_is_details, prop,
        );
        return;
    }
    let vwide = parse_css_wide(var_scratch[..]);
    if vwide != CssWide.None {
        style_apply_wide_or_revert(
            cur_node, parent_id, parent_is_details, sheet, inline_decls, inline_buf,
            matched, phints, ua_font_size, self_uctx, prop, vwide, out_styles,
        );
        return;
    }
    if !apply_css_prop_value(
        out_styles.nodes[cur_node], phints, prop, var_scratch[..], self_uctx,
        out_styles.calc_nodes, out_styles.grid_tracks, out_styles.grid_areas,
        out_styles.gradients, out_styles.bg_url_buf, out_styles.pseudo_text_buf,
    ) {
        style_apply_unset_for_node(
            out_styles.nodes[..], cur_node, parent_id, parent_is_details, prop,
        );
    }
}
fn style_apply_pass3_decls(
    doc:               const Engine&,
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    pres:              PresHintAtoms,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    ua_font_size:      f32,
    self_uctx:         UnitCtx,
    cur_custom_head:   u32,
    root_cp_heads:     const u32[:],
    root_cp_end:       u32,
    var_scratch:       u8[>..]&,
    out_styles:        StyleTree&,
) {
    var pres_applied = false;
    for mi in matched.len {
        let m = matched[mi];
        if !pres_applied && (m.band_layer >> 32) > 0 {
            style_apply_presentational_hints(doc, cur_node, pres, out_styles.nodes[cur_node]);
            pres_applied = true;
        }
        let d = if m.is_inline { inline_decls[m.decl_idx] } else { sheet.decls[m.decl_idx] };
        if d.prop == CssProp.Custom || d.prop == CssProp.FontSize { continue; }
        let saved_fs = out_styles.nodes[cur_node].font_size_px;
        let raw_v = style_decl_slice(sheet, inline_buf, m.is_inline, d.val_off, d.val_len);
        if d.has_var {
            style_apply_var_prop_decl(
                cur_node, parent_id, parent_is_details, sheet, inline_decls, inline_buf,
                matched, phints, ua_font_size, self_uctx, d.prop, raw_v,
                cur_custom_head, root_cp_heads, root_cp_end, var_scratch, out_styles,
            );
        } else if d.wide != CssWide.None {
            style_apply_wide_or_revert(
                cur_node, parent_id, parent_is_details, sheet, inline_decls, inline_buf,
                matched, phints, ua_font_size, self_uctx, d.prop, d.wide, out_styles,
            );
        } else {
            let _ = apply_css_prop_value(
                out_styles.nodes[cur_node], phints, d.prop, raw_v, self_uctx,
                out_styles.calc_nodes, out_styles.grid_tracks, out_styles.grid_areas,
                out_styles.gradients, out_styles.bg_url_buf, out_styles.pseudo_text_buf,
            );
        }
        if d.prop == CssProp.Font { out_styles.nodes[cur_node].font_size_px = saved_fs; }
    }
    if !pres_applied {
        style_apply_presentational_hints(doc, cur_node, pres, out_styles.nodes[cur_node]);
    }
}

fn style_apply_color_scheme_pass(
    cur_node:          u32,
    parent_id:         u32,
    parent_is_details: bool,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    cur_custom_head:   u32,
    root_cp_heads:     const u32[:],
    root_cp_end:       u32,
    var_scratch:       u8[>..]&,
    out_styles:        StyleTree&,
) {
    let empty_ua = ComputedStyle { .. };
    for mi in matched.len {
        let m = matched[mi];
        let d = if m.is_inline { inline_decls[m.decl_idx] } else { sheet.decls[m.decl_idx] };
        if d.prop != CssProp.ColorScheme { continue; }
        let raw_v = style_decl_slice(sheet, inline_buf, m.is_inline, d.val_off, d.val_len);
        if d.wide != CssWide.None {
            style_apply_wide_for_node(
                out_styles.nodes[..], cur_node, parent_id, parent_is_details,
                empty_ua, CssProp.ColorScheme, d.wide,
            );
            continue;
        }
        if d.has_var {
            if var_scratch.len > 0 { var_scratch.clear(); }
            let exp = expand_css_vars_indexed(
                raw_v, cur_custom_head, CUSTOM_PROP_NONE,
                out_styles.custom_props[..], out_styles.custom_buf[..],
                root_cp_heads, root_cp_end, var_scratch, cur_node,
            );
            if exp {
                let cs, ok = parse_css_color_scheme(css_trim_ws(var_scratch[..]));
                if ok { out_styles.nodes[cur_node].color_scheme = cs; }
            }
            continue;
        }
        let cs, ok = parse_css_color_scheme(css_trim_ws(raw_v));
        if ok { out_styles.nodes[cur_node].color_scheme = cs; }
    }
}

fn style_apply_matched_decls(
    doc:               const Engine&,
    cur_node:          u32,
    is_html_root:      bool,
    parent_id:         u32,
    parent_is_details: bool,
    match_flags:       u8,
    pres:              PresHintAtoms,
    sheet:             const StyleSheet&,
    inline_decls:      const CssDecl[:],
    inline_buf:        const u8[:],
    matched:           const MatchedDecl[:],
    phints:            ParentStyleHints,
    cur_custom_head:   u32,
    root_cp_heads:     const u32[:],
    root_cp_end:       u32,
    root_font_size_px: f32&,
    viewport:          Viewport,
    var_scratch:       u8[>..]&,
    out_styles:        StyleTree&,
) {
    // Pass 2: UA + Author `font-size` and `font` shorthand first (em resolves against parent).
    var ua_font_size = out_styles.nodes[cur_node].font_size_px;
    if (match_flags & MATCH_FLAG_FONT_SIZE) != 0 {
        ua_font_size = style_apply_font_size_pass(
            cur_node, sheet, inline_decls, inline_buf, matched, phints,
            cur_custom_head, root_cp_heads, root_cp_end, root_font_size_px,
            viewport, var_scratch, out_styles,
        );
    }
    if (match_flags & MATCH_FLAG_COLOR_SCHEME) != 0 {
        style_apply_color_scheme_pass(
            cur_node, parent_id, parent_is_details, sheet, inline_decls, inline_buf,
            matched, cur_custom_head, root_cp_heads, root_cp_end, var_scratch, out_styles,
        );
    }
    if is_html_root {
        root_font_size_px = out_styles.nodes[cur_node].font_size_px;
    }

    // Pass 3: remaining properties and shorthands (em resolves against self font-size).
    let eff_dark = style_effective_prefers_dark(
        out_styles.nodes[cur_node].color_scheme, viewport.prefers_dark,
    );
    let self_uctx = UnitCtx {
        font_size_px:      out_styles.nodes[cur_node].font_size_px,
        root_font_size_px: root_font_size_px,
        vw_px:             viewport.width_px,
        vh_px:             viewport.height_px,
        prefers_dark:      eff_dark,
    };
    style_apply_pass3_decls(
        doc, cur_node, parent_id, parent_is_details, pres, sheet, inline_decls, inline_buf,
        matched, phints, ua_font_size, self_uctx, cur_custom_head, root_cp_heads,
        root_cp_end, var_scratch, out_styles,
    );
}

// CSS Display Level 3 §2.7: blockifies inline-level display values for root,
// out-of-flow positioned, floated, and flex/grid item boxes.
fn style_blockify_display(d: CssDisplay) -> CssDisplay {
    return match d {
        Inline => CssDisplay.Block,
        InlineBlock => CssDisplay.Block,
        InlineFlex => CssDisplay.Flex,
        InlineGrid => CssDisplay.Grid,
        InlineTable => CssDisplay.Table,
        _ => d,
    };
}

fn style_update_container_depth(
    st:            const ComputedStyle&,
    depth:         u32,
    viewport:      Viewport,
    depth_avail_w: f32[256]&,
    depth_avail_h: f32[256]&,
    depth_has_h:   bool[256]&,
    cctx:          ContainerCtx&,
) {
    guard depth < 256 else { return; }
    let paw = if depth > 0 { depth_avail_w[depth - 1] } else { viewport.width_px };
    let pah = if depth > 0 { depth_avail_h[depth - 1] } else { viewport.height_px };
    let ph = if depth > 0 { depth_has_h[depth - 1] } else { true };
    let ew, eh, ehas_h = style_estimate_container_size(st, paw, pah, ph);
    depth_avail_w[depth] = ew;
    depth_avail_h[depth] = eh;
    depth_has_h[depth] = ehas_h;
    guard st.container_type != CssContainerType.Normal && cctx.containers.len < 64 else { return; }
    cctx.containers.push(AncContainer {
        depth:     depth,
        name_hash: st.container_name_hash,
        is_size:   st.container_type == CssContainerType.Size,
        width_px:  ew,
        height_px: eh,
    });
}

inline fn style_hover_bit_set(bits: u64[:], h: u32) {
    let wi: i64 = (h >> 6) & 15;
    if wi >= 0 && wi < bits.len {
        bits[wi] |= (1 as u64) << (h & 63);
    }
}

inline fn style_hover_bit_has(bits: const u64[:], h: u32) -> bool {
    let wi: i64 = (h >> 6) & 15;
    guard wi >= 0 && wi < bits.len else { return false; }
    return ((bits[wi] >> (h & 63)) & 1) != 0;
}

fn style_simple_hover_key(sels: const SelectorList&, s: SimpleSel) -> i32, u32 {
    if s.kind == SimpleKind.Id && s.name_len > 0 {
        return 4, fnv1a_bytes(sel_str(sels, s.name_start, s.name_len));
    }
    if s.kind == SimpleKind.Class && s.name_len > 0 {
        return 3, fnv1a_bytes(sel_str(sels, s.name_start, s.name_len));
    }
    if s.kind == SimpleKind.Attr && s.name_len > 0 {
        return 2, fnv1a_ascii_lower(sel_str(sels, s.name_start, s.name_len));
    }
    guard s.kind == SimpleKind.Tag else { return 0, 0; }
    let tname = if s.name_len > 0 { sel_str(sels, s.name_start, s.name_len) }
    else { html_tag_name(s.tag) };
    guard tname.len > 0 else { return 0, 0; }
    return 1, fnv1a_ascii_lower(tname);
}

fn style_record_compound_hover(
    sels:       const SelectorList&,
    comp:       CompoundSel,
    out_styles: StyleTree&,
) {
    var has_hover = false;
    var best_prio: i32 = 0;
    var best_hash: u32 = 0;
    let sstart: i64 = comp.simple_start;
    let slen:   i64 = comp.simple_len;
    guard sstart >= 0 && sstart + slen <= sels.simples.len else { return; }

    for si in slen {
        let s = sels.simples[sstart + si];
        if s.kind == SimpleKind.PseudoHover {
            has_hover = true;
            continue;
        }
        let prio, h = style_simple_hover_key(sels, s);
        if prio > best_prio {
            best_prio = prio;
            best_hash = h;
        }
    }
    guard has_hover else { return; }
    out_styles.has_hover_rules = true;
    if best_prio > 0 {
        style_hover_bit_set(out_styles.hover_bits[..], best_hash);
    } else {
        out_styles.hover_universal = true;
    }
}

fn style_collect_hover_filter(sels: const SelectorList&, out_styles: StyleTree&) {
    for si in sels.selectors.len {
        let csel = sels.selectors[si];
        let cstart: i64 = csel.comp_start;
        let clen:   i64 = csel.comp_len;
        guard cstart >= 0 && cstart + clen <= sels.compounds.len else { continue; }
        for ci in clen {
            style_record_compound_hover(sels, sels.compounds[cstart + ci], out_styles);
        }
    }
}

fn style_class_matches_hover_bits(cls_v: const u8[:], hover_bits: const u64[:]) -> bool {
    var cp: i64 = 0;
    while cp < cls_v.len {
        while cp < cls_v.len && is_ascii_whitespace(cls_v[cp]) { cp += 1; }
        let cs = cp;
        while cp < cls_v.len && !is_ascii_whitespace(cls_v[cp]) { cp += 1; }
        if cp > cs && style_hover_bit_has(hover_bits, fnv1a_bytes(cls_v[cs..cp])) {
            return true;
        }
    }
    return false;
}

fn style_attr_matches_hover_bits(doc: const Engine&, a: Attr, hover_bits: const u64[:]) -> bool {
    let natom = a.name_atom;
    let aname = atom_slice(doc, natom);
    if aname.len > 0 && style_hover_bit_has(hover_bits, fnv1a_ascii_lower(aname)) {
        return true;
    }
    if natom == ATTR_ID {
        let id_v = attr_value_slice(doc, a);
        return id_v.len > 0 && style_hover_bit_has(hover_bits, fnv1a_bytes(id_v));
    }
    if natom == ATTR_CLASS {
        return style_class_matches_hover_bits(attr_value_slice(doc, a), hover_bits);
    }
    return false;
}

fn style_node_matches_hover_bits(doc: const Engine&, styles: const StyleTree&, nid: u32) -> bool {
    guard nid < doc.nodes.len else { return false; }
    let nd = doc.nodes[nid];
    guard nd.kind == NODE_ELEMENT else { return false; }
    let tname = if nd.html_tag != HtmlTag.Unknown { html_tag_name(nd.html_tag) } else { node_tag_name(doc, nid) };
    if tname.len > 0 && style_hover_bit_has(styles.hover_bits[..], fnv1a_ascii_lower(tname)) {
        return true;
    }
    let astart: i64 = nd.attr_start;
    let alen:   i64 = nd.attr_count;
    guard astart >= 0 && astart + alen <= doc.attrs.len else { return false; }
    for ai in alen {
        if style_attr_matches_hover_bits(doc, doc.attrs[astart + ai], styles.hover_bits[..]) {
            return true;
        }
    }
    return false;
}

// Returns true when `node_id` or an ancestor may match a `:hover` selector
// in `styles`, letting interactive mouse moves skip full-document restyles.
fn style_node_or_ancestor_may_hover(
    doc:     const Engine&,
    styles:  const StyleTree&,
    node_id: u32,
) -> bool {
    guard styles.has_hover_rules && node_id != NONE_U32 && node_id < doc.nodes.len else {
        return false;
    }
    guard !styles.hover_universal else { return true; }
    var cur = node_id;
    var depth: i64 = 0;
    while cur != NONE_U32 && cur < doc.nodes.len && depth < 64 {
        if style_node_matches_hover_bits(doc, styles, cur) {
            return true;
        }
        cur = doc.nodes[cur].parent;
        depth += 1;
    }
    return false;
}

// Computes Cascade Level 5 `ComputedStyle` for every reachable element in `doc`,
// interleaving UA defaults, inline `<style>` tags, `extra_sheets`, and `style=""`.
fn compute_styles(
    doc:          const Engine&,
    extra_buf:    const u8[:],
    extra_sheets: const ExternalStyleSheet[:],
    viewport:     Viewport,
    out_styles:   StyleTree&,
    interaction:  InteractionState = InteractionState { .. },
) -> AnserError {
    init_style_tree(out_styles, doc.nodes.len);
    guard doc.doc_root < doc.nodes.len else { return AnserError.Ok; }

    var sheet = StyleSheet { .. };
    var sels = SelectorList { .. };
    init_stylesheet(sheet, doc.limits);

    let perr = style_parse_document_sheets(doc, extra_buf, extra_sheets, viewport, sheet, sels);
    guard perr == AnserError.Ok else { return perr; }

    var prev_sh_base_s:  u32 = 0;
    var prev_out_base_s: u32 = 0;
    var prev_base_len:   u32 = 0;
    for ffi in sheet.font_faces.len {
        let ff = sheet.font_faces[ffi];
        let u = sheet_raw_slice(sheet, ff.url_start, ff.url_len);
        if u.len == 0 || out_styles.bg_url_buf.len + u.len > doc.limits.max_css_bytes {
            continue;
        }
        let us = out_styles.bg_url_buf.len as! u32;
        out_styles.bg_url_buf.append(u);
        var bs: u32 = 0;
        var bl: u32 = 0;
        if ff.base_url_len > 0 {
            if ff.base_url_start == prev_sh_base_s && ff.base_url_len == prev_base_len {
                bs = prev_out_base_s;
                bl = prev_base_len;
            } else {
                let bu = sheet_raw_slice(sheet, ff.base_url_start, ff.base_url_len);
                if bu.len > 0 && out_styles.bg_url_buf.len + bu.len <= doc.limits.max_css_bytes {
                    bs = out_styles.bg_url_buf.len as! u32;
                    bl = bu.len as! u32;
                    out_styles.bg_url_buf.append(bu);
                    prev_sh_base_s = ff.base_url_start;
                    prev_out_base_s = bs;
                    prev_base_len = bl;
                }
            }
        }
        out_styles.font_faces.push(CssFontFace {
            family_hash:    ff.family_hash,
            weight:         ff.weight,
            italic:         ff.italic,
            urange:         ff.urange,
            size_adjust:    ff.size_adjust,
            url_start:      us,
            url_len:        u.len as! u32,
            base_url_start: bs,
            base_url_len:   bl,
        });
    }

    // Compute hierarchical @layer ranks and build rightmost-selector rule bucket index.
    var layer_ranks: u32[..256] = [];
    compute_layer_ranks(sheet, layer_ranks);
    var ridx = RuleIndex { .. };
    build_rule_index(sheet, sels, ridx);
    style_collect_hover_filter(sels, out_styles);
    let pres_atoms = lookup_pres_hint_atoms(doc);

    // Iterative pre-order walk computing styles top-down with reusable scratch buffers.
    var matched:        MatchedDecl[>..]  = [];
    var before_matched: MatchedDecl[..64] = [];
    var after_matched:  MatchedDecl[..64] = [];
    var inline_decls:   CssDecl[>..]      = [];
    var inline_buf:     u8[>..]           = [];
    var var_scratch:    u8[>..]           = [];
    var elem_cps:       ElemCpSlot[>..]   = [];
    var elem_cp_heads:  i32[256]          = [-1; 256];
    var root_cp_heads:  u32[512]          = [CUSTOM_PROP_NONE; 512];
    var root_cp_end:    u32               = CUSTOM_PROP_NONE;
    var base_cp_head:   u32               = CUSTOM_PROP_NONE;
    var depth_bloom:    u64[256]          = [0; 256];
    var depth_cp_head:  u32[512]          = [CUSTOM_PROP_NONE; 512];

    if sheet.reg_props.len > 0 {
        let rperr = style_seed_registered_props(
            doc, sheet, out_styles, root_cp_heads, root_cp_end, base_cp_head,
        );
        guard rperr == AnserError.Ok else { return rperr; }
    }
    depth_cp_head[0] = base_cp_head;

    var root_font_size_px: f32 = 16.0;
    var cctx = ContainerCtx { viewport: viewport };
    var depth_avail_w: f32[256]  = [viewport.width_px; 256];
    var depth_avail_h: f32[256]  = [viewport.height_px; 256];
    var depth_has_h:   bool[256] = [true; 256];

    var cur = doc.nodes[doc.doc_root].first_child;
    var depth: u32 = 1;
    while cur != NONE_U32 {
        while cctx.containers.len > 0 && cctx.containers[cctx.containers.len - 1].depth >= depth {
            cctx.containers.pop();
        }
        let nd = doc.nodes[cur];
        let anc_bloom: u64 = if depth == 0 {
            BLOOM_EMPTY
        } else if depth - 1 < 256 {
            depth_bloom[depth - 1]
        } else {
            BLOOM_ALL
        };
        let parent_custom_head: u32 = if depth > 0 && depth - 1 < 512 {
            depth_cp_head[depth - 1]
        } else {
            base_cp_head
        };
        var self_bloom = BLOOM_EMPTY;
        var cur_custom_head = parent_custom_head;

        out_styles.nodes[cur] = ComputedStyle { .. };
        out_styles.before_style[cur] = NONE_U32;
        out_styles.after_style[cur] = NONE_U32;

        if nd.kind == NODE_ELEMENT {
            let p_id = nd.parent;
            let has_elem_parent = p_id != NONE_U32 && p_id < doc.nodes.len
                && doc.nodes[p_id].kind == NODE_ELEMENT;
            let is_html_root = !has_elem_parent && nd.html_tag == HtmlTag.Html;
            let eff_pid = if has_elem_parent { p_id } else { NONE_U32 };
            let parent_is_details = has_elem_parent && doc.nodes[p_id].html_tag == HtmlTag.Details;

            var phints = ParentStyleHints { .. };
            var parent_fg = false;
            if has_elem_parent {
                inherit_style_nodes_at(out_styles.nodes[..], p_id, cur);
                phints = ParentStyleHints {
                    color:        out_styles.nodes[p_id].color,
                    font_size_px: out_styles.nodes[p_id].font_size_px,
                    font_weight:  out_styles.nodes[p_id].font_weight,
                };
                let pdisp = out_styles.nodes[p_id].display;
                parent_fg = pdisp == CssDisplay.Flex || pdisp == CssDisplay.InlineFlex
                    || pdisp == CssDisplay.Grid || pdisp == CssDisplay.InlineGrid;
            }

            if matched.len > 0 { matched.clear(); }
            if before_matched.len > 0 { before_matched.clear(); }
            if after_matched.len > 0 { after_matched.clear(); }
            if inline_decls.len > 0 { inline_decls.clear(); }
            if inline_buf.len > 0 { inline_buf.clear(); }
            if elem_cps.len > 0 {
                for ei in elem_cps.len {
                    elem_cp_heads[elem_cps[ei].name_hash & 255] = -1;
                }
                elem_cps.clear();
            }

            let sb, match_flags, merr = style_collect_element_matches(
                doc, cur, has_elem_parent, sheet, sels, ridx, layer_ranks[..], cctx, anc_bloom,
                interaction, matched, before_matched, after_matched, inline_decls, inline_buf,
            );
            guard merr == AnserError.Ok else { return merr; }
            self_bloom = sb;

            if (match_flags & MATCH_FLAG_CUSTOM) != 0 {
                let cperr = style_resolve_custom_props(
                    doc, cur, is_html_root, sheet, inline_decls[..], inline_buf[..], matched[..],
                    parent_custom_head, out_styles, elem_cps, elem_cp_heads,
                    var_scratch, root_cp_heads, root_cp_end, cur_custom_head,
                );
                guard cperr == AnserError.Ok else { return cperr; }
            }

            style_apply_matched_decls(
                doc, cur, is_html_root, eff_pid, parent_is_details, match_flags, pres_atoms,
                sheet, inline_decls[..], inline_buf[..], matched[..], phints,
                cur_custom_head, root_cp_heads[..], root_cp_end,
                root_font_size_px, viewport, var_scratch, out_styles,
            );

            let cdisp = out_styles.nodes[cur].display;
            if cdisp != CssDisplay.None && cdisp != CssDisplay.Contents {
                let cpos = out_styles.nodes[cur].position;
                let is_abs_fix = cpos == CssPosition.Absolute || cpos == CssPosition.Fixed;
                if is_html_root || is_abs_fix
                    || out_styles.nodes[cur].float_val != CssFloat.None || parent_fg
                {
                    out_styles.nodes[cur].display = style_blockify_display(cdisp);
                }
            }
            style_update_container_depth(
                out_styles.nodes[cur],
                depth,
                viewport,
                depth_avail_w,
                depth_avail_h,
                depth_has_h,
                cctx,
            );

            if out_styles.nodes[cur].display != CssDisplay.None
                && (before_matched.len > 0 || after_matched.len > 0)
                && out_styles.nodes.len < doc.limits.max_nodes
            {
                let cur_snap = out_styles.nodes[cur];
                if before_matched.len > 0 {
                    out_styles.before_style[cur] = resolve_pseudo_elem_style(
                        sheet, cur, cur_snap, cur_custom_head, root_cp_heads[..], root_cp_end,
                        root_font_size_px, viewport, before_matched[..], var_scratch, out_styles,
                    );
                }
                if after_matched.len > 0 && out_styles.nodes.len < doc.limits.max_nodes {
                    out_styles.after_style[cur] = resolve_pseudo_elem_style(
                        sheet, cur, cur_snap, cur_custom_head, root_cp_heads[..], root_cp_end,
                        root_font_size_px, viewport, after_matched[..], var_scratch, out_styles,
                    );
                }
            }
        }

        if depth < 256 {
            depth_bloom[depth] = anc_bloom | self_bloom;
        }
        if depth < 512 {
            depth_cp_head[depth] = cur_custom_head;
        }
        let ch = if nd.kind == NODE_FRAGMENT { NONE_U32 } else { nd.first_child };
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != doc.doc_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return AnserError.Ok; }
        }
        if cur == doc.doc_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return AnserError.Ok;
}

// Convenience wrapper computing styles for a document with zero external stylesheets.
fn compute_document_styles(
    doc:         const Engine&,
    viewport:    Viewport,
    out_styles:  StyleTree&,
    interaction: InteractionState = InteractionState { .. },
) -> AnserError {
    var empty_sheets: ExternalStyleSheet[..1] = [];
    return compute_styles(doc, "", empty_sheets[..], viewport, out_styles, interaction);
}

fn css_display_name(d: CssDisplay) -> const u8[:] {
    match d {
        Inline => { return "inline"; },
        Block => { return "block"; },
        InlineBlock => { return "inline-block"; },
        Flex => { return "flex"; },
        InlineFlex => { return "inline-flex"; },
        Grid => { return "grid"; },
        InlineGrid => { return "inline-grid"; },
        Table => { return "table"; },
        InlineTable => { return "inline-table"; },
        TableRow => { return "table-row"; },
        TableCell => { return "table-cell"; },
        TableRowGroup => { return "table-row-group"; },
        TableHeaderGroup => { return "table-header-group"; },
        TableFooterGroup => { return "table-footer-group"; },
        TableColumn => { return "table-column"; },
        TableColumnGroup => { return "table-column-group"; },
        TableCaption => { return "table-caption"; },
        ListItem => { return "list-item"; },
        Contents => { return "contents"; },
        FlowRoot => { return "flow-root"; },
        None => { return "none"; },
    }
}

fn css_visibility_name(v: CssVisibility) -> const u8[:] {
    match v {
        Visible => { return "visible"; },
        Hidden => { return "hidden"; },
        Collapse => { return "collapse"; },
    }
}

fn css_position_name(p: CssPosition) -> const u8[:] {
    match p {
        Static => { return "static"; },
        Relative => { return "relative"; },
        Absolute => { return "absolute"; },
        Fixed => { return "fixed"; },
        Sticky => { return "sticky"; },
    }
}

fn css_flex_dir_name(d: CssFlexDir) -> const u8[:] {
    match d {
        Row => { return "row"; },
        RowReverse => { return "row-reverse"; },
        Column => { return "column"; },
        ColumnReverse => { return "column-reverse"; },
    }
}

fn fmt_append_int(out: u8[>..]&, v: i64) {
    if v == -9223372036854775807 - 1 {
        out.append("-9223372036854775808");
        return;
    }
    var n = v;
    if n < 0 {
        out.push('-');
        n = -n;
    }
    if n == 0 {
        out.push('0');
        return;
    }
    var rev: u8[..24] = [];
    while n > 0 {
        rev.push(('0' + (n % 10)) as! u8);
        n /= 10;
    }
    var i = rev.len;
    while i > 0 {
        i -= 1;
        out.push(rev[i]);
    }
}

fn fmt_append_f32(out: u8[>..]&, v: f32) {
    if !(v == v) {
        out.append("0");
        return;
    }
    var x = v;
    if x < 0.0 {
        out.push('-');
        x = -x;
    }
    if x >= 1.0e15 {
        out.append("1000000000000000");
        return;
    }
    let scaled: i64 = (x * 100.0 + 0.5) as! i64;
    let whole = scaled / 100;
    let frac = scaled % 100;
    fmt_append_int(out, whole);
    if frac != 0 {
        out.push('.');
        let d1 = frac / 10;
        let d2 = frac % 10;
        out.push(('0' + d1) as! u8);
        if d2 != 0 { out.push(('0' + d2) as! u8); }
    }
}

fn fmt_append_hex_byte(out: u8[>..]&, b: u32) {
    let digits = "0123456789abcdef";
    out.push(digits[(b >> 4) & 0xF]);
    out.push(digits[b & 0xF]);
}

fn fmt_append_color(out: u8[>..]&, c: CssColor) {
    if c.kind == ColorKind.Transparent {
        out.append("transparent");
        return;
    }
    if c.kind == ColorKind.CurrentColor {
        out.append("currentcolor");
        return;
    }
    out.push('#');
    fmt_append_hex_byte(out, (c.rgba >> 24) & 0xFF);
    fmt_append_hex_byte(out, (c.rgba >> 16) & 0xFF);
    fmt_append_hex_byte(out, (c.rgba >> 8) & 0xFF);
    if (c.rgba & 0xFF) != 0xFF {
        fmt_append_hex_byte(out, c.rgba & 0xFF);
    }
}

fn fmt_append_length(out: u8[>..]&, l: CssLength) {
    match l.kind {
        Auto => { out.append("auto"); },
        None => { out.append("none"); },
        Px => { fmt_append_f32(out, l.val); out.append("px"); },
        Percent => { fmt_append_f32(out, l.pct); out.push('%'); },
        CalcLinear => {
            out.append("calc(");
            fmt_append_f32(out, l.pct);
            out.append("% + ");
            fmt_append_f32(out, l.val);
            out.append("px)");
        },
        CalcExpr => { out.append("calc(<expr>)"); },
        MinContent => { out.append("min-content"); },
        MaxContent => { out.append("max-content"); },
        FitContent => { out.append("fit-content"); },
        Fr => { fmt_append_f32(out, l.val); out.append("fr"); },
    }
}

// Formats key computed style properties of `node_id` into deterministic readable lines.
fn format_computed_style(styles: const StyleTree&, node_id: u32, out: u8[>..]&) -> AnserError {
    guard node_id < styles.nodes.len else { return AnserError.Ok; }
    let st = styles.nodes[node_id];

    out.append("  display: ");
    out.append(css_display_name(st.display));
    out.push('\n');

    out.append("  visibility: ");
    out.append(css_visibility_name(st.visibility));
    out.push('\n');

    out.append("  position: ");
    out.append(css_position_name(st.position));
    out.push('\n');

    out.append("  opacity: ");
    fmt_append_f32(out, st.opacity);
    out.push('\n');

    out.append("  color: ");
    fmt_append_color(out, st.color);
    out.push('\n');

    out.append("  background-color: ");
    fmt_append_color(out, st.background_color);
    out.push('\n');

    out.append("  font-size: ");
    fmt_append_f32(out, st.font_size_px);
    out.append("px\n");

    out.append("  font-weight: ");
    fmt_append_int(out, st.font_weight);
    out.push('\n');

    out.append("  width: ");
    fmt_append_length(out, st.width);
    out.push('\n');

    out.append("  height: ");
    fmt_append_length(out, st.height);
    out.push('\n');

    out.append("  margin: ");
    fmt_append_length(out, st.margin_top);
    out.push(' ');
    fmt_append_length(out, st.margin_right);
    out.push(' ');
    fmt_append_length(out, st.margin_bottom);
    out.push(' ');
    fmt_append_length(out, st.margin_left);
    out.push('\n');

    out.append("  padding: ");
    fmt_append_length(out, st.padding_top);
    out.push(' ');
    fmt_append_length(out, st.padding_right);
    out.push(' ');
    fmt_append_length(out, st.padding_bottom);
    out.push(' ');
    fmt_append_length(out, st.padding_left);
    out.push('\n');

    if st.display == CssDisplay.Flex || st.display == CssDisplay.InlineFlex {
        out.append("  flex-direction: ");
        out.append(css_flex_dir_name(st.flex_direction));
        out.push('\n');
    }
    if st.row_gap.val != 0.0 || st.column_gap.val != 0.0
        || st.row_gap.kind != LengthKind.Px || st.column_gap.kind != LengthKind.Px
    {
        out.append("  gap: ");
        fmt_append_length(out, st.row_gap);
        out.push(' ');
        fmt_append_length(out, st.column_gap);
        out.push('\n');
    }
    return AnserError.Ok;
}
