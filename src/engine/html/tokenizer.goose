// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// WHATWG 13.2.5 HTML5 state-machine tokenizer with zero per-token dynamic
// allocations, UTF-8/CRLF normalization, and html5lib-tests JSON emitter.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.html.entities;

enum TokKind {
    Doctype,
    StartTag,
    EndTag,
    Comment,
    ProcessingInstruction,
    Character,
    Eof,
}

enum TokState {
    Data,
    RcData,
    RawText,
    ScriptData,
    Plaintext,
    CdataSection,
}

struct TokAttr {
    name_start: u32 = 0,
    name_len:   u32 = 0,
    val_start:  u32 = 0,
    val_len:    u32 = 0,
}

root struct Tokenizer {
    limits:          SandboxLimits = SandboxLimits { .. },
    err:             AnserError    = AnserError.Ok,
    pos:             i64           = 0,
    state:           TokState      = TokState.Data,
    script_sub:      u8            = 0, // 0=normal, 1=escaped, 2=double-escaped
    allow_cdata:     bool          = false,
    token_count:     u32           = 0,
    kind:            TokKind       = TokKind.Eof,
    self_closing:    bool          = false,
    force_quirks:    bool          = false,
    has_name:        bool          = false,
    has_pub_id:      bool          = false,
    has_sys_id:      bool          = false,
    attr_gen:        u32           = 1,
    attr_hash_built: bool          = false,
    name_buf:        u8[>..]       = [],
    pub_id_buf:      u8[>..]       = [],
    sys_id_buf:      u8[>..]       = [],
    text_buf:        u8[>..]       = [],
    attr_buf:        u8[>..]       = [],
    attrs:           TokAttr[>..]  = [],
    attr_buckets:    u32[>..]      = [],
    attr_bucket_gen: u32[>..]      = [],
    last_start_tag:  u8[>..]       = [],
}

fn init_tokenizer(tok: Tokenizer&, limits: SandboxLimits = SandboxLimits { .. }) {
    tok.limits = limits;
    tok.err = AnserError.Ok;
    tok.pos = 0;
    tok.state = TokState.Data;
    tok.script_sub = 0;
    tok.allow_cdata = false;
    tok.token_count = 0;
    tok.kind = TokKind.Eof;
    tok.self_closing = false;
    tok.force_quirks = false;
    tok.has_name = false;
    tok.has_pub_id = false;
    tok.has_sys_id = false;
    tok.attr_gen = 1;
    tok.attr_hash_built = false;
    if tok.name_buf.len > 0 { tok.name_buf.clear(); }
    if tok.pub_id_buf.len > 0 { tok.pub_id_buf.clear(); }
    if tok.sys_id_buf.len > 0 { tok.sys_id_buf.clear(); }
    if tok.text_buf.len > 0 { tok.text_buf.clear(); }
    if tok.attr_buf.len > 0 { tok.attr_buf.clear(); }
    if tok.attrs.len > 0 { tok.attrs.clear(); }
    if tok.attr_buckets.len > 0 { tok.attr_buckets.clear(); }
    if tok.attr_bucket_gen.len > 0 { tok.attr_bucket_gen.clear(); }
    if tok.last_start_tag.len > 0 { tok.last_start_tag.clear(); }
}

fn set_tokenizer_state(tok: Tokenizer&, state: TokState) {
    tok.state = state;
    tok.script_sub = 0;
}

fn set_last_start_tag(tok: Tokenizer&, name: const u8[:]) {
    if tok.last_start_tag.len > 0 { tok.last_start_tag.clear(); }
    for b in name {
        tok.last_start_tag.push(ascii_lower_byte(b));
    }
}

fn tok_attr_name(tok: const Tokenizer&, idx: i64) -> const u8[:] {
    guard idx >= 0 && idx < tok.attrs.len else { return ""; }
    let a = tok.attrs[idx];
    let s: i64 = a.name_start;
    let e = s + a.name_len;
    guard s >= 0 && e <= tok.attr_buf.len else { return ""; }
    return tok.attr_buf[s..e];
}

fn tok_attr_val(tok: const Tokenizer&, idx: i64) -> const u8[:] {
    guard idx >= 0 && idx < tok.attrs.len else { return ""; }
    let a = tok.attrs[idx];
    let s: i64 = a.val_start;
    let e = s + a.val_len;
    guard s >= 0 && e <= tok.attr_buf.len else { return ""; }
    return tok.attr_buf[s..e];
}

// Finds an already-lowercased attribute name on the current token without DOM allocation.
fn tok_find_attr_val(tok: const Tokenizer&, name: const u8[:]) -> const u8[:], bool {
    for i in tok.attrs.len {
        if tok_attr_name(tok, i) == name {
            return tok_attr_val(tok, i), true;
        }
    }
    return "", false;
}

