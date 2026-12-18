// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS Color 4/5: named colors, hex, RGB, encoded and linear sRGB and Display P3,
// A98 RGB, Rec. 2020, ProPhoto RGB, XYZ D50/D65, HSL, HWB, Lab/LCH, OKLab/OKLCH and color-mix().
// Standard math leaves reduce large radian hues and recover polar mix angles.

import std;
import math;
import utf8;
import limits;
import css_tokens;
import css_values;

// All 148 CSS Color 4 named colors in strictly sorted ASCII order.
const CSS_COLOR_COUNT: i64 = 148;

const CSS_COLOR_NAMES: const u8[:][148] = [
    "aliceblue", "antiquewhite", "aqua", "aquamarine", "azure",
    "beige", "bisque", "black", "blanchedalmond", "blue",
    "blueviolet", "brown", "burlywood", "cadetblue", "chartreuse",
    "chocolate", "coral", "cornflowerblue", "cornsilk", "crimson",
    "cyan", "darkblue", "darkcyan", "darkgoldenrod", "darkgray",
    "darkgreen", "darkgrey", "darkkhaki", "darkmagenta", "darkolivegreen",
    "darkorange", "darkorchid", "darkred", "darksalmon", "darkseagreen",
    "darkslateblue", "darkslategray", "darkslategrey", "darkturquoise", "darkviolet",
    "deeppink", "deepskyblue", "dimgray", "dimgrey", "dodgerblue",
    "firebrick", "floralwhite", "forestgreen", "fuchsia", "gainsboro",
    "ghostwhite", "gold", "goldenrod", "gray", "green",
    "greenyellow", "grey", "honeydew", "hotpink", "indianred",
    "indigo", "ivory", "khaki", "lavender", "lavenderblush",
    "lawngreen", "lemonchiffon", "lightblue", "lightcoral", "lightcyan",
    "lightgoldenrodyellow", "lightgray", "lightgreen", "lightgrey", "lightpink",
    "lightsalmon", "lightseagreen", "lightskyblue", "lightslategray", "lightslategrey",
    "lightsteelblue", "lightyellow", "lime", "limegreen", "linen",
    "magenta", "maroon", "mediumaquamarine", "mediumblue", "mediumorchid",
    "mediumpurple", "mediumseagreen", "mediumslateblue", "mediumspringgreen", "mediumturquoise",
    "mediumvioletred", "midnightblue", "mintcream", "mistyrose", "moccasin",
    "navajowhite", "navy", "oldlace", "olive", "olivedrab",
    "orange", "orangered", "orchid", "palegoldenrod", "palegreen",
    "paleturquoise", "palevioletred", "papayawhip", "peachpuff", "peru",
    "pink", "plum", "powderblue", "purple", "rebeccapurple",
    "red", "rosybrown", "royalblue", "saddlebrown", "salmon",
    "sandybrown", "seagreen", "seashell", "sienna", "silver",
    "skyblue", "slateblue", "slategray", "slategrey", "snow",
    "springgreen", "steelblue", "tan", "teal", "thistle",
    "tomato", "turquoise", "violet", "wheat", "white",
    "whitesmoke", "yellow", "yellowgreen",
];

const CSS_COLOR_RGBA: u32[148] = [
    0xF0F8FFFF, 0xFAEBD7FF, 0x00FFFFFF, 0x7FFFD4FF, 0xF0FFFFFF,
    0xF5F5DCFF, 0xFFE4C4FF, 0x000000FF, 0xFFEBCDFF, 0x0000FFFF,
    0x8A2BE2FF, 0xA52A2AFF, 0xDEB887FF, 0x5F9EA0FF, 0x7FFF00FF,
    0xD2691EFF, 0xFF7F50FF, 0x6495EDFF, 0xFFF8DCFF, 0xDC143CFF,
    0x00FFFFFF, 0x00008BFF, 0x008B8BFF, 0xB8860BFF, 0xA9A9A9FF,
    0x006400FF, 0xA9A9A9FF, 0xBDB76BFF, 0x8B008BFF, 0x556B2FFF,
    0xFF8C00FF, 0x9932CCFF, 0x8B0000FF, 0xE9967AFF, 0x8FBC8FFF,
    0x483D8BFF, 0x2F4F4FFF, 0x2F4F4FFF, 0x00CED1FF, 0x9400D3FF,
    0xFF1493FF, 0x00BFFFFF, 0x696969FF, 0x696969FF, 0x1E90FFFF,
    0xB22222FF, 0xFFFAF0FF, 0x228B22FF, 0xFF00FFFF, 0xDCDCDCFF,
    0xF8F8FFFF, 0xFFD700FF, 0xDAA520FF, 0x808080FF, 0x008000FF,
    0xADFF2FFF, 0x808080FF, 0xF0FFF0FF, 0xFF69B4FF, 0xCD5C5CFF,
    0x4B0082FF, 0xFFFFF0FF, 0xF0E68CFF, 0xE6E6FAFF, 0xFFF0F5FF,
    0x7CFC00FF, 0xFFFACDFF, 0xADD8E6FF, 0xF08080FF, 0xE0FFFFFF,
    0xFAFAD2FF, 0xD3D3D3FF, 0x90EE90FF, 0xD3D3D3FF, 0xFFB6C1FF,
    0xFFA07AFF, 0x20B2AAFF, 0x87CEFAFF, 0x778899FF, 0x778899FF,
    0xB0C4DEFF, 0xFFFFE0FF, 0x00FF00FF, 0x32CD32FF, 0xFAF0E6FF,
    0xFF00FFFF, 0x800000FF, 0x66CDAAFF, 0x0000CDFF, 0xBA55D3FF,
    0x9370DBFF, 0x3CB371FF, 0x7B68EEFF, 0x00FA9AFF, 0x48D1CCFF,
    0xC71585FF, 0x191970FF, 0xF5FFFAFF, 0xFFE4E1FF, 0xFFE4B5FF,
    0xFFDEADFF, 0x000080FF, 0xFDF5E6FF, 0x808000FF, 0x6B8E23FF,
    0xFFA500FF, 0xFF4500FF, 0xDA70D6FF, 0xEEE8AAFF, 0x98FB98FF,
    0xAFEEEEFF, 0xDB7093FF, 0xFFEFD5FF, 0xFFDAB9FF, 0xCD853FFF,
    0xFFC0CBFF, 0xDDA0DDFF, 0xB0E0E6FF, 0x800080FF, 0x663399FF,
    0xFF0000FF, 0xBC8F8FFF, 0x4169E1FF, 0x8B4513FF, 0xFA8072FF,
    0xF4A460FF, 0x2E8B57FF, 0xFFF5EEFF, 0xA0522DFF, 0xC0C0C0FF,
    0x87CEEBFF, 0x6A5ACDFF, 0x708090FF, 0x708090FF, 0xFFFAFAFF,
    0x00FF7FFF, 0x4682B4FF, 0xD2B48CFF, 0x008080FF, 0xD8BFD8FF,
    0xFF6347FF, 0x40E0D0FF, 0xEE82EEFF, 0xF5DEB3FF, 0xFFFFFFFF,
    0xF5F5F5FF, 0xFFFF00FF, 0x9ACD32FF,
];

fn lookup_named_color(name: const u8[:]) -> u32, bool {
    var lo: i64 = 0;
    var hi: i64 = CSS_COLOR_COUNT - 1;
    while lo <= hi {
        let mid = lo + (hi - lo) / 2;
        let cmp = css_cmp_ascii_lower(name, CSS_COLOR_NAMES[mid]);
        if cmp == 0 { return CSS_COLOR_RGBA[mid], true; }
        if cmp < 0 { hi = mid - 1; } else { lo = mid + 1; }
    }
    return 0, false;
}

fn css_f64_fabs(x: f64) -> f64 {
    if x < 0.0 { return -x; }
    return x;
}

fn css_is_finite_f64(v: f64) -> bool {
    return v == v && v > -1.0e300 && v < 1.0e300;
}

fn css_clamp_01(x: f64) -> f64 {
    guard x == x && x > 0.0 else { return 0.0; }
    if x >= 1.0 { return 1.0; }
    return x;
}

// Round once at byte precision, before any narrowing to f32.
fn css_clamp_u8_f64(v: f64) -> u32 {
    // Reject NaN and values below the first tie before adding 0.5 can round them up.
    guard v >= 0.5 else { return 0; }
    if v >= 255.0 { return 255; }
    return (v + 0.5) as! u32;
}

