// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS length unit conversion and calc()/min()/max()/clamp() math evaluator.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.css.tokenizer;
import engine.css.values;

fn css_is_container_pct_unit(unit: const u8[:]) -> bool {
    return ascii_eq_ignore_case(unit, "cqw")
        || ascii_eq_ignore_case(unit, "cqi")
        || ascii_eq_ignore_case(unit, "cqh")
        || ascii_eq_ignore_case(unit, "cqb")
        || ascii_eq_ignore_case(unit, "cqmin")
        || ascii_eq_ignore_case(unit, "cqmax");
}

fn css_unit_to_px(val: f32, unit: const u8[:], uctx: UnitCtx) -> f32, bool {
    if ascii_eq_ignore_case(unit, "px") { return val, true; }
    if ascii_eq_ignore_case(unit, "em") { return val * uctx.font_size_px, true; }
    if ascii_eq_ignore_case(unit, "rem") { return val * uctx.root_font_size_px, true; }
    if ascii_eq_ignore_case(unit, "vw")
        || ascii_eq_ignore_case(unit, "svw")
        || ascii_eq_ignore_case(unit, "lvw")
        || ascii_eq_ignore_case(unit, "dvw")
    {
        return val * uctx.vw_px / 100.0, true;
    }
    if ascii_eq_ignore_case(unit, "vh")
        || ascii_eq_ignore_case(unit, "svh")
        || ascii_eq_ignore_case(unit, "lvh")
        || ascii_eq_ignore_case(unit, "dvh")
    {
        return val * uctx.vh_px / 100.0, true;
    }
    if ascii_eq_ignore_case(unit, "vmin")
        || ascii_eq_ignore_case(unit, "svmin")
        || ascii_eq_ignore_case(unit, "lvmin")
        || ascii_eq_ignore_case(unit, "dvmin")
    {
        let m = if uctx.vw_px < uctx.vh_px { uctx.vw_px } else { uctx.vh_px };
        return val * m / 100.0, true;
    }
    if ascii_eq_ignore_case(unit, "vmax")
        || ascii_eq_ignore_case(unit, "svmax")
        || ascii_eq_ignore_case(unit, "lvmax")
        || ascii_eq_ignore_case(unit, "dvmax")
    {
        let m = if uctx.vw_px > uctx.vh_px { uctx.vw_px } else { uctx.vh_px };
        return val * m / 100.0, true;
    }
    if ascii_eq_ignore_case(unit, "pt") { return val * (96.0 / 72.0), true; }
    if ascii_eq_ignore_case(unit, "pc") { return val * 16.0, true; }
    if ascii_eq_ignore_case(unit, "in") { return val * 96.0, true; }
    if ascii_eq_ignore_case(unit, "cm") { return val * (96.0 / 2.54), true; }
    if ascii_eq_ignore_case(unit, "mm") { return val * (96.0 / 25.4), true; }
    if ascii_eq_ignore_case(unit, "q") { return val * (96.0 / 101.6), true; }
    if ascii_eq_ignore_case(unit, "ch") {
        return val * uctx.font_size_px * 0.62, true;
    }
    if ascii_eq_ignore_case(unit, "ex") {
        return val * uctx.font_size_px * 0.5, true;
    }
    if ascii_eq_ignore_case(unit, "lh") { return val * uctx.font_size_px * 1.2, true; }
    if ascii_eq_ignore_case(unit, "rlh") { return val * uctx.root_font_size_px * 1.2, true; }
    return 0.0, false;
}

enum CalcValKind {
    Number,
    Linear,
    Expr,
}

struct CalcVal {
    kind:     CalcValKind = CalcValKind.Number,
    px:       f32         = 0.0,
    pct:      f32         = 0.0,
    has_px:   bool        = false,
    has_pct:  bool        = false,
    node_idx: u32         = 0,
}

enum MathOp {
    LParen,
    FuncCalc,
    FuncMin,
    FuncMax,
    FuncClamp,
    Add,
    Sub,
    Mul,
    Div,
}