// Decodes one UTF-8 scalar from `input[pos]` with CRLF/CR -> LF normalization.
// Returns `(codepoint, is_eof)` and advances `pos`.
//
// Example:
//   input = "\r\na", pos = 0 -> returns '\n', false, pos = 2
fn tok_consume_char(input: const u8[:], pos: i64&) -> u32, bool {
    guard pos < input.len else { return 0, true; }
    let b0 = input[pos];
    if b0 < 0x80 {
        pos += 1;
        if b0 == '\r' {
            if pos < input.len && input[pos] == '\n' {
                pos += 1;
            }
            return '\n', false;
        }
        return b0, false;
    }
    let cp, _ = decode_utf8(input, pos);
    return cp, false;
}

fn tok_starts_with_ci(input: const u8[:], pos: i64, lit: const u8[:]) -> bool {
    guard pos >= 0 && pos + lit.len <= input.len else { return false; }
    for i in lit.len {
        if ascii_lower_byte(input[pos + i]) != ascii_lower_byte(lit[i]) {
            return false;
        }
    }
    return true;
}

fn tok_starts_with_exact(input: const u8[:], pos: i64, lit: const u8[:]) -> bool {
    guard pos >= 0 && pos + lit.len <= input.len else { return false; }
    for i in lit.len {
        if input[pos + i] != lit[i] {
            return false;
        }
    }
    return true;
}

fn tok_is_tag_delim(b: u8) -> bool {
    return is_ascii_whitespace(b) || b == '/' || b == '>';
}

fn tok_matches_appropriate_end(tok: const Tokenizer&, input: const u8[:], pos: i64) -> bool {
    guard tok.last_start_tag.len > 0 else { return false; }
    guard pos + 2 + tok.last_start_tag.len < input.len else { return false; }
    guard input[pos] == '<' && input[pos + 1] == '/' else { return false; }
    let tag_start = pos + 2;
    guard tok_starts_with_ci(input, tag_start, tok.last_start_tag[..]) else { return false; }
    return tok_is_tag_delim(input[tag_start + tok.last_start_tag.len]);
}

fn tok_reset_current(tok: Tokenizer&) {
    tok.err = AnserError.Ok;
    tok.self_closing = false;
    tok.force_quirks = false;
    tok.has_name = false;
    tok.has_pub_id = false;
    tok.has_sys_id = false;
    tok.attr_hash_built = false;
    if tok.name_buf.len > 0 { tok.name_buf.clear(); }
    if tok.pub_id_buf.len > 0 { tok.pub_id_buf.clear(); }
    if tok.sys_id_buf.len > 0 { tok.sys_id_buf.clear(); }
    if tok.text_buf.len > 0 { tok.text_buf.clear(); }
    if tok.attr_buf.len > 0 { tok.attr_buf.clear(); }
    if tok.attrs.len > 0 { tok.attrs.clear(); }
}

fn tok_fnv1a(s: const u8[:]) -> u32 {
    var h: u32 = 2166136261;
    for b in s {
        h ^= b;
        h = (h * 16777619) & 0xFFFFFFFF;
    }
    return h;
}

fn tok_attr_hash_rehash(tok: Tokenizer&, new_cap: i64) {
    if tok.attr_buckets.len > 0 { tok.attr_buckets.clear(); }
    if tok.attr_bucket_gen.len > 0 { tok.attr_bucket_gen.clear(); }
    tok.attr_gen += 1;
    if tok.attr_gen == 0 { tok.attr_gen = 1; }
    for _ in new_cap {
        tok.attr_buckets.push(0);
        tok.attr_bucket_gen.push(0);
    }
    let mask = (new_cap - 1) as! u32;
    let gen = tok.attr_gen;
    for i in tok.attrs.len {
        let nm = tok_attr_name(tok, i);
        var slot = tok_fnv1a(nm) & mask;
        while tok.attr_bucket_gen[slot] == gen {
            slot = (slot + 1) & mask;
        }
        tok.attr_buckets[slot] = i as! u32;
        tok.attr_bucket_gen[slot] = gen;
    }
    tok.attr_hash_built = true;
}

fn tok_has_dup_attr(tok: Tokenizer&, name: const u8[:]) -> bool {
    if !tok.attr_hash_built {
        for i in tok.attrs.len {
            if tok_attr_name(tok, i) == name {
                return true;
            }
        }
        return false;
    }
    let mask = (tok.attr_buckets.len - 1) as! u32;
    let gen = tok.attr_gen;
    var slot = tok_fnv1a(name) & mask;
    while tok.attr_bucket_gen[slot] == gen {
        let idx: i64 = tok.attr_buckets[slot];
        if tok_attr_name(tok, idx) == name {
            return true;
        }
        slot = (slot + 1) & mask;
    }
    return false;
}

fn tok_index_new_attr(tok: Tokenizer&, attr_idx: i64) {
    if !tok.attr_hash_built {
        if tok.attrs.len >= 16 {
            let cap = if tok.attr_buckets.len >= 64 { tok.attr_buckets.len } else { 64 };
            tok_attr_hash_rehash(tok, cap);
        }
        return;
    }
    if (tok.attrs.len + 1) * 10 >= tok.attr_buckets.len * 7 {
        tok_attr_hash_rehash(tok, tok.attr_buckets.len * 2);
        return;
    }
    let mask = (tok.attr_buckets.len - 1) as! u32;
    let gen = tok.attr_gen;
    let nm = tok_attr_name(tok, attr_idx);
    var slot = tok_fnv1a(nm) & mask;
    while tok.attr_bucket_gen[slot] == gen {
        slot = (slot + 1) & mask;
    }
    tok.attr_buckets[slot] = attr_idx as! u32;
    tok.attr_bucket_gen[slot] = gen;
}