fn css_f64_ln(x: f64) -> f64 {
    guard x > 0.0 else { return -1.0e30; }
    let ln2 = 0.6931471805599453;
    var m = x;
    var k: i64 = 0;
    while m >= 1.4142135623730951 && k < 1024 {
        m *= 0.5;
        k += 1;
    }
    while m < 0.7071067811865476 && k > -1024 {
        m *= 2.0;
        k -= 1;
    }
    let t = (m - 1.0) / (m + 1.0);
    let t2 = t * t;
    var sum = 1.0;
    var term = t2;
    sum += term / 3.0;
    term *= t2;
    sum += term / 5.0;
    term *= t2;
    sum += term / 7.0;
    term *= t2;
    sum += term / 9.0;
    term *= t2;
    sum += term / 11.0;
    return 2.0 * t * sum + k * ln2;
}

fn css_f64_exp(x: f64) -> f64 {
    if x <= -80.0 { return 0.0; }
    if x >= 80.0 { return 1.0e34; }
    let ln2 = 0.6931471805599453;
    let inv_ln2 = 1.4426950408889634;
    let kf = x * inv_ln2;
    var k = (if kf >= 0.0 { kf + 0.5 } else { kf - 0.5 }) as! i64;
    let r = x - k * ln2;
    var res = 1.0 + r;
    var p = r * r * 0.5;
    res += p;
    p *= r / 3.0;
    res += p;
    p *= r / 4.0;
    res += p;
    p *= r / 5.0;
    res += p;
    p *= r / 6.0;
    res += p;
    p *= r / 7.0;
    res += p;
    p *= r / 8.0;
    res += p;
    p *= r / 9.0;
    res += p;
    while k > 0 { res *= 2.0; k -= 1; }
    while k < 0 { res *= 0.5; k += 1; }
    return res;
}

fn css_f64_pow(base: f64, exp: f64) -> f64 {
    if base <= 0.0 { return 0.0; }
    return css_f64_exp(exp * css_f64_ln(base));
}

fn css_f64_cbrt(x: f64) -> f64 {
    if x == 0.0 { return 0.0; }
    let neg = x < 0.0;
    let ax = if neg { -x } else { x };
    var y = css_f64_exp(css_f64_ln(ax) / 3.0);
    y = (2.0 * y + ax / (y * y)) / 3.0;
    y = (2.0 * y + ax / (y * y)) / 3.0;
    return if neg { -y } else { y };
}

// Subtract whole turns in powers of two without rounding a large quotient.
fn css_hue_remainder(angle: f64, units_per_turn: f64 = 360.0) -> f64 {
    guard css_is_finite_f64(angle) else { return 0.0; }
    var magnitude = css_f64_fabs(angle);
    var step = units_per_turn;
    while step * 2.0 <= magnitude {
        step *= 2.0;
    }
    while magnitude >= units_per_turn && step >= units_per_turn {
        if magnitude >= step {
            magnitude -= step;
        }
        step *= 0.5;
    }
    return if angle < 0.0 { -magnitude } else { magnitude };
}

// Reduce the signed hue before evaluating the trigonometric series.
fn css_sin_cos_deg(deg: f64) -> f64, f64 {
    var a = css_hue_remainder(deg);
    if a > 180.0 { a -= 360.0; }
    if a < -180.0 { a += 360.0; }
    var flip_cos = false;
    if a > 90.0 {
        a = 180.0 - a;
        flip_cos = true;
    } else if a < -90.0 {
        a = -180.0 - a;
        flip_cos = true;
    }
    // Keep the polynomial within 45 degrees: cosine error near 90 shifts Lab channels.
    let complementary = a > 45.0 || a < -45.0;
    let negative_sine = a < 0.0;
    if complementary { a = if negative_sine { 90.0 + a } else { 90.0 - a }; }
    let rad = a * 0.017453292519943295;
    let r2 = rad * rad;
    // Keep the first omitted terms below 2e-10 even at 45 degrees.
    let sine_tail = 1.0 / 5040.0 - r2 * (1.0 / 362880.0 - r2 * (1.0 / 39916800.0));
    let cosine_tail = 1.0 / 720.0 - r2 * (1.0 / 40320.0 - r2 * (1.0 / 3628800.0));
    let sine = rad * (1.0 - r2 * (1.0 / 6.0 - r2 * (1.0 / 120.0 - r2 * sine_tail)));
    let cosine = 1.0 - r2 * (0.5 - r2 * (1.0 / 24.0 - r2 * cosine_tail));
    if complementary {
        return (if negative_sine { -cosine } else { cosine }), if flip_cos { -sine } else { sine };
    }
    return sine, if flip_cos { -cosine } else { cosine };
}

// Normalize the standard atan2 angle before choosing the interpolation arc.
fn css_atan2_deg(y: f64, x: f64) -> f64 {
    let angle = degrees(atan2(y, x));
    return if angle < 0.0 { angle + 360.0 } else { angle };
}

// Display P3 shares the extended sRGB transfer curve, including negative values.
fn css_srgb_to_linear(c: f64) -> f64 {
    if c < -0.04045 {
        return -css_f64_pow((-c + 0.055) / 1.055, 2.4);
    }
    if c <= 0.04045 { return c / 12.92; }
    return css_f64_pow((c + 0.055) / 1.055, 2.4);
}

fn css_linear_to_srgb(c: f64) -> f64 {
    let cl = css_clamp_01(c);
    if cl <= 0.0031308 { return 12.92 * cl; }
    return 1.055 * css_f64_pow(cl, 1.0 / 2.4) - 0.055;
}

fn css_pack_rgba(r: u32, g: u32, b: u32, a: u32) -> u32 {
    return (r << 24) | (g << 16) | (b << 8) | a;
}

fn css_parse_hex_color(hex: const u8[:]) -> CssColor, bool {
    let n = hex.len;
    guard n == 3 || n == 4 || n == 6 || n == 8 else { return CssColor { .. }, false; }
    for b in hex {
        guard is_ascii_hex_digit(b) else { return CssColor { .. }, false; }
    }
    if n == 3 || n == 4 {
        let r = css_hex_digit(hex[0]) * 17;
        let g = css_hex_digit(hex[1]) * 17;
        let b = css_hex_digit(hex[2]) * 17;
        let a = if n == 4 { css_hex_digit(hex[3]) * 17 } else { 255 };
        return CssColor { kind: ColorKind.Rgba, rgba: css_pack_rgba(r, g, b, a) }, true;
    }
    let r = css_hex_digit(hex[0]) * 16 + css_hex_digit(hex[1]);
    let g = css_hex_digit(hex[2]) * 16 + css_hex_digit(hex[3]);
    let b = css_hex_digit(hex[4]) * 16 + css_hex_digit(hex[5]);
    let a = if n == 8 { css_hex_digit(hex[6]) * 16 + css_hex_digit(hex[7]) } else { 255 };
    return CssColor { kind: ColorKind.Rgba, rgba: css_pack_rgba(r, g, b, a) }, true;
}

// Keep decimal precision through byte scaling without extending the input
// range of the transfer curves or changing how overflow is handled.
// Resolve missing components to zero only in modern color syntax.
fn css_rgb_component(tok: const CssTokenizer&, kind: CssTokKind, number_scale: f64, allow_missing: bool) -> f64, bool {
    let component = if css_is_finite_f32(tok.num_val) {
        tok.precise_number
    } else {
        tok.num_val as f64
    };
    if kind == CssTokKind.Number { return component * number_scale, true; }
    if kind == CssTokKind.Percentage { return component * 255.0 / 100.0, true; }
    return 0.0, allow_missing && kind == CssTokKind.Ident && ascii_eq_ignore_case(tok.text_buf[..], "none");
}

enum RgbSyntax {
    Rgb,
    Srgb,
    SrgbLinear,
    A98Rgb,
    Rec2020,
    ProPhotoRgb,
    DisplayP3,
    DisplayP3Linear,
    XyzD50,
    XyzD65,
}

// Decode ProPhoto RGB with its linear segment on both sides of zero.
fn css_prophoto_to_linear(channel: f64) -> f64 {
    if channel < -0.03125 {
        return -css_f64_pow(-channel, 1.8);
    }
    if channel > 0.03125 {
        return css_f64_pow(channel, 1.8);
    }
    return channel / 16.0;
}

