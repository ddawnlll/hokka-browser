// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Known HTML5 tag enum, compile-time u64[3] property bitmasks, and ASCII lookup.

import base.character_encoding.utf8;

enum HtmlTag {
    Unknown,
    A,
    Abbr,
    Address,
    Applet,
    Area,
    Article,
    Aside,
    Audio,
    B,
    Base,
    Basefont,
    Bdi,
    Bdo,
    Bgsound,
    Big,
    Blockquote,
    Body,
    Br,
    Button,
    Canvas,
    Caption,
    Center,
    Cite,
    Code,
    Col,
    Colgroup,
    Data,
    Datalist,
    Dd,
    Del,
    Details,
    Dfn,
    Dialog,
    Dir,
    Div,
    Dl,
    Dt,
    Em,
    Embed,
    Fieldset,
    Figcaption,
    Figure,
    Font,
    Footer,
    Form,
    Frame,
    Frameset,
    H1,
    H2,
    H3,
    H4,
    H5,
    H6,
    Head,
    Header,
    Hgroup,
    Hr,
    Html,
    I,
    Iframe,
    Img,
    Input,
    Ins,
    Kbd,
    Keygen,
    Label,
    Legend,
    Li,
    Link,
    Listing,
    Main,
    Map,
    Mark,
    Marquee,
    Math,
    Menu,
    Meta,
    Meter,
    Nav,
    Nobr,
    Noembed,
    Noframes,
    Noscript,
    Object,
    Ol,
    Optgroup,
    Option,
    Output,
    P,
    Param,
    Picture,
    Plaintext,
    Pre,
    Progress,
    Q,
    Rb,
    Rp,
    Rt,
    Rtc,
    Ruby,
    S,
    Samp,
    Script,
    Search,
    Section,
    Select,
    Slot,
    Small,
    Source,
    Span,
    Strike,
    Strong,
    Style,
    Sub,
    Summary,
    Sup,
    Svg,
    Table,
    Tbody,
    Td,
    Template,
    Textarea,
    Tfoot,
    Th,
    Thead,
    Time,
    Title,
    Tr,
    Track,
    Tt,
    U,
    Ul,
    Var,
    Video,
    Wbr,
    Xmp,
}

const HTML_TAG_COUNT: i64 = 137;

const HTML_TAG_NAMES: const u8[:][137] = [
    "", "a", "abbr", "address", "applet", "area", "article", "aside", "audio", "b",
    "base", "basefont", "bdi", "bdo", "bgsound", "big", "blockquote", "body", "br", "button",
    "canvas", "caption", "center", "cite", "code", "col", "colgroup", "data", "datalist", "dd",
    "del", "details", "dfn", "dialog", "dir", "div", "dl", "dt", "em", "embed",
    "fieldset", "figcaption", "figure", "font", "footer", "form", "frame", "frameset", "h1", "h2",
    "h3", "h4", "h5", "h6", "head", "header", "hgroup", "hr", "html", "i",
    "iframe", "img", "input", "ins", "kbd", "keygen", "label", "legend", "li", "link",
    "listing", "main", "map", "mark", "marquee", "math", "menu", "meta", "meter", "nav",
    "nobr", "noembed", "noframes", "noscript", "object", "ol", "optgroup", "option", "output", "p",
    "param", "picture", "plaintext", "pre", "progress", "q", "rb", "rp", "rt", "rtc",
    "ruby", "s", "samp", "script", "search", "section", "select", "slot", "small", "source",
    "span", "strike", "strong", "style", "sub", "summary", "sup", "svg", "table", "tbody",
    "td", "template", "textarea", "tfoot", "th", "thead", "time", "title", "tr", "track",
    "tt", "u", "ul", "var", "video", "wbr", "xmp",
];