fn tok_text_over_limit(tok: Tokenizer&, cur_len: i64) -> bool {
    let max_b: i64 = tok.limits.max_text_bytes;
    if cur_len > max_b {
        tok.err = AnserError.TextLimitExceeded;
        return true;
    }
    return false;
}

fn tok_parse_attr_val_quoted(tok: Tokenizer&, input: const u8[:], quote: u8) -> bool {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.attr_buf.len) { return false; }
        let p0 = tok.pos;
        let b = input[p0];
        if b == quote {
            tok.pos = p0 + 1;
            return true;
        }
        if (b >= 0x20 && b < 0x80 && b != '&') || b == '\n' || b == '\t' {
            var p = p0 + 1;
            while p < n {
                let nb = input[p];
                if nb == quote || nb == '&' { break; }
                if !((nb >= 0x20 && nb < 0x80) || nb == '\n' || nb == '\t') { break; }
                p += 1;
            }
            if tok_text_over_limit(tok, tok.attr_buf.len + (p - p0)) { return false; }
            tok.attr_buf.append(input[p0..p]);
            tok.pos = p;
            continue;
        }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { return false; }
        if cp == quote { return true; }
        if cp == '&' {
            if !decode_char_ref(input, tok.pos, true, tok.attr_buf) {
                tok.attr_buf.push('&');
            }
        } else if cp == 0 {
            append_utf8(tok.attr_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.attr_buf, cp);
        }
    }
    return false;
}