// Preserve extended channels through the A98 RGB and Rec. 2020 power curves.
fn css_signed_power(channel: f64, exponent: f64) -> f64 {
    if channel < 0.0 {
        return -css_f64_pow(-channel, exponent);
    }
    return css_f64_pow(channel, exponent);
}

// Compose the CSS Color 4 P3 → XYZ D65 → linear sRGB matrices before clipping.
fn css_display_p3_to_rgba(red: f64, green: f64, blue: f64, alpha: u32, syntax: RgbSyntax) -> CssColor {
    let encoded = syntax == RgbSyntax.DisplayP3;
    let linear_red = if encoded { css_srgb_to_linear(red) } else { red };
    let linear_green = if encoded { css_srgb_to_linear(green) } else { green };
    let linear_blue = if encoded { css_srgb_to_linear(blue) } else { blue };
    let srgb_blue = 1.0982736001 * linear_blue - 0.0196375546 * linear_red - 0.0786360455 * linear_green;
    // Both first rows sum to one and ignore blue. Preserve equal encoded
    // channels directly: a transfer-curve round trip can lose half-byte ties.
    if encoded && red == green {
        let shared = css_clamp_u8_f64(red * 255.0);
        let blue_byte = css_clamp_u8_f64(css_linear_to_srgb(srgb_blue) * 255.0);
        return CssColor { kind: ColorKind.Rgba, rgba: css_pack_rgba(shared, shared, blue_byte, alpha) };
    }
    return css_linear_srgb_to_rgba(
        1.2249401763 * linear_red - 0.2249401763 * linear_green,
        1.0420569547 * linear_green - 0.0420569547 * linear_red,
        srgb_blue,
        alpha,
    );
}

// RGB and XYZ color() spaces share modern rgb() syntax with unit-scale numbers.
fn css_parse_rgb_func(tok: CssTokenizer&, s: const u8[:], syntax: RgbSyntax) -> CssColor, bool {
    let number_scale: f64 = if syntax == RgbSyntax.Rgb { 1.0 } else { 255.0 };
    let first, first_err = css_next_non_ws(tok, s);
    guard first_err == AnserError.Ok else { return CssColor { .. }, false; }
    let red, valid_red = css_rgb_component(tok, first, number_scale, true);
    guard valid_red else { return CssColor { .. }, false; }
    var k, err = css_next_non_ws(tok, s);
    let legacy = syntax == RgbSyntax.Rgb && k == CssTokKind.Comma;
    if legacy && first == CssTokKind.Ident { return CssColor { .. }, false; }
    var vals: f64[3] = [red, 0.0, 0.0];
    for channel in 1..3 {
        guard err == AnserError.Ok else { return CssColor { .. }, false; }
        if legacy {
            guard k == CssTokKind.Comma else { return CssColor { .. }, false; }
            k, err = css_next_non_ws(tok, s);
            guard err == AnserError.Ok && k == first else { return CssColor { .. }, false; }
        }
        let value, valid = css_rgb_component(tok, k, number_scale, !legacy);
        guard valid else { return CssColor { .. }, false; }
        vals[channel] = value;
        k, err = css_next_non_ws(tok, s);
    }

    guard err == AnserError.Ok else { return CssColor { .. }, false; }
    var alpha: u32 = 255;
    if (legacy && k == CssTokKind.Comma) || (!legacy && k == CssTokKind.Delim && tok.delim == '/') {
        k, err = css_next_non_ws(tok, s);
        guard err == AnserError.Ok else { return CssColor { .. }, false; }
        let opacity, valid = css_rgb_component(tok, k, 255.0, !legacy);
        guard valid else { return CssColor { .. }, false; }
        alpha = css_clamp_u8_f64(opacity);
        k, err = css_next_non_ws(tok, s);
    }
    guard err == AnserError.Ok && k == CssTokKind.RParen else { return CssColor { .. }, false; }
    let tail, terr = css_next_non_ws(tok, s);
    guard terr == AnserError.Ok && tail == CssTokKind.Eof else { return CssColor { .. }, false; }
    if syntax == RgbSyntax.XyzD50 || syntax == RgbSyntax.XyzD65 {
        // CSS Color 4 XYZ → linear sRGB. Clip only after conversion.
        let x: f64 = vals[0] / 255.0;
        let y: f64 = vals[1] / 255.0;
        let z: f64 = vals[2] / 255.0;
        if syntax == RgbSyntax.XyzD50 {
            return css_xyz_d50_to_rgba(x, y, z, alpha), true;
        }
        return css_linear_srgb_to_rgba(
            3.2409699419 * x - 1.5373831776 * y - 0.4986107603 * z,
            -0.9692436363 * x + 1.8759675015 * y + 0.0415550574 * z,
            0.0556300797 * x - 0.2039769589 * y + 1.0569715142 * z,
            alpha,
        ), true;
    }
    if syntax == RgbSyntax.ProPhotoRgb {
        // CSS Color 4 ProPhoto RGB → XYZ D50 → linear sRGB, composed.
        let red = css_prophoto_to_linear(vals[0] / 255.0);
        let green = css_prophoto_to_linear(vals[1] / 255.0);
        let blue = css_prophoto_to_linear(vals[2] / 255.0);
        return css_linear_srgb_to_rgba(
            2.0343808495 * red - 0.7276357899 * green - 0.3067450596 * blue,
            -0.2288257317 * red + 1.2317425412 * green - 0.0029168096 * blue,
            -0.0085588287 * red - 0.1532667021 * green + 1.1618255309 * blue,
            alpha,
        ), true;
    }
    if syntax == RgbSyntax.Rec2020 {
        // CSS Color 4 Rec. 2020 → XYZ D65 → linear sRGB, composed.
        let red = css_signed_power(vals[0] / 255.0, 2.4);
        let green = css_signed_power(vals[1] / 255.0, 2.4);
        let blue = css_signed_power(vals[2] / 255.0, 2.4);
        return css_linear_srgb_to_rgba(
            1.6604910021 * red - 0.5876411388 * green - 0.0728498633 * blue,
            -0.1245504745 * red + 1.1328998971 * green - 0.0083494226 * blue,
            -0.0181507634 * red - 0.1005788980 * green + 1.1187296613 * blue,
            alpha,
        ), true;
    }
    if syntax == RgbSyntax.A98Rgb {
        // CSS Color 4 A98 RGB → XYZ D65 → linear sRGB, composed.
        let red = css_signed_power(vals[0] / 255.0, 563.0 / 256.0);
        let green = css_signed_power(vals[1] / 255.0, 563.0 / 256.0);
        let blue = css_signed_power(vals[2] / 255.0, 563.0 / 256.0);
        return css_linear_srgb_to_rgba(
            1.3983557440 * red - 0.3983557440 * green,
            green,
            1.0429289893 * blue - 0.0429289893 * green,
            alpha,
        ), true;
    }
    // Encoded P3 grays are already sRGB grays. Pack them directly so a
    // transfer-curve round trip cannot move a half-byte tie below halfway.
    let gray = vals[0] == vals[1] && vals[1] == vals[2];
    if syntax == RgbSyntax.DisplayP3Linear || (syntax == RgbSyntax.DisplayP3 && !gray) {
        return css_display_p3_to_rgba(
            vals[0] / 255.0, vals[1] / 255.0, vals[2] / 255.0, alpha, syntax,
        ), true;
    }
    if syntax == RgbSyntax.SrgbLinear {
        // Encode before rounding to bytes. Alpha is already linear.
        for channel in 0..3 {
            let encoded = css_linear_to_srgb(vals[channel] / 255.0);
            vals[channel] = encoded * 255.0;
        }
    }
    let rgba = css_pack_rgba(
        css_clamp_u8_f64(vals[0]),
        css_clamp_u8_f64(vals[1]),
        css_clamp_u8_f64(vals[2]),
        alpha,
    );
    return CssColor { kind: ColorKind.Rgba, rgba: rgba }, true;
}

// Use [-60, 300) so adding a turn cannot erase tiny negative hues.
fn css_mod_360(h_deg: f64) -> f64 {
    let remainder = css_hue_remainder(h_deg);
    if remainder >= 300.0 {
        return remainder - 360.0;
    }
    if remainder < -60.0 {
        return remainder + 360.0;
    }
    return remainder;
}

