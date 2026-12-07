// ============================================================================
// tools/ucd_runner.goose — Standalone UCD conformance batch runner
// ============================================================================
//
// WHY
//   Runs official Unicode UCD conformance batches (UAX #9 BiDi, UAX #29
//   GraphemeBreak, and ArabicShaping) against tools/unicode.goose.
//
// WHAT
//   Reads binary test batches written by tools/ucd_conformance.py and outputs
//   binary results for bidi-batch, grapheme-batch, and arabic-batch modes.
//
// WHERE
//   tools/ucd_conformance.py ──exec──▶ build/ucd_runner (this file)
//                                        │ uses tools/unicode.goose
//
// INVARIANTS
//   - Self-contained in tools/; does not pull Anser's SFNT/raster engine.
//
// MONOGRAPH   [M:0.5.2§10b]
// ============================================================================
// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

import std;
import os;
import unicode;
import ucd_helpers;

// Reads a little-endian `u32` at `off` and advances `off` by 4 on success.
//
// Example:
//   buf = [0x01, 0x00, 0x00, 0x00], off = 0 -> returns 1, true, off = 4
fn runner_read_u32_le(buf: const u8[:], off: i64&) -> u32, bool {
    guard off >= 0 && off + 4 <= buf.len else { return 0, false; }
    let v = anser::read_le_u32(buf, off);
    off += 4;
    return v, true;
}

fn runner_bidi_dir(code: u8) -> anser::TextDirection {
    return match code {
        0 => anser::TextDirection.Ltr,
        1 => anser::TextDirection.Rtl,
        _ => anser::TextDirection.Auto,
    };
}

fn runner_arabic_code(j: anser::ArabicJoin) -> u8 {
    if j == anser::ArabicJoin.RightJoining { return 1; }
    if j == anser::ArabicJoin.DualJoining { return 2; }
    if j == anser::ArabicJoin.Transparent { return 3; }
    if j == anser::ArabicJoin.LeftJoining { return 4; }
    return 0;
}

fn run_bidi_batch(in_buf: const u8[:], out: u8[>..]&) -> bool {
    var pos: i64 = 0;
    let n_cases, ok_n = runner_read_u32_le(in_buf, pos);
    guard ok_n else { return false; }
    anser::append_le_u32(out, n_cases);

    var scratch = anser::BidiScratch { .. };
    var cps: u32[>..] = [];
    for _ in n_cases {
        guard pos < in_buf.len else { return false; }
        let dcode = in_buf[pos];
        pos += 1;
        let cnt, ok_cnt = runner_read_u32_le(in_buf, pos);
        guard ok_cnt && (cnt as i64) * 4 <= in_buf.len - pos else { return false; }
        if cps.len > 0 { cps.clear(); }
        for _ in cnt {
            let cp, ok_cp = runner_read_u32_le(in_buf, pos);
            guard ok_cp else { return false; }
            cps.push(cp);
        }
        let dir = runner_bidi_dir(dcode);
        let para_lvl = anser::unicode_bidi_resolve_levels(cps[..], dir, scratch);
        anser::unicode_bidi_reorder_line(
            scratch.levels[..], scratch.orig_types[..], para_lvl, scratch.order,
        );
        out.push(para_lvl);
        anser::append_le_u32(out, scratch.levels.len as! u32);
        for li in scratch.levels.len { out.push(scratch.levels[li]); }
        anser::append_le_u32(out, scratch.order.len as! u32);
        for oi in scratch.order.len { anser::append_le_u32(out, scratch.order[oi]); }
    }
    return true;
}

fn run_grapheme_batch(in_buf: const u8[:], out: u8[>..]&) -> bool {
    var pos: i64 = 0;
    let n_cases, ok_n = runner_read_u32_le(in_buf, pos);
    guard ok_n else { return false; }
    anser::append_le_u32(out, n_cases);

    var breaks: u32[>..] = [];
    for _ in n_cases {
        let blen, ok_l = runner_read_u32_le(in_buf, pos);
        guard ok_l && blen <= in_buf.len - pos else { return false; }
        let s = in_buf[pos..pos + blen];
        pos += blen;
        if breaks.len > 0 { breaks.clear(); }
        breaks.push(0);
        var cur:    i64 = 0;
        var status: u8  = 0;
        var steps:  i64 = 0;
        while cur < s.len {
            let nxt = anser::unicode_next_grapheme(s, cur);
            if nxt <= cur || steps > s.len + 4 {
                status = 1;
                break;
            }
            breaks.push(nxt as! u32);
            cur = nxt;
            steps += 1;
        }
        out.push(status);
        anser::append_le_u32(out, breaks.len as! u32);
        for bi in breaks.len { anser::append_le_u32(out, breaks[bi]); }
    }
    return true;
}

fn run_arabic_batch(in_buf: const u8[:], out: u8[>..]&) -> bool {
    var pos: i64 = 0;
    let cnt, ok_c = runner_read_u32_le(in_buf, pos);
    guard ok_c && (cnt as i64) * 4 <= in_buf.len - pos else { return false; }
    anser::append_le_u32(out, cnt);
    for _ in cnt {
        let cp, ok_cp = runner_read_u32_le(in_buf, pos);
        guard ok_cp else { return false; }
        out.push(runner_arabic_code(anser::unicode_arabic_join_type(cp)));
    }
    return true;
}

fn main() {
    let argv = args();
    guard argv.len >= 4 else {
        write_stderr("usage: ucd_runner <bidi-batch|grapheme-batch|arabic-batch> <in.bin> <out.bin>\n");
        exit(2);
    }
    let mode = argv[1];

    var in_buf:  u8[>..] = [];
    var out_buf: u8[>..] = [];
    guard read_file(argv[2], in_buf) else {
        write_stderr("failed to read input batch\n");
        exit(2);
    }

    var ok = false;
    if mode == "bidi-batch" {
        ok = run_bidi_batch(in_buf[..], out_buf);
    } else if mode == "grapheme-batch" {
        ok = run_grapheme_batch(in_buf[..], out_buf);
    } else if mode == "arabic-batch" {
        ok = run_arabic_batch(in_buf[..], out_buf);
    } else {
        write_stderr("unknown mode\n");
        exit(2);
    }
    guard ok else {
        write_stderr("batch execution failed\n");
        exit(3);
    }
    guard write_file(argv[3], out_buf[..]) else {
        write_stderr("failed to write output batch\n");
        exit(4);
    }
}
