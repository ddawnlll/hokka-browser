// ============================================================================
// host/v8-host/src/dom_api.js — Web IDL DOM & Events backed by Goose handles
// ============================================================================
//
// WHY
//   Provides the Web IDL prototype hierarchy (EventTarget, Node, Document,
//   DocumentType, DocumentFragment, CharacterData, Text, Comment, Element,
//   HTMLElement, NodeList, HTMLCollection, DOMException, Event, CustomEvent)
//   over Hokka's authoritative Goose Indexed DOM with zero shadow DOM [M:HANDLE].
//
// WHAT
//   - Every DOM node wrapper stores only its 64-bit Goose handle (`__h`).
//   - Tree structure, attributes, and text live in Goose (`__hk_*` FFI calls).
//   - Implements WHATWG DOM pre-insertion/replace validity, live NodeList /
//     HTMLCollection proxies, DOMImplementation, and full DOM Event dispatch.
//
// MONOGRAPH   [M:Y8] [M:M3] [M:HANDLE] [M:DISPATCH_SM]
// ============================================================================
(function(g) {
  'use strict';

  const HTML_NS = 'http://www.w3.org/1999/xhtml';
  const XML_NS = 'http://www.w3.org/XML/1998/namespace';
  const XMLNS_NS = 'http://www.w3.org/2000/xmlns/';

  // Goose node kind constants (mirror core/types.goose).
  const K_DOC = 0, K_ELEM = 1, K_TEXT = 2, K_COMMENT = 3, K_DOCTYPE = 4, K_FRAG = 5, K_PI = 6;

  // --- DevTools Caller Location & Null-Origin Tracking ("null nereden geldi") [M:M3] ---
  function _parseCallerLoc(stackStr) {
    if (!stackStr) return { source: '', line: 0, col: 0 };
    const lines = String(stackStr).split('\n');
    for (let i = 1; i < lines.length; i++) {
      const ln = lines[i].trim();
      if (!ln || ln.indexOf('hokka:dom_api.js') !== -1 || ln.indexOf('hokka:url_api.js') !== -1) {
        continue;
      }
      let m = ln.match(/\((.+):(\d+):(\d+)\)$/);
      if (!m) m = ln.match(/^at\s+(.+):(\d+):(\d+)$/);
      if (m) {
        let src = m[1];
        if (src === '<anonymous>') src = '';
        return { source: src, line: Number(m[2]) || 0, col: Number(m[3]) || 0 };
      }
    }
    return { source: '', line: 0, col: 0 };
  }

  function _recordNullOrigin(expr) {
    if (typeof __hk_record_null_origin !== 'function') return;
    const loc = _parseCallerLoc((new Error()).stack);
    __hk_record_null_origin(String(expr), loc.source, loc.line, loc.col);
  }