// CSS Color 4 floors negative saturation but preserves extended HSL values
// until the converted channels are clipped to the packed RGB range.
fn css_hsl_to_rgba(hue: f64, saturation: f64, lightness_percent: f64, alpha: u32) -> u32 {
    let saturation_percent = if saturation < 0.0 { 0.0 } else { saturation };
    // Avoid subtracting tiny lightness from 100 and losing it before scaling.
    let half_span = if lightness_percent <= 50.0 { lightness_percent } else { 100.0 - lightness_percent };
    let chroma = 2.0 * half_span * saturation_percent;
    // Center on lightness before multiplying by potentially large chroma.
    let center = lightness_percent * 60000.0;
    // Extended saturation amplifies rounding if we scale before centering.
    let offset = if saturation_percent > 100.0 {
        (css_primary_distance_degrees(hue) - 30.0) * 10.0
    } else {
        css_sector_tenths(hue) - 300.0
    };
    let middle = center + chroma * offset;
    return css_pack_hue(hue, center - chroma * 300.0, middle, center + chroma * 300.0, alpha);
}

// White and black consume the available chroma; normalize excess to gray.
fn css_hwb_to_rgba(hue: f64, white: f64, black: f64, alpha: u32) -> u32 {
    let total_percent = white + black;
    if total_percent >= 100.0 {
        // Normalize before scaling so decimal weights retain half-byte ties.
        let intensity = (white / total_percent) * 255.0;
        let gray = css_clamp_u8_f64(intensity);
        return css_pack_rgba(gray, gray, gray, alpha);
    }
    // Cancel weighted offsets before adding the pure hue contribution.
    // Negative blackness amplifies tiny offsets from green and blue. Take
    // the distance to the nearest primary before scaling it to tenths.
    var tenths = css_sector_tenths(hue);
    if black < 0.0 && hue > 60.0 {
        tenths = css_primary_distance_degrees(hue) * 10.0;
    }
    // Negative whiteness likewise amplifies distances from yellow, cyan
    // and magenta. Subtract in degrees before scaling the white weight.
    let white_weight = if white < 0.0 {
        (60.0 - css_primary_distance_degrees(hue)) * 10.0
    } else {
        600.0 - tenths
    };
    let offset = white * white_weight - black * tenths;
    let middle = (100.0 * tenths + offset) * 100.0;
    let minimum = white * 60000.0;
    let maximum = (100.0 - black) * 60000.0;
    return css_pack_hue(hue, minimum, middle, maximum, alpha);
}

// Distance to the nearest RGB primary for a hue in [-60, 300).
fn css_primary_distance_degrees(hue: f64) -> f64 {
    if hue <= 60.0 {
        return css_f64_fabs(hue);
    }
    let primary = if hue < 180.0 { 120.0 } else { 240.0 };
    return css_f64_fabs(hue - primary);
}

// Fold the hue into a rising sector in tenths of a degree.
fn css_sector_tenths(hue: f64) -> f64 {
    // One grad is nine tenths of a degree. Scale before folding sectors so
    // subtracting a rounded degree value cannot move a half-byte tie.
    var phase = css_f64_fabs(hue) * 10.0;
    if phase >= 2400.0 {
        phase -= 2400.0;
    } else if phase >= 1200.0 {
        phase -= 1200.0;
    }
    // Reflect only the falling half to preserve tiny hues.
    return if phase <= 600.0 { phase } else { 1200.0 - phase };
}

// Keep channels in hundredths of a percent times 600 until packing to preserve ties.
fn css_pack_hue(hue: f64, minimum: f64, middle: f64, maximum: f64, alpha: u32) -> u32 {
    let full_scale = 10000.0 * 600.0;
    let low = css_clamp_u8_f64(minimum * 255.0 / full_scale);
    let mid = css_clamp_u8_f64(middle * 255.0 / full_scale);
    let high = css_clamp_u8_f64(maximum * 255.0 / full_scale);

    if hue < 0.0 {
        return css_pack_rgba(high, low, mid, alpha);
    }
    if hue < 60.0 {
        return css_pack_rgba(high, mid, low, alpha);
    }
    if hue < 120.0 {
        return css_pack_rgba(mid, high, low, alpha);
    }
    if hue < 180.0 {
        return css_pack_rgba(low, high, mid, alpha);
    }
    if hue < 240.0 {
        return css_pack_rgba(low, mid, high, alpha);
    }
    return css_pack_rgba(mid, low, high, alpha);
}

// HSL and HWB share modern syntax. Only HSL accepts legacy commas.
fn css_parse_hue_func(tok: CssTokenizer&, s: const u8[:], is_hwb: bool) -> CssColor, bool {
    // Narrowing converted degrees before interpolation can break half-byte ties.
    var hue: f64 = 0.0;
    var components: f64[2] = [0.0, 0.0];
    var alpha: u32 = 255;
    var count: i64    = 0;
    var legacy = false;
    var missing_hue = false;
    while true {
        var k, err = css_next_non_ws(tok, s);
        guard err == AnserError.Ok else { return CssColor { .. }, false; }
        if k == CssTokKind.RParen { break; }
        guard count < 4 else { return CssColor { .. }, false; }
        if count == 1 {
            legacy = !is_hwb && k == CssTokKind.Comma;
            // The first separator decides whether a missing hue was legal.
            if legacy && missing_hue { return CssColor { .. }, false; }
        }
        if legacy || count == 3 {
            let slash = k == CssTokKind.Delim && tok.delim == '/';
            if (legacy && k != CssTokKind.Comma) || (!legacy && !slash) {
                return CssColor { .. }, false;
            }
            // Consume exactly one separator and require its component now.
            k, err = css_next_non_ws(tok, s);
            guard err == AnserError.Ok else { return CssColor { .. }, false; }
        }
        if count < 3 && !legacy && k == CssTokKind.Ident && ascii_eq_ignore_case(tok.text_buf[..], "none") {
            missing_hue = count == 0;
        } else if count == 0 {
            let degrees, valid = css_parse_hue_angle(tok, k);
            if !valid || !css_is_finite_f64(degrees) {
                return CssColor { .. }, false;
            }
            hue = css_mod_360(degrees);
        } else if count < 3 {
            if k == CssTokKind.Percentage || (!legacy && k == CssTokKind.Number) {
                guard css_is_finite_f32(tok.num_val) else { return CssColor { .. }, false; }
                components[count - 1] = tok.precise_number;
            } else {
                return CssColor { .. }, false;
            }
        } else {
            // Validate the token before saturating alpha to a byte.
            if !css_is_finite_f32(tok.num_val) {
                return CssColor { .. }, false;
            }
            let opacity, valid = css_rgb_component(tok, k, 255.0, !legacy);
            if !valid {
                return CssColor { .. }, false;
            }
            alpha = css_clamp_u8_f64(opacity);
        }
        count += 1;
    }
    guard count == 3 || count == 4 else { return CssColor { .. }, false; }
    let tail, terr = css_next_non_ws(tok, s);
    guard terr == AnserError.Ok && tail == CssTokKind.Eof else { return CssColor { .. }, false; }
    let rgba = if is_hwb {
        css_hwb_to_rgba(hue, components[0], components[1], alpha)
    } else {
        css_hsl_to_rgba(hue, components[0], components[1], alpha)
    };
    return CssColor { kind: ColorKind.Rgba, rgba: rgba }, true;
}

// Fold Bradford D50 → D65 adaptation into the linear sRGB matrix.
fn css_xyz_d50_to_rgba(x: f64, y: f64, z: f64, alpha: u32) -> CssColor {
    return css_linear_srgb_to_rgba(
        3.1341358529 * x - 1.6173859980 * y - 0.4906622179 * z,
        -0.9787954766 * x + 1.9162543774 * y + 0.0334428734 * z,
        0.0719553926 * x - 0.2289767598 * y + 1.4053860351 * z,
        alpha,
    );
}

// Invert the CIE Lab transfer curve for one white-relative XYZ component.
fn css_lab_inverse(value: f64) -> f64 {
    if value > 6.0 / 29.0 {
        return value * value * value;
    }
    return (116.0 * value - 16.0) * 27.0 / 24389.0;
}

