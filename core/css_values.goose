// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Typed CSS values, ~125 property LUT, 148 CSS Color 4 named colors,
// iterative calc()/min()/max()/clamp(), and cycle-safe var() expansion.

import std;
import utf8;
import limits;
import atoms;
import css_tokens;

const CUSTOM_PROP_NONE:   u32 = 0xFFFFFFFF;
const MAX_VAR_DEPTH:      i64 = 16;
const MAX_VAR_EXPAND_LEN: i64 = 4096;

enum CssProp {
    Unknown,
    Custom,
    AlignContent,
    AlignItems,
    AlignSelf,
    AspectRatio,
    Background,
    BackgroundColor,
    BackgroundImage,
    BackgroundPosition,
    BackgroundRepeat,
    BackgroundSize,
    Border,
    BorderBlock,
    BorderBlockColor,
    BorderBlockStyle,
    BorderBlockWidth,
    BorderBottom,
    BorderBottomColor,
    BorderBottomLeftRadius,
    BorderBottomRightRadius,
    BorderBottomStyle,
    BorderBottomWidth,
    BorderCollapse,
    BorderColor,
    BorderInline,
    BorderInlineColor,
    BorderInlineStyle,
    BorderInlineWidth,
    BorderLeft,
    BorderLeftColor,
    BorderLeftStyle,
    BorderLeftWidth,
    BorderRadius,
    BorderRight,
    BorderRightColor,
    BorderRightStyle,
    BorderRightWidth,
    BorderSpacing,
    BorderStyle,
    BorderTop,
    BorderTopColor,
    BorderTopLeftRadius,
    BorderTopRightRadius,
    BorderTopStyle,
    BorderTopWidth,
    BorderWidth,
    Bottom,
    BoxShadow,
    BoxSizing,
    Clear,
    Clip,
    ClipPath,
    Color,
    ColorScheme,
    ColumnGap,
    Container,
    ContainerName,
    ContainerType,
    Content,
    Cursor,
    Direction,
    Display,
    Fill,
    Flex,
    FlexBasis,
    FlexDirection,
    FlexFlow,
    FlexGrow,
    FlexShrink,
    FlexWrap,
    Float,
    Font,
    FontFamily,
    FontSize,
    FontStyle,
    FontWeight,
    Gap,
    GridArea,
    GridAutoColumns,
    GridAutoFlow,
    GridAutoRows,
    GridColumn,
    GridColumnEnd,
    GridColumnStart,
    GridRow,
    GridRowEnd,
    GridRowStart,
    GridTemplate,
    GridTemplateAreas,
    GridTemplateColumns,
    GridTemplateRows,
    Height,
    Inset,
    InsetBlock,
    InsetInline,
    JustifyContent,
    JustifyItems,
    JustifySelf,
    Left,
    LetterSpacing,
    LineClamp,
    LineHeight,
    ListStyle,
    ListStyleType,
    Margin,
    MarginBlock,
    MarginBottom,
    MarginInline,
    MarginLeft,
    MarginRight,
    MarginTop,
    Mask,
    MaskImage,
    MaxHeight,
    MaxWidth,
    MinHeight,
    MinWidth,
    ObjectFit,
    ObjectPosition,
    Opacity,
    Order,
    Outline,
    OutlineColor,
    OutlineStyle,
    OutlineWidth,
    Overflow,
    OverflowWrap,
    OverflowX,
    OverflowY,
    Padding,
    PaddingBlock,
    PaddingBottom,
    PaddingInline,
    PaddingLeft,
    PaddingRight,
    PaddingTop,
    PlaceContent,
    PlaceItems,
    PlaceSelf,
    PointerEvents,
    Position,
    Right,
    RowGap,
    Stroke,
    TableLayout,
    TextAlign,
    TextDecoration,
    TextOverflow,
    TextTransform,
    Top,
    Transform,
    UserSelect,
    VerticalAlign,
    Visibility,
    WhiteSpace,
    Width,
    WordBreak,
    ZIndex,
}

const CSS_PROP_COUNT: i64 = 199;

