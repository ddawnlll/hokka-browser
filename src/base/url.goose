// ============================================================================
// src/base/url.goose — RFC 3986 URL parsing and relative link resolution
// ============================================================================
//
// WHY
//   Navigating real documents requires resolving relative <a href>, <link href>,
//   and <script src> URLs against the active document's base URL [M:M2].
//
// WHAT
//   Resolves absolute URLs, scheme-relative URLs (//host/path), root-relative
//   paths (/a/b), directory-relative paths (../c.html), query-only (?q=1),
//   and fragment-only (#sec) references into eng.out_buf with dot-segment
//   normalization.
//
// WHERE
//   core/hokka.goose ──calls──▶ url_resolve() (this file)
//                                │ writes resolved UTF-8 URL to eng.out_buf
//
// INVARIANTS
//   - Never allocates outside eng.out_buf; safe on empty or malformed inputs.
//   - Normalizes `/./` and `/../` segments so paths cannot escape root.
//
// MONOGRAPH   [M:M2] [M:Y1] [M:0.5.2§12.1]
// ============================================================================

import engine.document.types;
import engine.dom.tree;

// Finds the index of "://" in `s`, or -1 if absent.
fn find_scheme_sep(s: const u8[:]) -> i64 {
    if s.len < 4 { return -1; }
    for i in 0..(s.len - 2) {
        if s[i] == 58 && s[i + 1] == 47 && s[i + 2] == 47 {
            return i;
        }
        // Scheme characters: alpha, digit, '+', '-', '.'.
        let c = s[i];
        let ok = (c >= 97 && c <= 122) || (c >= 65 && c <= 90) ||
                 (c >= 48 && c <= 57) || c == 43 || c == 45 || c == 46;
        if !ok { return -1; }
    }
    -1
}

// Finds the start of the path component after "scheme://authority", or `s.len`.
fn find_path_start(s: const u8[:], scheme_end: i64) -> i64 {
    var i = scheme_end + 3;
    // file:///path has empty authority, path starts at the third '/'.
    if scheme_end == 4 && ascii_ieq(s[0..4], "file") {
        return i;
    }
    while i < s.len && s[i] != 47 && s[i] != 63 && s[i] != 35 {
        i += 1;
    }
    i
}

// Normalizes dot segments ('.' and '..') in a '/'-delimited path into `out`.
fn normalize_path(path: const u8[:], out: u8[>..]&) {
    // Store segment (start, end) indices in two parallel arrays.
    var seg_s: i64[>..] = [];
    var seg_e: i64[>..] = [];
    var i: i64 = 0;
    let trailing_slash = path.len > 0 && path[path.len - 1] == 47;

    while i < path.len {
        while i < path.len && path[i] == 47 { i += 1; }
        let s = i;
        while i < path.len && path[i] != 47 { i += 1; }
        if i == s { break; }
        let seg = path[s..i];
        if seg.len == 1 && seg[0] == 46 {
            continue;
        } else if seg.len == 2 && seg[0] == 46 && seg[1] == 46 {
            if seg_s.len > 0 {
                seg_s.pop();
                seg_e.pop();
            }
        } else {
            seg_s.push(s);
            seg_e.push(i);
        }
    }

    if seg_s.len == 0 {
        out.push(47);
        return;
    }
    for k in seg_s.len {
        out.push(47);
        out.append(path[seg_s[k]..seg_e[k]]);
    }
    if trailing_slash {
        out.push(47);
    }
}

// Resolves `rel` against `base` and writes the resulting URL into `eng.out_buf` [M:M2].
fn url_resolve(eng: Engine&, base_raw: const u8[:], rel_raw: const u8[:]) {
    eng.out_buf.clear();
    // Trim leading/trailing whitespace.
    var rs: i64 = 0; var re = rel_raw.len;
    while rs < re && is_space(rel_raw[rs]) { rs += 1; }
    while re > rs && is_space(rel_raw[re - 1]) { re -= 1; }
    let rel = rel_raw[rs..re];

    if rel.len == 0 {
        eng.out_buf.append(base_raw);
        return;
    }

    // 1. Absolute URL with explicit scheme (e.g. https://..., file://..., javascript:...).
    if find_scheme_sep(rel) > 0 {
        eng.out_buf.append(rel);
        return;
    }
    // Non-hierarchical schemes like "mailto:" or "javascript:".
    for k in rel.len {
        let c = rel[k];
        if c == 58 { // ':'
            if k > 0 { eng.out_buf.append(rel); return; }
            break;
        }
        if c == 47 || c == 63 || c == 35 { break; }
    }

    let bscheme = find_scheme_sep(base_raw);
    if bscheme <= 0 {
        eng.out_buf.append(rel);
        return;
    }

    // 2. Scheme-relative URL: "//host/path"
    if rel.len >= 2 && rel[0] == 47 && rel[1] == 47 {
        eng.out_buf.append(base_raw[0..bscheme]);
        eng.out_buf.push(58);
        eng.out_buf.append(rel);
        return;
    }

    // 3. Fragment-only: "#section"
    if rel[0] == 35 {
        var bcut = base_raw.len;
        for k in base_raw.len { if base_raw[k] == 35 { bcut = k; break; } }
        eng.out_buf.append(base_raw[0..bcut]);
        eng.out_buf.append(rel);
        return;
    }

    let pstart = find_path_start(base_raw, bscheme);
    // Emit "scheme://authority".
    eng.out_buf.append(base_raw[0..pstart]);

    // Split `rel` into path part and optional ?query/#fragment suffix.
    var rel_split = rel.len;
    for k in rel.len {
        if rel[k] == 63 || rel[k] == 35 { rel_split = k; break; }
    }
    let rel_path = rel[0..rel_split];
    let rel_tail = rel[rel_split..rel.len];

    var combined: u8[>..] = [];
    if rel_path.len == 0 {
        // Query-only "?a=1": keep base path up to '?' or '#'.
        var pend = pstart;
        while pend < base_raw.len && base_raw[pend] != 63 && base_raw[pend] != 35 { pend += 1; }
        combined.append(base_raw[pstart..pend]);
    } else if rel_path[0] == 47 {
        // Root-relative "/wiki/Taoism".
        combined.append(rel_path);
    } else {
        // Directory-relative: take base path up to last '/'.
        var pend = pstart;
        while pend < base_raw.len && base_raw[pend] != 63 && base_raw[pend] != 35 { pend += 1; }
        var last_slash = pend;
        while last_slash > pstart && base_raw[last_slash - 1] != 47 { last_slash -= 1; }
        combined.append(base_raw[pstart..last_slash]);
        if combined.len == 0 || combined[combined.len - 1] != 47 {
            combined.push(47);
        }
        combined.append(rel_path);
    }

    normalize_path(combined[..], eng.out_buf);
    eng.out_buf.append(rel_tail);
}