// Map interior OKLab coordinates to display sRGB.
fn css_oklab_to_rgba(l_val: f64, a_val: f64, b_val: f64, a_u8: u32) -> CssColor {
    let l_ = l_val + 0.3963377774 * a_val + 0.2158037573 * b_val;
    let m_ = l_val - 0.1055613458 * a_val - 0.0638541728 * b_val;
    let s_ = l_val - 0.0894841775 * a_val - 1.2914855480 * b_val;
    let l3 = l_ * l_ * l_;
    let m3 = m_ * m_ * m_;
    let s3 = s_ * s_ * s_;
    let lr = 4.0767416621 * l3 - 3.3077115913 * m3 + 0.2309699292 * s3;
    let lg = -1.2684380046 * l3 + 2.6097574011 * m3 - 0.3413193965 * s3;
    let lb = -0.0041960863 * l3 - 0.7034186147 * m3 + 1.7076147010 * s3;
    return css_linear_srgb_to_rgba(lr, lg, lb, a_u8);
}

// Clip and encode linear sRGB only at the packed color boundary.
fn css_linear_srgb_to_rgba(red: f64, green: f64, blue: f64, alpha: u32) -> CssColor {
    return CssColor {
        kind: ColorKind.Rgba,
        rgba: css_pack_rgba(
            css_clamp_u8_f64(css_linear_to_srgb(red) * 255.0),
            css_clamp_u8_f64(css_linear_to_srgb(green) * 255.0),
            css_clamp_u8_f64(css_linear_to_srgb(blue) * 255.0),
            alpha,
        ),
    };
}

fn css_rgba_to_linear(c: CssColor) -> f64, f64, f64 {
    let rgba = if c.kind == ColorKind.Rgba { c.rgba } else { 0 };
    let r = css_srgb_to_linear(((rgba >> 24) & 0xFF) / 255.0);
    let g = css_srgb_to_linear(((rgba >> 16) & 0xFF) / 255.0);
    let b = css_srgb_to_linear(((rgba >> 8) & 0xFF) / 255.0);
    return r, g, b;
}

// Apply the CIE Lab curve to a white-relative XYZ component.
fn css_lab_forward(value: f64) -> f64 {
    if value > 216.0 / 24389.0 {
        return css_f64_cbrt(value);
    }
    return (value * 24389.0 / 27.0 + 16.0) / 116.0;
}

// Convert a stop to CIE Lab or OKLab, with lightness normalized to [0, 1].
fn css_rgba_to_mix_lab(c: CssColor, uses_d50: bool) -> f64, f64, f64 {
    let lr, lg, lb = css_rgba_to_linear(c);
    if uses_d50 {
        // Inverse of the adapted matrix in css_xyz_d50_to_rgba.
        let x = 0.4360657469 * lr + 0.3851515096 * lg + 0.1430784200 * lb;
        let y = 0.2224931771 * lr + 0.7168870131 * lg + 0.0606198098 * lb;
        let z = 0.0139239214 * lr + 0.0970813242 * lg + 0.7140993568 * lb;
        let middle = css_lab_forward(y);
        let lightness = (116.0 * middle - 16.0) / 100.0;
        let a = 500.0 * (css_lab_forward(x / 0.9642956764) - middle);
        let b = 200.0 * (middle - css_lab_forward(z / 0.8251046025));
        return lightness, a, b;
    }
    let l = css_f64_cbrt(0.4122214708 * lr + 0.5363325363 * lg + 0.0514459929 * lb);
    let m = css_f64_cbrt(0.2119034982 * lr + 0.6806995451 * lg + 0.1073969566 * lb);
    let s = css_f64_cbrt(0.0883024619 * lr + 0.2817188376 * lg + 0.6299787005 * lb);
    let lv = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    let av = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    let bv = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    return lv, av, bv;
}

// Keep the original angle through wrapping without widening the input range.
fn css_parse_hue_angle(tok: const CssTokenizer&, k: CssTokKind) -> f64, bool {
    guard css_is_finite_f32(tok.num_val) else { return 0.0, false; }
    let angle = tok.precise_number;
    if k == CssTokKind.Number { return angle, true; }
    if k == CssTokKind.Ident && ascii_eq_ignore_case(tok.text_buf[..], "none") {
        return 0.0, true;
    }
    guard k == CssTokKind.Dimension else { return 0.0, false; }
    let unit = tok.unit_buf[..];
    if ascii_eq_ignore_case(unit, "deg") { return angle, true; }
    if ascii_eq_ignore_case(unit, "grad") {
        // Reduce first: rounding a large product can change the hue by degrees.
        // Wrap near zero in gradians so subtracting 360 after conversion
        // cannot lose precision at the red boundary.
        var gradians = css_hue_remainder(angle, 400.0);
        if gradians > 200.0 {
            gradians -= 400.0;
        } else if gradians < -200.0 {
            gradians += 400.0;
        }
        // Round the conversion once, not the factor before multiplication.
        return gradians * 9.0 / 10.0, true;
    }
    if ascii_eq_ignore_case(unit, "rad") {
        // Converting whole turns to degrees first can erase the entire phase.
        if css_f64_fabs(angle) > PI {
            return degrees(atan2(sin(angle), cos(angle))), true;
        }
        return degrees(angle), true;
    }
    if ascii_eq_ignore_case(unit, "turn") {
        // Subtract the nearest turn before scaling to preserve tiny red offsets.
        var turns = css_hue_remainder(angle, 1.0);
        if turns > 0.5 {
            turns -= 1.0;
        } else if turns < -0.5 {
            turns += 1.0;
        }
        return turns * 360.0, true;
    }
    return 0.0, false;
}

// Keep decimal Lab coordinates through conversion without widening the input range.
fn css_parse_ok_comp(tok: const CssTokenizer&, k: CssTokKind, pct_scale: f64) -> f64, bool {
    guard css_is_finite_f32(tok.num_val) else { return 0.0, false; }
    if k == CssTokKind.Number { return tok.precise_number, true; }
    if k == CssTokKind.Percentage {
        return tok.precise_number * pct_scale / 100.0, true;
    }
    if k == CssTokKind.Ident && ascii_eq_ignore_case(tok.text_buf[..], "none") {
        return 0.0, true;
    }
    return 0.0, false;
}

enum LabSyntax {
    Lab,
    Lch,
    Oklab,
    Oklch,
}

// Parse the shared CSS Color 4 Lab-family grammar with space-specific scales.
fn css_parse_lab_func(tok: CssTokenizer&, source: const u8[:], syntax: LabSyntax) -> CssColor, bool {
    let uses_d50 = syntax == LabSyntax.Lab || syntax == LabSyntax.Lch;
    let polar = syntax == LabSyntax.Lch || syntax == LabSyntax.Oklch;
    let lightness_scale: f64 = if uses_d50 { 100.0 } else { 1.0 };
    let axis_scale: f64 = if syntax == LabSyntax.Lch { 150.0 } else if uses_d50 { 125.0 } else { 0.4 };
    var vals:  f64[4] = [0.0, 0.0, 0.0, 255.0];
    var count: i64    = 0;
    var saw_slash = false;
    while true {
        let k, err = css_next_non_ws(tok, source);
        guard err == AnserError.Ok else { return CssColor { .. }, false; }
        if k == CssTokKind.RParen { break; }
        if k == CssTokKind.Delim && tok.delim == '/' {
            guard count == 3 && !saw_slash else { return CssColor { .. }, false; }
            saw_slash = true;
            continue;
        }
        guard count < 4 else { return CssColor { .. }, false; }
        guard count < 3 || saw_slash else { return CssColor { .. }, false; }
        var v: f64 = 0.0;
        var ok = false;
        if count == 0 {
            v, ok = css_parse_ok_comp(tok, k, lightness_scale);
        } else if count == 1 || (!polar && count == 2) {
            v, ok = css_parse_ok_comp(tok, k, axis_scale);
        } else if count == 2 {
            v, ok = css_parse_hue_angle(tok, k);
        } else {
            v, ok = css_rgb_component(tok, k, 255.0, true);
        }
        guard ok && css_is_finite_f64(v) else { return CssColor { .. }, false; }
        vals[count] = v;
        count += 1;
    }
    guard (count == 3 && !saw_slash) || count == 4 else { return CssColor { .. }, false; }
    let tail, terr = css_next_non_ws(tok, source);
    guard terr == AnserError.Ok && tail == CssTokKind.Eof else { return CssColor { .. }, false; }

    let lv = css_clamp_01(vals[0] / lightness_scale);
    let a_u8 = css_clamp_u8_f64(vals[3]);
    if polar {
        let chroma = if vals[1] < 0.0 { 0.0 } else { vals[1] };
        let sine, cosine = css_sin_cos_deg(vals[2]);
        vals[1] = chroma * cosine;
        vals[2] = chroma * sine;
    }
    return css_lab_to_rgba(lv, vals[1], vals[2], a_u8, uses_d50), true;
}

