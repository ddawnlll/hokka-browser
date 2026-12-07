// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Pure-Goose Unicode text algorithms (`namespace anser`): full UAX #29
// extended grapheme clusters, UAX #14 CJK/Kinsoku line breaking, full UAX #9
// BiDi (P2-P3, X1-X10, W1-W7, BD16/N0, N1-N2, I1-I2, L1-L2), and full Unicode
// `ArabicShaping` joining. Zero extra data stacks in `anser.goose`.
namespace anser;

import std;
import .unicode_data;
import .ucd_helpers;

// Compact byte encoding for UAX #9 bidirectional classes inside `BidiScratch`.
const BIDI_L:      u8 = 0;
const BIDI_R:      u8 = 1;
const BIDI_AL:     u8 = 2;
const BIDI_EN:     u8 = 3;
const BIDI_ES:     u8 = 4;
const BIDI_ET:     u8 = 5;
const BIDI_AN:     u8 = 6;
const BIDI_CS:     u8 = 7;
const BIDI_NSM:    u8 = 8;
const BIDI_BN:     u8 = 9;
const BIDI_B:      u8 = 10;
const BIDI_S:      u8 = 11;
const BIDI_WS:     u8 = 12;
const BIDI_ON:     u8 = 13;
const BIDI_LRI:    u8 = 14;
const BIDI_RLI:    u8 = 15;
const BIDI_FSI:    u8 = 16;
const BIDI_PDI:    u8 = 17;
const BIDI_LRE:    u8 = 18;
const BIDI_RLE:    u8 = 19;
const BIDI_LRO:    u8 = 20;
const BIDI_RLO:    u8 = 21;
const BIDI_PDF:    u8 = 22;
const BIDI_X9_DEL: u8 = 254;

const BIDI_MAX_DEPTH:    i64 = 125;
const BIDI_MAX_BRACKETS: i64 = 63;

// UAX #29 Grapheme_Cluster_Break codes packed in lower 4 bits of `ucd_gbp_prop`.
const GBP_OTHER:   u8 = 0;
const GBP_CR:      u8 = 1;
const GBP_LF:      u8 = 2;
const GBP_CTRL:    u8 = 3;
const GBP_EXTEND:  u8 = 4;
const GBP_ZWJ:     u8 = 5;
const GBP_RI:      u8 = 6;
const GBP_PREPEND: u8 = 7;
const GBP_SPACING: u8 = 8;
const GBP_L:       u8 = 9;
const GBP_V:       u8 = 10;
const GBP_T:       u8 = 11;
const GBP_LV:      u8 = 12;
const GBP_LVT:     u8 = 13;

// Paragraph or box base writing direction.
enum TextDirection {
    Ltr,
    Rtl,
    Auto,
}

// Arabic cursive joining behavior (UCD `ArabicShaping.txt`).
enum ArabicJoin {
    NonJoining,
    RightJoining,
    DualJoining,
    Transparent,
    LeftJoining,
}

// Contextual presentation shape assigned to an Arabic character.
enum ArabicForm {
    Isolated,
    Initial,
    Medial,
    Final,
}

// Caller-owned reusable scratch arena for UAX #9 BiDi resolution (zero local
// data stacks inside `anser.goose`).
root struct BidiScratch {
    types:      u8[>..]  = [],
    orig_types: u8[>..]  = [],
    levels:     u8[>..]  = [],
    order:      u32[>..] = [],
    iso_link:   i32[>..] = [],
    run_ends:   i32[>..] = [],
    irs_seq:    u32[>..] = [],
    b_pairs:    u64[>..] = [],
}

struct BidiCtxFrame {
    level:    u8   = 0,
    override: u8   = 0, // 0=none, 1=L, 2=R
    is_iso:   bool = false,
    open_idx: i32  = -1,
}

struct BidiBracketOpen {
    seq_k:   i32 = 0,
    pair_cp: u32 = 0,
}

const ARABIC_FORM_ISO:  u8 = 0;
const ARABIC_FORM_INIT: u8 = 1;
const ARABIC_FORM_MEDI: u8 = 2;
const ARABIC_FORM_FINA: u8 = 3;

fn unicode_arabic_form_code(f: ArabicForm) -> u8 {
    return match f {
        Isolated => ARABIC_FORM_ISO,
        Initial => ARABIC_FORM_INIT,
        Medial => ARABIC_FORM_MEDI,
        Final => ARABIC_FORM_FINA,
    };
}

fn unicode_is_combining_mark(cp: u32) -> bool {
    return (ucd_gbp_prop(cp) & 0x0F) == GBP_EXTEND;
}

fn unicode_hangul_joins(prev_gbp: u8, next_gbp: u8) -> bool {
    if prev_gbp == GBP_L {
        return next_gbp == GBP_L || next_gbp == GBP_V
            || next_gbp == GBP_LV || next_gbp == GBP_LVT;
    }
    if prev_gbp == GBP_LV || prev_gbp == GBP_V {
        return next_gbp == GBP_V || next_gbp == GBP_T;
    }
    return (prev_gbp == GBP_LVT || prev_gbp == GBP_T) && next_gbp == GBP_T;
}

fn gbp_should_join(
    prev_gbp:   u8,
    next_p:     u8,
    ri_count:   i64,
    ep_state:   u8,
    has_linker: bool,
) -> bool {
    let ng = next_p & 0x0F;
    if ng == GBP_CR || ng == GBP_LF || ng == GBP_CTRL { return false; }
    if unicode_hangul_joins(prev_gbp, ng) { return true; }
    if ng == GBP_EXTEND || ng == GBP_ZWJ || ng == GBP_SPACING { return true; }
    if prev_gbp == GBP_PREPEND { return true; }
    if has_linker && ((next_p >> 5) & 3) == 2 { return true; }
    if ep_state == 2 && (next_p & 0x10) != 0 { return true; }
    return prev_gbp == GBP_RI && ng == GBP_RI && (ri_count & 1) == 1;
}