fn calc_materialize(v: CalcVal, nodes: CalcNode[>..]&) -> u32 {
    if v.kind == CalcValKind.Expr { return v.node_idx; }
    if v.kind == CalcValKind.Number || (v.has_px && !v.has_pct) {
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: CalcOp.Px, val: v.px });
        return idx;
    }
    if v.has_pct && !v.has_px {
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: CalcOp.Pct, val: v.pct });
        return idx;
    }
    let a = nodes.len as! u32;
    nodes.push(CalcNode { op: CalcOp.Px, val: v.px });
    let b = nodes.len as! u32;
    nodes.push(CalcNode { op: CalcOp.Pct, val: v.pct });
    let c = nodes.len as! u32;
    nodes.push(CalcNode { op: CalcOp.Add, a: a, b: b });
    return c;
}

fn calc_apply_binary(op: MathOp, lhs: CalcVal, rhs: CalcVal, nodes: CalcNode[>..]&) -> CalcVal, bool {
    if op == MathOp.Add || op == MathOp.Sub {
        let sgn: f32 = if op == MathOp.Sub { -1.0 } else { 1.0 };
        if lhs.kind == CalcValKind.Number && rhs.kind == CalcValKind.Number {
            return CalcVal { kind: CalcValKind.Number, px: lhs.px + rhs.px * sgn }, true;
        }
        guard lhs.kind != CalcValKind.Number && rhs.kind != CalcValKind.Number else {
            return CalcVal { .. }, false;
        }
        if lhs.kind == CalcValKind.Linear && rhs.kind == CalcValKind.Linear {
            return CalcVal {
                kind:    CalcValKind.Linear,
                px:      lhs.px + rhs.px * sgn,
                pct:     lhs.pct + rhs.pct * sgn,
                has_px:  lhs.has_px || rhs.has_px,
                has_pct: lhs.has_pct || rhs.has_pct,
            }, true;
        }
        let na = calc_materialize(lhs, nodes);
        let nb = calc_materialize(rhs, nodes);
        let cop = if op == MathOp.Sub { CalcOp.Sub } else { CalcOp.Add };
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: cop, a: na, b: nb });
        return CalcVal { kind: CalcValKind.Expr, node_idx: idx }, true;
    }

    if op == MathOp.Mul {
        if lhs.kind == CalcValKind.Number && rhs.kind == CalcValKind.Number {
            return CalcVal { kind: CalcValKind.Number, px: lhs.px * rhs.px }, true;
        }
        guard lhs.kind == CalcValKind.Number || rhs.kind == CalcValKind.Number else {
            return CalcVal { .. }, false;
        }
        let scalar = if lhs.kind == CalcValKind.Number { lhs.px } else { rhs.px };
        let target = if lhs.kind == CalcValKind.Number { rhs } else { lhs };
        if target.kind == CalcValKind.Linear {
            return CalcVal {
                kind:    CalcValKind.Linear,
                px:      target.px * scalar,
                pct:     target.pct * scalar,
                has_px:  target.has_px,
                has_pct: target.has_pct,
            }, true;
        }
        let na = calc_materialize(target, nodes);
        let ns = nodes.len as! u32;
        nodes.push(CalcNode { op: CalcOp.Px, val: scalar });
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: CalcOp.Mul, a: na, b: ns });
        return CalcVal { kind: CalcValKind.Expr, node_idx: idx }, true;
    }

    // Division: right operand must be a non-zero number.
    guard rhs.kind == CalcValKind.Number && rhs.px != 0.0 else {
        return CalcVal { .. }, false;
    }
    if lhs.kind == CalcValKind.Number {
        return CalcVal { kind: CalcValKind.Number, px: lhs.px / rhs.px }, true;
    }
    if lhs.kind == CalcValKind.Linear {
        return CalcVal {
            kind:    CalcValKind.Linear,
            px:      lhs.px / rhs.px,
            pct:     lhs.pct / rhs.px,
            has_px:  lhs.has_px,
            has_pct: lhs.has_pct,
        }, true;
    }
    let na = calc_materialize(lhs, nodes);
    let ns = nodes.len as! u32;
    nodes.push(CalcNode { op: CalcOp.Px, val: rhs.px });
    let idx = nodes.len as! u32;
    nodes.push(CalcNode { op: CalcOp.Div, a: na, b: ns });
    return CalcVal { kind: CalcValKind.Expr, node_idx: idx }, true;
}