// Convert parsed or interpolated Lab coordinates with normalized lightness.
fn css_lab_to_rgba(lightness: f64, a: f64, b: f64, alpha: u32, uses_d50: bool) -> CssColor {
    // At either lightness limit, clipping out-of-gamut channels before
    // rounding to 8-bit sRGB can tint an otherwise black or white pixel.
    let endpoint_margin: f64 = 0.00001;
    if lightness <= endpoint_margin || lightness >= 1.0 - endpoint_margin {
        let gray: u32 = if lightness <= endpoint_margin { 0 } else { 255 };
        return CssColor {
            kind: ColorKind.Rgba,
            rgba: css_pack_rgba(gray, gray, gray, alpha),
        };
    }
    if !uses_d50 {
        return css_oklab_to_rgba(lightness, a, b, alpha);
    }
    let middle = (lightness * 100.0 + 16.0) / 116.0;
    return css_xyz_d50_to_rgba(
        0.9642956764 * css_lab_inverse(middle + a / 500.0),
        css_lab_inverse(middle),
        0.8251046025 * css_lab_inverse(middle - b / 200.0),
        alpha,
    );
}

enum ColorMixSpace {
    Srgb,
    SrgbLinear,
    Lab,
    Lch,
    Oklab,
    Oklch,
}

enum HueInterp {
    Shorter,
    Longer,
    Increasing,
    Decreasing,
}

// Parses a `color-mix()` interpolation color space and optional hue method.
//
// Example:
//   raw = "in oklch longer hue" -> ColorMixSpace.Oklch, HueInterp.Longer, true
fn css_parse_mix_space(raw: const u8[:]) -> ColorMixSpace, HueInterp, bool {
    var tok = CssTokenizer { .. };
    init_css_tokenizer(tok);
    let k0, e0 = css_next_non_ws(tok, raw);
    guard e0 == AnserError.Ok && k0 == CssTokKind.Ident
        && ascii_eq_ignore_case(tok.text_buf[..], "in")
    else {
        return ColorMixSpace.Srgb, HueInterp.Shorter, false;
    }
    let k1, e1 = css_next_non_ws(tok, raw);
    guard e1 == AnserError.Ok && k1 == CssTokKind.Ident else {
        return ColorMixSpace.Srgb, HueInterp.Shorter, false;
    }
    var sp = ColorMixSpace.Srgb;
    if ascii_eq_ignore_case(tok.text_buf[..], "srgb") {
        sp = ColorMixSpace.Srgb;
    } else if ascii_eq_ignore_case(tok.text_buf[..], "srgb-linear")
        || ascii_eq_ignore_case(tok.text_buf[..], "display-p3-linear")
        || ascii_eq_ignore_case(tok.text_buf[..], "xyz")
        || ascii_eq_ignore_case(tok.text_buf[..], "xyz-d65")
        || ascii_eq_ignore_case(tok.text_buf[..], "xyz-d50") {
        // Linear P3, XYZ and D50 adaptation all commute with interpolation.
        // Mix packed sRGB stops in linear light to avoid a matrix round trip.
        sp = ColorMixSpace.SrgbLinear;
    } else if ascii_eq_ignore_case(tok.text_buf[..], "lab") {
        sp = ColorMixSpace.Lab;
    } else if ascii_eq_ignore_case(tok.text_buf[..], "lch") {
        sp = ColorMixSpace.Lch;
    } else if ascii_eq_ignore_case(tok.text_buf[..], "oklab") {
        sp = ColorMixSpace.Oklab;
    } else if ascii_eq_ignore_case(tok.text_buf[..], "oklch") {
        sp = ColorMixSpace.Oklch;
    } else {
        return ColorMixSpace.Srgb, HueInterp.Shorter, false;
    }
    let k2, e2 = css_next_non_ws(tok, raw);
    guard e2 == AnserError.Ok else { return sp, HueInterp.Shorter, false; }
    if k2 == CssTokKind.Eof { return sp, HueInterp.Shorter, true; }
    guard (sp == ColorMixSpace.Oklch || sp == ColorMixSpace.Lch) && k2 == CssTokKind.Ident else {
        return sp, HueInterp.Shorter, false;
    }
    var hm = HueInterp.Shorter;
    if ascii_eq_ignore_case(tok.text_buf[..], "shorter") { hm = HueInterp.Shorter; }
    else if ascii_eq_ignore_case(tok.text_buf[..], "longer") { hm = HueInterp.Longer; }
    else if ascii_eq_ignore_case(tok.text_buf[..], "increasing") { hm = HueInterp.Increasing; }
    else if ascii_eq_ignore_case(tok.text_buf[..], "decreasing") { hm = HueInterp.Decreasing; }
    else { return sp, hm, false; }

    let k3, e3 = css_next_non_ws(tok, raw);
    guard e3 == AnserError.Ok && k3 == CssTokKind.Ident
        && ascii_eq_ignore_case(tok.text_buf[..], "hue")
    else {
        return sp, hm, false;
    }
    let k4, e4 = css_next_non_ws(tok, raw);
    guard e4 == AnserError.Ok && k4 == CssTokKind.Eof else { return sp, hm, false; }
    return sp, hm, true;
}

fn css_interp_hue(h1_in: f64, h2_in: f64, t: f64, mode: HueInterp) -> f64 {
    var h1 = h1_in;
    var h2 = h2_in;
    let diff = h2 - h1;
    if mode == HueInterp.Shorter {
        if diff > 180.0 { h1 += 360.0; } else if diff < -180.0 { h2 += 360.0; }
    } else if mode == HueInterp.Longer {
        if diff > 0.0 && diff < 180.0 { h1 += 360.0; }
        else if diff > -180.0 && diff <= 0.0 { h2 += 360.0; }
    } else if mode == HueInterp.Increasing {
        if h2 < h1 { h2 += 360.0; }
    } else {
        if h1 < h2 { h1 += 360.0; }
    }
    return h1 + (h2 - h1) * t;
}

// Bytes 0–10 lie on the straight segment of the sRGB transfer curve.
// Cancel its common scale before interpolation to preserve half-byte ties.
fn css_mix_srgb_channel(first: f64, second: f64, alpha1: f64, alpha2: f64, linear: bool) -> f64 {
    let total = alpha1 + alpha2;
    if !linear || (first <= 10.0 && second <= 10.0) {
        // Cancel equal contributions before decimal products can shift a tie.
        if alpha1 == alpha2 {
            return (first + second) * 0.5;
        }
        return (first * alpha1 + second * alpha2) / total;
    }
    let left = css_srgb_to_linear(first / 255.0);
    let right = css_srgb_to_linear(second / 255.0);
    return css_linear_to_srgb((left * alpha1 + right * alpha2) / total) * 255.0;
}

// Factor out equal alpha before scaling by coverage: rounding two separate
// products can move an exact half-byte tie below the rounding threshold.
fn css_mix_alpha(rgba1: u32, rgba2: u32, weighted_alpha: f64, sum: f64) -> u32 {
    let alpha = rgba1 & 0xFF;
    if alpha == (rgba2 & 0xFF) {
        if sum >= 100.0 {
            return alpha;
        }
        return css_clamp_u8_f64(alpha * sum / 100.0);
    }
    return css_clamp_u8_f64(weighted_alpha / (if sum < 100.0 { 100.0 } else { sum }));
}

