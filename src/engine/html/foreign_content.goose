// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Foreign-content (SVG and MathML) name/namespace adjustments and integration
// point predicates for HTML5 tree construction.

import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;

const SVG_TAG_LOWER: const u8[:][37] = [
    "altglyph", "altglyphdef", "altglyphitem", "animatecolor", "animatemotion",
    "animatetransform", "clippath", "feblend", "fecolormatrix", "fecomponenttransfer",
    "fecomposite", "feconvolvematrix", "fediffuselighting", "fedisplacementmap",
    "fedistantlight", "fedropshadow", "feflood", "fefunca", "fefuncb", "fefuncg",
    "fefuncr", "fegaussianblur", "feimage", "femerge", "femergenode", "femorphology",
    "feoffset", "fepointlight", "fespecularlighting", "fespotlight", "fetile",
    "feturbulence", "foreignobject", "glyphref", "lineargradient", "radialgradient",
    "textpath",
];

const SVG_TAG_ADJUSTED: const u8[:][37] = [
    "altGlyph", "altGlyphDef", "altGlyphItem", "animateColor", "animateMotion",
    "animateTransform", "clipPath", "feBlend", "feColorMatrix", "feComponentTransfer",
    "feComposite", "feConvolveMatrix", "feDiffuseLighting", "feDisplacementMap",
    "feDistantLight", "feDropShadow", "feFlood", "feFuncA", "feFuncB", "feFuncG",
    "feFuncR", "feGaussianBlur", "feImage", "feMerge", "feMergeNode", "feMorphology",
    "feOffset", "fePointLight", "feSpecularLighting", "feSpotLight", "feTile",
    "feTurbulence", "foreignObject", "glyphRef", "linearGradient", "radialGradient",
    "textPath",
];

const SVG_ATTR_LOWER: const u8[:][58] = [
    "attributename", "attributetype", "basefrequency", "baseprofile", "calcmode",
    "clippathunits", "diffuseconstant", "edgemode", "filterunits", "glyphref",
    "gradienttransform", "gradientunits", "kernelmatrix", "kernelunitlength",
    "keypoints", "keysplines", "keytimes", "lengthadjust", "limitingconeangle",
    "markerheight", "markerunits", "markerwidth", "maskcontentunits", "maskunits",
    "numoctaves", "pathlength", "patterncontentunits", "patterntransform",
    "patternunits", "pointsatx", "pointsaty", "pointsatz", "preservealpha",
    "preserveaspectratio", "primitiveunits", "refx", "refy", "repeatcount",
    "repeatdur", "requiredextensions", "requiredfeatures", "specularconstant",
    "specularexponent", "spreadmethod", "startoffset", "stddeviation", "stitchtiles",
    "surfacescale", "systemlanguage", "tablevalues", "targetx", "targety",
    "textlength", "viewbox", "viewtarget", "xchannelselector", "ychannelselector",
    "zoomandpan",
];

const SVG_ATTR_ADJUSTED: const u8[:][58] = [
    "attributeName", "attributeType", "baseFrequency", "baseProfile", "calcMode",
    "clipPathUnits", "diffuseConstant", "edgeMode", "filterUnits", "glyphRef",
    "gradientTransform", "gradientUnits", "kernelMatrix", "kernelUnitLength",
    "keyPoints", "keySplines", "keyTimes", "lengthAdjust", "limitingConeAngle",
    "markerHeight", "markerUnits", "markerWidth", "maskContentUnits", "maskUnits",
    "numOctaves", "pathLength", "patternContentUnits", "patternTransform",
    "patternUnits", "pointsAtX", "pointsAtY", "pointsAtZ", "preserveAlpha",
    "preserveAspectRatio", "primitiveUnits", "refX", "refY", "repeatCount",
    "repeatDur", "requiredExtensions", "requiredFeatures", "specularConstant",
    "specularExponent", "spreadMethod", "startOffset", "stdDeviation", "stitchTiles",
    "surfaceScale", "systemLanguage", "tableValues", "targetX", "targetY",
    "textLength", "viewBox", "viewTarget", "xChannelSelector", "yChannelSelector",
    "zoomAndPan",
];

