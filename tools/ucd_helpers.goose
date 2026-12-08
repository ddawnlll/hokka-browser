// ============================================================================
// tools/ucd_helpers.goose — Standalone UTF-8 & LE u32 helpers for UCD/fuzz tools
// ============================================================================
//
// WHY
//   Anser's font/unicode.goose and tools/ucd_runner.goose use decode_utf8,
//   read_le_u32, and append_le_u32. Keeping these 3 small helpers here lets
//   tools/ compile standalone without importing Anser's DOM or font engine.
//
// WHAT
//   Provides decode_utf8, read_le_u32, and append_le_u32 in namespace anser.
//
// WHERE
//   tools/ucd_runner.goose      ──imports──▶ tools/ucd_helpers.goose
//   tools/font_fuzz_target.goose──imports──▶ tools/ucd_helpers.goose
//   tools/unicode.goose         ──imports──▶ tools/ucd_helpers.goose
//
// INVARIANTS
//   - Invalid UTF-8 sequences consume the maximal subpart and return (0xFFFD, false).
//   - read_le_u32 returns 0 on out-of-bounds access.
//
// MONOGRAPH   [M:0.5.2§10b]
// ============================================================================
namespace anser;

import std;

const UTF8_REPLACEMENT: u32 = 0xFFFD;

// Returns true if `b` is a UTF-8 continuation byte (0x80..0xBF).
fn is_cont_byte(b: u8) -> bool { (b & 0xC0) == 0x80 }

// Decodes one UTF-8 code point at `pos`, advancing `pos` and returning `(cp, valid)`.
fn decode_utf8(data: const u8[:], pos: i64&) -> u32, bool {
    guard pos >= 0 && pos < data.len else { return UTF8_REPLACEMENT, false; }
    let b0 = data[pos];
    if b0 < 0x80 {
        pos += 1;
        return b0, true;
    }
    if b0 >= 0xC2 && b0 <= 0xDF {
        if pos + 1 < data.len && is_cont_byte(data[pos + 1]) {
            let cp: u32 = (((b0 & 0x1F) as u32) << 6) | (data[pos + 1] & 0x3F);
            pos += 2;
            return cp, true;
        }
        pos += 1;
        return UTF8_REPLACEMENT, false;
    }
    if b0 >= 0xE0 && b0 <= 0xEF {
        let lo: u8 = if b0 == 0xE0 { 0xA0 } else { 0x80 };
        let hi: u8 = if b0 == 0xED { 0x9F } else { 0xBF };
        if pos + 1 >= data.len || data[pos + 1] < lo || data[pos + 1] > hi {
            pos += 1;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 2 >= data.len || !is_cont_byte(data[pos + 2]) {
            pos += 2;
            return UTF8_REPLACEMENT, false;
        }
        let cp: u32 = (((b0 & 0x0F) as u32) << 12)
            | (((data[pos + 1] & 0x3F) as u32) << 6)
            | (data[pos + 2] & 0x3F);
        pos += 3;
        return cp, true;
    }
    if b0 >= 0xF0 && b0 <= 0xF4 {
        let lo: u8 = if b0 == 0xF0 { 0x90 } else { 0x80 };
        let hi: u8 = if b0 == 0xF4 { 0x8F } else { 0xBF };
        if pos + 1 >= data.len || data[pos + 1] < lo || data[pos + 1] > hi {
            pos += 1;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 2 >= data.len || !is_cont_byte(data[pos + 2]) {
            pos += 2;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 3 >= data.len || !is_cont_byte(data[pos + 3]) {
            pos += 3;
            return UTF8_REPLACEMENT, false;
        }
        let cp: u32 = (((b0 & 0x07) as u32) << 18)
            | (((data[pos + 1] & 0x3F) as u32) << 12)
            | (((data[pos + 2] & 0x3F) as u32) << 6)
            | (data[pos + 3] & 0x3F);
        pos += 4;
        return cp, true;
    }
    pos += 1;
    return UTF8_REPLACEMENT, false;
}

// Appends a little-endian `u32` to `out`.
fn append_le_u32(out: u8[>..]&, v: u32) {
    out.push((v & 0xFF) as! u8);
    out.push(((v >> 8) & 0xFF) as! u8);
    out.push(((v >> 16) & 0xFF) as! u8);
    out.push(((v >> 24) & 0xFF) as! u8);
}

// Reads a little-endian `u32` from `buf[off..off + 4]`, or `0` if out of bounds.
fn read_le_u32(buf: const u8[:], off: i64) -> u32 {
    guard off >= 0 && off + 4 <= buf.len else { return 0; }
    let b0: u32 = buf[off];
    let b1: u32 = buf[off + 1];
    let b2: u32 = buf[off + 2];
    let b3: u32 = buf[off + 3];
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}