const CSS_PROP_NAMES: const u8[:][199] = [
    "-webkit-line-clamp",
    "-webkit-mask",
    "-webkit-mask-image",
    "align-content",
    "align-items",
    "align-self",
    "aspect-ratio",
    "background",
    "background-color",
    "background-image",
    "background-position",
    "background-repeat",
    "background-size",
    "block-size",
    "border",
    "border-block",
    "border-block-color",
    "border-block-end",
    "border-block-end-color",
    "border-block-end-style",
    "border-block-end-width",
    "border-block-start",
    "border-block-start-color",
    "border-block-start-style",
    "border-block-start-width",
    "border-block-style",
    "border-block-width",
    "border-bottom",
    "border-bottom-color",
    "border-bottom-left-radius",
    "border-bottom-right-radius",
    "border-bottom-style",
    "border-bottom-width",
    "border-collapse",
    "border-color",
    "border-end-end-radius",
    "border-end-start-radius",
    "border-inline",
    "border-inline-color",
    "border-inline-end",
    "border-inline-end-color",
    "border-inline-end-style",
    "border-inline-end-width",
    "border-inline-start",
    "border-inline-start-color",
    "border-inline-start-style",
    "border-inline-start-width",
    "border-inline-style",
    "border-inline-width",
    "border-left",
    "border-left-color",
    "border-left-style",
    "border-left-width",
    "border-radius",
    "border-right",
    "border-right-color",
    "border-right-style",
    "border-right-width",
    "border-spacing",
    "border-start-end-radius",
    "border-start-start-radius",
    "border-style",
    "border-top",
    "border-top-color",
    "border-top-left-radius",
    "border-top-right-radius",
    "border-top-style",
    "border-top-width",
    "border-width",
    "bottom",
    "box-shadow",
    "box-sizing",
    "clear",
    "clip",
    "clip-path",
    "color",
    "color-scheme",
    "column-gap",
    "container",
    "container-name",
    "container-type",
    "content",
    "cursor",
    "direction",
    "display",
    "fill",
    "flex",
    "flex-basis",
    "flex-direction",
    "flex-flow",
    "flex-grow",
    "flex-shrink",
    "flex-wrap",
    "float",
    "font",
    "font-family",
    "font-size",
    "font-style",
    "font-weight",
    "gap",
    "grid-area",
    "grid-auto-columns",
    "grid-auto-flow",
    "grid-auto-rows",
    "grid-column",
    "grid-column-end",
    "grid-column-start",
    "grid-row",
    "grid-row-end",
    "grid-row-start",
    "grid-template",
    "grid-template-areas",
    "grid-template-columns",
    "grid-template-rows",
    "height",
    "inline-size",
    "inset",
    "inset-block",
    "inset-block-end",
    "inset-block-start",
    "inset-inline",
    "inset-inline-end",
    "inset-inline-start",
    "justify-content",
    "justify-items",
    "justify-self",
    "left",
    "letter-spacing",
    "line-clamp",
    "line-height",
    "list-style",
    "list-style-type",
    "margin",
    "margin-block",
    "margin-block-end",
    "margin-block-start",
    "margin-bottom",
    "margin-inline",
    "margin-inline-end",
    "margin-inline-start",
    "margin-left",
    "margin-right",
    "margin-top",
    "mask",
    "mask-image",
    "max-block-size",
    "max-height",
    "max-inline-size",
    "max-width",
    "min-block-size",
    "min-height",
    "min-inline-size",
    "min-width",
    "object-fit",
    "object-position",
    "opacity",
    "order",
    "outline",
    "outline-color",
    "outline-style",
    "outline-width",
    "overflow",
    "overflow-wrap",
    "overflow-x",
    "overflow-y",
    "padding",
    "padding-block",
    "padding-block-end",
    "padding-block-start",
    "padding-bottom",
    "padding-inline",
    "padding-inline-end",
    "padding-inline-start",
    "padding-left",
    "padding-right",
    "padding-top",
    "place-content",
    "place-items",
    "place-self",
    "pointer-events",
    "position",
    "right",
    "row-gap",
    "stroke",
    "table-layout",
    "text-align",
    "text-decoration",
    "text-overflow",
    "text-transform",
    "top",
    "transform",
    "user-select",
    "vertical-align",
    "visibility",
    "white-space",
    "width",
    "word-break",
    "word-wrap",
    "z-index",
];

