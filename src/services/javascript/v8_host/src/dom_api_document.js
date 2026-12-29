  // --- DOMImplementation & Document ---
  class DOMImplementation {
    constructor(doc) { this._doc = doc; }
    hasFeature() { return true; }
    createDocumentType(qualifiedName, publicId, systemId) {
      if (arguments.length < 3) throw new TypeError("Failed to execute 'createDocumentType': 3 arguments required");
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid doctype name: ${qn}`);
      const h = __hk_create_node(K_DOCTYPE, qn, qn);
      const dt = wrapHandle(h, this._doc);
      dt._publicId = String(publicId);
      dt._systemId = String(systemId);
      return dt;
    }
    createHTMLDocument(title) {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = true;
      doc._contentType = 'text/html';
      doc.appendChild(doc.implementation.createDocumentType('html', '', ''));
      const html = doc.createElement('html');
      const head = doc.createElement('head');
      if (arguments.length > 0 && title !== undefined) {
        const t = doc.createElement('title');
        t.textContent = String(title);
        head.appendChild(t);
      }
      const body = doc.createElement('body');
      html.appendChild(head);
      html.appendChild(body);
      doc.appendChild(html);
      return doc;
    }
    createDocument(namespace, qualifiedName, doctype = null) {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = false;
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      doc._contentType = ns === HTML_NS ? 'application/xhtml+xml' : 'application/xml';
      if (doctype !== null && doctype !== undefined) {
        if (!(doctype instanceof DocumentType)) throw new TypeError('parameter 3 is not of type DocumentType');
        doc.appendChild(doctype);
      }
      const qn = (qualifiedName === null || qualifiedName === undefined) ? '' : String(qualifiedName);
      if (qn.length > 0) {
        doc.appendChild(doc.createElementNS(ns, qn));
      }
      return doc;
    }
  }

  // --- DOMParser (WHATWG DOM Parsing §DOMParser) ---
  // Parses a string into a new Document. The XML path is a small well-formed
  // parser (elements, attributes, text, comments, PIs, CDATA, doctype);
  // the HTML path reuses the fragment parser behind innerHTML.
  function _xmlDecodeEntities(text) {
    return String(text).replace(/&(#x[0-9a-fA-F]+|#[0-9]+|amp|lt|gt|quot|apos);/g,
      (_m, ref) => {
        if (ref.startsWith('#x')) return String.fromCodePoint(parseInt(ref.slice(2), 16));
        if (ref.startsWith('#')) return String.fromCodePoint(parseInt(ref.slice(1), 10));
        return { amp: '&', lt: '<', gt: '>', quot: '"', apos: "'" }[ref] || _m;
      });
  }
  function _parserErrorDocument(doc) {
    // A malformed parse may already have appended a root element; replace it
    // with the parsererror root rather than violating the one-element rule.
    while (doc.firstChild) doc.removeChild(doc.firstChild);
    const root = doc.createElementNS(null, 'parsererror');
    doc.appendChild(root);
    return doc;
  }
  function _parseXmlInto(doc, source) {
    const src = String(source);
    const stack = [doc];
    const top = () => stack[stack.length - 1];
    let i = 0;
    const n = src.length;
    const voidHint = false;
    while (i < n) {
      if (src.startsWith('<!--', i)) {
        const end = src.indexOf('-->', i + 4);
        if (end < 0) return false;
        top().appendChild(doc.createComment(src.slice(i + 4, end)));
        i = end + 3;
      } else if (src.startsWith('<![CDATA[', i)) {
        const end = src.indexOf(']]>', i + 9);
        if (end < 0) return false;
        const cd = doc.createCDATASection(src.slice(i + 9, end));
        top().appendChild(cd);
        i = end + 3;
      } else if (src.startsWith('<?', i)) {
        const end = src.indexOf('?>', i + 2);
        if (end < 0) return false;
        const body = src.slice(i + 2, end);
        const tm = /^([^\s?]+)([\s\S]*)$/.exec(body);
        if (!tm) return false;
        top().appendChild(doc.createProcessingInstruction(tm[1], tm[2].trim()));
        i = end + 2;
      } else if (src.startsWith('<!', i)) {
        const end = src.indexOf('>', i + 2);
        if (end < 0) return false;
        const inner = src.slice(i + 2, end).trim();
        const dm = /^DOCTYPE\s+(\S+)/i.exec(inner);
        if (dm) {
          try { top().appendChild(doc.implementation.createDocumentType(dm[1], '', '')); } catch (_e) { return false; }
        }
        i = end + 1;
      } else if (src.startsWith('</', i)) {
        const end = src.indexOf('>', i + 2);
        if (end < 0) return false;
        const name = src.slice(i + 2, end).trim();
        if (!name || stack.length <= 1) return false;
        const cur = top();
        const curName = cur._prefix ? (cur._prefix + ':' + cur._localName) : cur._localName;
        if (curName !== name) return false;
        stack.pop();
        i = end + 1;
      } else if (src[i] === '<') {
        const end = src.indexOf('>', i + 1);
        if (end < 0) return false;
        let body = src.slice(i + 1, end);
        const selfClose = /\/\s*$/.test(body);
        if (selfClose) body = body.replace(/\/\s*$/, '');
        const nm = /^([^\s/>]+)([\s\S]*)$/.exec(body.trim());
        if (!nm) return false;
        const qn = nm[1];
        let prefix = null, local = qn;
        const colon = qn.indexOf(':');
        if (colon >= 0) { prefix = qn.slice(0, colon); local = qn.slice(colon + 1); }
        let el;
        try {
          el = prefix ? doc.createElementNS(null, qn) : doc.createElement(qn);
        } catch (_e) { return false; }
        const attrStr = nm[2] || '';
        const are = /([^\s=/>"']+)(?:\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s"'=<>`]+)))?/g;
        let am;
        while ((am = are.exec(attrStr)) !== null) {
          const av = am[2] !== undefined ? am[2] : (am[3] !== undefined ? am[3] : (am[4] || ''));
          try { el.setAttribute(am[1], _xmlDecodeEntities(av)); } catch (_e) { return false; }
        }
        top().appendChild(el);
        if (!selfClose) stack.push(el);
        i = end + 1;
      } else {
        const next = src.indexOf('<', i);
        const text = src.slice(i, next < 0 ? n : next);
        if (text) top().appendChild(doc.createTextNode(_xmlDecodeEntities(text)));
        i = next < 0 ? n : next;
      }
    }
    if (stack.length !== 1) return false;
    return true;
  }
  class DOMParser {
    parseFromString(source, mimeType) {
      if (arguments.length < 2) {
        throw new TypeError("Failed to execute 'parseFromString': 2 arguments required");
      }
      const text = `${source}`;
      const contentType = `${mimeType}`;
      if (contentType === 'text/html') {
        const dh = __hk_create_node(K_DOC, '', '');
        const doc = wrapHandle(dh, null);
        doc._isHtml = true;
        doc._contentType = 'text/html';
        const html = doc.createElement('html');
        const head = doc.createElement('head');
        const body = doc.createElement('body');
        html.appendChild(head);
        html.appendChild(body);
        doc.appendChild(html);
        body.innerHTML = text;
        return doc;
      }
      if (contentType === 'application/xml' || contentType === 'text/xml' ||
          contentType === 'application/xhtml+xml' || contentType === 'image/svg+xml') {
        const dh = __hk_create_node(K_DOC, '', '');
        const doc = wrapHandle(dh, null);
        doc._isHtml = false;
        doc._contentType = contentType;
        if (!_parseXmlInto(doc, text)) return _parserErrorDocument(doc);
        return doc;
      }
      throw new TypeError(`DOMParser: unsupported MIME type ${contentType}`);
    }
  }

  let _readyState = 'loading';
  // FontFaceSet backing store for document.fonts (CSS Fonts 4 §4.5).
  // Hokka registers @font-face bytes natively in Goose (css.goose) and has no
  // JS FontFace objects yet, so the set is honestly empty: no entries are
  // fabricated and load()/check() never claim a font is available. `ready`
  // still resolves at load completion, which is exactly what the ~190
  // `document.fonts.ready.then(...)` WPT files need to register subtests.
  const _fontFaceSetFonts = new Set();
  let _fontFaceSetReadyPromise = null;
  let _fontFaceSetReadyResolve = null;
  function _fontFaceSetStatus() {
    return _readyState === 'complete' ? 'loaded' : 'loading';
  }
  function _ensureFontFaceSetReadyPromise() {
    if (!_fontFaceSetReadyPromise) {
      if (_readyState === 'complete') {
        _fontFaceSetReadyPromise = Promise.resolve(_mainFontFaceSet);
      } else {
        _fontFaceSetReadyPromise = new Promise((resolve) => { _fontFaceSetReadyResolve = resolve; });
      }
    }
    return _fontFaceSetReadyPromise;
  }
  function _resolveFontFaceSetReady() {
    if (_fontFaceSetReadyResolve) {
      const resolveReady = _fontFaceSetReadyResolve;
      _fontFaceSetReadyResolve = null;
      resolveReady(_mainFontFaceSet);
    } else if (!_fontFaceSetReadyPromise) {
      _fontFaceSetReadyPromise = Promise.resolve(_mainFontFaceSet);
    }
  }
  class FontFaceSet extends EventTarget {
    constructor() {
      super();
      // CSS Fonts 4: FontFaceSet has no public constructor (only via
      // document.fonts / CSSFontFaceRule). `_mainFontFaceSet` constructs its
      // one instance through an internal token; direct `new FontFaceSet()`
      // throws TypeError as in Chromium.
      if (!this._hokkaInternalConstruction) {
        throw new TypeError("Failed to construct 'FontFaceSet': Illegal constructor");
      }
    }
    get status() { return _fontFaceSetStatus(); }
    get ready() { return _ensureFontFaceSetReadyPromise(); }
    get size() { return _fontFaceSetFonts.size; }
    add(fontFace) {
      // No FontFace implementation exists to register; keep the set empty
      // rather than fabricating a loaded face. Spec callers pass a FontFace.
      if (fontFace === null || fontFace === undefined) {
        throw domEx('TypeError', "Failed to execute 'add' on 'FontFaceSet': parameter 1 is not of type 'FontFace'");
      }
      return this;
    }
    delete(fontFace) {
      if (fontFace === null || fontFace === undefined) {
        throw domEx('TypeError', "Failed to execute 'delete' on 'FontFaceSet': parameter 1 is not of type 'FontFace'");
      }
      return false;
    }
    clear() { return this; }
    has(fontFace) { return _fontFaceSetFonts.has(fontFace); }
    check(font, text) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'check' on 'FontFaceSet': 1 argument required");
      // Without JS FontFace loading, no web font can be confirmed available;
      // generic/system families are not web fonts, so false is honest here.
      return false;
    }
    load(font, text) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'load' on 'FontFaceSet': 1 argument required");
      return Promise.resolve([]);
    }
    forEach(callback, thisArg) {
      if (typeof callback !== 'function') throw new TypeError("Failed to execute 'forEach' on 'FontFaceSet': parameter 1 is not of type 'Function'");
      _fontFaceSetFonts.forEach((value) => { callback.call(thisArg, value, value, this); });
    }
    entries() { return _fontFaceSetFonts.entries(); }
    keys() { return _fontFaceSetFonts.keys(); }
    values() { return _fontFaceSetFonts.values(); }
    [Symbol.iterator]() { return _fontFaceSetFonts[Symbol.iterator](); }
    get onloading() { return this._onloading || null; }
    set onloading(handler) { this._onloading = handler; }
    get onloadingdone() { return this._onloadingdone || null; }
    set onloadingdone(handler) { this._onloadingdone = handler; }
    get onloadingerror() { return this._onloadingerror || null; }
    set onloadingerror(handler) { this._onloadingerror = handler; }
  }
  const _mainFontFaceSet = Object.create(FontFaceSet.prototype);
  _mainFontFaceSet._hokkaInternalConstruction = true;
  _mainFontFaceSet._listeners = null;
  const _docUrl = __hk_doc_url() || 'about:blank';
  // Cookie jar preserving per-cookie attributes for Depo snapshot.
  const _cookieMap = new Map();
  function _setCookieStr(raw) {
    const parts = String(raw).split(';');
    const nv = (parts[0] || '').trim();
    if (!nv) return;
    const eq = nv.indexOf('=');
    const name = eq >= 0 ? nv.slice(0, eq).trim() : '';
    const value = eq >= 0 ? nv.slice(eq + 1).trim() : nv;
    if (!name) return;
    let domain = '';
    let path = '/';
    let expires = 'session';
    const flags = [];
    let maxAgeDelete = false;
    for (let i = 1; i < parts.length; i++) {
      const attr = parts[i].trim();
      if (!attr) continue;
      const aeq = attr.indexOf('=');
      const ak = (aeq >= 0 ? attr.slice(0, aeq) : attr).trim().toLowerCase();
      const av = aeq >= 0 ? attr.slice(aeq + 1).trim() : '';
      if (ak === 'domain') domain = av;
      else if (ak === 'path') path = av || '/';
      else if (ak === 'expires') expires = av;
      else if (ak === 'max-age') {
        const sec = Number(av);
        if (Number.isFinite(sec) && sec <= 0) maxAgeDelete = true;
        else expires = `${av}s`;
      } else if (ak === 'secure') flags.push('Secure');
      else if (ak === 'httponly') flags.push('HttpOnly');
      else if (ak === 'samesite') flags.push('SameSite=' + av);
    }
    if (maxAgeDelete) {
      _cookieMap.delete(name);
      return;
    }
    if (!domain && g.location && g.location.hostname) domain = g.location.hostname;
    _cookieMap.set(name, { name, value, domain, path, expires, flags: flags.join(' · ') });
  }

  class Document extends Node {
    constructor() {
      const dh = __hk_create_node(K_DOC, '', '');
      const doc = wrapHandle(dh, null);
      doc._isHtml = false;
      doc._contentType = 'application/xml';
      return doc;
    }
    get implementation() {
      if (!this._impl) this._impl = new DOMImplementation(this);
      return this._impl;
    }
    get title() {
      const r = queryAllIn(this, 'title');
      return r.length ? r[0].textContent : __hk_doc_title();
    }
    set title(v) {
      const r = queryAllIn(this, 'title');
      if (r.length) r[0].textContent = String(v);
    }
    get readyState() { return _readyState; }
    get fonts() { return _mainFontFaceSet; }
    get onreadystatechange() { return this._onreadystatechange || null; }
    set onreadystatechange(handler) { this._onreadystatechange = handler; }
    get URL() { return _docUrl; }
    get documentURI() { return _docUrl; }
    get compatMode() { return 'CSS1Compat'; }
    get characterSet() { return 'UTF-8'; }
    get contentType() { return this._contentType || 'text/html'; }
    get doctype() { return this._childNodesArray().find(n => n.nodeType === 10) || null; }
    get documentElement() {
      // WHATWG DOM §Document.documentElement: the first element child, or
      // null when the document has none. _childNodesArray is already
      // handle-based; this must not depend on wrapper-cache hits.
      return this._childNodesArray().find(n => n.nodeType === 1) || null;
    }
    get cookie() {
      return Array.from(_cookieMap.values()).map(c => `${c.name}=${c.value}`).join('; ');
    }
    set cookie(v) { _setCookieStr(v); }
    get head() {
      const de = this.documentElement;
      return de ? (de._childNodesArray().find(n => n.nodeType === 1 && n._localName === 'head') || null) : null;
    }
    get body() {
      const de = this.documentElement;
      return de ? (de._childNodesArray().find(n => n.nodeType === 1 && (n._localName === 'body' || n._localName === 'frameset')) || null) : null;
    }
    get children() { return new HTMLCollection(() => this._childNodesArray().filter(n => n.nodeType === 1)); }
    get firstElementChild() { return this.documentElement; }
    get lastElementChild() { return this.documentElement; }
    get childElementCount() { return this.documentElement ? 1 : 0; }
    get styleSheets() {
      // CSSOM §Document.styleSheets: live list over <style> elements and
      // stylesheet <link> elements in this document. The getter is defined
      // here in the class body; the list factory is exposed on the global
      // once the CSSOM classes exist (same pattern as Document.implementation).
      if (typeof g.__hokka_documentStyleSheetsList === 'function') {
        return g.__hokka_documentStyleSheetsList(this);
      }
      return Object.freeze([]);
    }
    getElementById(id) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'getElementById': 1 argument required");
      const s = String(id);
      if (!s) {
        _recordNullOrigin(`document.getElementById(${JSON.stringify(s)})`);
        return null;
      }
      const res = wrapHandle(__hk_find_by_id_in(this.__h, s), this);
      if (!res) _recordNullOrigin(`document.getElementById(${JSON.stringify(s)})`);
      return res;
    }
    getElementsByTagName(tag) { return new HTMLCollection(() => getByTagIn(this, tag)); }
    getElementsByClassName(names) { return new HTMLCollection(() => getByClassIn(this, names)); }
    querySelector(sel) {
      const s = String(sel);
      const r = queryAllIn(this, s);
      if (!r.length) {
        _recordNullOrigin(`document.querySelector(${JSON.stringify(s)})`);
        return null;
      }
      return r[0];
    }
    querySelectorAll(sel) { const snap = queryAllIn(this, String(sel)); return new NodeList(() => snap); }
    append(...nodes) { this.appendChild(convertNodesOrStrings(this, nodes)); }
    prepend(...nodes) { this.insertBefore(convertNodesOrStrings(this, nodes), this.firstChild); }
    replaceChildren(...nodes) {
      const frag = convertNodesOrStrings(this, nodes);
      while (this.firstChild) this.removeChild(this.firstChild);
      if (nodes.length > 0) this.appendChild(frag);
    }
    createElement(localName) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createElement': 1 argument required");
      const raw = String(localName);
      if (!isValidXmlName(raw)) throw domEx('InvalidCharacterError', `Invalid tag name: ${raw}`);
      const name = this._isHtml ? raw.toLowerCase() : raw;
      const h = __hk_create_node(K_ELEM, name, '');
      const el = wrapHandle(h, this);
      el._ns = this._isHtml ? HTML_NS : null;
      el._prefix = null;
      el._localName = name;
      return el;
    }
    createElementNS(namespace, qualifiedName) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createElementNS': 2 arguments required");
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid qualified name: ${qn}`);
      let prefix = null, localName = qn;
      const colon = qn.indexOf(':');
      if (colon >= 0) {
        prefix = qn.slice(0, colon);
        localName = qn.slice(colon + 1);
        if (!prefix || !localName || localName.includes(':')) throw domEx('NamespaceError', 'Invalid QName');
        if (ns === null) throw domEx('NamespaceError', 'Prefix requires non-null namespace');
        if (prefix === 'xml' && ns !== XML_NS) throw domEx('NamespaceError', 'xml prefix requires XML namespace');
        if ((qn === 'xmlns' || prefix === 'xmlns') && ns !== XMLNS_NS) throw domEx('NamespaceError', 'xmlns requires XMLNS namespace');
      }
      if (ns === XMLNS_NS && qn !== 'xmlns' && prefix !== 'xmlns') throw domEx('NamespaceError', 'XMLNS namespace requires xmlns');
      const h = __hk_create_node(K_ELEM, localName, '');
      const el = wrapHandle(h, this);
      el._ns = ns;
      el._prefix = prefix;
      el._localName = localName;
      return el;
    }
    createTextNode(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createTextNode': 1 argument required");
      const h = __hk_create_node(K_TEXT, '', String(data));
      return wrapHandle(h, this);
    }
    createCDATASection(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createCDATASection': 1 argument required");
      if (this._isHtml) throw domEx('NotSupportedError', 'CDATASection is not supported in HTML documents.');
      const s = String(data);
      if (s.includes(']]>')) throw domEx('InvalidCharacterError', 'CDATASection cannot contain ]]>');
      const h = __hk_create_node(K_TEXT, '', s);
      const node = wrapHandle(h, this);
      Object.setPrototypeOf(node, CDATASection.prototype);
      node._isCdata = true;
      return node;
    }
    createComment(data) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createComment': 1 argument required");
      const h = __hk_create_node(K_COMMENT, '', String(data));
      return wrapHandle(h, this);
    }
    createDocumentFragment() {
      const h = __hk_create_node(K_FRAG, '', '');
      return wrapHandle(h, this);
    }
    createProcessingInstruction(target, data) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createProcessingInstruction': 2 arguments required");
      const t = String(target), d = String(data);
      // PI target must match XML's Name production (WHATWG DOM).
      if (!_isXmlName(t) || /^xml$/i.test(t)) throw domEx('InvalidCharacterError', `Invalid PI target: ${t}`);
      if (d.includes('?>')) throw domEx('InvalidCharacterError', 'PI data cannot contain ?>');
      const h = __hk_create_node(K_PI, t, d);
      const pi = wrapHandle(h, this);
      pi._target = t;
      return pi;
    }
    createAttribute(name) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createAttribute': 1 argument required");
      const raw = String(name);
      // WHATWG DOM: createAttribute rejects only the empty string.
      if (raw.length === 0) throw domEx('InvalidCharacterError', 'Invalid attribute name: ');
      const stored = this._isHtml ? raw.toLowerCase() : raw;
      return makeAttrObj(null, stored, null, null);
    }
    createAttributeNS(namespace, qualifiedName) {
      if (arguments.length < 2) throw new TypeError("Failed to execute 'createAttributeNS': 2 arguments required");
      const qn = String(qualifiedName);
      if (!isValidXmlName(qn)) throw domEx('InvalidCharacterError', `Invalid attribute name: ${qn}`);
      const ns = (namespace === null || namespace === undefined || namespace === '') ? null : String(namespace);
      let prefix = null, localName = qn;
      const colon = qn.indexOf(':');
      if (colon >= 0) {
        prefix = qn.slice(0, colon);
        localName = qn.slice(colon + 1);
        if (!prefix || !localName || localName.includes(':')) throw domEx('NamespaceError', 'Invalid QName');
        if (ns === null) throw domEx('NamespaceError', 'Prefix requires non-null namespace');
      }
      return makeAttrObj(null, qn, ns, prefix);
    }
    createEvent(iface) {
      if (arguments.length < 1) throw new TypeError("Failed to execute 'createEvent': 1 argument required");
      const k = String(iface).toLowerCase();
      const validLegacy = new Set([
        'beforeunloadevent', 'compositionevent', 'customevent', 'devicemotionevent',
        'deviceorientationevent', 'dragevent', 'event', 'events', 'focusevent',
        'hashchangeevent', 'htmlevents', 'keyboardevent', 'messageevent',
        'mouseevent', 'mouseevents', 'storageevent', 'svgevents', 'textevent',
        'touchevent', 'uievent', 'uievents'
      ]);
      if (!validLegacy.has(k)) {
        throw domEx('NotSupportedError', `Unsupported event interface: ${iface}`);
      }
      let ev;
      if (k === 'customevent') ev = new CustomEvent('');
      else if (k === 'mouseevent' || k === 'mouseevents') ev = new MouseEvent('');
      else if (k === 'uievent' || k === 'uievents') ev = new UIEvent('');
      else ev = new Event('');
      ev._initialized = false;
      return ev;
    }
    adoptNode(node) {
      if (!(node instanceof Node)) throw new TypeError("parameter 1 is not of type 'Node'");
      if (node.nodeType === 9) throw domEx('NotSupportedError', 'Cannot adopt a Document.');
      if (node.parentNode) node.parentNode.removeChild(node);
      adoptSubtree(node, this);
      return node;
    }
    importNode(node, deep = false) {
      if (!(node instanceof Node)) throw new TypeError("parameter 1 is not of type 'Node'");
      if (node.nodeType === 9) throw domEx('NotSupportedError', 'Cannot import a Document.');
      const copy = node.cloneNode(!!deep);
      adoptSubtree(copy, this);
      return copy;
    }
  }

  class XMLDocument extends Document {}

  // --- Wire global Window / Document / Lifecycle ---
  const rootH = __hk_doc_root();
  mainDoc = rootH ? wrapHandle(rootH, null) : new Document();
  mainDoc._isHtml = true;
  mainDoc._contentType = 'text/html';

  g.DOMException = DOMException;
  g.Event = Event;
  g.CustomEvent = CustomEvent;
  g.UIEvent = UIEvent;
  g.MouseEvent = MouseEvent;
  g.EventTarget = EventTarget;
