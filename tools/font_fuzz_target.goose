// ============================================================================
// tools/font_fuzz_target.goose — Hostile fuzz target for Hokka shaper & UCD
// ============================================================================
//
// WHY
//   Exercises Hokka's actual C font decoder/shaper boundary (core/shaper.c via
//   tools/font_fuzz_shim.c) and Unicode BiDi/grapheme/Arabic routines with
//   mutated SFNT/WOFF1/WOFF2/UTF-8 payloads.
//
// WHAT
//   Reads packed fuzz batches from tools/fuzz_font.py and dispatches font byte
//   payloads (kind 0..2) to hokka_fuzz_font_bytes and text payloads (kind 3)
//   to both fuzz_unicode_pipeline and hokka_measure_text_px / hokka_fuzz_paint_text.
//
// WHERE
//   tools/fuzz_font.py ──exec──▶ build/font_fuzz_target (this file)
//                                  ├──extern fn──▶ tools/font_fuzz_shim.c ──▶ core/shaper.c
//                                  └──calls──────▶ tools/unicode.goose
//
// INVARIANTS
//   - All extern fns are strictly leaf C functions [M:Y8].
//   - Empty slices are guarded before indexing payload[0].
//
// MONOGRAPH   [M:Y8] [M:0.5.2§10b]
// ============================================================================
// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

import std;
import os;
import unicode;
import ucd_helpers;

extern fn hokka_measure_text_px(
    first: const u8&, len: i64, font_size: f32,
    font_weight: u32, is_mono: u8, is_italic: u8,
    ff_first: const u8&, ff_len: i64,
) -> f32;

extern fn hokka_fuzz_font_bytes(data: const u8&, len: i64);

extern fn hokka_fuzz_paint_text(
    utf8: const u8&, len: i64, font_size: f32,
    font_weight: u32, is_mono: u8, is_italic: u8,
    ff: const u8&, ff_len: i64,
);

// Reads a little-endian `u32` at `pos` and advances `pos` by 4 on success.
fn fuzz_read_u32(buf: const u8[:], pos: i64&) -> u32, bool {
    guard pos >= 0 && pos + 4 <= buf.len else { return 0, false; }
    let v = anser::read_le_u32(buf, pos);
    pos += 4;
    return v, true;
}

// Feeds hostile SFNT/WOFF1/WOFF2 container bytes into Hokka's platform font decoder.
fn fuzz_hokka_font_pipeline(data: const u8[:]) {
    guard data.len > 0 else { return; }
    hokka_fuzz_font_bytes(data[0], data.len);
}

// Exercises Hokka's HarfBuzz+FreeType / CoreText text measurement and painting boundary.
fn fuzz_hokka_shaper_pipeline(data: const u8[:]) {
    guard data.len > 0 else { return; }
    let b0 = data[0];
    let weight: u32 = if (b0 & 1) != 0 { 700 } else { 400 };
    let is_mono: u8 = if (b0 & 2) != 0 { 1 } else { 0 };
    let is_italic: u8 = if (b0 & 4) != 0 { 1 } else { 0 };
    let size: f32 = 12.0 + (b0 & 31);
    let ff = if (b0 & 8) != 0 { "serif" } else { "sans-serif" };

    let _ = hokka_measure_text_px(
        data[0], data.len, size, weight, is_mono, is_italic, ff[0], ff.len,
    );
    hokka_fuzz_paint_text(
        data[0], data.len, size, weight, is_mono, is_italic, ff[0], ff.len,
    );
}

// Exercises pure-Goose UAX #29 grapheme, UAX #9 BiDi, and ArabicShaping on hostile UTF-8.
fn fuzz_unicode_pipeline(
    data:       const u8[:],
    bidi:       anser::BidiScratch&,
    arab_forms: u8[>..]&,
    cps:        u32[>..]&,
) {
    var cur:   i64 = 0;
    var steps: i64 = 0;
    while cur < data.len {
        let nxt = anser::unicode_next_grapheme(data, cur);
        if nxt <= cur || steps > data.len + 4 { break; }
        cur = nxt;
        steps += 1;
    }

    if cps.len > 0 { cps.clear(); }
    var dpos: i64 = 0;
    while dpos < data.len {
        let cp, _ = anser::decode_utf8(data, dpos);
        cps.push(cp);
    }
    let _ = anser::unicode_bidi_has_rtl(data);
    let _ = anser::unicode_bidi_detect_base_dir(cps[..]);
    let lvl = anser::unicode_bidi_resolve_levels(cps[..], anser::TextDirection.Auto, bidi);
    anser::unicode_bidi_reorder_line(
        bidi.levels[..], bidi.orig_types[..], lvl, bidi.order,
    );
    anser::unicode_arabic_compute_forms(cps[..], arab_forms);
    for i in cps.len {
        let cp = cps[i];
        let _ = anser::unicode_bidi_mirror(cp);
        if i + 1 < cps.len {
            let _ = anser::unicode_can_break_between(cp, cps[i + 1]);
        }
    }
}

fn main() {
    let argv = args();
    guard argv.len >= 2 else {
        write_stderr("usage: font_fuzz_target <batch.bin>\n");
        exit(2);
    }
    var batch: u8[>..] = [];
    guard read_file(argv[1], batch) else {
        write_stderr("failed to read batch\n");
        exit(2);
    }

    var pos: i64 = 0;
    let count, ok_c = fuzz_read_u32(batch[..], pos);
    guard ok_c else { exit(3); }

    var bidi = anser::BidiScratch { .. };
    var arab_forms: u8[>..]  = [];
    var cps:        u32[>..] = [];

    for _ in count {
        guard pos < batch.len else { exit(3); }
        let kind = batch[pos];
        pos += 1;
        let plen, ok_l = fuzz_read_u32(batch[..], pos);
        guard ok_l && plen <= batch.len - pos else { exit(3); }
        let payload = batch[pos..pos + plen];
        pos += plen;

        if kind < 3 {
            fuzz_hokka_font_pipeline(payload);
        } else {
            fuzz_unicode_pipeline(payload, bidi, arab_forms, cps);
            fuzz_hokka_shaper_pipeline(payload);
        }
    }
}