fn calc_reduce_func(
    fop:   MathOp,
    argc:  i64,
    vals:  CalcVal[..64]&,
    nodes: CalcNode[>..]&,
) -> bool {
    guard argc >= 1 && vals.len >= argc else { return false; }
    if fop == MathOp.FuncCalc { return argc == 1; }
    if fop == MathOp.FuncClamp && argc != 3 { return false; }

    let base = vals.len - argc;
    var all_num = true;
    var all_px = true;
    var all_pct = true;
    var any_num = false;
    for i in argc {
        let v = vals[base + i];
        if v.kind == CalcValKind.Number {
            any_num = true;
            all_px = false;
            all_pct = false;
        } else if v.kind == CalcValKind.Linear {
            all_num = false;
            if v.has_pct { all_px = false; }
            if v.has_px { all_pct = false; }
        } else {
            all_num = false;
            all_px = false;
            all_pct = false;
        }
    }
    // Disallow mixing bare unitless numbers with lengths inside min/max/clamp.
    guard !(any_num && !all_num) else { return false; }

    if all_num || all_px || all_pct {
        var res = vals[base];
        if fop == MathOp.FuncClamp {
            let lo = if all_pct { vals[base].pct } else { vals[base].px };
            let mid = if all_pct { vals[base + 1].pct } else { vals[base + 1].px };
            let hi = if all_pct { vals[base + 2].pct } else { vals[base + 2].px };
            let upper = if mid < hi { mid } else { hi };
            let cl = if lo > upper { lo } else { upper };
            if all_pct {
                res = CalcVal { kind: CalcValKind.Linear, pct: cl, has_pct: true };
            } else if all_px {
                res = CalcVal { kind: CalcValKind.Linear, px: cl, has_px: true };
            } else {
                res = CalcVal { kind: CalcValKind.Number, px: cl };
            }
        } else {
            var acc = if all_pct { vals[base].pct } else { vals[base].px };
            for i in 1..argc {
                let x = if all_pct { vals[base + i].pct } else { vals[base + i].px };
                if fop == MathOp.FuncMin && x < acc { acc = x; }
                if fop == MathOp.FuncMax && x > acc { acc = x; }
            }
            if all_pct {
                res = CalcVal { kind: CalcValKind.Linear, pct: acc, has_pct: true };
            } else if all_px {
                res = CalcVal { kind: CalcValKind.Linear, px: acc, has_px: true };
            } else {
                res = CalcVal { kind: CalcValKind.Number, px: acc };
            }
        }
        while vals.len > base { vals.pop(); }
        vals.push(res);
        return true;
    }

    // Mixed `%` and `px` -> emit compact CalcNode subtree into `nodes`.
    if fop == MathOp.FuncClamp {
        let na = calc_materialize(vals[base], nodes);
        let nb = calc_materialize(vals[base + 1], nodes);
        let nc = calc_materialize(vals[base + 2], nodes);
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: CalcOp.Clamp, a: na, b: nb, c: nc });
        while vals.len > base { vals.pop(); }
        vals.push(CalcVal { kind: CalcValKind.Expr, node_idx: idx });
        return true;
    }

    var acc_idx = calc_materialize(vals[base], nodes);
    let cop = if fop == MathOp.FuncMin { CalcOp.Min } else { CalcOp.Max };
    for i in 1..argc {
        let ni = calc_materialize(vals[base + i], nodes);
        let idx = nodes.len as! u32;
        nodes.push(CalcNode { op: cop, a: acc_idx, b: ni });
        acc_idx = idx;
    }
    while vals.len > base { vals.pop(); }
    vals.push(CalcVal { kind: CalcValKind.Expr, node_idx: acc_idx });
    return true;
}

fn math_op_prec(op: MathOp) -> i32 {
    if op == MathOp.Mul || op == MathOp.Div { return 2; }
    if op == MathOp.Add || op == MathOp.Sub { return 1; }
    return 0;
}

fn math_is_open(op: MathOp) -> bool {
    return op == MathOp.LParen
        || op == MathOp.FuncCalc
        || op == MathOp.FuncMin
        || op == MathOp.FuncMax
        || op == MathOp.FuncClamp;
}