const CSS_PROP_VALS: CssProp[199] = [
    CssProp.LineClamp,
    CssProp.Mask,
    CssProp.MaskImage,
    CssProp.AlignContent,
    CssProp.AlignItems,
    CssProp.AlignSelf,
    CssProp.AspectRatio,
    CssProp.Background,
    CssProp.BackgroundColor,
    CssProp.BackgroundImage,
    CssProp.BackgroundPosition,
    CssProp.BackgroundRepeat,
    CssProp.BackgroundSize,
    CssProp.Height,
    CssProp.Border,
    CssProp.BorderBlock,
    CssProp.BorderBlockColor,
    CssProp.BorderBottom,
    CssProp.BorderBottomColor,
    CssProp.BorderBottomStyle,
    CssProp.BorderBottomWidth,
    CssProp.BorderTop,
    CssProp.BorderTopColor,
    CssProp.BorderTopStyle,
    CssProp.BorderTopWidth,
    CssProp.BorderBlockStyle,
    CssProp.BorderBlockWidth,
    CssProp.BorderBottom,
    CssProp.BorderBottomColor,
    CssProp.BorderBottomLeftRadius,
    CssProp.BorderBottomRightRadius,
    CssProp.BorderBottomStyle,
    CssProp.BorderBottomWidth,
    CssProp.BorderCollapse,
    CssProp.BorderColor,
    CssProp.BorderBottomRightRadius,
    CssProp.BorderBottomLeftRadius,
    CssProp.BorderInline,
    CssProp.BorderInlineColor,
    CssProp.BorderRight,
    CssProp.BorderRightColor,
    CssProp.BorderRightStyle,
    CssProp.BorderRightWidth,
    CssProp.BorderLeft,
    CssProp.BorderLeftColor,
    CssProp.BorderLeftStyle,
    CssProp.BorderLeftWidth,
    CssProp.BorderInlineStyle,
    CssProp.BorderInlineWidth,
    CssProp.BorderLeft,
    CssProp.BorderLeftColor,
    CssProp.BorderLeftStyle,
    CssProp.BorderLeftWidth,
    CssProp.BorderRadius,
    CssProp.BorderRight,
    CssProp.BorderRightColor,
    CssProp.BorderRightStyle,
    CssProp.BorderRightWidth,
    CssProp.BorderSpacing,
    CssProp.BorderTopRightRadius,
    CssProp.BorderTopLeftRadius,
    CssProp.BorderStyle,
    CssProp.BorderTop,
    CssProp.BorderTopColor,
    CssProp.BorderTopLeftRadius,
    CssProp.BorderTopRightRadius,
    CssProp.BorderTopStyle,
    CssProp.BorderTopWidth,
    CssProp.BorderWidth,
    CssProp.Bottom,
    CssProp.BoxShadow,
    CssProp.BoxSizing,
    CssProp.Clear,
    CssProp.Clip,
    CssProp.ClipPath,
    CssProp.Color,
    CssProp.ColorScheme,
    CssProp.ColumnGap,
    CssProp.Container,
    CssProp.ContainerName,
    CssProp.ContainerType,
    CssProp.Content,
    CssProp.Cursor,
    CssProp.Direction,
    CssProp.Display,
    CssProp.Fill,
    CssProp.Flex,
    CssProp.FlexBasis,
    CssProp.FlexDirection,
    CssProp.FlexFlow,
    CssProp.FlexGrow,
    CssProp.FlexShrink,
    CssProp.FlexWrap,
    CssProp.Float,
    CssProp.Font,
    CssProp.FontFamily,
    CssProp.FontSize,
    CssProp.FontStyle,
    CssProp.FontWeight,
    CssProp.Gap,
    CssProp.GridArea,
    CssProp.GridAutoColumns,
    CssProp.GridAutoFlow,
    CssProp.GridAutoRows,
    CssProp.GridColumn,
    CssProp.GridColumnEnd,
    CssProp.GridColumnStart,
    CssProp.GridRow,
    CssProp.GridRowEnd,
    CssProp.GridRowStart,
    CssProp.GridTemplate,
    CssProp.GridTemplateAreas,
    CssProp.GridTemplateColumns,
    CssProp.GridTemplateRows,
    CssProp.Height,
    CssProp.Width,
    CssProp.Inset,
    CssProp.InsetBlock,
    CssProp.Bottom,
    CssProp.Top,
    CssProp.InsetInline,
    CssProp.Right,
    CssProp.Left,
    CssProp.JustifyContent,
    CssProp.JustifyItems,
    CssProp.JustifySelf,
    CssProp.Left,
    CssProp.LetterSpacing,
    CssProp.LineClamp,
    CssProp.LineHeight,
    CssProp.ListStyle,
    CssProp.ListStyleType,
    CssProp.Margin,
    CssProp.MarginBlock,
    CssProp.MarginBottom,
    CssProp.MarginTop,
    CssProp.MarginBottom,
    CssProp.MarginInline,
    CssProp.MarginRight,
    CssProp.MarginLeft,
    CssProp.MarginLeft,
    CssProp.MarginRight,
    CssProp.MarginTop,
    CssProp.Mask,
    CssProp.MaskImage,
    CssProp.MaxHeight,
    CssProp.MaxHeight,
    CssProp.MaxWidth,
    CssProp.MaxWidth,
    CssProp.MinHeight,
    CssProp.MinHeight,
    CssProp.MinWidth,
    CssProp.MinWidth,
    CssProp.ObjectFit,
    CssProp.ObjectPosition,
    CssProp.Opacity,
    CssProp.Order,
    CssProp.Outline,
    CssProp.OutlineColor,
    CssProp.OutlineStyle,
    CssProp.OutlineWidth,
    CssProp.Overflow,
    CssProp.OverflowWrap,
    CssProp.OverflowX,
    CssProp.OverflowY,
    CssProp.Padding,
    CssProp.PaddingBlock,
    CssProp.PaddingBottom,
    CssProp.PaddingTop,
    CssProp.PaddingBottom,
    CssProp.PaddingInline,
    CssProp.PaddingRight,
    CssProp.PaddingLeft,
    CssProp.PaddingLeft,
    CssProp.PaddingRight,
    CssProp.PaddingTop,
    CssProp.PlaceContent,
    CssProp.PlaceItems,
    CssProp.PlaceSelf,
    CssProp.PointerEvents,
    CssProp.Position,
    CssProp.Right,
    CssProp.RowGap,
    CssProp.Stroke,
    CssProp.TableLayout,
    CssProp.TextAlign,
    CssProp.TextDecoration,
    CssProp.TextOverflow,
    CssProp.TextTransform,
    CssProp.Top,
    CssProp.Transform,
    CssProp.UserSelect,
    CssProp.VerticalAlign,
    CssProp.Visibility,
    CssProp.WhiteSpace,
    CssProp.Width,
    CssProp.WordBreak,
    CssProp.OverflowWrap,
    CssProp.ZIndex,
];