fn gbp_next_ep_state(ep_state: u8, next_p: u8) -> u8 {
    let ng = next_p & 0x0F;
    if (next_p & 0x10) != 0 { return 1; }
    if ep_state == 1 && ng == GBP_EXTEND { return 1; }
    if ep_state == 1 && ng == GBP_ZWJ { return 2; }
    return 0;
}

fn gbp_next_linker_state(has_linker: bool, next_p: u8) -> bool {
    let nincb = (next_p >> 5) & 3;
    if nincb == 1 { return true; }
    if nincb == 3 { return has_linker; }
    return false;
}

fn gbp_is_first_break(fp: u8, s: const u8[:], cur: i64&) -> bool {
    let fg = fp & 0x0F;
    if fg == GBP_CR && cur < s.len && s[cur] == '\n' {
        cur += 1;
        return true;
    }
    return fg == GBP_CR || fg == GBP_LF || fg == GBP_CTRL;
}

// Advances `pos` across one UAX #29 extended grapheme cluster in `s` and
// returns the ending byte offset.
//
// Example:
//   unicode_next_grapheme("e\u{0301}a", 0) -> 3
fn unicode_next_grapheme(s: const u8[:], pos: i64) -> i64 {
    let n = s.len;
    guard pos >= 0 && pos < n else { return pos; }
    var cur = pos;
    let first_cp, _ = decode_utf8(s, cur);
    let fp = ucd_gbp_prop(first_cp);
    guard !gbp_is_first_break(fp, s, cur) else { return cur; }

    var prev_gbp = fp & 0x0F;
    var ri_count:   i64  = if prev_gbp == GBP_RI { 1 } else { 0 };
    var ep_state:   u8   = if (fp & 0x10) != 0 { 1 } else { 0 };
    var has_linker: bool = ((fp >> 5) & 3) == 1;

    while cur < n {
        var look = cur;
        let next_cp, _ = decode_utf8(s, look);
        let np = ucd_gbp_prop(next_cp);
        guard gbp_should_join(prev_gbp, np, ri_count, ep_state, has_linker) else { break; }
        cur = look;
        prev_gbp = np & 0x0F;
        ri_count = if prev_gbp == GBP_RI { ri_count + 1 } else { 0 };
        ep_state = gbp_next_ep_state(ep_state, np);
        has_linker = gbp_next_linker_state(has_linker, np);
    }
    return cur;
}

// Returns true for CJK ideographs, Hiragana, Katakana, Bopomofo, Hangul, and
// Fullwidth CJK symbols where UAX #14 allows line breaking without spaces.
fn unicode_is_cjk_ideograph(cp: u32) -> bool {
    if cp >= 0x3040 && cp <= 0x312F { return true; }
    if cp >= 0x3400 && cp <= 0x4DBF { return true; }
    if cp >= 0x4E00 && cp <= 0x9FFF { return true; }
    if cp >= 0xAC00 && cp <= 0xD7AF { return true; }
    if cp >= 0xF900 && cp <= 0xFAFF { return true; }
    if cp >= 0xFF01 && cp <= 0xFF60 { return true; }
    return cp >= 0x20000 && cp <= 0x2CEAF;
}

// Returns true for UAX #14 / Japanese Kinsoku line-start-prohibited characters.
fn unicode_is_lb_non_starter(cp: u32) -> bool {
    if cp < 0x80 {
        return match cp {
            '.', ',', '!', '?', ';', ':', ')', ']', '}' => true,
            _ => false,
        };
    }
    return match cp {
        0x3001, 0x3002, 0x3005, 0x3009, 0x300B, 0x300D, 0x300F, 0x3011, 0x30FC => true,
        0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087 => true,
        0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7 => true,
        0xFF01, 0xFF09, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF1F => true,
        _ => false,
    };
}

// Returns true for UAX #14 / Kinsoku line-end-prohibited opening punctuation.
fn unicode_is_lb_open_punct(cp: u32) -> bool {
    return match cp {
        '(', '[', '{' => true,
        0x2018, 0x201C, 0x3008, 0x300A, 0x300C, 0x300E, 0x3010, 0xFF08 => true,
        _ => false,
    };
}

// Returns true when UAX #14 permits a soft wrap opportunity between `prev_cp`
// and `next_cp` (respecting combining marks, ZWJ, CJK, and Kinsoku rules).
fn unicode_can_break_between(prev_cp: u32, next_cp: u32) -> bool {
    guard prev_cp != 0 && next_cp != 0 else { return false; }
    if unicode_is_combining_mark(next_cp) || next_cp == 0x200D || prev_cp == 0x200D {
        return false;
    }
    if unicode_is_lb_non_starter(next_cp) || unicode_is_lb_open_punct(prev_cp) {
        return false;
    }
    if prev_cp == ' ' || prev_cp == '\t' || prev_cp == '\n' || prev_cp == '-' { return true; }
    return unicode_is_cjk_ideograph(prev_cp) || unicode_is_cjk_ideograph(next_cp);
}

// Returns the Bidi_Mirrored glyph pair for paired brackets in RTL runs (UAX #9 L4).
fn unicode_bidi_mirror(cp: u32) -> u32 {
    return ucd_bidi_mirror_cp(cp);
}

// Returns true when `s` contains at least one strong RTL or RTL-control scalar.
fn unicode_bidi_has_rtl(s: const u8[:]) -> bool {
    var pos: i64 = 0;
    let n = s.len;
    while pos < n {
        if s[pos] < 0x80 {
            pos += 1;
            continue;
        }
        let cp, _ = decode_utf8(s, pos);
        let cls = ucd_bidi_class(cp);
        if cls == BIDI_R || cls == BIDI_AL || cls == BIDI_RLE
            || cls == BIDI_RLO || cls == BIDI_RLI
        {
            return true;
        }
    }
    return false;
}