const FOREIGN_BREAKOUT_TAGS: const u8[:][44] = [
    "b", "big", "blockquote", "body", "br", "center", "code", "dd", "div", "dl",
    "dt", "em", "embed", "h1", "h2", "h3", "h4", "h5", "h6", "head", "hr", "i",
    "img", "li", "listing", "menu", "meta", "nobr", "ol", "p", "pre", "ruby",
    "s", "small", "span", "strong", "strike", "sub", "sup", "table", "tt", "u",
    "ul", "var",
];

fn adjust_svg_tag_name(lower_name: const u8[:]) -> const u8[:] {
    for i in 37 {
        if SVG_TAG_LOWER[i] == lower_name {
            return SVG_TAG_ADJUSTED[i];
        }
    }
    return lower_name;
}

fn adjust_svg_attr_name(lower_name: const u8[:]) -> const u8[:] {
    for i in 58 {
        if SVG_ATTR_LOWER[i] == lower_name {
            return SVG_ATTR_ADJUSTED[i];
        }
    }
    return lower_name;
}

fn adjust_mathml_attr_name(lower_name: const u8[:]) -> const u8[:] {
    if lower_name == "definitionurl" {
        return "definitionURL";
    }
    return lower_name;
}

// Adjusts foreign attribute prefix/namespace into `(local_name, AttrNamespace)`.
//
// Example:
//   lower_name = "xlink:href" -> returns "href", AttrNamespace.XLink
fn adjust_foreign_attr_ns(lower_name: const u8[:]) -> const u8[:], AttrNamespace {
    if lower_name == "xlink:actuate" { return "actuate", AttrNamespace.XLink; }
    if lower_name == "xlink:arcrole" { return "arcrole", AttrNamespace.XLink; }
    if lower_name == "xlink:href" { return "href", AttrNamespace.XLink; }
    if lower_name == "xlink:role" { return "role", AttrNamespace.XLink; }
    if lower_name == "xlink:show" { return "show", AttrNamespace.XLink; }
    if lower_name == "xlink:title" { return "title", AttrNamespace.XLink; }
    if lower_name == "xlink:type" { return "type", AttrNamespace.XLink; }
    if lower_name == "xml:lang" { return "lang", AttrNamespace.Xml; }
    if lower_name == "xml:space" { return "space", AttrNamespace.Xml; }
    if lower_name == "xmlns" { return "xmlns", AttrNamespace.Xmlns; }
    if lower_name == "xmlns:xlink" { return "xlink", AttrNamespace.Xmlns; }
    return lower_name, AttrNamespace.None;
}

fn is_mathml_text_integration_point(ns: Namespace, tag_name: const u8[:]) -> bool {
    guard ns == Namespace.MathMl else { return false; }
    return tag_name == "mi"
        || tag_name == "mo"
        || tag_name == "mn"
        || tag_name == "ms"
        || tag_name == "mtext";
}

fn is_html_integration_point(doc: const Engine&, node_id: u32) -> bool {
    guard node_id < doc.nodes.len else { return false; }
    let nd = doc.nodes[node_id];
    let name = node_tag_name(doc, node_id);
    if nd.ns == Namespace.Svg {
        return name == "foreignObject" || name == "desc" || name == "title";
    }
    if nd.ns == Namespace.MathMl && name == "annotation-xml" {
        let enc, ok = get_attr(doc, node_id, ATTR_ENCODING);
        if ok {
            return ascii_eq_ignore_case(enc, "text/html")
                || ascii_eq_ignore_case(enc, "application/xhtml+xml");
        }
    }
    return false;
}

fn is_foreign_breakout_tag(lower_name: const u8[:]) -> bool {
    for i in 44 {
        if FOREIGN_BREAKOUT_TAGS[i] == lower_name {
            return true;
        }
    }
    return false;
}