// Interpolate sRGB channels using premultiplied contributions.
fn css_mix_srgb_channels(
    c1:         CssColor,
    c2:         CssColor,
    weight1:    f64,
    weight2:    f64,
    linear:     bool,
) -> CssColor {
    let rgba1 = if c1.kind == ColorKind.Rgba { c1.rgba } else { 0 };
    let rgba2 = if c2.kind == ColorKind.Rgba { c2.rgba } else { 0 };
    var alpha1 = (rgba1 & 0xFF) * weight1;
    var alpha2 = (rgba2 & 0xFF) * weight2;
    let weighted_alpha = alpha1 + alpha2;
    if weighted_alpha == 0.0 {
        return CssColor { kind: ColorKind.Transparent, rgba: 0 };
    }
    // Cancel common alpha for channels only: premultiplication can shift
    // decimal weights below a half-byte tie. Coverage still uses both alphas.
    if (rgba1 & 0xFF) == (rgba2 & 0xFF) {
        alpha1 = weight1;
        alpha2 = weight2;
    }
    let red = css_mix_srgb_channel(rgba1 >> 24, rgba2 >> 24, alpha1, alpha2, linear);
    let green = css_mix_srgb_channel(
        (rgba1 >> 16) & 0xFF, (rgba2 >> 16) & 0xFF, alpha1, alpha2, linear,
    );
    let blue = css_mix_srgb_channel(
        (rgba1 >> 8) & 0xFF, (rgba2 >> 8) & 0xFF, alpha1, alpha2, linear,
    );
    return CssColor {
        kind: ColorKind.Rgba,
        rgba: css_pack_rgba(
            css_clamp_u8_f64(red),
            css_clamp_u8_f64(green),
            css_clamp_u8_f64(blue),
            css_mix_alpha(rgba1, rgba2, weighted_alpha, weight1 + weight2),
        ),
    };
}

// Premultiply Cartesian channels or lightness and chroma, never hue.
fn css_mix_lab_channels(
    c1:         CssColor,
    c2:         CssColor,
    weight1:    f64,
    weight2:    f64,
    space:      ColorMixSpace,
    hue_mode:   HueInterp,
) -> CssColor {
    let rgba1 = if c1.kind == ColorKind.Rgba { c1.rgba } else { 0 };
    let rgba2 = if c2.kind == ColorKind.Rgba { c2.rgba } else { 0 };
    let alpha1 = (rgba1 & 0xFF) * weight1;
    let alpha2 = (rgba2 & 0xFF) * weight2;
    let weighted_alpha = alpha1 + alpha2;
    if weighted_alpha == 0.0 {
        return CssColor { kind: ColorKind.Transparent, rgba: 0 };
    }
    let sum = weight1 + weight2;
    let final_a = css_mix_alpha(rgba1, rgba2, weighted_alpha, sum);
    let uses_d50 = space == ColorMixSpace.Lab || space == ColorMixSpace.Lch;
    let polar = space == ColorMixSpace.Oklch || space == ColorMixSpace.Lch;
    let l1, oa1, ob1 = css_rgba_to_mix_lab(c1, uses_d50);
    let l2, oa2, ob2 = css_rgba_to_mix_lab(c2, uses_d50);

    let ml = (l1 * alpha1 + l2 * alpha2) / weighted_alpha;
    if !polar {
        let ma = (oa1 * alpha1 + oa2 * alpha2) / weighted_alpha;
        let mb = (ob1 * alpha1 + ob2 * alpha2) / weighted_alpha;
        return css_lab_to_rgba(ml, ma, mb, final_a, uses_d50);
    }

    // A fully transparent chromatic stop still contributes its own hue.
    let c1_sq = oa1 * oa1 + ob1 * ob1;
    let c2_sq = oa2 * oa2 + ob2 * ob2;
    let ch1 = if c1_sq > 0.0 { css_f64_pow(c1_sq, 0.5) } else { 0.0 };
    let ch2 = if c2_sq > 0.0 { css_f64_pow(c2_sq, 0.5) } else { 0.0 };
    var h1 = css_atan2_deg(ob1, oa1);
    var h2 = css_atan2_deg(ob2, oa2);
    if ch1 < 1.0e-5 && ch2 >= 1.0e-5 { h1 = h2; }
    else if ch2 < 1.0e-5 && ch1 >= 1.0e-5 { h2 = h1; }
    let mch = (ch1 * alpha1 + ch2 * alpha2) / weighted_alpha;
    let mh = css_interp_hue(h1, h2, weight2 / sum, hue_mode);
    let sn, cs = css_sin_cos_deg(mh);
    return css_lab_to_rgba(ml, mch * cs, mch * sn, final_a, uses_d50);
}

// Resolve a color identifier, whether literal or decoded by the tokenizer.
fn css_color_identifier(name: const u8[:]) -> CssColor, bool {
    if ascii_eq_ignore_case(name, "transparent") {
        return CssColor { kind: ColorKind.Transparent, rgba: 0 }, true;
    }
    if ascii_eq_ignore_case(name, "currentcolor") {
        return CssColor { kind: ColorKind.CurrentColor, rgba: 0 }, true;
    }
    let named, found = lookup_named_color(name);
    return CssColor { kind: ColorKind.Rgba, rgba: named }, found;
}

// Trim trailing trivia without treating escaped slashes or nested /* text
// inside a comment as a new comment boundary. Only scan possible comment tails.
fn css_color_span(raw: const u8[:]) -> const u8[:] {
    let value = css_trim_ws(raw);
    if value.len < 4 || value[value.len - 2] != '*' || value[value.len - 1] != '/' {
        return value;
    }
    var tokenizer = CssTokenizer { .. };
    init_css_tokenizer(tokenizer);
    while tokenizer.pos < value.len {
        let token_end = tokenizer.pos;
        let kind, error = css_next_non_ws(tokenizer, value);
        if error != AnserError.Ok {
            return value[0..0];
        }
        if kind == CssTokKind.Eof {
            return value[..token_end];
        }
    }
    return value;
}

// Keep literal colors on the fast path. Dispatch functions by decoded token name.
recursive fn parse_css_color_depth(raw: const u8[:], prefers_dark: bool, depth: i64) -> CssColor, bool {
    let s = css_color_span(raw);
    guard depth <= 8 && s.len > 0 else { return CssColor { .. }, false; }
    if s[0] == '#' {
        let color, valid = css_parse_hex_color(s[1..s.len]);
        if valid {
            return color, true;
        }
    } else {
        let color, valid = css_color_identifier(s);
        if valid {
            return color, true;
        }
    }

    var tok = CssTokenizer { .. };
    init_css_tokenizer(tok);
    let k, err = css_next_non_ws(tok, s);
    guard err == AnserError.Ok else { return CssColor { .. }, false; }
    if tok.pos == s.len && k == CssTokKind.Hash {
        return css_parse_hex_color(tok.text_buf[..]);
    }
    if tok.pos == s.len && k == CssTokKind.Ident {
        return css_color_identifier(tok.text_buf[..]);
    }
    guard k == CssTokKind.Function else {
        return CssColor { .. }, false;
    }
    if tok.pos < s.len && s[s.len - 1] == ')' {
        if ascii_eq_ignore_case(tok.text_buf[..], "color-mix") {
            return css_parse_color_mix(s[tok.pos..s.len - 1], prefers_dark, depth);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "light-dark") {
            return css_parse_light_dark(s[tok.pos..s.len - 1], prefers_dark, depth);
        }
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "rgb")
        || ascii_eq_ignore_case(tok.text_buf[..], "rgba")
    {
        return css_parse_rgb_func(tok, s, RgbSyntax.Rgb);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "color") {
        let space, space_error = css_next_non_ws(tok, s);
        if space_error != AnserError.Ok || space != CssTokKind.Ident {
            return CssColor { .. }, false;
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "xyz-d50") {
            return css_parse_rgb_func(tok, s, RgbSyntax.XyzD50);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "xyz")
            || ascii_eq_ignore_case(tok.text_buf[..], "xyz-d65")
        {
            return css_parse_rgb_func(tok, s, RgbSyntax.XyzD65);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "prophoto-rgb") {
            return css_parse_rgb_func(tok, s, RgbSyntax.ProPhotoRgb);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "rec2020") {
            return css_parse_rgb_func(tok, s, RgbSyntax.Rec2020);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "a98-rgb") {
            return css_parse_rgb_func(tok, s, RgbSyntax.A98Rgb);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "display-p3") {
            return css_parse_rgb_func(tok, s, RgbSyntax.DisplayP3);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "display-p3-linear") {
            return css_parse_rgb_func(tok, s, RgbSyntax.DisplayP3Linear);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "srgb-linear") {
            return css_parse_rgb_func(tok, s, RgbSyntax.SrgbLinear);
        }
        if ascii_eq_ignore_case(tok.text_buf[..], "srgb") {
            return css_parse_rgb_func(tok, s, RgbSyntax.Srgb);
        }
        return CssColor { .. }, false;
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "hsl")
        || ascii_eq_ignore_case(tok.text_buf[..], "hsla")
    {
        return css_parse_hue_func(tok, s, false);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "hwb") {
        return css_parse_hue_func(tok, s, true);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "lab") {
        return css_parse_lab_func(tok, s, LabSyntax.Lab);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "lch") {
        return css_parse_lab_func(tok, s, LabSyntax.Lch);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "oklab") {
        return css_parse_lab_func(tok, s, LabSyntax.Oklab);
    }
    if ascii_eq_ignore_case(tok.text_buf[..], "oklch") {
        return css_parse_lab_func(tok, s, LabSyntax.Oklch);
    }
    return CssColor { .. }, false;
}