fn css_cmp_ascii_lower(raw: const u8[:], lower_target: const u8[:]) -> i32 {
    let n = if raw.len < lower_target.len { raw.len } else { lower_target.len };
    for i in n {
        let a = ascii_lower_byte(raw[i]);
        let b = lower_target[i];
        if a < b { return -1; }
        if a > b { return 1; }
    }
    if raw.len < lower_target.len { return -1; }
    if raw.len > lower_target.len { return 1; }
    return 0;
}

const CSS_PROP_LO: i16[27] = [
    3, 7, 72, 83, -1, 85, 99, 114, 115, 123, -1, 126, 132, -1,
    153, 165, -1, 181, 183, 184, 191, 192, 194, -1, -1, 198, 0,
];
const CSS_PROP_HI: i16[27] = [
    6, 71, 82, 84, -1, 98, 113, 114, 122, 125, -1, 131, 152, -1,
    164, 180, -1, 182, 183, 190, 191, 193, 197, -1, -1, 198, 2,
];

fn lookup_css_prop(name: const u8[:]) -> CssProp {
    let nlen = name.len;
    guard nlen >= 3 else { return CssProp.Unknown; }
    let b0 = name[0];
    if b0 == '-' && name[1] == '-' {
        return CssProp.Custom;
    }
    let lb0 = b0 | 0x20;
    let bucket: i64 = if b0 == '-' {
        26
    } else if lb0 >= 'a' && lb0 <= 'z' {
        lb0 - 'a'
    } else {
        return CssProp.Unknown;
    };
    var lo: i64 = CSS_PROP_LO[bucket];
    if lo < 0 { return CssProp.Unknown; }
    var hi: i64 = CSS_PROP_HI[bucket];
    while lo <= hi {
        let mid = lo + ((hi - lo) >> 1);
        let cmp = css_cmp_ascii_lower(name, CSS_PROP_NAMES[mid]);
        if cmp == 0 { return CSS_PROP_VALS[mid]; }
        if cmp < 0 { hi = mid - 1; } else { lo = mid + 1; }
    }
    return CssProp.Unknown;
}