fn calc_pop_ops(
    min_prec: i32,
    ops:      MathOp[..64]&,
    vals:     CalcVal[..64]&,
    nodes:    CalcNode[>..]&,
) -> bool {
    while ops.len > 0 {
        let top = ops[ops.len - 1];
        if math_is_open(top) || math_op_prec(top) < min_prec { break; }
        ops.pop();
        guard vals.len >= 2 else { return false; }
        let rhs = vals[vals.len - 1];
        vals.pop();
        let lhs = vals[vals.len - 1];
        vals.pop();
        let res, ok = calc_apply_binary(top, lhs, rhs, nodes);
        guard ok else { return false; }
        vals.push(res);
    }
    return true;
}

fn eval_css_math_expr(
    raw:   const u8[:],
    uctx:  UnitCtx,
    nodes: CalcNode[>..]&,
) -> CalcVal, bool {
    var tok = CssTokenizer { .. };
    init_css_tokenizer(tok);

    var ops:          MathOp[..64]  = [];
    var vals:         CalcVal[..64] = [];
    var func_arities: u8[..16]      = [];
    var expect_val = true;
    var root_closed = false;

    while true {
        let k, err = css_next_non_ws(tok, raw);
        guard err == AnserError.Ok else { return CalcVal { .. }, false; }
        if k == CssTokKind.Eof { break; }
        guard !root_closed else { return CalcVal { .. }, false; }

        if expect_val {
            if k == CssTokKind.Function {
                let fn_name = tok.text_buf[..];
                var fop = MathOp.FuncCalc;
                if ascii_eq_ignore_case(fn_name, "calc") { fop = MathOp.FuncCalc; }
                else if ascii_eq_ignore_case(fn_name, "min") { fop = MathOp.FuncMin; }
                else if ascii_eq_ignore_case(fn_name, "max") { fop = MathOp.FuncMax; }
                else if ascii_eq_ignore_case(fn_name, "clamp") { fop = MathOp.FuncClamp; }
                else { return CalcVal { .. }, false; }
                guard ops.len < 64 && func_arities.len < 16 else { return CalcVal { .. }, false; }
                ops.push(fop);
                func_arities.push(1);
                continue;
            }
            if k == CssTokKind.LParen {
                guard ops.len < 64 else { return CalcVal { .. }, false; }
                ops.push(MathOp.LParen);
                continue;
            }
            if k == CssTokKind.Number {
                guard vals.len < 64 else { return CalcVal { .. }, false; }
                vals.push(CalcVal { kind: CalcValKind.Number, px: tok.num_val });
                expect_val = false;
                continue;
            }
            if k == CssTokKind.Percentage {
                guard vals.len < 64 else { return CalcVal { .. }, false; }
                vals.push(CalcVal {
                    kind:    CalcValKind.Linear,
                    pct:     tok.num_val,
                    has_pct: true,
                });
                expect_val = false;
                continue;
            }
            if k == CssTokKind.Dimension {
                if css_is_container_pct_unit(tok.unit_buf[..]) {
                    guard vals.len < 64 else { return CalcVal { .. }, false; }
                    vals.push(CalcVal {
                        kind:    CalcValKind.Linear,
                        pct:     tok.num_val,
                        has_pct: true,
                    });
                    expect_val = false;
                    continue;
                }
                let px, uok = css_unit_to_px(tok.num_val, tok.unit_buf[..], uctx);
                guard uok && vals.len < 64 else { return CalcVal { .. }, false; }
                vals.push(CalcVal {
                    kind:   CalcValKind.Linear,
                    px:     px,
                    has_px: true,
                });
                expect_val = false;
                continue;
            }
            return CalcVal { .. }, false;
        }

        if k == CssTokKind.Delim {
            var op = MathOp.Add;
            if tok.delim == '+' { op = MathOp.Add; }
            else if tok.delim == '-' { op = MathOp.Sub; }
            else if tok.delim == '*' { op = MathOp.Mul; }
            else if tok.delim == '/' { op = MathOp.Div; }
            else { return CalcVal { .. }, false; }
            guard calc_pop_ops(math_op_prec(op), ops, vals, nodes) else {
                return CalcVal { .. }, false;
            }
            guard ops.len < 64 else { return CalcVal { .. }, false; }
            ops.push(op);
            expect_val = true;
            continue;
        }

        if k == CssTokKind.Comma {
            guard calc_pop_ops(1, ops, vals, nodes) else { return CalcVal { .. }, false; }
            guard ops.len > 0 && ops[ops.len - 1] != MathOp.LParen
                && ops[ops.len - 1] != MathOp.FuncCalc
                && func_arities.len > 0
            else {
                return CalcVal { .. }, false;
            }
            let fi = func_arities.len - 1;
            guard func_arities[fi] < 32 else { return CalcVal { .. }, false; }
            func_arities[fi] += 1;
            expect_val = true;
            continue;
        }

        if k == CssTokKind.RParen {
            guard calc_pop_ops(1, ops, vals, nodes) else { return CalcVal { .. }, false; }
            guard ops.len > 0 && math_is_open(ops[ops.len - 1]) else {
                return CalcVal { .. }, false;
            }
            let open = ops[ops.len - 1];
            ops.pop();
            if open != MathOp.LParen {
                guard func_arities.len > 0 else { return CalcVal { .. }, false; }
                let argc: i64 = func_arities[func_arities.len - 1];
                func_arities.pop();
                guard calc_reduce_func(open, argc, vals, nodes) else {
                    return CalcVal { .. }, false;
                }
            }
            if ops.len == 0 { root_closed = true; }
            expect_val = false;
            continue;
        }

        return CalcVal { .. }, false;
    }

    guard !expect_val && calc_pop_ops(1, ops, vals, nodes) else {
        return CalcVal { .. }, false;
    }
    guard ops.len == 0 && vals.len == 1 else { return CalcVal { .. }, false; }
    return vals[0], true;
}