// Determines UAX #9 P2/P3 paragraph base level (`0` LTR, `1` RTL) from strong characters.
fn unicode_bidi_detect_base_dir(cps: const u32[:]) -> u8 {
    var depth: i64 = 0;
    for i in cps.len {
        let cls = ucd_bidi_class(cps[i]);
        if cls == BIDI_LRI || cls == BIDI_RLI || cls == BIDI_FSI {
            depth += 1;
        } else if cls == BIDI_PDI && depth > 0 {
            depth -= 1;
        } else if depth == 0 && (cls == BIDI_L || cls == BIDI_R || cls == BIDI_AL) {
            return if cls == BIDI_L { 0 } else { 1 };
        }
    }
    return 0;
}

fn bidi_fsi_is_rtl(cps: const u32[:], fsi_idx: i64) -> bool {
    var depth: i64 = 0;
    for i in (fsi_idx + 1)..cps.len {
        let cls = ucd_bidi_class(cps[i]);
        if cls == BIDI_LRI || cls == BIDI_RLI || cls == BIDI_FSI {
            depth += 1;
        } else if cls == BIDI_PDI {
            if depth == 0 { return false; }
            depth -= 1;
        } else if depth == 0 && (cls == BIDI_L || cls == BIDI_R || cls == BIDI_AL) {
            return cls != BIDI_L;
        }
    }
    return false;
}

fn bidi_apply_ovr(t: u8, ovr: u8) -> u8 {
    if ovr == 1 { return BIDI_L; }
    if ovr == 2 { return BIDI_R; }
    return t;
}

fn bidi_is_x9_type(t: u8) -> bool {
    return t == BIDI_BN || t == BIDI_LRE || t == BIDI_RLE
        || t == BIDI_LRO || t == BIDI_RLO || t == BIDI_PDF;
}

fn bidi_push_isolate(
    is_rtl:    bool,
    idx:       i64,
    stack:     BidiCtxFrame[..128]&,
    ovr_fail:  i64&,
    iso_fail:  i64&,
    valid_iso: i64&,
) {
    let top = stack[stack.len - 1];
    let next_lvl = if is_rtl { (top.level + 1) | 1 } else { (top.level + 2) & ~1 };
    if next_lvl <= BIDI_MAX_DEPTH && ovr_fail == 0 && iso_fail == 0 && stack.len < 127 {
        valid_iso += 1;
        stack.push(BidiCtxFrame {
            level: next_lvl, override: 0, is_iso: true, open_idx: idx as! i32,
        });
    } else {
        iso_fail += 1;
    }
}

fn bidi_push_embed(
    t:        u8,
    stack:    BidiCtxFrame[..128]&,
    ovr_fail: i64&,
    iso_fail: i64,
) {
    let top = stack[stack.len - 1];
    let is_rtl = t == BIDI_RLE || t == BIDI_RLO;
    let next_lvl = if is_rtl { (top.level + 1) | 1 } else { (top.level + 2) & ~1 };
    let ovr: u8 = if t == BIDI_LRO { 1 } else if t == BIDI_RLO { 2 } else { 0 };
    if next_lvl <= BIDI_MAX_DEPTH && ovr_fail == 0 && iso_fail == 0 && stack.len < 127 {
        stack.push(BidiCtxFrame { level: next_lvl, override: ovr, is_iso: false, open_idx: -1 });
    } else if iso_fail == 0 {
        ovr_fail += 1;
    }
}

fn bidi_pop_pdi(
    pdi_idx:   i64,
    stack:     BidiCtxFrame[..128]&,
    ovr_fail:  i64&,
    iso_fail:  i64&,
    valid_iso: i64&,
    iso_link:  i32[:],
) {
    if iso_fail > 0 {
        iso_fail -= 1;
        return;
    }
    guard valid_iso > 0 else { return; }
    ovr_fail = 0;
    while stack.len > 1 && !stack[stack.len - 1].is_iso { stack.pop(); }
    guard stack.len > 1 else { return; }
    let opened = stack[stack.len - 1].open_idx as i64;
    stack.pop();
    valid_iso -= 1;
    if opened >= 0 && opened < iso_link.len {
        iso_link[opened] = pdi_idx as! i32;
        iso_link[pdi_idx] = (-2 - opened) as! i32;
    }
}

fn bidi_pop_pdf(stack: BidiCtxFrame[..128]&, ovr_fail: i64&, iso_fail: i64) {
    guard iso_fail == 0 else { return; }
    if ovr_fail > 0 {
        ovr_fail -= 1;
    } else if stack.len > 1 && !stack[stack.len - 1].is_iso {
        stack.pop();
    }
}

fn bidi_step_isolate(
    cps:       const u32[:],
    idx:       i64,
    raw_t:     u8,
    stack:     BidiCtxFrame[..128]&,
    ovr_fail:  i64&,
    iso_fail:  i64&,
    valid_iso: i64&,
    iso_link:  i32[:],
    out_level: u8&,
) -> u8 {
    if raw_t == BIDI_PDI {
        bidi_pop_pdi(idx, stack, ovr_fail, iso_fail, valid_iso, iso_link);
        let top = stack[stack.len - 1];
        out_level = top.level;
        return bidi_apply_ovr(BIDI_PDI, top.override);
    }
    let top = stack[stack.len - 1];
    out_level = top.level;
    let is_rtl = raw_t == BIDI_RLI || (raw_t == BIDI_FSI && bidi_fsi_is_rtl(cps, idx));
    bidi_push_isolate(is_rtl, idx, stack, ovr_fail, iso_fail, valid_iso);
    return bidi_apply_ovr(raw_t, top.override);
}