enum CssWide {
    None,
    Initial,
    Inherit,
    Unset,
    Revert,
}

enum CssDisplay {
    Inline,
    Block,
    InlineBlock,
    Flex,
    InlineFlex,
    Grid,
    InlineGrid,
    Table,
    InlineTable,
    TableRow,
    TableCell,
    TableRowGroup,
    TableHeaderGroup,
    TableFooterGroup,
    TableColumn,
    TableColumnGroup,
    TableCaption,
    ListItem,
    Contents,
    FlowRoot,
    None,
}

enum CssVisibility {
    Visible,
    Hidden,
    Collapse,
}

enum CssPosition {
    Static,
    Relative,
    Absolute,
    Fixed,
    Sticky,
}

enum CssBoxSizing {
    ContentBox,
    BorderBox,
}

enum CssOverflow {
    Visible,
    Hidden,
    Clip,
    Scroll,
    Auto,
}

enum CssFloat {
    None,
    Left,
    Right,
}

enum CssClear {
    None,
    Left,
    Right,
    Both,
}

enum CssFlexDir {
    Row,
    RowReverse,
    Column,
    ColumnReverse,
}

enum CssFlexWrap {
    Nowrap,
    Wrap,
    WrapReverse,
}

enum CssAlign {
    Auto,
    Normal,
    Stretch,
    Start,
    End,
    Center,
    FlexStart,
    FlexEnd,
    Baseline,
    SpaceBetween,
    SpaceAround,
    SpaceEvenly,
}

enum CssJustify {
    Normal,
    Start,
    End,
    Center,
    FlexStart,
    FlexEnd,
    Left,
    Right,
    SpaceBetween,
    SpaceAround,
    SpaceEvenly,
    Stretch,
}

enum CssBorderStyle {
    None,
    Hidden,
    Dotted,
    Dashed,
    Solid,
    Double,
    Groove,
    Ridge,
    Inset,
    Outset,
}

enum CssFontStyle {
    Normal,
    Italic,
    Oblique,
}

enum CssTextAlign {
    Start,
    End,
    Left,
    Right,
    Center,
    Justify,
}

enum CssVerticalAlign {
    Baseline,
    Top,
    Middle,
    Bottom,
}

enum CssTextTransform {
    None,
    Capitalize,
    Uppercase,
    Lowercase,
}

enum CssWhiteSpace {
    Normal,
    Nowrap,
    Pre,
    PreWrap,
    PreLine,
    BreakSpaces,
}

enum CssCursor {
    Auto,
    Default,
    Pointer,
    Text,
    Move,
    NotAllowed,
    Wait,
    Crosshair,
    Grab,
    Grabbing,
    None,
}

const TEXT_DECO_NONE:         u8 = 0;
const TEXT_DECO_UNDERLINE:    u8 = 1 << 0;
const TEXT_DECO_LINE_THROUGH: u8 = 1 << 1;
const TEXT_DECO_OVERLINE:     u8 = 1 << 2;