fn tok_parse_attr_val_unquoted(tok: Tokenizer&, input: const u8[:]) -> bool, bool {
    // Returns `(ok_not_eof, closed_tag_with_gt)`.
    while true {
        if tok_text_over_limit(tok, tok.attr_buf.len) { return false, false; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { return false, false; }
        if cp == '>' { return true, true; }
        if cp < 0x80 && is_ascii_whitespace(cp as! u8) { return true, false; }
        if cp == '&' {
            if !decode_char_ref(input, tok.pos, true, tok.attr_buf) {
                tok.attr_buf.push('&');
            }
        } else if cp == 0 {
            append_utf8(tok.attr_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.attr_buf, cp);
        }
    }
    return false, false;
}

fn tok_parse_one_attr(tok: Tokenizer&, input: const u8[:], first_cp: u32) -> bool, bool {
    // Returns `(ok_not_eof, closed_tag_with_gt)`.
    let saved_len = tok.attr_buf.len;
    let name_start = saved_len as! u32;

    // Attribute name loop starting with `first_cp`.
    var cp = first_cp;
    var hit_eq = false;
    var hit_gt = false;
    var hit_slash = false;
    while true {
        if tok_text_over_limit(tok, tok.attr_buf.len) { return false, false; }
        if cp == 0 {
            append_utf8(tok.attr_buf, UTF8_REPLACEMENT);
        } else if cp < 0x80 {
            tok.attr_buf.push(ascii_lower_byte(cp as! u8));
        } else {
            append_utf8(tok.attr_buf, cp);
        }
        let nxt, eof = tok_consume_char(input, tok.pos);
        if eof { return false, false; }
        if nxt == '=' {
            hit_eq = true;
            break;
        }
        if nxt == '>' {
            hit_gt = true;
            break;
        }
        if nxt == '/' {
            hit_slash = true;
            break;
        }
        if nxt < 0x80 && is_ascii_whitespace(nxt as! u8) {
            break;
        }
        cp = nxt;
    }
    if tok_text_over_limit(tok, tok.attr_buf.len) { return false, false; }
    let name_len = (tok.attr_buf.len - saved_len) as! u32;

    // After attribute name: skip whitespace to check for `=`.
    let n = input.len;
    if !hit_eq && !hit_gt && !hit_slash {
        while tok.pos < n && is_ascii_whitespace(input[tok.pos]) {
            let _, _ = tok_consume_char(input, tok.pos);
        }
        if tok.pos >= n { return false, false; }
        if input[tok.pos] == '=' {
            tok.pos += 1;
            hit_eq = true;
        }
    }

    let val_start = tok.attr_buf.len as! u32;
    if hit_eq {
        while tok.pos < n && is_ascii_whitespace(input[tok.pos]) {
            let _, _ = tok_consume_char(input, tok.pos);
        }
        if tok.pos >= n { return false, false; }
        let b = input[tok.pos];
        if b == '"' || b == '\'' {
            tok.pos += 1;
            guard tok_parse_attr_val_quoted(tok, input, b) else { return false, false; }
        } else if b == '>' {
            tok.pos += 1;
            hit_gt = true;
        } else {
            let ok, gt = tok_parse_attr_val_unquoted(tok, input);
            guard ok else { return false, false; }
            hit_gt = gt;
        }
    }
    if tok_text_over_limit(tok, tok.attr_buf.len) { return false, false; }
    let val_len = (tok.attr_buf.len - val_start) as! u32;

    if hit_slash {
        // Put `/` back so the outer attribute loop handles self-closing `/>`.
        tok.pos -= 1;
    }

    let ns: i64 = name_start;
    let ne = ns + name_len;
    if tok_has_dup_attr(tok, tok.attr_buf[ns..ne]) {
        // Drop duplicate attribute bytes from tail of `attr_buf`.
        while tok.attr_buf.len > saved_len {
            tok.attr_buf.pop();
        }
    } else {
        let max_a: i64 = tok.limits.max_attrs;
        if tok.attrs.len >= max_a {
            tok.err = AnserError.AttrLimitExceeded;
            return false, false;
        }
        let new_idx = tok.attrs.len;
        tok.attrs.push(TokAttr {
            name_start: name_start,
            name_len:   name_len,
            val_start:  val_start,
            val_len:    val_len,
        });
        tok_index_new_attr(tok, new_idx);
    }
    return true, hit_gt;
}

fn tok_parse_tag(tok: Tokenizer&, input: const u8[:], is_end: bool) -> TokKind {
    // Parse tag name (first byte is already verified ASCII alpha).
    var hit_ws = false;
    var hit_slash = false;
    while true {
        if tok_text_over_limit(tok, tok.name_buf.len) { return TokKind.Eof; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { return TokKind.Eof; }
        if cp == '>' {
            break;
        }
        if cp == '/' {
            hit_slash = true;
            break;
        }
        if cp < 0x80 && is_ascii_whitespace(cp as! u8) {
            hit_ws = true;
            break;
        }
        if cp == 0 {
            append_utf8(tok.name_buf, UTF8_REPLACEMENT);
        } else if cp < 0x80 {
            tok.name_buf.push(ascii_lower_byte(cp as! u8));
        } else {
            append_utf8(tok.name_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.name_buf.len) { return TokKind.Eof; }

    if hit_slash {
        tok.pos -= 1;
    }
    if hit_ws || hit_slash {
        var parsed_attrs: i64 = 0;
        let max_parsed: i64 = tok.limits.max_attrs + 4096;
        while true {
            let cp, eof = tok_consume_char(input, tok.pos);
            if eof { return TokKind.Eof; }
            if cp < 0x80 && is_ascii_whitespace(cp as! u8) {
                continue;
            }
            if cp == '>' {
                break;
            }
            if cp == '/' {
                if tok.pos < input.len && input[tok.pos] == '>' {
                    tok.pos += 1;
                    tok.self_closing = true;
                    break;
                }
                continue;
            }
            if parsed_attrs >= max_parsed {
                tok.err = AnserError.AttrLimitExceeded;
                return TokKind.Eof;
            }
            parsed_attrs += 1;
            let ok, gt = tok_parse_one_attr(tok, input, cp);
            if !ok { return TokKind.Eof; }
            if gt { break; }
        }
    }

    if is_end {
        tok.self_closing = false;
        if tok.attrs.len > 0 { tok.attrs.clear(); }
        if tok.attr_buf.len > 0 { tok.attr_buf.clear(); }
        return TokKind.EndTag;
    }

    set_last_start_tag(tok, tok.name_buf[..]);
    return TokKind.StartTag;
}

fn tok_parse_bogus_comment(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    while true {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof || cp == '>' { break; }
        if cp == 0 {
            append_utf8(tok.text_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.text_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    return TokKind.Comment;
}

// Reads a processing instruction after `<?` (HTML §13.2.5.72–76).
// Invalid or reserved targets reconsume the initial '?' as a bogus comment.
fn tok_parse_processing_instruction(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    let start = tok.pos + 1;
    guard start < input.len else { tok.pos = start; return TokKind.Eof; }
    guard is_ascii_alpha(input[start]) || input[start] == '_' else {
        return tok_parse_bogus_comment(tok, input);
    }

    var end = start + 1;
    while end < input.len {
        let b = input[end];
        if !is_ascii_alnum(b) && b != '-' && b != '_' { break; }
        end += 1;
    }
    guard end < input.len else { tok.pos = end; return TokKind.Eof; }
    let target = input[start..end];
    let delimiter = input[end];
    guard (is_ascii_whitespace(delimiter) || delimiter == '?' || delimiter == '>')
        && !ascii_eq_ignore_case(target, "xml") && !ascii_eq_ignore_case(target, "xml-stylesheet") else {
        return tok_parse_bogus_comment(tok, input);
    }
    guard !tok_text_over_limit(tok, target.len) else { return TokKind.Eof; }
    tok.name_buf.append(target);

    tok.pos = end;
    tok_skip_ws(input, tok.pos);
    while tok.pos < input.len {
        let cp, _ = tok_consume_char(input, tok.pos);
        if cp == '>' { return TokKind.ProcessingInstruction; }
        if cp == '?' && tok.pos < input.len && input[tok.pos] == '>' {
            tok.pos += 1;
            return TokKind.ProcessingInstruction;
        }
        append_utf8(tok.text_buf, cp);
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    }
    return TokKind.Eof;
}

fn tok_parse_comment(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    // Handle abrupt closing `<!-->` and `<!--->`.
    if tok.pos < input.len && input[tok.pos] == '>' {
        tok.pos += 1;
        return TokKind.Comment;
    }
    if tok.pos + 1 < input.len && input[tok.pos] == '-' && input[tok.pos + 1] == '>' {
        tok.pos += 2;
        return TokKind.Comment;
    }
    var dashes: i64 = 0;
    var bang = false;
    while true {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof {
            break;
        }
        if bang {
            if cp == '>' { break; }
            tok.text_buf.append("--!");
            bang = false;
            dashes = 0;
            if cp == '-' {
                dashes = 1;
            } else if cp == 0 {
                append_utf8(tok.text_buf, UTF8_REPLACEMENT);
            } else {
                append_utf8(tok.text_buf, cp);
            }
            continue;
        }
        if dashes >= 2 {
            if cp == '>' { break; }
            if cp == '!' {
                bang = true;
                continue;
            }
            if cp == '-' {
                tok.text_buf.push('-');
                continue;
            }
            tok.text_buf.append("--");
            dashes = 0;
            if cp == 0 {
                append_utf8(tok.text_buf, UTF8_REPLACEMENT);
            } else {
                append_utf8(tok.text_buf, cp);
            }
            continue;
        }
        if cp == '-' {
            dashes += 1;
        } else {
            if dashes == 1 {
                tok.text_buf.push('-');
                dashes = 0;
            }
            if cp == 0 {
                append_utf8(tok.text_buf, UTF8_REPLACEMENT);
            } else {
                append_utf8(tok.text_buf, cp);
            }
        }
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    return TokKind.Comment;
}

fn tok_skip_to_gt(input: const u8[:], pos: i64&) {
    let n = input.len;
    while pos < n {
        let cp, eof = tok_consume_char(input, pos);
        if eof || cp == '>' { return; }
    }
}

fn tok_read_doctype_quoted(
    input:     const u8[:],
    pos:       i64&,
    quote:     u8,
    max_bytes: i64,
    out:       u8[>..]&,
) -> bool, bool, bool {
    // Returns `(ok_closed_quote, hit_gt_or_eof, over_limit)`.
    while true {
        if out.len > max_bytes { return false, true, true; }
        let cp, eof = tok_consume_char(input, pos);
        if eof { return false, true, false; }
        if cp == quote { return true, false, false; }
        if cp == '>' { return false, true, false; }
        if cp == 0 {
            append_utf8(out, UTF8_REPLACEMENT);
        } else {
            append_utf8(out, cp);
        }
    }
    return false, true, false;
}

fn tok_skip_ws(input: const u8[:], pos: i64&) {
    let n = input.len;
    while pos < n && is_ascii_whitespace(input[pos]) {
        let _, _ = tok_consume_char(input, pos);
    }
}

fn tok_parse_doctype_ids(tok: Tokenizer&, input: const u8[:]) {
    let max_b: i64 = tok.limits.max_text_bytes;
    if tok_starts_with_ci(input, tok.pos, "public") {
        tok.pos += 6;
        tok_skip_ws(input, tok.pos);
        if tok.pos >= input.len || (input[tok.pos] != '"' && input[tok.pos] != '\'') {
            tok.force_quirks = true;
            tok_skip_to_gt(input, tok.pos);
            return;
        }
        let q1 = input[tok.pos];
        tok.pos += 1;
        tok.has_pub_id = true;
        let ok1, ended1, over1 = tok_read_doctype_quoted(input, tok.pos, q1, max_b, tok.pub_id_buf);
        if over1 {
            tok.err = AnserError.TextLimitExceeded;
            return;
        }
        if !ok1 {
            tok.force_quirks = true;
            if !ended1 { tok_skip_to_gt(input, tok.pos); }
            return;
        }
        tok_skip_ws(input, tok.pos);
        if tok.pos >= input.len {
            tok.force_quirks = true;
            return;
        }
        if input[tok.pos] == '>' {
            tok.pos += 1;
            return;
        }
        if input[tok.pos] != '"' && input[tok.pos] != '\'' {
            tok.force_quirks = true;
            tok_skip_to_gt(input, tok.pos);
            return;
        }
        let q2 = input[tok.pos];
        tok.pos += 1;
        tok.has_sys_id = true;
        let ok2, ended2, over2 = tok_read_doctype_quoted(input, tok.pos, q2, max_b, tok.sys_id_buf);
        if over2 {
            tok.err = AnserError.TextLimitExceeded;
            return;
        }
        if !ok2 {
            tok.force_quirks = true;
            if !ended2 { tok_skip_to_gt(input, tok.pos); }
            return;
        }
        tok_skip_ws(input, tok.pos);
        if tok.pos >= input.len {
            tok.force_quirks = true;
            return;
        }
        if input[tok.pos] == '>' {
            tok.pos += 1;
            return;
        }
        tok_skip_to_gt(input, tok.pos);
        return;
    }
    if tok_starts_with_ci(input, tok.pos, "system") {
        tok.pos += 6;
        tok_skip_ws(input, tok.pos);
        if tok.pos >= input.len || (input[tok.pos] != '"' && input[tok.pos] != '\'') {
            tok.force_quirks = true;
            tok_skip_to_gt(input, tok.pos);
            return;
        }
        let q = input[tok.pos];
        tok.pos += 1;
        tok.has_sys_id = true;
        let ok, ended, over = tok_read_doctype_quoted(input, tok.pos, q, max_b, tok.sys_id_buf);
        if over {
            tok.err = AnserError.TextLimitExceeded;
            return;
        }
        if !ok {
            tok.force_quirks = true;
            if !ended { tok_skip_to_gt(input, tok.pos); }
            return;
        }
        tok_skip_ws(input, tok.pos);
        if tok.pos >= input.len {
            tok.force_quirks = true;
            return;
        }
        if input[tok.pos] == '>' {
            tok.pos += 1;
            return;
        }
        tok_skip_to_gt(input, tok.pos);
        return;
    }
    tok.force_quirks = true;
    tok_skip_to_gt(input, tok.pos);
}

fn tok_parse_doctype(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    tok_skip_ws(input, tok.pos);
    if tok.pos >= input.len {
        tok.force_quirks = true;
        return TokKind.Doctype;
    }
    if input[tok.pos] == '>' {
        tok.pos += 1;
        tok.force_quirks = true;
        return TokKind.Doctype;
    }
    tok.has_name = true;
    while true {
        if tok_text_over_limit(tok, tok.name_buf.len) { return TokKind.Eof; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof {
            tok.force_quirks = true;
            return TokKind.Doctype;
        }
        if cp == '>' {
            return TokKind.Doctype;
        }
        if cp < 0x80 && is_ascii_whitespace(cp as! u8) {
            break;
        }
        if cp == 0 {
            append_utf8(tok.name_buf, UTF8_REPLACEMENT);
        } else if cp < 0x80 {
            tok.name_buf.push(ascii_lower_byte(cp as! u8));
        } else {
            append_utf8(tok.name_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.name_buf.len) { return TokKind.Eof; }
    tok_skip_ws(input, tok.pos);
    if tok.pos >= input.len {
        tok.force_quirks = true;
        return TokKind.Doctype;
    }
    if input[tok.pos] == '>' {
        tok.pos += 1;
        return TokKind.Doctype;
    }
    tok_parse_doctype_ids(tok, input);
    return TokKind.Doctype;
}

fn tok_scan_raw_or_rcdata(tok: Tokenizer&, input: const u8[:], is_rcdata: bool) -> TokKind {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
        if tok_matches_appropriate_end(tok, input, tok.pos) {
            if tok.text_buf.len > 0 {
                return TokKind.Character;
            }
            tok.state = TokState.Data;
            tok.pos += 2;
            return tok_parse_tag(tok, input, true);
        }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { break; }
        if is_rcdata && cp == '&' {
            if !decode_char_ref(input, tok.pos, false, tok.text_buf) {
                tok.text_buf.push('&');
            }
        } else if cp == 0 {
            append_utf8(tok.text_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.text_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    if tok.text_buf.len > 0 {
        return TokKind.Character;
    }
    return TokKind.Eof;
}

fn tok_scan_script_data(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
        if tok.script_sub != 2 && tok_matches_appropriate_end(tok, input, tok.pos) {
            if tok.text_buf.len > 0 {
                return TokKind.Character;
            }
            tok.state = TokState.Data;
            tok.script_sub = 0;
            tok.pos += 2;
            return tok_parse_tag(tok, input, true);
        }
        if tok.script_sub == 0 && tok_starts_with_exact(input, tok.pos, "<!--") {
            tok.text_buf.append("<!--");
            tok.pos += 4;
            // WHATWG 13.2.5.19-22: `<!--` enters EscapedDashDash directly, so
            // `<!-->`, `<!--->`, `<!---->` exit escaped state immediately.
            while tok.pos < n && input[tok.pos] == '-' {
                if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
                tok.text_buf.push('-');
                tok.pos += 1;
            }
            if tok.pos < n && input[tok.pos] == '>' {
                tok.text_buf.push('>');
                tok.pos += 1;
            } else {
                tok.script_sub = 1;
            }
            continue;
        }
        if tok.script_sub != 0 && tok_starts_with_exact(input, tok.pos, "-->") {
            tok.text_buf.append("-->");
            tok.pos += 3;
            tok.script_sub = 0;
            continue;
        }
        if tok.script_sub == 1 && tok.pos + 7 < n
            && tok_starts_with_ci(input, tok.pos, "<script")
            && tok_is_tag_delim(input[tok.pos + 7])
        {
            tok.text_buf.append(input[tok.pos..tok.pos + 7]);
            tok.pos += 7;
            tok.script_sub = 2;
            continue;
        }
        if tok.script_sub == 2 && tok.pos + 8 < n
            && tok_starts_with_ci(input, tok.pos, "</script")
            && tok_is_tag_delim(input[tok.pos + 8])
        {
            tok.text_buf.append(input[tok.pos..tok.pos + 8]);
            tok.pos += 8;
            tok.script_sub = 1;
            continue;
        }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { break; }
        if cp == 0 {
            append_utf8(tok.text_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.text_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    if tok.text_buf.len > 0 {
        return TokKind.Character;
    }
    return TokKind.Eof;
}

fn tok_scan_cdata(tok: Tokenizer&, input: const u8[:]) -> TokKind, bool {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof, true; }
        if tok_starts_with_exact(input, tok.pos, "]]>") {
            tok.pos += 3;
            tok.state = TokState.Data;
            if tok.text_buf.len > 0 {
                return TokKind.Character, true;
            }
            return TokKind.Eof, false;
        }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { break; }
        append_utf8(tok.text_buf, cp);
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof, true; }
    if tok.text_buf.len > 0 {
        return TokKind.Character, true;
    }
    return TokKind.Eof, true;
}

fn tok_scan_plaintext(tok: Tokenizer&, input: const u8[:]) -> TokKind {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { break; }
        if cp == 0 {
            append_utf8(tok.text_buf, UTF8_REPLACEMENT);
        } else {
            append_utf8(tok.text_buf, cp);
        }
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof; }
    if tok.text_buf.len > 0 {
        return TokKind.Character;
    }
    return TokKind.Eof;
}

fn tok_handle_lt_in_data(tok: Tokenizer&, input: const u8[:]) -> TokKind, u8 {
    // Status: 0 = continue accumulating data, 1 = token produced, 2 = state switched (retry loop).
    let next_pos = tok.pos + 1;
    if next_pos >= input.len {
        tok.pos += 1;
        tok.text_buf.push('<');
        return TokKind.Character, 1;
    }
    let b1 = input[next_pos];
    if is_ascii_alpha(b1) {
        if tok.text_buf.len > 0 { return TokKind.Character, 1; }
        tok.pos += 1;
        return tok_parse_tag(tok, input, false), 1;
    }
    if b1 == '/' {
        if next_pos + 1 >= input.len {
            tok.pos += 2;
            tok.text_buf.append("</");
            return TokKind.Character, 1;
        }
        let b2 = input[next_pos + 1];
        if b2 == '>' {
            // Empty end tag `</>` is silently ignored in WHATWG 13.2.5.7.
            tok.pos += 3;
            return TokKind.Character, 0;
        }
        if tok.text_buf.len > 0 { return TokKind.Character, 1; }
        tok.pos += 2;
        if is_ascii_alpha(b2) {
            return tok_parse_tag(tok, input, true), 1;
        }
        return tok_parse_bogus_comment(tok, input), 1;
    }
    if b1 == '!' {
        if tok.text_buf.len > 0 { return TokKind.Character, 1; }
        tok.pos += 2;
        if tok_starts_with_exact(input, tok.pos, "--") {
            tok.pos += 2;
            return tok_parse_comment(tok, input), 1;
        }
        if tok_starts_with_ci(input, tok.pos, "doctype") {
            tok.pos += 7;
            return tok_parse_doctype(tok, input), 1;
        }
        if tok.allow_cdata && tok_starts_with_exact(input, tok.pos, "[CDATA[") {
            tok.pos += 7;
            tok.state = TokState.CdataSection;
            return TokKind.Eof, 2;
        }
        return tok_parse_bogus_comment(tok, input), 1;
    }
    if b1 == '?' {
        if tok.text_buf.len > 0 { return TokKind.Character, 1; }
        tok.pos += 1;
        return tok_parse_processing_instruction(tok, input), 1;
    }
    tok.pos += 1;
    tok.text_buf.push('<');
    return TokKind.Character, 0;
}

fn tok_scan_data(tok: Tokenizer&, input: const u8[:]) -> TokKind, bool {
    let n = input.len;
    while tok.pos < n {
        if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof, true; }
        let p0 = tok.pos;
        let b = input[p0];
        if b == '<' {
            let k, st = tok_handle_lt_in_data(tok, input);
            if st == 1 { return k, true; }
            if st == 2 { return TokKind.Eof, false; }
            continue;
        }
        if b == '&' {
            tok.pos = p0 + 1;
            if !decode_char_ref(input, tok.pos, false, tok.text_buf) {
                tok.text_buf.push('&');
            }
            continue;
        }
        if (b >= 0x20 && b < 0x80) || b == '\n' || b == '\t' {
            var p = p0 + 1;
            while p < n {
                let nb = input[p];
                if nb == '<' || nb == '&' { break; }
                if !((nb >= 0x20 && nb < 0x80) || nb == '\n' || nb == '\t') { break; }
                p += 1;
            }
            if tok_text_over_limit(tok, tok.text_buf.len + (p - p0)) { return TokKind.Eof, true; }
            tok.text_buf.append(input[p0..p]);
            tok.pos = p;
            continue;
        }
        let cp, eof = tok_consume_char(input, tok.pos);
        if eof { break; }
        append_utf8(tok.text_buf, cp);
    }
    if tok_text_over_limit(tok, tok.text_buf.len) { return TokKind.Eof, true; }
    if tok.text_buf.len > 0 {
        return TokKind.Character, true;
    }
    return TokKind.Eof, true;
}

// Advances the tokenizer by one token, storing its payload in `tok`'s scratch
// buffers with zero per-token heap allocations.
fn next_token(tok: Tokenizer&, input: const u8[:]) -> TokKind, AnserError {
    tok_reset_current(tok);
    var k = TokKind.Eof;
    while true {
        var ready = true;
        match tok.state {
            Data => {
                let dk, dr = tok_scan_data(tok, input);
                k = dk;
                ready = dr;
            },
            RcData => { k = tok_scan_raw_or_rcdata(tok, input, true); },
            RawText => { k = tok_scan_raw_or_rcdata(tok, input, false); },
            ScriptData => { k = tok_scan_script_data(tok, input); },
            Plaintext => { k = tok_scan_plaintext(tok, input); },
            CdataSection => {
                let ck, cr = tok_scan_cdata(tok, input);
                k = ck;
                ready = cr;
            },
        }
        if tok.err != AnserError.Ok {
            return TokKind.Eof, tok.err;
        }
        if ready {
            break;
        }
    }
    tok.kind = k;
    if k != TokKind.Eof {
        guard tok.token_count < tok.limits.max_tokens else {
            return TokKind.Eof, AnserError.TokenLimitExceeded;
        }
        tok.token_count += 1;
    }
    return k, AnserError.Ok;
}

fn json_append_hex_nibble(out: u8[>..]&, nib: u8) {
    let hex: const u8[:] = "0123456789abcdef";
    out.push(hex[nib & 0x0F]);
}

fn json_append_escaped(out: u8[>..]&, s: const u8[:]) {
    out.push('"');
    for b in s {
        if b == '"' {
            out.append("\\\"");
        } else if b == '\\' {
            out.append("\\\\");
        } else if b == '\n' {
            out.append("\\n");
        } else if b == '\r' {
            out.append("\\r");
        } else if b == '\t' {
            out.append("\\t");
        } else if b < 0x20 {
            out.append("\\u00");
            json_append_hex_nibble(out, b >> 4);
            json_append_hex_nibble(out, b);
        } else {
            out.push(b);
        }
    }
    out.push('"');
}

// Emits tokenized output as a JSON array matching `html5lib-tests` tokenizer format.
fn format_html5lib_tokens(
    input:          const u8[:],
    initial_state:  TokState,
    last_start_tag: const u8[:],
    out:            u8[>..]&,
    limits:         SandboxLimits = SandboxLimits { .. },
) -> AnserError {
    var tok = Tokenizer { .. };
    init_tokenizer(tok, limits);
    set_tokenizer_state(tok, initial_state);
    if last_start_tag.len > 0 {
        set_last_start_tag(tok, last_start_tag);
    }

    out.push('[');
    var emitted:       i64     = 0;
    var pending_chars: u8[>..] = [];
    let max_text: i64 = limits.max_text_bytes;

    while true {
        let k, err = next_token(tok, input);
        guard err == AnserError.Ok else { return err; }
        if k == TokKind.Character {
            guard pending_chars.len + tok.text_buf.len <= max_text else {
                return AnserError.TextLimitExceeded;
            }
            pending_chars.append(tok.text_buf[..]);
            continue;
        }
        if pending_chars.len > 0 {
            if emitted > 0 { out.push(','); }
            out.append("[\"Character\",");
            json_append_escaped(out, pending_chars[..]);
            out.push(']');
            pending_chars.clear();
            emitted += 1;
        }
        if k == TokKind.Eof {
            break;
        }
        if emitted > 0 { out.push(','); }
        match k {
            Doctype => {
                out.append("[\"DOCTYPE\",");
                if tok.has_name {
                    json_append_escaped(out, tok.name_buf[..]);
                } else {
                    out.append("null");
                }
                out.push(',');
                if tok.has_pub_id {
                    json_append_escaped(out, tok.pub_id_buf[..]);
                } else {
                    out.append("null");
                }
                out.push(',');
                if tok.has_sys_id {
                    json_append_escaped(out, tok.sys_id_buf[..]);
                } else {
                    out.append("null");
                }
                out.push(',');
                if tok.force_quirks {
                    out.append("false]");
                } else {
                    out.append("true]");
                }
            },
            StartTag => {
                out.append("[\"StartTag\",");
                json_append_escaped(out, tok.name_buf[..]);
                out.append(",{");
                for i in tok.attrs.len {
                    if i > 0 { out.push(','); }
                    json_append_escaped(out, tok_attr_name(tok, i));
                    out.push(':');
                    json_append_escaped(out, tok_attr_val(tok, i));
                }
                out.push('}');
                if tok.self_closing {
                    out.append(",true");
                }
                out.push(']');
            },
            EndTag => {
                out.append("[\"EndTag\",");
                json_append_escaped(out, tok.name_buf[..]);
                out.push(']');
            },
            Comment => {
                out.append("[\"Comment\",");
                json_append_escaped(out, tok.text_buf[..]);
                out.push(']');
            },
            ProcessingInstruction => {
                out.append("[\"ProcessingInstruction\",");
                json_append_escaped(out, tok.name_buf[..]);
                out.push(',');
                json_append_escaped(out, tok.text_buf[..]);
                out.push(']');
            },
            _ => {},
        }
        emitted += 1;
    }
    out.push(']');
    return AnserError.Ok;
}