fn bidi_step_explicit(
    cps:        const u32[:],
    idx:        i64,
    raw_t:      u8,
    para_level: u8,
    stack:      BidiCtxFrame[..128]&,
    ovr_fail:   i64&,
    iso_fail:   i64&,
    valid_iso:  i64&,
    iso_link:   i32[:],
    out_level:  u8&,
) -> u8 {
    if raw_t == BIDI_LRI || raw_t == BIDI_RLI || raw_t == BIDI_FSI || raw_t == BIDI_PDI {
        return bidi_step_isolate(
            cps, idx, raw_t, stack, ovr_fail, iso_fail, valid_iso, iso_link, out_level,
        );
    }
    if raw_t == BIDI_LRE || raw_t == BIDI_RLE || raw_t == BIDI_LRO || raw_t == BIDI_RLO {
        bidi_push_embed(raw_t, stack, ovr_fail, iso_fail);
        out_level = stack[stack.len - 1].level;
        return BIDI_X9_DEL;
    }
    if raw_t == BIDI_PDF {
        bidi_pop_pdf(stack, ovr_fail, iso_fail);
        out_level = stack[stack.len - 1].level;
        return BIDI_X9_DEL;
    }
    let top = stack[stack.len - 1];
    out_level = if raw_t == BIDI_B { para_level } else { top.level };
    if raw_t == BIDI_BN { return BIDI_X9_DEL; }
    if raw_t == BIDI_B { return BIDI_B; }
    return bidi_apply_ovr(raw_t, top.override);
}

fn bidi_irs_w1(seq: const u32[:], types: u8[:], sos: u8) {
    var prev_t = sos;
    for k in seq.len {
        let idx = seq[k] as i64;
        var t = types[idx];
        if t == BIDI_NSM {
            let iso_adj = k > 0 && (prev_t == BIDI_LRI || prev_t == BIDI_RLI
                || prev_t == BIDI_FSI || prev_t == BIDI_PDI);
            t = if iso_adj { BIDI_ON } else { prev_t };
            types[idx] = t;
        }
        prev_t = t;
    }
}

fn bidi_irs_w2_w3(seq: const u32[:], types: u8[:], sos: u8) {
    var last_strong = sos;
    for k in seq.len {
        let idx = seq[k] as i64;
        let t = types[idx];
        if t == BIDI_EN && last_strong == BIDI_AL {
            types[idx] = BIDI_AN;
        } else if t == BIDI_AL {
            last_strong = BIDI_AL;
            types[idx] = BIDI_R;
        } else if t == BIDI_L || t == BIDI_R {
            last_strong = t;
        }
    }
}

fn bidi_irs_w4(seq: const u32[:], types: u8[:]) {
    guard seq.len >= 3 else { return; }
    for k in 1..(seq.len - 1) {
        let idx = seq[k] as i64;
        let cur = types[idx];
        let p = types[seq[k - 1] as i64];
        let q = types[seq[k + 1] as i64];
        guard p == q else { continue; }
        let is_sep = (cur == BIDI_ES && p == BIDI_EN)
            || (cur == BIDI_CS && (p == BIDI_EN || p == BIDI_AN));
        if is_sep { types[idx] = p; }
    }
}

fn bidi_irs_w5(seq: const u32[:], types: u8[:]) {
    let m = seq.len;
    var k: i64 = 0;
    while k < m {
        if types[seq[k] as i64] != BIDI_ET {
            k += 1;
            continue;
        }
        var end_k = k + 1;
        while end_k < m && types[seq[end_k] as i64] == BIDI_ET { end_k += 1; }
        let adj_prev = k > 0 && types[seq[k - 1] as i64] == BIDI_EN;
        let adj_next = end_k < m && types[seq[end_k] as i64] == BIDI_EN;
        if adj_prev || adj_next {
            for j in k..end_k { types[seq[j] as i64] = BIDI_EN; }
        }
        k = end_k;
    }
}

fn bidi_irs_w6_w7(seq: const u32[:], types: u8[:], sos: u8) {
    var last_w7 = sos;
    for i in seq.len {
        let idx = seq[i] as i64;
        let t = types[idx];
        if t == BIDI_ES || t == BIDI_ET || t == BIDI_CS {
            types[idx] = BIDI_ON;
        } else if t == BIDI_L || t == BIDI_R {
            last_w7 = t;
        } else if t == BIDI_EN && last_w7 == BIDI_L {
            types[idx] = BIDI_L;
        }
    }
}

fn bidi_n0_canon(cp: u32) -> u32 {
    if cp == 0x2329 { return 0x3008; }
    if cp == 0x232A { return 0x3009; }
    return cp;
}

fn bidi_n0_match_close(
    canon_close: u32,
    close_k:     i64,
    stk:         BidiBracketOpen[..64]&,
    b_pairs:     u64[>..]&,
) {
    var s = stk.len - 1;
    while s >= 0 {
        if stk[s].pair_cp == canon_close {
            b_pairs.push(((stk[s].seq_k as u64) << 32) | (close_k as u64));
            while stk.len > s { stk.pop(); }
            return;
        }
        s -= 1;
    }
}

fn bidi_n0_sort_pairs(b_pairs: u64[>..]&) {
    for i in 1..b_pairs.len {
        let key = b_pairs[i];
        var j = i - 1;
        while j >= 0 && b_pairs[j] > key {
            b_pairs[j + 1] = b_pairs[j];
            j -= 1;
        }
        b_pairs[j + 1] = key;
    }
}