// Parses a CSS length/percentage/sizing keyword or math expression (`calc`/`min`/`max`/`clamp`).
//
// Example:
//   raw = "calc(100% - 2rem)" -> CalcLinear { val: -32.0, pct: 100.0 }, true
fn parse_css_length(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> CssLength, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssLength { .. }, false; }

    if ascii_eq_ignore_case(s, "auto") {
        return CssLength { kind: LengthKind.Auto }, true;
    }
    if ascii_eq_ignore_case(s, "none") {
        return CssLength { kind: LengthKind.None }, true;
    }
    if ascii_eq_ignore_case(s, "min-content") {
        return CssLength { kind: LengthKind.MinContent }, true;
    }
    if ascii_eq_ignore_case(s, "max-content") {
        return CssLength { kind: LengthKind.MaxContent }, true;
    }
    if ascii_eq_ignore_case(s, "fit-content") {
        return CssLength { kind: LengthKind.FitContent }, true;
    }

    // Fast zero-stack path for plain numbers, percentages, and ASCII dimensions
    // (handles >99% of CSS lengths without spinning up a CssTokenizer data stack).
    let fnum, funit, fpct, fok = css_fast_parse_num_unit(s);
    if fok {
        if fpct {
            return CssLength { kind: LengthKind.Percent, pct: fnum }, true;
        }
        if funit.len == 0 {
            guard fnum == 0.0 else { return CssLength { .. }, false; }
            return CssLength { kind: LengthKind.Px, val: 0.0 }, true;
        }
        if ascii_eq_ignore_case(funit, "fr") {
            return CssLength { kind: LengthKind.Fr, val: fnum }, true;
        }
        if css_is_container_pct_unit(funit) {
            return CssLength { kind: LengthKind.Percent, pct: fnum }, true;
        }
        let px, uok = css_unit_to_px(fnum, funit, uctx);
        guard uok else { return CssLength { .. }, false; }
        return CssLength { kind: LengthKind.Px, val: px }, true;
    }

    // Only invoke the math evaluator when `s` looks like a CSS math function.
    var has_lparen = false;
    for b in s {
        if b == '(' { has_lparen = true; break; }
    }
    if has_lparen {
        let orig_len = calc_nodes.len;
        let cv, ok = eval_css_math_expr(s, uctx, calc_nodes);
        if !ok || cv.kind == CalcValKind.Number {
            while calc_nodes.len > orig_len { calc_nodes.pop(); }
            return CssLength { .. }, false;
        }
        if cv.kind == CalcValKind.Expr {
            return CssLength { kind: LengthKind.CalcExpr, expr_idx: cv.node_idx }, true;
        }
        if cv.has_pct && !cv.has_px {
            return CssLength { kind: LengthKind.Percent, pct: cv.pct }, true;
        }
        if cv.has_px && !cv.has_pct {
            return CssLength { kind: LengthKind.Px, val: cv.px }, true;
        }
        return CssLength { kind: LengthKind.CalcLinear, val: cv.px, pct: cv.pct }, true;
    }

    var tok = CssTokenizer { .. };
    init_css_tokenizer(tok);
    let k, err = css_next_non_ws(tok, s);
    guard err == AnserError.Ok else { return CssLength { .. }, false; }

    let tail, terr = css_next_non_ws(tok, s);
    guard terr == AnserError.Ok && tail == CssTokKind.Eof else {
        return CssLength { .. }, false;
    }

    if k == CssTokKind.Number {
        guard tok.num_val == 0.0 else { return CssLength { .. }, false; }
        return CssLength { kind: LengthKind.Px, val: 0.0 }, true;
    }
    if k == CssTokKind.Percentage {
        return CssLength { kind: LengthKind.Percent, pct: tok.num_val }, true;
    }
    if k == CssTokKind.Dimension {
        if ascii_eq_ignore_case(tok.unit_buf[..], "fr") {
            return CssLength { kind: LengthKind.Fr, val: tok.num_val }, true;
        }
        let px, uok = css_unit_to_px(tok.num_val, tok.unit_buf[..], uctx);
        guard uok else { return CssLength { .. }, false; }
        return CssLength { kind: LengthKind.Px, val: px }, true;
    }
    return CssLength { .. }, false;
}