// Parses one color stop with an optional leading or trailing percentage.
recursive fn css_parse_mix_arg(
    raw:          const u8[:],
    prefers_dark: bool = false,
    depth:        i64  = 0,
) -> CssColor, f64, bool, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssColor { .. }, 0.0, false, false; }
    var p0_s: i64 = 0;
    var p0_e: i64 = 0;
    var p1_s: i64 = 0;
    var p1_e: i64 = 0;
    var n:    i64 = 0;
    let slen = s.len;
    var i: i64 = 0;
    while i < slen {
        css_skip_comments(s, i);
        if i >= slen { break; }
        if is_ascii_whitespace(s[i]) {
            i += 1;
            continue;
        }
        if n == 2 {
            return CssColor { .. }, 0.0, false, false;
        }
        let st = i;
        // '+' and '.' end a name or hash, but can belong to a leading percentage.
        let starts_name = s[st] == '#' || css_starts_ident(s, st);
        var d: i64 = 0;
        while i < slen {
            // A hex escape consumes its optional whitespace inside the token.
            if css_is_valid_escape(s, i) {
                i += 1;
                css_skip_escape(s, i);
                continue;
            }
            // Comments separate tokens; nested functions parse their own comments.
            if s[i] == '/' && i + 1 < slen && s[i + 1] == '*' {
                if d == 0 { break; }
                css_skip_comments(s, i);
                continue;
            }
            if s[i] == '(' { d += 1; }
            else if s[i] == ')' && d > 0 { d -= 1; }
            else if d == 0 && is_ascii_whitespace(s[i]) { break; }
            else if d == 0 && starts_name && (s[i] == '+' || s[i] == '.') {
                break;
            }
            i += 1;
            // A percentage or a closed function ends a component even without whitespace.
            if d == 0 && (s[i - 1] == '%' || s[i - 1] == ')') {
                break;
            }
        }
        if n == 0 { p0_s = st; p0_e = i; } else { p1_s = st; p1_e = i; }
        n += 1;
    }
    if n == 1 {
        let c, ok = parse_css_color_depth(s[p0_s..p0_e], prefers_dark, depth + 1);
        return c, 0.0, false, ok;
    }
    guard n == 2 else { return CssColor { .. }, 0.0, false, false; }
    let t0 = s[p0_s..p0_e];
    let t1 = s[p1_s..p1_e];
    // Keep decimal weights at interpolation precision until channel rounding.
    let weight_first = css_starts_number(t0, 0);
    let weight = if weight_first { t0 } else { t1 };
    guard css_starts_number(weight, 0) else { return CssColor { .. }, 0.0, false, false; }
    var position: i64 = 0;
    let percentage, _ = css_consume_number(weight, position);
    guard position + 1 == weight.len && weight[position] == '%'
        && css_is_finite_f32(percentage as f32) else {
        return CssColor { .. }, 0.0, false, false;
    }
    let color_text = if weight_first { t1 } else { t0 };
    let color, valid = parse_css_color_depth(color_text, prefers_dark, depth + 1);
    return color, percentage, true, valid;
}

// Evaluates two-color mixes, defaulting to Oklab when the method is omitted.
//
// Example:
//   inner = "in oklch, red, blue", prefers_dark = false -> mixed sRGB color, true
recursive fn css_parse_color_mix(inner: const u8[:], prefers_dark: bool, depth: i64) -> CssColor, bool {
    var cs: i64[16] = [0; 16];
    var ce: i64[16] = [0; 16];
    let n = css_split_top_commas(inner, cs, ce);
    guard n == 2 || n == 3 else { return CssColor { .. }, false; }

    var space = ColorMixSpace.Oklab;
    var hue_method = HueInterp.Shorter;
    if n == 3 {
        let parsed_space, parsed_hue, valid = css_parse_mix_space(inner[cs[0]..ce[0]]);
        guard valid else { return CssColor { .. }, false; }
        space = parsed_space;
        hue_method = parsed_hue;
    }
    let c1, p1_raw, has_p1, ok1 = css_parse_mix_arg(inner[cs[n - 2]..ce[n - 2]], prefers_dark, depth);
    let c2, p2_raw, has_p2, ok2 = css_parse_mix_arg(inner[cs[n - 1]..ce[n - 1]], prefers_dark, depth);
    guard ok1 && ok2 else { return CssColor { .. }, false; }

    var w1: f64 = 50.0;
    var w2: f64 = 50.0;
    if has_p1 && has_p2 { w1 = p1_raw; w2 = p2_raw; }
    else if has_p1 { w1 = p1_raw; w2 = 100.0 - w1; }
    else if has_p2 { w2 = p2_raw; w1 = 100.0 - w2; }
    // Validate each literal weight before normalizing; their sum may exceed 100%.
    guard w1 >= 0.0 && w1 <= 100.0 && w2 >= 0.0 && w2 <= 100.0 else {
        return CssColor { .. }, false;
    }
    let sum = w1 + w2;
    guard css_is_finite_f64(sum) && sum > 0.0 else { return CssColor { .. }, false; }
    // Keep identity mixes unresolved until the element's final color is known.
    // A longer hue arc can change even identical endpoints.
    if sum >= 100.0 {
        // Normalize equal weights exactly before premultiplication so decimal
        // products cannot round a half-byte alpha down. Keep sub-100% fading.
        if w1 == w2 {
            w1 = 50.0;
            w2 = 50.0;
        }
        if w1 == 0.0 && c2.kind == ColorKind.CurrentColor {
            return c2, true;
        }
        if c1.kind == ColorKind.CurrentColor && (w2 == 0.0
            || (c2.kind == ColorKind.CurrentColor && hue_method != HueInterp.Longer)) {
            return c1, true;
        }
    }
    if space == ColorMixSpace.Srgb || space == ColorMixSpace.SrgbLinear {
        return css_mix_srgb_channels(c1, c2, w1, w2, space == ColorMixSpace.SrgbLinear), true;
    }
    return css_mix_lab_channels(c1, c2, w1, w2, space, hue_method), true;
}

// Evaluates CSS Color 5 `light-dark(<light>, <dark>)`, rejecting if either arm is invalid.
//
// Example:
//   inner = "#111111, #eeeeee", prefers_dark = true -> rgba 0xEEEEEEFF, true
recursive fn css_parse_light_dark(inner: const u8[:], prefers_dark: bool, depth: i64) -> CssColor, bool {
    var cs: i64[16] = [0; 16];
    var ce: i64[16] = [0; 16];
    let n = css_split_top_commas(inner, cs, ce);
    guard n == 2 else { return CssColor { .. }, false; }
    let c1, ok1 = parse_css_color_depth(inner[cs[0]..ce[0]], prefers_dark, depth + 1);
    let c2, ok2 = parse_css_color_depth(inner[cs[1]..ce[1]], prefers_dark, depth + 1);
    guard ok1 && ok2 else { return CssColor { .. }, false; }
    return if prefers_dark { c2 } else { c1 }, true;
}


// Parses a CSS Color 4/5 color (`#rgb`/`#rrggbb`, `rgb/rgba`, `hsl/hsla`, `hwb`,
// `oklab/oklch`, `color-mix(...)`, `light-dark(...)`, named colors, keywords).
//
// Example:
//   raw = "rebeccapurple" -> CssColor { kind: Rgba, rgba: 0x663399FF }, true
fn parse_css_color(raw: const u8[:], prefers_dark: bool = false) -> CssColor, bool {
    return parse_css_color_depth(raw, prefers_dark, 0);
}