fn bidi_n0_find_pairs(
    cps:     const u32[:],
    seq:     const u32[:],
    types:   const u8[:],
    b_pairs: u64[>..]&,
) {
    if b_pairs.len > 0 { b_pairs.clear(); }
    var stk: BidiBracketOpen[..64] = [];
    for k in seq.len {
        let idx = seq[k] as i64;
        guard types[idx] == BIDI_ON else { continue; }
        let cp = cps[idx];
        let pair_cp, kind = ucd_bidi_bracket(cp);
        if kind == 1 {
            guard stk.len < BIDI_MAX_BRACKETS else { break; }
            stk.push(BidiBracketOpen { seq_k: k as! i32, pair_cp: pair_cp });
        } else if kind == 2 {
            bidi_n0_match_close(bidi_n0_canon(cp), k, stk, b_pairs);
        }
    }
    bidi_n0_sort_pairs(b_pairs);
}

fn bidi_strong_for_ni(t: u8) -> u8 {
    if t == BIDI_L { return BIDI_L; }
    if t == BIDI_R || t == BIDI_EN || t == BIDI_AN { return BIDI_R; }
    return BIDI_ON;
}

fn bidi_n0_prop_nsm(
    seq:        const u32[:],
    orig_types: const u8[:],
    start_k:    i64,
    dir:        u8,
    types:      u8[:],
) {
    for j in (start_k + 1)..seq.len {
        let idx = seq[j] as i64;
        guard orig_types[idx] == BIDI_NSM else { break; }
        types[idx] = dir;
    }
}

fn bidi_n0_find_interior(
    seq:     const u32[:],
    types:   const u8[:],
    ok_k:    i64,
    ck_k:    i64,
    e_dir:   u8,
    opp_dir: u8,
) -> bool, bool {
    var has_opp = false;
    for m in (ok_k + 1)..ck_k {
        let sd = bidi_strong_for_ni(types[seq[m] as i64]);
        if sd == e_dir { return true, false; }
        if sd == opp_dir { has_opp = true; }
    }
    return false, has_opp;
}

fn bidi_n0_find_prev_ctx(seq: const u32[:], types: const u8[:], ok_k: i64, sos: u8) -> u8 {
    var b = ok_k - 1;
    while b >= 0 {
        let sd = bidi_strong_for_ni(types[seq[b] as i64]);
        if sd == BIDI_L || sd == BIDI_R { return sd; }
        b -= 1;
    }
    return sos;
}

fn bidi_n0_resolve_one(
    seq:        const u32[:],
    orig_types: const u8[:],
    ok_k:       i64,
    ck_k:       i64,
    e_dir:      u8,
    opp_dir:    u8,
    sos:        u8,
    types:      u8[:],
) {
    let has_e, has_opp = bidi_n0_find_interior(seq, types, ok_k, ck_k, e_dir, opp_dir);
    guard has_e || has_opp else { return; }
    let resolved = if has_e {
        e_dir
    } else if bidi_n0_find_prev_ctx(seq, types, ok_k, sos) == opp_dir {
        opp_dir
    } else {
        e_dir
    };
    types[seq[ok_k] as i64] = resolved;
    types[seq[ck_k] as i64] = resolved;
    bidi_n0_prop_nsm(seq, orig_types, ok_k, resolved, types);
    bidi_n0_prop_nsm(seq, orig_types, ck_k, resolved, types);
}

fn bidi_is_neutral(t: u8) -> bool {
    return t == BIDI_B || t == BIDI_S || t == BIDI_WS || t == BIDI_ON
        || t == BIDI_LRI || t == BIDI_RLI || t == BIDI_FSI || t == BIDI_PDI;
}

fn bidi_fill_neutral_run(
    seq:   const u32[:],
    k:     i64,
    j:     i64,
    sos:   u8,
    eos:   u8,
    e_dir: u8,
    types: u8[:],
) {
    let ps = if k > 0 { bidi_strong_for_ni(types[seq[k - 1] as i64]) } else { sos };
    let ns = if j < seq.len { bidi_strong_for_ni(types[seq[j] as i64]) } else { eos };
    let fill = if ps == ns && ps != BIDI_ON { ps } else { e_dir };
    for p in k..j { types[seq[p] as i64] = fill; }
}

fn bidi_irs_neutrals(
    seq:    const u32[:],
    run_lv: u8,
    sos:    u8,
    eos:    u8,
    types:  u8[:],
) {
    let m = seq.len;
    let e_dir: u8 = if (run_lv & 1) != 0 { BIDI_R } else { BIDI_L };
    var k: i64 = 0;
    while k < m {
        if !bidi_is_neutral(types[seq[k] as i64]) {
            k += 1;
            continue;
        }
        var j = k + 1;
        while j < m && bidi_is_neutral(types[seq[j] as i64]) { j += 1; }
        bidi_fill_neutral_run(seq, k, j, sos, eos, e_dir, types);
        k = j;
    }
}

fn bidi_apply_i1_i2(types: const u8[:], levels: u8[:]) {
    for i in types.len {
        let t = types[i];
        guard t != BIDI_X9_DEL else { continue; }
        let lv = levels[i];
        if (lv & 1) == 0 {
            if t == BIDI_R { levels[i] = lv + 1; }
            else if t == BIDI_AN || t == BIDI_EN { levels[i] = lv + 2; }
        } else if t == BIDI_L || t == BIDI_EN || t == BIDI_AN {
            levels[i] = lv + 1;
        }
    }
}

fn bidi_build_irs_seq(
    head:     i64,
    run_ends: const i32[:],
    iso_link: const i32[:],
    types:    const u8[:],
    seq:      u32[>..]&,
) {
    if seq.len > 0 { seq.clear(); }
    var cur = head;
    while cur >= 0 && cur < types.len {
        let tail = run_ends[cur] as i64;
        guard tail >= cur && tail < types.len else { break; }
        for i in cur..(tail + 1) {
            if types[i] != BIDI_X9_DEL { seq.push(i as! u32); }
        }
        let nxt = iso_link[tail] as i64;
        guard nxt > tail else { break; }
        cur = nxt;
    }
}