struct CalcEvalFrame {
    idx:   u32 = 0,
    stage: u8  = 0,
    va:    f32 = 0.0,
    vb:    f32 = 0.0,
}

// Iteratively resolves a `CssLength` (including `CalcExpr` arenas) against `basis_px`.
fn eval_calc_length(calc_nodes: const CalcNode[:], len: CssLength, basis_px: f32) -> f32 {
    if len.kind == LengthKind.Px { return len.val; }
    if len.kind == LengthKind.Percent { return len.pct * basis_px / 100.0; }
    if len.kind == LengthKind.CalcLinear { return len.val + len.pct * basis_px / 100.0; }
    guard len.kind == LengthKind.CalcExpr && len.expr_idx < calc_nodes.len else { return 0.0; }

    var stack: CalcEvalFrame[..64] = [];
    stack.push(CalcEvalFrame { idx: len.expr_idx, stage: 0 });
    var last_val: f32 = 0.0;

    while stack.len > 0 {
        let top = stack.len - 1;
        let idx = stack[top].idx;
        if idx >= calc_nodes.len {
            stack.pop();
            last_val = 0.0;
            continue;
        }
        let nd = calc_nodes[idx];
        if nd.op == CalcOp.Px {
            last_val = nd.val;
            stack.pop();
            continue;
        }
        if nd.op == CalcOp.Pct {
            last_val = nd.val * basis_px / 100.0;
            stack.pop();
            continue;
        }
        if stack[top].stage == 0 {
            stack[top].stage = 1;
            if stack.len < 64 {
                stack.push(CalcEvalFrame { idx: nd.a, stage: 0 });
            } else {
                stack.pop();
                last_val = 0.0;
            }
            continue;
        }
        if stack[top].stage == 1 {
            stack[top].va = last_val;
            stack[top].stage = 2;
            if stack.len < 64 {
                stack.push(CalcEvalFrame { idx: nd.b, stage: 0 });
            } else {
                stack.pop();
                last_val = 0.0;
            }
            continue;
        }
        if nd.op == CalcOp.Clamp && stack[top].stage == 2 {
            stack[top].vb = last_val;
            stack[top].stage = 3;
            if stack.len < 64 {
                stack.push(CalcEvalFrame { idx: nd.c, stage: 0 });
            } else {
                stack.pop();
                last_val = 0.0;
            }
            continue;
        }

        let a = stack[top].va;
        let b = if nd.op == CalcOp.Clamp { stack[top].vb } else { last_val };
        let c = last_val;
        stack.pop();

        match nd.op {
            Add => { last_val = a + b; },
            Sub => { last_val = a - b; },
            Mul => { last_val = a * b; },
            Div => { last_val = if b == 0.0 { 0.0 } else { a / b }; },
            Min => { last_val = if a < b { a } else { b }; },
            Max => { last_val = if a > b { a } else { b }; },
            Clamp => {
                let hi = if b < c { b } else { c };
                last_val = if a > hi { a } else { hi };
            },
            _ => { last_val = 0.0; },
        }
    }
    return last_val;
}