// CSS Fonts Level 4 §4.5 `@font-face` unicode-range bucket classification.
const FONT_URANGE_ALL:      u8 = 0;
const FONT_URANGE_LATIN:    u8 = 1;
const FONT_URANGE_CYRILLIC: u8 = 2;
const FONT_URANGE_OTHER:    u8 = 3;

struct CssFontFace {
    family_hash:    u32  = 0,
    weight:         u16  = 400,
    italic:         bool = false,
    urange:         u8   = FONT_URANGE_ALL,
    size_adjust:    f32  = 1.0,
    url_start:      u32  = 0,
    url_len:        u32  = 0,
    base_url_start: u32  = 0,
    base_url_len:   u32  = 0,
}

enum CssPointerEvents {
    Auto,
    None,
}

enum CssObjectFit {
    Fill,
    Contain,
    Cover,
    None,
    ScaleDown,
}

enum CssBgSize {
    Auto,
    Cover,
    Contain,
    Fill,
    Length,
}

enum CssBgRepeat {
    Repeat,
    NoRepeat,
    RepeatX,
    RepeatY,
}

enum CssGridAutoFlow {
    Row,
    Column,
}

enum CssGridAutoRepeat {
    None,
    AutoFill,
    AutoFit,
}

enum CssColorScheme {
    Normal,
    Light,
    Dark,
    LightDark,
}

enum CssContainerType {
    Normal,
    InlineSize,
    Size,
}

enum CssSvgPaintKind {
    Unset,
    None,
    Color,
}

enum CssTextOverflow {
    Clip,
    Ellipsis,
}

enum CssDirection {
    Ltr,
    Rtl,
}

enum CssWordBreak {
    Normal,
    BreakAll,
    KeepAll,
    BreakWord,
}

enum CssListStyleType {
    Disc,
    Circle,
    Square,
    Decimal,
    None,
}

enum CssOverflowWrap {
    Normal,
    BreakWord,
    Anywhere,
}

const GRAD_NONE: u32 = 0xFFFFFFFF;

struct CssGradient {
    is_radial:  bool   = false,
    angle_deg:  f32    = 180.0,
    stop_count: u8     = 0,
    stop_rgba:  u32[8] = [0; 8],
    stop_pos:   f32[8] = [0.0; 8],
}

struct CssTransform {
    tx_px:      f32  = 0.0,
    ty_px:      f32  = 0.0,
    tx_pct:     f32  = 0.0,
    ty_pct:     f32  = 0.0,
    rotate_deg: f32  = 0.0,
    scale_zero: bool = false,
}

enum LengthKind {
    Auto,
    None,
    Px,
    Percent,
    CalcLinear,
    CalcExpr,
    MinContent,
    MaxContent,
    FitContent,
    Fr,
}

struct CssLength {
    kind:     LengthKind = LengthKind.Auto,
    val:      f32        = 0.0,
    pct:      f32        = 0.0,
    expr_idx: u32        = 0,
}

enum CalcOp {
    Px,
    Pct,
    Add,
    Sub,
    Mul,
    Div,
    Min,
    Max,
    Clamp,
}

struct CalcNode {
    op:  CalcOp = CalcOp.Px,
    val: f32    = 0.0,
    a:   u32    = 0,
    b:   u32    = 0,
    c:   u32    = 0,
}

struct UnitCtx {
    font_size_px:      f32  = 16.0,
    root_font_size_px: f32  = 16.0,
    vw_px:             f32  = 1280.0,
    vh_px:             f32  = 800.0,
    prefers_dark:      bool = false,
}

enum ColorKind {
    Rgba,
    CurrentColor,
    Transparent,
}

struct CssColor {
    kind: ColorKind = ColorKind.Transparent,
    rgba: u32       = 0,
}

struct CustomPropEntry {
    parent_prev: u32  = CUSTOM_PROP_NONE,
    root_next:   u32  = CUSTOM_PROP_NONE,
    owner_node:  u32  = NODE_NONE,
    name_hash:   u32  = 0,
    name_start:  u32  = 0,
    name_len:    u32  = 0,
    val_start:   u32  = 0,
    val_len:     u32  = 0,
    invalid:     bool = false,
    no_inherit:  bool = false,
}