fn bidi_find_prev_visible(types: const u8[:], start: i64) -> i64 {
    var i = start - 1;
    while i >= 0 {
        if types[i] != BIDI_X9_DEL { return i; }
        i -= 1;
    }
    return -1;
}

fn bidi_find_next_visible(types: const u8[:], after: i64) -> i64 {
    for i in (after + 1)..types.len {
        if types[i] != BIDI_X9_DEL { return i; }
    }
    return -1;
}

fn bidi_dir_from_lvl(a: u8, b: u8) -> u8 {
    let hi = if a > b { a } else { b };
    return if (hi & 1) != 0 { BIDI_R } else { BIDI_L };
}

fn bidi_compute_sos_eos(
    seq:        const u32[:],
    orig_types: const u8[:],
    types:      const u8[:],
    levels:     const u8[:],
    iso_link:   const i32[:],
    para_level: u8,
) -> u8, u8, u8 {
    let first_idx = seq[0] as i64;
    let last_idx = seq[seq.len - 1] as i64;
    let run_lv = levels[first_idx];

    let pv = bidi_find_prev_visible(types, first_idx);
    let pl = if pv >= 0 { levels[pv] } else { para_level };
    let sos = bidi_dir_from_lvl(run_lv, pl);

    let lt = orig_types[last_idx];
    let unclosed_iso = (lt == BIDI_LRI || lt == BIDI_RLI || lt == BIDI_FSI)
        && iso_link[last_idx] < 0;
    let nv = if unclosed_iso { -1 } else { bidi_find_next_visible(types, last_idx) };
    let nl = if nv >= 0 { levels[nv] } else { para_level };
    return run_lv, sos, bidi_dir_from_lvl(run_lv, nl);
}

fn bidi_process_irs(
    cps:        const u32[:],
    seq:        const u32[:],
    orig_types: const u8[:],
    types:      u8[:],
    levels:     const u8[:],
    iso_link:   const i32[:],
    para_level: u8,
    b_pairs:    u64[>..]&,
) {
    guard seq.len > 0 else { return; }
    let run_lv, sos, eos = bidi_compute_sos_eos(
        seq, orig_types, types, levels, iso_link, para_level,
    );

    bidi_irs_w1(seq, types, sos);
    bidi_irs_w2_w3(seq, types, sos);
    bidi_irs_w4(seq, types);
    bidi_irs_w5(seq, types);
    bidi_irs_w6_w7(seq, types, sos);

    let e_dir:   u8 = if (run_lv & 1) != 0 { BIDI_R } else { BIDI_L };
    let opp_dir: u8 = if e_dir == BIDI_L { BIDI_R } else { BIDI_L };
    bidi_n0_find_pairs(cps, seq, types, b_pairs);
    for pi in b_pairs.len {
        let packed = b_pairs[pi];
        let ok_k = (packed >> 32) as i64;
        let ck_k = (packed & 0xFFFFFFFF) as i64;
        bidi_n0_resolve_one(seq, orig_types, ok_k, ck_k, e_dir, opp_dir, sos, types);
    }

    bidi_irs_neutrals(seq, run_lv, sos, eos, types);
}

fn bidi_is_l1_ws_or_iso(t: u8) -> bool {
    return t == BIDI_WS || t == BIDI_FSI || t == BIDI_LRI || t == BIDI_RLI || t == BIDI_PDI;
}

fn bidi_apply_l1_levels(orig_types: const u8[:], para_level: u8, levels: u8[:]) {
    var reset_tail = true;
    var r = orig_types.len - 1;
    while r >= 0 {
        let ot = orig_types[r];
        if ot == BIDI_B || ot == BIDI_S {
            levels[r] = para_level;
            reset_tail = true;
        } else if reset_tail && (bidi_is_l1_ws_or_iso(ot) || bidi_is_x9_type(ot)) {
            levels[r] = para_level;
        } else if !bidi_is_x9_type(ot) {
            reset_tail = false;
        }
        r -= 1;
    }
}

fn bidi_run_x10_passes(
    cps:        const u32[:],
    para_level: u8,
    types:      u8[:],
    orig_types: const u8[:],
    levels:     u8[:],
    iso_link:   const i32[:],
    run_ends:   i32[:],
    irs_seq:    u32[>..]&,
    b_pairs:    u64[>..]&,
) {
    let n = cps.len;
    var cur_head: i64 = -1;
    var cur_tail: i64 = -1;
    for i in n {
        guard types[i] != BIDI_X9_DEL else { continue; }
        if cur_head < 0 {
            cur_head = i;
            cur_tail = i;
        } else if levels[i] == levels[cur_head] {
            cur_tail = i;
        } else {
            run_ends[cur_head] = cur_tail as! i32;
            cur_head = i;
            cur_tail = i;
        }
    }
    if cur_head >= 0 { run_ends[cur_head] = cur_tail as! i32; }

    for i in n {
        guard run_ends[i] >= 0 && iso_link[i] > -2 else { continue; }
        bidi_build_irs_seq(i, run_ends, iso_link, types, irs_seq);
        bidi_process_irs(
            cps, irs_seq[..], orig_types, types, levels, iso_link, para_level, b_pairs,
        );
    }
    bidi_apply_i1_i2(types, levels);
}

