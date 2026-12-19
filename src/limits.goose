// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Core sentinels, resource limits, error codes, and DOM/HTML enums.

const NODE_NONE: u32 = 0xFFFFFFFF;
const ATOM_NONE: u32 = 0xFFFFFFFF;

enum AnserError {
    Ok,
    NodeLimitExceeded,
    AttrLimitExceeded,
    TextLimitExceeded,
    AtomLimitExceeded,
    TokenLimitExceeded,
    DepthLimitExceeded,
    InvalidSelector,
    SelectorLimitExceeded,
    CssLimitExceeded,
    FetchError,
    DisplayLimitExceeded,
    GfxError,
    LayoutLimitExceeded,
}

enum QuirksMode {
    NoQuirks,
    LimitedQuirks,
    Quirks,
}

enum ScriptingMode {
    Disabled,
    Enabled,
}

enum Namespace {
    Html,
    Svg,
    MathMl,
}

enum AttrNamespace {
    None,
    XLink,
    Xml,
    Xmlns,
}

enum NodeKind {
    Document,
    DocumentFragment,
    Doctype,
    Element,
    Text,
    Comment,
}

struct SandboxLimits {
    max_nodes:              u32 = 262144,
    max_attrs:              u32 = 524288,
    max_text_bytes:         u32 = 33554432,
    max_atoms:              u32 = 65536,
    max_depth:              u32 = 512,
    max_tokens:             u32 = 1048576,
    max_css_rules:          u32 = 65536,
    max_css_decls:          u32 = 262144,
    max_css_bytes:          u32 = 8388608,
    max_stylesheets:        u32 = 32,
    max_import_depth:       u32 = 4,
    max_display_cmds:       u32 = 131072,
    max_display_text_bytes: u32 = 8388608,
    max_layout_boxes:       u32 = 262144,
    max_layout_lines:       u32 = 262144,
    max_layout_runs:        u32 = 524288,
}

fn anser_error_name(err: AnserError) -> const u8[:] {
    match err {
        Ok => { return "Ok"; },
        NodeLimitExceeded => { return "NodeLimitExceeded"; },
        AttrLimitExceeded => { return "AttrLimitExceeded"; },
        TextLimitExceeded => { return "TextLimitExceeded"; },
        AtomLimitExceeded => { return "AtomLimitExceeded"; },
        TokenLimitExceeded => { return "TokenLimitExceeded"; },
        DepthLimitExceeded => { return "DepthLimitExceeded"; },
        InvalidSelector => { return "InvalidSelector"; },
        SelectorLimitExceeded => { return "SelectorLimitExceeded"; },
        CssLimitExceeded => { return "CssLimitExceeded"; },
        FetchError => { return "FetchError"; },
        DisplayLimitExceeded => { return "DisplayLimitExceeded"; },
        GfxError => { return "GfxError"; },
        LayoutLimitExceeded => { return "LayoutLimitExceeded"; },
    }
}