fn css_trim_ws(s: const u8[:]) -> const u8[:] {
    let n = s.len;
    var a: i64 = 0;
    while a < n && is_ascii_whitespace(s[a]) { a += 1; }
    var b = n;
    while b > a && is_ascii_whitespace(s[b - 1]) { b -= 1; }
    return s[a..b];
}

// Only tokenize potential priorities. Comments and whitespace separate tokens,
// and escapes in the final identifier are decoded by the existing tokenizer.
fn css_strip_important(raw: const u8[:]) -> const u8[:], bool {
    let value = css_trim_ws(raw);
    var position: i64 = 0;
    while position < value.len && value[position] != '!' {
        position += 1;
    }
    if value.len - position < 10 {
        return value, false;
    }

    var tokenizer = CssTokenizer { .. };
    var prefix_end: i64 = 0;
    var marker: i64 = 0;
    var previous_bang = false;
    var important = false;
    while true {
        let kind, error = css_next_non_ws(tokenizer, value);
        if error != AnserError.Ok {
            return value, false;
        }
        if kind == CssTokKind.Eof {
            break;
        }
        important = previous_bang && kind == CssTokKind.Ident
            && ascii_eq_ignore_case(tokenizer.text_buf[0..tokenizer.text_buf.len], "important");
        previous_bang = kind == CssTokKind.Delim && tokenizer.delim == '!';
        if previous_bang {
            marker = prefix_end;
        }
        prefix_end = tokenizer.end_pos;
    }
    if important {
        return value[0..marker], true;
    }
    return value, false;
}

fn parse_css_wide(raw: const u8[:]) -> CssWide {
    let s = css_trim_ws(raw);
    let n = s.len;
    if n < 5 || n > 7 { return CssWide.None; }
    let b0 = s[0] | 0x20;
    if n == 7 && b0 == 'i' {
        if ascii_eq_ignore_case(s, "initial") { return CssWide.Initial; }
        if ascii_eq_ignore_case(s, "inherit") { return CssWide.Inherit; }
    } else if n == 5 && b0 == 'u' {
        if ascii_eq_ignore_case(s, "unset") { return CssWide.Unset; }
    } else if n == 6 && b0 == 'r' {
        if ascii_eq_ignore_case(s, "revert") { return CssWide.Revert; }
    }
    return CssWide.None;
}

fn css_next_non_ws(tok: CssTokenizer&, s: const u8[:]) -> CssTokKind, AnserError {
    while true {
        let k, err = next_css_token(tok, s);
        guard err == AnserError.Ok else { return CssTokKind.Eof, err; }
        if k != CssTokKind.Whitespace { return k, AnserError.Ok; }
    }
    return CssTokKind.Eof, AnserError.Ok;
}

fn css_fabs(x: f32) -> f32 {
    if x < 0.0 { return -x; }
    return x;
}

fn css_is_finite_f32(x: f32) -> bool {
    return x == x && x >= -3.4e38 && x <= 3.4e38;
}

// Split on comma tokens, not punctuation inside comments, strings or URLs.
fn css_split_top_commas(raw: const u8[:], starts: i64[16]&, ends: i64[16]&) -> i64 {
    var tokenizer = CssTokenizer { .. };
    init_css_tokenizer(tokenizer);
    var count: i64 = 0;
    var segment_start: i64 = 0;
    var depth: i64 = 0;
    while count < 15 {
        // End each value before trailing comments and whitespace, not inside it.
        let value_end = tokenizer.pos;
        let kind, error = css_next_non_ws(tokenizer, raw);
        if error != AnserError.Ok {
            return 0;
        }
        if kind == CssTokKind.Eof {
            starts[count] = segment_start;
            ends[count] = value_end;
            return count + 1;
        }
        if kind == CssTokKind.Function || kind == CssTokKind.LParen {
            depth += 1;
        } else if kind == CssTokKind.RParen && depth > 0 {
            depth -= 1;
        } else if kind == CssTokKind.Comma && depth == 0 {
            starts[count] = segment_start;
            ends[count] = value_end;
            count += 1;
            segment_start = tokenizer.pos;
        }
    }
    starts[count] = segment_start;
    ends[count] = raw.len;
    return count + 1;
}