// Resolves UAX #9 embedding levels into caller-owned flat resizable buffers,
// returning the resolved paragraph base level (`0` or `1`).
fn unicode_bidi_resolve_buffers(
    cps:        const u32[:],
    base_dir:   TextDirection,
    types:      u8[>..]&,
    orig_types: u8[>..]&,
    levels:     u8[>..]&,
    iso_link:   i32[>..]&,
    run_ends:   i32[>..]&,
    irs_seq:    u32[>..]&,
    b_pairs:    u64[>..]&,
) -> u8 {
    if types.len > 0 { types.clear(); }
    if orig_types.len > 0 { orig_types.clear(); }
    if levels.len > 0 { levels.clear(); }
    if iso_link.len > 0 { iso_link.clear(); }
    if run_ends.len > 0 { run_ends.clear(); }
    let n = cps.len;
    let para_level: u8 = match base_dir {
        Ltr => 0,
        Rtl => 1,
        Auto => unicode_bidi_detect_base_dir(cps),
    };
    guard n > 0 else { return para_level; }

    for _ in n {
        iso_link.push(-1);
        run_ends.push(-1);
    }

    var stack: BidiCtxFrame[..128] = [];
    stack.push(BidiCtxFrame { level: para_level, override: 0, is_iso: false, open_idx: -1 });
    var ovr_fail:  i64 = 0;
    var iso_fail:  i64 = 0;
    var valid_iso: i64 = 0;

    for i in n {
        let raw_t = ucd_bidi_class(cps[i]);
        orig_types.push(raw_t);
        var cur_lvl: u8 = 0;
        let res_t = bidi_step_explicit(
            cps, i, raw_t, para_level, stack, ovr_fail, iso_fail, valid_iso,
            iso_link[..], cur_lvl,
        );
        types.push(res_t);
        levels.push(cur_lvl);
    }

    bidi_run_x10_passes(
        cps, para_level, types[..], orig_types[..], levels[..],
        iso_link[..], run_ends[..], irs_seq, b_pairs,
    );
    bidi_apply_l1_levels(orig_types[..], para_level, levels[..]);
    return para_level;
}

// Resolves UAX #9 embedding levels for `cps` under `base_dir`, storing results
// in `scratch.levels` and returning the resolved paragraph level (`0` or `1`).
fn unicode_bidi_resolve_levels(
    cps:      const u32[:],
    base_dir: TextDirection,
    scratch:  BidiScratch&,
) -> u8 {
    return unicode_bidi_resolve_buffers(
        cps, base_dir, scratch.types, scratch.orig_types, scratch.levels,
        scratch.iso_link, scratch.run_ends, scratch.irs_seq, scratch.b_pairs,
    );
}

fn bidi_apply_l1_reset(orig_types: const u8[:], base_level: u8, order_out: u32[>..]&) {
    var reset_tail = true;
    var r = orig_types.len - 1;
    let base_hi = (base_level as u32) << 24;
    while r >= 0 {
        let ot = orig_types[r];
        if ot == BIDI_B || ot == BIDI_S {
            order_out[r] = base_hi | (order_out[r] & 0x00FFFFFF);
            reset_tail = true;
        } else if reset_tail && (bidi_is_l1_ws_or_iso(ot) || bidi_is_x9_type(ot)) {
            order_out[r] = base_hi | (order_out[r] & 0x00FFFFFF);
        } else if !bidi_is_x9_type(ot) {
            reset_tail = false;
        }
        r -= 1;
    }
}

fn bidi_reverse_span(order_out: u32[>..]&, start_i: i64, end_i: i64) {
    var a = start_i;
    var b = end_i - 1;
    while a < b {
        let tmp = order_out[a];
        order_out[a] = order_out[b];
        order_out[b] = tmp;
        a += 1;
        b -= 1;
    }
}

fn bidi_apply_l2_pass(order_out: u32[>..]&, lvl: i64) {
    let n = order_out.len;
    var s: i64 = 0;
    while s < n {
        if (order_out[s] >> 24) < lvl {
            s += 1;
            continue;
        }
        var e = s + 1;
        while e < n && (order_out[e] >> 24) >= lvl { e += 1; }
        bidi_reverse_span(order_out, s, e);
        s = e;
    }
}

fn bidi_init_order_and_extrema(
    levels:     const u8[:],
    orig_types: const u8[:],
    base_level: u8,
    order_out:  u32[>..]&,
) -> u32, u32 {
    var prev_lvl: u32 = base_level;
    var max_lvl:  u32 = base_level;
    var min_odd:  u32 = 128;
    for i in levels.len {
        let lvl: u32 = if bidi_is_x9_type(orig_types[i]) { prev_lvl } else { levels[i] };
        prev_lvl = lvl;
        if lvl > max_lvl { max_lvl = lvl; }
        if (lvl & 1) == 1 && lvl < min_odd { min_odd = lvl; }
        order_out.push((lvl << 24) | (i as! u32));
    }
    return max_lvl, min_odd;
}

// Reorders logical indices `0..levels.len` into visual display order per
// UAX #9 L1 (trailing whitespace reset) and L2 (contiguous level run reversals).
fn unicode_bidi_reorder_line(
    levels:     const u8[:],
    orig_types: const u8[:],
    base_level: u8,
    order_out:  u32[>..]&,
) {
    if order_out.len > 0 { order_out.clear(); }
    let n = levels.len;
    guard n > 0 && orig_types.len == n else { return; }

    let max_lvl, min_odd = bidi_init_order_and_extrema(levels, orig_types, base_level, order_out);
    bidi_apply_l1_reset(orig_types, base_level, order_out);

    if min_odd <= max_lvl {
        var lvl: i64 = max_lvl;
        let stop_lvl: i64 = min_odd;
        while lvl >= stop_lvl {
            bidi_apply_l2_pass(order_out, lvl);
            lvl -= 1;
        }
    }

    for i in n {
        order_out[i] &= 0x00FFFFFF;
    }
}

// Classifies any Unicode codepoint's Arabic cursive joining behavior (`ArabicShaping.txt`).
fn unicode_arabic_join_type(cp: u32) -> ArabicJoin {
    return match ucd_arabic_join_code(cp) {
        1 => ArabicJoin.RightJoining,
        2 => ArabicJoin.DualJoining,
        3 => ArabicJoin.Transparent,
        4 => ArabicJoin.LeftJoining,
        _ => ArabicJoin.NonJoining,
    };
}