const HTML_TAG_BY_IDX: HtmlTag[137] = [
    HtmlTag.Unknown, HtmlTag.A, HtmlTag.Abbr, HtmlTag.Address, HtmlTag.Applet, HtmlTag.Area,
    HtmlTag.Article, HtmlTag.Aside, HtmlTag.Audio, HtmlTag.B, HtmlTag.Base, HtmlTag.Basefont,
    HtmlTag.Bdi, HtmlTag.Bdo, HtmlTag.Bgsound, HtmlTag.Big, HtmlTag.Blockquote, HtmlTag.Body,
    HtmlTag.Br, HtmlTag.Button, HtmlTag.Canvas, HtmlTag.Caption, HtmlTag.Center, HtmlTag.Cite,
    HtmlTag.Code, HtmlTag.Col, HtmlTag.Colgroup, HtmlTag.Data, HtmlTag.Datalist, HtmlTag.Dd,
    HtmlTag.Del, HtmlTag.Details, HtmlTag.Dfn, HtmlTag.Dialog, HtmlTag.Dir, HtmlTag.Div,
    HtmlTag.Dl, HtmlTag.Dt, HtmlTag.Em, HtmlTag.Embed, HtmlTag.Fieldset, HtmlTag.Figcaption,
    HtmlTag.Figure, HtmlTag.Font, HtmlTag.Footer, HtmlTag.Form, HtmlTag.Frame, HtmlTag.Frameset,
    HtmlTag.H1, HtmlTag.H2, HtmlTag.H3, HtmlTag.H4, HtmlTag.H5, HtmlTag.H6,
    HtmlTag.Head, HtmlTag.Header, HtmlTag.Hgroup, HtmlTag.Hr, HtmlTag.Html, HtmlTag.I,
    HtmlTag.Iframe, HtmlTag.Img, HtmlTag.Input, HtmlTag.Ins, HtmlTag.Kbd, HtmlTag.Keygen,
    HtmlTag.Label, HtmlTag.Legend, HtmlTag.Li, HtmlTag.Link, HtmlTag.Listing, HtmlTag.Main,
    HtmlTag.Map, HtmlTag.Mark, HtmlTag.Marquee, HtmlTag.Math, HtmlTag.Menu, HtmlTag.Meta,
    HtmlTag.Meter, HtmlTag.Nav, HtmlTag.Nobr, HtmlTag.Noembed, HtmlTag.Noframes, HtmlTag.Noscript,
    HtmlTag.Object, HtmlTag.Ol, HtmlTag.Optgroup, HtmlTag.Option, HtmlTag.Output, HtmlTag.P,
    HtmlTag.Param, HtmlTag.Picture, HtmlTag.Plaintext, HtmlTag.Pre, HtmlTag.Progress, HtmlTag.Q,
    HtmlTag.Rb, HtmlTag.Rp, HtmlTag.Rt, HtmlTag.Rtc, HtmlTag.Ruby, HtmlTag.S,
    HtmlTag.Samp, HtmlTag.Script, HtmlTag.Search, HtmlTag.Section, HtmlTag.Select, HtmlTag.Slot,
    HtmlTag.Small, HtmlTag.Source, HtmlTag.Span, HtmlTag.Strike, HtmlTag.Strong, HtmlTag.Style,
    HtmlTag.Sub, HtmlTag.Summary, HtmlTag.Sup, HtmlTag.Svg, HtmlTag.Table, HtmlTag.Tbody,
    HtmlTag.Td, HtmlTag.Template, HtmlTag.Textarea, HtmlTag.Tfoot, HtmlTag.Th, HtmlTag.Thead,
    HtmlTag.Time, HtmlTag.Title, HtmlTag.Tr, HtmlTag.Track, HtmlTag.Tt, HtmlTag.U,
    HtmlTag.Ul, HtmlTag.Var, HtmlTag.Video, HtmlTag.Wbr, HtmlTag.Xmp,
];

inline fn html_tag_idx(tag: HtmlTag) -> i64 {
    return match tag {
        Unknown => 0, A => 1, Abbr => 2, Address => 3, Applet => 4, Area => 5, Article => 6, Aside => 7,
        Audio => 8, B => 9, Base => 10, Basefont => 11, Bdi => 12, Bdo => 13, Bgsound => 14, Big => 15,
        Blockquote => 16, Body => 17, Br => 18, Button => 19, Canvas => 20, Caption => 21, Center => 22,
        Cite => 23, Code => 24, Col => 25, Colgroup => 26, Data => 27, Datalist => 28, Dd => 29, Del => 30,
        Details => 31, Dfn => 32, Dialog => 33, Dir => 34, Div => 35, Dl => 36, Dt => 37, Em => 38,
        Embed => 39, Fieldset => 40, Figcaption => 41, Figure => 42, Font => 43, Footer => 44, Form => 45,
        Frame => 46, Frameset => 47, H1 => 48, H2 => 49, H3 => 50, H4 => 51, H5 => 52, H6 => 53, Head => 54,
        Header => 55, Hgroup => 56, Hr => 57, Html => 58, I => 59, Iframe => 60, Img => 61, Input => 62,
        Ins => 63, Kbd => 64, Keygen => 65, Label => 66, Legend => 67, Li => 68, Link => 69, Listing => 70,
        Main => 71, Map => 72, Mark => 73, Marquee => 74, Math => 75, Menu => 76, Meta => 77, Meter => 78,
        Nav => 79, Nobr => 80, Noembed => 81, Noframes => 82, Noscript => 83, Object => 84, Ol => 85,
        Optgroup => 86, Option => 87, Output => 88, P => 89, Param => 90, Picture => 91, Plaintext => 92,
        Pre => 93, Progress => 94, Q => 95, Rb => 96, Rp => 97, Rt => 98, Rtc => 99, Ruby => 100,
        S => 101, Samp => 102, Script => 103, Search => 104, Section => 105, Select => 106, Slot => 107,
        Small => 108, Source => 109, Span => 110, Strike => 111, Strong => 112, Style => 113, Sub => 114,
        Summary => 115, Sup => 116, Svg => 117, Table => 118, Tbody => 119, Td => 120, Template => 121,
        Textarea => 122, Tfoot => 123, Th => 124, Thead => 125, Time => 126, Title => 127, Tr => 128,
        Track => 129, Tt => 130, U => 131, Ul => 132, Var => 133, Video => 134, Wbr => 135, Xmp => 136,
    };
}