fn arabic_next_non_transparent(cps: const u32[:], start: i64) -> ArabicJoin {
    let n = cps.len;
    var i = start;
    while i < n {
        let jt = unicode_arabic_join_type(cps[i]);
        if jt != ArabicJoin.Transparent { return jt; }
        i += 1;
    }
    return ArabicJoin.NonJoining;
}

fn arabic_select_form(join_mask: u8) -> ArabicForm {
    return match join_mask {
        3 => ArabicForm.Medial,
        1 => ArabicForm.Final,
        2 => ArabicForm.Initial,
        _ => ArabicForm.Isolated,
    };
}

fn arabic_step_join(cps: const u32[:], idx: i64, prev_joins_next: bool&) -> u8 {
    let jt = unicode_arabic_join_type(cps[idx]);
    if jt == ArabicJoin.Transparent { return ARABIC_FORM_ISO; }
    if jt == ArabicJoin.NonJoining {
        prev_joins_next = false;
        return ARABIC_FORM_ISO;
    }
    let next_jt = arabic_next_non_transparent(cps, idx + 1);
    let can_prev = prev_joins_next && (jt == ArabicJoin.RightJoining || jt == ArabicJoin.DualJoining);
    let next_accepts = next_jt == ArabicJoin.RightJoining || next_jt == ArabicJoin.DualJoining;
    let can_next = (jt == ArabicJoin.DualJoining || jt == ArabicJoin.LeftJoining) && next_accepts;
    let prev_bit: u8 = if can_prev { 1 } else { 0 };
    let next_bit: u8 = if can_next { 2 } else { 0 };
    prev_joins_next = jt == ArabicJoin.DualJoining || jt == ArabicJoin.LeftJoining;
    return unicode_arabic_form_code(arabic_select_form(prev_bit | next_bit));
}

// Computes contextual Arabic forms (`ArabicForm as u8`) for every scalar in `cps`.
fn unicode_arabic_compute_forms(cps: const u32[:], forms_out: u8[>..]&) {
    if forms_out.len > 0 { forms_out.clear(); }
    var prev_joins_next = false;
    for i in cps.len {
        forms_out.push(arabic_step_join(cps, i, prev_joins_next));
    }
}

// Maps base Arabic letter `U+0621..U+064A` + `form` to Unicode Arabic
// Presentation Forms-B (`U+FE70..U+FEFC`) for fallback shaping without `GSUB`.
fn unicode_arabic_presentation_cp(cp: u32, form: ArabicForm) -> u32 {
    // Bit 0 encodes `has_init` (`base << 1 | init_bit`) so match returns 1 u32.
    let packed: u32 = match cp {
        0x0621 => 0xFE80 << 1,
        0x0622 => 0xFE81 << 1,
        0x0623 => 0xFE83 << 1,
        0x0624 => 0xFE85 << 1,
        0x0625 => 0xFE87 << 1,
        0x0626 => (0xFE89 << 1) | 1,
        0x0627 => 0xFE8D << 1,
        0x0628 => (0xFE8F << 1) | 1,
        0x0629 => 0xFE93 << 1,
        0x062A => (0xFE95 << 1) | 1,
        0x062B => (0xFE99 << 1) | 1,
        0x062C => (0xFE9D << 1) | 1,
        0x062D => (0xFEA1 << 1) | 1,
        0x062E => (0xFEA5 << 1) | 1,
        0x062F => 0xFEA9 << 1,
        0x0630 => 0xFEAB << 1,
        0x0631 => 0xFEAD << 1,
        0x0632 => 0xFEAF << 1,
        0x0633 => (0xFEB1 << 1) | 1,
        0x0634 => (0xFEB5 << 1) | 1,
        0x0635 => (0xFEB9 << 1) | 1,
        0x0636 => (0xFEBD << 1) | 1,
        0x0637 => (0xFEC1 << 1) | 1,
        0x0638 => (0xFEC5 << 1) | 1,
        0x0639 => (0xFEC9 << 1) | 1,
        0x063A => (0xFECD << 1) | 1,
        0x0641 => (0xFED1 << 1) | 1,
        0x0642 => (0xFED5 << 1) | 1,
        0x0643 => (0xFED9 << 1) | 1,
        0x0644 => (0xFEDD << 1) | 1,
        0x0645 => (0xFEE1 << 1) | 1,
        0x0646 => (0xFEE5 << 1) | 1,
        0x0647 => (0xFEE9 << 1) | 1,
        0x0648 => 0xFEED << 1,
        0x0649 => 0xFEEF << 1,
        0x064A => (0xFEF1 << 1) | 1,
        _ => 0,
    };
    guard packed != 0 else { return cp; }
    let base = packed >> 1;
    if cp == 0x0621 { return base; }
    let has_init = (packed & 1) == 1;
    match form {
        Isolated => { return base; },
        Final => { return base + 1; },
        Initial => { return if has_init { base + 2 } else { base }; },
        Medial => { return if has_init { base + 3 } else { base + 1 }; },
    }
}

// Returns the mandatory Lam-Alef presentation ligature codepoint if `alef_cp`
// is an Alef variant (`0622`/`0623`/`0625`/`0627`), else `0`.
fn unicode_arabic_lam_alef_cp(alef_cp: u32, form: ArabicForm) -> u32 {
    let iso: u32 = match alef_cp {
        0x0622 => 0xFEF5,
        0x0623 => 0xFEF7,
        0x0625 => 0xFEF9,
        0x0627 => 0xFEFB,
        _ => 0,
    };
    guard iso != 0 else { return 0; }
    if form == ArabicForm.Final || form == ArabicForm.Medial { return iso + 1; }
    return iso;
}