fn html_tag_name(tag: HtmlTag) -> const u8[:] {
    return HTML_TAG_NAMES[html_tag_idx(tag)];
}

// Binary search over alphabetically sorted `HTML_TAG_NAMES[1..137]` using
// ASCII case-insensitive comparison.
fn lookup_html_tag(name: const u8[:]) -> HtmlTag {
    guard name.len >= 1 && name.len <= 10 else {
        return HtmlTag.Unknown;
    }
    var lo: i64 = 1;
    var hi: i64 = HTML_TAG_COUNT - 1;
    while lo <= hi {
        let mid = (lo + hi) >> 1;
        let cand = HTML_TAG_NAMES[mid];
        let min_len = if name.len < cand.len { name.len } else { cand.len };
        var cmp: i64 = 0;
        for i in min_len {
            let a = ascii_lower_byte(name[i]);
            let b = cand[i];
            if a != b {
                cmp = if a < b { -1 } else { 1 };
                break;
            }
        }
        if cmp == 0 {
            if name.len == cand.len {
                return HTML_TAG_BY_IDX[mid];
            }
            cmp = if name.len < cand.len { -1 } else { 1 };
        }
        if cmp < 0 {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    return HtmlTag.Unknown;
}

inline fn tag_is_void(tag: HtmlTag) -> bool {
    return match tag {
        Area, Base, Basefont, Bgsound, Br, Col, Embed, Frame, Hr, Img, Input, Keygen,
        Link, Meta, Param, Source, Track, Wbr => true,
        _ => false,
    };
}

inline fn tag_is_rawtext(tag: HtmlTag) -> bool {
    return match tag {
        Iframe, Noembed, Noframes, Style, Xmp => true,
        _ => false,
    };
}

inline fn tag_is_rcdata(tag: HtmlTag) -> bool {
    return tag == HtmlTag.Title || tag == HtmlTag.Textarea;
}

inline fn tag_is_formatting(tag: HtmlTag) -> bool {
    return match tag {
        A, B, Big, Code, Em, Font, I, Nobr, S, Small, Strike, Strong, Tt, U => true,
        _ => false,
    };
}

// WHATWG 13.2.4.2 "special" HTML elements.
inline fn tag_is_special(tag: HtmlTag) -> bool {
    return match tag {
        Address, Applet, Area, Article, Aside, Base, Basefont, Bgsound, Blockquote, Body,
        Br, Button, Caption, Center, Col, Colgroup, Dd, Details, Dir, Div, Dl, Dt, Embed,
        Fieldset, Figcaption, Figure, Footer, Form, Frame, Frameset, H1, H2, H3, H4, H5, H6,
        Head, Header, Hgroup, Hr, Html, Iframe, Img, Input, Keygen, Li, Link, Listing, Main,
        Marquee, Menu, Meta, Nav, Noembed, Noframes, Noscript, Object, Ol, P, Param,
        Plaintext, Pre, Script, Search, Section, Select, Source, Style, Summary, Table,
        Tbody, Td, Template, Textarea, Tfoot, Th, Thead, Title, Tr, Track, Ul, Wbr, Xmp => true,
        _ => false,
    };
}

inline fn tag_is_heading(tag: HtmlTag) -> bool {
    return match tag {
        H1, H2, H3, H4, H5, H6 => true,
        _ => false,
    };
}

inline fn tag_heading_level(tag: HtmlTag) -> u8 {
    return match tag {
        H1 => 1,
        H2 => 2,
        H3 => 3,
        H4 => 4,
        H5 => 5,
        H6 => 6,
        _ => 0,
    };
}
